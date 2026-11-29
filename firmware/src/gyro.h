/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Giroscopios junto a la antena (la placa va lejos, en la estacion): base (mastil) y cabeza (en la antena). Por NMEA 2000
// (PGN 127257 / 127251, nodos XIAO + BNO085; con can.on) o por RS485 Modbus (IMU WitMotion). Nucleo en rc_gyro.h.
//  - Base + compas: rumbo suave y rapido y velocidad de giro -> RC::HeadingRotor apunta adelantado y cada 200 ms.
//  - Cabeza - base: acimut real de la antena -> RC::Gyro::HoldRotor la sujeta contra el viento (fallo SLIP si no puede).
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include "rc_gyro.h"

namespace Gyro {
    void begin();                                   // despues de Drv::begin
    void loop();
    void canFrame(uint32_t id, const uint8_t* d, int len);   // tramas del CAN (src/lan.cpp)
    bool steering(uint32_t now);                    // la base manda el rumbo: src/lan.cpp solo le da el compas
    void compass(double hdgTrue, uint32_t now);     // rumbo verdadero de la red (HDT, o HDG + declinacion)
    void posExtra(JsonObject o);                    // "gyro" del evento pos
    void info(JsonObject o);                        // "gyro" de info (contadores)
    bool zero(std::string& err);                    // la antena esta donde dice el rotor: cero de la cabeza
    RC::Gyro::HoldRotor& hold();
}
