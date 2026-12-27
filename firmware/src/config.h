/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor.
 *
 * APRS LoRa+ Rotor is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * APRS LoRa+ Rotor is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with APRS LoRa+ Rotor. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once
// Configuracion del rotor: /rotor_conf.json en LittleFS. Se edita entera desde la WebUI o la app (cfgget / cfgset).
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include "rc_control.h"
#include "rc_aprs.h"
#include "rc_cat.h"
#include "rc_rigmem.h"
#include "board.h"

#define ROTOR_VERSION "5.5.13"            // el mismo numero que el tracker APRS LoRa+ (todos los repositorios del proyecto van a la par)

struct AxisPins {
    int  pinA      = -1;    // reles: CW / UP. Puente H: IN1 (PWM)
    int  pinB      = -1;    // reles: CCW / DOWN. Puente H: IN2 (PWM)
    int  pinPwm    = -1;    // velocidad por PWM (G-2800, DC con control de velocidad); -1 = sin velocidad
    int  sensor    = 0;     // 0 = ADC de la placa, 1 = ADS1115 (I2C), 2 = sin sensor (solo manual)
    int  adcPin    = -1;
    int  adsChannel = 0;
};

struct RotorConfig {
    std::string name = "APRS-Rotor";        // nombre en la red (mDNS), en Bluetooth y en la WebUI
    std::string pin  = "123456";            // PIN de control (app por BLE / TCP, WebUI). Vacio = sin PIN

    // Red
    int         wifiMode = 2;               // 0 apagada, 1 cliente (con punto de acceso de rescate), 2 punto de acceso
    std::string ssid, pass;
    std::string apPass = "aprsrotor";       // minimo 8 caracteres
    bool        rotctld = true;             // servidor rotctld (Hamlib NET rotctl, modelo 2)
    int         rotctldPort = 4533;
    int         apiPort = 4534;             // protocolo JSON por TCP (app por WiFi)
    std::string webUser = "admin";
    std::string webPass;                    // vacio = el PIN
    std::string ntp = "ntp.roa.es";         // hora oficial de Espana (ROA); de reserva hora.roa.es y pool.ntp.org. La del GPS manda

    // Puertos serie del lado del ordenador
    int         usbProto = 1;               // USB: 0 GS-232A, 1 GS-232B, 2 EasyComm II, 3 Rot2Prog, 4 rotctld (texto), 5 registro (log)
    int         btMode = 1;                 // 0 apagado, 1 BLE (app), 2 Bluetooth clasico SPP (tracker con GS-232)
    int         sppProto = 1;               // protocolo del SPP (como usbProto, 0-4)

    // Mando del rotor
    int         driver = 0;                 // 0 control directo, 1 pasarela serie a un controlador, 2 rotctld de otra caja por la red
    std::string remoteHost;                 // driver 2: la otra caja (Raspberry Pi con el Stepper HAT, otra placa) o un rotctld
    int         remotePort = 4533;
    RC::AxisCfg az, el;
    AxisPins    azPins, elPins;
    bool        elEnabled = true;
    int         outMode = 0;                // 0 reles (nivel), 1 puente H (IN1 / IN2 con PWM)
    bool        activeHigh = true;          // nivel que activa los reles / el puente
    int         brakePin = -1;
    int         pwmFreq = 1000;
    int         i2cSda = DEF_I2C_SDA, i2cScl = DEF_I2C_SCL;
    int         adsAddr = 0x48;
    int         pcfAddr = 0x20;             // PCF8574 de una placa de relés en el I2C (pines 120-127)
    int         adsGain = 1;                // 0: +-6,144 V  1: +-4,096 V  2: +-2,048 V
    double      parkAz = 0, parkEl = 0;
    bool        reportMech = false;

    // Pasarela serie
    int         serProto = 1;               // 0 GS-232A, 1 GS-232B, 2 EasyComm II, 3 Rot2Prog, 4 bus RS485
    int         serBusId = 3;               // bus RS485: dirección de la placa (maestro)
    int         serAzId = 20;               // bus RS485: dirección del controlador del acimut
    int         serElId = 21;               // bus RS485: dirección del de elevación (con serHasEl)
    int         serBaud = 9600;
    int         serRx = DEF_SER_RX, serTx = DEF_SER_TX;
    bool        serHasEl = true;
    int         serPollMs = 500;
    double      serMinAz = 0, serMaxAz = 450, serMaxEl = 180;
    bool        serRs485 = false;           // RS485 de dos hilos con GS-232 / EasyComm / Rot2Prog: una trama cada vez
    int         serDe = -1;                 // DE / RE del transceptor (RTS de la UART); -1 = transceptor automatico (LCD-7 / 7B)

    // LoRa
    int         loraChip = DEF_LORA_CHIP;   // 0 ninguno, 1 SX1262, 2 SX1268, 3 SX1276, 4 SX1278
    double      loraFreq = 433.775;
    double      loraBw = 125.0;
    int         loraSf = 12, loraCr = 5, loraPower = 17;
    double      loraTcxo = DEF_LORA_TCXO;
    int         loraSck = DEF_LORA_SCK, loraMiso = DEF_LORA_MISO, loraMosi = DEF_LORA_MOSI, loraCs = DEF_LORA_CS;
    int         loraRst = DEF_LORA_RST, loraIrq = DEF_LORA_IRQ, loraBusy = DEF_LORA_BUSY;

    // APRS (por LoRa)
    RC::AprsCtlCfg aprs;
    int         beaconMin = 0;              // baliza de estado cada N minutos (0 = no)
    double      lat = 0, lon = 0;           // posicion de la estacion (para la baliza)
    std::string comment = "APRS LoRa+ Rotor";

    int         led = DEF_LED;

    // CAT de la emisora (rc_cat.h)
    int         catProto = 0;               // 0 ninguno, 1 Icom CI-V, 2 Yaesu (texto), 3 Yaesu 5 bytes (FT-817/857/897), 4 Kenwood / Elecraft,
                                            // 5 SDRconnect (SDRplay RSPdx-R2...) y 6 rigctld (SDR++, gqrx, Hamlib) por red
    std::string catHost;                    // red: equipo con SDRconnect / SDR++ / rigctld
    int         catPort = 0;                // red: 0 = el de siempre (5454 SDRconnect, 4532 rigctl)
    int         catBaud = 19200;
    int         catRx = DEF_CAT_RX, catTx = DEF_CAT_TX;
    int         catCiv = 0xA2;              // direccion CI-V de la emisora (IC-9700 A2, IC-705 A4, IC-7300 94, IC-7610 98)
    std::string catModel;                   // nombre que se muestra ("IC-9700")
    int         catPollMs = 120;
    bool        catPtt = false;             // permitir PTT desde la red, la app y la pantalla
    RC::RigMemory rigMem;                   // cat.bands (última frecuencia y modo de cada banda) y cat.mem (memorias)
    int         catPttMaxS = 180;           // limite de emision continua: pasado este tiempo se suelta el PTT
    int         catTrackStep = 50;          // Hz: cambio minimo para resintonizar con el Doppler
    bool        rigctld = true;             // servidor rigctld (Hamlib NET rigctl) si hay CAT
    int         rigctldPort = 4532;

    // Proteccion por viento (tiempo de internet que manda la app; lib/RotorCore/src/rc_wind.h)
    bool        windOn = false;
    double      windParkMs = 15.0;          // racha (o viento medio) en m/s para aparcar y bloquear
    double      windResumeMs = 10.0;        // vuelve a aceptar movimientos por debajo de esto...
    int         windHoldMin = 15;           // ...y tras estos minutos sin rachas fuertes
    int         anemoPin = -1;              // anemómetro de cazoletas (ampolla reed a masa); -1 = sin él (se usa el tiempo de la app)
    double      anemoKmhHz = 2.4;           // km/h por impulso por segundo (Misol / Fine Offset 2,4; Davis 6410 3,62)
    bool        anemoPullup = true;         // resistencia interna a 3V3

    // Red local (src/lan.cpp, librerias lib/aprs_links y lib/plotter_core del plotter): datos del barco o de la estacion por la WiFi
    int         lanKind = 0;                // servidor TCP: 0 ninguno, 1 NMEA 0183, 2 gpsd, 3 Signal K
    std::string lanHost;                    // vacio = el equipo que da la WiFi (el movil con la app, servidor NMEA en el 10110)
    int         lanPort = 10110;            // 10110 NMEA, 2947 gpsd, 8375 Signal K
    int         lanUdp = 0;                 // escucha NMEA por UDP (instrumento de viento: 10110); 0 = no
    std::string owmKey;                     // OpenWeatherMap: viento de internet sin la app (en lan.pos o en aprs.lat / lon)
    bool        lanWind = true;             // viento de la red (MWV, Signal K) o de OpenWeatherMap para la proteccion por viento
    bool        lanPos = true;              // posicion de la red como posicion de la estacion (baliza APRS, tiempo de internet)
    // Posicion fija con el equipo parado (rc_poshold.h): el baile del fix de gpsd / NMEA no mueve el apuntado. Vale para un
    // u-blox en un conector de la placa (NMEA) o para gpsd por la red. Histeresis con dos umbrales (m/s de RMC) y 3 lecturas.
    bool        lanHold = true;
    double      lanHoldStart = 0.97;        // m/s para darlo por en marcha
    double      lanHoldStop = 0.5;          // m/s para volver a parado
    double      lanHoldM = 15.0;            // salto en m que tambien lo da por movido sin velocidad fiable
    bool        headComp = false;           // rotor en un barco o un coche: acimut verdadero con el rumbo de la red (rc_heading.h)
    double      headStep = 3.0;             // grados de cambio de rumbo para volver a apuntar
    double      headVar = 0.0;              // declinacion (grados, E positiva) para un compas que solo da rumbo magnetico (HDG / HDM)
    bool        headVarAuto = true;         // declinacion del Modelo Magnetico Mundial (WMM) en la posicion de la estacion; headVar sin posicion

    // Compensacion de actitud (escora / cabeceo / giro del mastil) para plataforma movil o mastil girado por el viento (rc_attitude.h).
    // La actitud llega por la orden "att" (de una IMU; app). Signos para calibrar la IMU; la tara ("att zero") fija el cero del montaje.
    bool        attOn = false;
    double      attStep = 0.5;              // grados de cambio de actitud para volver a apuntar
    double      attStaleS = 5.0;            // sin actitud nueva en este tiempo: dato viejo
    int         attRollSign = 1, attPitchSign = 1, attYawSign = 1;
    double      attRollZero = 0.0, attPitchZero = 0.0, attYawZero = 0.0;    // cero del montaje (tara)

    // IMU de la placa (QMI8658: C5-LCD-3.5, AMOLED-2.41) como inclinómetro (src/box.cpp)
    int         imuUse = 0;                 // 0 solo ver, 1 actitud de la base del rotor (como «att» de la app; compensa con att.on)
    int         imuAxis = 0;                // eje de la placa que mira a lo largo del brazo para la elevación (direct.el.sensor 3): 0 X, 1 Y, 2 Z
    int         imuSign = 1;                // -1: ese eje al revés
    // Bus CAN (LCD-7 / LCD-7B, src/can.cpp): NMEA 2000 solo escuchando (rumbo, viento, posición, hora) a la red local
    bool        canOn = false;
    int         canKbps = 250;              // NMEA 2000: 250

    // Receptor GPS u-blox conectado a un conector de la placa (NMEA por un UART). Alternativa a la posicion por gpsd en red.
    // Al arrancar se le manda el static hold (rc_ubx.h) para que congele la posicion con el equipo parado; el filtro lanHold lo
    // refina igual que con la red. gpsUblox: "m8" (UBX-CFG-NAV5), "m10" / "x20" (UBX-CFG-VALSET); vacio = no configurar el chip.
    bool        gpsOn = false;
    int         gpsUart = 1;                 // UART de la placa (1 o 2) libre de la pasarela / CAT
    int         gpsRx = -1, gpsTx = -1;     // pines del UART del GPS (TX solo para mandarle el static hold)
    int         gpsBaud = 9600;
    std::string gpsUblox;                   // "m8" / "m10" / "x20" (vacio = cualquier NMEA, sin configurar el chip)
    int         gpsHoldCms = 80;            // umbral de velocidad del static hold del chip (cm/s)
    int         gpsHoldM = 10;              // distancia maxima del static hold del chip (m)

    // Globos (HAB) por sus balizas APRS (rc_hab.h): hab.call fijo (vacio = el primero que se detecte), hab.auto = al oir uno
    // el rotor lo sigue si esta libre (sin otro seguimiento ni ordenes de los clientes en holdS segundos)
    std::string habCall;
    bool        habAuto = true;
    int         habAutoAlt = 6000;          // m: tambien cuenta como globo lo que pase de esta altura sin ser avion (0 = solo simbolo / SSID)
    int         habHoldS = 300;             // s sin ordenes de los clientes antes de seguirlo solo
    int         habPredictS = 120;          // s que estima despues de la ultima baliza
    int         habMaxAgeS = 1800;          // s: con la ultima baliza mas vieja, espera
    int         habAlt = 0;                 // m: altura de la estacion sin GPS

    // Receptores de trafico en la red (src/traffic.cpp), para las listas y los botones APRS / AIS / ADS-B:
    // AIS = NMEA !AIVDM de AIS-catcher, AIS dispatcher (AISHub)... por TCP (cliente de ais.host:ais.port, p. ej. AIS-catcher -S)
    // o por UDP (escucha en ais.udp: AIS-catcher -u <rotor> <puerto>, AIS dispatcher); ADS-B = SBS-1 / BaseStation (30003)
    // de fr24feed (Flightradar24), dump1090, readsb... por TCP. aprs.fi: clave de su API para buscar indicativos.
    std::string aisHost;
    int         aisPort = 5012;
    int         aisUdp = 0;                 // 0 = no escucha
    std::string adsbHost;
    int         adsbPort = 30003;
    std::string aprsfiKey;

    // Giroscopios junto a la antena (rc_gyro.h, src/gyro.cpp): base (mastil) y cabeza (en la antena), lejos de la placa.
    // Llegan por NMEA 2000 (127257 / 127251, nodo XIAO + BNO085; necesita can.on) o por RS485 Modbus (IMU WitMotion).
    bool        gyroOn = false;
    int         gyroSrc = 1;                // 1 NMEA 2000 (CAN), 2 RS485 Modbus (WitMotion)
    int         gyroBase = -1, gyroHead = -1;   // direccion de cada sensor: origen NMEA 2000 o Modbus (-1 = no lo hay)
    int         gyroBaseSign = 1, gyroHeadSign = 1;   // -1: el sensor da el yaw antihorario
    double      gyroBaseOff = 0, gyroHeadOff = 0, gyroElOff = 0;   // ceros del montaje (la orden "gyro" zero pone los de la cabeza)
    double      gyroTau = 20;               // s: el compas corrige la deriva del giro de la base
    int         gyroLeadMs = 300;           // ms: apunta al rumbo de dentro de este tiempo (retardo del rotor)
    double      gyroStep = 0.5;             // grados de cambio de rumbo para volver a apuntar (cada 200 ms como mucho)
    bool        gyroHold = true;            // sujetar la antena con la cabeza (empuje del viento, pasos perdidos)
    double      gyroTol = 1.0, gyroMaxCorr = 15, gyroSlip = 10;    // grados: margen, correccion maxima, fallo SLIP
    int         gyroUart = 2, gyroRx = -1, gyroTx = -1, gyroDe = -1, gyroBaud = 9600;   // RS485 (src 2)

    // Seguir el sol o la luna (orden "track", lib/RotorCore/src/rc_sky.h)
    double      skyStep = 1.0;              // grados de cambio para volver a apuntar
    double      skyMinEl = 0.0;             // por debajo de esta elevacion espera
    bool        skyRefr = true;             // con la refraccion media (lo que ve la antena)

    // Pantalla tactil (placas con LCD)
    int         lcdBright = 80;             // brillo 10-100 %
    int         lcdMode = 0;                // 0 auto (claro de orto a ocaso), 1 claro, 2 oscuro (la paleta de la app)
    int         lcdDimS = 300;              // segundos sin tocar hasta bajar el brillo al 10 % (0 = nunca)

    // Registro de movimientos en la microSD (placas con ROTOR_HAS_SD)
    bool        logSd = DEF_LOG_SD;
    int         logCs = DEF_LOG_CS;         // GPIO de relleno para el CS de la librería (no se conecta nada)
    int         logEveryS = 5;              // una línea cada tantos segundos mientras se mueve
    int         logKeepDays = 90;           // borra los días más antiguos (0 = guardarlo todo)
};

extern RotorConfig Cfg;

namespace Config {
    void        defaults(RotorConfig& c);
    bool        load();                                     // false = no habia fichero (quedan los valores por defecto)
    bool        save();
    std::string toJson(const RotorConfig& c, bool secrets);
    bool        fromJson(const std::string& json, RotorConfig& c, std::string& err);
}
