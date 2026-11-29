/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "can.h"
#include "board.h"
#include "config.h"

#ifndef ROTOR_HAS_CAN
    #define ROTOR_HAS_CAN 0
#endif

#if ROTOR_HAS_CAN
// Controlador TWAI de ESP-IDF (el de siempre; en IDF 5.5 convive con el nuevo esp_twai)
#pragma GCC diagnostic ignored "-Wcpp"
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#include <driver/twai.h>
#include "exio.h"

#ifndef CAN_TX
    #define CAN_TX 20
#endif
#ifndef CAN_RX
    #define CAN_RX 19
#endif
#ifndef CAN_SEL_EXIO
    #define CAN_SEL_EXIO 5              // EXIO5: bajo = USB nativo, alto = CAN (comparten las patillas 19 / 20)
#endif

namespace Can {
    static bool     running = false;
    static uint32_t frames = 0;

    bool begin() {
        if (!Cfg.canOn) return false;
        Exio::output(CAN_SEL_EXIO);
        Exio::write(CAN_SEL_EXIO, true);                    // el USB nativo deja de funcionar: queda la WiFi
        delay(10);
        // Con los giroscopios por CAN, modo normal: da el acuse de recibo (si el nodo de la antena es el unico otro equipo
        // del bus, sin acuse repetiria cada trama), pero sigue sin mandar nada.
        const bool ack = Cfg.gyroOn && Cfg.gyroSrc == 1;
        twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX, (gpio_num_t)CAN_RX, ack ? TWAI_MODE_NORMAL : TWAI_MODE_LISTEN_ONLY);
        g.rx_queue_len = 64;
        twai_timing_config_t t;
        switch (Cfg.canKbps) {
            case 125:  t = TWAI_TIMING_CONFIG_125KBITS(); break;
            case 500:  t = TWAI_TIMING_CONFIG_500KBITS(); break;
            case 1000: t = TWAI_TIMING_CONFIG_1MBITS(); break;
            default:   t = TWAI_TIMING_CONFIG_250KBITS(); break;
        }
        const twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
        if (twai_driver_install(&g, &t, &f) != ESP_OK) { logf("CAN: no se pudo instalar el controlador\n"); return false; }
        if (twai_start() != ESP_OK) { twai_driver_uninstall(); logf("CAN: no arranca\n"); return false; }
        running = true;
        logf("CAN: %d kbit/s, %s (NMEA 2000); el USB nativo queda apagado\n", Cfg.canKbps, ack ? "acuse sin emitir" : "solo escucha");
        return true;
    }

    bool on() { return running; }

    int poll(FrameFn fn, void* ctx) {
        if (!running) return 0;
        int n = 0;
        twai_message_t m;
        while (n < 64 && twai_receive(&m, 0) == ESP_OK) {
            if (!m.extd || m.rtr) continue;                 // NMEA 2000: identificador de 29 bits
            frames++; n++;
            fn(m.identifier, m.data, m.data_length_code > 8 ? 8 : m.data_length_code, ctx);
        }
        return n;
    }

    void info(JsonObject o) {
        if (!running) return;
        JsonObject c = o["can"].to<JsonObject>();
        c["kbps"] = Cfg.canKbps;
        c["frames"] = frames;
        twai_status_info_t s;
        if (twai_get_status_info(&s) == ESP_OK) {
            c["state"] = s.state == TWAI_STATE_RUNNING ? "running" : s.state == TWAI_STATE_BUS_OFF ? "bus-off" : "stopped";
            c["rxErr"] = s.rx_error_counter;
            c["missed"] = s.rx_missed_count + s.rx_overrun_count;
        }
    }
}
#else
namespace Can {
    bool begin() { return false; }
    bool on() { return false; }
    int  poll(FrameFn, void*) { return 0; }
    void info(JsonObject) {}
}
#endif
