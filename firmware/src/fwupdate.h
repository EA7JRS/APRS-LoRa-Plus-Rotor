/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Actualizar el firmware desde la red (WebUI > Avanzado > Buscar actualización, orden «fw»): lee
// https://ea7jrs.github.io/APRS-LoRa-Plus/rotor/ota/<placa>.json (lo publica la release con el instalador web), baja el
// firmware.bin, comprueba tamaño y SHA-256, lo graba en la otra ranura y reinicia. En una tarea aparte: el rotor sigue
// atendido mientras baja (se para al empezar a grabar).
#include <Arduino.h>
#include <ArduinoJson.h>

namespace FwUpd {
    bool supported();                 // ESP32 con WiFi y segunda ranura OTA (no las de 4 MB)
    bool check();                     // buscar (en segundo plano); false si ya está ocupado o no se puede
    bool install();                   // bajar e instalar la versión encontrada
    void status(JsonObject o);        // {"st":"idle|checking|uptodate|available|downloading|verifying|done|error","cur","new","pct","msg"}
}
