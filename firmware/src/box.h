/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Sensores de la caja (placas con pantalla): IMU QMI8658 como inclinómetro (C5-LCD-3.5, AMOLED-2.41), temperatura y
// humedad SHTC3 (C5) y batería (AXP2101 en la C5; tensión por GPIO17 en la AMOLED). Lo que no tiene la placa, vacío.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>

namespace Box {
    void   begin();                     // con el I2C de la placa en marcha (después de LcdHw::begin)
    void   loop();
    bool   imuOk();
    double elevation();                 // ángulo del eje imu.axis sobre la horizontal (sensor 3 de la elevación); NaN sin dato
    void   info(JsonObject o);          // info.box: {"imu":{"roll","pitch","el"},"temp","rh","bat":{"mv","pct","chg","usb"}}
    std::string batText();              // pantalla: "3,95 V · 78 % · cargando" ("" sin batería que leer)
    std::string envText();              // "31,2 °C · 45 %" ("" sin SHTC3)
    std::string tiltText();             // escora / cabeceo de la placa: "1,2° / -0,4° · base" ("" sin IMU)
}
