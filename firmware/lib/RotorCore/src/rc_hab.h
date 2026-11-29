/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */
#pragma once
// Seguir un globo estratosferico (HAB) por sus balizas APRS (C++ puro, sin Arduino). Objetivo «hab» de SkyRotor.
// Posiciones del indicativo del globo: las que oye la caja (LoRa APRS de la placa, TNC KISS de la Raspberry) y las que
// le manda la app (orden "hab": lo que oye el tracker o SondeHub). Entre dos balizas se estima donde esta con la
// velocidad horizontal y vertical de las dos ultimas (como mucho predictS segundos), y se apunta en acimut y elevacion
// desde la estacion con su altura y la curvatura de la Tierra (como geo.azel de la Raspberry).
// APRS: posicion sin comprimir y comprimida (! = / @), altitud del comentario «/A=nnnnnn» (pies) o de los bytes cs de la
// comprimida. Mic-E y objetos, no (los globos casi nunca los usan).
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include "rc_common.h"
#include "rc_sky.h"

namespace RC {
namespace Hab {
    constexpr double R_EARTH = 6371000.0;

    inline std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = (char)(c - 32); return s; }
    inline std::string baseCall(const std::string& c) { const size_t p = c.find('-'); return upper(p == std::string::npos ? c : c.substr(0, p)); }

    // ¿El origen de la trama es el indicativo pedido? Con SSID, exacto; sin SSID, cualquiera de ese indicativo.
    inline bool callMatch(const std::string& src, const std::string& want) {
        if (want.empty()) return false;
        const std::string s = upper(src), w = upper(want);
        return w.find('-') != std::string::npos ? s == w : baseCall(s) == w;
    }

    // Altitud «/A=nnnnnn» (pies, puede ser negativa) en el comentario -> metros
    inline bool commentAlt(const char* c, double& altM) {
        const char* p = strstr(c, "/A=");
        if (!p) return false;
        p += 3;
        char* end = nullptr;
        const long ft = strtol(p, &end, 10);
        if (end == p || end - p < 6) return false;
        altM = ft * 0.3048;
        return true;
    }

    // Posicion de una baliza APRS
    struct Pos {
        std::string src;                         // indicativo de origen
        double lat = 0, lon = 0, alt = NAN;      // alt NAN si la baliza no la lleva
        char   table = 0, sym = 0;               // simbolo APRS (tabla y codigo: «/O» = globo)
    };

    // Cualquier trama TNC2 («SRC>DEST,PATH:payload») con posicion
    inline bool parse(const std::string& frame0, Pos& o) {
        std::string frame = frame0;
        if (frame.size() > 3 && (uint8_t)frame[0] == '<' && (uint8_t)frame[1] == 0xFF && (uint8_t)frame[2] == 0x01) frame = frame.substr(3);   // cabecera LoRa
        const size_t gt = frame.find('>'), colon = frame.find(':');
        if (gt == std::string::npos || colon == std::string::npos || gt > colon) return false;
        o.src = upper(frame.substr(0, gt));
        std::string p = frame.substr(colon + 1);
        while (!p.empty() && (p.back() == '\r' || p.back() == '\n')) p.pop_back();
        if (p.empty()) return false;
        const char t = p[0];
        size_t i;
        if (t == '!' || t == '=') i = 1;
        else if (t == '/' || t == '@') i = 8;                    // sello de tiempo de 7 caracteres
        else return false;
        if (p.size() < i + 13) return false;
        const char* b = p.c_str() + i;
        o.alt = NAN;
        if (b[0] >= '0' && b[0] <= '9') {                        // sin comprimir: DDMM.mmN/DDDMM.mmW$
            if (p.size() < i + 19 || b[4] != '.' || b[14] != '.') return false;
            auto num = [&](int a, int n) { double v = 0; for (int k = 0; k < n; k++) { const char ch = b[a + k]; v = v * 10 + (ch >= '0' && ch <= '9' ? ch - '0' : 0); } return v; };
            const double la = num(0, 2) + (num(2, 2) + num(5, 2) / 100.0) / 60.0;
            const double lo = num(9, 3) + (num(12, 2) + num(15, 2) / 100.0) / 60.0;
            if (b[7] != 'N' && b[7] != 'S' && b[7] != 'n' && b[7] != 's') return false;
            if (b[17] != 'E' && b[17] != 'W' && b[17] != 'e' && b[17] != 'w') return false;
            o.lat = (b[7] == 'S' || b[7] == 's') ? -la : la;
            o.lon = (b[17] == 'W' || b[17] == 'w') ? -lo : lo;
            o.table = b[8]; o.sym = b[18];
            commentAlt(b + 19, o.alt);
        } else {                                                 // comprimida: T YYYY XXXX $ cs T
            for (int k = 1; k <= 8; k++) if (b[k] < 33 || b[k] > 124) return false;
            auto b91 = [&](int a) { double v = 0; for (int k = 0; k < 4; k++) v = v * 91 + (b[a + k] - 33); return v; };
            o.lat = 90.0 - b91(1) / 380926.0;
            o.lon = -180.0 + b91(5) / 190463.0;
            o.table = b[0]; o.sym = b[9];
            const int c = b[10] - 33, s = b[11] - 33, ty = b[12] - 33;
            if (b[10] != ' ' && c >= 0 && ((ty >> 3) & 3) == 2) o.alt = pow(1.002, c * 91 + s) * 0.3048;   // cs = altitud (origen GGA)
            double ca;
            if (commentAlt(b + 13, ca)) o.alt = ca;
        }
        return o.lat >= -90 && o.lat <= 90 && o.lon >= -180 && o.lon <= 180 && !(o.lat == 0 && o.lon == 0);
    }

    // Solo si es de call
    inline bool parsePosition(const std::string& frame, const std::string& call, double& lat, double& lon, double& alt) {
        Pos o;
        if (!parse(frame, o) || !callMatch(o.src, call)) return false;
        lat = o.lat; lon = o.lon; alt = o.alt;
        return true;
    }

    // ¿Es un globo? Simbolo «/O», SSID -11 (la costumbre para globos) o por encima de minAlt sin ser un avion
    // (simbolos «/'», «/^», «\^» y «/X» helicoptero). minAlt <= 0: solo por simbolo y SSID.
    inline bool isBalloon(const Pos& o, double minAlt) {
        if (o.table == '/' && o.sym == 'O') return true;
        const size_t d = o.src.find('-');
        if (d != std::string::npos && o.src.substr(d + 1) == "11") return true;
        const bool plane = (o.sym == '^' && (o.table == '/' || o.table == '\\')) || (o.table == '/' && (o.sym == '\'' || o.sym == 'X'));
        return minAlt > 0 && !isnan(o.alt) && o.alt >= minAlt && !plane;
    }

    // Acimut (0-360), elevacion y distancia (m) de la estacion 1 a la 2 por el circulo maximo, con la caida por la curvatura
    inline void azel(double la1, double lo1, double h1, double la2, double lo2, double h2, double& az, double& el, double& dist) {
        const double r = M_PI / 180.0, p1 = la1 * r, p2 = la2 * r, dl = (lo2 - lo1) * r;
        const double a = sin((p2 - p1) / 2) * sin((p2 - p1) / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
        dist = 2 * R_EARTH * atan2(sqrt(a), sqrt(1 - a));
        az = wrap360(atan2(sin(dl) * cos(p2), cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl)) / r);
        const double drop = dist * dist / (2 * R_EARTH);
        el = dist > 0 ? atan2((h2 - h1) - drop, dist) / r : ((h2 > h1) ? 90.0 : 0.0);
    }
}

    // Objetivo «hab»: la ultima posicion del globo y la estimacion hasta ahora
    class HabTarget : public SkyExt {
    public:
        std::string call;                        // indicativo del globo (con o sin SSID)
        double   stationAlt = 0;                 // altura de la estacion (m)
        int      predictS = 120;                 // como mucho, estima este tiempo despues de la ultima baliza
        int      maxAgeS = 1800;                 // con la ultima baliza mas vieja, espera
        struct Fix { double lat = 0, lon = 0, alt = NAN; int64_t t = 0; };

        void setCall(const std::string& c) { if (Hab::upper(c) != Hab::upper(call)) { call = c; n_ = 0; } }
        // Posicion nueva (de una trama, la app o SondeHub). Repetida (misma hora y sitio) no cuenta.
        void fix(double lat, double lon, double alt, int64_t t, const char* src) {
            if (n_ && t <= last_.t) { if (t == last_.t || t < last_.t - 60) return; }
            prev_ = last_; havePrev_ = n_ > 0;
            last_.lat = lat; last_.lon = lon; last_.alt = !isnan(alt) ? alt : (n_ ? last_.alt : NAN); last_.t = t;
            if (n_ < 1000000) n_++;
            src_ = src ? src : "";
        }
        // Trama APRS oida por la caja. 1 = posicion del globo que se sigue; 2 = globo nuevo detectado (con autoDetect, si no
        // hay ninguno o el que habia se quedo viejo: pasa a ser este); 0 = nada.
        bool   autoDetect = true;
        double autoAlt = 6000;                   // m: por encima, sin simbolo de globo, tambien cuenta (0 = no)
        int onFrame(const std::string& frame, int64_t t, const char* src) {
            Hab::Pos o;
            if (!Hab::parse(frame, o)) return 0;
            if (!call.empty() && Hab::callMatch(o.src, call)) { fix(o.lat, o.lon, o.alt, t, src); return 1; }
            if (!autoDetect || !Hab::isBalloon(o, autoAlt)) return 0;
            if (!call.empty() && n_ && t - last_.t <= maxAgeS) return 0;   // ya sigue a otro que esta vivo
            call = o.src; n_ = 0;
            fix(o.lat, o.lon, o.alt, t, src);
            return 2;
        }
        bool have() const { return n_ > 0; }
        const Fix& last() const { return last_; }
        // Donde estara ahora: la ultima mas la velocidad de las dos ultimas (si estan entre 5 s y 15 min)
        bool estimate(int64_t now, double& lat, double& lon, double& alt) const {
            if (!n_ || now - last_.t > maxAgeS) return false;
            lat = last_.lat; lon = last_.lon; alt = isnan(last_.alt) ? 0 : last_.alt;
            const double dt = (double)(last_.t - prev_.t);
            if (havePrev_ && dt >= 5 && dt <= 900) {
                double k = (double)(now - last_.t);
                if (k > predictS) k = predictS;
                if (k < 0) k = 0;
                lat += (last_.lat - prev_.lat) / dt * k;
                lon += angleDiff(prev_.lon, last_.lon) / dt * k;
                if (!isnan(last_.alt) && !isnan(prev_.alt)) alt += (last_.alt - prev_.alt) / dt * k;
            }
            return true;
        }
        double climb() const {                   // m/s entre las dos ultimas (NAN sin dato)
            const double dt = (double)(last_.t - prev_.t);
            return (havePrev_ && dt > 0 && !isnan(last_.alt) && !isnan(prev_.alt)) ? (last_.alt - prev_.alt) / dt : NAN;
        }

        bool position(int target, int64_t unixS, double lat, double lon, double& az, double& el) override {
            if (target != SKY_HAB) return false;
            double la, lo, al;
            now_ = unixS;
            if (!estimate(unixS, la, lo, al)) return false;
            Hab::azel(lat, lon, stationAlt, la, lo, al, az, el, dist_);
            return true;
        }
        void info(JsonObject t) const override {
            t["n"] = call;
            if (!n_) { t["wait"] = "fix"; return; }
            t["km"] = round(dist_ / 100.0) / 10.0;
            if (!isnan(last_.alt)) t["alt"] = (int)lround(last_.alt);
            const double v = climb();
            if (!isnan(v)) t["vr"] = round(v * 10.0) / 10.0;
            t["age"] = (int)(now_ - last_.t);
            if (now_ - last_.t > maxAgeS) t["wait"] = "old";
            t["lat"] = round(last_.lat * 1e5) / 1e5;
            t["lon"] = round(last_.lon * 1e5) / 1e5;
            if (!src_.empty()) t["src"] = src_;
        }
        const char* label() const override { return call.empty() ? "HAB" : call.c_str(); }

    private:
        Fix      last_, prev_;
        bool     havePrev_ = false;
        uint32_t n_ = 0;
        int64_t  now_ = 0;
        double   dist_ = 0;
        std::string src_;
    };

    // Varios objetivos de fuera en el mismo SkyRotor: cada uno el suyo
    class SkyExtMux : public SkyExt {
    public:
        SkyExt* ibp = nullptr;
        SkyExt* hab = nullptr;
        bool position(int target, int64_t unixS, double lat, double lon, double& az, double& el) override {
            cur_ = target;
            SkyExt* e = pick(target);
            return e && e->position(target, unixS, lat, lon, az, el);
        }
        void info(JsonObject t) const override { if (const SkyExt* e = pickC(cur_)) e->info(t); }
        const char* label() const override { const SkyExt* e = pickC(cur_); return e ? e->label() : ""; }
        void select(int target) { cur_ = target; }
    private:
        int cur_ = 0;
        SkyExt* pick(int t) { return t == SKY_IBP ? ibp : t == SKY_HAB ? hab : nullptr; }
        const SkyExt* pickC(int t) const { return t == SKY_IBP ? ibp : t == SKY_HAB ? hab : nullptr; }
    };
}
