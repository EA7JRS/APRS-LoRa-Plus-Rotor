/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Balizas del NCDXF / IARU International Beacon Project: 18 balizas que emiten 10 s cada una en 14.100, 18.110, 21.150,
// 24.930 y 28.200 MHz en un ciclo de 3 minutos alineado con las 00:00 UTC; cada baliza empieza en 14.100 y sube una
// banda cada 10 s. Con la emisora en una de esas frecuencias, el rotor apunta a la que está emitiendo (camino corto o largo).
// Orden, locator y lugar como los da www.ncdxf.org/beacon/beaconlocations.html (la misma tabla que la app).
// Sin Arduino: lo prueba test_host.
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <string>
#include "rc_sky.h"
#include "rc_cat.h"

namespace RC {
namespace Ibp {
    struct Beacon { const char* call; const char* loc; const char* where; };
    static const Beacon BEACONS[18] = {
        { "4U1UN", "FN30as", "New York" }, { "VE8AT", "CP38gh", "Inuvik" }, { "W6WX", "CM97bd", "Mt. Umunhum" },
        { "KH6RS", "BL10ts", "Maui" }, { "ZL6B", "RE78tw", "Masterton" }, { "VK6RBP", "OF87av", "Rolystone" },
        { "JA2IGY", "PM84jk", "Mt. Asama" }, { "RR9O", "NO14kx", "Novosibirsk" }, { "VR2B", "OL72bg", "Hong Kong" },
        { "4S7B", "MJ96wv", "Colombo" }, { "ZS6DN", "KG33xi", "Pretoria" }, { "5Z4B", "KI88hr", "Kikuyu" },
        { "4X6TU", "KM72jb", "Tel Aviv" }, { "OH2B", "KP20eh", "Lohja" }, { "CS3B", "IM12jt", "Madeira" },
        { "LU4AA", "GF05tj", "Buenos Aires" }, { "OA4B", "FH17mw", "Lima" }, { "YV5B", "FK60nd", "Caracas" },
    };
    struct Band { uint32_t khz; const char* name; int offset; };
    static const Band BANDS[5] = { { 14100, "20m", 0 }, { 18110, "17m", 17 }, { 21150, "15m", 16 }, { 24930, "12m", 15 }, { 28200, "10m", 14 } };

    // Banda IBP de una frecuencia (±3 kHz) o -1
    inline int bandOf(uint64_t hz) {
        for (int i = 0; i < 5; i++) { const int64_t d = (int64_t)hz - (int64_t)BANDS[i].khz * 1000; if (d >= -3000 && d <= 3000) return i; }
        return -1;
    }
    // Hueco de 10 s del ciclo de 3 min (0-17) y segundos que le quedan
    // En 32 bits sin signo (vale hasta 2106): 86400 es múltiplo de 180, así que basta el resto entre 180. Sin divisiones de
    // 64 bits, que en el ESP32 traen las rutinas de libgcc a la IRAM (el ESP32 de 4 MB no tiene sitio)
    inline int slot(int64_t unixS) { return (int)(((uint32_t)unixS % 180u) / 10u); }
    inline int secondsLeft(int64_t unixS) { return 10 - (int)((uint32_t)unixS % 10u); }
    // Baliza que emite ahora en la banda b
    inline int onAir(int band, int64_t unixS) { return (slot(unixS) + BANDS[band].offset) % 18; }

    // Centro de un locator Maidenhead de 4 o 6 caracteres; false si no vale
    inline bool locator(const char* g, double& lat, double& lon) {
        const size_t n = strlen(g);
        if (n != 4 && n != 6) return false;
        const int A = toupper(g[0]) - 'A', B = toupper(g[1]) - 'A', c = g[2] - '0', d = g[3] - '0';
        if (A < 0 || A > 17 || B < 0 || B > 17 || c < 0 || c > 9 || d < 0 || d > 9) return false;
        lon = -180 + A * 20 + c * 2; lat = -90 + B * 10 + d;
        if (n == 6) {
            const int e = tolower(g[4]) - 'a', f = tolower(g[5]) - 'a';
            if (e < 0 || e > 23 || f < 0 || f > 23) return false;
            lon += e * (2.0 / 24) + 1.0 / 24; lat += f * (1.0 / 24) + 0.5 / 24;
        } else { lon += 1; lat += 0.5; }
        return true;
    }
    // Rumbo inicial (camino corto) y distancia en km por el círculo máximo
    inline void bearing(double lat1, double lon1, double lat2, double lon2, double& az, double& km) {
        const double k = M_PI / 180, p1 = lat1 * k, p2 = lat2 * k, dl = (lon2 - lon1) * k;
        const double y = sin(dl) * cos(p2), x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl);
        az = fmod(atan2(y, x) / k + 360.0, 360.0);
        const double a = sin((p2 - p1) / 2) * sin((p2 - p1) / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
        km = 6371.0 * 2 * atan2(sqrt(a), sqrt(1 - a));
    }
    // Acimut a la baliza que emite en la banda b (camino largo: +180, distancia 40030 - corta)
    inline bool aim(int band, int64_t unixS, double lat, double lon, bool longPath, double& az, double& km, int& beacon) {
        if (band < 0 || band > 4) return false;
        beacon = onAir(band, unixS);
        double bl, bo;
        if (!locator(BEACONS[beacon].loc, bl, bo)) return false;
        bearing(lat, lon, bl, bo, az, km);
        if (longPath) { az = fmod(az + 180.0, 360.0); km = 40030.0 - km; }
        return true;
    }
}

    // Objetivo «ibp» de SkyRotor (orden track t ibp): la baliza que emite en la banda de la emisora
    class IbpTarget : public SkyExt {
    public:
        const Rig* rig = nullptr;
        bool       longPath = false;
        int        band = -1, beacon = -1, left = 0;
        double     km = 0;
        bool position(int target, int64_t unixS, double lat, double lon, double& az, double& el) override {
            if (target != SKY_IBP || !rig) return false;
            band = Ibp::bandOf(rig->state().freq);
            if (band < 0) { beacon = -1; return false; }           // fuera de las frecuencias de las balizas: espera
            if (!Ibp::aim(band, unixS, lat, lon, longPath, az, km, beacon)) return false;
            left = Ibp::secondsLeft(unixS);
            el = 0;
            return true;
        }
        void info(JsonObject t) const override {
            if (band < 0 || beacon < 0) { t["wait"] = "freq"; return; }
            t["n"] = Ibp::BEACONS[beacon].call;
            t["loc"] = Ibp::BEACONS[beacon].loc;
            t["band"] = Ibp::BANDS[band].name;
            t["km"] = (int)lround(km);
            t["left"] = left;
            if (longPath) t["lp"] = true;
        }
        const char* label() const override { return band >= 0 && beacon >= 0 ? Ibp::BEACONS[beacon].call : "IBP"; }
    };
}
