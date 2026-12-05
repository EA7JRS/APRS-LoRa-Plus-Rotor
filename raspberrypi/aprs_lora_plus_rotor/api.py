# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Protocolo de control JSON por lineas (docs/CONTROL_PROTOCOL.md), el mismo que rc_api.h del firmware."""

from __future__ import annotations

import json
import time

from . import geo, rigtools, sky
from .protocols import ST_BUSY, ST_MOVING, parse_move_dir

API_VERSION = 1
CFG_CHUNK = 180


def dumps(d: dict) -> str:
    return json.dumps(d, separators=(",", ":"), ensure_ascii=False)


def _num(v):
    return float(v) if isinstance(v, (int, float)) and not isinstance(v, bool) else None


class ApiHost:
    """Lo implementa el demonio (main.Daemon)."""

    rotor = None
    cat = None          # cat.Cat o None
    wind = None         # wind.WindGuard o None
    sky = None          # sky.SkyRotor o None

    def sky_start(self, target: int) -> str: return "no sky"
    def set_peer(self, lat: float, lon: float, alt: float = 0.0) -> str: return "no sky"   # P2P: otra estacion
    def set_radec(self, d: dict) -> str: return "no sky"                          # RADEC: punto del cielo (ra/dec o l/b)
    def set_attitude(self, roll: float, pitch: float, yaw: float = 0.0) -> str: return "no attitude"  # IMU: escora / cabeceo / giro
    def att_zero(self) -> str: return "no attitude"
    def gyro_zero(self) -> str: return "no gyro"
    def hab_call(self, call: str) -> str: return "no hab"                     # track hab: indicativo del globo ('' = el detectado)
    def hab_fix(self, call: str, lat: float, lon: float, alt, t, src: str) -> str: return "no hab"   # posicion desde la app
    def mover_call(self, t: int, oid: str) -> str: return "no target"           # track aprs / ais / adsb con id
    def obj_put(self, t: int, d: dict) -> str: return "k"                       # orden obj: posicion desde la app
    def obj_list(self, t: int) -> dict | None: return None                     # orden objlist: {"pos":bool,"rows":[...]}
    def aprsfi(self, q: str) -> str: return "no aprs.fi"

    def info(self) -> dict: return {}
    def pos_extra(self) -> dict: return {}
    def config_json(self) -> str: return "{}"
    def apply_config(self, text: str) -> str: return "not supported"
    def raw(self) -> dict: return {}
    def here(self, axis: str, deg: float) -> str: return "only direct drive"     # Corregir desfase
    def home(self) -> str: return "no home switch"                               # buscar los finales de carrera
    def list_antennas(self) -> list: return []                                   # selector de antenas (motores paso a paso)
    def select_antenna(self, name: str) -> str: return "not supported"
    def sg_read(self) -> dict: return {}                                         # StallGuard (SG_RESULT) de los ejes con TMC2209
    def cal_mark(self, axis: str) -> str: return "only direct drive"             # calibracion de ganancia: marcar punto A
    def cal_gain(self, axis: str, deg: float) -> dict | None: return None        # calcular 'gear' real con los grados A->B
    def apply_gain(self, axis: str, gear: float) -> str: return "not supported"  # guardar la 'gear' calculada y reiniciar
    def point_inmarsat(self, lon, fix: bool) -> tuple[str, dict]: return "not supported", {}   # apuntar / fijar cero con Inmarsat
    def point_add(self, d: dict) -> tuple[str, dict]: return "not supported", {}    # modelo de apuntado: anadir una referencia
    def point_fit(self) -> tuple[str, dict]: return "not supported", {}             # ajustar el modelo a las referencias
    def point_clear(self) -> dict: return {}                                        # borrar las referencias
    def point_enable(self, on: bool): pass                                          # activar / desactivar el modelo
    def point_info(self) -> dict: return {}                                         # estado del modelo de apuntado
    def peak_start(self, span=None, step=None) -> str: return "not supported"       # auto-pico (SDR o S-meter del CAT): arrancar
    def rig_memory(self): return None                                               # rigtools.RigMemory (con CAT)
    def save_rig_memory(self): pass                                                 # guarda bandas y memorias en la configuración
    def sweep_start(self, frm: float, to: float, step: float, el) -> str: return "no cat"   # barrido de señal con el S-meter
    def sweep_stop(self): pass
    def sweep_info(self) -> dict | None: return None                               # último barrido con sus puntos
    def peak_stop(self): pass                                                       # auto-pico: parar
    def drift_start(self) -> str: return "not supported"                            # barrido por deriva (H1): arrancar
    def drift_stop(self): pass                                                       # barrido por deriva: parar
    def list_sats(self, group=None, active: bool = False) -> list: return []     # satelites del TLE con su proximo paso
    def sat_info(self) -> dict: return {}
    def select_sat(self, key: str) -> str: return "no sky"
    def update_tle(self) -> str: return "no sky"
    # Objetivo seguido desde la app (estacion APRS, baliza CW, puntería del tracker): la app manda el nombre en el `pos`.
    def aim_follow(self, name: str, az: float, el): pass
    def aim_clear(self): pass
    def aim_target(self) -> dict | None: return None
    def clear_fault(self): pass
    def reboot(self): pass
    def update_state(self, start: bool = False, settings: dict | None = None) -> dict: return {"e": "upd", "st": "done", "err": "not supported"}   # buscar actualizacion
    def self_update(self) -> str: return "not supported"             # actualizar desde git y reinstalar (Raspberry Pi); "" = lanzado
    def pin(self) -> str: return ""


def pos_event(h: ApiHost) -> str:
    r = h.rotor
    az, el = r.get_pos()
    st = r.status()
    d = {"e": "pos", "az": round(az, 2)}
    if r.has_el:
        d["el"] = round(el, 2)
    if r.has_x:
        xd = r.get_axis("x")
        if xd is not None:
            d["x"] = round(xd, 1)
    d["st"] = st
    d["mv"] = bool(st & ST_MOVING)
    d.update(h.pos_extra())
    if h.wind is not None:
        w = h.wind.info()
        if w:
            d.setdefault("wind", {}).update(w)              # pos_extra puede traer awa / aws / wd de la red
    if h.sky is not None:
        t = h.sky.info_event()
        if t:
            d["trk"] = t
    if "trk" not in d:                                   # objetivo seguido desde la app (sin seguimiento del cielo activo)
        a = h.aim_target()
        if a:
            d["trk"] = a
    return dumps(d)


class ApiSession:
    def __init__(self):
        self.authed = False
        self.sub_ms = 0
        self._cfg_in = ""
        self._cfg_next = 0
        self._last_evt = 0.0
        self._was_moving = False
        self._last_cat = 0.0

    def handle(self, line: str, h: ApiHost) -> list[str]:
        out: list[str] = []
        ok = lambda c, **k: out.append(dumps({"e": "ok", "c": c, **k}))  # noqa: E731
        err = lambda c, m: out.append(dumps({"e": "err", **({"c": c} if c else {}), "m": m}))  # noqa: E731
        try:
            d = json.loads(line)
            c = d["c"]
            if not isinstance(c, str):
                raise ValueError
        except (ValueError, KeyError, TypeError):
            err("", "bad json")
            return out
        need_pin = bool(h.pin())
        if c == "auth":
            if not need_pin or d.get("pin") == h.pin():
                self.authed = True
                ok(c)
            else:
                self.authed = False
                err(c, "bad pin")
            return out
        if c == "info":
            r = h.rotor
            i = {"e": "info", "api": API_VERSION,
                 "lim": {"minAz": r.min_az, "maxAz": r.max_az, "minEl": r.min_el, "maxEl": r.max_el,
                         "minX": r.min_x, "maxX": r.max_x},
                 "hasEl": r.has_el, "hasX": r.has_x, "pin": need_pin}
            i.update(h.info())
            i["cat"] = bool(h.cat and h.cat.rig)
            i["wind"] = h.wind is not None
            i["sky"] = h.sky is not None
            out.append(dumps(i))
            return out
        if c == "get":
            out.append(pos_event(h))
            return out
        if c == "raw":
            out.append(dumps({"e": "raw", **h.raw()}))
            return out
        if c == "antennas":
            out.append(dumps({"e": "antennas", "list": h.list_antennas()}))
            return out
        if c == "sg":                                       # StallGuard de los ejes con TMC2209 (para afinar sgthrs)
            out.append(dumps({"e": "sg", **h.sg_read()}))
            return out
        if c == "pointinfo":                                # estado del modelo de apuntado (solo lectura)
            out.append(dumps({"e": "point", **h.point_info()}))
            return out
        if c == "sats":                                     # lista de satelites (nombre, az/el, proximo paso); grp = categoria, act = solo activos
            grp = d.get("grp") or None
            out.append(dumps({"e": "sats", "list": h.list_sats(grp, bool(d.get("act"))), **h.sat_info()}))
            return out
        if c == "sub":
            ms = int(d.get("ms", 1000))
            self.sub_ms = 0 if ms == 0 else max(ms, 200)
            ok(c)
            return out
        if c == "cat":
            if h.cat and h.cat.rig:
                out.append(dumps(h.cat.event()))
            else:
                err(c, "no cat")
            return out
        if need_pin and not self.authed:
            err(c, "auth required")
            return out
        r = h.rotor
        if c == "pos":
            az = d.get("az")
            if not isinstance(az, (int, float)) or isinstance(az, bool):
                err(c, "az")
                return out
            el = d.get("el")
            tel = None
            if isinstance(el, (int, float)) and not isinstance(el, bool) and r.has_el:
                tel = min(max(float(el), r.min_el), r.max_el)
                good = r.set_pos(float(az), tel)
            else:
                good = r.set_az(float(az))
            if good:                                     # nombre del objetivo seguido desde la app, para la WebUI y la pantalla
                nm = d.get("name")
                if isinstance(nm, str) and nm.strip():
                    h.aim_follow(nm.strip()[:24], float(az) % 360.0, tel)
                else:
                    h.aim_clear()                        # un "ir" suelto (sin nombre) no es un seguimiento
            ok(c) if good else err(c, "rejected")
        elif c == "stop":
            r.stop()
            h.aim_clear()
            ok(c)
        elif c == "park":
            h.aim_clear()
            ok(c) if r.park() else err(c, "rejected")
        elif c == "clear":
            h.clear_fault()
            ok(c)
        elif c == "move":
            dr = parse_move_dir(d.get("d", ""))
            if not dr:
                err(c, "d")
            elif r.move(dr, int(d.get("s", 0))):
                h.aim_clear()
                ok(c)
            else:
                err(c, "rejected")
        elif c == "axis":                                   # eje auxiliar (x = inclinacion / cross-level)
            deg = _num(d.get("deg"))
            if deg is None:
                err(c, "deg")
            elif r.set_axis(str(d.get("axis", "x")), float(deg)):
                ok(c)
            else:
                err(c, "rejected")
        elif c == "antenna":                                # selector: cargar el perfil de una antena y reiniciar
            e = h.select_antenna(str(d.get("name", "")))
            ok(c) if not e else err(c, e)
        elif c == "here":
            deg = _num(d.get("deg"))
            e = "deg" if deg is None else h.here(str(d.get("axis", "az")), deg)
            ok(c) if not e else err(c, e)
        elif c == "home":
            e = h.home()
            ok(c) if not e else err(c, e)
        elif c == "cal":
            err(c, "only direct drive")
        elif c == "calstep":                            # calibracion de ganancia de los motores paso a paso (dos puntos)
            axis = str(d.get("axis", "az"))
            if d.get("mark"):
                e = h.cal_mark(axis)
                ok(c) if not e else err(c, e)
            else:
                deg = _num(d.get("deg"))
                if deg is None:
                    err(c, "deg")
                    return out
                res = h.cal_gain(axis, float(deg))
                if res is None:
                    err(c, "mark first")
                    return out
                e = h.apply_gain(axis, res["gear"]) if d.get("apply") else ""
                ok(c, gear=res["gear"], spd=res["spd"], steps=res["steps"]) if not e else err(c, e)
        elif c == "cfgget":
            cfg = h.config_json()
            n = max(1, (len(cfg) + CFG_CHUNK - 1) // CFG_CHUNK)
            for i in range(n):
                out.append(dumps({"e": "cfg", "i": i, "n": n, "d": cfg[i * CFG_CHUNK:(i + 1) * CFG_CHUNK]}))
        elif c == "cfgset":
            i, n, data = d.get("i", -1), d.get("n", 0), d.get("d", "")
            if not isinstance(i, int) or not isinstance(n, int) or i < 0 or n <= 0 or n > 200 or i >= n:
                err(c, "i/n")
                return out
            if i == 0:
                self._cfg_in, self._cfg_next = "", 0
            if i != self._cfg_next:
                self._cfg_in, self._cfg_next = "", 0
                err(c, "order")
                return out
            self._cfg_in += str(data)
            self._cfg_next += 1
            if len(self._cfg_in) > 16384:
                self._cfg_in, self._cfg_next = "", 0
                err(c, "too big")
                return out
            if i + 1 < n:
                out.append(dumps({"e": "ok", "c": c, "i": i}))
                return out
            e = h.apply_config(self._cfg_in)
            self._cfg_in, self._cfg_next = "", 0
            if e:
                err(c, e)
            else:
                out.append(dumps({"e": "ok", "c": c, "i": i, "done": True}))
        elif c == "catset":
            self._catset(d, h, ok, err)
        elif c == "mem":                                # memorias: {"op":"save","i":n,"n":nombre} / "go" / "del"; sin op, la lista
            m = h.rig_memory()
            if not (h.cat and h.cat.rig) or m is None:
                err(c, "no cat")
                return out
            op, idx, g = d.get("op", ""), d.get("i", -1), h.cat.rig
            idx = idx if isinstance(idx, int) and not isinstance(idx, bool) else -1
            if op == "save":
                good = m.save(idx, str(d.get("n", "")), g.st)
            elif op == "go":
                good = m.recall(idx, g)
            elif op == "del":
                good = m.remove(idx)
            elif op:
                err(c, "op")
                return out
            else:
                good = True
            if not good:
                err(c, "full" if op == "save" and len(m.mem) >= m.MAX else "i")
                return out
            if m.dirty:
                h.save_rig_memory()
            out.append(dumps(m.event(g.st)))
        elif c == "dec":                                # descodificador de CW / RTTY / PSK sobre el sonido del equipo
            dec = getattr(h.cat, "decoder", None) if h.cat else None
            if dec is None:
                err(c, "no audio")
                return out
            num = lambda v: isinstance(v, (int, float)) and not isinstance(v, bool)  # noqa: E731
            if "mode" in d and not dec.set_mode(str(d["mode"]), float(d["hz"]) if num(d.get("hz")) else None):
                err(c, "mode")
                return out
            if "mode" not in d and "hz" in d and not (num(d["hz"]) and dec.set_hz(float(d["hz"]))):
                err(c, "hz")
                return out
            if "rev" in d and not dec.set_reverse(bool(d["rev"])):
                err(c, "rev")
                return out
            if d.get("clear"):
                dec.clear()
            if isinstance(d.get("on"), bool):
                dec.set_on(d["on"])
            since, ws = d.get("since", -1), d.get("ws", -1)
            out.append(dumps(dec.event(since if isinstance(since, int) and not isinstance(since, bool) else -1,
                                       ws if isinstance(ws, int) and not isinstance(ws, bool) else -1)))
        elif c == "bcn":                                # balizas: FT8, FT4, WSPR, FST4W y las de CW, sobre el sonido del equipo
            bc = getattr(h.cat, "beacons", None) if h.cat else None
            if bc is None:
                err(c, "no audio")
                return out
            if "mode" in d and not bc.set_mode(str(d["mode"])):
                err(c, "mode")
                return out
            if d.get("clear"):
                bc.clear()
            if isinstance(d.get("on"), bool):
                bc.set_on(d["on"])
            since = d.get("since", 0)
            out.append(dumps(bc.event(since if isinstance(since, int) and not isinstance(since, bool) else 0)))
        elif c == "riglist":                            # emisoras del Hamlib de este equipo y puertos serie, para elegir en la WebUI
            from . import cat as _cat
            cfg = getattr(h, "cfg", None)
            exe = ""
            try:
                exe = str((cfg.data.get("cat") or {}).get("rigctld") or "") if cfg else ""
            except AttributeError:
                pass
            out.append(dumps({"e": "riglist", "rigs": _cat.hamlib_rigs(exe), "ports": _cat.serial_ports()}))
        elif c == "sweep":                              # barrido de señal: {"on":true,"from","to","step","el"} / {"on":false} / {} = resultado
            if not (h.cat and h.cat.rig):
                err(c, "no cat")
                return out
            if d.get("on") is False:
                h.sweep_stop()
                ok(c)
            elif d.get("on") is True:
                e = h.sweep_start(_num(d.get("from")) or 0.0, _num(d.get("to")) if _num(d.get("to")) is not None else 355.0,
                                  _num(d.get("step")) or 5.0, _num(d.get("el")))
                ok(c) if not e else err(c, e)
            else:
                out.append(dumps({"e": "sweep", **(h.sweep_info() or {"run": False, "i": 0, "n": 0, "pts": []})}))
        elif c == "cattrack":
            if not (h.cat and h.cat.rig):
                err(c, "no cat")
                return out
            t = h.cat.tracker
            if isinstance(d.get("on"), bool):
                t.enabled = d["on"]
                t.reset()
            if _num(d.get("dl")) or _num(d.get("ul")):
                t.update(str(d.get("name", "")), round(_num(d.get("dl")) or 0), round(_num(d.get("ul")) or 0),
                         _num(d.get("rr")) or 0.0)
            ok(c)
        elif c == "wx":
            g = h.wind
            ws, wg = _num(d.get("ws")), _num(d.get("wg"))
            if g is None:
                err(c, "no wind")
            elif getattr(g, "local", False):
                ok(c)                                   # manda el viento medido (red local)
            elif ws is None and wg is None:
                err(c, "ws")
            elif (ws or 0) < 0 or (ws or 0) > 150 or (wg or 0) > 150:
                err(c, "range")
            else:
                wd = d.get("wd", -1)
                age = d.get("age", 0)
                age = int(min(max(age, 0), 86400)) if isinstance(age, (int, float)) else 0
                src = d.get("src", "")
                if g.update(ws or 0.0, wg if wg is not None else -1.0, int(wd) if isinstance(wd, (int, float)) else -1,
                            age, src if isinstance(src, str) else ""):
                    r.stop()
                    r.park()
                ok(c)
        elif c == "track":                              # {"c":"track","t":"sun"|"moon"|"p2p"|"sat"|"off"[,"id":"ISS"]}
            t = sky.parse(d.get("t"))
            if t < 0:
                err(c, "t")
            elif t == sky.SAT and d.get("id") and (e := h.select_sat(str(d["id"]))):
                err(c, e)                                   # satelite desconocido
            elif t == sky.RADEC and (e := h.set_radec(d)):
                err(c, e)                                   # punto del cielo mal dado
            elif t == sky.IBP and not (h.cat and h.cat.rig):
                err(c, "no cat")
            elif t == sky.HAB and (e := h.hab_call(str(d.get("id", "") or d.get("call", "") or ""))):
                err(c, e)
            elif t in (sky.APRS, sky.AIS, sky.ADSB) and (e := h.mover_call(t, str(d.get("id", "") or d.get("call", "") or ""))):
                err(c, e)
            else:
                if t == sky.IBP and h.sky is not None:
                    h.sky.ibp_lp = bool(d.get("lp"))
                e = h.sky_start(t)
                if t == sky.OFF and h.sky is not None:
                    h.sky.client_t = time.monotonic()      # el automatico de globos espera
                ok(c) if not e else err(c, e)
        elif c == "tle":                                # descargar/actualizar el TLE (en segundo plano)
            e = h.update_tle()
            ok(c) if not e else err(c, e)
        elif c == "att":                                # actitud de la base (IMU / giroscopo): r escora, p cabeceo, y giro; zero = tara
            if d.get("zero"):
                e = h.att_zero()
            else:
                e = h.set_attitude(float(_num(d.get("r")) or 0.0), float(_num(d.get("p")) or 0.0), float(_num(d.get("y")) or 0.0))
            ok(c) if not e else err(c, e)
        elif c == "hab":                                # posicion del globo desde la app: {"call","lat","lon","alt" m,"t" unix}
            lat, lon = _num(d.get("lat")), _num(d.get("lon"))
            if lat is None or lon is None:
                err(c, "lat/lon")
            else:
                e = h.hab_fix(str(d.get("call", "") or ""), lat, lon, _num(d.get("alt")), _num(d.get("t")), str(d.get("src", "app")))
                ok(c) if not e else err(c, e)
        elif c == "obj":                                # posicion desde la app: {"k":"aprs"|"ais"|"adsb","id","lat","lon","alt","name","sym","t"}
            t = sky.parse(d.get("k"))
            if t not in (sky.APRS, sky.AIS, sky.ADSB):
                err(c, "k")
            elif _num(d.get("lat")) is None or _num(d.get("lon")) is None:
                err(c, "lat/lon")
            else:
                e = h.obj_put(t, d)
                ok(c) if not e else err(c, e)
        elif c == "objlist":                            # {"k":"aprs"|"ais"|"adsb"}: lo oido, por distancia
            t = sky.parse(d.get("k"))
            r = h.obj_list(t) if t in (sky.APRS, sky.AIS, sky.ADSB) else None
            if r is None:
                err(c, "k")
            else:
                out.append(dumps({"e": "objlist", "k": sky.NAMES[t], **r}))
        elif c == "aprsfi":                             # {"q":"EA7JRS-9,EB1ABC"}: el resultado entra en objlist aprs
            q = str(d.get("q", "") or "")
            if not q:
                err(c, "q")
            else:
                e = h.aprsfi(q)
                ok(c) if not e else err(c, e)
        elif c == "gyro":                               # {"c":"gyro","zero":true}: cero de la cabeza (gyro.py)
            if not d.get("zero"):
                err(c, "zero")
            else:
                e = h.gyro_zero()
                ok(c) if not e else err(c, e)
        elif c == "peer":                               # P2P: posicion de la otra estacion {lat,lon,alt} o {loc}
            if d.get("loc"):
                ll = geo.locator_to_latlon(str(d["loc"]))
                lat, lon = ll if ll else (None, None)
            else:
                lat, lon = _num(d.get("lat")), _num(d.get("lon"))
            if lat is None or lon is None:
                err(c, "lat/lon or loc")
            else:
                e = h.set_peer(float(lat), float(lon), float(_num(d.get("alt")) or 0.0))
                ok(c) if not e else err(c, e)
        elif c == "inmarsat":                           # calibracion: apuntar / fijar el cero con un satelite Inmarsat
            e, dd = h.point_inmarsat(_num(d.get("lon")), bool(d.get("fix")))
            ok(c, **dd) if not e else out.append(dumps({"e": "err", "c": c, "m": e, **dd}))
        elif c == "pointadd":                           # modelo de apuntado: anadir una referencia (az/el o target sun/moon/inmarsat)
            e, dd = h.point_add(d)
            ok(c, **dd) if not e else err(c, e)
        elif c == "pointfit":                           # ajustar el modelo a las referencias y activarlo
            e, dd = h.point_fit()
            ok(c, **dd) if not e else err(c, e)
        elif c == "pointclear":
            ok(c, **h.point_clear())
        elif c == "pointset":                           # activar / desactivar el modelo
            h.point_enable(bool(d.get("on")))
            ok(c)
        elif c == "peak":                               # auto-pico con el SDR: {"on":true} arranca, {"on":false} para
            if d.get("on") is False:
                h.peak_stop()
                ok(c)
            else:
                kw = {k: _num(d.get(k)) for k in ("span", "step") if _num(d.get(k)) is not None}
                e = h.peak_start(**kw)
                ok(c) if not e else err(c, e)
        elif c == "drift":                              # barrido por deriva (H1): {"on":true} arranca, {"on":false} para
            if d.get("on") is False:
                h.drift_stop()
                ok(c)
            else:
                e = h.drift_start()
                ok(c) if not e else err(c, e)
        elif c == "reboot":
            ok(c)
            h.reboot()
        elif c == "update":                             # actualizar el software desde git y reinstalar (solo Raspberry Pi)
            # check: mirar ahora si hay version nueva; get: lo ultimo que se supo; set: aviso, modo y franja horaria
            if d.get("check") or d.get("get") or isinstance(d.get("set"), dict):
                out.append(dumps(h.update_state(bool(d.get("check")), d.get("set") if isinstance(d.get("set"), dict) else None)))
                return out
            e = h.self_update()
            ok(c) if not e else err(c, e)
        else:
            err(c, "unknown")
        return out

    @staticmethod
    def _catset(d: dict, h: ApiHost, ok, err):
        c = "catset"
        if not (h.cat and h.cat.rig):
            err(c, "no cat")
            return
        g = h.cat.rig
        good = True
        f = _num(d.get("f"))
        if "f" in d:
            good &= f is not None and 0 < f < 1e11 and g.set_freq(round(f))
        if isinstance(d.get("m"), str):
            good &= g.set_mode(d["m"])
        f = _num(d.get("txf"))
        if "txf" in d:
            good &= f is not None and 0 < f < 1e11 and g.set_tx_freq(round(f))
        if isinstance(d.get("split"), bool):
            good &= g.set_split(d["split"])
        bw = d.get("bw")
        if isinstance(bw, int) and not isinstance(bw, bool):
            good &= 100 <= bw <= 500000 and g.set_bandwidth(bw) is not False
        if isinstance(d.get("band"), str):              # banda de aficionado: lo último que hubo en ella
            m, b = h.rig_memory(), rigtools.band_by_name(d["band"])
            if m is None or b < 0:
                err(c, "band")
                return
            good &= m.goto_band(b, g)
            h.save_rig_memory()
        if "tone" in d:
            t = _num(d.get("tone"))
            good &= t is not None and 0 <= t <= 260 and g.set_tone(round(t * 10))
        if isinstance(d.get("vfo"), str):
            good &= g.toggle_vfo() if d["vfo"] == "swap" else g.set_vfo("B" if d["vfo"] == "B" else "A")
        # Mandos, uno por orden (como rc_api.h): lvl + v, fn + on, rit, xit, rs (+ ro)
        if isinstance(d.get("lvl"), str):
            v = _num(d.get("v"))
            good &= v is not None and g.set_level(d["lvl"], v)
        if isinstance(d.get("fn"), str):
            good &= isinstance(d.get("on"), bool) and g.set_func(d["fn"], d["on"])
        for k, fn in (("rit", g.set_rit), ("xit", g.set_xit)):
            if isinstance(d.get(k), int) and not isinstance(d.get(k), bool):
                good &= -99999 <= d[k] <= 99999 and fn(d[k])
        if isinstance(d.get("rs"), str):
            ro = _num(d.get("ro"))
            good &= g.set_rptr(d["rs"], int(ro) if ro is not None else -1)
        # Receptores SDR: toma de antena, paso de ganancia de RF y perfil de equipo (lo que el programa del receptor admita)
        if isinstance(d.get("ant"), str):
            good &= g.set_antenna(d["ant"])
        if isinstance(d.get("lna"), int) and not isinstance(d.get("lna"), bool):
            good &= g.set_rf_gain(d["lna"])
        if isinstance(d.get("prof"), str):
            good &= g.apply_profile(d["prof"])
        # Acciones de la emisora: telegrafía, mensajes, memorias propias, escaneo, encendido... (cat.ACT_*)
        if isinstance(d.get("act"), str):
            from .cat import ACT_TX
            if d["act"] in ACT_TX and not h.cat.ptt_allowed():
                err(c, "ptt not allowed")                   # hacen emitir: como el PTT, solo si cat.ptt lo permite
                return
            good &= g.action(d["act"], d.get("arg"))
        if isinstance(d.get("ptt"), bool):
            if d["ptt"] and not h.cat.ptt_allowed():
                err(c, "ptt not allowed")
                return
            good &= g.set_ptt(d["ptt"])
        ok(c) if good else err(c, "rejected")

    def tick(self, h: ApiHost) -> list[str]:
        if not self.sub_ms:
            return []
        now = time.monotonic()
        out = []
        if h.cat and h.cat.rig and now - self._last_cat >= max(1.0, self.sub_ms / 1000):   # estado de la emisora cada segundo
            self._last_cat = now
            out.append(dumps(h.cat.event()))
        moving = bool(h.rotor.status() & (ST_MOVING | ST_BUSY))
        every = self.sub_ms if moving else max(self.sub_ms, 5000)
        if moving != self._was_moving or (now - self._last_evt) * 1000 >= every:
            self._was_moving = moving
            self._last_evt = now
            out.append(pos_event(h))
        return out
