/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Bus CAN de la LCD-7 / LCD-7B (TWAI del ESP32-S3 en GPIO 20 TX / 19 RX, transceptor de la placa; EXIO5 del expansor
// elige CAN en lugar del USB nativo). Solo escucha (no confirma tramas ni manda nada): NMEA 2000 a 250 kbit/s para la red
// local (src/lan.cpp: rumbo, viento, posición y hora del barco).
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Can {
    typedef void (*FrameFn)(uint32_t id, const uint8_t* d, int len, void* ctx);
    bool begin();                       // con can.on; false si la placa no tiene CAN o no arranca
    bool on();
    int  poll(FrameFn fn, void* ctx);   // tramas extendidas recibidas desde la última vez (como mucho 64)
    void info(JsonObject o);            // "can":{"frames","errors","state"}
}
