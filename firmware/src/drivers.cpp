/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#include "drivers.h"
#include "gyro.h"
#include <Wire.h>
#include <vector>
#include "config.h"
#include "board.h"
#include "rc_control.h"
#include "rc_serialproto.h"
#include "exio.h"
#include "lan.h"
#include "rc_rotctl_client.h"
#include "rc_halfduplex.h"
#include "box.h"
#include "cat.h"
#include "sdlog.h"
#include <time.h>
#if ROTOR_HAS_WIFI
    #include <WiFi.h>
    #include "net.h"
#endif

namespace Drv {

    // =========================================================================================================================
    // Sensores: ADC de la placa o ADS1115 (16 bits, I2C). El ADS1115 se lee sin bloquear: un canal por vuelta
    // =========================================================================================================================
    namespace Ads {
        static bool     ok = false;
        static int      cur = -1;          // canal en conversion
        static uint32_t startedAt = 0;
        static double   value[4] = { NAN, NAN, NAN, NAN };

        static bool writeReg(uint8_t reg, uint16_t v) {
            Wire.beginTransmission((uint8_t)Cfg.adsAddr);
            Wire.write(reg); Wire.write((uint8_t)(v >> 8)); Wire.write((uint8_t)v);
            return Wire.endTransmission() == 0;
        }
        static bool readConv(int16_t& v) {
            Wire.beginTransmission((uint8_t)Cfg.adsAddr);
            Wire.write((uint8_t)0x00);
            if (Wire.endTransmission() != 0) return false;
            if (Wire.requestFrom((uint8_t)Cfg.adsAddr, (uint8_t)2) != 2) return false;
            v = (int16_t)((Wire.read() << 8) | Wire.read());
            return true;
        }
        static void start(int ch) {
            const uint16_t pga = (uint16_t)(Cfg.adsGain & 7) << 9;
            const uint16_t cfg = 0x8000 | (uint16_t)((4 + (ch & 3)) << 12) | pga | 0x0100 | 0x00E0 | 0x0003;   // un disparo, 860 SPS
            ok = writeReg(0x01, cfg);
            cur = ch;
            startedAt = millis();
        }
        static void begin(bool needed) {
            if (!needed || !Board::i2cBegin()) return;
            start(Cfg.azPins.adsChannel);
        }
        // Llamar a menudo: alterna los canales del acimut y de la elevacion
        static void poll(int chA, int chB) {
            if (cur < 0) return;
            if (millis() - startedAt < 3) return;
            int16_t v;
            if (readConv(v)) value[cur & 3] = v; else { value[cur & 3] = NAN; ok = false; }
            const int next = (cur == chA && chB >= 0) ? chB : chA;
            start(next);
        }
    }

    // =========================================================================================================================
    // Control directo
    // =========================================================================================================================
    static RC::DirectRotor direct;
    static bool            usingAds = false;
    static double          rawAz = NAN, rawEl = NAN;

    static double readSensor(const AxisPins& p, bool ads) {
        if (p.sensor == 1) return ads ? Ads::value[p.adsChannel & 3] : NAN;
        if (p.sensor == 0) return Board::readAdc(p.adcPin);
        if (p.sensor == 3) return Box::elevation();     // IMU de la placa en el brazo: grados del eje imu.axis
        return NAN;
    }

    static void outPin(int pin, bool on) {
        if (pin < 0) return;
        Board::digitalOut(pin, on ? Cfg.activeHigh : !Cfg.activeHigh);
    }

    static void applyAxis(const AxisPins& p, const RC::AxisOut& o) {
        if (Cfg.outMode == 1) {                         // puente H: PWM en IN1 o IN2
            Board::pwmWrite(p.pinA, o.dir > 0 ? o.speed : 0);
            Board::pwmWrite(p.pinB, o.dir < 0 ? o.speed : 0);
        } else {                                        // reles: CW / CCW (UP / DOWN), velocidad aparte si hay pin
            outPin(p.pinA, o.dir > 0);
            outPin(p.pinB, o.dir < 0);
            if (p.pinPwm >= 0) Board::pwmWrite(p.pinPwm, o.dir ? o.speed : 0);
        }
    }

    static void setupAxisPins(const AxisPins& p) {
        if (Cfg.outMode == 1) {
            Board::pwmAttach(p.pinA, Cfg.pwmFreq);
            Board::pwmAttach(p.pinB, Cfg.pwmFreq);
        } else {
            for (int pin : { p.pinA, p.pinB }) if (pin >= 0) { outPin(pin, false); Board::pinOutput(pin); outPin(pin, false); }
            if (p.pinPwm >= 0) Board::pwmAttach(p.pinPwm, Cfg.pwmFreq);
        }
        if (p.sensor == 0 && p.adcPin >= 0 && p.adcPin < PIN_EXIO_BASE) pinMode(p.adcPin, INPUT);
    }

    // =========================================================================================================================
    // Pasarela serie
    // =========================================================================================================================
    class SerialRotor : public RC::Rotor {
    public:
        Stream*  port = nullptr;
        double   az = 0, el = 0, taz = NAN, tel = NAN;
        bool     known = false;
        uint32_t lastReply = 0, lastPoll = 0, lastMoveSeen = 0;
        int      manualDir = 0;
        char     info_[48];

        void send(const std::string& s) { if (port) port->write((const uint8_t*)s.data(), s.size()); }

        // RS485 de dos hilos (serial.rs485) con GS-232 / EasyComm / Rot2Prog: una trama cada vez (rc_halfduplex.h).
        // El bus propio (proto 4) ya va así con su cola.
        RC::HalfDuplexQueue hd;
        bool half() const { return Cfg.serRs485 && Cfg.serProto != RC::SP_RSBUS; }
        void out(const std::string& s, bool reply = false, bool urgent = false) {
            if (!half()) { send(s); return; }
            hd.push(s, reply, urgent);
        }
        void outBin(const uint8_t* b, size_t n, bool reply = false, bool urgent = false) { out(std::string((const char*)b, n), reply, urgent); }

        bool setPos(double a, double e) override {
            taz = a; tel = e; manualDir = 0;
            switch (Cfg.serProto) {
                case RC::SP_GS232A: case RC::SP_GS232B: out(RC::GS232::cmdSet(a, e, Cfg.serHasEl)); break;
                case RC::SP_EASYCOMM2: out(RC::EasyComm::cmdSet(a, e)); break;
                case RC::SP_ROT2PROG: { uint8_t f[13]; RC::Rot2Prog::frameSet(f, a, Cfg.serHasEl ? e : 0); outBin(f, 13); break; }
                case RC::SP_RSBUS:
                    busPush(Cfg.serAzId, "SETPOSDG", RC::RsBus::fmtDeg(a), true);
                    if (Cfg.serHasEl) busPush(Cfg.serElId, "SETPOSDG", RC::RsBus::fmtDeg(e), true);
                    break;
            }
            return true;
        }
        bool setAz(double a) override {
            if (Cfg.serProto == RC::SP_RSBUS) { taz = a; manualDir = 0; busPush(Cfg.serAzId, "SETPOSDG", RC::RsBus::fmtDeg(a), true); return true; }
            return setPos(a, known ? el : 0);
        }
        void getPos(double& a, double& e) override { a = az; e = el; }
        bool stop() override {
            taz = tel = NAN; manualDir = 0;
            switch (Cfg.serProto) {
                case RC::SP_GS232A: case RC::SP_GS232B: out(RC::GS232::cmdStop(), false, true); break;
                case RC::SP_EASYCOMM2: out(RC::EasyComm::cmdStop(), false, true); break;
                case RC::SP_ROT2PROG: { uint8_t f[13]; RC::Rot2Prog::frameSimple(f, RC::Rot2Prog::K_STOP); outBin(f, 13, true, true); break; }
                case RC::SP_RSBUS:
                    busQ.clear();                                   // la parada va antes que nada
                    busPush(Cfg.serAzId, "STOP", "0", true);
                    if (Cfg.serHasEl) busPush(Cfg.serElId, "STOP", "0", true);
                    break;
            }
            return true;
        }
        bool park() override { return setPos(Cfg.parkAz, Cfg.parkEl); }
        bool move(int dir, int pct) override {
            if (Cfg.serProto == RC::SP_ROT2PROG) return false;
            if (!Cfg.serHasEl && (dir == RC::MOVE_UP || dir == RC::MOVE_DOWN)) return false;
            if (Cfg.serProto == RC::SP_RSBUS) {
                // sin orden de mover: ir hacia el tope de ese lado hasta que llegue la parada
                taz = tel = NAN;
                manualDir = dir;
                if (dir == RC::MOVE_LEFT)  busPush(Cfg.serAzId, "SETPOSDG", RC::RsBus::fmtDeg(Cfg.serMinAz), true);
                if (dir == RC::MOVE_RIGHT) busPush(Cfg.serAzId, "SETPOSDG", RC::RsBus::fmtDeg(Cfg.serMaxAz), true);
                if (dir == RC::MOVE_DOWN)  busPush(Cfg.serElId, "SETPOSDG", RC::RsBus::fmtDeg(0), true);
                if (dir == RC::MOVE_UP)    busPush(Cfg.serElId, "SETPOSDG", RC::RsBus::fmtDeg(Cfg.serMaxEl), true);
                return true;
            }
            taz = tel = NAN;
            manualDir = dir;
            if (Cfg.serProto == RC::SP_EASYCOMM2) out(RC::EasyComm::cmdMove(dir));
            else { if (pct > 0) out(RC::GS232::cmdSpeed(pct)); out(RC::GS232::cmdMove(dir)); }
            return true;
        }
        uint32_t status() override {
            uint32_t s = 0;
            const bool moving = millis() - lastMoveSeen < 1500;
            if (moving || manualDir) s |= RC::ST_MOVING;
            if (!isnan(taz) && fabs(RC::angleDiff(az, taz)) > 2.0) s |= RC::ST_BUSY | RC::ST_MOVING_AZ;
            if (Cfg.serHasEl && !isnan(tel) && fabs(tel - el) > 2.0) s |= RC::ST_BUSY | RC::ST_MOVING_EL;
            return s;
        }
        const char* info() override { snprintf(info_, sizeof(info_), "APRS LoRa+ Rotor (%s)", RC::serialProtoName(Cfg.serProto)); return info_; }
        double minAz() const override { return Cfg.serMinAz; }
        double maxAz() const override { return Cfg.serMaxAz; }
        double minEl() const override { return 0; }
        double maxEl() const override { return Cfg.serHasEl ? Cfg.serMaxEl : 0; }
        bool   hasEl() const override { return Cfg.serHasEl; }

        bool linkOk() const { return lastReply && millis() - lastReply < 3000; }

        // ---- bus RS485: una trama cada vez (semidúplex); la siguiente tras la respuesta o 200 ms
        struct BusItem { std::string data; bool urgent; };
        std::vector<BusItem> busQ;
        RC::RsBus::Reader    busRd;
        bool     busWaiting = false;
        uint32_t busSentAt = 0;
        uint8_t  busErr = 0, busErrAxis = 0;               // último ERR (código del controlador) y eje (1 AZ, 2 EL)
        bool     busAskEl = false;

        void busPush(int dst, const char* cmd, const std::string& params, bool urgent = false) {
            BusItem it{RC::RsBus::frame(Cfg.serBusId, dst, cmd, params), urgent};
            if (urgent) {
                size_t i = 0;
                while (i < busQ.size() && busQ[i].urgent) i++;
                busQ.insert(busQ.begin() + i, it);
            } else if (busQ.size() < 8) {
                busQ.push_back(it);
            }
        }
        void busPump(uint32_t now) {
            if (busWaiting && now - busSentAt < 200) return;
            busWaiting = false;
            if (busQ.empty()) return;
            send(busQ.front().data);
            busQ.erase(busQ.begin());
            busWaiting = true;
            busSentAt = now;
        }
        void busGot(const RC::RsBus::Msg& m) {
            const bool isAz = m.src == Cfg.serAzId, isEl = Cfg.serHasEl && m.src == Cfg.serElId;
            if (!isAz && !isEl) return;
            if (m.dst == Cfg.serBusId) busWaiting = false;
            if (m.cmd == "ERR" && (m.dst == RC::RsBus::BROADCAST || m.dst == Cfg.serBusId)) {
                busErr = (uint8_t)RC::RsBus::num(m.params);
                busErrAxis = isAz ? 1 : 2;
                if (busErr) { taz = tel = NAN; manualDir = 0; }
                lastReply = millis();
                return;
            }
            if (m.dst != Cfg.serBusId) return;
            if (m.cmd == "ACK_GETPOSDG") {
                const double v = RC::RsBus::num(m.params);
                if (isAz) gotPos(v, el, false); else gotPos(az, v, true);
            } else {
                lastReply = millis();
            }
        }
        uint8_t busFault() const {
            if (!busErr) return RC::F_NONE;
            if (busErr == 12) return RC::F_ESTOP;
            if (busErr == 15 || busErr == 16 || busErr == 18) return busErrAxis == 2 ? RC::F_STALL_EL : RC::F_STALL_AZ;
            return RC::F_SENSOR;
        }
        void busClear() {
            if (!busErr) return;
            busPush(busErrAxis == 2 ? Cfg.serElId : Cfg.serAzId, "SETREF", "0", true);   // borra el fallo sin buscar la referencia
            busErr = 0;
        }

        void gotPos(double a, double e, bool hasE) {
            if (known && (fabs(a - az) > 0.4 || (hasE && fabs(e - el) > 0.4))) lastMoveSeen = millis();
            az = a;
            if (hasE) el = e;
            known = true;
            lastReply = millis();
        }

        // Respuestas
        std::string line;
        uint8_t     bin[12];
        size_t      binLen = 0;
        bool        askEl = false;

        void poll() {
            if (!port) return;
            while (port->available()) {
                const int c = port->read();
                if (c < 0) break;
                if (Cfg.serProto == RC::SP_RSBUS) {
                    RC::RsBus::Msg m;
                    if (busRd.push((char)c, m)) busGot(m);
                    continue;
                }
                if (Cfg.serProto == RC::SP_ROT2PROG) {
                    if (binLen == 0 && c != 0x57) continue;
                    bin[binLen++] = (uint8_t)c;
                    if (binLen == 12) { double a, e; if (RC::Rot2Prog::parseReply(bin, a, e)) gotPos(a, e, Cfg.serHasEl); binLen = 0; hd.gotReply(millis()); }
                    continue;
                }
                if (c == '\n' || c == '\r') {
                    if (!line.empty()) {
                        double a = az, e = el;
                        if (Cfg.serProto == RC::SP_EASYCOMM2) {
                            bool ga, ge;
                            if (RC::EasyComm::parseReply(line.c_str(), a, e, ga, ge)) {
                                if (ga) gotPos(a, el, false);
                                if (ge) gotPos(az, e, true);
                            }
                        } else {
                            bool he;
                            if (RC::GS232::parsePos(line.c_str(), a, e, he)) {
                                if (a >= 0) gotPos(a, e, he); else gotPos(az, e, true);
                            }
                        }
                        line.clear();
                        hd.gotReply(millis());
                    }
                } else if (line.size() < 64) line += (char)c;
                else line.clear();
            }
            const uint32_t now = millis();
            if (now - lastPoll >= (uint32_t)Cfg.serPollMs && (!half() || hd.idle(now))) {
                lastPoll = now;
                switch (Cfg.serProto) {
                    case RC::SP_GS232A: case RC::SP_GS232B: out(RC::GS232::cmdQuery(Cfg.serHasEl), true); break;
                    case RC::SP_EASYCOMM2:
                        // AZ y EL alternos (Hamlib los pide por separado)
                        out(askEl && Cfg.serHasEl ? RC::EasyComm::cmdQueryEl() : RC::EasyComm::cmdQueryAz(), true);
                        askEl = !askEl;
                        break;
                    case RC::SP_ROT2PROG: { uint8_t f[13]; RC::Rot2Prog::frameSimple(f, RC::Rot2Prog::K_STATUS); outBin(f, 13, true); break; }
                    case RC::SP_RSBUS:
                        // AZ y EL alternos; las consultas mantienen vivo al controlador mientras se mueve
                        if (busQ.size() < 2) busPush(busAskEl && Cfg.serHasEl ? Cfg.serElId : Cfg.serAzId, "GETPOSDG", "0");
                        busAskEl = !busAskEl;
                        break;
                }
            }
            if (Cfg.serProto == RC::SP_RSBUS) busPump(now);
            else if (half()) { std::string o; if (hd.next(now, o)) send(o); }
        }
    };
    static SerialRotor serial;

    static void openSerial() {
    #if ROTOR_ESP32
        #if defined(SOC_UART_HP_NUM) && SOC_UART_HP_NUM < 3
            Serial1.begin(Cfg.serBaud, SERIAL_8N1, Cfg.serRx, Cfg.serTx);    // ESP32-C5 / C6: solo dos UART
            serial.port = &Serial1;
        #else
            Serial2.begin(Cfg.serBaud, SERIAL_8N1, Cfg.serRx, Cfg.serTx);
            serial.port = &Serial2;
        #endif
        // RS485 con transceptor sin conmutación automática: DE / RE en el RTS de la UART (semidúplex por hardware)
        if (Cfg.serDe >= 0) {
            HardwareSerial* u = static_cast<HardwareSerial*>(serial.port);
            if (!u->setPins(-1, -1, -1, Cfg.serDe) || !u->setMode(UART_MODE_RS485_HALF_DUPLEX)) logf("serial: RS485 DE en GPIO%d no vale\n", Cfg.serDe);
        }
    #else
        // UART0 (Serial1) o UART1 (Serial2) segun los pines elegidos
        if (Serial1.setRX(Cfg.serRx) && Serial1.setTX(Cfg.serTx)) { Serial1.begin(Cfg.serBaud); serial.port = &Serial1; }
        else if (Serial2.setRX(Cfg.serRx) && Serial2.setTX(Cfg.serTx)) { Serial2.begin(Cfg.serBaud); serial.port = &Serial2; }
        else logf("serial: pines RX %d / TX %d no valen para ninguna UART\n", Cfg.serRx, Cfg.serTx);
    #endif
        serial.hd.baud = (uint32_t)Cfg.serBaud;
    }

    // =========================================================================================================================
    // Rotor de otra caja por la red (driver 2): cliente de su rotctld. La Raspberry Pi con el Stepper Motor HAT, otra placa
    // o cualquier rotctld de Hamlib hace de mando; esta caja (p. ej. la LCD-7) es la pantalla y el punto de acceso de todo.
    // =========================================================================================================================
    static RC::RotctlClientRotor netR;
#if ROTOR_HAS_WIFI
    static WiFiClient netTcp;
    static uint32_t   netNextTry = 0;
    static uint32_t   netBackoff = 3000;                   // 3 s, hasta 15 s si no contesta (cada intento para el bucle 0,4 s)

    static void netLoop() {
        const uint32_t now = millis();
        const bool wifi = Net::up();                        // también como punto de acceso: la Pi puede entrar en él
        if (netR.connected() && (!netTcp.connected() || !wifi)) {
            netTcp.stop(); netR.onDisconnect(); netNextTry = now + 3000;
            logf("remote: %s:%d desconectado\n", Cfg.remoteHost.c_str(), Cfg.remotePort);
        }
        if (!netR.connected()) {
            if (!wifi || (int32_t)(now - netNextTry) < 0) return;
        #if ROTOR_ESP32
            const bool ok = netTcp.connect(Cfg.remoteHost.c_str(), (uint16_t)Cfg.remotePort, 400);
        #else
            netTcp.setTimeout(400);
            const bool ok = netTcp.connect(Cfg.remoteHost.c_str(), (uint16_t)Cfg.remotePort);
        #endif
            if (!ok) {
                netNextTry = millis() + netBackoff;
                if (netBackoff < 15000) netBackoff += 3000;
                return;
            }
            netBackoff = 3000;
            netTcp.setNoDelay(true);
            netR.onConnect(now);
            logf("remote: rotctld %s:%d\n", Cfg.remoteHost.c_str(), Cfg.remotePort);
        }
        char buf[128];
        int n;
        while ((n = netTcp.available()) > 0) {
            n = netTcp.read((uint8_t*)buf, n > (int)sizeof(buf) ? (int)sizeof(buf) : n);
            if (n <= 0) break;
            netR.feed(buf, (size_t)n, now);
        }
        std::string out;
        netR.tick(now, out);
        if (!out.empty()) netTcp.write((const uint8_t*)out.data(), out.size());
    }
#endif

    // =========================================================================================================================
    static uint32_t lastUpdate = 0;

    // Proteccion por viento: todo pasa por el envoltorio, que rechaza movimientos mientras esta aparcado
    static RC::WindGuard   windG;
    static RC::WindRotor   windR(windG);
    static RC::HeadingRotor headR;                          // clientes -> sol / luna -> rumbo -> actitud -> viento -> rotor
    static RC::AttitudeRotor attR;                          // escora / cabeceo / giro del mastil (plataforma movil)
    static RC::SkyRotor    skyR;
    RC::WindGuard& wind() { return windG; }
    RC::HeadingRotor& heading() { return headR; }
    RC::AttitudeRotor& attitude() { return attR; }
    bool skyStart(int target, std::string& err);
    static RC::IbpTarget   ibpT;
    static RC::HabTarget   habT;                        // globo por sus balizas APRS (rc_hab.h)
    static RC::MoveTarget  aprsT(RC::SKY_APRS);         // estacion APRS por su indicativo
    static RC::TrafficTarget aisT(RC::SKY_AIS);         // barco por AIS (red local / NMEA 2000)
    static RC::TrafficTarget adsbT(RC::SKY_ADSB);       // avion por ADS-B (SBS de dump1090 / readsb)
    static RC::SkyExtMux   extT;
    RC::MoveTarget* mover(int t) {
        return t == RC::SKY_HAB ? (RC::MoveTarget*)&habT : t == RC::SKY_APRS ? &aprsT : t == RC::SKY_AIS ? (RC::MoveTarget*)&aisT
             : t == RC::SKY_ADSB ? (RC::MoveTarget*)&adsbT : nullptr;
    }
    static RC::ObjTable objT[3];                        // aprs, ais, adsb
    RC::ObjTable* objects(int t) { return t >= RC::SKY_APRS && t <= RC::SKY_ADSB ? &objT[t - RC::SKY_APRS] : nullptr; }
    void objPut(int t, const std::string& id, const char* name, double lat, double lon, double alt, int64_t ts, const char* src, const char* sym) {
        RC::ObjTable* tb = objects(t);
        if (!tb || id.empty()) return;
        RC::ObjEntry& e = tb->up(id);
        if (name && name[0]) e.name = name;
        if (sym && sym[0] && sym[1]) { e.table = sym[0]; e.sym = sym[1]; }
        if (!isnan(lat)) tb->pos(id, lat, lon, alt, ts, src);
        if (t == RC::SKY_APRS && !isnan(lat) && aprsT.matches(id)) aprsT.fix(lat, lon, alt, ts, src);
    }
    void aisFix(uint32_t mmsi, const char* name, double lat, double lon, double altM) {
        const int64_t now = (int64_t)time(nullptr);
        aisT.ais(mmsi, name, lat, lon, altM, now, "ais");
        std::string nm = name ? name : "";
        while (!nm.empty() && (nm.back() == ' ' || nm.back() == '@')) nm.pop_back();
        objPut(RC::SKY_AIS, std::to_string(mmsi), nm.c_str(), lat, lon, altM, now, "ais");
    }
    void sbsLine(const std::string& line) {
        RC::Sbs::Msg m;
        if (!RC::Sbs::parse(line, m)) return;
        const int64_t now = (int64_t)time(nullptr);
        adsbT.sbs(m, now, "sbs");
        RC::ObjEntry& e = objT[2].up(m.hex);
        if (!m.flight.empty()) e.name = m.flight;
        if (!isnan(m.lat)) objT[2].pos(m.hex, m.lat, m.lon, !isnan(m.alt) ? m.alt : e.alt, now, "sbs");
        else if (!isnan(m.alt)) e.alt = m.alt;          // altitud sola (MSG,5 / 7): para la siguiente posicion
    }
    static uint32_t        clientSeq = 0, clientMs = 0;
    RC::HabTarget& hab() { return habT; }
    void habConfig() {
        habT.setCall(Cfg.habCall); habT.autoDetect = Cfg.habAuto; habT.autoAlt = Cfg.habAutoAlt;
        habT.predictS = Cfg.habPredictS; habT.maxAgeS = Cfg.habMaxAgeS;
        aprsT.predictS = 120; aprsT.maxAgeS = 1800;
        aisT.predictS = 120;  aisT.maxAgeS = 900;
        adsbT.predictS = 10;  adsbT.maxAgeS = 60;           // un avion: estimar poco y olvidar pronto
        objT[0].maxAgeS = 3600; objT[1].maxAgeS = 1800; objT[2].maxAgeS = 120; objT[2].cap = 60;
    }
    // Baliza APRS oida (LoRa de la placa): posicion del globo y, con hab.auto, empieza a seguirlo si el rotor esta libre
    // (sin otro seguimiento y sin ordenes de los clientes en hab.holdS)
    void habFrame(const std::string& frame, const char* src) {
        aprsT.onAprs(frame, (int64_t)time(nullptr), src);  // estacion APRS que se sigue
        RC::Hab::Pos p;
        if (RC::Hab::parse(frame, p)) {                   // a la lista APRS
            const char sy[3] = {p.table, p.sym, 0};
            RC::ObjEntry& e = objT[0].up(p.src);
            if (p.table) { e.table = sy[0]; e.sym = sy[1]; }
            objT[0].pos(p.src, p.lat, p.lon, p.alt, (int64_t)time(nullptr), src);
        }
        const int r = habT.onFrame(frame, (int64_t)time(nullptr), src);
        if (!r) return;
        if (r == 2) logf("HAB: globo detectado %s\n", habT.call.c_str());
        const uint32_t now = millis();
        if (!Cfg.habAuto || skyR.tracking() || (clientMs && now - clientMs < (uint32_t)Cfg.habHoldS * 1000u)) return;
        std::string e;
        if (skyStart(RC::SKY_HAB, e)) logf("HAB: siguiendo a %s\n", habT.call.c_str());
    }
    static RC::SignalSweep sweepS;
    RC::IbpTarget& ibp() { return ibpT; }
    RC::SignalSweep& sweep() { return sweepS; }

    // Barrido de señal / auto-pico: mueve el rotor punto a punto y lee el S-meter del CAT; al acabar, CSV en la microSD
    static void sweepLoop(uint32_t now) {
        if (!sweepS.running()) return;
        RC::CatEngine* e = Cat::engine();
        RC::Rotor& r = rotor();
        double az, el;
        r.getPos(az, el);
        const bool moving = (r.status() & (RC::ST_MOVING | RC::ST_BUSY)) != 0;
        double ta, te;
        const RC::SignalSweep::Act a = sweepS.tick(now, az, moving, e ? e->state().level : NAN, ta, te);
        if (a == RC::SignalSweep::AIM) { if (r.hasEl()) r.setPos(ta, te); else r.setAz(ta); }
        if (!sweepS.running() && !sweepS.peak()) {
        #if ROTOR_HAS_SD                                    // gmtime_r trae las divisiones de 64 bits a la IRAM: solo con microSD
            char st[32];
            const time_t t = time(nullptr);
            struct tm g;
            gmtime_r(&t, &g);
            strftime(st, sizeof st, "%Y-%m-%dT%H:%M:%SZ", &g);
            char name[48];
            strftime(name, sizeof name, "sweep-%Y%m%d-%H%M%S.csv", &g);
            SdLog::writeFile(name, sweepS.csv(st));
        #endif
            logf("barrido: máximo %.1f° (%.1f dB)\n", sweepS.bestAz(), sweepS.bestDb());
        }
    }
    RC::SkyRotor& sky() { return skyR; }

    bool skyStart(int target, std::string& err) {
        rotor();                                            // engancha la cadena
        double la, lo;
        const bool havePos = Lan::position(la, lo);
        const time_t t = time(nullptr);
        if (target != RC::SKY_OFF && !havePos) { err = "no station position (aprs.lat / lon or lan.pos)"; return false; }
        if (target != RC::SKY_OFF && t < 1704067200) { err = "no time (GPS or NTP)"; return false; }
        skyR.start(target, la, lo, havePos, (int64_t)t, millis());
        return true;
    }
    void setAnemoLocal(bool lanMeasured) { windG.local = Cfg.anemoPin >= 0 || lanMeasured; }
    void windConfig() {
        windG.cfg.on = Cfg.windOn; windG.cfg.parkMs = Cfg.windParkMs; windG.cfg.resumeMs = Cfg.windResumeMs; windG.cfg.holdMin = Cfg.windHoldMin;
        windG.local = Cfg.anemoPin >= 0;
        headR.enabled = Cfg.headComp;
        headR.stepDeg = Cfg.headStep;
        attR.enabled = Cfg.attOn;
        attR.stepDeg = Cfg.attStep;
        attR.staleMs = (uint32_t)(Cfg.attStaleS * 1000);
        attR.rollSign = Cfg.attRollSign; attR.pitchSign = Cfg.attPitchSign; attR.yawSign = Cfg.attYawSign;
        attR.rollZero = Cfg.attRollZero; attR.pitchZero = Cfg.attPitchZero; attR.yawZero = Cfg.attYawZero;
        skyR.stepDeg = Cfg.skyStep;
        skyR.lowEl = Cfg.skyMinEl;
        skyR.refraction = Cfg.skyRefr;
    }

    // Anemómetro de cazoletas: la interrupción cuenta los cierres de la ampolla (con filtro de rebotes) y cada segundo el
    // viento (media de 2 min) y la racha (mayor media de 3 s de los últimos 2 min) van a la protección por viento
#ifndef IRAM_ATTR
    #define IRAM_ATTR
#endif
    static RC::Anemometer   anemo;
    static volatile uint32_t anemoPulses = 0, anemoLastUs = 0;
    static uint32_t anemoLastFeed = 0;
    // Rebotes de la ampolla: un cierre cuenta si han pasado 5 ms desde el anterior (200 Hz como mucho)
    static void IRAM_ATTR anemoIsr() {
        const uint32_t t = (uint32_t)micros();
        if (t - anemoLastUs >= 5000) { anemoLastUs = t; anemoPulses = anemoPulses + 1; }
    }

    static void anemoBegin() {
        if (Cfg.anemoPin < 0) return;
        anemo.kmhPerHz = Cfg.anemoKmhHz;
        pinMode(Cfg.anemoPin, Cfg.anemoPullup ? INPUT_PULLUP : INPUT);
        attachInterrupt(digitalPinToInterrupt(Cfg.anemoPin), anemoIsr, FALLING);
        logf("anemometro en el pin %d (%.2f km/h por Hz)\n", Cfg.anemoPin, Cfg.anemoKmhHz);
    }

    static void anemoLoop(uint32_t now) {
        if (Cfg.anemoPin < 0) return;
        anemo.sample(anemoPulses, now);
        if (!anemo.have() || now - anemoLastFeed < 1000) return;
        anemoLastFeed = now;
        if (windG.update(anemo.avgMs(120), anemo.gustMs(120), -1, 0, "anemo", now)) { rotor().stop(); rotor().park(); }
    }
    static RC::Rotor& realRotor() { if (Cfg.driver == 1) return serial; if (Cfg.driver == 2) return netR; return direct; }

    void begin() {
        windConfig();
        habConfig();
        anemoBegin();
        if (Cfg.driver == 1) {
            openSerial();
            return;
        }
        if (Cfg.driver == 2) {                              // límites hasta que conteste \dump_state
            netR.minAz_ = Cfg.serMinAz; netR.maxAz_ = Cfg.serMaxAz; netR.maxEl_ = Cfg.serMaxEl; netR.hasEl_ = Cfg.serHasEl;
            netR.pollMs = (uint32_t)Cfg.serPollMs;
            return;
        }
        direct.az.cfg = Cfg.az;
        direct.el.cfg = Cfg.el;
        direct.el.cfg.enabled = Cfg.elEnabled;
        direct.az.cfg.sensorless = Cfg.azPins.sensor == 2;
        direct.el.cfg.sensorless = Cfg.elPins.sensor == 2;
        if (Cfg.elPins.sensor == 3) {                       // IMU: la lectura ya son grados; sin calibrar, tal cual
            RotorConfig d;
            Config::defaults(d);
            if (Cfg.el.rawA == d.el.rawA && Cfg.el.rawB == d.el.rawB) {
                direct.el.cfg.rawA = 0; direct.el.cfg.degA = 0; direct.el.cfg.rawB = 90; direct.el.cfg.degB = 90;
            }
        }
        direct.parkAz = Cfg.parkAz;
        direct.parkEl = Cfg.parkEl;
        direct.reportMech = Cfg.reportMech;
        setupAxisPins(Cfg.azPins);
        if (Cfg.elEnabled) setupAxisPins(Cfg.elPins);
        if (Cfg.brakePin >= 0) { outPin(Cfg.brakePin, false); Board::pinOutput(Cfg.brakePin); outPin(Cfg.brakePin, false); }
        usingAds = Cfg.azPins.sensor == 1 || (Cfg.elEnabled && Cfg.elPins.sensor == 1);
        Ads::begin(usingAds);
    }

    void allOff() {
        if (Cfg.driver == 1 || Cfg.driver == 2) return;
        RC::AxisOut off;
        applyAxis(Cfg.azPins, off);
        if (Cfg.elEnabled) applyAxis(Cfg.elPins, off);
        outPin(Cfg.brakePin, false);
    }

    void loop() {
        windG.tick(millis());
        anemoLoop(millis());
        if (skyR.clientSeq() != clientSeq) { clientSeq = skyR.clientSeq(); clientMs = millis(); }   // orden de un cliente
        if (skyR.tracking()) {                              // la estacion puede moverse (posicion de la red): se pone al dia
            double la, lo;
            if (Lan::position(la, lo)) skyR.setStation(la, lo);
            if (RC::MoveTarget* mv = mover(skyR.target())) { const double a = Lan::gpsView().alt; mv->stationAlt = isnan(a) ? Cfg.habAlt : a; }
            skyR.tick((int64_t)time(nullptr), millis());
        }
        sweepLoop(millis());
        if (Cfg.driver == 1) { serial.poll(); return; }
        if (Cfg.driver == 2) {
        #if ROTOR_HAS_WIFI
            netLoop();
        #endif
            return;
        }
        if (usingAds) Ads::poll(Cfg.azPins.sensor == 1 ? Cfg.azPins.adsChannel : -1, (Cfg.elEnabled && Cfg.elPins.sensor == 1) ? Cfg.elPins.adsChannel : -1);
        const uint32_t now = millis();
        if (now - lastUpdate < 20) return;
        lastUpdate = now;
        rawAz = readSensor(Cfg.azPins, usingAds);
        rawEl = Cfg.elEnabled ? readSensor(Cfg.elPins, usingAds) : NAN;
        direct.update(now, rawAz, rawEl);
        applyAxis(Cfg.azPins, direct.az.out());
        if (Cfg.elEnabled) applyAxis(Cfg.elPins, direct.el.out());
        outPin(Cfg.brakePin, direct.az.out().brakeRelease || (Cfg.elEnabled && direct.el.out().brakeRelease));
    }

    RC::Rotor& rotor() {
        // clientes -> sol / luna -> rumbo -> actitud -> sujetar con los giroscopios -> viento -> rotor
        windR.attach(&realRotor()); Gyro::hold().attach(&windR); attR.attach(&Gyro::hold()); headR.attach(&attR); skyR.attach(&headR);
        extT[RC::SKY_IBP] = &ibpT; extT[RC::SKY_HAB] = &habT; extT[RC::SKY_APRS] = &aprsT;
        extT[RC::SKY_AIS] = &aisT; extT[RC::SKY_ADSB] = &adsbT;
        skyR.ext = &extT; ibpT.rig = Cat::engine();
        return skyR;
    }

    const char* name() {
        if (Cfg.driver == 1) return RC::serialProtoName(Cfg.serProto);
        if (Cfg.driver == 2) return "rotctld (network)";
        return Cfg.outMode == 1 ? "direct (H-bridge)" : "direct (relays)";
    }

    uint8_t fault() {
        uint8_t f;
        if (Cfg.driver == 1) {
            f = !serial.linkOk() ? RC::F_LINK : (Cfg.serProto == RC::SP_RSBUS ? serial.busFault() : RC::F_NONE);
        } else if (Cfg.driver == 2) {
            f = netR.linkOk(millis()) ? RC::F_NONE : RC::F_LINK;
        } else {
            f = direct.fault();
        }
        if (f == RC::F_NONE && windG.locked()) return RC::F_WIND;
        return f == RC::F_NONE && Gyro::hold().slip() ? RC::F_SLIP : f;
    }

    void raw(JsonObject o) {
        if (Cfg.anemoPin >= 0) {                                    // para calibrar el anemómetro: impulsos por segundo
            o["anemoHz"] = round(anemo.hz(3) * 100) / 100;
            o["anemoPulses"] = (uint32_t)anemoPulses;
        }
        if (Cfg.driver == 2) {
            o["link"] = netR.linkOk(millis());
            o["remote"] = Cfg.remoteHost;
            return;
        }
        if (Cfg.driver == 1) {
            o["link"] = serial.linkOk();
            if (Cfg.serProto == RC::SP_RSBUS && serial.busErr) o["err"] = serial.busErr;   // código del controlador
            return;
        }
        if (!isnan(rawAz)) o["az"] = rawAz;
        if (!isnan(rawEl)) o["el"] = rawEl;
        o["unit"] = (Cfg.azPins.sensor == 1) ? "ads" : (Board::adcIsCounts(Cfg.azPins.adcPin) ? "adc" : "mV");
    }

    void posExtra(JsonObject o) {
        o["f"] = RC::faultText(fault());
        if (Cfg.driver == 2) {
            if (!isnan(netR.taz)) o["taz"] = netR.taz;
            if (!isnan(netR.tel) && netR.hasEl()) o["tel"] = netR.tel;
            return;
        }
        if (Cfg.driver == 1) {
            if (!isnan(serial.taz)) o["taz"] = serial.taz;
            if (!isnan(serial.tel) && Cfg.serHasEl) o["tel"] = serial.tel;
            return;
        }
        o["maz"] = round(direct.az.pos() * 10) / 10;
        if (!isnan(direct.az.target())) o["taz"] = round(direct.az.target() * 10) / 10;
        if (Cfg.elEnabled && !isnan(direct.el.target())) o["tel"] = round(direct.el.target() * 10) / 10;
    }

    static RC::Axis* axisOf(const char* a, RC::AxisCfg** cfg) {
        if (strcmp(a, "el") == 0) { *cfg = &Cfg.el; return Cfg.elEnabled ? &direct.el : nullptr; }
        *cfg = &Cfg.az;
        return &direct.az;
    }

    bool calibrate(const char* axis, const char* pt, double deg, std::string& err) {
        if (Cfg.driver != 0) { err = "only direct drive"; return false; }
        RC::AxisCfg* c;
        RC::Axis* ax = axisOf(axis, &c);
        if (!ax) { err = "no el axis"; return false; }
        const double r = strcmp(axis, "el") == 0 ? rawEl : rawAz;
        if (isnan(r)) { err = "no sensor reading"; return false; }
        if (strcmp(pt, "b") == 0) { c->rawB = r; c->degB = deg; }
        else { c->rawA = r; c->degA = deg; }
        ax->cfg.rawA = c->rawA; ax->cfg.degA = c->degA; ax->cfg.rawB = c->rawB; ax->cfg.degB = c->degB;
        if (!Config::save()) { err = "save failed"; return false; }
        return true;
    }

    bool setHere(const char* axis, double deg, std::string& err) {
        if (Cfg.driver != 0) { err = "only direct drive"; return false; }
        RC::AxisCfg* c;
        RC::Axis* ax = axisOf(axis, &c);
        if (!ax || !ax->havePos()) { err = "no position"; return false; }
        const double delta = deg - ax->pos();
        c->degA += delta; c->degB += delta;
        ax->cfg.degA = c->degA; ax->cfg.degB = c->degB;
        if (!Config::save()) { err = "save failed"; return false; }
        return true;
    }

    void clearFault() {
        windG.release();
        Gyro::hold().clearSlip();
        if (Cfg.driver == 0) direct.clearFaults();
        else if (Cfg.serProto == RC::SP_RSBUS) serial.busClear();
    }
}
