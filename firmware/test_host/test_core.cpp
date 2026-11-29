/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later.
 *
 * Pruebas del nucleo en el PC (sin placa):  make -C esp32/test_host
 */
// GCC avisa en falso dentro de ArduinoJson (CollectionIterator::nextId_) segun lo que decida integrar en linea
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "rc_rotctld.h"
#include "rc_serialproto.h"
#include "rc_control.h"
#include "rc_aprs.h"
#include "rc_api.h"
#include "rc_version.h"
#include "rc_cat.h"
#include "rc_rigctld.h"
#include "rc_wind.h"
#include "rc_heading.h"
#include "rc_gyro.h"
#include "rc_anemo.h"
#include "rc_sky.h"
#include "rc_rotctl_client.h"
#include "rc_halfduplex.h"
#include "rc_movelog.h"
#include "rc_rtc.h"
#include "rc_box.h"
#include "rc_poshold.h"
#include "rc_ubx.h"

using namespace RC;

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define NEAR(a, b, tol) CHECK(fabs((a) - (b)) <= (tol))

// Rotor de pruebas: guarda lo pedido
struct FakeRotor : Rotor {
    double az = 10, el = 20, minA = 0, maxA = 450, maxE = 180;
    int lastMove = 0, lastSpeed = -1;
    bool stopped = false, parked = false, el2 = true;
    bool setPos(double a, double e) override { az = a; el = e; return true; }
    bool setAz(double a) override { az = a; return true; }
    void getPos(double& a, double& e) override { a = az; e = el; }
    bool stop() override { stopped = true; return true; }
    bool park() override { parked = true; return true; }
    bool move(int d, int s) override { lastMove = d; lastSpeed = s; return true; }
    uint32_t status() override { return ST_MOVING | ST_MOVING_AZ; }
    const char* info() override { return "fake"; }
    double minAz() const override { return minA; }
    double maxAz() const override { return maxA; }
    double maxEl() const override { return maxE; }
    bool hasEl() const override { return el2; }
};

static std::string run(RotctlSession& s, Rotor& r, const char* txt, bool* closed = nullptr) {
    std::string out;
    bool c = s.feed(txt, strlen(txt), r, out);
    if (closed) *closed = c;
    return out;
}

static void testRotctld() {
    FakeRotor r;
    RotctlSession s;
    CHECK(run(s, r, "\\dump_state\n") == "1\n2\nmin_az=0.000000\nmax_az=450.000000\nmin_el=0.000000\nmax_el=180.000000\nsouth_zero=0\nrot_type=AzEl\ndone\n");
    CHECK(run(s, r, "P 123.5 45\n") == "RPRT 0\n");
    NEAR(r.az, 123.5, 1e-9); NEAR(r.el, 45, 1e-9);
    CHECK(run(s, r, "p\n") == "123.500000\n45.000000\n");
    CHECK(run(s, r, "\\set_pos 400 10\n") == "RPRT 0\n");
    NEAR(r.az, 400, 1e-9);                                  // dentro del rango mecanico: se respeta
    CHECK(run(s, r, "P -10 5\n") == "RPRT 0\n");
    NEAR(r.az, 350, 1e-9);                                  // fuera del rango: 0-360
    CHECK(run(s, r, "P abc 5\n") == "RPRT -1\n");
    CHECK(run(s, r, "P 10\n") == "RPRT -1\n");
    CHECK(run(s, r, "M 16 50\n") == "RPRT 0\n");
    CHECK(r.lastMove == MOVE_RIGHT && r.lastSpeed == 50);
    CHECK(run(s, r, "\\move CCW -1\n") == "RPRT 0\n");
    CHECK(r.lastMove == MOVE_LEFT && r.lastSpeed == 0);
    CHECK(run(s, r, "M 3 50\n") == "RPRT -1\n");
    CHECK(run(s, r, "S\n") == "RPRT 0\n" && r.stopped);
    CHECK(run(s, r, "K\n") == "RPRT 0\n" && r.parked);
    CHECK(run(s, r, "s\n") == "MOVING MOVING_AZ \n");
    CHECK(run(s, r, "_\n") == "fake\n");
    CHECK(run(s, r, "Z\n") == "RPRT -4\n");
    CHECK(run(s, r, "+p\n") == "RPRT -4\n");
    // Lineas partidas en varios paquetes TCP y CRLF
    std::string o;
    s.feed("P 1", 3, r, o); s.feed("0 20\r", 5, r, o); s.feed("\n", 1, r, o);
    CHECK(o == "RPRT 0\n"); NEAR(r.az, 10, 1e-9);
    bool closed = false;
    CHECK(run(s, r, "q\n", &closed) == "RPRT 0\n" && closed);
    r.el2 = false;
    CHECK(run(s, r, "\\dump_state\n").find("rot_type=Az\n") != std::string::npos);
}

static void testGs232() {
    FakeRotor r;
    GS232::Server sb(true), sa(false);
    std::string o;
    r.az = 123; r.el = 45;
    sb.feed("C2\r", 3, r, o);   CHECK(o == "AZ=123  EL=045\r\n"); o.clear();
    sb.feed("c\r", 2, r, o);    CHECK(o == "AZ=123\r\n"); o.clear();
    sb.feed("B\r", 2, r, o);    CHECK(o == "EL=045\r\n"); o.clear();
    sa.feed("C2\r", 3, r, o);   CHECK(o == "+0123+0045\r\n"); o.clear();
    sb.feed("W210 030\r", 9, r, o); CHECK(o.empty()); NEAR(r.az, 210, 0); NEAR(r.el, 30, 0);
    sb.feed("M090\r", 5, r, o); CHECK(o.empty()); NEAR(r.az, 90, 0);
    sb.feed("W999 030\r", 9, r, o); CHECK(o == "?>\r\n"); o.clear();
    sb.feed("X2\rR\r", 5, r, o); CHECK(r.lastMove == MOVE_RIGHT && r.lastSpeed == 50);
    sb.feed("S\r", 2, r, o); CHECK(r.stopped);
    sb.feed("Q\r", 2, r, o); CHECK(o == "?>\r\n"); o.clear();
    // Lo que manda el tracker APRS LoRa+ por SPP
    sb.feed("W123 045\r", 9, r, o); NEAR(r.az, 123, 0); NEAR(r.el, 45, 0);
    // Cliente
    CHECK(GS232::cmdSet(5.4, 30.6, true) == "W005 031\r");
    CHECK(GS232::cmdSet(-10, 0, false) == "M350\r");
    double a, e; bool he;
    CHECK(GS232::parsePos("AZ=123  EL=045\r\n", a, e, he) && he); NEAR(a, 123, 0); NEAR(e, 45, 0);
    CHECK(GS232::parsePos("+0123+0045", a, e, he) && he);       NEAR(a, 123, 0); NEAR(e, 45, 0);
    CHECK(GS232::parsePos("AZ=300", a, e, he) && !he);          NEAR(a, 300, 0);
    CHECK(!GS232::parsePos("?>", a, e, he));
    CHECK(GS232::cmdSpeed(60) == "X3\r");
}

static void testEasyComm() {
    FakeRotor r;
    EasyComm::Server s;
    std::string o;
    s.feed("AZ123.4 EL45.6 UP000 XXX DN000 XXX\n", 35, r, o); CHECK(o.empty()); NEAR(r.az, 123.4, 1e-6); NEAR(r.el, 45.6, 1e-6);
    s.feed("AZ\n", 3, r, o); CHECK(o == "AZ123.4\n"); o.clear();
    s.feed("EL\n", 3, r, o); CHECK(o == "EL45.6\n"); o.clear();
    s.feed("AZ EL\n", 6, r, o); CHECK(o == "AZ123.4 EL45.6\n"); o.clear();
    s.feed("SA SE \n", 7, r, o); CHECK(r.stopped);
    s.feed("MR\n", 3, r, o); CHECK(r.lastMove == MOVE_RIGHT);
    CHECK(EasyComm::cmdSet(370, 10) == "AZ10.0 EL10.0\n");
    double a = 0, e = 0; bool ga, ge;
    CHECK(EasyComm::parseReply("AZ200.5", a, e, ga, ge) && ga && !ge); NEAR(a, 200.5, 1e-6);
    CHECK(EasyComm::parseReply("AZ1.0 EL2.5\n", a, e, ga, ge) && ga && ge); NEAR(e, 2.5, 1e-6);
}

static void testRot2Prog() {
    uint8_t f[13];
    Rot2Prog::frameSet(f, 123.4, 45.0, 10, 10);
    // 10 * (360 + 123.4) = 4834 ; 10 * 405 = 4050
    CHECK(memcmp(f, "\x57" "4834" "\x0a" "4050" "\x0a" "\x2f" "\x20", 13) == 0);
    uint8_t r[12];
    Rot2Prog::reply(r, 123.4, 45.0);
    double a, e;
    CHECK(Rot2Prog::parseReply(r, a, e)); NEAR(a, 123.4, 1e-6); NEAR(e, 45.0, 1e-6);
    // Servidor
    FakeRotor rot;
    Rot2Prog::Server s;
    std::string o;
    uint8_t junk[2] = { 0x00, 0x13 };
    s.feed(junk, 2, rot, o);
    s.feed(f, 13, rot, o);
    NEAR(rot.az, 123.4, 1e-6); NEAR(rot.el, 45.0, 1e-6);
    CHECK(o.size() == 12);
    CHECK(Rot2Prog::parseReply((const uint8_t*)o.data(), a, e)); NEAR(a, 123.4, 1e-6);
    o.clear();
    Rot2Prog::frameSimple(f, Rot2Prog::K_STOP);
    s.feed(f, 13, rot, o); CHECK(rot.stopped && o.size() == 12);
    // Valor tipico de hamlib spid.c con PH = 1 (Rot1Prog / resolucion 1 grado)
    Rot2Prog::frameSet(f, 90, 0, 1, 1);
    o.clear(); s.feed(f, 13, rot, o); NEAR(rot.az, 90, 1e-6);
}

// Motor simulado: grados por segundo a velocidad 1; raw = lectura del ADC
struct SimAxis {
    double pos, degPerS;
    double rawPerDeg = 4095.0 / 450.0;
    double raw() const { return pos * rawPerDeg; }
    void step(const AxisOut& o, double dt, bool jam = false) { if (!jam && o.dir) pos += o.dir * o.speed * degPerS * dt; }
};

static void testControl() {
    DirectRotor rot;
    rot.az.cfg.minDeg = 0; rot.az.cfg.maxDeg = 450;
    rot.az.cfg.rawA = 0; rot.az.cfg.degA = 0; rot.az.cfg.rawB = 4095; rot.az.cfg.degB = 450;
    rot.az.cfg.filter = 1.0;
    rot.el.cfg.enabled = true; rot.el.cfg.minDeg = 0; rot.el.cfg.maxDeg = 180;
    rot.el.cfg.rawA = 0; rot.el.cfg.degA = 0; rot.el.cfg.rawB = 4095; rot.el.cfg.degB = 180; rot.el.cfg.filter = 1.0;
    SimAxis sa{ 400, 6 }, se{ 10, 3 };
    se.rawPerDeg = 4095.0 / 180.0;
    uint32_t t = 1000;
    auto sim = [&](double secs, bool jam = false) {
        for (int i = 0; i < secs * 50; i++) {
            t += 20;
            rot.update(t, sa.raw(), se.raw());
            sa.step(rot.az.out(), 0.02, jam);
            se.step(rot.el.out(), 0.02, jam);
        }
    };
    sim(0.2);
    double a, e;
    rot.getPos(a, e); NEAR(a, 40, 0.1); NEAR(e, 10, 0.1);
    CHECK(rot.status() & ST_OVERLAP_RIGHT);
    // 30 grados: el mecanico mas cercano a 400 es 390 (no 30)
    NEAR(rot.mechFor(30), 390, 1e-9);
    rot.setPos(30, 45);
    sim(30);
    NEAR(sa.pos, 390, 1.5); NEAR(se.pos, 45, 1.5);
    CHECK(!(rot.status() & ST_MOVING));
    // Sin oscilaciones: pequeños cambios dentro de "restart" no lo mueven
    const double before = sa.pos;
    rot.setPos(30.3, 45);
    sim(2);
    NEAR(sa.pos, before, 0.6);
    // Invertir: pausa antes de cambiar de sentido
    rot.setPos(200, 45);
    sim(0.5);
    CHECK(rot.az.moving() == -1);
    rot.setPos(50, 45);              // mecanico 410: hacia arriba
    t += 20; rot.update(t, sa.raw(), se.raw());
    CHECK(rot.az.moving() == 0);
    sim(0.6);
    CHECK(rot.az.moving() == 0);      // aun en la pausa de 1,2 s
    sim(1.0);
    CHECK(rot.az.moving() == 1);
    sim(40);
    NEAR(sa.pos, 410, 1.5);
    // Manual hasta el tope
    rot.move(MOVE_RIGHT, 100);
    sim(20);
    NEAR(sa.pos, 449.5, 1.5);
    CHECK(rot.az.moving() == 0);
    CHECK(rot.status() & ST_LIMIT_RIGHT);
    // Atasco
    rot.setPos(100, 45);
    sim(8, true);
    CHECK(rot.fault() == F_STALL_AZ);
    CHECK(rot.az.moving() == 0);
    rot.setPos(100, 45);             // una orden nueva borra el fallo
    CHECK(rot.fault() == F_NONE);
    sim(80);
    NEAR(sa.pos, 100, 1.5);
    // Sensor sin dato
    t += 20; rot.update(t, NAN, se.raw());
    CHECK(rot.fault() == F_SENSOR);
    // Rango con tope al sur (-180..180)
    DirectRotor s2;
    s2.az.cfg.minDeg = -180; s2.az.cfg.maxDeg = 180;
    s2.az.cfg.rawA = 0; s2.az.cfg.degA = -180; s2.az.cfg.rawB = 4095; s2.az.cfg.degB = 180;
    s2.update(0, 4095.0 * 170 / 360, 0);      // -10 grados
    NEAR(s2.mechFor(350), -10, 1e-9);
    NEAR(s2.mechFor(10), 10, 1e-9);
    NEAR(s2.mechFor(180), -180, 1e-9);     // 180 y -180 valen: el mas cercano a -10
    // Rango de 270 grados (no cabe todo): va al tope mas cercano
    DirectRotor s3;
    s3.az.cfg.minDeg = 0; s3.az.cfg.maxDeg = 270;
    NEAR(s3.mechFor(300), 270, 1e-9);
    NEAR(s3.mechFor(350), 0, 1e-9);
    // Freno: se suelta antes de mover y se echa despues
    Axis b;
    b.cfg.minDeg = 0; b.cfg.maxDeg = 360; b.cfg.rawB = 360; b.cfg.degB = 360; b.cfg.brakeMs = 500; b.cfg.filter = 1;
    b.cfg.rampMs = 0; b.cfg.stallMs = 0;
    uint32_t tb = 100000;
    b.update(tb, 10);
    b.setTarget(50);
    AxisOut o = b.update(tb += 20, 10);
    CHECK(o.dir == 0 && o.brakeRelease);
    o = b.update(tb += 300, 10);  CHECK(o.dir == 0 && o.brakeRelease);
    o = b.update(tb += 300, 10);  CHECK(o.dir == 1 && o.brakeRelease);
    o = b.update(tb += 20, 50);   CHECK(o.dir == 0 && o.brakeRelease);
    o = b.update(tb += 600, 50);  CHECK(o.dir == 0 && !o.brakeRelease);
}

static void testSensorless() {
    Axis a;
    a.cfg.sensorless = true; a.cfg.rampMs = 0; a.cfg.manualMaxMs = 1000;
    uint32_t t = 5000;
    AxisOut o = a.update(t, NAN);
    CHECK(a.fault() == F_NONE && o.dir == 0);
    a.setTarget(100);                       // sin sensor: ignorado
    o = a.update(t += 20, NAN); CHECK(o.dir == 0);
    a.setManual(1, 0);
    o = a.update(t += 100, NAN); CHECK(o.dir == 1);
    o = a.update(t += 500, NAN); CHECK(o.dir == 1);
    o = a.update(t += 600, NAN); CHECK(o.dir == 0);   // tiempo maximo
}

static void testTotp() {
    // RFC 6238, anexo B (SHA1, clave "12345678901234567890")
    uint8_t key[32];
    const int kl = Crypto::base32("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ", key, sizeof(key));
    CHECK(kl == 20 && memcmp(key, "12345678901234567890", 20) == 0);
    CHECK(Crypto::hotp(key, 20, 59 / 30, 8) == 94287082u);
    CHECK(Crypto::hotp(key, 20, 1111111109ULL / 30, 8) == 7081804u);
    CHECK(Crypto::hotp(key, 20, 1234567890ULL / 30, 8) == 89005924u);
    CHECK(Crypto::hotp(key, 20, 2000000000ULL / 30, 8) == 69279037u);
    // RFC 4226 (HOTP), contador 0 y 9
    CHECK(Crypto::hotp((const uint8_t*)"12345678901234567890", 20, 0) == 755224u);
    CHECK(Crypto::hotp((const uint8_t*)"12345678901234567890", 20, 9) == 520489u);
}

static void testAprs() {
    Aprs::Message m;
    CHECK(Aprs::parseMessage(std::string("<\xff\x01", 3) + "EA7JRS-9>APLRT1,WIDE1-1::EA7JRS-12:P 123 45{17", m));
    CHECK(m.src == "EA7JRS-9" && m.dest == "APLRT1" && m.path == "WIDE1-1" && m.addressee == "EA7JRS-12" && m.text == "P 123 45" && m.id == "17");
    CHECK(Aprs::parseMessage("EA7JRS-9>APLRT1::EA7JRS-12:hola{AB}CD", m) && m.id == "AB" && m.text == "hola");
    CHECK(Aprs::parseMessage("EA1AAA>APRS,TCPIP*,qAC,T2:}EA7JRS-9>APLRT1,TCPIP,EA1AAA*::EA7JRS-12:?", m) && m.src == "EA7JRS-9" && m.text == "?");
    CHECK(!Aprs::parseMessage("EA7JRS-9>APLRT1:!3700.00N/00600.00W>", m));
    CHECK(Aprs::buildMessage("EA7JRS-12", "APZLRR", "", "EA7JRS-9", "ack17") == "EA7JRS-12>APZLRR::EA7JRS-9 :ack17");

    FakeRotor r;
    AprsControl c;
    c.cfg.callsign = "EA7JRS-12";
    std::string tx[4];
    size_t n;
    CHECK(c.allowed("EA7JRS-9") && c.allowed("ea7jrs") && !c.allowed("EA1AAA"));
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:P 123 45{17", 1000, 0, r, tx, 4, n));
    CHECK(n == 2 && tx[0] == "EA7JRS-12>APZLRR::EA7JRS-9 :ack17" && tx[1].find("GO AZ 123 EL 45") != std::string::npos);
    NEAR(r.az, 123, 0); NEAR(r.el, 45, 0);
    // Repetido: solo el ack, no se ejecuta otra vez
    r.az = 0;
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:P 123 45{17", 5000, 0, r, tx, 4, n) && n == 1 && tx[0].find("ack17") != std::string::npos);
    NEAR(r.az, 0, 0);
    // Sin numero: sin ack
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:az 200 el 10", 6000, 0, r, tx, 4, n) && n == 1);
    NEAR(r.az, 200, 0); NEAR(r.el, 10, 0);
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:P90", 6100, 0, r, tx, 4, n)); NEAR(r.az, 90, 0);
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:PARK{2", 7000, 0, r, tx, 4, n) && r.parked);
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:?{3", 8000, 0, r, tx, 4, n) && n == 2 && tx[1].find("AZ 90 EL 10") != std::string::npos);
    // No permitido -> rej
    CHECK(c.onFrame("EA1AAA>APLRT1::EA7JRS-12:P 1 1{5", 9000, 0, r, tx, 4, n) && n == 1 && tx[0].find(":rej5") != std::string::npos);
    // Otro destinatario
    CHECK(!c.onFrame("EA7JRS-9>APLRT1::EA7JRS-11:P 1 1{5", 9000, 0, r, tx, 4, n));
    // TOTP
    c.cfg.totpSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";
    const uint64_t now = 1762500000ULL;
    char code[8];
    snprintf(code, sizeof(code), "%06u", Crypto::hotp((const uint8_t*)"12345678901234567890", 20, now / 30));
    std::string f = std::string("EA7JRS-9>APLRT1::EA7JRS-12:P 10 20 ") + code + "{9";
    CHECK(c.onFrame(f, 10000, now, r, tx, 4, n) && n == 2 && tx[0].find("ack9") != std::string::npos); NEAR(r.az, 10, 0);
    // El mismo codigo no vale dos veces (aunque cambie el numero de mensaje)
    r.az = 0;
    f = std::string("EA7JRS-9>APLRT1::EA7JRS-12:P 10 20 ") + code + "{10";
    CHECK(c.onFrame(f, 11000, now, r, tx, 4, n) && tx[0].find("rej10") != std::string::npos); NEAR(r.az, 0, 0);
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:P 10 20 123456{11", 12000, now, r, tx, 4, n) && tx[0].find("rej11") != std::string::npos);
    CHECK(c.onFrame("EA7JRS-9>APLRT1::EA7JRS-12:P 10 20 123456{12", 12000, 0, r, tx, 4, n) && tx[1] .find("ERR no time") != std::string::npos);
}

struct FakeHost : ApiHost {
    FakeRotor r;
    std::string cfg = "{\"wifi\":{\"ssid\":\"casa\"},\"name\":\"" + std::string(500, 'x') + "\"}";
    std::string applied;
    bool rebooted = false;
    Rotor& rotor() override { return r; }
    void info(JsonObject o) override { o["dev"] = "APRS LoRa+ Rotor"; o["ver"] = "5.4.7"; }
    std::string configJson() override { return cfg; }
    bool applyConfig(const std::string& j, std::string& e) override { JsonDocument d; if (deserializeJson(d, j)) { e = "json"; return false; } applied = j; return true; }
    bool calibrate(const char*, const char*, double, std::string&) override { return true; }
    bool setHere(const char*, double, std::string&) override { return true; }
    void raw(JsonObject o) override { o["az"] = 1234; }
    void clearFault() override {}
    void reboot() override { rebooted = true; }
    const char* pin() override { return "123456"; }
};

// Host con proteccion por viento: el rotor de verdad va detras de WindRotor, como en el firmware
struct WindHost : FakeHost {
    WindGuard g;
    WindRotor w{g};
    uint32_t t = 1000;
    WindHost() { w.attach(&r); }
    Rotor& rotor() override { return w; }
    WindGuard* wind() override { return &g; }
    uint32_t nowMs() override { return t; }
    const char* pin() override { return ""; }
    void clearFault() override { g.release(); }
};

static void testWind() {
    // Guarda sola
    WindGuard g;
    g.cfg.on = true; g.cfg.parkMs = 15; g.cfg.resumeMs = 10; g.cfg.holdMin = 15;
    CHECK(!g.update(8, 12, 270, 60, "OWM", 0) && !g.locked());
    CHECK(g.update(9, 16.5, 270, 60, "OWM", 1000) && g.locked());          // racha de 16,5: bloquea (true solo la primera vez)
    CHECK(!g.update(9, 17, 270, 60, "OWM", 2000) && g.locked());
    NEAR(g.peak(), 17, 1e-9);
    CHECK(!g.update(5, 8, 270, 0, "OWM", 2000 + 5 * 60000) && g.locked()); // calma, pero aun no pasan 15 min
    CHECK(g.holdLeftS(2000 + 5 * 60000) == 600);
    g.tick(2000 + 15 * 60000); CHECK(!g.locked());                          // 15 min sin rachas fuertes: libre
    CHECK(g.update(16, -1, -1, 0, "", 2000 + 16 * 60000) && g.locked());    // sin racha, cuenta el viento medio
    CHECK(!g.update(12, 13, -1, 0, "", 2000 + 40 * 60000) && g.locked());   // entre resume y park: sigue aparcado
    g.release(); CHECK(!g.locked());                                         // a mano
    CHECK(g.update(15, 15, -1, 0, "", 2000 + 41 * 60000));                   // la siguiente racha fuerte vuelve a bloquear
    g.cfg.on = false; g.tick(2000 + 42 * 60000); CHECK(!g.locked());
    CHECK(!g.update(30, 40, -1, 0, "", 2000 + 43 * 60000) && !g.locked());  // apagada: nunca bloquea
    CHECK(g.ageS(2000 + 43 * 60000 + 5000) == 5);

    // Por la API: aparca, rechaza movimientos, deja parar, "clear" libera
    WindHost h;
    h.g.cfg.on = true;
    ApiSession s;
    std::vector<std::string> o;
    s.handle("{\"c\":\"info\"}", h, o); CHECK(o[0].find("\"wind\":true") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"wx\",\"ws\":20,\"wg\":28.4,\"wd\":250,\"age\":120,\"src\":\"OWM\"}", h, o);
    CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"wx\"}" && h.r.parked && h.r.stopped && h.g.locked());
    o.clear(); s.handle("{\"c\":\"pos\",\"az\":100}", h, o); CHECK(o[0].find("rejected") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"move\",\"d\":\"cw\"}", h, o); CHECK(o[0].find("rejected") != std::string::npos);
    CHECK(!h.w.setAz(5) && h.w.stop() && h.w.park());
    h.t += 30000;
    o.clear(); s.handle("{\"c\":\"get\"}", h, o);
    CHECK(o[0].find("\"wind\":{\"on\":true,\"park\":15,\"lk\":true,\"ws\":20,\"wg\":28.4,\"wd\":250,\"pk\":28.4,\"bf\":8,\"age\":150,\"src\":\"OWM\",\"hold\":870}") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"clear\"}", h, o); CHECK(!h.g.locked());
    o.clear(); s.handle("{\"c\":\"pos\",\"az\":100}", h, o); CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"pos\"}");
    o.clear(); s.handle("{\"c\":\"wx\"}", h, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"wx\",\"ws\":-3}", h, o); CHECK(o[0].find("range") != std::string::npos);
    // Sin proteccion: "wx" no se conoce y "get" no lleva "wind"
    FakeHost f; ApiSession s2;
    o.clear(); s2.handle("{\"c\":\"auth\",\"pin\":\"123456\"}", f, o);
    o.clear(); s2.handle("{\"c\":\"wx\",\"ws\":3}", f, o); CHECK(o[0].find("no wind") != std::string::npos);
    o.clear(); s2.handle("{\"c\":\"get\"}", f, o); CHECK(o[0].find("wind") == std::string::npos);
    CHECK(std::string(faultText(F_WIND)) == "WIND");
    // Con anemómetro en la caja, el tiempo de internet no cuenta
    WindHost h2; h2.g.cfg.on = true; h2.g.local = true; ApiSession s3;
    o.clear(); s3.handle("{\"c\":\"wx\",\"ws\":30,\"wg\":40}", h2, o);
    CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"wx\"}" && !h2.g.locked() && !h2.g.have());
    h2.g.update(4, 6, -1, 0, "anemo", h2.t);
    o.clear(); s3.handle("{\"c\":\"get\"}", h2, o); CHECK(o[0].find("\"src\":\"anemo\",\"local\":true") != std::string::npos);
}

// Rotor en un barco: acimut verdadero <-> respecto a la proa, y volver a apuntar al girar
static void testHeading() {
    FakeRotor f; f.az = 0; f.maxA = 450;
    HeadingRotor h; h.attach(&f);
    double a, e;
    CHECK(h.setPos(100, 30) && f.az == 100);                 // apagado: tal cual
    h.enabled = true;
    CHECK(h.setPos(120, 30) && f.az == 120 && !h.active());  // sin rumbo aun: tal cual
    h.setHeading(90, 1000);
    CHECK(h.active() && h.minAz() == 0 && h.maxAz() == 360);
    h.getPos(a, e); NEAR(a, 210, 1e-9);                       // rotor a 120 de la proa con proa 090 = 210 verdadero
    CHECK(h.setPos(45, 10)); NEAR(f.az, 315, 1e-9); NEAR(f.el, 10, 1e-9);   // 45 - 90 = -45 -> 315
    h.getPos(a, e); NEAR(a, 45, 1e-9);
    // Gira el barco 2 grados: no se mueve; 5 grados: vuelve a apuntar (no antes de 1 s)
    h.setHeading(92, 1500); NEAR(f.az, 315, 1e-9);
    h.setHeading(95, 1800); NEAR(f.az, 315, 1e-9);           // aun no ha pasado 1 s
    h.setHeading(95, 2100); NEAR(f.az, 310, 1e-9);
    // Solapamiento (0-450): de las vueltas posibles, la mas cercana a donde esta
    f.az = 400; h.setHeading(0, 3000);
    CHECK(h.setAz(30)); NEAR(f.az, 390, 1e-9);                // 30 o 390: 390 esta a 10 grados
    f.az = 10; CHECK(h.setAz(30)); NEAR(f.az, 30, 1e-9);
    // Parar, aparcar o mover a mano dejan de seguir el rumbo
    CHECK(h.stop() && !h.hasTarget());
    const double before = f.az;
    h.setHeading(60, 9000); NEAR(f.az, before, 1e-9);
    CHECK(h.setPos(90, 0)); NEAR(f.az, 30, 1e-9);
    CHECK(h.move(MOVE_LEFT, 50) && !h.hasTarget());
    // Rumbo viejo: sigue con el ultimo y lo dice
    CHECK(!h.stale(15000) && h.stale(20001) && h.ageS(20001) == 11);
    // Detras de WindRotor: aparcado por viento rechaza y deja de seguir
    WindGuard g; g.cfg.on = true; g.cfg.parkMs = 15;
    WindRotor w{g}; w.attach(&f);
    HeadingRotor h2; h2.enabled = true; h2.attach(&w); h2.setHeading(10, 0);
    CHECK(h2.setPos(100, 0)); NEAR(f.az, 90, 1e-9);
    g.update(20, 25, -1, 0, "lan", 100);
    CHECK(!h2.setPos(200, 0) && !h2.hasTarget());
    // Rotor de 0-360 sin solapamiento: 350 - 10 = 340
    FakeRotor f3; f3.maxA = 360; HeadingRotor h3; h3.enabled = true; h3.attach(&f3); h3.setHeading(10, 0);
    CHECK(h3.setAz(350)); NEAR(f3.az, 340, 1e-9);
    NEAR(angDiff(350, 10), 20, 1e-9); NEAR(norm360(-725), 355, 1e-9);
}

// Host con compensacion de actitud: el rotor va detras de AttitudeRotor, como en el firmware
struct AttHost : FakeHost {
    AttitudeRotor a;
    uint32_t t = 1000;
    double savedR = 999, savedP = 999, savedY = 999;
    AttHost() { a.attach(&r); a.enabled = true; }
    Rotor& rotor() override { return a; }
    AttitudeRotor* attitude() override { return &a; }
    void saveAttZero(double rr, double pp, double yy) override { savedR = rr; savedP = pp; savedY = yy; }
    uint32_t nowMs() override { return t; }
    const char* pin() override { return ""; }
};

// Compensacion de actitud (escora / cabeceo / giro del mastil): matematica, cadena y orden "att"
// Giroscopios junto a la antena: lectores, rumbo con giro y compas, apuntar adelantado y sujetar contra el viento
struct StillRotor : FakeRotor { bool moving = false; uint32_t status() override { return moving ? (uint32_t)ST_MOVING : 0u; } };
static void testGyro() {
    using namespace RC::Gyro;
    // NMEA 2000: identificador, PGN y origen; 127257 y 127251 de ida y vuelta
    const uint32_t id = n2kId(127257, 0x23);
    CHECK(n2kPgn(id) == 127257 && n2kSrc(id) == 0x23);
    CHECK(n2kPgn(0x09F80123u) == 129025);                       // PDU2
    CHECK(n2kPgn(0x0CEA2301u) == 59904);                        // PDU1: el destino no cuenta
    uint8_t b[8]; double y, p, r, rt;
    make127257(1, 270, -3.5, 12.25, b);
    CHECK(parse127257(b, 8, y, p, r)); NEAR(wrap360(y), 270, 0.01); NEAR(p, -3.5, 0.01); NEAR(r, 12.25, 0.01);
    make127257(1, NAN, 4, NAN, b);
    CHECK(parse127257(b, 8, y, p, r) && isnan(y) && isnan(r)); NEAR(p, 4, 0.01);
    make127251(2, -7.5, b);
    CHECK(parse127251(b, 8, rt)); NEAR(rt, -7.5, 1e-4);
    make127251(2, NAN, b); CHECK(!parse127251(b, 8, rt));
    // WitMotion: CRC del ejemplo de su manual (50 03 00 3D 00 03 -> 99 86), peticion de 0x34-0x3F y respuesta
    { const uint8_t ex[6] = {0x50, 0x03, 0x00, 0x3D, 0x00, 0x03}; CHECK(crc16(ex, 6) == 0x8699); }
    uint8_t q[8]; CHECK(witRequest(0x50, q) == 8);
    CHECK(q[0] == 0x50 && q[1] == 0x03 && q[3] == 0x34 && q[5] == 12 && q[6] == 0x09 && q[7] == 0x80);
    uint8_t w[WIT_REPLY]; witReply(0x51, 200.0, 1.5, -2.0, 15.0, w);
    CHECK(witParse(w, WIT_REPLY, 0x51, y, p, r, rt)); NEAR(wrap360(y), 200, 0.02); NEAR(p, 1.5, 0.02); NEAR(r, -2, 0.02); NEAR(rt, 15, 0.1);
    CHECK(!witParse(w, WIT_REPLY, 0x50, y, p, r, rt));        // otra direccion
    w[10] ^= 1; CHECK(!witParse(w, WIT_REPLY, 0x51, y, p, r, rt));   // CRC mal
    // Montaje: signo (yaw antihorario) y cero
    Mount m; m.sign = -1; m.yawOff = 10; Sample sm; m.apply(sm, 30, 2, 1); NEAR(sm.yaw, 340, 1e-9);
    // Rumbo: se pega al compas al empezar, sigue al giro de la base y el compas corrige la deriva despacio
    HeadingFusion f; f.tauS = 10;
    f.compass(100, 0); f.base(40, NAN, 0);
    NEAR(f.heading(), 100, 1e-9);
    for (int i = 1; i <= 10; i++) { f.compass(100 + i, i * 100); f.base(40 + i, NAN, i * 100); }   // gira 10 grados/s
    NEAR(f.heading(), 110, 0.2); NEAR(f.rate(), 10, 0.5); NEAR(f.predicted(500), 115, 0.5);
    for (int i = 11; i <= 300; i++) { f.compass(110, i * 100); f.base(50 + (i - 10) * 0.01, 0.0, i * 100); }   // deriva 0,1 grados/s
    NEAR(f.heading(), 110, 1.0);                                // el compas se la quita
    NEAR(f.rate(), 0, 1e-9);                                    // la del sensor manda
    CHECK(f.have(30000) && !f.have(31001));
    // Rumbo adelantado y mas a menudo con el giroscopio
    FakeRotor fr; fr.az = 0; fr.maxA = 450;
    HeadingRotor h; h.attach(&fr); h.enabled = true; h.minIntervalMs = 200; h.leadMs = 500; h.stepDeg = 0.5;
    h.setRate(10); h.setHeading(90, 1000);
    CHECK(h.setAz(180)); NEAR(fr.az, 85, 1e-9);                 // 180 - (90 + 10 * 0,5)
    h.setHeading(91, 1100); NEAR(fr.az, 85, 1e-9);              // menos de 200 ms
    h.setHeading(92, 1250); NEAR(fr.az, 83, 1e-9);              // 180 - 97
    // Sujetar: el viento lleva la antena 4 grados; a los 0,8 s se corrige la orden
    StillRotor sr; sr.az = 100; sr.maxA = 450;
    HoldRotor hr; hr.attach(&sr); hr.enabled = true; hr.tol = 1; hr.maxCorr = 15; hr.slipDeg = 10;
    CHECK(hr.setPos(100, 20)); NEAR(sr.az, 100, 1e-9);
    hr.measure(100.3, 20, 0); hr.tick(10); CHECK(hr.pushes() == 0);
    hr.measure(96, 20, 100); hr.tick(100); hr.tick(500); NEAR(sr.az, 100, 1e-9);
    hr.tick(950); NEAR(sr.az, 104, 1e-9); CHECK(hr.pushes() == 1 && !hr.slip());
    double a, e; hr.getPos(a, e); NEAR(a, 100, 1e-9);           // a los clientes, el objetivo
    hr.measure(100.2, 20, 1000); hr.tick(1100); NEAR(hr.errAz(), -0.2, 1e-6);
    // Medida en la vuelta del rotor (solape)
    sr.az = 380; hr.measure(19, NAN, 1200); NEAR(hr.measuredAz(), 379, 1e-9);
    // Rotor con potenciometro: ve el empuje (dice 97 y la antena esta en 97): vuelve a mandar el objetivo sin desfase
    { StillRotor pr; pr.az = 100; HoldRotor ph; ph.attach(&pr); ph.enabled = true; ph.setPos(100, 0);
      pr.az = 97; ph.measure(97, NAN, 0); ph.tick(1); ph.tick(900); NEAR(pr.az, 100, 1e-9); NEAR(ph.corrAz(), 0, 1e-9); CHECK(ph.pushes() == 1); }
    // Con el rotor moviendose no empuja
    sr.az = 104; sr.moving = true; hr.measure(90, 20, 2000); hr.tick(2000); hr.tick(3000); CHECK(hr.pushes() == 1);
    sr.moving = false;
    // Viento que no deja: llega al tope de la correccion y salta SLIP
    for (int i = 0; i < 20; i++) { hr.measure(80, 20, 4000 + i * 1000); hr.tick(4000 + i * 1000); hr.tick(4900 + i * 1000); }
    CHECK(hr.slip()); NEAR(hr.corrAz(), 15, 1e-9); NEAR(sr.az, 115, 1e-9);
    CHECK(hr.setPos(120, 10) && !hr.slip());                    // objetivo nuevo: se quita
    hr.resetCorr(); CHECK(hr.setPos(120, 10)); NEAR(sr.az, 120, 1e-9);
    // Sin medida reciente no hace nada; apagado, tal cual
    hr.tick(60000); CHECK(isnan(hr.errAz()));
    hr.enabled = false; CHECK(hr.setPos(50, 5)); NEAR(sr.az, 50, 1e-9);
    CHECK(std::string(faultText(F_SLIP)) == "SLIP");
}

static void testAttitude() {
    double am, em, az, el;
    AttitudeRotor::aim(123, 45, 0, 0, 0, am, em); NEAR(am, 123, 1e-9); NEAR(em, 45, 1e-9);     // 0,0,0 no cambia
    AttitudeRotor::aim(80, 20, 15, -8, 5, am, em);
    AttitudeRotor::unaim(am, em, 15, -8, 5, az, el); NEAR(az, 80, 1e-9); NEAR(el, 20, 1e-9);   // ida y vuelta exacta
    AttitudeRotor::aim(0, 0, 20, 0, 0, am, em); NEAR(am, 0, 1e-9); NEAR(em, 0, 1e-9);           // objetivo en el eje de balanceo: sin cambio
    AttitudeRotor::aim(90, 0, 20, 0, 0, am, em); NEAR(em, 20, 1e-9);                            // a estribor en el horizonte: sube 20 al escorar 20
    // cadena: apagado pasa tal cual; encendido transforma y getPos devuelve nivelado
    FakeRotor f; AttitudeRotor a; a.attach(&f);
    CHECK(a.setPos(100, 30) && f.az == 100 && !a.active());
    a.enabled = true; a.setAttitude(20, 5, 0, 1000); CHECK(a.active());
    a.setPos(90, 0); a.getPos(az, el); NEAR(az, 90, 1e-6); NEAR(el, 0, 1e-6);
    // tara: parte de escora y cabeceo 0
    AttitudeRotor b; FakeRotor f2; b.attach(&f2); b.enabled = true; b.setAttitude(20, 5, 0, 1000);
    double zr, zp, zy; b.tare(zr, zp, zy); NEAR(zr, 20, 1e-9); NEAR(zp, 5, 1e-9);
    NEAR(b.roll(), 0, 1e-9); NEAR(b.pitch(), 0, 1e-9);
    b.setAttitude(22, 5, 0, 2000); NEAR(b.roll(), 2, 1e-9);
    // signos y dato viejo
    AttitudeRotor c; FakeRotor f3; c.attach(&f3); c.yawSign = -1; c.enabled = true; c.setAttitude(0, 0, 10, 1000);
    NEAR(c.yaw(), -10, 1e-9);
    CHECK(!c.stale(5000) && c.stale(6001) && c.ageS(6001) == 5);
    // orden "att" por el API: fija la actitud y la tara
    AttHost h; ApiSession s; std::vector<std::string> o;
    s.handle("{\"c\":\"att\",\"r\":10,\"p\":-4,\"y\":2}", h, o);
    CHECK(o.size() == 1 && o[0].find("\"ok\"") != std::string::npos);
    NEAR(h.a.roll(), 10, 1e-9); NEAR(h.a.pitch(), -4, 1e-9); NEAR(h.a.yaw(), 2, 1e-9);
    o.clear(); s.handle("{\"c\":\"att\",\"zero\":true}", h, o);
    CHECK(o.size() == 1 && o[0].find("\"ok\"") != std::string::npos);
    NEAR(h.a.roll(), 0, 1e-9); NEAR(h.savedR, 10, 1e-9); NEAR(h.savedP, -4, 1e-9);     // la tara se guarda en la configuracion
    o.clear(); s.handle("{\"c\":\"get\"}", h, o);
    CHECK(o.size() == 1); JsonDocument pe; deserializeJson(pe, o[0]);
    CHECK(pe["att"]["on"].as<bool>() && pe["att"]["r"].as<double>() == 0.0);           // el evento pos lleva "att"
}

// Filtro de posicion con el equipo parado (GPS): congela parado, histeresis para darlo por en marcha
static void testPosHold() {
    PosHold h;                 // startMs 0.97, stopMs 0.5, maxJumpM 15
    double a, o;
    h.update(36.721300, -4.421400, 0.0, a, o); CHECK(h.held()); NEAR(a, 36.721300, 1e-9); NEAR(o, -4.421400, 1e-9);
    // baile del fix (~2 m) con velocidad baja: devuelve la referencia congelada
    h.update(36.721315, -4.421390, 0.2, a, o); CHECK(h.held()); NEAR(a, 36.721300, 1e-9); NEAR(o, -4.421400, 1e-9);
    // histeresis: 3 lecturas rapidas seguidas para darlo por en marcha
    h.update(36.721320, -4.421390, 2.0, a, o); CHECK(h.held());
    h.update(36.721340, -4.421390, 2.0, a, o); CHECK(h.held());
    h.update(36.721360, -4.421390, 2.0, a, o); CHECK(!h.held()); NEAR(a, 36.721360, 1e-9);   // en marcha: sigue el fix
    // de vuelta a parado y salto grande (~30 m) sin velocidad fiable: reubica
    h.update(36.721300, -4.421400, 0.0, a, o); h.update(36.721300, -4.421400, 0.0, a, o); h.update(36.721300, -4.421400, 0.0, a, o);
    CHECK(h.held());
    h.update(36.721570, -4.421400, -1.0, a, o); CHECK(!h.held()); NEAR(a, 36.721570, 1e-9);   // ~30 m, sin velocidad
    // desactivado: siempre el fix en bruto
    PosHold h2; h2.enabled = false;
    h2.update(36.721300, -4.421400, 0.0, a, o); h2.update(36.721305, -4.421404, 0.0, a, o);
    CHECK(!h2.held()); NEAR(a, 36.721305, 1e-9); NEAR(o, -4.421404, 1e-9);
    NEAR(PosHold::distM(36.72, -4.42, 36.72, -4.42), 0, 1e-9);
    CHECK(PosHold::distM(0, 0, 0, 1) > 111000 && PosHold::distM(0, 0, 0, 1) < 111500);        // ~111,3 km por grado de longitud en el ecuador
}

// Tramas UBX del static hold de un u-blox conectado a la placa
static bool ubxOk(const std::string& f, uint8_t cls, uint8_t id, uint16_t len) {
    if (f.size() != (size_t)(8 + len)) return false;
    if ((uint8_t)f[0] != 0xB5 || (uint8_t)f[1] != 0x62) return false;
    if ((uint8_t)f[2] != cls || (uint8_t)f[3] != id) return false;
    if ((uint8_t)f[4] != (len & 0xFF) || (uint8_t)f[5] != (len >> 8)) return false;
    uint8_t a = 0, b = 0;
    for (size_t i = 2; i < f.size() - 2; i++) { a = (uint8_t)(a + (uint8_t)f[i]); b = (uint8_t)(b + a); }
    return (uint8_t)f[f.size() - 2] == a && (uint8_t)f[f.size() - 1] == b;
}
static void testUbx() {
    // M10 / X20: UBX-CFG-VALSET (0x06 0x8A), 15 bytes de payload
    std::string v = RC::ubxValsetHold(10, 2);
    CHECK(ubxOk(v, 0x06, 0x8A, 15));
    CHECK((uint8_t)v[6] == 0x00 && (uint8_t)v[7] == 0x03);                  // version 0, capas RAM+BBR
    CHECK((uint8_t)v[10] == 0x38 && (uint8_t)v[11] == 0x00 && (uint8_t)v[12] == 0x25 && (uint8_t)v[13] == 0x20);  // CFG-MOT-GNSSSPEED_THRS
    CHECK((uint8_t)v[14] == 10);                                            // 10 cm/s
    CHECK((uint8_t)v[15] == 0x3B && (uint8_t)v[18] == 0x30);                // CFG-MOT-GNSSDIST_THRS
    CHECK((uint8_t)v[19] == 2 && (uint8_t)v[20] == 0);                      // 2 m (U2 LE)
    // u-blox 8: UBX-CFG-NAV5 (0x06 0x24), 36 bytes, solo static hold
    std::string n = RC::ubxCfgNav5Hold(12, 3);
    CHECK(ubxOk(n, 0x06, 0x24, 36));
    CHECK((uint8_t)n[6] == 0x40 && (uint8_t)n[7] == 0x00);                  // mask = solo static hold
    CHECK((uint8_t)n[6 + 22] == 12);                                       // staticHoldThresh
    CHECK((uint8_t)n[6 + 28] == 3 && (uint8_t)n[6 + 29] == 0);              // staticHoldMaxDist
    // selector por chip; cms <= 0 o desconocido -> vacia
    CHECK(RC::ubxStaticHold("m10", 10, 2) == v);
    CHECK(RC::ubxStaticHold("m8", 12, 3) == n);
    CHECK(RC::ubxStaticHold("x20", 10, 2) == v);
    CHECK(RC::ubxStaticHold("m10", 0, 2).empty());
    CHECK(RC::ubxStaticHold("otro", 10, 2).empty());
}

// Anemómetro de cazoletas: impulsos -> viento, medio, racha
static void testAnemo() {
    Anemometer a;
    uint32_t total = 0, t = 0;
    a.sample(total, t);
    for (int i = 0; i < 60; i++) { t += 1000; total += 10; a.sample(total, t); }        // 10 Hz durante 1 min
    CHECK(a.have() && a.seconds() == 60);
    NEAR(a.hz(), 10, 1e-9); NEAR(a.windMs(), 10 * 2.4 / 3.6, 1e-9); NEAR(a.avgMs(120), 10 * 2.4 / 3.6, 1e-9);
    for (int i = 0; i < 3; i++) { t += 1000; total += 30; a.sample(total, t); }          // racha: 30 Hz durante 3 s
    for (int i = 0; i < 10; i++) { t += 1000; total += 10; a.sample(total, t); }
    NEAR(a.gustMs(), 30 * 2.4 / 3.6, 1e-9); NEAR(a.windMs(), 10 * 2.4 / 3.6, 1e-9);
    NEAR(a.avgMs(73), (70 * 10 + 90) / 73.0 * 2.4 / 3.6, 1e-9);
    t += 500; total += 99; a.sample(total, t);                                             // menos de 1 s: espera
    CHECK(a.seconds() == 73);
    t += 1000; a.sample(total, t);                                                         // 1,5 s con 99 impulsos = 66 Hz
    NEAR(a.hz(1), 66, 1e-9);
    t += 10000; a.sample(total, t); CHECK(!a.have());                                      // hueco de 10 s: de nuevo
    for (int i = 0; i < 3; i++) { t += 1000; a.sample(total, t); }
    CHECK(a.have() && a.windMs() == 0 && a.gustMs() == 0);
    a.kmhPerHz = 3.62;                                                                     // Davis
    CHECK(Anemometer::beaufort(0.2) == 0 && Anemometer::beaufort(5.0) == 3 && Anemometer::beaufort(17.2) == 8 && Anemometer::beaufort(40) == 12);
    ReedDebounce r;
    CHECK(r.accept(10000) && !r.accept(12000) && r.accept(15001) && r.accept(0xFFFFFFF0u) && r.accept(5000));   // vuelta del contador
}

static void testApi() {
    FakeHost h;
    ApiSession s;
    std::vector<std::string> o;
    s.handle("{\"c\":\"info\"}", h, o);
    CHECK(o.size() == 1 && o[0].find("\"e\":\"info\"") != std::string::npos && o[0].find("\"maxAz\":450") != std::string::npos && o[0].find("\"pin\":true") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"pos\",\"az\":10,\"el\":20}", h, o);
    CHECK(o[0] == "{\"e\":\"err\",\"c\":\"pos\",\"m\":\"auth required\"}");
    o.clear(); s.handle("{\"c\":\"auth\",\"pin\":\"000000\"}", h, o); CHECK(o[0].find("bad pin") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"auth\",\"pin\":\"123456\"}", h, o); CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"auth\"}");
    o.clear(); s.handle("{\"c\":\"pos\",\"az\":250.5,\"el\":300}", h, o); CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"pos\"}");
    NEAR(h.r.az, 250.5, 1e-9); NEAR(h.r.el, 180, 1e-9);
    o.clear(); s.handle("{\"c\":\"get\"}", h, o);
    CHECK(o[0].find("\"az\":250.5") != std::string::npos && o[0].find("\"mv\":true") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"move\",\"d\":\"ccw\",\"s\":30}", h, o); CHECK(h.r.lastMove == MOVE_LEFT && h.r.lastSpeed == 30);
    o.clear(); s.handle("{\"c\":\"move\",\"d\":\"sideways\"}", h, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); s.handle("no json", h, o); CHECK(o[0].find("bad json") != std::string::npos);
    // Configuracion por trozos: se lee y se vuelve a subir igual
    o.clear(); s.handle("{\"c\":\"cfgget\"}", h, o);
    CHECK(o.size() == (h.cfg.size() + CFG_CHUNK - 1) / CFG_CHUNK);
    std::string back;
    for (auto& l : o) {
        JsonDocument d; deserializeJson(d, l);
        back += d["d"].as<const char*>();
        CHECK(l.size() < 244);
    }
    CHECK(back == h.cfg);
    std::vector<std::string> pieces = o, o2;
    for (auto& l : pieces) {
        JsonDocument d; deserializeJson(d, l);
        d["c"] = "cfgset"; d.remove("e");
        std::string line; serializeJson(d, line);
        s.handle(line, h, o2);
    }
    CHECK(o2.back().find("\"done\":true") != std::string::npos && h.applied == h.cfg);
    o2.clear(); s.handle("{\"c\":\"cfgset\",\"i\":1,\"n\":3,\"d\":\"x\"}", h, o2); CHECK(o2[0].find("order") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"reboot\"}", h, o); CHECK(h.rebooted);
    o.clear(); s.handle("{\"c\":\"raw\"}", h, o); CHECK(o[0] == "{\"e\":\"raw\",\"az\":1234}");
}


// ------------------------------------------------------------------------------------------------- CAT
static std::string hexs(const std::string& s) { std::string o; char b[4]; for (unsigned char c : s) { snprintf(b, sizeof b, "%02X ", c); o += b; } return o; }
static void feedS(CatEngine& e, const std::string& s, uint32_t t) { e.feed((const uint8_t*)s.data(), s.size(), t); }

static void testCatCiv() {
    CivEngine e; e.addr = 0xA2;
    std::string out;
    e.tick(0, out);
    CHECK(hexs(out) == "FE FE A2 E0 03 FD ");                       // consulta de frecuencia
    feedS(e, out, 5);                                                // eco del bus: se ignora
    CHECK(!e.state().link);
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x03\x00\x50\x82\x45\x01\xFD", 11), 20);
    CHECK(e.state().link && e.state().freq == 145825000ULL);
    out.clear(); e.tick(200, out); CHECK(hexs(out) == "FE FE A2 E0 04 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x04\x05\x01\xFD", 8), 210);
    CHECK(e.state().mode == "FM");
    out.clear(); e.tick(400, out); CHECK(hexs(out) == "FE FE A2 E0 1C 00 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x1C\x00\x01\xFD", 8), 410); CHECK(e.state().ptt);
    out.clear(); e.tick(600, out); CHECK(hexs(out) == "FE FE A2 E0 15 02 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x15\x02\x01\x20\xFD", 9), 610); CHECK(e.state().smeter == 9);
    out.clear(); e.tick(800, out); CHECK(hexs(out) == "FE FE A2 E0 1A 06 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x1A\x06\x01\x01\xFD", 9), 810); CHECK(e.state().mode == "PKTFM");
    out.clear(); e.tick(1000, out); CHECK(hexs(out) == "FE FE A2 E0 25 01 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\xFA\xFD", 6), 1010);  // NG: sin orden 0x25, no se vuelve a pedir
    out.clear(); e.tick(1200, out); CHECK(hexs(out) == "FE FE A2 E0 15 11 FD ");   // emitiendo: medidor de potencia
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x15\x11\x01\x28\xFD", 9), 1205);
    CHECK(e.ext() && e.ext()->lv.count("RFPOWER_METER") && fabs(e.ext()->lv.at("RFPOWER_METER") - 128 / 255.0) < 1e-6);
    out.clear(); e.tick(1330, out); CHECK(hexs(out) == "FE FE A2 E0 03 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\x03\x00\x00\x07\x14\x00\xFD", 11), 1335);
    CHECK(e.state().freq == 14070000ULL);
    // Órdenes
    CHECK(e.setFreq(145800000ULL));
    out.clear(); e.tick(1400, out); CHECK(hexs(out) == "FE FE A2 E0 05 00 00 80 45 01 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 1405);
    CHECK(e.setMode("DIG"));
    out.clear(); e.tick(1500, out); CHECK(hexs(out) == "FE FE A2 E0 06 01 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 1505);
    out.clear(); e.tick(1600, out); CHECK(hexs(out) == "FE FE A2 E0 1A 06 01 01 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 1605);
    CHECK(!e.setPtt(true));                                          // PTT no permitido
    e.allowPtt = true; CHECK(e.setPtt(true));
    out.clear(); e.tick(1700, out); CHECK(hexs(out) == "FE FE A2 E0 1C 00 01 FD ");
    feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 1705);
    CHECK(e.setTxFreq(435100000ULL));
    out.clear(); e.tick(1800, out); CHECK(hexs(out) == "FE FE A2 E0 25 01 00 00 10 35 04 FD ");
    // Transceive: la emisora manda la frecuencia sola (a 00)
    feedS(e, std::string("\xFE\xFE\x00\xA2\x00\x00\x25\x83\x45\x01\xFD", 11), 1810);
    CHECK(e.state().freq == 145832500ULL);
    // Sin respuesta: se pierde el enlace
    CivEngine m; out.clear();
    for (uint32_t t = 0; t < 4000; t += 50) m.tick(t, out);
    CHECK(!m.state().link);
    NEAR(CivEngine::unbcd((const uint8_t*)"\x00\x00\x00\x00\x10", 5), 1000000000.0, 0.5);
}

static void testCatYaesu() {
    YaesuEngine e;
    std::string out;
    e.tick(0, out); CHECK(out == "FA;");
    feedS(e, "FA145825000;", 10); CHECK(e.state().link && e.state().freq == 145825000ULL);
    out.clear(); e.tick(200, out); CHECK(out == "MD0;");
    feedS(e, "MD04;", 210); CHECK(e.state().mode == "FM");
    out.clear(); e.tick(400, out); CHECK(out == "TX;");
    feedS(e, "TX0;", 410); CHECK(!e.state().ptt);
    out.clear(); e.tick(600, out); CHECK(out == "SM0;");
    feedS(e, "SM0120;", 610); CHECK(e.state().smeter == 9);
    out.clear(); e.tick(800, out); CHECK(out == "FB;");
    feedS(e, "FB435100000;", 810); CHECK(e.state().txFreq == 435100000ULL);
    CHECK(e.setFreq(7074000)); out.clear(); e.tick(1000, out); CHECK(out == "FA007074000;");
    CHECK(e.setMode("PKTUSB")); out.clear(); e.tick(1100, out); CHECK(out == "MD0C;");
    CHECK(!e.setMode("XYZ"));
    feedS(e, "?;", 1110);
    e.allowPtt = true; e.setPtt(true); out.clear(); e.tick(1200, out); CHECK(out == "TX1;");
    feedS(e, "MD0C;", 1300); CHECK(e.state().mode == "PKTUSB");
}

static void testCatKenwood() {
    KenwoodEngine e;
    std::string out;
    e.tick(0, out); CHECK(out == "IF;");
    // IF: frecuencia, 5 huecos, RIT, RIT, XIT, banco, memoria, TX, modo, VFO, barrido, split, tono, nº tono, desplazamiento
    feedS(e, "IF00014074000     +00000000012001000000;", 10);
    CHECK(e.state().link && e.state().freq == 14074000ULL && e.state().ptt && e.state().mode == "USB" && e.state().vfo == 'A' && e.state().split);
    out.clear(); e.tick(200, out); CHECK(out == "SM0;");
    feedS(e, "SM00015;", 210); CHECK(e.state().smeter == 9);
    out.clear(); e.tick(400, out); CHECK(out == "FB;");
    feedS(e, "FB00014076000;", 410); CHECK(e.state().txFreq == 14076000ULL && e.state().freq == 14074000ULL);
    out.clear(); e.tick(600, out); CHECK(out == "DA;");
    feedS(e, "DA1;", 610); CHECK(e.state().mode == "PKTUSB");
    CHECK(e.setFreq(145800000)); out.clear(); e.tick(800, out); CHECK(out == "FA00145800000;");
    CHECK(e.setMode("CW")); out.clear(); e.tick(900, out); CHECK(out == "MD3;");
    out.clear(); e.tick(950, out); CHECK(out == "DA0;");
    CHECK(e.toggleVfo()); out.clear(); e.tick(1000, out); CHECK(out == "FR1;FT1;" && e.state().vfo == 'B');
    feedS(e, "SM0030;", 1010); CHECK(e.state().smeter == 15);
}

static void testCatYaesu5() {
    Yaesu5Engine e;
    std::string out;
    e.tick(0, out); CHECK(hexs(out) == "00 00 00 00 03 ");
    feedS(e, std::string("\x14\x52\x50\x00\x01", 5), 20);
    CHECK(e.state().link && e.state().freq == 145250000ULL && e.state().mode == "USB");
    out.clear(); e.tick(200, out); CHECK(hexs(out) == "00 00 00 00 E7 ");
    feedS(e, std::string("\x09", 1), 210); CHECK(e.state().smeter == 9);
    out.clear(); e.tick(400, out); CHECK(hexs(out) == "00 00 00 00 F7 ");
    feedS(e, std::string("\x7F", 1), 410); CHECK(e.state().ptt);
    CHECK(e.setFreq(145825000)); out.clear(); e.tick(600, out); CHECK(hexs(out) == "14 58 25 00 01 ");
    CHECK(e.setMode("FM")); out.clear(); e.tick(700, out); CHECK(hexs(out) == "08 00 00 00 07 ");
    CHECK(!e.setTxFreq(435000000));
    e.allowPtt = true; e.setPtt(false); out.clear(); e.tick(800, out); CHECK(hexs(out) == "00 00 00 00 88 ");
}

// CTCSS de la subida (satélites FM): las órdenes de cada marca
static void testCatTone() {
    CHECK(toneIndex(CTCSS50, 50, 670) == 0 && toneIndex(CTCSS50, 50, 744) == 3 && toneIndex(CTCSS50, 50, 1598) == 26 && toneIndex(CTCSS50, 50, 2541) == 49);
    CHECK(toneIndex(CTCSS42, 41, 1622) == 26 && toneIndex(CTCSS42, 41, 1598) == -1 && toneIndex(CTCSS42, 41, 671) == 0);
    {   // Icom: 1B 00 00 06 70 y 16 42 01
        CivEngine e; e.addr = 0xA2; std::string out;
        CHECK(e.setTone(670) && e.state().tone == 670);
        e.tick(0, out); CHECK(hexs(out) == "FE FE A2 E0 1B 00 00 06 70 FD ");
        feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 10);
        out.clear(); e.tick(100, out); CHECK(hexs(out) == "FE FE A2 E0 16 42 01 FD ");
        feedS(e, std::string("\xFE\xFE\xE0\xA2\xFB\xFD", 6), 110);
        CHECK(e.setTone(0) && e.state().tone == 0);
        out.clear(); e.tick(200, out); CHECK(hexs(out) == "FE FE A2 E0 16 42 00 FD ");
        CHECK(!e.setTone(3000));
    }
    {   // Yaesu de texto: CN00nnn; CT02;
        YaesuEngine e; std::string out;
        CHECK(e.setTone(744)); e.tick(0, out); CHECK(out == "CN00003;CT02;");
        CHECK(e.setTone(0)); out.clear(); e.tick(100, out); CHECK(out == "CT00;");
        CHECK(!e.setTone(1500));
    }
    {   // Kenwood: TS-2000 desde 01, TS-590 desde 00
        KenwoodEngine e; std::string out;
        CHECK(e.setTone(670)); e.tick(0, out); CHECK(out == "TN01;TO1;");
        e.toneBase = 0; CHECK(e.setTone(885)); out.clear(); e.tick(100, out); CHECK(out == "TN08;TO1;");
        CHECK(e.setTone(0)); out.clear(); e.tick(200, out); CHECK(out == "TO0;");
    }
    {   // FT-817: 08 85 08 85 0B y 4A 00 00 00 0A
        Yaesu5Engine e; std::string out;
        CHECK(e.setTone(885)); e.tick(0, out); CHECK(hexs(out) == "08 85 08 85 0B ");
        out.clear(); e.tick(100, out); CHECK(hexs(out) == "4A 00 00 00 0A ");
        CHECK(e.setTone(0)); out.clear(); e.tick(200, out); CHECK(hexs(out) == "8A 00 00 00 0A ");
    }
    {   // rigctl: C 670 y U TONE 1
        RigctlClientEngine e; std::string out;
        e.onConnect(0);
        CHECK(e.setTone(670)); e.tick(0, out); CHECK(out == "C 670\n");
        feedS(e, "RPRT 0\n", 10);
        out.clear(); e.tick(100, out); CHECK(out == "U TONE 1\n");
    }
    {   // rigctld de la caja: c / C / u / U
        YaesuEngine e; RigctlSession s; std::string r;
        s.feed("C 670\n", 6, e, r); CHECK(r == "RPRT 0\n" && e.state().tone == 670);
        r.clear(); s.feed("c\n", 2, e, r); CHECK(r == "670\n");
        r.clear(); s.feed("U TONE 0\n", 9, e, r); CHECK(r == "RPRT 0\n" && e.state().tone == 0);
        r.clear(); s.feed("u TONE\n", 7, e, r); CHECK(r == "0\n");
        r.clear(); s.feed("U TONE 1\n", 9, e, r); CHECK(r == "RPRT 0\n" && e.state().tone == 670);
        r.clear(); s.feed("U NB 1\n", 7, e, r); CHECK(r == "RPRT -4\n");
    }
}

// Bus RS485 con direcciones (pasarela 4)
static void testRsBus() {
    using namespace RsBus;
    CHECK(lastNumber("0") == 0 && lastNumber("160,50") == 160.5 && lastNumber("151,30;20") == 20 && lastNumber("KW Beam") == 0);
    CHECK(lastNumber("-3.5") == -3.5 && lastNumber("A1;B2,25") == 2.25);
    CHECK(fmtNum(27) == "27" && fmtNum(187.5) == "187,5" && fmtNum(23.25) == "23,25");
    CHECK(frame(3, 20, "GETPOSDG", "0") == "#3:20:GETPOSDG:0:23$");
    CHECK(frame(3, 20, "SETPOSDG", fmtDeg(160.5)) == "#3:20:SETPOSDG:160,50:183,5$");
    CHECK(frame(3, 21, "STOP", "0") == "#3:21:STOP:0:24$");
    Msg m;
    CHECK(parse("20:3:ACK_GETPOSDG:372,04:395,04", m) && m.src == 20 && m.dst == 3 && m.cmd == "ACK_GETPOSDG" && fabs(num(m.params) - 372.04) < 1e-9);
    CHECK(parse("20:3:ACK_GETPOSDG:160,00:183.00", m));            // suma con punto y ceros
    CHECK(!parse("20:3:ACK_GETPOSDG:160,00:184", m));              // suma mala
    CHECK(!parse("20:3:ACK_GETPOSDG", m) && !parse("x:3:A:1:4", m));
    Reader rd; int got = 0;
    const char* stream = "basura#20:255:ERR:16:291$##21:3:ACK_STOP:1:25$#20:3:NAK_SETPOSDG:1:9$";
    std::vector<Msg> ms;
    for (const char* p = stream; *p; p++) if (rd.push(*p, m)) { got++; ms.push_back(m); }
    CHECK(got == 2 && ms[0].cmd == "ERR" && ms[0].dst == 255 && num(ms[0].params) == 16 && ms[1].cmd == "ACK_STOP");
    CHECK(std::string(serialProtoName(SP_RSBUS)) == "RS485 bus");
}

static void testRigctld() {
    YaesuEngine e;
    std::string out;
    e.tick(0, out); feedS(e, "FA145825000;", 5);
    out.clear(); e.tick(200, out); feedS(e, "MD04;", 205);
    RigctlSession s;
    std::string r;
    s.feed("f\n", strlen("f\n"), e, r); CHECK(r == "145825000\n");
    r.clear(); s.feed("m\n", strlen("m\n"), e, r); CHECK(r == "FM\n15000\n");
    r.clear(); s.feed("F 145800000\n", strlen("F 145800000\n"), e, r); CHECK(r == "RPRT 0\n" && e.state().freq == 145800000ULL);
    r.clear(); s.feed("\\set_freq 145790000.000000\n", strlen("\\set_freq 145790000.000000\n"), e, r); CHECK(r == "RPRT 0\n" && e.state().freq == 145790000ULL);
    r.clear(); s.feed("T 1\n", strlen("T 1\n"), e, r); CHECK(r == "RPRT -9\n");          // PTT no permitido
    r.clear(); s.feed("M USB 2400\n", strlen("M USB 2400\n"), e, r); CHECK(r == "RPRT 0\n" && e.state().mode == "USB");
    r.clear(); s.feed("I 435100000\n", strlen("I 435100000\n"), e, r); CHECK(r == "RPRT 0\n" && e.state().txFreq == 435100000ULL);
    r.clear(); s.feed("i\n", strlen("i\n"), e, r); CHECK(r == "435100000\n");
    r.clear(); s.feed("v\n", strlen("v\n"), e, r); CHECK(r == "VFOA\n");
    r.clear(); s.feed("l STRENGTH\n", strlen("l STRENGTH\n"), e, r); CHECK(r == "-54\n");
    r.clear(); s.feed("\\chk_vfo\n", strlen("\\chk_vfo\n"), e, r); CHECK(r == "0\n");
    r.clear(); s.feed("\\dump_state\n", strlen("\\dump_state\n"), e, r);
    CHECK(r.compare(0, 6, "0\n2\n2\n") == 0 && r.find("0 0 0 0 0 0 0\n") != std::string::npos);
    int lines = 0; for (char c : r) if (c == '\n') lines++;
    CHECK(lines > 30);
    r.clear(); s.feed("x\n", strlen("x\n"), e, r); CHECK(r == "USB\n2400\n");
    r.clear(); s.feed("Z\n", strlen("Z\n"), e, r); CHECK(r == "RPRT -4\n");
    bool closed = s.feed("q\n", strlen("q\n"), e, r); CHECK(closed);
}

static void testCatTracker() {
    NEAR((double)dopplerRx(145800000ULL, 7.0), 145800000.0 - 145800000.0 * 7.0 / 299792.458, 1.0);
    NEAR((double)dopplerTx(437800000ULL, -7.0), 437800000.0 - 437800000.0 * 7.0 / 299792.458, 1.0);
    YaesuEngine e;
    std::string out;
    e.tick(0, out); feedS(e, "FA145800000;", 5);
    CatTracker t;
    t.update("ISS", 145800000ULL, 145990000ULL, -6.5, 100);
    t.step(e, 1000);
    CHECK(e.state().freq == dopplerRx(145800000ULL, -6.5) && e.state().txFreq == dopplerTx(145990000ULL, -6.5));
    CHECK(t.doppler > 3000 && t.doppler < 3300);
    const size_t q = e.queued();
    t.update("ISS", 145800000ULL, 145990000ULL, -6.5001, 1200);
    t.step(e, 1600);
    CHECK(e.queued() == q);                                          // cambio menor que el paso: no manda nada
    t.enabled = false; t.update("ISS", 145800000ULL, 0, 5.0, 2000); t.step(e, 3000);
    CHECK(e.queued() == q);
    t.enabled = true; t.step(e, 30000);
    CHECK(!t.active);                                                // sin datos: se apaga
    CHECK(normMode("dig") == "PKTUSB" && normMode("fm-n") == "FM" && normMode("CW-L") == "CWR");
    CHECK(smeterFrom255(0) == 0 && smeterFrom255(120) == 9 && smeterFrom255(241) == 15 && smeterFrom30(30) == 15 && smeterDb(9) == 0);
}

struct CatHost : FakeHost {
    YaesuEngine y;
    CatTracker tr;
    bool pa = false;
    Rig* rig() override { return &y; }
    CatTracker* catTracker() override { return &tr; }
    bool catPttAllowed() override { return pa; }
    uint32_t nowMs() override { return 5000; }
};

static void testCatApi() {
    CatHost h;
    ApiSession s;
    std::vector<std::string> o;
    std::string out;
    h.y.tick(0, out); feedS(h.y, "FA145825000;", 5);
    s.handle("{\"c\":\"auth\",\"pin\":\"123456\"}", h, o);
    o.clear(); s.handle("{\"c\":\"cat\"}", h, o);
    if (o[0].find("145825000") == std::string::npos) printf("%s\n", o[0].c_str());
    CHECK(o[0].find("\"e\":\"cat\"") != std::string::npos && o[0].find("\"f\":145825000") != std::string::npos && o[0].find("\"l\":true") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"catset\",\"f\":145800000,\"m\":\"FM\"}", h, o);
    CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"catset\"}" && h.y.state().freq == 145800000ULL && h.y.state().mode == "FM");
    o.clear(); s.handle("{\"c\":\"catset\",\"ptt\":true}", h, o); CHECK(o[0].find("ptt not allowed") != std::string::npos);
    h.pa = true; h.y.allowPtt = true;
    o.clear(); s.handle("{\"c\":\"catset\",\"ptt\":true}", h, o); CHECK(o[0].find("ok") != std::string::npos && h.y.state().ptt);
    o.clear(); s.handle("{\"c\":\"cattrack\",\"name\":\"ISS\",\"dl\":145800000,\"ul\":145990000,\"rr\":-6.5}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && h.tr.active && h.tr.name == "ISS" && h.tr.upd == 5000);
    o.clear(); s.handle("{\"c\":\"cattrack\",\"on\":false}", h, o); CHECK(!h.tr.enabled);
    o.clear(); s.handle("{\"c\":\"info\"}", h, o); CHECK(o[0].find("\"cat\":true") != std::string::npos);
    FakeHost nh; ApiSession s2;
    o.clear(); s2.handle("{\"c\":\"cat\"}", nh, o); CHECK(o[0].find("no cat") != std::string::npos);
}

static std::string wsServer(int op, const std::string& p) {        // trama del servidor (sin máscara)
    std::string f; f += (char)(0x80 | op);
    if (p.size() < 126) f += (char)p.size(); else if (p.size() < 65536) { f += (char)126; f += (char)(p.size() >> 8); f += (char)(p.size() & 255); }
    else { f += (char)127; for (int i = 7; i >= 0; i--) f += (char)((uint64_t)p.size() >> (8 * i)); }
    return f + p;
}
static std::string wsUnmask(const std::string& f) {                  // trama del cliente -> texto
    size_t hl = 2; size_t n = (uint8_t)f[1] & 0x7F;
    if (n == 126) { n = ((uint8_t)f[2] << 8) | (uint8_t)f[3]; hl = 4; }
    std::string p = f.substr(hl + 4, n);
    for (size_t i = 0; i < p.size(); i++) p[i] ^= f[hl + (i % 4)];
    return p;
}
static std::vector<std::string> wsSplit(const std::string& s) {
    std::vector<std::string> v; size_t i = 0;
    while (i + 2 <= s.size()) { size_t n = (uint8_t)s[i + 1] & 0x7F, hl = 2; if (n == 126) { n = ((uint8_t)s[i + 2] << 8) | (uint8_t)s[i + 3]; hl = 4; } v.push_back(wsUnmask(s.substr(i, hl + 4 + n))); i += hl + 4 + n; }
    return v;
}

static void testSdrConnect() {
    SdrConnectEngine e;
    e.onConnect(0);
    std::string out;
    e.tick(0, out);
    CHECK(out.compare(0, 16, "GET / HTTP/1.1\r\n") == 0 && out.find("Upgrade: websocket") != std::string::npos && out.find("Sec-WebSocket-Key:") != std::string::npos);
    CHECK(!e.setFreq(145800000));                                    // aún sin WebSocket
    feedS(e, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n", 50);
    CHECK(e.handshaken() && e.state().link);
    out.clear();
    for (uint32_t t = 60; t < 400; t += 10) e.tick(t, out);
    std::vector<std::string> m = wsSplit(out);
    CHECK(m.size() >= 5 && m[0] == "{\"event_type\":\"get_property\",\"property\":\"device_vfo_frequency\",\"device\":\"primary\",\"value\":\"\"}");
    feedS(e, wsServer(1, "{\"event_type\":\"property_changed\",\"property\":\"device_vfo_frequency\",\"value\":\"145800000\"}"), 500);
    feedS(e, wsServer(1, "{\"event_type\":\"get_property_response\",\"property\":\"demodulator\",\"value\":\"NFM\"}"), 510);
    feedS(e, wsServer(2, std::string(5000, '\x11')), 520);         // espectro: se salta
    feedS(e, wsServer(1, "{\"event_type\":\"property_changed\",\"property\":\"signal_power\",\"value\":-73.2}"), 530);
    feedS(e, wsServer(1, "{\"event_type\":\"get_property_response\",\"property\":\"device_center_frequency\",\"value\":\"145000000\"}"), 540);
    feedS(e, wsServer(1, "{\"event_type\":\"get_property_response\",\"property\":\"device_sample_rate\",\"value\":\"2000000\"}"), 550);
    CHECK(e.state().freq == 145800000ULL && e.state().mode == "FM" && e.state().smeter == 9);
    out.clear(); e.tick(2000, out); out.clear();
    CHECK(e.setFreq(146500000ULL) && e.setMode("USB"));
    for (uint32_t t = 2100; t < 2300; t += 30) e.tick(t, out);
    m = wsSplit(out);
    CHECK(m.size() >= 3 && m[0].find("device_center_frequency") != std::string::npos && m[0].find("146500000") != std::string::npos);
    CHECK(m[1].find("\"device_vfo_frequency\",\"device\":\"primary\",\"value\":\"146500000\"") != std::string::npos && m[2].find("\"value\":\"USB\"") != std::string::npos);
    e.allowPtt = true; CHECK(!e.setPtt(true) && !e.setTxFreq(435000000));     // receptor
    out.clear(); feedS(e, wsServer(9, "hi"), 3000); e.tick(3100, out);
    CHECK(!out.empty() && ((uint8_t)out[0] & 0x0F) == 10 && wsUnmask(out) == "hi");   // pong
    CHECK(!e.stale(5000) && e.stale(10000));
    CHECK(jsonField("{\"a\":\"x\\\"y\",\"b\": 12.5}", "a") == "x\"y" && jsonField("{\"a\":1,\"b\": 12.5}", "b") == "12.5");
}

static void testRigctlClient() {
    RigctlClientEngine e;
    e.onConnect(0);
    std::string out;
    e.tick(0, out); CHECK(out == "f\n");
    feedS(e, "145800000\n", 10); CHECK(e.state().link && e.state().freq == 145800000ULL);
    out.clear(); e.tick(300, out); CHECK(out == "m\n");
    feedS(e, "FM\n15000\n", 310); CHECK(e.state().mode == "FM");
    out.clear(); e.tick(600, out); CHECK(out == "l STRENGTH\n");
    feedS(e, "RPRT -11\n", 610);                                    // SDR++ no lo tiene: no se vuelve a pedir
    out.clear(); e.tick(900, out); CHECK(out == "t\n");
    feedS(e, "0\n", 910);
    out.clear(); e.tick(1200, out); CHECK(out == "i\n");
    feedS(e, "RPRT -4\n", 1210);
    out.clear(); e.tick(1400, out); CHECK(out == "l ?\n");           // qué mandos tiene (SDR++: ninguno)
    feedS(e, "RPRT -11\n", 1410);
    out.clear(); e.tick(1700, out); CHECK(out == "f\n"); feedS(e, "145800000\n", 1710);
    out.clear(); e.tick(2000, out); CHECK(out == "m\n"); feedS(e, "USB\n2400\n", 2010);
    out.clear(); e.tick(2300, out); CHECK(out == "f\n");            // sin «l»: repite la frecuencia
    feedS(e, "145800000\n", 2310);
    CHECK(e.setFreq(145825000)); out.clear(); e.tick(2600, out); CHECK(out == "F 145825000\n");
    feedS(e, "RPRT 0\n", 2610);
    CHECK(e.setMode("dig")); out.clear(); e.tick(2700, out); CHECK(out == "M PKTUSB 0\n");
}

// Mandos de Hamlib por rigctld: lo que tiene la emisora, leerlos uno por ronda y cambiarlos
static void testRigctlExt() {
    RigctlClientEngine e;
    e.onConnect(0);
    std::string out;
    uint32_t t = 0;
    auto step = [&](const char* want, const char* reply) {
        t += 400; out.clear(); e.tick(t, out);
        const bool okk = out == want;
        if (!okk) printf("  esperaba «%s», sale «%s»\n", want, out.c_str());
        CHECK(okk);
        feedS(e, reply, t + 10);
    };
    step("f\n", "14074000\n"); step("m\n", "USB\n2400\n"); step("l STRENGTH\n", "-12\n"); step("t\n", "0\n"); step("i\n", "14074000\n");
    step("l ?\n", "PREAMP ATT AF RF SQL RFPOWER AGC SWR ALC RFPOWER_METER STRENGTH \n");
    CHECK(e.ext() == nullptr);                                      // aún no sabe nada de valor
    step("f\n", "14074000\n"); step("m\n", "USB\n2400\n"); step("l STRENGTH\n", "-12\n"); step("t\n", "0\n"); step("i\n", "14074000\n");
    step("L ?\n", "PREAMP ATT AF RF SQL RFPOWER AGC\n");
    step("f\n", "14074000\n"); step("m\n", "USB\n2400\n"); step("l STRENGTH\n", "-12\n"); step("t\n", "0\n"); step("i\n", "14074000\n");
    step("u ?\n", "NB NR ANF LOCK\n");
    step("f\n", "14074000\n"); step("m\n", "USB\n2400\n"); step("l STRENGTH\n", "-12\n"); step("t\n", "0\n"); step("i\n", "14074000\n");
    step("U ?\n", "NB NR ANF\n");
    CHECK(e.ext() && RigExt::has(e.ext()->setLv, "RFPOWER") && RigExt::has(e.ext()->setFn, "NB") && !RigExt::has(e.ext()->setFn, "LOCK"));
    step("f\n", "14074000\n"); step("m\n", "USB\n2400\n"); step("l STRENGTH\n", "-12\n"); step("t\n", "0\n"); step("i\n", "14074000\n");
    step("l RFPOWER\n", "0.500000\n");
    CHECK(fabs(e.ext()->lv.at("RFPOWER") - 0.5) < 1e-6);
    // Cambiar: potencia y NB; lo que la emisora no deja, no
    CHECK(e.setLevel("RFPOWER", 0.25)); t += 400; out.clear(); e.tick(t, out); CHECK(out == "L RFPOWER 0.25\n"); feedS(e, "RPRT 0\n", t + 10);
    CHECK(e.setFunc("NB", true)); t += 400; out.clear(); e.tick(t, out); CHECK(out == "U NB 1\n"); feedS(e, "RPRT 0\n", t + 10);
    CHECK(!e.setFunc("LOCK", true) && !e.setLevel("KEYSPD", 20) && !e.setRit(100));
    // API: el evento lleva los mandos y catset los cambia
    struct H : FakeHost {
        RigctlClientEngine* r = nullptr;
        Rig* rig() override { return r; }
        const char* pin() override { return ""; }
    } h;
    h.r = &e;
    ApiSession s;
    std::vector<std::string> o;
    s.handle("{\"c\":\"cat\"}", h, o);
    CHECK(o.size() == 1 && o[0].find("\"x\":{") != std::string::npos && o[0].find("[\"RFPOWER\",0.25]") != std::string::npos && o[0].find("\"fn:NB\"") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"catset\",\"lvl\":\"AF\",\"v\":0.3}", h, o); o.clear(); s.handle("{\"c\":\"catset\",\"fn\":\"NR\",\"on\":false}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && fabs(e.ext()->lv.at("AF") - 0.3) < 1e-6 && e.ext()->fn.at("NR") == false);
    o.clear(); s.handle("{\"c\":\"catset\",\"fn\":\"LOCK\",\"on\":true}", h, o); CHECK(o[0].find("rejected") != std::string::npos);
}

// Seguir el sol y la luna (formulas del nucleo del plotter: Meeus)
struct SkyHost : FakeHost {
    SkyRotor sk;
    int64_t unixS = 1794490200;                              // 2026-11-12 13:30 UTC
    uint32_t t = 5000;
    SkyHost() { sk.attach(&r); }
    Rotor& rotor() override { return sk; }
    SkyRotor* sky() override { return &sk; }
    uint32_t nowMs() override { return t; }
    const char* pin() override { return ""; }
    bool skyStart(int target, std::string& e) override {
        if (!sk.start(target, 36.53, -6.29, true, unixS, t)) { e = "no position/time"; return false; }
        return true;
    }
};

static void testSky() {
    double az, el;
    // Mismos valores que las pruebas del plotter (PyEphem), sin refraccion
    CHECK(skyPosition(SKY_SUN, 36.53, -6.29, 1794490200, false, az, el)); NEAR(el, 32.434, 0.02); NEAR(az, 202.895, 0.02);
    CHECK(skyPosition(SKY_MOON, 36.53, -6.29, 1794490200, false, az, el)); NEAR(el, 22.708, 0.03); NEAR(az, 162.424, 0.03);
    double el2;
    CHECK(skyPosition(SKY_MOON, 36.53, -6.29, 1794490200, true, az, el2) && el2 > el && el2 - el < 0.05);
    CHECK(!skyPosition(SKY_OFF, 0, 0, 0, false, az, el));
    CHECK(skyParse("sun") == SKY_SUN && skyParse("moon") == SKY_MOON && skyParse("off") == SKY_OFF && skyParse("x") == -1);

    FakeRotor f; f.az = 0; f.el = 0;
    SkyRotor s; s.attach(&f);
    CHECK(!s.start(SKY_SUN, 0, 0, false, 1794490200, 0));            // sin posicion
    CHECK(!s.start(SKY_SUN, 36.53, -6.29, true, 0, 0));              // sin hora
    CHECK(s.start(SKY_SUN, 36.53, -6.29, true, 1794490200, 1000) && s.tracking() && s.aims() == 1);
    NEAR(f.az, 202.895, 0.03); NEAR(f.el, 32.434 + plotter::refractionDeg(32.434), 0.03);
    // El sol se mueve ~0,25 grados por minuto: a los 2 s no vuelve a apuntar; a los 4 min si
    s.tick(1794490202, 3000); CHECK(s.aims() == 1);
    s.tick(1794490200 + 240, 243000); CHECK(s.aims() == 2);
    // Una orden de un cliente deja de seguir
    CHECK(s.setPos(10, 10) && !s.tracking() && f.az == 10);
    // Luna por debajo del horizonte (21:00 UTC: -17 grados): espera sin mover
    f.az = 50;
    CHECK(s.start(SKY_MOON, 36.53, -6.29, true, 1794517200, 400000) && s.below() && f.az == 50 && s.aims() == 2);
    s.lowEl = -20; s.tick(1794517200, 403000); CHECK(!s.below() && s.aims() == 3 && f.el == 0);   // el rotor no baja de 0
    CHECK(s.stop() && !s.tracking());
    // Sin elevacion: solo acimut
    FakeRotor f2; f2.el2 = false; f2.el = 7; SkyRotor s2; s2.attach(&f2);
    CHECK(s2.start(SKY_SUN, 36.53, -6.29, true, 1794490200, 0) && f2.el == 7); NEAR(f2.az, 202.9, 0.05);
    // Por la API: track, evento pos con "trk", info con "sky", y una orden de mover lo para
    SkyHost h; ApiSession a;
    std::vector<std::string> o;
    a.handle("{\"c\":\"info\"}", h, o); CHECK(o[0].find("\"sky\":true") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"moon\"}", h, o); CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"track\"}" && h.sk.target() == SKY_MOON);
    o.clear(); a.handle("{\"c\":\"get\"}", h, o); CHECK(o[0].find("\"trk\":{\"t\":\"moon\",\"az\":162.4,\"el\":22.") != std::string::npos && o[0].find("\"below\":false") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"mars\"}", h, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"move\",\"d\":\"cw\"}", h, o); CHECK(!h.sk.tracking());
    o.clear(); a.handle("{\"c\":\"get\"}", h, o); CHECK(o[0].find("trk") == std::string::npos);
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"sun\"}", h, o); CHECK(h.sk.target() == SKY_SUN);
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"off\"}", h, o); CHECK(!h.sk.tracking());
    FakeHost fh; ApiSession a2;
    o.clear(); a2.handle("{\"c\":\"auth\",\"pin\":\"123456\"}", fh, o);
    o.clear(); a2.handle("{\"c\":\"track\",\"t\":\"sun\"}", fh, o); CHECK(o[0].find("no sky") != std::string::npos);
}

// Globos (HAB): balizas APRS, deteccion, estimacion y seguimiento
struct HabHost : SkyHost {
    HabTarget hb; TrafficTarget ai{SKY_AIS}, ad{SKY_ADSB}; MoveTarget ap{SKY_APRS}; SkyExtMux mx;
    HabHost() { mx[SKY_HAB] = &hb; mx[SKY_AIS] = &ai; mx[SKY_ADSB] = &ad; mx[SKY_APRS] = &ap; sk.ext = &mx; }
    MoveTarget* mover(int t) override { return t == SKY_HAB ? (MoveTarget*)&hb : t == SKY_AIS ? (MoveTarget*)&ai : t == SKY_ADSB ? (MoveTarget*)&ad : t == SKY_APRS ? &ap : nullptr; }
    int64_t unixNow() override { return unixS; }
    ObjTable tb[3];
    ObjTable* objects(int t) override { return t >= SKY_APRS && t <= SKY_ADSB ? &tb[t - SKY_APRS] : nullptr; }
    bool stationPos(double& la, double& lo, double& al) override { la = 36.53; lo = -6.29; al = 10; return true; }
};
static void testHab() {
    using namespace RC::Hab;
    Pos p;
    // Sin comprimir con altitud en el comentario (pies) y simbolo de globo
    CHECK(parse("EA7XYZ-11>APRS,WIDE2-1:!3632.40N/00617.40WO/A=098425 Globo", p));
    CHECK(p.src == "EA7XYZ-11" && p.table == '/' && p.sym == 'O'); NEAR(p.lat, 36.54, 1e-6); NEAR(p.lon, -6.29, 1e-6); NEAR(p.alt, 30000.0, 0.1);
    CHECK(isBalloon(p, 6000));
    // Con sello de tiempo y cabecera LoRa
    CHECK(parse(std::string("<\xff\x01") + "EB1ABC>APLRT1:@123456z3632.40N/00617.40W>090/010", p) && p.sym == '>' && isnan(p.alt));
    // Comprimida del ejemplo de APRS 1.01: 49.5 N, 72.75 W; con cs de altitud «S]S» = 10004 pies
    CHECK(parse("N0CALL>APRS:=/5L!!<*e7OS]S", p)); NEAR(p.lat, 49.5, 1e-4); NEAR(p.lon, -72.75, 1e-4); NEAR(p.alt / 0.3048, 10004, 2);
    CHECK(p.table == '/' && p.sym == 'O');
    CHECK(!parse("N0CALL>APRS:>estado", p) && !parse("basura", p));
    // Deteccion: SSID -11, altura sin ser avion; un avion alto no
    Pos q; q.src = "EC1AA-11"; q.table = '/'; q.sym = '>'; CHECK(isBalloon(q, 6000));
    q.src = "EC1AA-9"; q.alt = 9000; CHECK(isBalloon(q, 6000)); q.sym = '^'; CHECK(!isBalloon(q, 6000)); q.sym = '>'; CHECK(!isBalloon(q, 0));
    CHECK(callMatch("EA7XYZ-11", "EA7XYZ") && callMatch("EA7XYZ-11", "ea7xyz-11") && !callMatch("EA7XYZ-12", "EA7XYZ-11"));
    // Acimut / elevacion: 30 km de altura a 100 km al norte
    double az, el, d; azel(36.0, -6.0, 0, 36.0 + 100000.0 / 111195.0, -6.0, 30000, az, el, d);
    NEAR(az, 0, 0.01); NEAR(d, 100000, 50); NEAR(el, atan2(30000 - d * d / 2 / R_EARTH, d) * 180 / M_PI, 1e-6); CHECK(el > 16 && el < 16.6);
    // Objetivo: deteccion automatica, estimacion con la velocidad de las dos ultimas (hasta predictS)
    HabTarget h; h.predictS = 120;
    CHECK(h.onFrame("EA7XYZ-11>APRS:!3600.00N/00600.00WO/A=016404", 1000, "lora") == 2 && h.call == "EA7XYZ-11");
    CHECK(h.onFrame("EA7XYZ-11>APRS:!3601.00N/00600.00WO/A=019685", 1060, "lora") == 1);   // 1' al norte y +1000 m en 60 s
    CHECK(h.onFrame("EB2ZZZ-11>APRS:!3700.00N/00600.00WO", 1070, "lora") == 0);            // otro globo con este vivo: no cambia
    double la, lo, al;
    CHECK(h.estimate(1090, la, lo, al)); NEAR(la, 36 + 1.5 / 60, 1e-6); NEAR(al, 6000 + 500, 1);
    CHECK(h.estimate(1060 + 600, la, lo, al)); NEAR(la, 36 + 3.0 / 60, 1e-6);              // tope de 120 s
    NEAR(h.climb(), 1000.0 / 60, 0.01);
    CHECK(!h.estimate(1060 + 1801, la, lo, al));                                             // vieja: espera
    CHECK(h.onFrame("EB2ZZZ-11>APRS:!3700.00N/00600.00WO", 1060 + 1900, "lora") == 2 && h.call == "EB2ZZZ-11");
    h.autoDetect = false; h.setCall("");
    CHECK(h.onFrame("EC9QQQ-11>APRS:!3700.00N/00600.00WO", 5000, "lora") == 0 && h.call.empty());
    // Por la API: track hab con indicativo, posicion de la app, trk en pos, y dejar de seguir cuenta como orden
    HabHost hh; ApiSession a;
    std::vector<std::string> o;
    a.handle("{\"c\":\"track\",\"t\":\"hab\",\"call\":\"EA7XYZ-11\"}", hh, o); CHECK(o[0] == "{\"e\":\"ok\",\"c\":\"track\"}" && hh.sk.target() == SKY_HAB);
    o.clear(); a.handle("{\"c\":\"get\"}", hh, o); CHECK(o[0].find("\"t\":\"hab\"") != std::string::npos && o[0].find("\"wait\":\"fix\"") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"hab\",\"call\":\"EA7XYZ-11\",\"lat\":36.9,\"lon\":-6.29,\"alt\":25000}", hh, o); CHECK(o[0].find("ok") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"hab\",\"call\":\"EB1OTRO\",\"lat\":36.9,\"lon\":-6.29}", hh, o); CHECK(o[0].find("other id") != std::string::npos);
    hh.t += 3000; hh.sk.tick(hh.unixS, hh.t);
    NEAR(hh.r.az, 0, 0.2); CHECK(hh.r.el > 30 && hh.r.el < 32);                             // 41 km al norte, 25 km de alto: 31 grados
    o.clear(); a.handle("{\"c\":\"get\"}", hh, o); CHECK(o[0].find("\"n\":\"EA7XYZ-11\"") != std::string::npos && o[0].find("\"alt\":25000") != std::string::npos);
    const uint32_t seq = hh.sk.clientSeq();
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"off\"}", hh, o); CHECK(!hh.sk.tracking() && hh.sk.clientSeq() == seq + 1);
    CHECK(skyParse("hab") == SKY_HAB && std::string(skyName(SKY_HAB)) == "hab");
    // APRS: estacion por su indicativo (de la radio o la app)
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"aprs\"}", hh, o); CHECK(o[0].find("\"id\"") != std::string::npos);
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"aprs\",\"id\":\"EA7JRS-9\"}", hh, o); CHECK(o[0].find("ok") != std::string::npos && hh.sk.target() == SKY_APRS);
    CHECK(hh.ap.onAprs("EA7JRS-9>APLRT1:!3631.80N/00607.40W>", hh.unixS, "lora") == 1 && hh.ap.onAprs("EA7JRS-7>APLRT1:!3631.80N/00607.40W>", hh.unixS, "lora") == 0);
    hh.t += 3000; hh.sk.tick(hh.unixS, hh.t); NEAR(hh.r.az, 90, 1); NEAR(hh.r.el, 0, 0.2);     // 18 km al este, a ras
    // AIS: por MMSI o por nombre (el nombre llega en un mensaje estatico)
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"ais\",\"id\":\"MI BARCO\"}", hh, o); CHECK(hh.sk.target() == SKY_AIS);
    CHECK(!hh.ai.ais(224123456, "OTRO", 36.5, -6.2, NAN, hh.unixS, "lan"));
    CHECK(hh.ai.ais(224123456, "MI BARCO  ", NAN, NAN, NAN, hh.unixS, "lan") && hh.ai.name == "MI BARCO" && !hh.ai.have());
    o.clear(); a.handle("{\"c\":\"obj\",\"k\":\"ais\",\"id\":\"MI BARCO\",\"lat\":36.53,\"lon\":-6.10}", hh, o); CHECK(o[0].find("ok") != std::string::npos && hh.ai.have());
    hh.t += 3000; hh.sk.tick(hh.unixS, hh.t); NEAR(hh.r.az, 90, 1);
    TrafficTarget a2(SKY_AIS); a2.setCall("224123456"); CHECK(a2.ais(224123456, "", 36.6, -6.3, NAN, 100, "n2k") && a2.have());
    // ADS-B: lineas SBS; la altitud sin posicion se guarda para la siguiente; se sigue por la direccion ICAO o el vuelo
    Sbs::Msg sm;
    CHECK(Sbs::parse("MSG,1,1,1,3443C1,1,2026/11/29,22:00:00.000,2026/11/29,22:00:00.000,IBE1234 ,,,,,,,,,,,0", sm) && sm.hex == "3443C1" && sm.flight == "IBE1234" && isnan(sm.lat));
    CHECK(Sbs::parse("MSG,3,1,1,3443C1,1,2026/11/29,22:00:01.000,2026/11/29,22:00:01.000,,35000,,,36.75000,-6.29000,,,0,0,0,0", sm)); NEAR(sm.alt, 10668, 1); NEAR(sm.lat, 36.75, 1e-9);
    CHECK(!Sbs::parse("STA,,,", sm));
    o.clear(); a.handle("{\"c\":\"track\",\"t\":\"adsb\",\"id\":\"ibe1234\"}", hh, o); CHECK(hh.sk.target() == SKY_ADSB);
    Sbs::Msg m1; Sbs::parse("MSG,1,1,1,3443C1,1,,,,,IBE1234,,,,,,,,,,,0", m1); CHECK(hh.ad.sbs(m1, hh.unixS, "sbs"));
    Sbs::Msg m3; Sbs::parse("MSG,3,1,1,3443C1,1,,,,,,35000,,,36.75000,-6.29000,,,0,0,0,0", m3); CHECK(hh.ad.sbs(m3, hh.unixS, "sbs") && hh.ad.have());
    Sbs::Msg mx; Sbs::parse("MSG,3,1,1,ABCDEF,1,,,,,,1000,,,36.0,-6.0,,,0,0,0,0", mx); CHECK(!hh.ad.sbs(mx, hh.unixS, "sbs"));
    hh.t += 600; hh.sk.tick(hh.unixS, hh.t); NEAR(hh.r.az, 0, 0.5); CHECK(hh.r.el > 23 && hh.r.el < 26);   // 24 km al norte, 10,7 km de alto
    o.clear(); a.handle("{\"c\":\"get\"}", hh, o); CHECK(o[0].find("\"t\":\"adsb\"") != std::string::npos && o[0].find("\"n\":\"ibe1234\"") != std::string::npos && o[0].find("\"name\":\"IBE1234\"") == std::string::npos);
    CHECK(skyParse("adsb") == SKY_ADSB && skyParse("ais") == SKY_AIS && skyParse("aprs") == SKY_APRS);
    // AIS ya decodificado (JSON_FULL de AIS-catcher, campos de gpsdecode)
    AisJson::Msg aj;
    CHECK(AisJson::parse("{\"class\":\"AIS\",\"device\":\"AIS-catcher\",\"channel\":\"A\",\"nmea\":[\"!AIVDM,1,1,,A,15RTgt0PAso;90TKcjM8h6g208CQ,0*4A\"],\"type\":1,\"repeat\":0,\"mmsi\":371798000,\"scaled\":true,\"status\":0,\"speed\":12.3,\"lon\":-123.395383,\"lat\":48.381633,\"course\":224.0}", aj));
    CHECK(aj.mmsi == 371798000 && aj.name.empty()); NEAR(aj.lat, 48.381633, 1e-6); NEAR(aj.lon, -123.395383, 1e-6);
    CHECK(AisJson::parse("{\"type\":5,\"mmsi\":351759000,\"scaled\":true,\"shipname\":\"EVER DIADEM@@@\"}", aj) && aj.name == "EVER DIADEM" && isnan(aj.lat));
    CHECK(!AisJson::parse("{\"type\":1,\"mmsi\":1,\"lat\":91,\"lon\":181}", aj) && !AisJson::parse("!AIVDM,1,1", aj));
    CHECK(AisJson::parse("{\"type\":9,\"mmsi\":111224500,\"scaled\":true,\"alt\":300,\"lat\":36.5,\"lon\":-6.3}", aj) && aj.alt == 300);
    // Listas para elegir: lo que llega va a la tabla de su clase; por distancia; viejas fuera; llena = se va la mas vieja
    ObjTable tb; tb.cap = 3; tb.maxAgeS = 600;
    tb.pos("LEJOS", 37.53, -6.29, NAN, 1000, "lora");
    tb.pos("CERCA", 36.63, -6.29, 500, 1000, "lora"); tb.up("CERCA").table = '/'; tb.up("CERCA").sym = '>';
    tb.up("SINPOS").name = "x";
    JsonDocument jd; JsonArray ja = jd.to<JsonArray>();
    tb.list(ja, 36.53, -6.29, 0, true, 1100);
    CHECK(ja.size() == 2 && std::string(ja[0][0].as<const char*>()) == "CERCA" && std::string(ja[0][9].as<const char*>()) == "/>");
    NEAR(ja[0][6].as<double>(), 11.1, 0.05); NEAR(ja[0][7].as<double>(), 0, 0.1); CHECK(ja[0][4].as<int>() == 500 && ja[0][5].as<int>() == 100);
    CHECK(ja[1][4].isNull() && std::string(ja[1][10].as<const char*>()) == "lora");
    jd.clear(); ja = jd.to<JsonArray>(); tb.list(ja, 0, 0, 0, true, 1000 + 601); CHECK(ja.size() == 0);
    tb.pos("NUEVA", 36.6, -6.3, NAN, 2000, "app"); CHECK(tb.v.size() == 3);   // ocupa el sitio de SINPOS (t = 0)
    // Por la API: obj a la lista aunque se siga a otro, objlist, y track con id empieza en su ultima posicion
    HabHost h2; ApiSession a3;
    o.clear(); a3.handle("{\"c\":\"obj\",\"k\":\"aprs\",\"id\":\"EA7AAA-9\",\"lat\":36.63,\"lon\":-6.29,\"sym\":\"/>\"}", h2, o); CHECK(o[0].find("ok") != std::string::npos);
    o.clear(); a3.handle("{\"c\":\"obj\",\"k\":\"aprs\",\"id\":\"EA7BBB\",\"lat\":36.53,\"lon\":-6.19}", h2, o); CHECK(o[0].find("ok") != std::string::npos && h2.tb[0].v.size() == 2);
    o.clear(); a3.handle("{\"c\":\"objlist\",\"k\":\"aprs\"}", h2, o);
    CHECK(o[0].find("\"e\":\"objlist\",\"k\":\"aprs\",\"pos\":true") != std::string::npos && o[0].find("[\"EA7BBB\",\"\",36.53,-6.19") != std::string::npos && o[0].find("EA7AAA-9") > o[0].find("EA7BBB"));
    o.clear(); a3.handle("{\"c\":\"objlist\",\"k\":\"sun\"}", h2, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); a3.handle("{\"c\":\"track\",\"t\":\"aprs\",\"id\":\"EA7AAA-9\"}", h2, o); CHECK(h2.ap.have() && h2.sk.target() == SKY_APRS);
    NEAR(h2.r.az, 0, 0.5);                                                     // 11 km al norte: apunta ya
    o.clear(); a3.handle("{\"c\":\"aprsfi\",\"q\":\"EA7AAA\"}", h2, o); CHECK(o[0].find("no aprs.fi") != std::string::npos);
}

// Rotor por la red: el cliente rotctld contra el rotctld del propio núcleo (la otra caja)
static void pump(RotctlClientRotor& c, RotctlSession& srv, FakeRotor& far, uint32_t t) {
    std::string out, back;
    c.tick(t, out);
    if (!out.empty()) srv.feed(out.data(), out.size(), far, back);
    if (!back.empty()) c.feed(back.data(), back.size(), t + 5);
}

static void testMoveLog() {
    RC::MoveLog m; m.everyMs = 5000;
    std::string o;
    RC::MoveLog::Snap s{10, 0, NAN, NAN, false, true, "OK"};
    m.update(s, 0, "T0", o);
    CHECK(o == "T0,BOOT,10.0,0.0,,,\n");
    o.clear(); m.update(s, 100, "T1", o); CHECK(o.empty());
    s.taz = 90; s.tel = 20; s.moving = true;
    m.update(s, 200, "T2", o);
    CHECK(o == "T2,MOVE,10.0,0.0,90.0,20.0,\n");
    o.clear(); s.az = 30; m.update(s, 3000, "T3", o); CHECK(o.empty());
    s.az = 60; m.update(s, 5300, "T4", o); CHECK(o == "T4,POS,60.0,0.0,90.0,20.0,\n");
    o.clear(); s.az = 90; s.el = 20; s.moving = false; s.taz = s.tel = NAN;
    m.update(s, 7000, "T5", o); CHECK(o == "T5,STOP,90.0,20.0,,,\n");
    o.clear(); s.moving = true; m.update(s, 8000, "T6", o); CHECK(o == "T6,MANUAL,90.0,20.0,,,\n");
    o.clear(); s.moving = false; s.fault = "WIND"; m.update(s, 9000, "T7", o);
    CHECK(o == "T7,FAULT,90.0,20.0,,,WIND\nT7,STOP,90.0,20.0,,,WIND\n");
    o.clear(); s.fault = "OK"; m.update(s, 9500, "T8", o); CHECK(o == "T8,CLEAR,90.0,20.0,,,\n");
    // sin elevacion: columnas vacias
    RC::MoveLog a; RC::MoveLog::Snap q{5, 0, 180, NAN, true, false, "OK"};
    o.clear(); a.update(q, 0, "A", o); o.clear(); q.taz = 200; a.update(q, 10, "B", o);
    CHECK(o == "B,MOVE,5.0,,200.0,,\n");
}

static void testHalfDuplex() {
    RC::HalfDuplexQueue h;
    h.baud = 9600; h.replyMs = 250; h.gapMs = 3;
    std::string o;
    CHECK(h.idle(0));
    CHECK(h.push("C2\r", true));
    CHECK(h.push("W090 010\r", false));
    CHECK(h.next(0, o) && o == "C2\r");                  // 3 bytes = 4 ms + 250 de espera
    CHECK(h.waitingReply(10));
    CHECK(!h.next(100, o));                               // sin respuesta: aún no
    h.gotReply(120);
    CHECK(!h.next(121, o));                               // vuelta del transceptor
    CHECK(h.next(123, o) && o == "W090 010\r");          // 9 bytes = 10 ms + 3
    CHECK(!h.waitingReply(124));
    CHECK(!h.next(135, o));
    CHECK(h.idle(136));
    // sin respuesta: el tiempo máximo libera el bus
    h.push("C2\r", true);
    CHECK(h.next(200, o));
    CHECK(!h.next(453, o) && h.busy(453));
    CHECK(!h.busy(454));
    // la parada se adelanta y quita lo no urgente
    h.push("C2\r", true); h.push("W100 000\r", false);
    h.push("S\r", false, true);
    CHECK(h.size() == 1);
    CHECK(h.next(500, o) && o == "S\r");
    // cola llena
    for (int i = 0; i < 6; i++) CHECK(h.push("C2\r", true));
    CHECK(!h.push("C2\r", true));
    // a 1200 baudios la trama tarda más
    RC::HalfDuplexQueue s; s.baud = 1200; s.gapMs = 3;
    s.push(std::string(12, 'x'), false);
    CHECK(s.next(0, o));
    CHECK(s.busy(102) && !s.busy(103));                   // 12 x 10 bits / 1200 = 100 ms + 3
}

static void testRotctlClient() {
    RotctlClientRotor c;
    RotctlSession srv;
    FakeRotor far; far.az = 123.4; far.el = 33; far.maxA = 540; far.maxE = 90;
    CHECK(!c.setPos(1, 1));                                        // sin conexión no acepta
    c.onConnect(0);
    pump(c, srv, far, 0);                                          // \dump_state
    CHECK(c.dumpDone() && c.maxAz() == 540 && c.maxEl() == 90 && c.hasEl());
    pump(c, srv, far, 600);                                        // p
    double a, e; c.getPos(a, e);
    CHECK(c.known && fabs(a - 123.4) < 0.01 && fabs(e - 33) < 0.01 && c.linkOk(700));
    CHECK(c.setPos(200, 45)); CHECK(c.setPos(210, 40));           // la última manda
    pump(c, srv, far, 700);
    CHECK(far.az == 210 && far.el == 40 && (c.status() & ST_BUSY));
    pump(c, srv, far, 1300);                                       // p: ya está
    CHECK(!(c.status() & ST_BUSY));
    CHECK(c.move(MOVE_RIGHT, 50)); pump(c, srv, far, 1400);
    CHECK(far.lastMove == MOVE_RIGHT && far.lastSpeed == 50);
    CHECK(c.setPos(10, 0)); CHECK(c.stop());                       // la parada quita la posición pendiente
    pump(c, srv, far, 1500);
    CHECK(far.stopped && far.az == 210);
    pump(c, srv, far, 1600);
    CHECK(c.park()); pump(c, srv, far, 1700); CHECK(far.parked);
    // sin respuesta: la orden se da por perdida y el enlace cae a los 3 s
    std::string out; c.tick(2300, out); CHECK(out == "p\n");
    out.clear(); c.tick(2500, out); CHECK(out.empty());            // espera la respuesta
    out.clear(); c.tick(4000, out); CHECK(out == "p\n");          // perdida a los 1,5 s: vuelve a preguntar
    CHECK(!c.linkOk(5000));
    // rotctld antiguo (protocolo 0, sin "done") y acimut negativo
    RotctlClientRotor o; o.onConnect(0);
    std::string x; o.tick(0, x); o.feed("0\n2\n", 4, 10);
    x.clear(); o.tick(1600, x); CHECK(o.dumpDone() && x == "p\n"); // terminado por tiempo, y a preguntar
    o.feed("-90.000000\n10.000000\n", 21, 1610);
    double a2, e2; o.getPos(a2, e2); CHECK(fabs(a2 - 270) < 0.01 && fabs(e2 - 10) < 0.01);
    CHECK(o.linkOk(2000));
    o.onDisconnect(); CHECK(!o.linkOk(2300) && !o.stop());
}

static void testRtc() {
    using namespace RC::Pcf85063;
    // 2026-11-29 12:35:07 UTC = 1795955707 (domingo)
    uint8_t r[7];
    encode(1795955707, r);
    CHECK(r[0] == 0x07 && r[1] == 0x35 && r[2] == 0x12 && r[3] == 0x29 && r[4] == 0 && r[5] == 0x11 && r[6] == 0x26);
    int64_t t = 0;
    CHECK(decode(r, t) && t == 1795955707);
    // Ida y vuelta en fechas límite (bisiesto, fin de año, 2099)
    const int64_t ts[] = { 1767225600, 1772236799, 1803599999, 1803600000, 1835481599, 4102444799 };
    for (int64_t v : ts) { encode(v, r); int64_t w = 0; CHECK(decode(r, w) && w == v); }
    encode(1772236799, r);                                   // 2026-02-27 23:59:59
    CHECK(r[3] == 0x27 && r[5] == 0x02 && r[2] == 0x23);
    encode(1835481599, r);                                   // 2028-02-29 23:59:59 (bisiesto)
    CHECK(r[3] == 0x29 && r[5] == 0x02 && r[6] == 0x28);
    // Oscilador parado (OS), campos fuera de rango y fecha de fábrica (2000-01-01): no vale
    encode(1795955707, r); r[0] |= SEC_OS; CHECK(!decode(r, t));
    encode(1795955707, r); r[2] = 0x24; CHECK(!decode(r, t));
    encode(1795955707, r); r[5] = 0x13; CHECK(!decode(r, t));
    encode(1795955707, r); r[1] = 0x5a; CHECK(!decode(r, t));
    const uint8_t factory[7] = { 0x00, 0x00, 0x00, 0x01, 0x06, 0x01, 0x00 };
    CHECK(!decode(factory, t));
    // Bits sin usar a 1 (los lee así el chip): se ignoran
    encode(1795955707, r); r[3] |= 0xc0; r[5] |= 0xe0; CHECK(decode(r, t) && t == 1795955707);
    CHECK(daysFromCivil(1970, 1, 1) == 0 && daysFromCivil(2000, 3, 1) == 11017);
}

static void testBox() {
    using namespace RC;
    double r, p;
    Imu::tilt(0, 0, 1, r, p);                                 // plana
    CHECK(fabs(r) < 1e-9 && fabs(p) < 1e-9);
    Imu::tilt(0, sin(10 * M_PI / 180), cos(10 * M_PI / 180), r, p);   // 10° de escora
    CHECK(fabs(r - 10) < 1e-9 && fabs(p) < 1e-9);
    Imu::tilt(-sin(5 * M_PI / 180), 0, cos(5 * M_PI / 180), r, p);    // 5° de cabeceo
    CHECK(fabs(p - 5) < 1e-9 && fabs(r) < 1e-9);
    // Elevación del eje X (placa en el brazo, X a lo largo): 0°, 30°, 90° y con el eje al revés
    CHECK(fabs(Imu::axisElevation(0, 0, 1, 0, 1)) < 1e-9);
    CHECK(fabs(Imu::axisElevation(0.5, 0, sqrt(0.75), 0, 1) - 30) < 1e-9);
    CHECK(fabs(Imu::axisElevation(1, 0, 0, 0, 1) - 90) < 1e-9);
    CHECK(fabs(Imu::axisElevation(-0.5, 0, sqrt(0.75), 0, -1) - 30) < 1e-9);
    CHECK(fabs(Imu::axisElevation(0, 2 * 0.5, 2 * sqrt(0.75), 1, 1) - 30) < 1e-9);   // escala de la gravedad indiferente
    CHECK(std::isnan(Imu::axisElevation(0.01, 0, 0.01, 0, 1)));
    Imu::Lowpass lp; lp.alpha = 0.5;
    lp.add(0, 0, 1); lp.add(0, 0, 0);
    CHECK(fabs(lp.z - 0.5) < 1e-12);
    const uint8_t q[6] = { 0x00, 0x40, 0x00, 0xC0, 0x00, 0x20 };     // +1 g, -1 g, +0,5 g
    double ax, ay, az;
    Imu::accelFromRegs(q, ax, ay, az);
    CHECK(ax == 1.0 && ay == -1.0 && az == 0.5);
    // SHTC3: ejemplo de CRC de Sensirion (0xBEEF -> 0x92) y una lectura
    const uint8_t be[2] = { 0xBE, 0xEF };
    CHECK(Shtc3::crc(be, 2) == 0x92);
    uint8_t m[6] = { 0x66, 0x66, 0, 0x80, 0x00, 0 };                    // 25,0 °C y 50 %
    m[2] = Shtc3::crc(m, 2); m[5] = Shtc3::crc(m + 3, 2);
    double t, h;
    CHECK(Shtc3::decode(m, t, h) && fabs(t - 25.0) < 0.01 && fabs(h - 50.0) < 1e-9);
    m[5] ^= 1;
    CHECK(!Shtc3::decode(m, t, h));
    // Batería
    CHECK(Battery::percent(3000) == 0 && Battery::percent(4200) == 100 && Battery::percent(3700) == 30);
    CHECK(Battery::percent(3720) == 35 && Battery::percent(4115) == 95);
    Battery::Axp a;
    a.decode(0x28, 0x20, 0x0F, 0x6E);
    CHECK(a.bat && a.usb && a.charging && a.mv == 3950);
    a.decode(0x20, 0x40, 0x0F, 0x6E);
    CHECK(!a.bat && a.usb && !a.charging && a.mv == 0);
}

static void testRigMem() {
    CHECK(bandOf(14074000) == bandByName("20m") && bandOf(145800000) == bandByName("2m") && bandOf(12000000) == -1);
    CHECK(BAND_N == 15 && std::string(BANDS[bandByName("70cm")].mode) == "FM");
    YaesuEngine y;
    std::string out;
    y.tick(0, out); feedS(y, "FA014074000;", 5);
    y.setMode("PKTUSB");
    RigMemory m;
    m.note(y.state());
    CHECK(m.lastF[bandByName("20m")] == 14074000ULL && m.lastM[bandByName("20m")] == "PKTUSB");
    // A 2 m (sin nada guardado: la de partida) y vuelta a 20 m (lo último)
    CHECK(m.gotoBand(bandByName("2m"), y) && y.state().freq == 145500000ULL && y.state().mode == "FM" && m.dirty);
    y.setFreq(145825000);
    CHECK(m.gotoBand(bandByName("20m"), y) && y.state().freq == 14074000ULL && y.state().mode == "PKTUSB");
    CHECK(m.lastF[bandByName("2m")] == 145825000ULL);
    // Memorias
    y.setFreq(145800000); y.setMode("FM"); y.setTone(670);
    CHECK(m.save(-1, "ISS", y.state()) && m.mem.size() == 1 && m.mem[0].name == "ISS" && m.mem[0].tone == 670);
    y.setFreq(7074000); y.setMode("PKTUSB");
    CHECK(m.save(-1, "", y.state()) && m.mem[1].name == "7.0740");
    CHECK(m.recall(0, y) && y.state().freq == 145800000ULL && y.state().mode == "FM");
    CHECK(!m.recall(5, y) && m.remove(1) && m.mem.size() == 1 && !m.remove(3));
    for (int i = 0; i < 30; i++) m.save(-1, "x", y.state());
    CHECK(m.mem.size() == RigMemory::MAX);
    // Configuración: ida y vuelta
    JsonDocument d;
    m.toJson(d.to<JsonObject>());
    RigMemory n;
    n.fromJson(d.as<JsonVariantConst>());
    CHECK(n.mem.size() == RigMemory::MAX && n.mem[0].name == "ISS" && n.mem[0].tone == 670 && n.lastF[bandByName("20m")] == 14074000ULL && n.lastM[bandByName("2m")] == "FM");
    JsonDocument bad;
    deserializeJson(bad, "{\"bands\":{\"20m\":[7074000,\"USB\"]},\"mem\":[{\"n\":\"a\",\"f\":-5},{\"f\":1e12},{\"f\":432100000,\"t\":300}]}");
    RigMemory b; b.fromJson(bad.as<JsonVariantConst>());
    CHECK(b.lastF[bandByName("20m")] == 0 && b.mem.size() == 1 && b.mem[0].tone == 0 && b.mem[0].name == "432.1000");
}

static void testSweep() {
    SignalSweep sw;
    std::string e;
    CHECK(!sw.start(0, 355, 0.1, 0, false, 0, e) && e == "step 0.5-45");
    CHECK(!sw.start(10, 5, 5, 0, false, 0, e));
    CHECK(sw.start(0, 40, 10, 0, false, 0, e) && sw.count() == 5);
    // Antena simulada: máximo en 23° (parábola de -5 dB a ±10°)
    auto level = [](double az) { const double d = az - 23; return -0.05 * d * d + 10; };
    double cur = 300, az = 0, el = 0;
    uint32_t t = 0;
    int aims = 0;
    SignalSweep::Act a = SignalSweep::NONE;
    while (t < 200000 && (a = sw.tick(t, cur, false, level(cur), az, el)) != SignalSweep::DONE) {
        if (a == SignalSweep::AIM) { aims++; cur = az; }        // el rotor llega de golpe
        t += 50;
    }
    CHECK(a == SignalSweep::DONE && aims == 5 && sw.done() && !sw.running());
    NEAR(sw.bestAz(), 23, 0.01); NEAR(sw.bestDb(), 10, 0.01);
    CHECK(fabs(sw.points()[2].db - level(20)) < 1e-9 && sw.csv("T").find("T,20.0,9.6") != std::string::npos);
    // Auto-pico: ±6 en pasos de 2 alrededor de 20 y termina apuntando al máximo
    CHECK(sw.start(14, 26, 2, 5, true, 0, e) && sw.count() == 7 && sw.peak());
    t = 0; cur = 20; aims = 0;
    double last = NAN;
    while (t < 200000) {
        a = sw.tick(t, cur, false, level(cur), az, el);
        if (a == SignalSweep::AIM) { aims++; cur = az; last = az; if (!sw.running()) break; }
        if (a == SignalSweep::DONE) break;
        t += 50;
    }
    CHECK(aims == 8 && !sw.running() && sw.done()); NEAR(last, 23, 0.01); NEAR(el, 5, 0);
    // Punto al que no llega (timeout) y sin S-meter: sin lectura
    sw.timeoutMs = 1000;
    CHECK(sw.start(100, 110, 5, 0, false, 0, e));
    t = 0; cur = 0;
    while ((a = sw.tick(t, cur, true, NAN, az, el)) != SignalSweep::DONE && t < 60000) t += 50;
    CHECK(a == SignalSweep::DONE && std::isnan(sw.points()[1].db) && std::isnan(sw.bestAz()));
    // Por 0°: 350 -> 10 llega a 0 desde 360
    CHECK(sw.start(350, 370, 10, 0, false, 0, e));
    CHECK(sw.tick(0, 0, false, 1, az, el) == SignalSweep::AIM); NEAR(az, 350, 0);
    sw.tick(50, 350, false, 1, az, el); sw.tick(900, 350, false, 1, az, el); sw.tick(2500, 350, false, 1, az, el);
    CHECK(sw.tick(2550, 350, false, 1, az, el) == SignalSweep::AIM); NEAR(az, 0, 0);
    sw.stop(); CHECK(!sw.running());
}

static void testIbp() {
    using namespace Ibp;
    CHECK(Ibp::bandOf(14100000) == 0 && Ibp::bandOf(28201500) == 4 && Ibp::bandOf(14110000) == -1);
    // 00:00:00 UTC: 4U1UN en 14.100, YV5B en 18.110 (empezó un hueco antes), OA4B en 21.150...
    const int64_t mid = 1795910400;                                    // 2026-11-29 00:00:00 UTC
    CHECK(slot(mid) == 0 && onAir(0, mid) == 0 && onAir(1, mid) == 17 && onAir(2, mid) == 16 && onAir(4, mid) == 14);
    CHECK(onAir(0, mid + 10) == 1 && onAir(0, mid + 179) == 17 && onAir(0, mid + 180) == 0 && secondsLeft(mid + 3) == 7);
    // 4U1UN pasa por 18.110 en el hueco 1 (el de VE8AT en 14.100)
    CHECK(onAir(1, mid + 10) == 0 && onAir(0, mid + 10) == 1);
    double lat, lon;
    CHECK(locator("IM76hr", lat, lon)); NEAR(lat, 36.7292, 0.001); NEAR(lon, -5.375, 0.001);
    CHECK(!locator("ZZ99", lat, lon) && !locator("IM7", lat, lon));
    // De Jerez (IM76) a Nueva York: ~295° y ~5700 km; camino largo +180
    double az, km; int b;
    CHECK(aim(0, mid, 36.69, -6.13, false, az, km, b) && b == 0); NEAR(az, 295.5, 1.5); NEAR(km, 5770, 60);
    double az2, km2;
    CHECK(aim(0, mid, 36.69, -6.13, true, az2, km2, b)); NEAR(fmod(az2 - az + 360, 360), 180, 1e-9); NEAR(km2, 40030 - km, 1e-6);
    // Objetivo de SkyRotor: sigue la baliza mientras la emisora está en 14.100
    YaesuEngine y; std::string out; y.tick(0, out); feedS(y, "FA014100000;", 5);
    IbpTarget t; t.rig = &y;
    FakeRotor r; SkyRotor sk; sk.attach(&r); sk.ext = &t;
    CHECK(sk.start(SKY_IBP, 36.69, -6.13, true, mid + 12, 10000) && sk.tracking());
    NEAR(r.az, sk.az(), 1e-9); CHECK(t.beacon == 1);                    // VE8AT
    JsonDocument d; t.info(d.to<JsonObject>());
    CHECK(d["n"] == "VE8AT" && d["band"] == "20m" && d["left"] == 8);
    y.setFreq(7074000);                                                 // fuera: espera sin mover
    r.az = 0; sk.tick(mid + 30, 30000); NEAR(r.az, 0, 0);
    CHECK(skyParse("ibp") == SKY_IBP && std::string(skyName(SKY_IBP)) == "ibp");
}

struct CatHost2 : CatHost {
    RigMemory mem;
    SignalSweep sw;
    IbpTarget ib;
    SkyRotor sk;
    int saves = 0;
    CatHost2() { sk.attach(&r); sk.ext = &ib; ib.rig = &y; }
    Rotor& rotor() override { return sk; }
    SkyRotor* sky() override { return &sk; }
    RigMemory* rigMemory() override { return &mem; }
    void saveRigMemory() override { saves++; mem.dirty = false; }
    SignalSweep* sweeper() override { return &sw; }
    IbpTarget* ibp() override { return &ib; }
    const char* pin() override { return ""; }
    bool skyStart(int target, std::string& e) override {
        if (!sk.start(target, 36.69, -6.13, true, 1795910412, 5000)) { e = "no"; return false; }
        return true;
    }
};

// Mandos propios: Yaesu de texto y Kenwood
static void testCatExtNative() {
    {
        YaesuEngine e; std::string out; uint32_t t = 0;
        auto step = [&](const char* want, const char* reply) { t += 200; out.clear(); e.tick(t, out); if (out != want) printf("  Yaesu: esperaba «%s», sale «%s»\n", want, out.c_str()); CHECK(out == want); feedS(e, reply, t + 5); };
        step("FA;", "FA014074000;"); step("MD0;", "MD02;"); step("TX;", "TX0;"); step("SM0;", "SM0120;"); step("FB;", "FB014074000;");
        step("PC;", "PC050;");
        CHECK(e.ext() && fabs(e.ext()->lv.at("RFPOWER") - 0.5) < 1e-9);
        step("FA;", "FA014074000;"); step("MD0;", "MD02;"); step("TX;", "TX0;"); step("SM0;", "SM0120;"); step("FB;", "FB014074000;");
        step("AG0;", "?;");                                          // no lo tiene: fuera
        CHECK(!RigExt::has(e.ext()->setLv, "AF") && !e.setLevel("AF", 0.5));
        CHECK(e.setLevel("RF", 0.5)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "RG0128;");
        CHECK(e.setFunc("NB", true)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "NB01;");
        CHECK(e.setLevel("AGC", 5)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "GT02;");
        CHECK(e.setLevel("RFPOWER", 0.02)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "PC005;");   // mínimo 5 W
        CHECK(e.setRptr("-", -1)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "OS02;");
    }
    {
        KenwoodEngine e; std::string out; uint32_t t = 0;
        auto step = [&](const char* want, const char* reply) { t += 200; out.clear(); e.tick(t, out); if (out != want) printf("  Kenwood: esperaba «%s», sale «%s»\n", want, out.c_str()); CHECK(out == want); feedS(e, reply, t + 5); };
        // IF: frecuencia, 5 huecos, RIT -0150, RIT encendido, XIT apagado...
        step("IF;", "IF00014074000     -01501000000020000000;");
        CHECK(e.ext() && e.ext()->hasRit && e.ext()->rit == -150 && e.ext()->fn.at("RIT") && !e.ext()->fn.at("XIT"));
        step("SM0;", "SM00015;"); step("FB;", "FB00014074000;"); step("DA;", "DA0;");
        step("PC;", "PC100;");
        CHECK(fabs(e.ext()->lv.at("RFPOWER") - 1.0) < 1e-9);
        CHECK(e.setRit(250)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "RC;");
        t += 200; out.clear(); e.tick(t, out); CHECK(out == "RU00250;");
        CHECK(e.setFunc("XIT", true)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "XT1;");
        CHECK(e.setRptr("+", 600000)); t += 200; out.clear(); e.tick(t, out); CHECK(out == "OS1;");
        t += 200; out.clear(); e.tick(t, out); CHECK(out == "OF000600000;");
    }
}

static void testVersion() {
    CHECK(RC::versionCmp("5.5.3", "5.5.1") > 0);
    CHECK(RC::versionCmp("5.5.1", "5.5.3") < 0);
    CHECK(RC::versionCmp("5.10.0", "5.9.9") > 0);
    CHECK(RC::versionCmp("5.5", "5.5.0") == 0);
    CHECK(RC::versionCmp("v5.6.0", "5.5.9") > 0);
    CHECK(RC::versionCmp("", "5.5.3") < 0);
}

static void testCatApi2() {
    CatHost2 h;
    ApiSession s;
    std::vector<std::string> o;
    std::string out;
    h.y.tick(0, out); feedS(h.y, "FA014074000;", 5); feedS(h.y, "SM0120;", 6);
    o.clear(); s.handle("{\"c\":\"cat\"}", h, o);
    CHECK(o[0].find("\"band\":\"20m\"") != std::string::npos && o[0].find("\"lv\":0") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"catset\",\"band\":\"2m\"}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && h.y.state().freq == 145500000ULL && h.saves == 1);
    o.clear(); s.handle("{\"c\":\"catset\",\"band\":\"3m\"}", h, o); CHECK(o[0].find("band") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"catset\",\"bw\":2400}", h, o); CHECK(o[0].find("rejected") != std::string::npos);   // Yaesu: no
    o.clear(); s.handle("{\"c\":\"mem\",\"op\":\"save\",\"n\":\"Repe\"}", h, o);
    CHECK(o[0].find("\"e\":\"mem\"") != std::string::npos && o[0].find("\"n\":\"Repe\"") != std::string::npos && h.saves == 2);
    h.y.setFreq(7100000);
    o.clear(); s.handle("{\"c\":\"mem\",\"op\":\"go\",\"i\":0}", h, o); CHECK(h.y.state().freq == 145500000ULL);
    o.clear(); s.handle("{\"c\":\"mem\",\"op\":\"go\",\"i\":4}", h, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"mem\"}", h, o); CHECK(o[0].find("\"bands\":[\"160m\"") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"mem\",\"op\":\"del\",\"i\":0}", h, o); CHECK(h.mem.mem.empty());
    // Barrido y auto-pico
    o.clear(); s.handle("{\"c\":\"sweep\",\"on\":true,\"from\":0,\"to\":90,\"step\":10}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && h.sw.running() && h.sw.count() == 10);
    o.clear(); s.handle("{\"c\":\"get\"}", h, o); CHECK(o[0].find("\"sweep\":{\"run\":true") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"sweep\",\"on\":false}", h, o); CHECK(!h.sw.running() && h.r.stopped);
    o.clear(); s.handle("{\"c\":\"sweep\"}", h, o); CHECK(o[0].find("\"pts\":[[0,null]") != std::string::npos);
    // Pantalla (WebUI > Ajustes): sin pantalla, error; valores fuera de rango, error
    o.clear(); s.handle("{\"c\":\"lcd\",\"bright\":50}", h, o); CHECK(o[0].find("no lcd") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"lcd\",\"bright\":5}", h, o); CHECK(o[0].find("bright 10-100") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"lcd\",\"mode\":3}", h, o); CHECK(o[0].find("err") != std::string::npos);
    o.clear(); s.handle("{\"c\":\"fw\",\"op\":\"check\"}", h, o); CHECK(o[0].find("no fw") != std::string::npos);   // sin OTA por la red
    o.clear(); s.handle("{\"c\":\"peak\",\"on\":true,\"span\":100}", h, o); CHECK(o[0].find("span 1-90") != std::string::npos);
    h.r.az = 100;
    o.clear(); s.handle("{\"c\":\"peak\",\"on\":true}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && h.sw.peak() && h.sw.points().front().az == 90 && h.sw.count() == 11);
    o.clear(); s.handle("{\"c\":\"get\"}", h, o); CHECK(o[0].find("\"peak\":{\"running\":true") != std::string::npos);
    // IBP
    feedS(h.y, "FA014100000;", 10);
    o.clear(); s.handle("{\"c\":\"track\",\"t\":\"ibp\",\"lp\":true}", h, o);
    CHECK(o[0].find("ok") != std::string::npos && h.ib.longPath && h.sk.tracking());
    o.clear(); s.handle("{\"c\":\"get\"}", h, o);
    CHECK(o[0].find("\"t\":\"ibp\"") != std::string::npos && o[0].find("\"n\":\"VE8AT\"") != std::string::npos && o[0].find("\"lp\":true") != std::string::npos);
    FakeHost nh; ApiSession s2; s2.authed = true;
    o.clear(); s2.handle("{\"c\":\"mem\"}", nh, o); CHECK(o[0].find("no cat") != std::string::npos);
}

int main() {
    testRotctld();
    testGs232();
    testEasyComm();
    testRot2Prog();
    testControl();
    testSensorless();
    testTotp();
    testAprs();
    testApi();
    testWind();
    testHeading();
    testGyro();
    testAttitude();
    testPosHold();
    testUbx();
    testSky();
    testHab();
    testAnemo();
    testCatCiv();
    testCatYaesu();
    testCatKenwood();
    testCatYaesu5();
    testCatTone();
    testRsBus();
    testRigctld();
    testCatTracker();
    testCatApi();
    testSdrConnect();
    testRigctlClient();
    testRotctlClient();
    testHalfDuplex();
    testMoveLog();
    testRtc();
    testBox();
    testRigMem();
    testSweep();
    testIbp();
    testCatApi2();
    testRigctlExt();
    testVersion();
    testCatExtNative();
    printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
