/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "net.h"
#include "board.h"

#if !ROTOR_HAS_WIFI

namespace Net {
    void begin() {}
    void loop() {}
    std::string ip() { return ""; }
    bool up() { return false; }
    std::string host() { return ""; }
    void info(JsonObject) {}
}

#else

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#if ROTOR_ESP32
    #include <ESPmDNS.h>
#else
    #include <LEAmDNS.h>
#endif
#include "config.h"
#include "drivers.h"
#include "services.h"
#include "cat.h"
#include "rc_rigctld.h"
#include "web_page.h"
#include "sdlog.h"

namespace Net {

    static const int ROT_CLIENTS = 4, API_CLIENTS = 3, RIG_CLIENTS = 3;

    static WebServer        web(80);
    static HTTPUpdateServer updater;
    static WiFiServer*      rotSrv = nullptr;
    static WiFiServer*      apiSrv = nullptr;
    static WiFiClient       rotCli[ROT_CLIENTS];
    static RC::RotctlSession rotSess[ROT_CLIENTS];
    static WiFiServer*      rigSrv = nullptr;
    static WiFiClient       rigCli[RIG_CLIENTS];
    static RC::RigctlSession rigSess[RIG_CLIENTS];
    static WiFiClient       apiCli[API_CLIENTS];
    static ApiClient        apiSess[API_CLIENTS];
    static bool             started = false, apMode = false, mdnsOk = false, rescue = false;
    static uint32_t         staSince = 0;
    [[maybe_unused]] static uint32_t staRetry = 0;
    static std::string      webPass;

    bool up() { return apMode || WiFi.status() == WL_CONNECTED; }

    std::string ip() {
        if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString().c_str();   // la red de casa manda
        if (apMode) return WiFi.softAPIP().toString().c_str();
        return "";
    }

    // Nombre en la red (DHCP y mDNS, «aprs-rotor.local»): el de la configuración en minúsculas, sin espacios ni signos
    std::string host() {
        std::string h;
        for (char c : Cfg.name) {
            if (isalnum((unsigned char)c)) h += (char)tolower((unsigned char)c);
            else if (!h.empty() && h.back() != '-') h += '-';
        }
        while (!h.empty() && h.back() == '-') h.pop_back();
        return h.empty() ? std::string("aprs-rotor") : h;
    }

    // Para la WebUI (Conectividad) y la app: cómo está la WiFi
    void info(JsonObject o) {
        JsonObject w = o["wifi"].to<JsonObject>();
        w["host"] = host() + ".local";
        if (Cfg.wifiMode == 0) { w["mode"] = "off"; return; }
        const bool sta = WiFi.status() == WL_CONNECTED;
        w["mode"] = sta && apMode ? "sta+ap" : sta ? "sta" : apMode ? "ap" : "connecting";
        if (sta) { w["ssid"] = WiFi.SSID().c_str(); w["rssi"] = (int)WiFi.RSSI(); w["ip"] = WiFi.localIP().toString().c_str(); }
        if (apMode) { w["ap"] = WiFi.softAPSSID().c_str(); w["apIp"] = WiFi.softAPIP().toString().c_str(); }
        if (rescue) w["rescue"] = true;
    }

    static void mdnsStart() {
    #if ROTOR_ESP32
        if (mdnsOk) MDNS.end();
    #endif
        mdnsOk = MDNS.begin(host().c_str());
        if (mdnsOk) {
            MDNS.addService("http", "tcp", 80);
            if (Cfg.rotctld) MDNS.addService("rotctld", "tcp", Cfg.rotctldPort);
            if (Cat::engine() && Cfg.rigctld) MDNS.addService("rigctld", "tcp", Cfg.rigctldPort);
            MDNS.addService("aprsrotor", "tcp", Cfg.apiPort);
        }
    }

    static bool authOk() {
        if (Cfg.pin.empty()) return true;
        if (web.authenticate(Cfg.webUser.c_str(), webPass.c_str())) return true;
        web.requestAuthentication(BASIC_AUTH, "APRS LoRa+ Rotor");
        return false;
    }

    static void handleApi() {
        if (!authOk()) return;
        const String body = web.arg("plain");
        RC::ApiSession s;
        s.authed = true;                       // ya autenticado por HTTP
        std::vector<std::string> out;
        std::string line;
        for (size_t i = 0; i <= body.length(); i++) {
            const char c = i < body.length() ? body[i] : '\n';
            if (c == '\n') { if (!line.empty()) s.handle(line, ApiHost, out); line.clear(); }
            else if (c != '\r' && line.size() < 1024) line += c;
        }
        std::string r = "[";
        for (size_t i = 0; i < out.size(); i++) { if (i) r += ','; r += out[i]; }
        r += "]";
        web.send(200, "application/json", r.c_str());
    }

    static void startServices() {
        if (started) return;
        started = true;
        webPass = Cfg.webPass.empty() ? Cfg.pin : Cfg.webPass;
        web.on("/", HTTP_GET, []() { if (authOk()) web.send(200, "text/html", WEB_PAGE); });
        web.on("/api", HTTP_POST, handleApi);
    #if ROTOR_HAS_SD
        // Registro de movimientos de la microSD: /sd (lista) y /sd?f=AAAA-MM-DD.csv (descarga)
        web.on("/sd", HTTP_GET, []() {
            if (!authOk()) return;
            if (web.hasArg("f")) {
                File f;
                if (!SdLog::webOpen(web.arg("f"), f)) { web.send(404, "text/plain", "not found"); return; }
                web.sendHeader("Content-Disposition", String("attachment; filename=\"rotor-") + web.arg("f") + "\"");
                web.streamFile(f, "text/csv");
                f.close();
                return;
            }
            String h;
            SdLog::webList(h);
            web.send(200, "text/html", h);
        });
    #endif
    #if ROTOR_ESP32
        // Redes WiFi a la vista (WebUI > Conectividad > Buscar redes)
        web.on("/scan", HTTP_GET, []() {
            if (!authOk()) return;
            const int n = WiFi.scanNetworks();
            JsonDocument d;
            JsonArray a = d.to<JsonArray>();
            for (int i = 0; i < n && i < 30; i++) {
                JsonObject e = a.add<JsonObject>();
                e["ssid"] = WiFi.SSID(i).c_str(); e["rssi"] = (int)WiFi.RSSI(i); e["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
            }
            WiFi.scanDelete();
            std::string out;
            serializeJson(d, out);
            web.send(200, "application/json", out.c_str());
        });
    #endif
        web.onNotFound([]() { web.send(404, "text/plain", "not found"); });
        updater.setup(&web, "/update", Cfg.webUser.c_str(), webPass.c_str());
        web.begin();
        if (Cfg.rotctld) { rotSrv = new WiFiServer(Cfg.rotctldPort); rotSrv->begin(); rotSrv->setNoDelay(true); }
        if (Cat::engine() && Cfg.rigctld) { rigSrv = new WiFiServer(Cfg.rigctldPort); rigSrv->begin(); rigSrv->setNoDelay(true); }
        apiSrv = new WiFiServer(Cfg.apiPort);
        apiSrv->begin();
        apiSrv->setNoDelay(true);
        mdnsStart();
        Board::startNtp(Cfg.ntp.c_str());
        logf("red lista: %s\n", ip().c_str());
    }

    static void startAp() {
        WiFi.mode(WIFI_AP);
        WiFi.softAP(Cfg.name.c_str(), Cfg.apPass.c_str());
        apMode = true;
        logf("punto de acceso %s (%s)\n", Cfg.name.c_str(), WiFi.softAPIP().toString().c_str());
        startServices();
    }

    // Sin la red de casa a los 30 s: punto de acceso de rescate, pero se sigue buscando la red de casa (AP + STA). Cuando
    // vuelve (el router arranca más tarde que la caja tras un corte de luz), la caja entra en ella y se apaga el punto de acceso.
    static void startRescue() {
    #if ROTOR_ESP32
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(Cfg.name.c_str(), Cfg.apPass.c_str());
        apMode = true; rescue = true; staRetry = millis();
        logf("sin la red %s: punto de acceso de rescate %s (%s); se sigue buscando la red\n", Cfg.ssid.c_str(), Cfg.name.c_str(),
             WiFi.softAPIP().toString().c_str());
        startServices();
    #else
        startAp();
    #endif
    }

    void begin() {
        if (Cfg.wifiMode == 0) { WiFi.mode(WIFI_OFF); return; }
        if (Cfg.wifiMode == 2 || Cfg.ssid.empty()) { startAp(); return; }
        WiFi.setHostname(host().c_str());       // nombre en el router (DHCP); antes de WiFi.mode() en arduino-esp32 3.x
        WiFi.mode(WIFI_STA);
    #if ROTOR_ESP32
        WiFi.setAutoReconnect(true);
    #endif
        WiFi.begin(Cfg.ssid.c_str(), Cfg.pass.c_str());
        staSince = millis();
    }

    template <int N, typename S>
    static void accept(WiFiServer* srv, WiFiClient (&cli)[N], S (&sess)[N]) {
        if (!srv) return;
        WiFiClient c = srv->accept();
        if (!c) return;
        for (int i = 0; i < N; i++) {
            if (!cli[i] || !cli[i].connected()) {
                cli[i].stop();
                cli[i] = c;
                cli[i].setNoDelay(true);
                sess[i].reset();
                return;
            }
        }
        c.stop();                              // lleno
    }

    void loop() {
        if (Cfg.wifiMode == 0) return;
        if (!apMode) {
            if (WiFi.status() == WL_CONNECTED) startServices();
            else if (!started && millis() - staSince > 30000) startRescue();   // sin red: punto de acceso de rescate
        }
    #if ROTOR_ESP32
        else if (rescue) {
            if (WiFi.status() == WL_CONNECTED) {
                if (WiFi.softAPgetStationNum() == 0) {           // en la red de casa y nadie en el AP: se apaga el AP
                    WiFi.softAPdisconnect(true);
                    WiFi.mode(WIFI_STA);
                    apMode = false; rescue = false;
                    logf("en la red %s: %s (%s.local)\n", Cfg.ssid.c_str(), WiFi.localIP().toString().c_str(), host().c_str());
                    mdnsStart();
                    Board::startNtp(Cfg.ntp.c_str());
                }
            } else if (WiFi.softAPgetStationNum() == 0 && millis() - staRetry > 120000) {
                staRetry = millis();                             // otro intento (sin nadie en el AP: buscar cambia el canal)
                WiFi.begin(Cfg.ssid.c_str(), Cfg.pass.c_str());
            }
        }
    #endif
        if (!started) return;
        web.handleClient();
    #if ROTOR_RP2
        if (mdnsOk) MDNS.update();
    #endif
        RC::Rotor& rot = Drv::rotor();
        accept(rotSrv, rotCli, rotSess);
        accept(apiSrv, apiCli, apiSess);
        accept(rigSrv, rigCli, rigSess);
        char buf[128];
        if (RC::CatEngine* rig = Cat::engine()) {
            for (int i = 0; i < RIG_CLIENTS; i++) {
                WiFiClient& c = rigCli[i];
                if (!c || !c.connected()) continue;
                while (c.available()) {
                    const int n = c.read((uint8_t*)buf, sizeof(buf));
                    if (n <= 0) break;
                    std::string out;
                    const bool close = rigSess[i].feed(buf, n, *rig, out);
                    if (!out.empty()) c.write((const uint8_t*)out.data(), out.size());
                    if (close) { c.stop(); break; }
                }
            }
        }
        for (int i = 0; i < ROT_CLIENTS; i++) {
            WiFiClient& c = rotCli[i];
            if (!c || !c.connected()) continue;
            while (c.available()) {
                const int n = c.read((uint8_t*)buf, sizeof(buf));
                if (n <= 0) break;
                std::string out;
                const bool close = rotSess[i].feed(buf, n, rot, out);
                if (!out.empty()) c.write((const uint8_t*)out.data(), out.size());
                if (close) { c.stop(); break; }
            }
        }
        for (int i = 0; i < API_CLIENTS; i++) {
            WiFiClient& c = apiCli[i];
            if (!c || !c.connected()) continue;
            std::vector<std::string> out;
            while (c.available()) {
                const int n = c.read((uint8_t*)buf, sizeof(buf));
                if (n <= 0) break;
                apiSess[i].feed(buf, n, out);
            }
            apiSess[i].tick(out);
            for (auto& l : out) { c.write((const uint8_t*)l.data(), l.size()); c.write('\n'); }
        }
    }
}

#endif
