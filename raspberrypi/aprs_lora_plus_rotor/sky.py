# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Seguir el sol o la luna, como lib/RotorCore/src/rc_sky.h del firmware. Va por fuera de todo:
clientes -> SkyRotor -> HeadingRotor -> WindRotor -> rotctld. Una orden de un cliente (pos, stop, park, move) deja de seguir.
Cada period segundos calcula la posicion (astro.py) y, si se ha movido step grados o mas, apunta; por debajo de min_el espera."""

from __future__ import annotations

import time

from . import astro, geo, rigtools
from .heading import ang_diff

OFF, SUN, MOON, P2P, SAT, RADEC, IBP, HAB, APRS, AIS, ADSB = 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10
NAMES = {OFF: "off", SUN: "sun", MOON: "moon", P2P: "p2p", SAT: "sat", RADEC: "radec", IBP: "ibp", HAB: "hab",
         APRS: "aprs", AIS: "ais", ADSB: "adsb"}
MOVERS = (HAB, APRS, AIS, ADSB)                               # objetivos moviles (hab.MoveTarget)


def parse(s) -> int:
    return {v: k for k, v in NAMES.items()}.get(s, -1) if isinstance(s, str) else -1


def position(target: int, lat: float, lon: float, t: float, refraction: bool = True) -> tuple[float, float] | None:
    if target == SUN:
        az, el = astro.sun_position(t, lat, lon)
    elif target == MOON:
        az, el, _ = astro.moon_position(t, lat, lon)
    else:
        return None
    if refraction:
        el += astro.refraction(el)
    return az, el


class SkyRotor:
    def __init__(self, inner, step: float = 1.0, min_el: float = 0.0, refraction: bool = True, period: float = 1.0,
                 curvature: bool = True):
        self._inner = inner
        self.step, self.min_el, self.refraction, self.period = step, min_el, refraction, period
        self.target = OFF
        self.lat = self.lon = self.alt = 0.0
        self.az = self.el = 0.0
        self.below = False
        self.aims = 0
        self.curv = curvature                                 # P2P: tener en cuenta la curvatura terrestre en la elevacion
        self.peer: tuple[float, float, float] | None = None   # (lat, lon, alt) de la otra estacion
        self.peer_src = ""                                    # fixed / net / aprs
        self.dist = 0.0                                       # m a la otra estacion (P2P) o al satelite (SAT)
        self.ra = self.dec = 0.0                              # punto fijo del cielo (RADEC, radioastronomia: linea H1)
        self.ra_name = ""
        self.sat = None                                       # satelite elegido (sat.Sat) para target == SAT
        self.sat_pass: dict | None = None                     # paso en curso o siguiente {aos, los, maxel, maxaz}
        self.horizon_h = 8.0                                  # horizonte de la prediccion de pasos
        self._pass_at = -1e9
        self._aimed: tuple[float, float] | None = None
        self._last = -1e9
        self.ibp_rig = None                                   # IBP: la emisora del CAT (su frecuencia elige la banda)
        self.ibp_lp = False                                   # camino largo
        self.ibp_band = self.ibp_beacon = -1
        self.ibp_left = 0
        self.hab = None                                       # HAB: globo por sus balizas APRS (hab.HabTarget)
        self.movers = {}                                      # APRS / AIS / ADS-B: hab.MoveTarget / TrafficTarget
        self.client_t = -1e9                                  # ultima orden de un cliente (el automatico de globos espera)

    def __getattr__(self, name):
        return getattr(self._inner, name)

    def mover(self, t: int):
        return self.hab if t == HAB else self.movers.get(t)

    @property
    def tracking(self) -> bool:
        return self.target != OFF

    def start(self, target: int, pos: tuple[float, float] | None, t: float | None = None, now: float | None = None,
              alt: float = 0.0) -> str:
        """'' si empieza (o para con OFF); si no, el motivo."""
        if target == OFF:
            self.stop_tracking()
            return ""
        t = time.time() if t is None else t
        if pos is None:
            return "no station position (aprs.lat / lon or lan.pos)"
        if target == IBP and self.ibp_rig is None:
            return "no cat"
        if target in (SUN, MOON, SAT, RADEC, IBP) and t < 1704067200:
            return "no time (GPS or NTP)"
        if target == P2P and self.peer is None:
            return "no peer position (P2P: locator / coords, app or APRS)"
        if target == SAT and self.sat is None:
            return "no satellite selected"
        if target in MOVERS and self.mover(target) is None:
            return "no hab" if target == HAB else "no target"
        self.target, (self.lat, self.lon), self.alt = target, pos, float(alt)
        self.sat_pass, self._pass_at = None, -1e9
        self._aimed, self._last = None, -1e9
        self.tick(t, now)
        return ""

    def set_peer(self, lat: float, lon: float, alt: float = 0.0, src: str = ""):
        """Posicion de la otra estacion (P2P), en vivo desde la app o APRS, o fija de la config."""
        self.peer = (float(lat), float(lon), float(alt))
        if src:
            self.peer_src = src
        if self.target == P2P:
            self._aimed, self._last = None, -1e9              # re-apunta ya a la nueva posicion

    def set_radec(self, ra: float, dec: float, name: str = ""):
        """Punto fijo del cielo a seguir (RA, Dec J2000 en grados); si ya se seguia RADEC, re-apunta."""
        self.ra, self.dec, self.ra_name = float(ra) % 360.0, float(dec), name
        if self.target == RADEC:
            self._aimed, self._last = None, -1e9

    def set_sat(self, sat):
        """Satelite elegido (sat.Sat); si ya se estaba siguiendo SAT, re-apunta al nuevo."""
        self.sat = sat
        if self.target == SAT:
            self._aimed, self._last, self.sat_pass, self._pass_at = None, -1e9, None, -1e9

    def stop_tracking(self):
        self.target, self.below = OFF, False

    SAT_PERIOD = 0.1                                          # los satelites LEO se mueven rapido: recalcular y re-apuntar a 10 Hz

    def tick(self, t: float | None = None, now: float | None = None):
        now = time.monotonic() if now is None else now
        per = self.SAT_PERIOD if self.target == SAT else 0.5 if self.target == ADSB else self.period
        if self.target == OFF or now - self._last < per:
            return
        self._last = now
        if self.target == P2P:
            if self.peer is None:
                return
            az, el, self.dist = geo.azel(self.lat, self.lon, self.alt, self.peer[0], self.peer[1], self.peer[2], self.curv)
        elif self.target == SAT:
            if self.sat is None:
                return
            tt = time.time() if t is None else t
            o = self.sat.observe(self.lat, self.lon, self.alt, tt)
            if o is None:
                self.below = True
                return
            az, el, rng = o
            self.dist = rng * 1000.0
            if now - self._pass_at > 30.0:                     # refresca la prediccion del paso cada 30 s
                self.sat_pass = self.sat.next_pass(self.lat, self.lon, self.alt, tt, self.min_el, self.horizon_h)
                self._pass_at = now
        elif self.target == IBP:
            tt = time.time() if t is None else t
            self.ibp_band = rigtools.ibp_band_of(self.ibp_rig.st.freq if self.ibp_rig else 0)
            a = rigtools.ibp_aim(self.ibp_band, tt, self.lat, self.lon, self.ibp_lp) if self.ibp_band >= 0 else None
            if a is None:
                self.ibp_beacon = -1
                return                                        # fuera de las frecuencias de las balizas: espera
            az, self.dist, self.ibp_beacon = a[0], a[1] * 1000.0, a[2]
            el = 0.0
            self.ibp_left = rigtools.ibp_left(tt)
        elif self.target in MOVERS:
            m = self.mover(self.target)
            p = m.position(self.lat, self.lon, self.alt, time.time() if t is None else t)
            if p is None:
                return                                        # sin posicion o vieja: espera
            az, el = p
            self.dist = m.dist
        elif self.target == RADEC:
            az, el = astro.radec_to_azel(self.ra, self.dec, self.lat, self.lon, time.time() if t is None else t)
            if self.refraction:
                el += astro.refraction(el)
        else:
            az, el = position(self.target, self.lat, self.lon, time.time() if t is None else t, self.refraction)
        self.az, self.el = az, el
        self.below = self.target not in (P2P, IBP) + MOVERS and el < self.min_el   # P2P, IBP y los moviles siempre apuntan (al horizonte)
        if self.below:
            return
        if self._aimed and ang_diff(az, self._aimed[0]) < self.step and abs(el - self._aimed[1]) < self.step:
            return
        inner = self._inner
        if inner.has_el:
            ok = inner.set_pos(az, min(max(el, inner.min_el), inner.max_el))
        else:
            ok = inner.set_az(az)
        if ok is not False:
            self._aimed = (az, el)
            self.aims += 1

    def info_event(self) -> dict | None:
        """Objeto "trk" del evento pos (como rc_api.h)."""
        if not self.tracking:
            return None
        d = {"t": NAMES[self.target], "az": round(self.az, 2), "el": round(self.el, 2), "below": self.below}
        if self.target == P2P:
            d["km"] = round(self.dist / 1000.0, 1)
        elif self.target == SAT:
            d["km"] = round(self.dist / 1000.0)
            if self.sat is not None:
                d["name"] = self.sat.name
            if self.sat_pass:
                d["maxel"] = round(self.sat_pass["maxel"])
                d["los"] = time.strftime("%H:%M", time.gmtime(self.sat_pass["los"]))   # UTC
        elif self.target == IBP:
            if self.ibp_beacon < 0:
                d["wait"] = "freq"
            else:
                b = rigtools.BEACONS[self.ibp_beacon]
                d.update(n=b[0], loc=b[1], band=rigtools.IBP_BANDS[self.ibp_band][1], km=round(self.dist / 1000.0), left=self.ibp_left)
                if self.ibp_lp:
                    d["lp"] = True
        elif self.target in MOVERS:
            self.mover(self.target).info(d)
        elif self.target == RADEC:
            d["ra"], d["dec"] = round(self.ra, 3), round(self.dec, 3)
            if self.ra_name:
                d["name"] = self.ra_name
        return d

    # Ordenes de los clientes: dejan de seguir
    def client(self):
        self.stop_tracking()
        self.client_t = time.monotonic()

    def set_pos(self, az, el):
        self.client()
        return self._inner.set_pos(az, el)

    def set_az(self, az):
        self.client()
        return self._inner.set_az(az)

    def stop(self):
        self.client()
        return self._inner.stop()

    def stop_az(self):
        self.client()
        return self._inner.stop_az()

    def park(self):
        self.client()
        return self._inner.park()

    def move(self, *a, **k):
        self.client()
        return self._inner.move(*a, **k)
