/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "box.h"
#include "board.h"
#include "config.h"
#include "drivers.h"
#include "rc_box.h"
#include "rc_attitude.h"
#include <Wire.h>
#include <cmath>

#ifndef ROTOR_HAS_IMU
    #define ROTOR_HAS_IMU 0             // QMI8658 en el I2C de la placa
#endif
#ifndef ROTOR_HAS_SHTC3
    #define ROTOR_HAS_SHTC3 0           // SHTC3 (0x70)
#endif
#ifndef BAT_AXP2101
    #define BAT_AXP2101 0               // PMU AXP2101 (0x34)
#endif
#ifndef BAT_ADC_PIN
    #define BAT_ADC_PIN -1              // tensión de la batería por un ADC con divisor BAT_ADC_MUL
#endif
#ifndef BAT_ADC_MUL
    #define BAT_ADC_MUL 3
#endif

#define BOX_ANY (ROTOR_HAS_IMU || ROTOR_HAS_SHTC3 || BAT_AXP2101 || BAT_ADC_PIN >= 0)

#if BOX_ANY
namespace Box {
    static bool   imu = false, sht = false, axp = false;
    static uint8_t imuAddr = 0x6B;
    static RC::Imu::Lowpass lp;
    static double roll_ = NAN, pitch_ = NAN, el_ = NAN;
    static double temp_ = NAN, rh_ = NAN;
    static int    mv_ = 0, pct_ = -1;
    static bool   chg_ = false, usb_ = false, bat_ = false;
    static uint32_t lastImu = 0, lastAtt = 0, lastEnv = 0, lastBat = 0, shtAt = 0;

    static bool wr(uint8_t a, uint8_t reg, uint8_t v) {
        Wire.beginTransmission(a); Wire.write(reg); Wire.write(v);
        return Wire.endTransmission() == 0;
    }
    static bool rd(uint8_t a, uint8_t reg, uint8_t* out, uint8_t n) {
        Wire.beginTransmission(a); Wire.write(reg);
        if (Wire.endTransmission(false) != 0) return false;
        if (Wire.requestFrom(a, n) != n) return false;
        for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
        return true;
    }
    static bool cmd16(uint8_t a, uint16_t c) {
        Wire.beginTransmission(a); Wire.write((uint8_t)(c >> 8)); Wire.write((uint8_t)c);
        return Wire.endTransmission() == 0;
    }

    static void imuBegin() {
    #if ROTOR_HAS_IMU
        for (uint8_t a : { (uint8_t)0x6B, (uint8_t)0x6A }) {
            uint8_t id = 0;
            if (rd(a, 0x00, &id, 1) && id == 0x05) { imuAddr = a; imu = true; break; }
        }
        if (!imu) { logf("IMU: el QMI8658 no contesta\n"); return; }
        wr(imuAddr, 0x60, 0xB0); delay(20);           // reinicio
        wr(imuAddr, 0x02, 0x40);                      // CTRL1: dirección automática, little endian
        wr(imuAddr, 0x03, 0x07);                      // CTRL2: ±2 g, 62,5 Hz
        wr(imuAddr, 0x06, 0x07);                      // CTRL5: filtro de paso bajo del acelerómetro (13,37 % del ODR)
        wr(imuAddr, 0x08, 0x01);                      // CTRL7: solo el acelerómetro
        lp.alpha = 0.15;
        logf("IMU: QMI8658 en 0x%02X (inclinómetro)\n", imuAddr);
    #endif
    }

    static void imuLoop(uint32_t now) {
        if (!imu || now - lastImu < 50) return;
        lastImu = now;
        uint8_t r[6];
        if (!rd(imuAddr, 0x35, r, 6)) return;
        double ax, ay, az;
        RC::Imu::accelFromRegs(r, ax, ay, az);
        lp.add(ax, ay, az);
        RC::Imu::tilt(lp.x, lp.y, lp.z, roll_, pitch_);
        el_ = RC::Imu::axisElevation(lp.x, lp.y, lp.z, Cfg.imuAxis, Cfg.imuSign);
        if (Cfg.imuUse == 1 && now - lastAtt >= 200) {             // actitud de la base del rotor, como el «att» de la app
            lastAtt = now;
            Drv::attitude().setAttitude(roll_, pitch_, 0, now);
        }
    }

    static void envLoop(uint32_t now) {
        if (!sht) return;
        if (shtAt && now - shtAt >= 20) {                          // medida lista (12 ms en modo normal)
            shtAt = 0;
            uint8_t r[6];
            Wire.requestFrom((uint8_t)0x70, (uint8_t)6);
            for (int i = 0; i < 6; i++) r[i] = Wire.available() ? Wire.read() : 0;
            double t, h;
            if (RC::Shtc3::decode(r, t, h)) { temp_ = t; rh_ = h; }
            cmd16(0x70, 0xB098);                                   // a dormir
            return;
        }
        if (now - lastEnv < 10000) return;
        lastEnv = now;
        cmd16(0x70, 0x3517); delayMicroseconds(250);               // despertar
        if (cmd16(0x70, 0x7866)) shtAt = now ? now : 1;            // medir, temperatura primero, sin alargar el reloj
    }

    static void batLoop(uint32_t now) {
        if (!axp && BAT_ADC_PIN < 0) return;
        if (now - lastBat < 5000 && lastBat) return;
        lastBat = now;
        if (axp) {
            uint8_t s[2], v[2];
            if (rd(0x34, 0x00, s, 2) && rd(0x34, 0x34, v, 2)) {
                RC::Battery::Axp a;
                a.decode(s[0], s[1], v[0], v[1]);
                bat_ = a.bat; usb_ = a.usb; chg_ = a.charging; mv_ = a.mv;
                uint8_t p = 0;
                pct_ = bat_ && rd(0x34, 0xA4, &p, 1) && p <= 100 ? p : (bat_ ? RC::Battery::percent(mv_) : -1);
            }
            return;
        }
    #if BAT_ADC_PIN >= 0
        mv_ = (int)analogReadMilliVolts(BAT_ADC_PIN) * BAT_ADC_MUL;
        bat_ = mv_ > 2500;                                         // sin batería ni USB no habría placa: con USB, la de carga
        pct_ = bat_ ? RC::Battery::percent(mv_) : -1;
    #endif
    }

    void begin() {
        imuBegin();
    #if ROTOR_HAS_SHTC3
        cmd16(0x70, 0x3517); delayMicroseconds(250);
        uint8_t id[3] = { 0, 0, 0 };
        if (cmd16(0x70, 0xEFC8) && Wire.requestFrom((uint8_t)0x70, (uint8_t)3) == 3) {
            for (int i = 0; i < 3; i++) id[i] = Wire.read();
            sht = RC::Shtc3::crc(id, 2) == id[2];
        }
        logf("SHTC3: %s\n", sht ? "temperatura y humedad de la caja" : "no contesta");
    #endif
    #if BAT_AXP2101
        uint8_t adc = 0;
        if (rd(0x34, 0x30, &adc, 1)) {
            axp = true;
            wr(0x34, 0x30, (uint8_t)((adc | 0x05) & ~0x02));      // tensión de la batería y del USB; sin el TS (la placa no lo lleva)
            logf("AXP2101: batería %s\n", "en lectura");
        } else logf("AXP2101: no contesta\n");
    #endif
    #if BAT_ADC_PIN >= 0
        analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
    #endif
    }

    void loop() {
        const uint32_t now = millis();
        imuLoop(now);
        envLoop(now);
        batLoop(now);
    }

    bool imuOk() { return imu && lp.have; }
    double elevation() { return imuOk() ? el_ : NAN; }

    void info(JsonObject o) {
        if (imuOk()) {
            JsonObject i = o["imu"].to<JsonObject>();
            i["roll"] = std::round(roll_ * 10) / 10; i["pitch"] = std::round(pitch_ * 10) / 10;
            if (!std::isnan(el_)) i["el"] = std::round(el_ * 10) / 10;
            i["use"] = Cfg.imuUse;
        }
        if (!std::isnan(temp_)) { o["temp"] = std::round(temp_ * 10) / 10; o["rh"] = std::round(rh_); }
        if (axp || BAT_ADC_PIN >= 0) {
            JsonObject b = o["bat"].to<JsonObject>();
            b["mv"] = mv_;
            if (pct_ >= 0) b["pct"] = pct_;
            if (axp) { b["chg"] = chg_; b["usb"] = usb_; b["present"] = bat_; }
        }
    }

    std::string batText() {
        if (!axp && BAT_ADC_PIN < 0) return "";
        if (axp && !bat_) return usb_ ? "sin batería · USB" : "sin batería";
        char t[48];
        std::string s;
        if (pct_ >= 0) { snprintf(t, sizeof t, "%d %% · ", pct_); s = t; }
        snprintf(t, sizeof t, "%d,%02d V", mv_ / 1000, (mv_ % 1000) / 10);
        s += t;
        if (chg_) s += " · carga";
        else if (usb_) s += " · USB";
        return s;
    }

    static std::string comma(std::string s) { for (char& c : s) if (c == '.') c = ','; return s; }

    std::string envText() {
        if (std::isnan(temp_)) return "";
        char t[48];
        snprintf(t, sizeof t, "%.1f °C · %.0f %%", temp_, rh_);
        return comma(t);
    }

    std::string tiltText() {
        if (!imuOk()) return "";
        char t[64];
        if (Cfg.imuUse == 0 && !std::isnan(el_)) snprintf(t, sizeof t, "%.1f° / %.1f° · eje %.1f°", roll_, pitch_, el_);
        else snprintf(t, sizeof t, "%.1f° / %.1f°%s", roll_, pitch_, Cfg.imuUse == 1 ? " · base" : "");
        return comma(t);
    }
}
#else
namespace Box {
    void begin() {}
    void loop() {}
    bool imuOk() { return false; }
    double elevation() { return NAN; }
    void info(JsonObject) {}
    std::string batText() { return ""; }
    std::string envText() { return ""; }
    std::string tiltText() { return ""; }
}
#endif
