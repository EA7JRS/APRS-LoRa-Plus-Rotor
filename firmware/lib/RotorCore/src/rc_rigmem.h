/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Bandas y memorias de la emisora por CAT (pantalla, WebUI, app): cada banda de aficionado recuerda su última frecuencia y
// modo (al volver a ella, se pone lo que había); hasta 20 memorias con nombre, frecuencia, modo, subida (split) y tono CTCSS.
// Se guardan en la configuración (cat.bands, cat.mem). Sin Arduino: lo prueba test_host.
#include <stdint.h>
#include <string>
#include <vector>
#include <ArduinoJson.h>
#include "rc_cat.h"

namespace RC {

    struct BandDef { const char* name; uint64_t lo, hi, def; const char* mode; };
    // Límites amplios (las tres regiones de la IARU); frecuencia y modo de partida de la Región 1
    static const BandDef BANDS[] = {
        { "160m", 1800000, 2000000, 1840000, "LSB" },       { "80m", 3500000, 4000000, 3700000, "LSB" },
        { "60m", 5250000, 5450000, 5357000, "USB" },        { "40m", 7000000, 7300000, 7100000, "LSB" },
        { "30m", 10100000, 10150000, 10116000, "CW" },      { "20m", 14000000, 14350000, 14200000, "USB" },
        { "17m", 18068000, 18168000, 18130000, "USB" },     { "15m", 21000000, 21450000, 21200000, "USB" },
        { "12m", 24890000, 24990000, 24940000, "USB" },     { "10m", 28000000, 29700000, 28500000, "USB" },
        { "6m", 50000000, 54000000, 50150000, "USB" },      { "4m", 70000000, 70500000, 70200000, "USB" },
        { "2m", 144000000, 148000000, 145500000, "FM" },    { "70cm", 420000000, 450000000, 433500000, "FM" },
        { "23cm", 1240000000, 1300000000, 1296200000, "USB" },
    };
    static const int BAND_N = sizeof(BANDS) / sizeof(BANDS[0]);

    inline int bandOf(uint64_t hz) { for (int i = 0; i < BAND_N; i++) if (hz >= BANDS[i].lo && hz <= BANDS[i].hi) return i; return -1; }
    inline int bandByName(const std::string& n) { for (int i = 0; i < BAND_N; i++) if (n == BANDS[i].name) return i; return -1; }

    struct RigMem {
        std::string name;
        uint64_t    f = 0, tf = 0;          // tf: subida (split); 0 = sin split
        std::string m;
        int         tone = 0;               // décimas de Hz
    };

    class RigMemory {
    public:
        static const size_t MAX = 20;
        uint64_t    lastF[BAND_N] = {};
        std::string lastM[BAND_N];
        std::vector<RigMem> mem;
        bool        dirty = false;          // hay algo que guardar en la configuración

        // Llamar a menudo: la banda en la que está la emisora recuerda frecuencia y modo
        void note(const CatState& s) {
            if (!s.link || !s.freq || s.ptt) return;
            const int b = bandOf(s.freq);
            if (b < 0) return;
            lastF[b] = s.freq;
            if (!s.mode.empty()) lastM[b] = s.mode;
        }
        // Ir a la banda b: lo último que hubo en ella o su frecuencia de partida
        bool gotoBand(int b, Rig& g) {
            if (b < 0 || b >= BAND_N) return false;
            note(g.state());
            const uint64_t f = lastF[b] ? lastF[b] : BANDS[b].def;
            const std::string m = !lastM[b].empty() ? lastM[b] : BANDS[b].mode;
            bool ok = g.setFreq(f);
            if (!m.empty()) ok &= g.setMode(m);
            lastF[b] = f; lastM[b] = m;
            dirty = true;
            return ok;
        }
        // Guarda lo que hay ahora en la memoria i (i = -1 o = tamaño: una nueva al final)
        bool save(int i, const std::string& name, const CatState& s) {
            if (!s.freq) return false;
            RigMem r;
            r.name = name.empty() ? defaultName(s.freq) : name.substr(0, 16);
            r.f = s.freq; r.m = s.mode; r.tone = s.tone;
            r.tf = s.split && s.txFreq ? s.txFreq : 0;
            if (i < 0 || i >= (int)mem.size()) { if (mem.size() >= MAX) return false; mem.push_back(r); }
            else mem[i] = r;
            dirty = true;
            return true;
        }
        bool recall(int i, Rig& g) const {
            if (i < 0 || i >= (int)mem.size()) return false;
            const RigMem& r = mem[i];
            bool ok = g.setFreq(r.f);
            if (!r.m.empty()) ok &= g.setMode(r.m);
            if (r.tf) { g.setTxFreq(r.tf); g.setSplit(true); } else g.setSplit(false);
            g.setTone(r.tone);
            return ok;
        }
        bool remove(int i) {
            if (i < 0 || i >= (int)mem.size()) return false;
            mem.erase(mem.begin() + i);
            dirty = true;
            return true;
        }
        static std::string defaultName(uint64_t f) {
            char t[24];
            snprintf(t, sizeof t, "%.4f", f / 1e6);
            return t;
        }

        // Configuración: "bands":{"20m":[14074000,"PKTUSB"],...}, "mem":[{"n":"ISS","f":145800000,"m":"FM","tf":0,"t":0},...]
        void toJson(JsonObject cat) const {
            JsonObject b = cat["bands"].to<JsonObject>();
            for (int i = 0; i < BAND_N; i++) {
                if (!lastF[i]) continue;
                JsonArray a = b[BANDS[i].name].to<JsonArray>();
                a.add(lastF[i]); a.add(lastM[i]);
            }
            JsonArray m = cat["mem"].to<JsonArray>();
            for (const RigMem& r : mem) {
                JsonObject o = m.add<JsonObject>();
                o["n"] = r.name; o["f"] = r.f; o["m"] = r.m;
                if (r.tf) o["tf"] = r.tf;
                if (r.tone) o["t"] = r.tone / 10.0;
            }
        }
        void fromJson(JsonVariantConst cat) {
            JsonVariantConst b = cat["bands"];
            if (b.is<JsonObjectConst>()) {
                for (int i = 0; i < BAND_N; i++) {
                    JsonVariantConst a = b[BANDS[i].name];
                    if (!a.is<JsonArrayConst>()) continue;
                    const double f = a[0] | 0.0;
                    if (f > 0 && bandOf((uint64_t)llround(f)) == i) { lastF[i] = (uint64_t)llround(f); lastM[i] = a[1] | ""; }
                }
            }
            JsonVariantConst m = cat["mem"];
            if (m.is<JsonArrayConst>()) {
                mem.clear();
                for (JsonVariantConst o : m.as<JsonArrayConst>()) {
                    if (mem.size() >= MAX) break;
                    RigMem r;
                    r.name = o["n"] | ""; r.m = o["m"] | "";
                    const double f = o["f"] | 0.0, tf = o["tf"] | 0.0, t = o["t"] | 0.0;
                    if (!(f > 0 && f < 1e11)) continue;
                    r.f = (uint64_t)llround(f); r.tf = tf > 0 && tf < 1e11 ? (uint64_t)llround(tf) : 0;
                    r.tone = t > 0 && t <= 260 ? (int)lround(t * 10) : 0;
                    if (r.name.empty()) r.name = defaultName(r.f);
                    mem.push_back(r);
                }
            }
        }
        // Evento {"e":"mem","l":[...],"b":banda actual} para la app y la WebUI
        void listJson(JsonObject o, const CatState* s) const {
            JsonArray l = o["l"].to<JsonArray>();
            for (const RigMem& r : mem) {
                JsonObject x = l.add<JsonObject>();
                x["n"] = r.name; x["f"] = r.f; x["m"] = r.m;
                if (r.tf) x["tf"] = r.tf;
                if (r.tone) x["t"] = r.tone / 10.0;
            }
            JsonArray bs = o["bands"].to<JsonArray>();
            for (int i = 0; i < BAND_N; i++) bs.add(BANDS[i].name);
            if (s) { const int b = bandOf(s->freq); if (b >= 0) o["b"] = BANDS[b].name; }
        }
    };
}
