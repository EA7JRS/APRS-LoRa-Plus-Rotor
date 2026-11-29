/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Receptores de trafico en la red, para las listas de los botones AIS y ADS-B y para seguir un barco o un avion:
//  - AIS: NMEA (!AIVDM / !AIVDO), o ya decodificado en JSON (JSON_FULL de AIS-catcher), de AIS-catcher, AIS dispatcher (AISHub), OpenCPN... por TCP (cliente de ais.host:ais.port)
//    y / o por UDP (escucha en ais.udp).
//  - ADS-B: SBS-1 / BaseStation (puerto 30003) de fr24feed (Flightradar24), dump1090, readsb... por TCP (adsb.host:adsb.port).
// Conectados siempre que haya direccion y red; reintento cada 10 s.
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Traffic {
    void begin();
    void loop();
    void info(JsonObject o);                // "ais":{"host","up","udp","lines"}, "adsb":{"host","up","lines"}
}
