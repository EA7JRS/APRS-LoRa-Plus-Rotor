# Copyright (C) 2026 Manuel - EA7JRS
#
# This file is part of APRS LoRa+ Rotor.
#
# APRS LoRa+ Rotor is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# APRS LoRa+ Rotor is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with APRS LoRa+ Rotor. If not, see <https://www.gnu.org/licenses/>.
"""Demonio APRS LoRa+ Rotor para Raspberry Pi (Zero 2 W, 3B / 3B+, 4, 5):

    rotctld de Hamlib (127.0.0.1:4535, cualquier rotor de Hamlib)
        ^
    demonio ── rotctld publico (4533) · JSON por TCP (4534) · WebUI (8080) · BLE · SPP · puertos serie · APRS por KISS
"""

from __future__ import annotations

import argparse
import asyncio
import json
import logging
import os
import signal
import socket
import subprocess
import sys
import threading
import time

from . import __version__, antennas, astro, board, geo, sat, pointing, peak, drift, rigtools, sysd
from .api import ApiHost, ApiSession, pos_event  # noqa: F401
from .protocols import ST_BUSY, ST_MOVING
from .aprs import AprsConfig, AprsControl, LORA_HEADER, parse_position, status_line
from .bluez import Bluetooth
from .cat import Cat
from .config import DEFAULT_PATH, Config
from .hamlib import HamlibRotor, RotctldProcess
from .kiss import KissDecoder, ax25_to_tnc2, kiss_encode, tnc2_to_ax25
from .protocols import RotctlSession, make_server
from .serialport import SerialPort
from .web import WebServer
from .updater import Schedule, Updater
from .heading import HeadingRotor
from .attitude import AttitudeRotor
from .lan import Lan
from .wind import WindGuard, WindRotor
from .gyro import Gyro, HoldRotor
from .hab import HabTarget, MoveTarget, TrafficTarget, ObjTable, call_match, parse as aprs_parse, sbs_parse
from .sky import SkyRotor, P2P, SAT, RADEC, HAB, APRS, AIS, ADSB
from .traffic import Traffic
from .stepper import StepperRotor
from . import stepper
from .gnss import OwnGps

log = logging.getLogger("rotor")

# Ayudante que escribe install.sh con la ruta del repo y las opciones usadas: lo lanza el boton "Actualizar" de la WebUI.
UPDATE_SCRIPT = "/opt/aprs-lora-plus-rotor/update.sh"


class Daemon(ApiHost):
    def __init__(self, cfg: Config):
        self.cfg = cfg
        d = cfg.data
        self.wind = WindGuard(d["wind"])
        park = (float(d["park"]["az"]), float(d["park"]["el"]))
        if d["driver"] == "stepper":                       # motores paso a paso en la propia Pi (Waveshare Stepper Motor HAT)
            self.proc = None
            self.base = StepperRotor(d["stepper"], park)
        else:
            self.proc = RotctldProcess(d["hamlib"])
            self.base = HamlibRotor(d["hamlib"], park)
        self.gps = OwnGps(d["gps"])                        # GPS propio (Uputronics GPS/RTC HAT) por gpsd
        # modelo de apuntado (corrige el desalineado mecanico), por dentro de todo, lo mas cerca del rotor
        self.pmodel = pointing.PointingModel(d["pointing"])
        self.pbase = pointing.PointingRotor(self.base, self.pmodel, bool(d["pointing"]["on"]))
        # tracker / app / Hamlib -> sol / luna -> rumbo (barco o coche) -> viento -> apuntado -> rotctld de Hamlib o motores
        at = d["att"]
        self.hold = HoldRotor(WindRotor(self.pbase, self.wind))      # sujetar la antena con los giroscopios (gyro.py)
        self.att = AttitudeRotor(self.hold, bool(at["on"]), float(at["step"]), float(at["staleS"]),
                                 int(at["rollSign"]), int(at["pitchSign"]), int(at["yawSign"]),
                                 float(at["rollZero"]), float(at["pitchZero"]), float(at["yawZero"]),
                                 bool(at["level"]), int(at["xSign"]))
        self.heading = HeadingRotor(self.att, bool(d["lan"]["heading"]), float(d["lan"]["headStep"]))
        sk = d["sky"]
        self.sky = SkyRotor(self.heading, float(sk["step"]), float(sk["minEl"]), bool(sk["refraction"]),
                            curvature=bool(d["p2p"]["curv"]))
        self.sky.peer_src = d["p2p"]["src"]
        self.sky.hab = HabTarget(d["hab"])                 # globos por sus balizas APRS (hab.py)
        self.sky.movers = {APRS: MoveTarget("aprs", {"predictS": 120, "maxAgeS": 1800}),   # estacion APRS, barco y avion
                           AIS: TrafficTarget("ais", {"predictS": 120, "maxAgeS": 900}),
                           ADSB: TrafficTarget("adsb", {"predictS": 10, "maxAgeS": 60})}
        self.objs = {APRS: ObjTable(100, 3600), AIS: ObjTable(100, 1800), ADSB: ObjTable(100, 120)}   # listas para elegir
        self.traffic = Traffic(d, self.ais_fix, self.sbs_line,
                               lambda c, la, lo, al, t, sy: self.obj_put(APRS, {"id": c, "lat": la, "lon": lo, "alt": al,
                                                                                "t": t, "sym": sy, "src": "aprs.fi"}))
        self.satdb = sat.SatDb(d["sat"])                       # TLE amateur: lista y pasos de satelites
        self.sky.horizon_h = float(d["sat"]["horizonH"])
        if d["sat"]["name"]:
            s0 = self.satdb.get(d["sat"]["name"])
            if s0:
                self.sky.set_sat(s0)
        self._tle_task = None
        self.rotor = self.sky
        self.gyro = Gyro(d["gyro"], self.heading, self.hold, bool(d["lan"]["heading"]), bool(at["on"]))
        self.lan = Lan(d["lan"], d["aprs"], self.wind, self.heading)
        self.lan.gyro = self.gyro
        self.lan.on_park = lambda: (self.rotor.stop(), self.rotor.park())
        self.lan.on_line = lambda line: self.traffic.ais_line(line) if line.startswith("!") else None   # AIS de la red local
        self.lan.own_pos = self.gps.position
        a = d["aprs"]
        self.aprs = AprsControl(AprsConfig(a["call"].upper(), a["tocall"], a["path"], a["allow"], a["totp"], bool(a["reply"])))
        self.kiss_writer = None
        self.kiss_serial: SerialPort | None = None
        self.started = time.monotonic()
        self.stop_event = asyncio.Event()
        self._tasks: dict[str, asyncio.Task] = {}          # tareas vigiladas (referencia: que no las recoja el GC)
        self.task_errors: dict[str, dict] = {}             # el ultimo fallo de cada tarea, para Informacion
        self.healthy = True                                # False = no avisar al watchdog de systemd (que reinicie)
        self.bt: Bluetooth | None = None
        self.cat = Cat(d["cat"]) if d["cat"]["type"] != "none" else None
        if self.cat and self.cat.beacons is not None:
            self.cat.beacons.position = lambda: self.lan.position()   # distancia y rumbo a cada baliza
        self.rigmem = rigtools.RigMemory()                 # bandas y memorias de la emisora (cat.bands / cat.mem)
        self.rigmem.from_cfg(d["cat"])
        self.sweep = rigtools.SignalSweep()                # barrido de señal / auto-pico con el S-meter del CAT
        self.sky.ibp_rig = self.cat.rig if self.cat else None
        self._peak: dict = {}                              # estado del auto-pico con el SDR
        self._drift: dict = {}                             # estado del barrido por deriva
        self._aim: dict | None = None                      # objetivo seguido desde la app (nombre + az/el), para la WebUI

    # ---- ApiHost --------------------------------------------------------------------------------------------------------
    def info(self) -> dict:
        d = self.cfg.data
        return {"dev": "APRS LoRa+ Rotor", "ver": __version__, "board": "raspberrypi", "chip": board.model(),
                "family": board.family(board.model()),
                "name": d["name"], "drv": "stepper" if self.proc is None else f"hamlib {d['hamlib']['model']}",
                "call": d["aprs"]["call"],
                "caps": {"wifi": True, "ble": bool(d["bt"]["ble"]), "spp": bool(d["bt"]["spp"]),
                         "lora": bool(d["aprs"]["enabled"]), "cal": self.proc is None, "move": True, "cat": bool(self.cat),
                         "wind": True, "lan": True, "sky": True, "p2p": True, "sat": True, "att": True, "gps": bool(d["gps"]["on"]),
                         "gyro": bool(d["gyro"]["on"]), "gyroHw": True, "obj": True, "traffic": True, "aprsfi": True,
                         "update": os.path.exists(UPDATE_SCRIPT)},
                "ip": _ip(), "rotctld": d["net"]["rotctldPort"] if d["net"]["rotctld"] else 0,
                "up": int(time.monotonic() - self.started), "utc": int(time.time()),
                **({"hamlib": self.proc.last_error or "ok"} if self.proc else {}),
                **({"gps": self.gps.info()} if self.gps.info() else {}),
                **({"hat": stepper.hat_info(d["stepper"])} if self.proc is None else {}),
                "rigctld": d["cat"]["serverPort"] if self.cat and d["cat"]["server"] else 0,
                **({"rig": self.cat.proc.last_error or "ok"} if self.cat and self.cat.proc else {}),
                **({"lan": self.lan.info()} if self.lan.info() else {}),
                **({"gyro": self.gyro.info()} if self.gyro.info() else {}),
                **self._traffic_info(),
                **({"tasks": {k: dict(v) for k, v in self.task_errors.items()}} if self.task_errors else {})}

    def _traffic_info(self) -> dict:
        x: dict = {}
        self.traffic.info(x)
        return x

    def pos_extra(self) -> dict:
        r = self.rotor
        self.wind.tick()
        e = {"f": "OK" if r.link_ok else "NO LINK"}
        if isinstance(self.base, StepperRotor):            # motores: fallo del final de carrera o posicion sin fijar
            e["f"] = self.base.fault or ("OK" if self.base.known else "NOPOS")
        if e["f"] == "OK" and self.wind.locked:
            e["f"] = "WIND"
        if e["f"] == "OK" and self.hold.slip:
            e["f"] = "SLIP"                                # el viento gira la antena y el rotor no puede sujetarla
        g = self.gyro.event()
        if g:
            e["gyro"] = g
        if r.taz is not None:
            e["taz"] = round(r.taz, 2)
        if r.tel is not None and r.has_el:
            e["tel"] = round(r.tel, 2)
        if self.aprs.last_result:
            e["aprs"] = self.aprs.last_result
        h = self.heading.info_event(bool(self.cfg.data["lan"]["heading"]))
        st = self.lan.store
        sog, awa, aws, twd = (st.get(k) for k in ("sog", "awa", "aws", "twd"))
        if h or sog is not None:                           # en movimiento: rumbo y velocidad (nudos) para la esfera
            h = h or {"on": bool(self.cfg.data["lan"]["heading"])}
            h["dec"] = round(self.lan.declination(), 1)        # declinacion que se suma al rumbo magnetico
            if sog is not None:
                h["sog"] = round(sog, 1)
            e["hdg"] = h
        if awa is not None or twd is not None:            # viento medido a bordo: aparente desde la proa y real (de donde viene)
            w = {}
            if awa is not None:
                a = awa % 360.0
                w["awa"] = round(a - 360 if a > 180 else a)
                if aws is not None:
                    w["aws"] = round(aws * 1852 / 3600, 1)
            if twd is not None:
                w["wd"] = round(twd) % 360
            e["wind"] = w
        a = self.att.info_event()
        if a:
            e["att"] = a
        if self._peak:
            e["peak"] = {k: v for k, v in self._peak.items() if k != "stop"}
        elif self.sweep.peak and (self.sweep.running or self.sweep.done):
            e["peak"] = self.sweep.peak_info()             # auto-pico con el S-meter del CAT
        if not self.sweep.peak and (self.sweep.running or self.sweep.done):
            e["sweep"] = self.sweep.info(False)
        if self._drift:
            e["drift"] = {k: v for k, v in self._drift.items() if k != "stop"}
        return e

    # ---- objetivo seguido desde la app (estacion APRS, baliza CW, puntería del tracker) --------------------------------
    def aim_follow(self, name: str, az: float, el) -> None:
        self._aim = {"name": name, "az": round(az, 2), "el": (round(el, 2) if el is not None else None), "ts": time.monotonic()}

    def aim_clear(self) -> None:
        self._aim = None

    def aim_target(self) -> dict | None:
        a = self._aim
        if not a:
            return None
        if time.monotonic() - a["ts"] > 30.0:             # dejó de llegar el seguimiento de la app (la app refresca cada 10 s)
            self._aim = None
            return None
        t = {"t": "app", "name": a["name"], "az": a["az"]}
        if a["el"] is not None:
            t["el"] = a["el"]
        return t

    def sky_start(self, target: int) -> str:
        self._aim = None                                  # el seguimiento del cielo manda sobre el objetivo de la app
        if target == P2P:
            e = self._p2p_peer()
            if e:
                return e
        if target == SAT and self.sky.sat is None:            # sin elegir en esta sesion: usa el de la config si lo hay
            s0 = self.satdb.get(self.cfg.data["sat"]["name"])
            if s0 is None:
                return "no satellite selected"
            self.sky.set_sat(s0)
        alt = self.gps.alt if (self.gps.position() and self.gps.alt is not None) else 0.0
        return self.sky.start(target, self.lan.position(), alt=alt or 0.0)

    def set_radec(self, d: dict) -> str:
        """Punto fijo del cielo para RADEC (radioastronomia, linea H1): RA/Dec (J2000) o coordenadas galacticas l/b."""
        def f(v):
            return float(v) if isinstance(v, (int, float)) and not isinstance(v, bool) else None
        ra, dec, l, b = f(d.get("ra")), f(d.get("dec")), f(d.get("l")), f(d.get("b"))
        name = str(d.get("name", ""))
        if l is not None and b is not None:
            ra, dec = astro.galactic_to_radec(l, b)
            if not name:
                name = f"l{l:g} b{b:g}"
        if ra is None or dec is None:
            return "" if self.sky.target == RADEC else "radec: ra/dec or l/b"
        self.sky.set_radec(ra, dec, name)
        return ""

    def _sat_pos(self) -> tuple[float, float, float] | None:
        p = self.lan.position()
        if not p:
            return None
        alt = self.gps.alt if (self.gps.position() and self.gps.alt is not None) else 0.0
        return p[0], p[1], alt or 0.0

    def list_sats(self, group=None, active: bool = False) -> list:
        pos = self._sat_pos()
        return self.satdb.passes(pos[0], pos[1], pos[2], group=group, active=active) if pos else []

    def sat_info(self) -> dict:
        return {"updated": int(self.satdb.updated), "n": len(self.satdb.sats),
                "name": self.sky.sat.name if self.sky.sat else "", "haspos": self._sat_pos() is not None,
                "groups": self.satdb.groups(), "amsat": self.satdb.amsat_on,
                "amsatAt": int(self.satdb.active_at), "nactive": len(self.satdb.active_keys)}

    def select_sat(self, key: str) -> str:
        s = self.satdb.get(key)
        if s is None:
            return "unknown satellite"
        self.sky.set_sat(s)
        self.cfg.data["sat"]["name"] = s.name
        return ""

    def update_tle(self) -> str:
        if self._tle_task and not self._tle_task.done():
            return ""                                         # ya descargando
        self._tle_task = asyncio.create_task(self._tle_worker())
        return ""

    async def _tle_worker(self):
        loop = asyncio.get_event_loop()
        err = await loop.run_in_executor(None, self.satdb.update)
        if err:
            logging.warning("[SAT] TLE: %s", err)
        elif self.cfg.data["sat"]["name"] and self.sky.sat:   # re-enlaza el satelite elegido al TLE nuevo
            s = self.satdb.get(self.cfg.data["sat"]["name"])
            if s:
                self.sky.set_sat(s)
        aerr = await loop.run_in_executor(None, self.satdb.update_amsat)   # estado AMSAT (satelites activos)
        if aerr:
            logging.warning("[SAT] AMSAT: %s", aerr)

    def _p2p_peer(self) -> str:
        """Carga la posicion del otro extremo segun p2p.src (fija de la config; net/aprs = ya recibida)."""
        pp = self.cfg.data["p2p"]
        self.sky.peer_src = pp["src"]
        if pp["src"] == "fixed":
            if pp["loc"]:
                ll = geo.locator_to_latlon(pp["loc"])
                if ll is None:
                    return "p2p.loc invalid"
                self.sky.set_peer(ll[0], ll[1], float(pp["alt"]), "fixed")
                return ""
            if pp["lat"] or pp["lon"]:
                self.sky.set_peer(float(pp["lat"]), float(pp["lon"]), float(pp["alt"]), "fixed")
                return ""
            # sin coordenadas fijas: usa la ultima posicion recibida (peer / app) si la hay
        if self.sky.peer is None:
            return "no peer position (p2p.loc / coords, app or APRS beacon of p2p.call)"
        return ""

    def set_peer(self, lat: float, lon: float, alt: float = 0.0) -> str:
        self.sky.set_peer(lat, lon, alt, "net")              # posicion en vivo desde la app / red
        return ""

    def set_attitude(self, roll: float, pitch: float, yaw: float = 0.0) -> str:
        self.att.set_attitude(roll, pitch, yaw)              # escora, cabeceo y giro del mastil (IMU / giroscopo)
        return ""

    def hab_call(self, call: str) -> str:
        if call:
            self.sky.hab.set_call(call)
        return "" if (self.sky.hab.call or self.sky.hab.auto) else "call"

    def hab_fix(self, call: str, lat: float, lon: float, alt, t, src: str) -> str:
        hb = self.sky.hab
        if call and not hb.call:
            hb.set_call(call)
        if call and not call_match(call, hb.call):
            return "other call"
        hb.fix(lat, lon, alt, t if t is not None else time.time(), src or "app")
        return ""

    # ---- objetivos moviles: estacion APRS, barco (AIS) y avion (ADS-B) --------------------------------------------------
    def mover_call(self, t: int, oid: str) -> str:
        m = self.sky.mover(t)
        if m is None:
            return "no target"
        if oid:
            m.set_call(oid)
        if not m.call:
            return "id"
        if not m.have and (b := self.objs[t].best(m)):    # ya oido: empieza con su ultima posicion
            if b["name"]:
                m.name = b["name"]
            m.fix(b["lat"], b["lon"], b["alt"], b["t"], b["src"])
        return ""

    def obj_put(self, t: int, d: dict) -> str:
        oid = str(d.get("id", "") or d.get("call", "") or "").strip()
        lat, lon = d.get("lat"), d.get("lon")
        alt = d.get("alt") if isinstance(d.get("alt"), (int, float)) else None
        ts = d.get("t") if isinstance(d.get("t"), (int, float)) else time.time()
        nm, src, sy = str(d.get("name", "") or ""), str(d.get("src", "app") or "app"), str(d.get("sym", "") or "")
        if oid:
            e = self.objs[t].up(oid)
            if nm:
                e["name"] = nm
            if len(sy) == 2:
                e["sym"] = sy
            self.objs[t].pos(oid, float(lat), float(lon), alt, ts, src)
        m = self.sky.mover(t)
        if oid and m.matches(oid, nm):
            if nm:
                m.name = nm
            m.fix(float(lat), float(lon), alt, ts, src)
        return ""

    def obj_list(self, t: int) -> dict | None:
        st = self.lan.position()
        if st:
            alt = self.gps.alt if (self.gps.position() and self.gps.alt is not None) else 0.0
            st = (st[0], st[1], alt or 0.0)
        return {"pos": bool(st), "rows": self.objs[t].list(st, time.time())}

    def aprsfi(self, q: str) -> str:
        return self.traffic.aprsfi(q)

    def ais_fix(self, mmsi: int, name: str, lat, lon, alt):
        now = time.time()
        self.sky.movers[AIS].ais(mmsi, name, lat, lon, alt, now)
        e = self.objs[AIS].up(str(mmsi))
        if name:
            e["name"] = name
        if lat is not None:
            self.objs[AIS].pos(str(mmsi), lat, lon, alt, now, "ais")

    def sbs_line(self, line: str):
        m = sbs_parse(line)
        if m is None:
            return
        now = time.time()
        self.sky.movers[ADSB].sbs(m, now)
        e = self.objs[ADSB].up(m["hex"])
        if m["flight"]:
            e["name"] = m["flight"]
        if m["lat"] is not None:
            self.objs[ADSB].pos(m["hex"], m["lat"], m["lon"], m["alt"] if m["alt"] is not None else e["alt"], now, "sbs")
        elif m["alt"] is not None:
            e["alt"] = m["alt"]

    def gyro_zero(self) -> str:
        e = self.gyro.zero()
        if not e:
            self.cfg.save()
        return e

    def att_zero(self) -> str:
        z = self.att.tare()                                 # la actitud cruda actual pasa a ser el 0 (nivel de montaje)
        self.cfg.data["att"].update(rollZero=z[0], pitchZero=z[1], yawZero=z[2])   # para poder guardarla en la config
        return ""

    async def sky_loop(self):
        """Seguir el sol, la luna, P2P o un satelite: la posicion de la estacion puede venir de la red (barco, coche).
        Con un satelite se refresca a 10 Hz (se mueve rapido); el resto, cada segundo."""
        while True:
            fast = False
            if self.sky.tracking:
                p = self.lan.position()
                if p:
                    self.sky.lat, self.sky.lon = p
                self.sky.tick()
                fast = self.sky.target == SAT
            await asyncio.sleep(0.1 if fast else 1.0)

    async def tle_loop(self):
        """Descarga el TLE al arrancar si falta o esta viejo, y lo refresca cada sat.refreshH horas."""
        every = float(self.cfg.data["sat"]["refreshH"]) * 3600.0
        if every <= 0:
            return
        while True:
            if not self.satdb.sats or time.time() - self.satdb.updated > every:
                self.update_tle()
            await asyncio.sleep(max(1800.0, every / 4.0))

    def config_json(self) -> str:
        return self.cfg.to_json(True)

    def apply_config(self, text: str) -> str:
        e = self.cfg.apply_json(text)
        if not e:
            asyncio.get_running_loop().call_later(1.5, self.reboot)
        return e

    def raw(self) -> dict:
        r = {"link": self.rotor.link_ok}
        if isinstance(self.base, StepperRotor):
            r.update(self.base.raw())
        return r

    def here(self, axis: str, deg: float) -> str:
        return self.base.here(axis, deg) if isinstance(self.base, StepperRotor) else "only direct drive"

    def sg_read(self) -> dict:
        return self.base.sg() if isinstance(self.base, StepperRotor) else {}

    def cal_mark(self, axis: str) -> str:
        return self.base.cal_mark(axis) if isinstance(self.base, StepperRotor) else "only direct drive"

    def cal_gain(self, axis: str, deg: float):
        return self.base.cal_gain(axis, deg) if isinstance(self.base, StepperRotor) else None

    def apply_gain(self, axis: str, gear: float) -> str:
        """Guarda la reduccion 'gear' calibrada del eje y reinicia (se reconstruye el rotor con el valor nuevo)."""
        if not isinstance(self.base, StepperRotor):
            return "only direct drive"
        if axis not in ("az", "el", "x"):
            return "axis"
        return self.apply_config(json.dumps({"driver": "stepper", "stepper": {axis: {"gear": float(gear)}}}))

    def home(self) -> str:
        return self.base.home() if isinstance(self.base, StepperRotor) else "no home switch"

    def list_antennas(self) -> list:
        return antennas.list_antennas()

    def select_antenna(self, name: str) -> str:
        """Carga el perfil de una antena sobre la config del HAT y reinicia (los pines del HAT se conservan)."""
        prof = antennas.get(name)
        if prof is None:
            return "unknown antenna"
        patch = {"driver": "stepper", "stepper": {**prof["stepper"], "antenna": name}}
        return self.apply_config(json.dumps(patch))

    def point_inmarsat(self, lon, fix: bool) -> tuple[str, dict]:
        """Calibracion con un satelite geoestacionario Inmarsat. Sin 'fix' apunta a su az/el (con la posicion GPS);
        con 'fix' corrige el cero: la orientacion actual (afinada a mano al maximo de la baliza) pasa a valer ese az/el."""
        pos = self.lan.position()
        if not pos:
            return "no position", {}
        slon = float(lon) if lon is not None else float(self.cfg.data["inmarsat"]["lon"])
        if not -180.0 <= slon <= 180.0:
            return "lon", {}
        alt = self.gps.alt if (self.gps.position() and self.gps.alt is not None) else 0.0
        az, el, dist = geo.geostationary_azel(pos[0], pos[1], slon, alt or 0.0)
        info = {"az": round(az, 2), "el": round(el, 2), "km": round(dist), "lon": slon}
        if el < 0:
            return "below horizon", info
        if fix:
            if not isinstance(self.base, StepperRotor):
                return "only direct drive", info
            self.base.here("az", az)
            if self.base.has_el:
                self.base.here("el", el)
            info["fixed"] = True
        else:
            self.rotor.set_pos(az, el)
        return "", info

    # ---- modelo de apuntado ---------------------------------------------------------------------------------------------
    def _ref_skypos(self, d: dict):
        """Posicion verdadera (az, el) de la referencia: az/el dados, o un objetivo (sol / luna / Inmarsat)."""
        def f(v):
            return float(v) if isinstance(v, (int, float)) and not isinstance(v, bool) else None
        tgt = str(d.get("target", ""))
        if tgt in ("sun", "moon", "inmarsat"):
            pos = self.lan.position()
            if not pos:
                return None
            if tgt == "sun":
                return astro.sun_position(time.time(), pos[0], pos[1])
            if tgt == "moon":
                az, el, _ = astro.moon_position(time.time(), pos[0], pos[1])
                return az, el
            az, el, _ = geo.geostationary_azel(pos[0], pos[1], float(self.cfg.data["inmarsat"]["lon"]))
            return az, el
        az, el = f(d.get("az")), f(d.get("el"))
        return (az, el) if az is not None and el is not None else None

    def point_add(self, d: dict) -> tuple[str, dict]:
        """Anade una referencia al modelo de apuntado: la posicion verdadera y el angulo actual del rotor (ya centrado)."""
        sky_pos = self._ref_skypos(d)
        if sky_pos is None:
            return ("no position" if d.get("target") else "az/el or target"), {}
        ra, re = self.base.get_pos()
        pt = [round(sky_pos[0] % 360.0, 3), round(sky_pos[1], 3), round(ra % 360.0, 3), round(re, 3)]
        self.cfg.data["pointing"]["points"].append(pt)
        self.cfg.save()
        return "", {"n": len(self.cfg.data["pointing"]["points"]), "sky": pt[:2], "rotor": pt[2:]}

    def point_fit(self) -> tuple[str, dict]:
        pts = [tuple(p) for p in self.cfg.data["pointing"]["points"]]
        if not pts:
            return "no points", {}
        m = pointing.PointingModel.fit(pts)
        self.pmodel.p.update(m.p)
        self.pbase.enabled = True
        self.cfg.data["pointing"].update({**m.p, "on": True})
        self.cfg.save()
        return "", {"params": {k: round(v, 4) for k, v in m.p.items()}, "rms": round(m.residual(pts), 3), "n": len(pts)}

    def point_clear(self) -> dict:
        self.cfg.data["pointing"]["points"] = []
        self.cfg.save()
        return {"n": 0}

    def point_enable(self, on: bool):
        self.pbase.enabled = bool(on)
        self.cfg.data["pointing"]["on"] = bool(on)
        self.cfg.save()

    def point_info(self) -> dict:
        pm = self.cfg.data["pointing"]
        pts = [tuple(p) for p in pm["points"]]
        return {"on": self.pbase.enabled, "n": len(pts),
                "params": {k: round(float(pm[k]), 4) for k in ("ia", "ca", "np", "ie", "tf")},
                "rms": round(self.pmodel.residual(pts), 3) if pts else 0.0}

    # ---- auto-pico con el SDR -------------------------------------------------------------------------------------------
    # ---- bandas, memorias y barrido de señal con el CAT --------------------------------------------------------------------
    def rig_memory(self):
        return self.rigmem if self.cat else None

    def save_rig_memory(self):
        self.rigmem.dirty = False
        self.rigmem.to_cfg(self.cfg.data["cat"])
        self.cfg.save()

    def sweep_start(self, frm: float, to: float, step: float, el, peak: bool = False) -> str:
        if not self.cat:
            return "no cat"
        az, cur_el = self.rotor.get_pos()
        e = self.sweep.start(frm, to, step, float(el) if el is not None else (cur_el if self.rotor.has_el else 0.0), peak, time.monotonic())
        if not e:
            self.sky.stop_tracking()
        return e

    def sweep_stop(self):
        if self.sweep.running:
            self.sweep.stop()
            self.rotor.stop()

    def sweep_info(self) -> dict | None:
        return self.sweep.info(True) if self.sweep.pts else None

    async def rig_loop(self):
        """Cada banda recuerda su frecuencia y modo; el barrido de señal mueve el rotor y lee el S-meter."""
        last_note = 0.0
        while True:
            now = time.monotonic()
            if self.cat and now - last_note >= 1.0:
                last_note = now
                self.rigmem.note(self.cat.rig.st)
                if self.cat.beacons is not None:
                    self.cat.beacons.cw_text()          # balizas de CW: lo nuevo del descodificador
            if self.sweep.running and self.cat:
                az, _ = self.rotor.get_pos()
                moving = bool(self.rotor.status() & (ST_MOVING | ST_BUSY))
                act, ta, te = self.sweep.tick(now, az, moving, self.cat.rig.st.level)
                if act == rigtools.SignalSweep.AIM:
                    self.rotor.set_pos(ta, te) if self.rotor.has_el else self.rotor.set_az(ta)
                if not self.sweep.running and not self.sweep.peak:
                    self._sweep_csv()
            await asyncio.sleep(0.1 if self.sweep.running else 0.5)

    def _sweep_csv(self):
        d = "/var/lib/aprs-lora-plus-rotor/sweeps"
        try:
            os.makedirs(d, exist_ok=True)
            t = time.gmtime()
            with open(os.path.join(d, time.strftime("sweep-%Y%m%d-%H%M%S.csv", t)), "w", encoding="utf-8") as f:
                f.write(self.sweep.csv(time.strftime("%Y-%m-%dT%H:%M:%SZ", t)))
        except OSError as e:
            log.warning("barrido: %s", e)

    def peak_start(self, span=None, step=None) -> str:
        cfg = self.cfg.data["peak"]
        if not cfg["host"] and self.cat:                     # sin sonda del SDR: con el S-meter del CAT, solo en acimut
            az, _ = self.rotor.get_pos()
            sp, st = float(span or 10.0), float(step or 2.0)
            if not 1 <= sp <= 90:
                return "span 1-90"
            self._peak = {}
            return self.sweep_start(az - sp, az + sp, st, None, True)
        if not cfg["host"]:
            return "no probe (configura peak.host)"
        if self._peak.get("running"):
            return "already running"
        self._peak = {"running": True, "stop": False, "n": 0}
        threading.Thread(target=self._peak_scan, name="peak", daemon=True).start()
        return ""

    def peak_stop(self):
        if self._peak.get("running"):
            self._peak["stop"] = True
        if self.sweep.running and self.sweep.peak:
            self.sweep_stop()

    def _peak_scan(self):
        cfg = self.cfg.data["peak"]
        probe = peak.Probe(cfg["host"], int(cfg["port"]), cfg["kind"], cfg["query"])
        self.rotor.stop()                                   # deja de seguir: el barrido manda
        c = self.base.get_pos()
        grid = peak.raster(float(cfg["span"]), float(cfg["step"]))
        dwell = max(0.2, float(cfg["dwell"]))
        samples = []
        for da, de in grid:
            if self._peak.get("stop"):
                break
            self.base.set_pos((c[0] + da) % 360.0, c[1] + de)
            time.sleep(dwell)
            p = probe.read()
            if p is not None:
                samples.append((da, de, p))
            self._peak["n"] = len(samples)
        if samples:
            da, de, pmax = peak.best(samples)
            self.base.set_pos((c[0] + da) % 360.0, c[1] + de)
            self._peak = {"running": False, "done": True, "daz": da, "del": de, "pmax": round(pmax, 2), "n": len(samples)}
        else:
            self._peak = {"running": False, "done": True, "n": 0, "err": "no readings"}

    # ---- barrido por deriva (radioastronomia H1) ------------------------------------------------------------------------
    def drift_start(self) -> str:
        if self._drift.get("running"):
            return "already running"
        pos = self.lan.position()
        if not pos:
            return "no position"
        dr = self.cfg.data["drift"]
        steps = drift.plan(pos[0], float(dr["decStart"]), float(dr["decEnd"]), float(dr["decStep"]))
        if not steps:
            return "nothing above horizon"
        self._drift = {"running": True, "stop": False, "i": 0, "n": len(steps)}
        threading.Thread(target=self._drift_scan, args=(steps,), name="drift", daemon=True).start()
        return ""

    def drift_stop(self):
        if self._drift.get("running"):
            self._drift["stop"] = True

    def _drift_scan(self, steps):
        dr = self.cfg.data["drift"]
        dwell = max(1.0, float(dr["dwell"]))
        path = dr["csv"]
        try:
            os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
            new = not os.path.exists(path)
            f = open(path, "a", encoding="utf-8")
            if new:
                f.write("utc,dec,az,el\n")
        except OSError as e:
            self._drift = {"running": False, "done": True, "err": str(e)}
            return
        for i, (dec, az, el) in enumerate(steps):
            if self._drift.get("stop"):
                break
            self._drift.update(i=i + 1, dec=dec)
            self.pbase.set_pos(az, el)                       # apuntado fijo (con el modelo), sin seguimiento
            f.write(f"{int(time.time())},{dec},{az},{el}\n")
            f.flush()
            end = time.monotonic() + dwell
            while time.monotonic() < end and not self._drift.get("stop"):
                time.sleep(0.5)
        f.close()
        self._drift = {"running": False, "done": True, "n": len(steps), "i": self._drift.get("i", 0)}

    def clear_fault(self):
        self.wind.release()
        self.hold.clear_slip()
        if isinstance(self.base, StepperRotor):
            self.base.clear()

    def reboot(self):
        """Reinicia el demonio (systemd lo vuelve a arrancar con la configuracion nueva)."""
        self.stop_event.set()

    def _upd(self) -> Updater:
        if getattr(self, "_updater", None) is None:
            self._updater = Updater(UPDATE_SCRIPT, __version__)
            self._upd_sched = Schedule(time.time())
        return self._updater

    def update_state(self, start: bool = False, settings: dict | None = None) -> dict:
        """Estado de «Buscar actualizacion»; con start, mira ahora en GitHub (en un hilo: no para el rotor);
        con settings, guarda el aviso, el modo y la franja horaria."""
        u = self._upd()
        c = self.cfg.data.setdefault("update", {"notify": True, "auto": False, "from": 3, "to": 5})
        if settings:
            for k in ("notify", "auto"):
                if isinstance(settings.get(k), bool):
                    c[k] = settings[k]
            for k in ("from", "to"):
                v = settings.get(k)
                if isinstance(v, int) and not isinstance(v, bool) and 0 <= v <= 23:
                    c[k] = v
            self.cfg.save()
        if start:
            u.start_check()
            self._upd_sched.last_check = time.time()
        d = u.event()
        d.update(notify=bool(c.get("notify")), auto=bool(c.get("auto")), **{"from": int(c.get("from", 3)), "to": int(c.get("to", 5))})
        return d

    async def update_loop(self):
        """Como el iGate: mira sola cada 6 h si hay version nueva y, si se eligio, la instala dentro de la franja horaria."""
        if not os.path.exists(UPDATE_SCRIPT):
            return
        u = self._upd()
        while True:
            await asyncio.sleep(30)
            try:
                c = self.cfg.data.get("update") or {}
                now = time.time()
                if self._upd_sched.check_due(now, c):
                    self._upd_sched.last_check = now
                    u.start_check()
                    continue
                st = u.event()
                moving = bool(self.rotor.status() & (ST_MOVING | ST_BUSY))
                if self._upd_sched.install_due(now, c, st, moving):
                    self._upd_sched.tried = st.get("new", "")
                    log.info("actualizacion automatica: %s -> %s (%s)", st.get("head"), st.get("new"), st.get("avail"))
                    e = self.self_update()
                    if e:
                        log.warning("actualizacion automatica: %s", e)
            except Exception as e:  # noqa: BLE001
                log.warning("actualizacion: %s", e)

    def self_update(self) -> str:
        """Lanza la actualizacion desde git (git pull + install.sh, que reinicia el servicio al final).
        Se lanza desacoplada para que sobreviva al reinicio del propio demonio. '' = lanzado; si no, el error."""
        if not os.path.exists(UPDATE_SCRIPT):
            return "no update script (reinstala con install.sh)"
        # systemd-run deja la actualizacion en una unidad transitoria, independiente de este servicio
        for argv in (["systemd-run", "--collect", "--unit=aprs-lora-plus-rotor-update", "/bin/sh", UPDATE_SCRIPT],
                     ["setsid", "/bin/sh", UPDATE_SCRIPT]):
            try:
                subprocess.Popen(argv, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
                log.info("actualizacion lanzada: %s", argv[0])
                return ""
            except FileNotFoundError:
                continue
            except Exception as e:  # noqa: BLE001
                return str(e)
        return "no se pudo lanzar la actualizacion"

    def pin(self) -> str:
        return self.cfg.data["pin"]

    # ---- servidores -----------------------------------------------------------------------------------------------------
    async def rotctld_client(self, reader, writer):
        s = RotctlSession()
        try:
            while data := await reader.read(256):
                out, close = s.feed(data, self.rotor)
                if out:
                    writer.write(out)
                    await writer.drain()
                if close:
                    break
        except ConnectionError:
            pass
        finally:
            writer.close()

    async def api_client(self, reader, writer):
        s = ApiSession()
        buf = b""

        async def ticker():
            while True:
                await asyncio.sleep(0.2)
                for l in s.tick(self):
                    writer.write((l + "\n").encode())
        t = asyncio.create_task(ticker())
        try:
            while data := await reader.read(512):
                buf += data
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    if line.strip():
                        for l in s.handle(line.decode("utf-8", "replace"), self):
                            writer.write((l + "\n").encode())
                if len(buf) > 2048:
                    buf = b""
                await writer.drain()
        except ConnectionError:
            pass
        finally:
            t.cancel()
            writer.close()

    async def serial_server(self, sp: dict):
        while True:
            port = SerialPort(sp["device"], int(sp.get("baud", 9600)))
            try:
                port.open()
                log.info("puerto serie %s (protocolo %s)", sp["device"], sp.get("proto", 1))
                srv = make_server(int(sp.get("proto", 1)))
                while data := await port.read():
                    out = srv.feed(data, self.rotor)
                    if out:
                        port.write(out)
            except OSError as e:
                log.warning("%s: %s", sp["device"], e)
            finally:
                port.close()
            await asyncio.sleep(5)

    # ---- APRS por KISS --------------------------------------------------------------------------------------------------
    def aprs_send(self, tnc2: str):
        try:
            frame = kiss_encode(tnc2_to_ax25(tnc2))
        except ValueError as e:
            log.warning("APRS: %s", e)
            return
        if self.kiss_writer:
            self.kiss_writer.write(frame)
        elif self.kiss_serial:
            self.kiss_serial.write(frame)

    def aprs_rx(self, ax25: bytes):
        tnc2 = ax25_to_tnc2(ax25)
        if not tnc2:
            return
        if tnc2.encode("latin-1", "replace").startswith(LORA_HEADER):
            tnc2 = tnc2[3:]
        pp = self.cfg.data["p2p"]                             # P2P por APRS: baliza de posicion del otro extremo
        if pp["src"] == "aprs" and pp["call"]:
            peer = parse_position(tnc2, pp["call"])
            if peer:
                self.sky.set_peer(peer[0], peer[1], peer[2], "aprs")
        now = time.time()
        self.sky.movers[APRS].on_aprs(tnc2, now, "aprs")      # estacion APRS que se sigue
        o = aprs_parse(tnc2)
        if o is not None:                                     # a la lista APRS
            e = self.objs[APRS].up(o.src)
            if o.table:
                e["sym"] = o.table + o.sym
            self.objs[APRS].pos(o.src, o.lat, o.lon, o.alt, now, "aprs")
        r = self.sky.hab.on_frame(tnc2, time.time(), "aprs")    # globos (hab.py)
        if r:
            if r == 2:
                log.info("HAB: globo detectado %s", self.sky.hab.call)
            hb = self.cfg.data["hab"]
            if hb["auto"] and not self.sky.tracking and time.monotonic() - self.sky.client_t >= float(hb["holdS"]):
                if not self.sky_start(HAB):
                    log.info("HAB: siguiendo a %s", self.sky.hab.call)
        mine, tx = self.aprs.on_frame(tnc2, rot=self.rotor)
        if mine:
            log.info("APRS: %s", self.aprs.last_result)
            for i, f in enumerate(tx):
                asyncio.get_running_loop().call_later(1.5 + 2.5 * i, self.aprs_send, f)

    async def aprs_link(self):
        spec = self.cfg.data["aprs"]["kiss"]
        while True:
            dec = KissDecoder()
            try:
                if spec.startswith("tcp:"):
                    _, host, port = spec.split(":", 2)
                    reader, self.kiss_writer = await asyncio.open_connection(host, int(port))
                    log.info("APRS: TNC KISS %s:%s", host, port)
                    while data := await reader.read(512):
                        for f in dec.feed(data):
                            self.aprs_rx(f)
                else:
                    _, dev, baud = spec.split(":", 2)
                    self.kiss_serial = SerialPort(dev, int(baud))
                    self.kiss_serial.open()
                    log.info("APRS: TNC KISS %s", dev)
                    while data := await self.kiss_serial.read():
                        for f in dec.feed(data):
                            self.aprs_rx(f)
            except (OSError, ValueError) as e:
                log.warning("APRS KISS: %s", e)
            finally:
                if self.kiss_writer:
                    self.kiss_writer.close()
                self.kiss_writer = None
                if self.kiss_serial:
                    self.kiss_serial.close()
                self.kiss_serial = None
            await asyncio.sleep(10)

    async def aprs_beacon(self):
        a = self.cfg.data["aprs"]
        every = int(a["beaconMin"]) * 60
        if every <= 0:
            return
        await asyncio.sleep(30)
        while True:
            st = status_line(self.rotor, "OK" if self.rotor.link_ok else "NO LINK")
            base = a["call"].upper() + ">" + a["tocall"] + (("," + a["path"]) if a["path"] else "")
            lat, lon = self.lan.position() or (0.0, 0.0)          # la de la red local (lan.pos) o la configurada
            if lat or lon:
                la, lo = abs(lat), abs(lon)
                pos = (f"!{int(la):02d}{(la - int(la)) * 60:05.2f}{'N' if lat >= 0 else 'S'}/"
                       f"{int(lo):03d}{(lo - int(lo)) * 60:05.2f}{'E' if lon >= 0 else 'W'}r")
                self.aprs_send(f"{base}:{pos}{st} {a['comment']}")
            else:
                self.aprs_send(f"{base}:>{st} {a['comment']}")
            await asyncio.sleep(every)

    # ---- tareas vigiladas -----------------------------------------------------------------------------------------------
    RESTART_MIN, RESTART_MAX, STABLE_S = 2.0, 60.0, 120.0

    def spawn(self, name: str, factory) -> asyncio.Task:
        """Lanza factory() (una corrutina) vigilada: si falla con un error, lo apunta (log e Informacion) y la vuelve
        a lanzar tras 2 s, 4 s ... hasta 60 s entre intentos (vuelve a 2 s si funciono 2 min seguidos). Si termina
        sin error, se queda terminada."""
        t = asyncio.create_task(self._supervise(name, factory), name=name)
        self._tasks[name] = t
        return t

    async def _supervise(self, name: str, factory):
        delay = self.RESTART_MIN
        while True:
            t0 = time.monotonic()
            try:
                await factory()
                return
            except asyncio.CancelledError:
                raise
            except Exception as e:  # noqa: BLE001
                if time.monotonic() - t0 >= self.STABLE_S:
                    delay = self.RESTART_MIN
                n = self.task_errors.get(name, {}).get("n", 0) + 1
                self.task_errors[name] = {"err": f"{type(e).__name__}: {e}"[:160], "t": int(time.time()), "n": n}
                log.exception("tarea %s: fallo %d, se vuelve a lanzar en %.0f s", name, n, delay)
                await asyncio.sleep(delay)
                delay = min(self.RESTART_MAX, delay * 2.0)

    def _loop_exception(self, loop, ctx):
        """Errores de tareas sueltas (las que lanzan los modulos por su cuenta): al registro y a Informacion."""
        e = ctx.get("exception")
        task = ctx.get("task") or ctx.get("future")
        name = task.get_name() if isinstance(task, asyncio.Task) else "asyncio"
        if e is not None and not isinstance(e, asyncio.CancelledError):
            n = self.task_errors.get(name, {}).get("n", 0) + 1
            self.task_errors[name] = {"err": f"{type(e).__name__}: {e}"[:160], "t": int(time.time()), "n": n}
        loop.default_exception_handler(ctx)

    def health(self) -> str:
        """'' si todo va; si no, el motivo (y el watchdog de systemd deja de recibir avisos: reinicia el servicio)."""
        if isinstance(self.base, StepperRotor) and not self.base.alive():
            return "hilo de los motores parado"
        return ""

    async def watchdog_loop(self):
        """WATCHDOG=1 a systemd mientras el bucle principal responde y health() no da fallo. Si el programa se
        cuelga (no se cae), systemd deja de oirlo y lo reinicia al pasar WatchdogSec."""
        every = sysd.watchdog_interval()
        if every is None:
            return
        log.info("watchdog de systemd: aviso cada %.0f s", every)
        while True:
            why = self.health()
            if why:
                if self.healthy:
                    log.error("watchdog: %s; systemd reiniciara el servicio", why)
                    sysd.notify("STATUS=" + why)
                self.healthy = False
            else:
                self.healthy = True
                sysd.notify("WATCHDOG=1")
            await asyncio.sleep(every)

    # ---- arranque -------------------------------------------------------------------------------------------------------
    async def run(self):
        d = self.cfg.data
        if self.proc:
            self.proc.start()
        asyncio.get_running_loop().set_exception_handler(self._loop_exception)
        self.spawn("rotor", self.rotor.run)
        self.spawn("gps", self.gps.run)
        self.spawn("lan", self.lan.run)
        self.spawn("gyro", self.gyro.run)
        self.spawn("traffic", self.traffic.run)           # receptores AIS / ADS-B de la red (traffic.py)
        self.spawn("sky", self.sky_loop)
        self.spawn("rig", self.rig_loop)
        self.spawn("tle", self.tle_loop)
        self.spawn("update", self.update_loop)
        self.spawn("watchdog", self.watchdog_loop)
        net = d["net"]
        servers = []
        if net["rotctld"]:
            servers.append(await asyncio.start_server(self.rotctld_client, "0.0.0.0", int(net["rotctldPort"])))
            log.info("rotctld publico en el puerto %s", net["rotctldPort"])
        servers.append(await asyncio.start_server(self.api_client, "0.0.0.0", int(net["apiPort"])))
        if self.cat:
            self.spawn("cat", self.cat.run)
            if d["cat"]["server"]:
                servers.append(await asyncio.start_server(self.cat.rigctld_client, "0.0.0.0", int(d["cat"]["serverPort"])))
                log.info("rigctld de la emisora en el puerto %s", d["cat"]["serverPort"])
        if net["web"]:
            web = WebServer(self, int(net["webPort"]), net["webUser"], lambda: net["webPass"] or d["pin"])
            await web.start()
        for i, sp in enumerate(d["serialPorts"]):
            self.spawn(f"serial{i}", lambda sp=sp: self.serial_server(sp))
        if d["aprs"]["enabled"]:
            self.spawn("aprs", self.aprs_link)
            self.spawn("beacon", self.aprs_beacon)
        if d["bt"]["ble"] or d["bt"]["spp"]:
            self.bt = Bluetooth(d["bt"], d["name"], self.rotor, self, ApiSession,
                                lambda: make_server(int(d["bt"]["sppProto"])))
            try:
                await self.bt.start()
            except Exception as e:  # noqa: BLE001
                log.error("Bluetooth: %s", e)
        sysd.notify(f"READY=1\nSTATUS=APRS LoRa+ Rotor {__version__} en marcha")   # Type=notify: ya arrancado
        await self.stop_event.wait()
        log.info("parando")
        sysd.notify("STOPPING=1")
        for t in self._tasks.values():
            t.cancel()
        for s in servers:
            s.close()
        if self.proc:
            await self.proc.stop()
        if isinstance(self.base, StepperRotor):
            self.base.close()                            # quita la corriente y guarda la posicion
        if self.cat and self.cat.proc:
            await self.cat.proc.stop()


def _ip() -> str:
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("10.255.255.255", 1))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except OSError:
        return ""


def main(argv=None):
    ap = argparse.ArgumentParser(description="APRS LoRa+ Rotor (Raspberry Pi)")
    ap.add_argument("-c", "--config", default=os.environ.get("ROTOR_CONFIG", DEFAULT_PATH))
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("--print-default", action="store_true", help="muestra la configuracion por defecto y sale")
    a = ap.parse_args(argv)
    cfg = Config(a.config)
    if a.print_default:
        print(cfg.to_json(True))                                           # SOLO el JSON a stdout (lo usa install.sh)
        return 0
    logging.basicConfig(level=logging.DEBUG if a.verbose else logging.INFO, format="%(levelname)s %(name)s: %(message)s")
    print("[INFO][Main] APRS LoRa+ (c) 2026 Manuel - EA7JRS", flush=True)   # la misma linea en todos los equipos APRS LoRa+
    try:
        if not cfg.load():
            cfg.save()
            log.info("configuracion por defecto creada en %s", a.config)
    except ValueError as e:
        log.error("configuracion no valida (%s): %s", a.config, e)
        return 2

    async def runner():
        dmn = Daemon(cfg)
        loop = asyncio.get_running_loop()
        for sig in (signal.SIGINT, signal.SIGTERM):
            loop.add_signal_handler(sig, dmn.stop_event.set)
        await dmn.run()
    asyncio.run(runner())
    return 0


if __name__ == "__main__":
    sys.exit(main())
