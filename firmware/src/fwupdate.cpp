/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "fwupdate.h"
#include "board.h"
#include "config.h"
#include "rc_version.h"

#if ROTOR_ESP32 && ROTOR_HAS_WIFI && !defined(ROTOR_NO_FWNET)

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include "drivers.h"
#include "net.h"
#include "services.h"

#ifndef ROTOR_OTA_BASE
    #define ROTOR_OTA_BASE "https://aprsloraplus.com/rotor/"   // el instalador web (GitHub Pages del tracker, dominio propio)
#endif

namespace FwUpd {

    enum St { IDLE, CHECKING, UPTODATE, AVAILABLE, DOWNLOADING, VERIFYING, DONE, ERR };
    static const char* const ST_NAME[] = { "idle", "checking", "uptodate", "available", "downloading", "verifying", "done", "error" };
    static volatile St st = IDLE;
    static volatile int pct = 0;
    static String newVer, url, sha, msg;
    static size_t size = 0;
    static SemaphoreHandle_t lock = nullptr;
    static bool busy = false;

    bool supported() { return esp_ota_get_next_update_partition(nullptr) != nullptr; }

    static void setErr(const char* m) {
        xSemaphoreTake(lock, portMAX_DELAY); msg = m; st = ERR; xSemaphoreGive(lock);
        logf("actualizacion: %s\n", m);
    }

    static void beginHttp(HTTPClient& http, WiFiClientSecure& tls, const String& u) {
        tls.setInsecure();                              // cifrado; el firmware se comprueba con su SHA-256
        http.setConnectTimeout(8000);
        http.setTimeout(15000);
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        http.setUserAgent("APRS-LoRa-Plus-Rotor/" ROTOR_VERSION);
        http.begin(tls, u);
    }

    static void checkTask(void*) {
        WiFiClientSecure tls;
        HTTPClient http;
        beginHttp(http, tls, String(ROTOR_OTA_BASE "ota/") + ROTOR_BOARD + ".json");
        const int code = http.GET();
        if (code != 200) { http.end(); setErr(code == 404 ? "no hay firmware publicado para esta placa" : ("sin respuesta del servidor (" + String(code) + ")").c_str()); busy = false; vTaskDelete(nullptr); return; }
        JsonDocument d;
        const DeserializationError e = deserializeJson(d, http.getStream());
        http.end();
        if (e) { setErr("manifiesto no válido"); busy = false; vTaskDelete(nullptr); return; }
        String v = d["version"] | "", u = d["url"] | "", h = d["sha256"] | "";
        const size_t n = d["size"] | 0;
        if (!v.length() || !u.length() || h.length() != 64 || !n) { setErr("manifiesto incompleto"); busy = false; vTaskDelete(nullptr); return; }
        if (!u.startsWith("http")) u = String(ROTOR_OTA_BASE) + u;   // relativa al instalador
        xSemaphoreTake(lock, portMAX_DELAY);
        newVer = v; url = u; sha = h; size = n; msg = "";
        st = RC::versionCmp(v.c_str(), ROTOR_VERSION) > 0 ? AVAILABLE : UPTODATE;
        xSemaphoreGive(lock);
        logf("actualizacion: publicada %s, instalada %s\n", v.c_str(), ROTOR_VERSION);
        busy = false;
        vTaskDelete(nullptr);
    }

    static void installTask(void*) {
        String u, h; size_t n;
        xSemaphoreTake(lock, portMAX_DELAY); u = url; h = sha; n = size; st = DOWNLOADING; pct = 0; xSemaphoreGive(lock);
        if (n > esp_ota_get_next_update_partition(nullptr)->size) { setErr("no cabe en la ranura de actualización"); busy = false; vTaskDelete(nullptr); return; }
        WiFiClientSecure tls;
        HTTPClient http;
        beginHttp(http, tls, u);
        const int code = http.GET();
        if (code != 200) { http.end(); setErr(("no se pudo bajar el firmware (" + String(code) + ")").c_str()); busy = false; vTaskDelete(nullptr); return; }
        Drv::allOff();                                  // el rotor quieto mientras se graba
        if (!Update.begin(n)) { http.end(); setErr("no se pudo empezar a grabar"); busy = false; vTaskDelete(nullptr); return; }
        mbedtls_sha256_context c;
        mbedtls_sha256_init(&c);
        (void)mbedtls_sha256_starts(&c, 0);
        WiFiClient* s = http.getStreamPtr();
        static uint8_t buf[4096];
        size_t got = 0;
        uint32_t last = millis();
        while (got < n) {
            const int av = s->available();
            if (av <= 0) {
                if (!s->connected() || millis() - last > 20000) break;
                delay(5);
                continue;
            }
            const int r = s->readBytes(buf, std::min((size_t)av, std::min(sizeof(buf), n - got)));
            if (r <= 0) continue;
            (void)mbedtls_sha256_update(&c, buf, r);
            if (Update.write(buf, r) != (size_t)r) break;
            got += r;
            last = millis();
            pct = (int)(got * 100 / n);
        }
        http.end();
        uint8_t dig[32];
        (void)mbedtls_sha256_finish(&c, dig);
        mbedtls_sha256_free(&c);
        if (got != n) { Update.abort(); setErr("descarga cortada"); busy = false; vTaskDelete(nullptr); return; }
        st = VERIFYING;
        char hex[65];
        for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", dig[i]);
        if (!h.equalsIgnoreCase(hex)) { Update.abort(); setErr("SHA-256 distinto: no se instala"); busy = false; vTaskDelete(nullptr); return; }
        if (!Update.end(true)) { setErr("no se pudo activar el firmware nuevo"); busy = false; vTaskDelete(nullptr); return; }
        st = DONE;
        logf("actualizacion: %s instalada, reiniciando\n", newVer.c_str());
        requestReboot(2000);
        busy = false;
        vTaskDelete(nullptr);
    }

    static bool start(TaskFunction_t f, const char* name, St first) {
        if (!lock) lock = xSemaphoreCreateMutex();
        if (busy || !supported() || WiFi.status() != WL_CONNECTED) return false;
        busy = true;
        const St before = st;
        xSemaphoreTake(lock, portMAX_DELAY); st = first; msg = ""; xSemaphoreGive(lock);
        if (xTaskCreate(f, name, 12288, nullptr, 1, nullptr) != pdPASS) { st = before; busy = false; return false; }
        return true;
    }

    bool check() { return start(checkTask, "fwcheck", CHECKING); }

    bool install() {
        if (st != AVAILABLE) return false;
        return start(installTask, "fwinstall", DOWNLOADING);
    }

    void status(JsonObject o) {
        if (!lock) lock = xSemaphoreCreateMutex();
        xSemaphoreTake(lock, portMAX_DELAY);
        o["st"] = ST_NAME[st];
        o["cur"] = ROTOR_VERSION;
        if (newVer.length()) o["new"] = newVer.c_str();
        if (st == DOWNLOADING) o["pct"] = (int)pct;
        if (msg.length()) o["msg"] = msg.c_str();
        o["net"] = WiFi.status() == WL_CONNECTED;
        xSemaphoreGive(lock);
    }
}

#else

namespace FwUpd {
    bool supported() { return false; }
    bool check() { return false; }
    bool install() { return false; }
    void status(JsonObject o) { o["st"] = "idle"; }
}

#endif
