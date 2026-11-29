/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Mando del rotor: control directo (reles / puente H + potenciometro por ADC o ADS1115) o pasarela serie a un controlador
// (GS-232A/B, EasyComm II, Rot2Prog). Todo lo demas (rotctld, BLE, USB, SPP, APRS) habla con Drv::rotor().
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include "rc_common.h"
#include "rc_wind.h"
#include "rc_anemo.h"
#include "rc_heading.h"
#include "rc_attitude.h"
#include "rc_sky.h"
#include "rc_ibp.h"
#include "rc_hab.h"
#include "rc_sweep.h"

namespace Drv {
    void        begin();
    void        loop();
    RC::Rotor&  rotor();
    const char* name();
    void        raw(JsonObject o);
    void        posExtra(JsonObject o);
    bool        calibrate(const char* axis, const char* pt, double deg, std::string& err);
    bool        setHere(const char* axis, double deg, std::string& err);
    void        clearFault();
    void        allOff();                       // salidas a reposo (fallo, reinicio)
    uint8_t     fault();                        // F_WIND si esta aparcado por viento (y no hay otro fallo)
    RC::WindGuard& wind();                      // proteccion por viento (Drv::rotor() ya la respeta)
    void        windConfig();                   // copia wind.* de la configuracion
    RC::HeadingRotor& heading();                // compensacion del rumbo (rotor en un barco o un coche; src/lan.cpp le da el rumbo)
    RC::IbpTarget& ibp();                       // objetivo «ibp» del seguimiento (balizas del NCDXF)
    RC::HabTarget& hab();                       // objetivo «hab»: globo por sus balizas APRS
    RC::MoveTarget* mover(int target);          // objetivos moviles: hab, aprs, ais, adsb (nullptr el resto)
    void        aisFix(uint32_t mmsi, const char* name, double lat, double lon, double altM);   // AIS de la red / NMEA 2000 (lat NAN = solo nombre)
    void        sbsLine(const std::string& line);   // ADS-B: linea SBS de fr24feed / dump1090 / readsb
    RC::ObjTable* objects(int target);          // lo oido de cada clase (aprs, ais, adsb) para elegir a quien seguir
    void        objPut(int target, const std::string& id, const char* name, double lat, double lon, double alt, int64_t t,
                       const char* src, const char* sym = "");   // a la lista (y al objetivo si es el que se sigue)
    void        habConfig();                    // copia hab.* de la configuracion
    void        habFrame(const std::string& frame, const char* src);   // baliza APRS oida (LoRa)
    RC::SignalSweep& sweep();                   // barrido de señal / auto-pico con el S-meter del CAT
    RC::AttitudeRotor& attitude();              // compensacion de actitud (escora / cabeceo / giro del mastil, de una IMU por la orden "att")
    RC::SkyRotor& sky();                        // seguir el sol o la luna (por fuera de todo: Drv::rotor() es este)
    bool        skyStart(int target, std::string& err);   // con la posicion de la estacion (Lan::position) y la hora del sistema
    void        setAnemoLocal(bool lanMeasured); // viento medido por la red: el tiempo de la app ("wx") deja de contar
}
