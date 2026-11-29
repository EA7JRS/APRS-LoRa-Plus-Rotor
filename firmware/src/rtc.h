/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Reloj de la placa (PCF85063 en ESP32-C5-Touch-LCD-3.5 y ESP32-S3-Touch-AMOLED-2.41, ROTOR_HAS_RTC): al arrancar pone la
// hora del sistema con él (fuente RTC, la última de tsync: la de GPS o NTP manda); cuando GPS o NTP ponen la hora, la
// guarda en el RTC (al cambiar y como mucho una vez por hora). Sin RTC, todo vacío.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>

namespace Rtc {
    void begin();                       // con el I2C ya en marcha (después de LcdHw::begin)
    void loop();
    bool present();                     // el chip contesta
    void info(JsonObject clock);        // info.clock.rtc: { chip, ok, set }
    std::string summary();              // pantalla: "bien", "sin hora (pila)", "" sin RTC
}
