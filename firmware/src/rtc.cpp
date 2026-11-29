/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "rtc.h"
#include "board.h"

#if ROTOR_HAS_RTC && ROTOR_HAS_LAN
#include <Wire.h>
#include <sys/time.h>
#include "rc_rtc.h"
#include "tsync.h"
#include "timesync.h"

namespace Rtc {
    namespace P = RC::Pcf85063;

    static bool     found = false;
    static bool     valid = false;          // tenía una hora buena al arrancar o se ha puesto después
    static uint32_t lastSets = 0;           // tsync::status().sets de la última escritura
    static uint32_t lastWriteMs = 0;
    static bool     writtenOnce = false;
    static uint32_t lastCheck = 0;
    static bool     pending = false;

    static bool readRegs(uint8_t reg, uint8_t* out, uint8_t n) {
        Wire.beginTransmission(P::ADDR);
        Wire.write(reg);
        if (Wire.endTransmission(false) != 0) return false;
        if (Wire.requestFrom((uint8_t)P::ADDR, n) != n) return false;
        for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
        return true;
    }
    static bool writeRegs(uint8_t reg, const uint8_t* v, uint8_t n) {
        Wire.beginTransmission(P::ADDR);
        Wire.write(reg);
        for (uint8_t i = 0; i < n; i++) Wire.write(v[i]);
        return Wire.endTransmission() == 0;
    }

    void begin() {
        uint8_t c1;
        if (!readRegs(P::REG_CTRL1, &c1, 1)) { logf("RTC: el PCF85063 no contesta\n"); return; }
        found = true;
        if (c1 & (P::CTRL1_STOP | P::CTRL1_12H)) {                  // en marcha y en 24 h
            const uint8_t v = c1 & ~(P::CTRL1_STOP | P::CTRL1_12H);
            writeRegs(P::REG_CTRL1, &v, 1);
        }
        uint8_t r[7];
        int64_t t = 0;
        if (readRegs(P::REG_TIME, r, 7) && P::decode(r, t)) {
            valid = true;
            const bool set = tsync::offer(plotter::TimeSource::Rtc, t);
            logf("RTC: %04d-%02d-%02d %02d:%02d:%02d UTC%s\n", 2000 + P::fromBcd(r[6]), P::fromBcd(r[5] & 0x1f), P::fromBcd(r[3] & 0x3f),
                 P::fromBcd(r[2] & 0x3f), P::fromBcd(r[1] & 0x7f), P::fromBcd(r[0] & 0x7f), set ? " (hora del sistema puesta)" : "");
        } else logf("RTC: sin hora (oscilador parado o sin poner)\n");
    }

    void loop() {
        if (!found) return;
        const uint32_t now = millis();
        if (!pending && now - lastCheck >= 1000) {
            lastCheck = now;
            const tsync::Status st = tsync::status();
            const bool good = st.source == plotter::TimeSource::Gps || st.source == plotter::TimeSource::Ntp;
            if (good && (!writtenOnce || st.sets != lastSets || now - lastWriteMs >= 3600000u)) { pending = true; lastSets = st.sets; }
        }
        if (!pending) return;
        struct timeval tv;
        gettimeofday(&tv, nullptr);
        if (tv.tv_usec > 20000) return;                                 // se escribe al empezar el segundo (error < 20 ms)
        uint8_t r[7];
        P::encode((int64_t)tv.tv_sec, r);
        pending = false;
        lastWriteMs = now;
        if (writeRegs(P::REG_TIME, r, 7)) { valid = true; writtenOnce = true; }
        else logf("RTC: no se pudo escribir\n");
    }

    bool present() { return found; }

    void info(JsonObject clock) {
        if (!found) return;
        JsonObject o = clock["rtc"].to<JsonObject>();
        o["chip"] = "PCF85063";
        o["ok"] = valid;
        if (writtenOnce) o["setS"] = (millis() - lastWriteMs) / 1000;   // segundos desde que se guardó la hora
    }

    std::string summary() {
        if (!found) return std::string();
        if (!valid) return "RTC sin hora";
        return "RTC";                                                   // con hora buena (la guardada o la de GPS / NTP)
    }
}
#else
namespace Rtc {
    void begin() {}
    void loop() {}
    bool present() { return false; }
    void info(JsonObject) {}
    std::string summary() { return std::string(); }
}
#endif
