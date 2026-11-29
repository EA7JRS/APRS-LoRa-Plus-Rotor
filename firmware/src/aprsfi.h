/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// aprs.fi: busca la ultima posicion de uno o varios indicativos (hasta 20, separados por comas) con la API de aprs.fi
// (https://aprs.fi/page/api, clave aprsfi.key de la cuenta del usuario). La API no da «estaciones cerca»: solo por indicativo.
// El resultado entra en la lista APRS (objlist, origen «aprs.fi») y, si se sigue a esa estacion, en el objetivo.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>

namespace AprsFi {
    bool start(const char* q, std::string& err);   // en otra tarea; false = sin clave, sin red u ocupado
    void loop();                                    // pasa lo encontrado a la lista (en el bucle principal)
    void info(JsonObject o);                        // "aprsfi":{"busy","q","found","err"}
}
