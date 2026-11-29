/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "traffic.h"
#include "board.h"
#include "config.h"
#include "drivers.h"
#include "net.h"

#if ROTOR_HAS_LAN
#include <WiFi.h>
#include <WiFiUdp.h>
#include "nmea.h"
#include "store.h"
#include "rc_hab.h"

using namespace plotter;

namespace Traffic {
    // Un cliente TCP de lineas con reintento
    struct Feed {
        const char* what;
        WiFiClient  cli;
        uint32_t    tryMs = 0, lines = 0;
        bool        was = false;
        template <typename F> void loop(const std::string& host, int port, F onChar) {
            if (host.empty() || !Net::up()) { if (cli.connected()) cli.stop(); was = false; return; }
            const uint32_t now = millis();
            if (!cli.connected()) {
                if (was) { cli.stop(); was = false; logf("%s: %s:%d cerrado\n", what, host.c_str(), port); }
                if (tryMs && now - tryMs < 10000) return;      // cada intento para el bucle hasta 300 ms
                tryMs = now;
                if (!cli.connect(host.c_str(), (uint16_t)port, 300)) return;
                was = true;
                logf("%s: conectado a %s:%d\n", what, host.c_str(), port);
            }
            for (int n = 0; n < 2048 && cli.available(); n++) onChar((char)cli.read());
        }
    };

    static Feed       adsb{"ADS-B"}, ais{"AIS"};
    static std::string sbs;
    static std::string aisTcpLine, aisUdpLine;    // NMEA (!AIVDM) o JSON de AIS-catcher (mas largo que una linea NMEA)
    static Nmea0183   aisTcpNmea, aisUdpNmea;
    static DataStore  aisStore;                     // aparte: lo que diga el receptor AIS no cambia la posicion de la estacion
    static WiFiUDP    udp;
    static bool       udpOn = false;
    static uint32_t   udpLines = 0;

    static void aisLine(Nmea0183& rd, const std::string& l) {
        if (l[0] == '{') {                              // ya decodificado: JSON_FULL de AIS-catcher
            RC::AisJson::Msg m;
            if (RC::AisJson::parse(l, m)) Drv::aisFix(m.mmsi, m.name.c_str(), m.lat, m.lon, m.alt);
            return;
        }
        if (rd.feed(l.c_str(), Source::Tcp, millis(), aisStore) != NmeaResult::Ais) return;
        const AisReport& r = rd.ais();
        if (r.own || !r.mmsi) return;
        Drv::aisFix(r.mmsi, r.hasStatic ? r.name : "", r.hasPos ? r.lat : NAN, r.hasPos ? r.lon : NAN, r.hasAlt ? (double)r.altM : NAN);
    }
    // true con una linea entera en l (sin CR / LF); las de mas de 1500 caracteres se tiran
    static bool push(std::string& l, bool& done, char c) {
        if (done) { l.clear(); done = false; }
        if (c == '\n' || c == '\r') { if (l.empty()) return false; if (l.size() > 1500) { l.clear(); return false; } done = true; return true; }
        if (l.size() <= 1500) l += c;
        return false;
    }
    static bool tcpDone = false, udpDone = false;

    void begin() {}

    void loop() {
        adsb.loop(Cfg.adsbHost, Cfg.adsbPort, [](char c) {
            if (c == '\n') { if (!sbs.empty()) { Drv::sbsLine(sbs); adsb.lines++; } sbs.clear(); }
            else if (c != '\r' && sbs.size() < 200) sbs += c;
        });
        ais.loop(Cfg.aisHost, Cfg.aisPort, [](char c) {
            if (push(aisTcpLine, tcpDone, c)) { ais.lines++; aisLine(aisTcpNmea, aisTcpLine); }
        });
        const bool wantUdp = Cfg.aisUdp > 0 && Net::up();
        if (wantUdp && !udpOn) { udpOn = udp.begin((uint16_t)Cfg.aisUdp); if (udpOn) logf("AIS: escuchando UDP %d\n", Cfg.aisUdp); }
        else if (!wantUdp && udpOn) { udp.stop(); udpOn = false; }
        if (!udpOn) return;
        static uint8_t buf[1536];
        for (int p = 0; p < 8; p++) {                  // un datagrama puede traer varias lineas (o una sin CR / LF)
            if (udp.parsePacket() <= 0) break;
            const int n = udp.read(buf, sizeof buf);
            for (int i = 0; i < n; i++) if (push(aisUdpLine, udpDone, (char)buf[i])) { udpLines++; aisLine(aisUdpNmea, aisUdpLine); }
            if (n > 0 && buf[n - 1] != '\n' && push(aisUdpLine, udpDone, '\n')) { udpLines++; aisLine(aisUdpNmea, aisUdpLine); }
        }
    }

    void info(JsonObject o) {
        if (!Cfg.aisHost.empty() || Cfg.aisUdp > 0) {
            JsonObject a = o["ais"].to<JsonObject>();
            if (!Cfg.aisHost.empty()) { a["host"] = Cfg.aisHost + ":" + std::to_string(Cfg.aisPort); a["up"] = ais.cli.connected(); }
            if (Cfg.aisUdp > 0) a["udp"] = Cfg.aisUdp;
            a["lines"] = ais.lines + udpLines;
        }
        if (!Cfg.adsbHost.empty()) {
            JsonObject a = o["adsb"].to<JsonObject>();
            a["host"] = Cfg.adsbHost + ":" + std::to_string(Cfg.adsbPort); a["up"] = adsb.cli.connected(); a["lines"] = adsb.lines;
        }
    }
}
#else
namespace Traffic {
    void begin() {}
    void loop() {}
    void info(JsonObject) {}
}
#endif
