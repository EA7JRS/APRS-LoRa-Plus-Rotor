/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "gyro.h"
#include "board.h"
#include "config.h"
#include "drivers.h"

namespace Gyro {
    using namespace RC::Gyro;
    static HoldRotor holdR;
    HoldRotor& hold() { return holdR; }

#if ROTOR_HAS_GYRO
    static bool         on = false;
    static Sample       sb, sh;                     // base y cabeza (ya con su montaje)
    static Mount        mb, mh;
    static HeadingFusion fus;
    static double       cmp = NAN;                  // ultimo rumbo del compas
    static uint32_t     cmpMs = 0, rateBMs = 0, rateHMs = 0, errors = 0;

    // ---- RS485 Modbus (WitMotion): una pregunta cada vez, base y cabeza por turnos --------------------------------------
    static HardwareSerial* port = nullptr;
    static uint8_t  rxb[48];
    static int      rxn = 0, who = 0;              // 0 base, 1 cabeza
    static bool     waiting = false;
    static uint32_t sentMs = 0;

    static void onBase(double yaw, double pitch, double roll, double rate, uint32_t now) {
        mb.apply(sb, yaw, pitch, roll);
        if (!isnan(rate)) { sb.rate = mb.sign * rate; rateBMs = now; }
        sb.ms = now; sb.n++;
        fus.base(sb.yaw, now - rateBMs <= 500 ? sb.rate : NAN, now);
        if (Cfg.headComp) {
            RC::HeadingRotor& h = Drv::heading();
            h.setRate(fus.rate());
            h.setHeading(fus.heading(), now);
        }
    }

    static void onHead(double yaw, double pitch, double roll, double rate, uint32_t now) {
        mh.apply(sh, yaw, pitch, roll);
        if (!isnan(rate)) { sh.rate = mh.sign * rate; rateHMs = now; }
        sh.ms = now; sh.n++;
        // Acimut del rotor medido: cabeza - base (o cabeza - compas sin base). Elevacion: la de la cabeza, sin la
        // compensacion de actitud (con att.on la plataforma inclinada la falsea: no se usa)
        double rel = NAN;
        if (sb.fresh(now)) rel = RC::wrap360(sh.yaw - sb.yaw);
        else if (!isnan(cmp) && now - cmpMs <= 3000) rel = RC::wrap360(sh.yaw - cmp);
        const double el = (!Cfg.attOn && !isnan(sh.pitch)) ? sh.pitch + Cfg.gyroElOff : NAN;
        holdR.measure(rel, el, now);
    }

    static void rsOpen() {
        port = Cfg.gyroUart == 1 ? &Serial1 : &Serial2;
        port->begin(Cfg.gyroBaud, SERIAL_8N1, Cfg.gyroRx, Cfg.gyroTx);
        if (Cfg.gyroDe >= 0 && (!port->setPins(-1, -1, -1, Cfg.gyroDe) || !port->setMode(UART_MODE_RS485_HALF_DUPLEX)))
            logf("giroscopios: RS485 DE en GPIO%d no vale\n", Cfg.gyroDe);
        logf("giroscopios: RS485 UART%d RX %d TX %d a %d baudios, base %d cabeza %d\n", Cfg.gyroUart, Cfg.gyroRx, Cfg.gyroTx,
             Cfg.gyroBaud, Cfg.gyroBase, Cfg.gyroHead);
    }

    static void rsLoop(uint32_t now) {
        if (!port) return;
        if (waiting) {
            while (port->available() && rxn < (int)sizeof rxb) rxb[rxn++] = (uint8_t)port->read();
            const int addr = who ? Cfg.gyroHead : Cfg.gyroBase;
            double y, p, r, rt;
            if (rxn >= WIT_REPLY) {
                if (witParse(rxb, rxn, (uint8_t)addr, y, p, r, rt)) { if (who) onHead(y, p, r, rt, now); else onBase(y, p, r, rt, now); }
                else errors++;
                waiting = false;
            } else if (now - sentMs > 60) { errors++; waiting = false; }
            if (waiting) return;
        }
        if (now - sentMs < 20) return;                       // ~25 lecturas por segundo entre los dos
        for (int k = 0; k < 2; k++) {                        // el siguiente que exista
            who ^= 1;
            if ((who ? Cfg.gyroHead : Cfg.gyroBase) >= 0) break;
        }
        const int addr = who ? Cfg.gyroHead : Cfg.gyroBase;
        if (addr < 0) return;
        while (port->available()) port->read();
        uint8_t q[8];
        port->write(q, witRequest((uint8_t)addr, q));
        rxn = 0; waiting = true; sentMs = now;
    }

    void begin() {
        on = Cfg.gyroOn;
        if (!on) return;
        mb.sign = Cfg.gyroBaseSign; mb.yawOff = Cfg.gyroBaseOff;
        mh.sign = Cfg.gyroHeadSign; mh.yawOff = Cfg.gyroHeadOff;
        fus.tauS = Cfg.gyroTau;
        RC::HeadingRotor& h = Drv::heading();
        if (Cfg.gyroBase >= 0) { h.minIntervalMs = 200; h.leadMs = (uint32_t)Cfg.gyroLeadMs; h.stepDeg = Cfg.gyroStep; }
        holdR.enabled = Cfg.gyroHold && Cfg.gyroHead >= 0;
        holdR.tol = Cfg.gyroTol; holdR.maxCorr = Cfg.gyroMaxCorr; holdR.slipDeg = Cfg.gyroSlip;
        if (Cfg.gyroSrc == 2) rsOpen();
        else logf("giroscopios: NMEA 2000, base %d cabeza %d\n", Cfg.gyroBase, Cfg.gyroHead);
    }

    void loop() {
        if (!on) return;
        const uint32_t now = millis();
        if (Cfg.gyroSrc == 2) rsLoop(now);
        holdR.tick(now);
    }

    void canFrame(uint32_t id, const uint8_t* d, int len) {
        if (!on || Cfg.gyroSrc != 1) return;
        const int src = n2kSrc(id);
        const bool isB = src == Cfg.gyroBase, isH = src == Cfg.gyroHead;
        if (!isB && !isH) return;
        const uint32_t pgn = n2kPgn(id), now = millis();
        double y, p, r, rt;
        if (pgn == 127251 && parse127251(d, len, rt)) {
            if (isB) { sb.rate = mb.sign * rt; rateBMs = now; } else { sh.rate = mh.sign * rt; rateHMs = now; }
        } else if (pgn == 127257 && parse127257(d, len, y, p, r)) {
            if (isB) onBase(y, p, r, NAN, now); else onHead(y, p, r, NAN, now);
        }
    }

    bool steering(uint32_t now) { return on && Cfg.gyroBase >= 0 && fus.have(now); }

    void compass(double hdgTrue, uint32_t now) {
        if (!on || isnan(hdgTrue)) return;
        cmp = RC::wrap360(hdgTrue); cmpMs = now;
        fus.compass(cmp, now);
    }

    void posExtra(JsonObject o) {
        if (!on) return;
        const uint32_t now = millis();
        JsonObject g = o["gyro"].to<JsonObject>();
        auto one = [&](const char* k, const Sample& s) {
            if (!s.n) return;
            JsonObject x = g[k].to<JsonObject>();
            if (!isnan(s.yaw)) x["y"] = round(s.yaw * 10) / 10;
            if (!isnan(s.pitch)) x["p"] = round(s.pitch * 10) / 10;
            if (!isnan(s.roll)) x["r"] = round(s.roll * 10) / 10;
            if (!isnan(s.rate)) x["rt"] = round(s.rate * 10) / 10;
            x["age"] = (now - s.ms) / 1000;
            if (!s.fresh(now)) x["old"] = true;
        };
        one("b", sb); one("h", sh);
        if (fus.have(now)) { g["hd"] = round(fus.heading() * 10) / 10; g["rot"] = round(fus.rate() * 10) / 10; }
        if (holdR.haveMeas(now)) {
            g["az"] = round(holdR.measuredAz() * 10) / 10;
            if (!isnan(holdR.measuredEl())) g["el"] = round(holdR.measuredEl() * 10) / 10;
        }
        if (!isnan(holdR.errAz())) g["err"] = round(holdR.errAz() * 10) / 10;
        if (holdR.corrAz() != 0) g["corr"] = round(holdR.corrAz() * 10) / 10;
        g["push"] = holdR.pushes();
        if (holdR.slip()) g["slip"] = true;
    }

    void info(JsonObject o) {
        if (!on) return;
        JsonObject g = o["gyro"].to<JsonObject>();
        g["src"] = Cfg.gyroSrc == 1 ? "n2k" : "rs485";
        g["base"] = sb.n; g["head"] = sh.n; g["errors"] = errors;
    }

    bool zero(std::string& err) {
        if (!on || Cfg.gyroHead < 0) { err = "no head sensor"; return false; }
        Drv::rotor();                                        // la cadena montada (la cabeza va por dentro)
        const uint32_t now = millis();
        if (!sh.fresh(now)) { err = "no head data"; return false; }
        double a, e;
        holdR.inner().getPos(a, e);                          // donde dice el rotor que esta la antena
        const double ref = sb.fresh(now) ? sb.yaw : (!isnan(cmp) && now - cmpMs <= 3000 ? cmp : NAN);
        if (isnan(ref)) { err = "no base / compass"; return false; }
        const double d = RC::angleDiff(RC::wrap360(sh.yaw - ref), RC::wrap360(a));   // lo que falta para que cuadre
        Cfg.gyroHeadOff = RC::angleDiff(0, Cfg.gyroHeadOff + d);
        mh.yawOff = Cfg.gyroHeadOff;
        if (!isnan(sh.pitch) && holdR.inner().hasEl() && !Cfg.attOn) Cfg.gyroElOff = e - sh.pitch;
        holdR.resetCorr();
        Config::save();
        logf("giroscopios: cero de la cabeza %.1f / %.1f\n", Cfg.gyroHeadOff, Cfg.gyroElOff);
        return true;
    }
#else
    void begin() {}
    void loop() {}
    void canFrame(uint32_t, const uint8_t*, int) {}
    bool steering(uint32_t) { return false; }
    void compass(double, uint32_t) {}
    void posExtra(JsonObject) {}
    void info(JsonObject) {}
    bool zero(std::string& err) { err = "no gyro on this board"; return false; }
#endif
}
