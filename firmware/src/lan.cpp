/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "lan.h"
#include "gyro.h"
#include "board.h"
#include "config.h"

#if ROTOR_HAS_LAN

#include <algorithm>
#include <cmath>
#include "aprs_net.h"
#include "drivers.h"
#include "nmea.h"
#include "sk_link.h"
#include "store.h"
#include "stream.h"
#include "tsync.h"
#include "astro.h"
#include "wmm.h"
#include "rc_poshold.h"
#include "rc_ubx.h"
#include "rtc.h"
#include "can.h"
#include "n2k.h"

using namespace plotter;

namespace Lan {

    static bool       on = false;
    static bool       gpsOn = false;
    static bool       canOn = false;             // NMEA 2000 por el CAN de la placa (LCD-7 / 7B, src/can.cpp)
    static N2kReader  n2k;             // receptor u-blox conectado a un conector de la placa (NMEA por un UART)
    static DataStore  store;
    static Nmea0183   tcpNmea, udpNmea, gpsNmea;
    static LineBuffer tcpLine, udpLine, gpsLine;
    static uint32_t   tcpLines = 0, udpLines = 0, skValues = 0, gpsLines = 0, lastMs = 0, wxMs = 0;
    static const double KN_MS = 1852.0 / 3600.0;
    static RC::PosHold posHold;                  // congela la posicion con el equipo parado (rc_poshold.h)
    static double     heldLat = 0, heldLon = 0;
    static bool       heldValid = false;
    static uint32_t   holdMs = 0;
    static HardwareSerial* gpsPort = nullptr;

    static void gpsBegin() {
        if (!gpsOn) return;
        gpsPort = Cfg.gpsUart == 2 ? &Serial2 : &Serial1;
        gpsPort->begin(Cfg.gpsBaud, SERIAL_8N1, Cfg.gpsRx, Cfg.gpsTx);
        const std::string hold = RC::ubxStaticHold(Cfg.gpsUblox, Cfg.gpsHoldCms, Cfg.gpsHoldM);   // congela el chip con el equipo parado
        if (Cfg.gpsTx >= 0 && !hold.empty()) { delay(50); gpsPort->write((const uint8_t*)hold.data(), hold.size()); }
        logf("GPS u-blox: UART%d RX %d TX %d a %d baudios%s\n", Cfg.gpsUart, Cfg.gpsRx, Cfg.gpsTx, Cfg.gpsBaud,
             hold.empty() ? "" : (" + static hold " + Cfg.gpsUblox).c_str());
    }

    void begin() {
        posHold.enabled = Cfg.lanHold;
        posHold.startMs = Cfg.lanHoldStart; posHold.stopMs = Cfg.lanHoldStop; posHold.maxJumpM = Cfg.lanHoldM;
        gpsOn = Cfg.gpsOn;
        gpsBegin();
        canOn = Can::begin();
        on = Cfg.wifiMode != 0 && (Cfg.lanKind != 0 || Cfg.lanUdp > 0 || !Cfg.owmKey.empty());
        if (!on) return;
        net::Config c;
        c.ownWifi = false;                       // la WiFi es la del rotor (src/net.cpp)
        snprintf(c.host, sizeof c.host, "%s", Cfg.lanHost.c_str());
        c.tcpKind = Cfg.lanKind;
        c.tcpPort = Cfg.lanPort;
        c.udpPort = Cfg.lanUdp;
        snprintf(c.owmKey, sizeof c.owmKey, "%s", Cfg.owmKey.c_str());
        net::begin();
        net::apply(c);
        logf("red local: servidor %d %s:%d, UDP %d, OpenWeatherMap %s\n", Cfg.lanKind, Cfg.lanHost.empty() ? "(puerta de enlace)" : Cfg.lanHost.c_str(),
             Cfg.lanPort, Cfg.lanUdp, Cfg.owmKey.empty() ? "no" : "si");
    }

    // AIS de la red, del GPS (receptor AIS por la UART) o del NMEA 2000 al objetivo «ais»
    static void aisOut(const AisReport& r) {
        if (r.own || !r.mmsi) return;
        Drv::aisFix(r.mmsi, r.hasStatic ? r.name : "", r.hasPos ? r.lat : NAN, r.hasPos ? r.lon : NAN, r.hasAlt ? (double)r.altM : NAN);
    }

    static void readLines(uint32_t now) {
        static uint8_t buf[512];
        if (gpsPort) {                                          // GPS u-blox local: NMEA (RMC, GGA...) al almacen, como la red
            for (int round = 0; round < 4 && gpsPort->available(); round++) {
                while (gpsPort->available()) {
                    if (!gpsLine.push((char)gpsPort->read())) continue;
                    gpsLines++;
                    lastMs = now;
                    tsync::offerNmea(gpsLine.line());
                    if (gpsNmea.feed(gpsLine.line(), Source::Uart, now, store) == NmeaResult::Ais) aisOut(gpsNmea.ais());
                }
            }
        }
        if (Cfg.lanKind == net::TCP_SIGNALK) {                  // Signal K: una linea JSON por mensaje
            static char sk[2048];
            static int len = 0;
            static bool over = false;
            for (int round = 0; round < 4; round++) {
                const int n = net::readTcp(buf, sizeof buf);
                if (n <= 0) break;
                for (int i = 0; i < n; i++) {
                    const char ch = (char)buf[i];
                    if (ch == '\n') {
                        if (!over && len > 0) {
                            sk[len] = 0;
                            sk::Notice nt;
                            skValues += (uint32_t)sk::feedLine(sk, now, store, nt);
                            tcpLines++;
                            lastMs = now;
                        }
                        len = 0;
                        over = false;
                    } else if (ch != '\r') {
                        if (len < (int)sizeof sk - 1) sk[len++] = ch; else over = true;
                    }
                }
            }
        }
        for (int pass = Cfg.lanKind == net::TCP_SIGNALK ? 1 : 0; pass < 2; pass++) {
            LineBuffer& lb = pass ? udpLine : tcpLine;
            Nmea0183& rd = pass ? udpNmea : tcpNmea;
            for (int round = 0; round < 4; round++) {
                const int n = pass ? net::readUdp(buf, sizeof buf) : net::readTcp(buf, sizeof buf);
                if (n <= 0) break;
                for (int i = 0; i < n; i++) {
                    if (!lb.push((char)buf[i])) continue;
                    (pass ? udpLines : tcpLines)++;
                    lastMs = now;
                    tsync::offerNmea(lb.line());                       // hora del GPS (gpsd, el movil, el plotter...)
                    if (rd.feed(lb.line(), Source::Tcp, now, store) == NmeaResult::Ais) aisOut(rd.ais());   // AIS: seguir un barco
                }
            }
        }
        net::Weather w;
        if (net::takeWeather(w)) {
            auto put = [&](Key k, double v) { if (!std::isnan(v)) store.set(k, v, Source::Internet, now, Quality::Estimated); };
            put(Key::Tws, w.windMs / KN_MS);
            put(Key::Twd, w.windDeg);
            put(Key::Gust, w.gustMs / KN_MS);
            wxMs = now ? now : 1;
        }
        // Filtro de posicion con el equipo parado: ~1 vez por segundo (como el ritmo de los fix), con la velocidad de RMC / gpsd
        if (now - holdMs >= 1000) {
            holdMs = now;
            double la, lo;
            if (Cfg.lanPos && store.get(Key::Lat, now, la) && store.get(Key::Lon, now, lo)) {
                double sog;
                const bool haveSog = store.get(Key::Sog, now, sog);
                posHold.update(la, lo, haveSog ? sog * KN_MS : -1.0, heldLat, heldLon);
                heldValid = true;
            } else {
                heldValid = false;
                posHold.reset();
            }
        }
    }

    // Declinacion para un compas magnetico: la del WMM en la posicion de la estacion (lan.magAuto) o lan.magVar
    double declination() {
        double la, lo;
        const time_t t = time(nullptr);
        if (!Cfg.headVarAuto || !position(la, lo) || t < 1704067200) return Cfg.headVar;
        int y, m, d; double h;
        plotter::unixToUtc((long long)t, y, m, d, h);
        return plotter::magneticDeclination(la, lo, plotter::decimalYear(y, m, d, h));
    }

    bool position(double& lat, double& lon) {
        if ((on || gpsOn || canOn) && heldValid) { lat = heldLat; lon = heldLon; return true; }   // posicion (red o GPS local) con el filtro de parado
        lat = Cfg.lat; lon = Cfg.lon;
        return Cfg.lat != 0 || Cfg.lon != 0;
    }
    bool held() { return (on || gpsOn || canOn) && heldValid && posHold.held(); }

    // Viento a la proteccion: el mayor de aparente y real (en un barco, lo que llega a la antena es el aparente), cada segundo.
    // Medido por la red manda sobre el tiempo de la app; el anemómetro de la caja, sobre todo.
    static void wind(uint32_t now) {
        RC::WindGuard& g = Drv::wind();
        double aws = NAN, tws = NAN, gust = NAN, twd = NAN;
        store.get(Key::Aws, now, aws);
        store.get(Key::Tws, now, tws);
        store.get(Key::Gust, now, gust);
        store.get(Key::Twd, now, twd);
        const bool haveA = !std::isnan(aws), haveT = !std::isnan(tws);
        const bool measured = haveA || (haveT && store.source(Key::Tws, now) != Source::Internet);
        Drv::setAnemoLocal(Cfg.lanWind && measured);
        if (!Cfg.lanWind || Cfg.anemoPin >= 0 || (!haveA && !haveT)) return;
        const double kn = haveA && haveT ? std::max(aws, tws) : haveA ? aws : tws;
        const bool fromCan = store.source(haveA ? Key::Aws : Key::Tws, now) == Source::Can;
        const char* src = measured ? (fromCan ? "n2k" : Cfg.lanKind == net::TCP_SIGNALK ? "signalk" : "lan") : "owm";
        const uint32_t ageS = measured ? 0 : store.ageMs(Key::Tws, now) / 1000;
        if (g.update(kn * KN_MS, std::isnan(gust) ? -1.0 : gust * KN_MS, std::isnan(twd) ? -1 : (int)lround(twd), ageS, src, now)) {
            Drv::rotor().stop();
            Drv::rotor().park();
        }
    }

    static void onFrame(uint32_t id, const uint8_t* d, int len, void*) {
        Gyro::canFrame(id, d, len);                             // giroscopios junto a la antena (127257 / 127251)
        if (n2k.feedFrame(id, d, len, Source::Can, millis(), store) == N2kResult::Ais) aisOut(n2k.ais());
    }

    void loop() {
        if (!on && !gpsOn && !canOn) return;
        const uint32_t now = millis();
        if (canOn) {
            Can::poll(onFrame, nullptr);
            int64_t t;
            if (n2k.takeUtc(t)) tsync::offer(plotter::TimeSource::Gps, t);   // 126992 / 129029: hora del GPS del barco
        }
        readLines(now);
        static uint32_t last = 0;
        if (now - last < 1000) return;
        last = now;
        double la, lo;
        if (on && position(la, lo)) net::setPosition(la, lo);   // para pedir el tiempo de ese punto
        RC::HeadingRotor& h = Drv::heading();
        double hdg;                                             // verdadero (HDT, VHW, Signal K) o magnetico + declinacion (HDG / HDM)
        bool haveHdg = store.get(Key::Heading, now, hdg);
        if (!haveHdg && store.get(Key::HeadingMag, now, hdg)) { hdg += declination(); haveHdg = true; }
        if (haveHdg) Gyro::compass(hdg, now);                   // con giroscopio en la base, el compas solo corrige su deriva
        if (Gyro::steering(now)) { /* la base le da el rumbo a HeadingRotor (src/gyro.cpp) */ }
        else if (haveHdg) h.setHeading(hdg, now);
        else h.tick(now);
        wind(now);
    }

    void info(JsonObject o) {
        const tsync::Status ts = tsync::status();                 // reloj: quien lo puso (GPS de la red o NTP)
        JsonObject tm = o["clock"].to<JsonObject>();
        tm["src"] = plotter::timeSourceName(ts.source);
        if (ts.source != plotter::TimeSource::None) tm["age"] = ts.ageS;
        if (ts.ntp) tm["ntp"] = ts.ntpServer;
        Rtc::info(tm);
        Can::info(o);
        if (canOn) { const N2kStats& st = n2k.stats(); JsonObject c = o["can"]; c["msgs"] = st.messages; c["known"] = st.known; }
        if (gpsOn) {                                              // receptor u-blox local
            JsonObject g = o["gps"].to<JsonObject>();
            g["lines"] = gpsLines;
            double la, lo;
            const uint32_t now = millis();
            if (store.get(Key::Lat, now, la) && store.get(Key::Lon, now, lo)) { g["lat"] = round(la * 1e5) / 1e5; g["lon"] = round(lo * 1e5) / 1e5; }
            if (heldValid) g["held"] = posHold.held();
        }
        if (!on) return;
        const net::Status& s = net::status();
        JsonObject l = o["lan"].to<JsonObject>();
        l["kind"] = Cfg.lanKind;
        l["wifi"] = s.wifi;
        l["tcp"] = s.tcp;
        l["lines"] = tcpLines;
        if (Cfg.lanKind == net::TCP_SIGNALK) l["sk"] = skValues;
        if (Cfg.lanUdp) l["udp"] = udpLines;
        const uint32_t now = millis();
        if (lastMs) l["age"] = (now - lastMs) / 1000;
        if (!Cfg.owmKey.empty()) { l["wxOk"] = s.wxOk; l["wxFail"] = s.wxFail; if (wxMs) l["wxAge"] = (now - wxMs) / 1000; }
        double la, lo;
        if (store.get(Key::Lat, now, la) && store.get(Key::Lon, now, lo)) { l["lat"] = round(la * 1e5) / 1e5; l["lon"] = round(lo * 1e5) / 1e5; }
        if (heldValid) l["held"] = posHold.held();
    }

    // "hdg":{"on","dec","v","age","old","sog":nudos} y en "wind" lo medido a bordo: "awa" (grados desde la proa, + a estribor),
    // "aws" (m/s) y "wd" (de donde viene el real). La WebUI y la pantalla los dibujan en la esfera.
    void posExtra(JsonObject o) {
        const RC::HeadingRotor& h = Drv::heading();
        const uint32_t now = millis();
        double sog = NAN, awa = NAN, aws = NAN, twd = NAN;
        if (on || gpsOn || canOn) {
            store.get(Key::Sog, now, sog);
            store.get(Key::Awa, now, awa);
            store.get(Key::Aws, now, aws);
            store.get(Key::Twd, now, twd);
        }
        if (Cfg.headComp || h.have() || !std::isnan(sog)) {
            JsonObject d = o["hdg"].to<JsonObject>();
            d["on"] = Cfg.headComp;                             // compensando (el acimut del evento es verdadero)
            d["dec"] = round(declination() * 10) / 10;          // declinacion que se suma al rumbo magnetico
            if (!std::isnan(sog)) d["sog"] = round(sog * 10) / 10;
            if (h.have()) {
                d["v"] = round(h.heading() * 10) / 10;
                d["age"] = h.ageS(now);
                if (h.stale(now)) d["old"] = true;
            }
        }
        if (std::isnan(awa) && std::isnan(twd)) return;
        JsonObject w = o["wind"].to<JsonObject>();              // windInfo (rc_api.h) lo completa con la proteccion
        if (!std::isnan(awa)) {
            double a = std::fmod(awa, 360.0);
            if (a > 180) a -= 360; else if (a <= -180) a += 360;
            w["awa"] = round(a);
            if (!std::isnan(aws)) w["aws"] = round(aws * KN_MS * 10) / 10;
        }
        if (!std::isnan(twd)) w["wd"] = (int)lround(std::fmod(std::fmod(twd, 360.0) + 360.0, 360.0));
    }

    GpsView gpsView() {
        GpsView g;
        const uint32_t now = millis();
        if (gpsOn || on || canOn) {
            g.src = gpsOn ? "u-blox" : (canOn && store.source(Key::Lat, now) == Source::Can) ? "NMEA 2000" : "red";
            double la, lo, v;
            if (store.get(Key::Lat, now, la) && store.get(Key::Lon, now, lo)) {
                if (heldValid) { la = heldLat; lo = heldLon; }          // la que usa la caja (con el filtro de parado)
                g.lat = la; g.lon = lo;
            }
            if (store.get(Key::Altitude, now, v)) g.alt = v;
            if (store.get(Key::SatsUsed, now, v)) g.sats = (int)v;
            g.held = held();
        } else if (Cfg.lat != 0 || Cfg.lon != 0) { g.lat = Cfg.lat; g.lon = Cfg.lon; }
        return g;
    }

    std::string clockText() {
        const tsync::Status ts = tsync::status();
        char t[64];
        if (ts.source == plotter::TimeSource::None) snprintf(t, sizeof t, "%s", time(nullptr) > 1767225600 ? "hora sin fuente" : "sin hora");
        else if (ts.ageS < 120) snprintf(t, sizeof t, "%s ahora", plotter::timeSourceName(ts.source));
        else if (ts.ageS < 7200) snprintf(t, sizeof t, "%s hace %lu min", plotter::timeSourceName(ts.source), (unsigned long)(ts.ageS / 60));
        else snprintf(t, sizeof t, "%s hace %lu h", plotter::timeSourceName(ts.source), (unsigned long)(ts.ageS / 3600));
        std::string s = t;
        const std::string r = Rtc::summary();
        if (!r.empty()) s += " · " + r;
        return s;
    }
}

#else

namespace Lan {
    void begin() {}
    void loop() {}
    bool position(double& lat, double& lon) { lat = Cfg.lat; lon = Cfg.lon; return Cfg.lat != 0 || Cfg.lon != 0; }
    bool held() { return false; }
    double declination() { return Cfg.headVar; }
    void info(JsonObject) {}
    void posExtra(JsonObject) {}
    GpsView gpsView() { GpsView g; if (Cfg.lat != 0 || Cfg.lon != 0) { g.lat = Cfg.lat; g.lon = Cfg.lon; } return g; }
    std::string clockText() { return std::string(); }
}

#endif
