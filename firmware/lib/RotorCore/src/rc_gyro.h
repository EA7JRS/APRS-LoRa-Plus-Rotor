/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */
#pragma once
// Giroscopios junto a la antena (C++ puro, sin Arduino). Dos sensores, lejos de la caja:
//  - BASE (mastil o base del rotor, fijo al barco / vehiculo): da el giro de la plataforma deprisa. Con el compas (HDT)
//    sale un rumbo suave y rapido (filtro complementario) y la velocidad de giro, con la que se apunta adelantado
//    (el retardo del rotor) en vez de a saltos de 3 grados.
//  - CABEZA (en la antena, gira con ella): da hacia donde apunta de verdad. Restando la base sale el acimut del rotor
//    medido; si el viento empuja la antena (pasos perdidos, acople que patina, controlador que no vuelve) se corrige
//    la orden y, si no hay manera, fallo SLIP.
// Llegan por NMEA 2000 (PGN 127257 actitud y 127251 velocidad de giro; un nodo XIAO + BNO085 por cada sensor, cada uno
// con su direccion de origen) o por RS485 Modbus (IMU WitMotion: registros 0x34-0x3F; direcciones Modbus distintas).
#include <math.h>
#include <stdint.h>
#include <algorithm>
#include "rc_common.h"

namespace RC {
namespace Gyro {

    // Lectura de un sensor. Grados; yaw 0-360 (sentido horario, como un compas, tras aplicar el signo); rate grados/s.
    struct Sample {
        double   yaw = NAN, pitch = NAN, roll = NAN, rate = NAN;
        uint32_t ms = 0;
        uint32_t n = 0;                          // lecturas recibidas
        bool fresh(uint32_t now, uint32_t maxMs = 1000) const { return n && !isnan(yaw) && now - ms <= maxMs; }
    };

    // ---- NMEA 2000 ------------------------------------------------------------------------------------------------
    inline uint32_t n2kPgn(uint32_t id) {
        const uint32_t pf = (id >> 16) & 0xFF;
        uint32_t pgn = (id >> 8) & 0x3FFFF;
        if (pf < 240) pgn &= 0x3FF00;            // PDU1: el byte bajo es el destino
        return pgn;
    }
    inline uint8_t n2kSrc(uint32_t id) { return (uint8_t)(id & 0xFF); }
    inline uint32_t n2kId(uint32_t pgn, uint8_t src, uint8_t prio = 2) { return ((uint32_t)prio << 26) | (pgn << 8) | src; }

    constexpr double kR2D = 180.0 / M_PI;

    // 127257 Attitude: SID, yaw, pitch, roll (int16, 1e-4 rad; 0x7FFF = sin dato)
    inline bool parse127257(const uint8_t* d, int len, double& yaw, double& pitch, double& roll) {
        if (len < 7) return false;
        auto f = [&](int i) { const int16_t v = (int16_t)(d[i] | (d[i + 1] << 8)); return v == 0x7FFF ? NAN : v * 1e-4 * kR2D; };
        yaw = f(1); pitch = f(3); roll = f(5);
        return !isnan(yaw) || !isnan(pitch) || !isnan(roll);
    }
    // 127251 Rate of Turn: SID, rate (int32, 3.125e-8 rad/s; 0x7FFFFFFF = sin dato)
    inline bool parse127251(const uint8_t* d, int len, double& rateDegS) {
        if (len < 5) return false;
        const int32_t v = (int32_t)((uint32_t)d[1] | ((uint32_t)d[2] << 8) | ((uint32_t)d[3] << 16) | ((uint32_t)d[4] << 24));
        if (v == 0x7FFFFFFF) return false;
        rateDegS = v * 3.125e-8 * kR2D;
        return true;
    }
    inline void make127257(uint8_t sid, double yaw, double pitch, double roll, uint8_t out[8]) {
        auto p = [&](int i, double deg) {
            int16_t v = 0x7FFF;
            if (!isnan(deg)) { double r = deg / kR2D; if (r > M_PI) r -= 2 * M_PI; v = (int16_t)lround(r * 1e4); }
            out[i] = (uint8_t)v; out[i + 1] = (uint8_t)(v >> 8);
        };
        out[0] = sid; p(1, yaw); p(3, pitch); p(5, roll); out[7] = 0xFF;
    }
    inline void make127251(uint8_t sid, double rateDegS, uint8_t out[8]) {
        const int32_t v = isnan(rateDegS) ? 0x7FFFFFFF : (int32_t)lround(rateDegS / kR2D / 3.125e-8);
        out[0] = sid;
        for (int i = 0; i < 4; i++) out[1 + i] = (uint8_t)((uint32_t)v >> (8 * i));
        out[5] = out[6] = out[7] = 0xFF;
    }

    // ---- WitMotion por RS485 Modbus RTU -------------------------------------------------------------------------------
    // Lectura de 12 registros desde 0x34: aceleracion X Y Z, giro X Y Z, campo magnetico X Y Z, roll, pitch, yaw.
    // Angulos = v / 32768 * 180; giro = v / 32768 * 2000 grados/s. (Mapa de registros de WitMotion: comprobar con el sensor.)
    inline uint16_t crc16(const uint8_t* p, int n) {
        uint16_t c = 0xFFFF;
        for (int i = 0; i < n; i++) { c ^= p[i]; for (int b = 0; b < 8; b++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1; }
        return c;
    }
    inline int witRequest(uint8_t addr, uint8_t out[8]) {
        out[0] = addr; out[1] = 0x03; out[2] = 0x00; out[3] = 0x34; out[4] = 0x00; out[5] = 12;
        const uint16_t c = crc16(out, 6); out[6] = (uint8_t)c; out[7] = (uint8_t)(c >> 8);
        return 8;
    }
    constexpr int WIT_REPLY = 5 + 24;            // direccion, funcion, cuenta, 24 bytes, CRC
    // Respuesta: true si la trama es de esa direccion y cuadra. yaw / pitch / roll y rate (eje Z) en grados.
    inline bool witParse(const uint8_t* p, int n, uint8_t addr, double& yaw, double& pitch, double& roll, double& rate) {
        if (n < WIT_REPLY || p[0] != addr || p[1] != 0x03 || p[2] != 24) return false;
        const uint16_t c = crc16(p, 27);
        if (p[27] != (uint8_t)c || p[28] != (uint8_t)(c >> 8)) return false;
        auto r = [&](int k) { return (int16_t)((p[3 + 2 * k] << 8) | p[4 + 2 * k]); };   // Modbus: alto primero
        rate = r(5) / 32768.0 * 2000.0;
        roll = r(9) / 32768.0 * 180.0;
        pitch = r(10) / 32768.0 * 180.0;
        yaw = r(11) / 32768.0 * 180.0;
        return true;
    }
    // Para las pruebas: respuesta del sensor
    inline int witReply(uint8_t addr, double yaw, double pitch, double roll, double rate, uint8_t out[WIT_REPLY]) {
        int16_t reg[12] = {0};
        reg[5] = (int16_t)lround(rate / 2000.0 * 32768.0);
        reg[9] = (int16_t)lround(roll / 180.0 * 32767.0);
        reg[10] = (int16_t)lround(pitch / 180.0 * 32767.0);
        double y = yaw; if (y > 180) y -= 360;
        reg[11] = (int16_t)lround(y / 180.0 * 32767.0);
        out[0] = addr; out[1] = 0x03; out[2] = 24;
        for (int k = 0; k < 12; k++) { out[3 + 2 * k] = (uint8_t)(reg[k] >> 8); out[4 + 2 * k] = (uint8_t)reg[k]; }
        const uint16_t c = crc16(out, 27); out[27] = (uint8_t)c; out[28] = (uint8_t)(c >> 8);
        return WIT_REPLY;
    }

    // ---- Montaje de cada sensor ---------------------------------------------------------------------------------------
    struct Mount {
        int    sign = 1;                         // -1 si el sensor gira al reves (yaw antihorario)
        double yawOff = 0, pitchOff = 0;         // cero del montaje
        // Sensor -> grados como un compas (0-360 horario) y elevacion
        void apply(Sample& s, double yaw, double pitch, double roll) const {
            if (!isnan(yaw)) s.yaw = wrap360(sign * yaw + yawOff);
            if (!isnan(pitch)) s.pitch = pitch + pitchOff;
            if (!isnan(roll)) s.roll = roll;
        }
    };

    // ---- Rumbo: base del giroscopio + compas ------------------------------------------------------------------------
    // rumbo = yaw de la base + sesgo; el sesgo va despacio (tau) hacia compas - yaw, asi la base da lo rapido y el compas
    // corrige la deriva. Sin compas, el yaw de la base (con su cero) tal cual. Velocidad de giro: la del sensor (127251 /
    // giro Z) o la derivada del yaw filtrada.
    class HeadingFusion {
    public:
        double tauS = 20;                        // constante de tiempo del compas
        uint32_t maxAgeMs = 1000;

        void compass(double hdg, uint32_t now) { cmp_ = wrap360(hdg); cmpMs_ = now; haveCmp_ = true; }
        // Muestra de la base (ya con el montaje): yaw 0-360 y, si la hay, velocidad de giro
        void base(double yaw, double rateDegS, uint32_t now) {
            if (isnan(yaw)) return;
            if (haveBase_) {
                const double dt = (now - baseMs_) / 1000.0;
                if (dt > 0 && dt < 2) {
                    const double r = angleDiff(baseYaw_, yaw) / dt;
                    rateF_ = isnan(rateF_) ? r : rateF_ + std::min(1.0, dt / 0.3) * (r - rateF_);
                    if (haveCmp_ && now - cmpMs_ <= 3000) {
                        const double want = angleDiff(yaw, cmp_);              // compas - yaw
                        bias_ += std::min(1.0, dt / tauS) * angleDiff(bias_, want);
                    }
                } else if (haveCmp_ && now - cmpMs_ <= 3000) bias_ = angleDiff(yaw, cmp_);
            } else if (haveCmp_ && now - cmpMs_ <= 3000) bias_ = angleDiff(yaw, cmp_);   // primera: se pega al compas
            baseYaw_ = yaw; baseMs_ = now; haveBase_ = true;
            rateS_ = rateDegS;
        }
        bool   have(uint32_t now) const { return haveBase_ && now - baseMs_ <= maxAgeMs; }
        double heading() const { return wrap360(baseYaw_ + bias_); }
        double rate() const { return !isnan(rateS_) ? rateS_ : (isnan(rateF_) ? 0.0 : rateF_); }
        double bias() const { return bias_; }
        // Rumbo dentro de leadMs (lo que tarda el rotor en llegar)
        double predicted(uint32_t leadMs) const { return wrap360(heading() + rate() * leadMs / 1000.0); }
        void reset() { haveBase_ = false; bias_ = 0; rateF_ = NAN; }

    private:
        bool haveCmp_ = false, haveBase_ = false;
        double cmp_ = 0, baseYaw_ = 0, bias_ = 0, rateF_ = NAN, rateS_ = NAN;
        uint32_t cmpMs_ = 0, baseMs_ = 0;
    };

    // ---- Sujetar la antena: corrige con el acimut medido por la cabeza -----------------------------------------------
    // Va por dentro de la actitud y por fuera del viento: el acimut que pide es el del rotor, respecto a la base. Si la
    // antena se queda a mas de tol del objetivo durante settleMs con el rotor parado, vuelve a mandar el objetivo mas el
    // patinazo (rotor - giroscopios, hasta maxCorr): «empuje». Si el patinazo pasa de maxCorr con la antena a mas de
    // slipDeg, o hay mas de maxPush empujes en 30 s, fallo SLIP (el rotor no puede con el viento) hasta clear / zero /
    // objetivo nuevo.
    class HoldRotor : public Rotor {
    public:
        bool     enabled = false;
        double   tol = 1.0, maxCorr = 15, slipDeg = 10;
        uint32_t settleMs = 800, staleMs = 1000;
        int      maxPush = 6;

        void attach(Rotor* r) { r_ = r; }
        Rotor& inner() { return *r_; }

        // Acimut del rotor medido por los giroscopios (cabeza - base, 0-360) y elevacion medida (o NAN)
        void measure(double azRel, double el, uint32_t now) {
            if (isnan(azRel)) return;
            mAz_ = wrap360(azRel); mEl_ = el; mMs_ = now; haveM_ = true;
        }
        bool   haveMeas(uint32_t now) const { return haveM_ && now - mMs_ <= staleMs; }
        // Medida en la vuelta mas cercana a la posicion del rotor (solape > 360)
        double measuredAz() {
            if (!r_) return mAz_;
            double a, e; r_->getPos(a, e);
            double best = mAz_;
            for (int k = -1; k <= 2; k++) { const double c = mAz_ + 360.0 * k; if (fabs(c - a) < fabs(best - a)) best = c; }
            return best;
        }
        double measuredEl() const { return mEl_; }
        double errAz() const { return errAz_; }
        double errEl() const { return errEl_; }
        double corrAz() const { return cAz_; }
        double corrEl() const { return cEl_; }
        int    pushes() const { return pushTotal_; }
        bool   slip() const { return slip_; }
        void   clearSlip() { slip_ = false; nPush_ = 0; }
        void   resetCorr() { cAz_ = cEl_ = 0; clearSlip(); }

        void tick(uint32_t now) {
            errAz_ = errEl_ = NAN;
            if (!enabled || !r_ || !target_ || !haveMeas(now)) { overSince_ = 0; return; }
            errAz_ = tAz_ - measuredAz();
            if (withEl_ && !isnan(mEl_)) errEl_ = tEl_ - mEl_;
            if (r_->status() & ST_MOVING) { overSince_ = 0; return; }
            const bool over = fabs(errAz_) > tol || (!isnan(errEl_) && fabs(errEl_) > tol);
            if (!over) { overSince_ = 0; return; }
            if (!overSince_) { overSince_ = now ? now : 1; return; }
            if (now - overSince_ < settleMs) return;
            overSince_ = 0;
            if (now - win_ > 30000) { win_ = now; nPush_ = 0; }  // empujes en los ultimos 30 s
            // Patinazo = lo que dice el rotor - lo que miden los giroscopios. Con potenciometro es ~0 (el rotor ve el
            // empuje y basta con volver a mandar el objetivo); con pasos perdidos o un acople que patina, la orden lleva
            // esa diferencia para que la antena llegue.
            double a, e; r_->getPos(a, e);
            const double sa = a - measuredAz();
            const double se = (withEl_ && !isnan(mEl_)) ? e - mEl_ : cEl_;
            auto clamp = [&](double v) { return std::max(-maxCorr, std::min(maxCorr, v)); };
            if ((fabs(sa) > maxCorr && fabs(errAz_) > slipDeg) || (!isnan(errEl_) && fabs(se) > maxCorr && fabs(errEl_) > slipDeg))
                slip_ = true;                                    // no se puede corregir tanto
            if (++nPush_ > maxPush) slip_ = true;               // el viento no deja de empujar
            cAz_ = clamp(sa); cEl_ = clamp(se);
            pushTotal_++;
            send();
        }

        bool setPos(double a, double e) override {
            target_ = true; tAz_ = a; tEl_ = e; withEl_ = true; newTarget(); return send();
        }
        bool setAz(double a) override { target_ = true; tAz_ = a; withEl_ = false; newTarget(); return send(); }
        void getPos(double& a, double& e) override {
            r_->getPos(a, e);
            if (enabled) { a -= cAz_; if (withEl_) e -= cEl_; }
        }
        bool stop() override { target_ = false; return r_->stop(); }
        bool stopAz() override { target_ = false; return r_->stopAz(); }
        bool stopEl() override { return r_->stopEl(); }
        bool park() override { target_ = false; return r_->park(); }
        bool move(int d, int s) override { target_ = false; return r_->move(d, s); }
        uint32_t status() override { return r_->status(); }
        const char* info() override { return r_->info(); }
        double minAz() const override { return r_->minAz(); }
        double maxAz() const override { return r_->maxAz(); }
        double minEl() const override { return r_->minEl(); }
        double maxEl() const override { return r_->maxEl(); }
        bool hasEl() const override { return r_->hasEl(); }
        bool hasTarget() const { return target_; }

    private:
        Rotor* r_ = nullptr;
        bool target_ = false, withEl_ = false, haveM_ = false, slip_ = false;
        double tAz_ = 0, tEl_ = 0, mAz_ = 0, mEl_ = NAN, cAz_ = 0, cEl_ = 0, errAz_ = NAN, errEl_ = NAN;
        uint32_t mMs_ = 0, overSince_ = 0, win_ = 0;
        int nPush_ = 0, pushTotal_ = 0;

        void newTarget() { slip_ = false; nPush_ = 0; overSince_ = 0; }
        bool send() {
            if (!enabled) return withEl_ ? r_->setPos(tAz_, tEl_) : r_->setAz(tAz_);
            const double a = std::max(r_->minAz(), std::min(r_->maxAz(), tAz_ + cAz_));
            if (!withEl_) return r_->setAz(a);
            const double e = std::max(r_->minEl(), std::min(r_->maxEl(), tEl_ + cEl_));
            return r_->setPos(a, e);
        }
    };
}
}
