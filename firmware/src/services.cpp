/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "services.h"
#include "gyro.h"
#include <stdarg.h>
#include "config.h"
#include "drivers.h"
#include "board.h"
#include "lora_aprs.h"
#include "net.h"
#include "bt.h"
#include "cat.h"
#include "lan.h"
#include "lcd_hw.h"
#include "fwupdate.h"
#include "sdlog.h"
#include "box.h"
#include "traffic.h"
#include "aprsfi.h"
#if ROTOR_ESP32
    #include <esp_ota_ops.h>
#endif

RotorApiHost ApiHost;

void logf(const char* fmt, ...) {
    if (Cfg.usbProto != 5) return;
    char b[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    Serial.print(b);
}

// ---------------------------------------------------------------------------------------------------------------------------
void ProtoPort::poll(Stream& s, RC::Rotor& rot) {
    uint8_t buf[64];
    int n = 0;
    while (s.available() && n < (int)sizeof(buf)) {
        const int c = s.read();
        if (c < 0) break;
        buf[n++] = (uint8_t)c;
    }
    if (n == 0) return;
    probe(s, buf, n);
    std::string out;
    switch (proto_) {
        case 0: case 1: gs_.feed((const char*)buf, n, rot, out); break;
        case 2: ec_.feed((const char*)buf, n, rot, out); break;
        case 3: r2p_.feed(buf, n, rot, out); break;
        case 4: rc_.feed((const char*)buf, n, rot, out); break;
        default: return;
    }
    if (!out.empty()) s.write((const uint8_t*)out.data(), out.size());
}

void ProtoPort::probe(Stream& s, const uint8_t* buf, int n) {
    for (int i = 0; i < n; i++) {
        const char c = (char)buf[i];
        if (c == '\n' || c == '\r') {
            if (probe_ == "APRS-INFO?") {
                bool ota = false;
            #if ROTOR_ESP32
                ota = esp_ota_get_next_update_partition(nullptr) != nullptr;
            #else
                ota = ROTOR_HAS_WIFI != 0;
            #endif
            #if ROTOR_ESP32
                const char* chip = CONFIG_IDF_TARGET;
            #else
                const char* chip = "rp2350";
            #endif
                char line[160];
                snprintf(line, sizeof(line), "\r\nAPRS-LoRa-Plus: device=rotor board=%s version=%s chip=%s ota=%d\r\n", ROTOR_BOARD, ROTOR_VERSION, chip, ota ? 1 : 0);
                s.print(line);
            }
            probe_.clear();
        } else if (probe_.size() < 16 && c >= ' ' && c < 127) {
            probe_ += c;
        } else {
            probe_.clear();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------
RC::Rotor& RotorApiHost::rotor() { return Drv::rotor(); }

void RotorApiHost::info(JsonObject o) {
    o["dev"] = "APRS LoRa+ Rotor";
    o["ver"] = ROTOR_VERSION;
    o["board"] = ROTOR_BOARD;
    o["chip"] = Board::chip();
    o["name"] = Cfg.name;
    o["drv"] = Drv::name();
    o["call"] = Cfg.aprs.callsign;
    JsonObject caps = o["caps"].to<JsonObject>();
    caps["wifi"] = ROTOR_HAS_WIFI != 0;
    caps["ble"] = ROTOR_HAS_BLE != 0;
    caps["spp"] = ROTOR_HAS_SPP != 0;
    caps["lora"] = Cfg.loraChip != 0;
    caps["cal"] = Cfg.driver == 0;
    caps["move"] = !(Cfg.driver == 1 && Cfg.serProto == RC::SP_ROT2PROG);
    caps["lcd"] = ROTOR_HAS_LCD != 0;
    caps["cat"] = Cat::engine() != nullptr;
    caps["wind"] = true;
    caps["lan"] = ROTOR_HAS_LAN != 0;                   // red local (src/lan.cpp): viento, posicion y rumbo
    caps["sky"] = true;                                 // seguir el sol o la luna (orden "track")
    caps["att"] = true;                                 // compensacion de actitud (orden "att"; escora / cabeceo / giro del mastil)
    caps["sd"] = ROTOR_HAS_SD != 0;
    caps["gyroHw"] = (bool)ROTOR_HAS_GYRO;              // giroscopios junto a la antena (gyro.*)
    caps["gyro"] = Cfg.gyroOn && ROTOR_HAS_GYRO;
    caps["imu"] = Box::imuOk();                         // inclinómetro de la placa (direct.el.sensor 3, imu.use)
    caps["fwnet"] = FwUpd::supported();                 // actualizar desde la red (WebUI > Avanzado)
    caps["can"] = Cfg.canOn;                            // CAN NMEA 2000 escuchando (src/can.cpp)
    caps["obj"] = true;                                 // listas APRS / AIS / ADS-B (orden "objlist") y "track" con id
    caps["traffic"] = ROTOR_HAS_LAN != 0;               // receptores AIS / ADS-B de la red (ais.*, adsb.*)
#if ROTOR_HAS_LAN && !defined(ROTOR_NO_FWNET)
    caps["aprsfi"] = true;                              // buscar indicativos en aprs.fi (aprsfi.key)
#endif
#if defined(ROTOR_HAS_IMU) && ROTOR_HAS_IMU
    caps["imuHw"] = true;                               // la placa lleva IMU (WebUI > Sensores)
#endif
#if defined(ROTOR_HAS_CAN) && ROTOR_HAS_CAN
    caps["canHw"] = true;                               // la placa lleva CAN (WebUI > Sensores)
#endif
    o["ip"] = Net::ip();
    Net::info(o);
    o["rotctld"] = Cfg.rotctld ? Cfg.rotctldPort : 0;
    o["rigctld"] = (Cat::engine() && Cfg.rigctld) ? Cfg.rigctldPort : 0;
    o["heap"] = Board::freeHeap();
    o["up"] = millis() / 1000;
    o["utc"] = (unsigned long long)Board::utc();
    Lan::info(o);
    Gyro::info(o);
    Traffic::info(o);
    AprsFi::info(o);
#if ROTOR_HAS_SD
    SdLog::info(o["sd"].to<JsonObject>());
#endif
    {
        JsonDocument b;
        Box::info(b.to<JsonObject>());
        if (b.size()) o["box"] = b;                     // sensores de la caja: IMU, temperatura y humedad, batería
    }
}

void RotorApiHost::posExtra(JsonObject o) {
    Drv::posExtra(o);
    Lan::posExtra(o);
    Gyro::posExtra(o);
    const std::string a = LoraAprs::lastResult();
    if (!a.empty()) o["aprs"] = a;
}

std::string RotorApiHost::configJson() { return Config::toJson(Cfg, true); }

bool RotorApiHost::applyConfig(const std::string& json, std::string& err) {
    RotorConfig n = Cfg;
    if (!Config::fromJson(json, n, err)) return false;
    Drv::allOff();
    Cfg = n;
    if (!Config::save()) { err = "save failed"; return false; }
    requestReboot(1500);        // pines, red y radio se aplican al arrancar
    return true;
}

bool RotorApiHost::calibrate(const char* axis, const char* pt, double deg, std::string& err) { return Drv::calibrate(axis, pt, deg, err); }
bool RotorApiHost::setHere(const char* axis, double deg, std::string& err) { return Drv::setHere(axis, deg, err); }
void RotorApiHost::raw(JsonObject o) { Drv::raw(o); }
void RotorApiHost::clearFault() { Drv::clearFault(); }
bool RotorApiHost::gyroZero(std::string& err) { return Gyro::zero(err); }
void RotorApiHost::reboot() { requestReboot(); }
const char* RotorApiHost::pin() { return Cfg.pin.c_str(); }
std::string RotorApiHost::lastAprs() { return LoraAprs::lastResult(); }
RC::Rig* RotorApiHost::rig() { return Cat::engine(); }
RC::CatTracker* RotorApiHost::catTracker() { return Cat::engine() ? &Cat::tracker() : nullptr; }
RC::WindGuard* RotorApiHost::wind() { return &Drv::wind(); }
RC::SkyRotor* RotorApiHost::sky() { return &Drv::sky(); }
RC::AttitudeRotor* RotorApiHost::attitude() { return &Drv::attitude(); }
void RotorApiHost::saveAttZero(double r, double p, double y) {
    Cfg.attRollZero = r; Cfg.attPitchZero = p; Cfg.attYawZero = y;
    Config::save();
}
bool RotorApiHost::skyStart(int target, std::string& err) { return Drv::skyStart(target, err); }
RC::IbpTarget* RotorApiHost::ibp() { return &Drv::ibp(); }
RC::MoveTarget* RotorApiHost::mover(int target) { return Drv::mover(target); }
RC::ObjTable*   RotorApiHost::objects(int target) { return Drv::objects(target); }
bool RotorApiHost::stationPos(double& lat, double& lon, double& alt) {
    if (!Lan::position(lat, lon)) return false;
    const double a = Lan::gpsView().alt;
    alt = isnan(a) ? Cfg.habAlt : a;
    return true;
}
bool RotorApiHost::aprsfi(const char* q, std::string& err) { return AprsFi::start(q, err); }
RC::RigMemory* RotorApiHost::rigMemory() { return Cat::engine() ? &Cfg.rigMem : nullptr; }
void RotorApiHost::saveRigMemory() { Cfg.rigMem.dirty = false; Config::save(); }
bool RotorApiHost::lcdSet(int bright, int dimS, int mode) { return LcdHw::webSet(bright, dimS, mode); }
bool RotorApiHost::fw(const char* op, JsonObject o) {
    if (!FwUpd::supported()) { o["why"] = "no ota"; return false; }
    const std::string s = op ? op : "";
    if (s == "check" && !FwUpd::check()) { o["why"] = "busy or no network"; return false; }
    if (s == "install" && !FwUpd::install()) { o["why"] = "nothing to install"; return false; }
    FwUpd::status(o);
    return true;
}
RC::SignalSweep* RotorApiHost::sweeper() { return Cat::engine() ? &Drv::sweep() : nullptr; }
bool RotorApiHost::catPttAllowed() { return Cfg.catPtt && Cat::engine() && !Cat::engine()->receiver(); }

// ---------------------------------------------------------------------------------------------------------------------------
static uint32_t rebootAt = 0;
void requestReboot(uint32_t afterMs) { rebootAt = millis() + afterMs; if (!rebootAt) rebootAt = 1; }
void serviceReboot() {
    if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) {
        Drv::allOff();
        Board::reboot();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------
void ApiClient::feed(const char* data, size_t n, std::vector<std::string>& out) {
    for (size_t i = 0; i < n; i++) {
        const char c = data[i];
        if (c == '\n') {
            if (!in.empty()) sess.handle(in, ApiHost, out);
            in.clear();
        } else if (c != '\r') {
            if (in.size() < 1024) in += c;
            else in.clear();
        }
    }
}

void ApiClient::tick(std::vector<std::string>& out) {
    if (!sess.subMs) return;
    const uint32_t now = millis();
    const bool moving = (Drv::rotor().status() & (RC::ST_MOVING | RC::ST_BUSY)) != 0;
    const uint32_t every = moving ? sess.subMs : (sess.subMs > 5000 ? sess.subMs : 5000);
    if (moving != wasMoving || now - lastEvt >= every) {
        wasMoving = moving;
        lastEvt = now;
        out.push_back(RC::ApiSession::posEvent(ApiHost));
    }
    if (Cat::engine() && now - lastCat >= (sess.subMs < 1000 ? 1000 : sess.subMs)) {     // estado de la emisora cada segundo
        lastCat = now;
        out.push_back(RC::ApiSession::catEvent(ApiHost));
    }
}
