/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "aprsfi.h"
#include "board.h"
#include "config.h"

#if ROTOR_HAS_LAN && !defined(ROTOR_NO_FWNET)

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <vector>
#include "drivers.h"
#include "net.h"

namespace AprsFi {
    struct Hit { std::string call, sym; double lat, lon, alt; int64_t t; };
    static SemaphoreHandle_t lock = nullptr;
    static std::vector<Hit> got;               // de la tarea al bucle
    static volatile bool busy = false;
    static std::string   q, err;
    static int           found = -1;

    static bool okCall(char c) { return isalnum((unsigned char)c) || c == '-' || c == ',' || c == '/'; }

    static void task(void*) {
        WiFiClientSecure tls;
        HTTPClient http;
        tls.setInsecure();                      // cifrado; solo se leen posiciones
        http.setConnectTimeout(8000);
        http.setTimeout(10000);
        http.setUserAgent("APRS-LoRa-Plus-Rotor/" ROTOR_VERSION " (+https://github.com/EA7JRS)");
        std::string u = "https://api.aprs.fi/api/get?what=loc&format=json&name=" + q + "&apikey=" + Cfg.aprsfiKey;
        http.begin(tls, u.c_str());
        const int code = http.GET();
        std::string e;
        std::vector<Hit> hits;
        if (code != 200) e = "aprs.fi: HTTP " + std::to_string(code);
        else {
            JsonDocument d;
            if (deserializeJson(d, http.getStream())) e = "aprs.fi: respuesta no valida";
            else if (strcmp(d["result"] | "", "ok") != 0) e = std::string("aprs.fi: ") + (d["description"] | "error");
            else for (JsonVariantConst x : d["entries"].as<JsonArrayConst>()) {   // los numeros llegan como texto
                Hit h;
                h.call = x["name"] | "";
                h.lat = atof(x["lat"] | ""); h.lon = atof(x["lng"] | "");
                const char* a = x["altitude"] | "";
                h.alt = a[0] ? atof(a) : NAN;
                h.t = atoll(x["lasttime"] | (x["time"] | "0"));
                h.sym = x["symbol"] | "";
                if (!h.call.empty() && (h.lat != 0 || h.lon != 0)) hits.push_back(h);
            }
        }
        http.end();
        xSemaphoreTake(lock, portMAX_DELAY);
        err = e; found = e.empty() ? (int)hits.size() : -1;
        for (auto& h : hits) got.push_back(h);
        xSemaphoreGive(lock);
        if (!e.empty()) logf("%s\n", e.c_str()); else logf("aprs.fi: %s -> %d\n", q.c_str(), (int)hits.size());
        busy = false;
        vTaskDelete(nullptr);
    }

    bool start(const char* s, std::string& e) {
        if (!lock) lock = xSemaphoreCreateMutex();
        if (Cfg.aprsfiKey.empty()) { e = "no aprsfi.key"; return false; }
        if (busy) { e = "busy"; return false; }
        if (!Net::up() || WiFi.status() != WL_CONNECTED) { e = "no internet"; return false; }
        std::string w;
        for (const char* p = s; *p && w.size() < 200; p++) { const char c = (char)toupper((unsigned char)*p); if (c == ' ') continue; if (!okCall(c)) { e = "q"; return false; } w += c; }
        if (w.empty()) { e = "q"; return false; }
        busy = true; q = w; err.clear(); found = -1;
        if (xTaskCreate(task, "aprsfi", 8192, nullptr, 1, nullptr) != pdPASS) { busy = false; e = "no task"; return false; }
        return true;
    }

    void loop() {
        if (!lock) return;
        std::vector<Hit> h;
        xSemaphoreTake(lock, portMAX_DELAY); h.swap(got); xSemaphoreGive(lock);
        for (const auto& x : h) Drv::objPut(RC::SKY_APRS, x.call, "", x.lat, x.lon, x.alt, x.t, "aprs.fi", x.sym.c_str());
    }

    void info(JsonObject o) {
        if (Cfg.aprsfiKey.empty() || !lock) return;
        JsonObject a = o["aprsfi"].to<JsonObject>();
        xSemaphoreTake(lock, portMAX_DELAY);
        a["busy"] = (bool)busy;
        if (!q.empty()) a["q"] = q;
        if (found >= 0) a["found"] = found;
        if (!err.empty()) a["err"] = err;
        xSemaphoreGive(lock);
    }
}
#else
namespace AprsFi {
    bool start(const char*, std::string& e) { e = "no aprs.fi"; return false; }
    void loop() {}
    void info(JsonObject) {}
}
#endif
