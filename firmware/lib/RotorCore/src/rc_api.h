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
// Protocolo de control JSON por lineas (docs/CONTROL_PROTOCOL.md): el mismo por BLE, por TCP (puerto 4534) y en la WebUI (POST /api).
// Lo implementa igual el demonio de la Raspberry Pi (raspberrypi/aprs_lora_plus_rotor/api.py) para que la app hable con todos igual.
#include <ArduinoJson.h>
#include <vector>
#include <time.h>
#include "rc_common.h"
#include "rc_rotctld.h"
#include "rc_cat.h"
#include "rc_wind.h"
#include "rc_sky.h"
#include "rc_attitude.h"
#include "rc_rigmem.h"
#include "rc_sweep.h"
#include "rc_ibp.h"
#include "rc_hab.h"
#include "wind.h"          // plotter_core: beaufort()

namespace RC {

    static const int API_VERSION = 1;
    static const size_t CFG_CHUNK = 180;     // bytes de configuracion por trozo (cabe en un MTU BLE de 247 con el envoltorio JSON)

    class ApiHost {
    public:
        virtual ~ApiHost() {}
        virtual Rotor&      rotor() = 0;
        virtual void        info(JsonObject o) = 0;                         // dev, ver, board, drv, caps...
        virtual void        posExtra(JsonObject o) { (void)o; }             // mecanico, objetivos, fallo, bruto...
        virtual std::string configJson() = 0;                               // configuracion entera (contraseñas incluidas: solo con PIN)
        virtual bool        applyConfig(const std::string& json, std::string& err) = 0;   // valida, guarda; puede reiniciar luego
        virtual bool        calibrate(const char* axis, const char* pt, double deg, std::string& err) = 0;   // pt "a"/"b": toma la lectura actual
        virtual bool        setHere(const char* axis, double deg, std::string& err) = 0;   // corrige el desfase: la posicion actual pasa a ser deg
        virtual void        raw(JsonObject o) = 0;                          // lecturas en bruto de los sensores
        virtual void        clearFault() = 0;
        virtual void        reboot() = 0;
        virtual const char* pin() = 0;                                      // "" = sin PIN
        virtual std::string lastAprs() { return ""; }
        virtual Rig*        rig() { return nullptr; }                       // emisora por CAT (nullptr = sin CAT)
        virtual CatTracker* catTracker() { return nullptr; }
        virtual bool        catPttAllowed() { return false; }
        virtual uint32_t    nowMs() { return 0; }
        virtual int64_t     unixNow() { return 0; }                             // hora Unix (UTC) del equipo
        virtual WindGuard*  wind() { return nullptr; }                      // proteccion por viento (nullptr = sin ella)
        virtual SkyRotor*   sky() { return nullptr; }                       // seguir el sol o la luna (nullptr = sin ello)
        virtual AttitudeRotor* attitude() { return nullptr; }
        virtual bool        gyroZero(std::string& err) { err = "no gyro"; return false; }   // giroscopios: cero de la cabeza               // compensacion de actitud (nullptr = sin ella)
        virtual void        saveAttZero(double r, double p, double y) { (void)r; (void)p; (void)y; }   // guarda la tara en la configuracion
        // Empieza a seguir (SKY_SUN / SKY_MOON) o para (SKY_OFF); el anfitrion pone la posicion de la estacion y la hora
        virtual bool        skyStart(int target, std::string& err) { (void)target; err = "no sky"; return false; }
        virtual IbpTarget*  ibp() { return nullptr; }
        virtual MoveTarget* mover(int target) { (void)target; return nullptr; }   // objetivos moviles: hab, aprs, ais, adsb (rc_hab.h)
        virtual ObjTable*   objects(int target) { (void)target; return nullptr; } // lo oido de cada clase (aprs, ais, adsb) para elegir
        virtual bool        stationPos(double& lat, double& lon, double& alt) { (void)lat; (void)lon; (void)alt; return false; }
        virtual bool        aprsfi(const char* q, std::string& err) { (void)q; err = "no aprs.fi"; return false; }   // busca un indicativo en aprs.fi (la respuesta llega como evento objlist)
        virtual RigMemory*  rigMemory() { return nullptr; }                 // bandas y memorias de la emisora
        virtual void        saveRigMemory() {}                              // guarda bandas y memorias en la configuración
        // Pantalla de la placa (WebUI > Ajustes): brillo %, segundos hasta atenuar, tema 0 auto / 1 claro / 2 oscuro;
        // -1 = no cambiar. Se aplica al momento y se guarda sin reiniciar. false = no hay pantalla.
        virtual bool        lcdSet(int bright, int dimS, int mode) { (void)bright; (void)dimS; (void)mode; return false; }
        // Actualizar el firmware desde la red: op "check" (buscar), "install" (instalar lo encontrado) o "" (estado).
        // Rellena o con el estado; false = este equipo no puede (o la operación no se puede ahora: o["why"]).
        virtual bool        fw(const char* op, JsonObject o) { (void)op; (void)o; return false; }
        virtual SignalSweep* sweeper() { return nullptr; }                  // barrido de señal / auto-pico con el S-meter
    };

    class ApiSession {
    public:
        bool     authed = false;
        uint32_t subMs  = 0;            // eventos de posicion periodicos (0 = solo al pedirlos)

        // Una linea JSON del cliente -> lineas de respuesta (sin '\n')
        void handle(const std::string& line, ApiHost& h, std::vector<std::string>& out) {
            JsonDocument in;
            if (deserializeJson(in, line) != DeserializationError::Ok || !in["c"].is<const char*>()) { err(out, "", "bad json"); return; }
            const std::string c = in["c"].as<const char*>();
            const bool needPin = h.pin() && h.pin()[0];
            if (c == "auth") {
                const char* p = in["pin"] | "";
                if (!needPin || strcmp(p, h.pin()) == 0) { authed = true; ok(out, c); }
                else { authed = false; err(out, c, "bad pin"); }
                return;
            }
            if (c == "info") { info(h, out); return; }
            if (c == "get")  { out.push_back(posEvent(h)); return; }
            if (c == "raw")  { JsonDocument d; d["e"] = "raw"; h.raw(d.as<JsonObject>()); out.push_back(dump(d)); return; }
            if (c == "sub")  { subMs = in["ms"] | 1000; if (subMs != 0 && subMs < 200) subMs = 200; ok(out, c); return; }
            if (c == "cat")  { const std::string e = catEvent(h); if (e.empty()) err(out, c, "no cat"); else out.push_back(e); return; }
            if (needPin && !authed) { err(out, c, "auth required"); return; }

            Rotor& r = h.rotor();
            if (c == "pos") {
                if (!in["az"].is<double>()) { err(out, c, "az"); return; }
                const double az = in["az"].as<double>();
                bool okk;
                if (in["el"].is<double>() && r.hasEl()) {
                    double el = in["el"].as<double>();
                    if (el < r.minEl()) el = r.minEl();
                    if (el > r.maxEl()) el = r.maxEl();
                    okk = r.setPos(az, el);
                } else okk = r.setAz(az);
                if (okk) ok(out, c); else err(out, c, "rejected");
                return;
            }
            if (c == "stop")  { r.stop(); ok(out, c); return; }
            if (c == "park")  { if (r.park()) ok(out, c); else err(out, c, "rejected"); return; }
            if (c == "clear") { h.clearFault(); ok(out, c); return; }
            if (c == "move") {
                const int dir = parseMoveDir(in["d"] | "");
                if (!dir) { err(out, c, "d"); return; }
                if (r.move(dir, in["s"] | 0)) ok(out, c); else err(out, c, "rejected");
                return;
            }
            if (c == "cal") {
                std::string e;
                if (h.calibrate(in["axis"] | "az", in["pt"] | "a", in["deg"] | 0.0, e)) ok(out, c); else err(out, c, e.c_str());
                return;
            }
            if (c == "here") {
                std::string e;
                if (h.setHere(in["axis"] | "az", in["deg"] | 0.0, e)) ok(out, c); else err(out, c, e.c_str());
                return;
            }
            if (c == "cfgget") {
                const std::string cfg = h.configJson();
                const size_t n = (cfg.size() + CFG_CHUNK - 1) / CFG_CHUNK;
                for (size_t i = 0; i < n || i == 0; i++) {
                    JsonDocument d;
                    d["e"] = "cfg"; d["i"] = (int)i; d["n"] = (int)(n ? n : 1);
                    d["d"] = cfg.substr(i * CFG_CHUNK, CFG_CHUNK);
                    out.push_back(dump(d));
                    if (n == 0) break;
                }
                return;
            }
            if (c == "cfgset") {
                const int i = in["i"] | -1, n = in["n"] | 0;
                const char* d = in["d"] | "";
                if (i < 0 || n <= 0 || n > 200 || i >= n) { err(out, c, "i/n"); return; }
                if (i == 0) { cfgIn_.clear(); cfgNext_ = 0; }
                if (i != cfgNext_) { err(out, c, "order"); cfgNext_ = 0; cfgIn_.clear(); return; }
                cfgIn_ += d;
                cfgNext_++;
                if (cfgIn_.size() > 16384) { err(out, c, "too big"); cfgNext_ = 0; cfgIn_.clear(); return; }
                if (i + 1 < n) { JsonDocument a; a["e"] = "ok"; a["c"] = c; a["i"] = i; out.push_back(dump(a)); return; }
                std::string e;
                const bool good = h.applyConfig(cfgIn_, e);
                cfgIn_.clear(); cfgNext_ = 0;
                if (!good) { err(out, c, e.c_str()); return; }
                JsonDocument a; a["e"] = "ok"; a["c"] = c; a["i"] = i; a["done"] = true; out.push_back(dump(a));
                return;
            }
            if (c == "catset") {
                Rig* g = h.rig();
                if (!g) { err(out, c, "no cat"); return; }
                bool good = true;
                if (in["f"].is<double>()) { const double f = in["f"].as<double>(); good &= f > 0 && f < 1e11 && g->setFreq((uint64_t)llround(f)); }
                if (in["m"].is<const char*>()) good &= g->setMode(in["m"].as<const char*>());
                if (in["txf"].is<double>()) { const double f = in["txf"].as<double>(); good &= f > 0 && f < 1e11 && g->setTxFreq((uint64_t)llround(f)); }
                if (in["split"].is<bool>()) good &= g->setSplit(in["split"].as<bool>());
                if (in["tone"].is<double>()) { const double t = in["tone"].as<double>(); good &= t >= 0 && t <= 260 && g->setTone((int)lround(t * 10)); }
                if (in["bw"].is<int>()) { const int bw = in["bw"].as<int>(); good &= bw >= 100 && bw <= 500000 && g->setBandwidth(bw); }
                if (in["band"].is<const char*>()) {             // banda de aficionado: lo último que hubo en ella
                    RigMemory* m = h.rigMemory();
                    const int b = bandByName(in["band"].as<const char*>());
                    if (!m || b < 0) { err(out, c, "band"); return; }
                    good &= m->gotoBand(b, *g);
                    h.saveRigMemory();
                }
                if (in["vfo"].is<const char*>()) {
                    const std::string v = in["vfo"].as<const char*>();
                    good &= v == "swap" ? g->toggleVfo() : g->setVfo(v == "B" ? 'B' : 'A');
                }
                // Mandos, uno por orden: {"lvl":"RFPOWER","v":0.5}, {"fn":"NB","on":true}, {"rit":-200}, {"xit":0}, {"rs":"-","ro":600000}
                if (in["lvl"].is<const char*>()) good &= in["v"].is<double>() && g->setLevel(in["lvl"].as<const char*>(), in["v"].as<double>());
                if (in["fn"].is<const char*>()) good &= in["on"].is<bool>() && g->setFunc(in["fn"].as<const char*>(), in["on"].as<bool>());
                if (in["rit"].is<int>()) { const int v = in["rit"].as<int>(); good &= v >= -99999 && v <= 99999 && g->setRit(v); }
                if (in["xit"].is<int>()) { const int v = in["xit"].as<int>(); good &= v >= -99999 && v <= 99999 && g->setXit(v); }
                if (in["rs"].is<const char*>()) good &= g->setRptr(in["rs"].as<const char*>(), in["ro"].is<double>() ? (long long)in["ro"].as<double>() : -1);
                if (in["ptt"].is<bool>()) {
                    const bool on = in["ptt"].as<bool>();
                    if (on && !h.catPttAllowed()) { err(out, c, "ptt not allowed"); return; }
                    good &= g->setPtt(on);
                }
                if (good) ok(out, c); else err(out, c, "rejected");
                return;
            }
            if (c == "mem") {                                   // memorias: {"op":"save","i":n,"n":nombre} / "go" / "del"; sin op, la lista
                Rig* g = h.rig();
                RigMemory* m = h.rigMemory();
                if (!g || !m) { err(out, c, "no cat"); return; }
                const std::string op = in["op"] | "";
                const int i = in["i"] | -1;
                bool good = true;
                if (op == "save") good = m->save(i, in["n"] | "", g->state());
                else if (op == "go") good = m->recall(i, *g);
                else if (op == "del") good = m->remove(i);
                else if (!op.empty()) { err(out, c, "op"); return; }
                if (!good) { err(out, c, op == "save" && m->mem.size() >= RigMemory::MAX ? "full" : "i"); return; }
                if (m->dirty) h.saveRigMemory();
                JsonDocument d;
                m->listJson(d.to<JsonObject>(), &g->state());
                d["e"] = "mem";
                out.push_back(dump(d));
                return;
            }
            if (c == "sweep" || c == "peak") {                  // barrido de señal / auto-pico con el S-meter del CAT
                SignalSweep* sw = h.sweeper();
                Rig* g = h.rig();
                if (!sw || !g) { err(out, c, c == "peak" ? "no probe (configura el CAT)" : "no cat"); return; }
                if (in["on"].is<bool>() && !in["on"].as<bool>()) { sw->stop(); r.stop(); ok(out, c); return; }
                if (in["on"].is<bool>()) {
                    std::string e;
                    double az, el;
                    r.getPos(az, el);
                    if (!r.hasEl()) el = 0;
                    bool started;
                    if (c == "peak") {
                        const double span = in["span"] | 10.0, step = in["step"] | 2.0;
                        started = span >= 1 && span <= 90 && sw->start(az - span, az + span, step, el, true, h.nowMs(), e);
                        if (e.empty() && !started) e = "span 1-90";
                    } else {
                        started = sw->start(in["from"] | 0.0, in["to"] | 355.0, in["step"] | 5.0, in["el"] | el, false, h.nowMs(), e);
                    }
                    if (!started) { err(out, c, e.c_str()); return; }
                    if (SkyRotor* sk = h.sky()) sk->stopTracking();
                    ok(out, c);
                    return;
                }
                JsonDocument d;                                  // sin «on»: el último resultado
                d["e"] = "sweep";
                sweepJson(sw, d.as<JsonObject>(), true);
                out.push_back(dump(d));
                return;
            }
            if (c == "cattrack") {
                CatTracker* t = h.catTracker();
                if (!t) { err(out, c, "no cat"); return; }
                if (in["on"].is<bool>()) { t->enabled = in["on"].as<bool>(); t->reset(); }
                if (in["dl"].is<double>() || in["ul"].is<double>()) {
                    t->update(in["name"] | "", (uint64_t)llround(in["dl"] | 0.0), (uint64_t)llround(in["ul"] | 0.0), in["rr"] | 0.0, h.nowMs());
                }
                ok(out, c);
                return;
            }
            if (c == "wx") {                                    // tiempo de internet de la app: ws / wg m/s, wd grados, age s, src
                WindGuard* g = h.wind();
                if (!g) { err(out, c, "no wind"); return; }
                if (g->local) { ok(out, c); return; }           // manda el anemómetro de la caja
                if (!in["ws"].is<double>() && !in["wg"].is<double>()) { err(out, c, "ws"); return; }
                const double ws = in["ws"] | 0.0, wg = in["wg"].is<double>() ? in["wg"].as<double>() : -1.0;
                if (ws < 0 || ws > 150 || wg > 150) { err(out, c, "range"); return; }
                const long age = in["age"] | 0L;
                if (g->update(ws, wg, in["wd"] | -1, (uint32_t)(age < 0 ? 0 : age > 86400 ? 86400 : age), in["src"] | "", h.nowMs())) {
                    r.stop(); r.park();
                }
                ok(out, c);
                return;
            }
            if (c == "track") {                                 // {"c":"track","t":"sun"|"moon"|"off"}
                const int t = skyParse(in["t"] | "");
                if (t < 0) { err(out, c, "t"); return; }
                if (t == SKY_IBP) {
                    IbpTarget* ib = h.ibp();
                    if (!ib || !h.rig()) { err(out, c, "no cat"); return; }
                    ib->longPath = in["lp"] | false;
                }
                if (t >= SKY_HAB && t <= SKY_ADSB) {            // {"c":"track","t":"hab"|"aprs"|"ais"|"adsb","id":...}; hab sin id: el detectado
                    MoveTarget* m = h.mover(t);
                    if (!m) { err(out, c, "no target"); return; }
                    const char* id = in["id"] | (in["call"] | "");
                    if (id[0]) m->setCall(id);
                    if (ObjTable* tb = h.objects(t)) if (!m->have() && !m->call.empty()) {   // ya oido: se empieza con su ultima posicion
                        const ObjEntry* b = nullptr;
                        for (const auto& e : tb->v) if (!isnan(e.lat) && m->matches(e.id, e.name) && (!b || e.t > b->t)) b = &e;
                        if (b) { if (!b->name.empty()) m->name = b->name; m->fix(b->lat, b->lon, b->alt, b->t, b->src.c_str()); }
                    }
                    const bool autoHab = t == SKY_HAB && static_cast<HabTarget*>(m)->autoDetect;
                    if (m->call.empty() && !autoHab) { err(out, c, "id"); return; }
                }
                if (t == SKY_OFF) { if (SkyRotor* s = h.sky()) s->markClient(); }   // el automatico de globos espera
                std::string e;
                if (h.skyStart(t, e)) ok(out, c); else err(out, c, e.c_str());
                return;
            }
            if (c == "hab" || c == "obj") {                     // posicion desde la app: {"c":"obj","k":"aprs"|"ais"|"adsb"|"hab","id","lat","lon","alt" m,"name","t" unix}
                const int k = c == "hab" ? (int)SKY_HAB : skyParse(in["k"] | "");
                MoveTarget* m = (k >= SKY_HAB && k <= SKY_ADSB) ? h.mover(k) : nullptr;
                if (!m) { err(out, c, "k"); return; }
                if (!in["lat"].is<double>() || !in["lon"].is<double>()) { err(out, c, "lat/lon"); return; }
                const char* id = in["id"] | (in["call"] | "");
                const char* nm = in["name"] | "";
                const int64_t t = in["t"].is<int64_t>() ? in["t"].as<int64_t>() : h.unixNow();
                const double la = in["lat"].as<double>(), lo = in["lon"].as<double>(), al = in["alt"].is<double>() ? in["alt"].as<double>() : NAN;
                const char* src = in["src"] | "app";
                ObjTable* tb = h.objects(k);
                if (tb && id[0]) {                              // a la lista para elegir
                    ObjEntry& e = tb->up(id);
                    if (nm[0]) e.name = nm;
                    const char* sy = in["sym"] | "";
                    if (sy[0] && sy[1]) { e.table = sy[0]; e.sym = sy[1]; }
                    tb->pos(id, la, lo, al, t, src);
                }
                if (id[0] && m->call.empty() && !tb) m->setCall(id);
                if (id[0] && !m->matches(id, nm)) { if (tb) ok(out, c); else err(out, c, "other id"); return; }
                if (nm[0]) m->name = nm;
                m->fix(la, lo, al, t, src);
                ok(out, c);
                return;
            }
            if (c == "objlist") {                               // {"c":"objlist","k":"aprs"|"ais"|"adsb"}: lo oido, por distancia
                const int k = skyParse(in["k"] | "");
                ObjTable* tb = (k >= SKY_APRS && k <= SKY_ADSB) ? h.objects(k) : nullptr;
                if (!tb) { err(out, c, "k"); return; }
                out.push_back(objList(h, k, *tb));
                return;
            }
            if (c == "aprsfi") {                                // {"c":"aprsfi","q":"EA7JRS-9"}: el resultado llega como objlist
                std::string e;
                const char* q = in["q"] | "";
                if (!q[0]) { err(out, c, "q"); return; }
                if (h.aprsfi(q, e)) ok(out, c); else err(out, c, e.c_str());
                return;
            }
            if (c == "att") {                                   // actitud: {"c":"att","r":escora,"p":cabeceo,"y":giro} o {"c":"att","zero":true}
                AttitudeRotor* a = h.attitude();
                if (!a) { err(out, c, "no attitude"); return; }
                if (in["zero"].is<bool>() && in["zero"].as<bool>()) {
                    double zr, zp, zy; a->tare(zr, zp, zy);     // la actitud actual pasa a ser el cero del montaje
                    h.saveAttZero(zr, zp, zy);
                    ok(out, c); return;
                }
                if (!in["r"].is<double>() && !in["p"].is<double>() && !in["y"].is<double>()) { err(out, c, "r"); return; }
                a->setAttitude(in["r"] | 0.0, in["p"] | 0.0, in["y"] | 0.0, h.nowMs());
                ok(out, c);
                return;
            }
            if (c == "gyro") {                                  // {"c":"gyro","zero":true}: la antena esta donde dice el rotor
                std::string e;
                if (!(in["zero"] | false)) { err(out, c, "zero"); return; }
                if (h.gyroZero(e)) ok(out, c); else err(out, c, e.c_str());
                return;
            }
            if (c == "reboot") { ok(out, c); h.reboot(); return; }
            if (c == "fw") {                                    // {"c":"fw","op":"check"|"install"} o {"c":"fw"} = estado
                JsonDocument a;
                JsonObject o = a.to<JsonObject>();
                o["e"] = "fw";
                if (!h.fw(in["op"] | "", o)) { err(out, c, o["why"] | "no fw"); return; }
                out.push_back(dump(a));
                return;
            }
            if (c == "lcd") {                                   // {"c":"lcd","bright":60,"dimS":300,"mode":0}: pantalla, sin reiniciar
                const int b = in["bright"] | -1, d = in["dimS"] | -1, m = in["mode"] | -1;
                if ((b != -1 && (b < 10 || b > 100)) || d < -1 || d > 86400 || m < -1 || m > 2) { err(out, c, "bright 10-100 / dimS / mode 0-2"); return; }
                if (h.lcdSet(b, d, m)) ok(out, c); else err(out, c, "no lcd");
                return;
            }
            err(out, c, "unknown");
        }

        static std::string posEvent(ApiHost& h) {
            Rotor& r = h.rotor();
            double az, el;
            r.getPos(az, el);
            JsonDocument d;
            d["e"] = "pos";
            d["az"] = round1(az);
            if (r.hasEl()) d["el"] = round1(el);
            const uint32_t st = r.status();
            d["st"] = st;
            d["mv"] = (st & ST_MOVING) != 0;
            h.posExtra(d.as<JsonObject>());
            windInfo(h, d);
            skyInfo(h, d);
            attInfo(h, d);
            if (SignalSweep* sw = h.sweeper(); sw && (sw->running() || sw->done())) {
                // barrido: "sweep":{"run","i","n","az","best","db","peak"}; auto-pico como la Pi: "peak":{"running","n","done","daz","del"}
                if (sw->peak()) {
                    JsonObject p = d["peak"].to<JsonObject>();
                    p["running"] = sw->running(); p["n"] = sw->index() + (sw->done() ? 1 : 0); p["done"] = sw->done();
                    if (sw->done()) {
                        const auto& pts = sw->points();
                        const double c = (pts.front().az + pts.back().az) / 2;
                        if (!std::isnan(sw->bestAz())) { p["daz"] = round1(sw->bestAz() - c); p["del"] = 0; }
                        else p["err"] = "sin S-meter";
                    }
                } else sweepJson(sw, d["sweep"].to<JsonObject>(), false);
            }
            return dump(d);
        }

        static void sweepJson(SignalSweep* sw, JsonObject o, bool points) {
            o["run"] = sw->running();
            o["i"] = sw->index();
            o["n"] = sw->count();
            if (sw->running()) o["az"] = round1(sw->target());
            if (sw->done() && !std::isnan(sw->bestAz())) { o["best"] = round1(sw->bestAz()); o["db"] = round1(sw->bestDb()); }
            if (!points) return;
            JsonArray a = o["pts"].to<JsonArray>();
            for (const SignalSweep::Pt& p : sw->points()) {
                JsonArray x = a.add<JsonArray>();
                x.add(round1(p.az));
                if (std::isnan(p.db)) x.add(nullptr); else x.add(round1(p.db));
            }
        }

        // "att":{"on":proteccion activa,"r":escora,"p":cabeceo,"y":giro del mastil,"age":s,"old":dato viejo}; sin dato ni activa, nada
        static void attInfo(ApiHost& h, JsonDocument& d) {
            AttitudeRotor* a = h.attitude();
            if (!a || (!a->enabled && !a->have())) return;
            JsonObject o = d["att"].to<JsonObject>();
            o["on"] = a->enabled;
            if (!a->have()) return;
            const uint32_t now = h.nowMs();
            o["r"] = round1(a->roll());
            o["p"] = round1(a->pitch());
            o["y"] = round1(a->yaw());
            o["age"] = a->ageS(now);
            if (a->stale(now)) o["old"] = true;
        }

        // "wind":{"ws","wg","wd","pk","age","src","lk":aparcado,"hold":s hasta poder liberar,"on":proteccion activa,"park":m/s} (+ "awa" / "aws" de la red)
        static void windInfo(ApiHost& h, JsonDocument& d) {
            WindGuard* g = h.wind();
            if (!g || (!g->have() && !g->cfg.on)) return;
            JsonObject w = d["wind"].is<JsonObject>() ? d["wind"].as<JsonObject>() : d["wind"].to<JsonObject>();   // posExtra puede traer awa / aws / wd
            w["on"] = g->cfg.on;
            w["park"] = g->cfg.parkMs;
            w["lk"] = g->locked();
            if (!g->have()) return;
            const uint32_t now = h.nowMs();
            w["ws"] = round1(g->wind());
            if (g->gust() >= 0) w["wg"] = round1(g->gust());
            if (g->dir() >= 0) w["wd"] = g->dir();
            w["pk"] = round1(g->peak());
            w["bf"] = plotter::beaufort(g->wind() / 0.514444);  // fuerza Beaufort con el viento medio (m/s -> nudos)
            w["age"] = g->ageS(now);
            if (g->src()[0]) w["src"] = g->src();
            if (g->local) w["local"] = true;
            if (g->locked()) w["hold"] = g->holdLeftS(now);
        }

        // "trk":{"t":"sun"|"moon","az","el":posicion del astro,"below":bajo lowEl (esperando)}; sin seguir, nada
        static void skyInfo(ApiHost& h, JsonDocument& d) {
            SkyRotor* s = h.sky();
            if (!s || !s->tracking()) return;
            JsonObject t = d["trk"].to<JsonObject>();
            t["t"] = skyName(s->target());
            t["az"] = round1(s->az());
            t["el"] = round1(s->el());
            t["below"] = s->below();
            if (s->target() >= SKY_IBP && s->ext) s->ext->info(t);
        }

        // Estado de la emisora: {"e":"cat","l":enlace,"f":Hz,"m":modo,"tf":Hz,"sp":split,"v":"A","ptt":..,"sm":0-15,"tn":CTCSS Hz,"pa":ptt permitido,
        //   "tr":{"en":seguir,"on":con datos,"n":nombre,"dop":Hz}}
        static std::string catEvent(ApiHost& h) {
            Rig* g = h.rig();
            if (!g) return "";
            const CatState& s = g->state();
            JsonDocument d;
            d["e"] = "cat";
            d["rig"] = g->info();
            d["l"] = s.link;
            putHz(d["f"], s.freq);
            d["m"] = s.mode;
            if (s.txFreq) putHz(d["tf"], s.txFreq);
            d["sp"] = s.split;
            d["v"] = std::string(1, s.vfo);
            d["ptt"] = s.ptt;
            d["sm"] = s.smeter;
            if (!std::isnan(s.level)) d["lv"] = round1(s.level);
            if (s.bw > 0) d["bw"] = s.bw;
            if (s.tone > 0) d["tn"] = s.tone / 10.0;
            { const int b = bandOf(s.freq); if (b >= 0) d["band"] = BANDS[b].name; }
            { const int b = Ibp::bandOf(s.freq); if (b >= 0) d["ibp"] = Ibp::BEACONS[Ibp::onAir(b, (int64_t)time(nullptr))].call; }
            d["pa"] = h.catPttAllowed();
            if (const RigExt* x = g->ext()) {                   // mandos de la emisora (potencia, AGC, NB, RIT...)
                JsonObject o = d["x"].to<JsonObject>();
                JsonArray lv = o["lv"].to<JsonArray>();        // [["RFPOWER",0.5],...] (pares: sin claves que se busquen)
                for (const auto& kv : x->lv) { JsonArray p = lv.add<JsonArray>(); p.add(kv.first); p.add(round(kv.second * 1000) / 1000); }
                JsonArray fn = o["fn"].to<JsonArray>();
                for (const auto& kv : x->fn) { JsonArray p = fn.add<JsonArray>(); p.add(kv.first); p.add(kv.second); }
                JsonArray st = o["set"].to<JsonArray>();
                for (const auto& n : x->setLv) st.add(n);
                for (const auto& n : x->setFn) st.add("fn:" + n);
                if (x->hasRit) { o["rit"] = x->rit; st.add("RIT"); }
                if (x->hasXit) { o["xit"] = x->xit; st.add("XIT"); }
                if (x->hasRptr) { o["rs"] = x->rs; if (x->hasRo) o["ro"] = x->ro; st.add("RPTR"); }
            }
            if (CatTracker* t = h.catTracker()) {
                JsonObject tr = d["tr"].to<JsonObject>();
                tr["en"] = t->enabled; tr["on"] = t->active; tr["n"] = t->name; tr["dop"] = t->doppler;
            }
            return dump(d);
        }

        static void info(ApiHost& h, std::vector<std::string>& out) {
            JsonDocument d;
            d["e"] = "info";
            d["api"] = API_VERSION;
            Rotor& r = h.rotor();
            JsonObject lim = d["lim"].to<JsonObject>();
            lim["minAz"] = r.minAz(); lim["maxAz"] = r.maxAz();
            lim["minEl"] = r.minEl(); lim["maxEl"] = r.maxEl();
            d["hasEl"] = r.hasEl();
            d["pin"] = h.pin() && h.pin()[0];
            h.info(d.as<JsonObject>());
            d["cat"] = h.rig() != nullptr;
            d["wind"] = h.wind() != nullptr;
            d["sky"] = h.sky() != nullptr;
            out.push_back(dump(d));
        }

        // Hz como entero (hasta 4,29 GHz cabe en 32 bits en todas las placas)
        template <typename V> static void putHz(V v, uint64_t hz) { if (hz <= 0xFFFFFFFFull) v.set((uint32_t)hz); else v.set((double)hz); }

        static double round1(double v) { return round(v * 10.0) / 10.0; }

        static std::string dump(const JsonDocument& d) { std::string s; serializeJson(d, s); return s; }
        // Evento con la lista: {"e":"objlist","k":"ais","pos":true,"rows":[[id, nombre, lat, lon, alt, s, km, az, el, simbolo, origen]...]}
        static std::string objList(ApiHost& h, int k, const ObjTable& tb, const char* note = nullptr) {
            JsonDocument d;
            JsonObject o = d.to<JsonObject>();
            o["e"] = "objlist"; o["k"] = skyName(k);
            double la = NAN, lo = NAN, al = 0;
            const bool hp = h.stationPos(la, lo, al);
            o["pos"] = hp;
            if (note) o["note"] = note;
            JsonArray rows = o["rows"].to<JsonArray>();
            tb.list(rows, la, lo, isnan(al) ? 0 : al, hp, h.unixNow());
            return dump(d);
        }

    private:
        std::string cfgIn_;
        int         cfgNext_ = 0;

        static void ok(std::vector<std::string>& out, const std::string& c) {
            JsonDocument d; d["e"] = "ok"; d["c"] = c; out.push_back(dump(d));
        }
        static void err(std::vector<std::string>& out, const std::string& c, const char* m) {
            JsonDocument d; d["e"] = "err"; if (!c.empty()) d["c"] = c; d["m"] = m; out.push_back(dump(d));
        }
    };

}
