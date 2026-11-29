# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Globos estratosfericos (HAB) por sus balizas APRS, como lib/RotorCore/src/rc_hab.h del firmware.

Tambien los otros objetivos moviles: estacion APRS, barco (AIS) y avion (ADS-B), y las listas para elegirlos.

Posiciones del globo: las tramas que oye la caja (TNC KISS) y las que manda la app (orden "hab"). Con hab.auto, al oir
un globo (simbolo /O, SSID -11 o por encima de hab.autoAlt sin ser un avion) el rotor lo sigue si esta libre. Entre
balizas se estima donde esta con la velocidad horizontal y vertical de las dos ultimas (como mucho predictS)."""

from __future__ import annotations

import math

R_EARTH = 6371000.0


def _upper(s: str) -> str:
    return (s or "").strip().upper()


def call_match(src: str, want: str) -> bool:
    if not want:
        return False
    s, w = _upper(src), _upper(want)
    return s == w if "-" in w else s.split("-")[0] == w


def comment_alt(c: str):
    """Altitud «/A=nnnnnn» (pies) -> metros, o None."""
    i = c.find("/A=")
    if i < 0:
        return None
    j = i + 3
    k = j + (1 if j < len(c) and c[j] == "-" else 0)
    while k < len(c) and c[k].isdigit():
        k += 1
    if k - j < 6:
        return None
    return int(c[j:k]) * 0.3048


class Pos:
    def __init__(self):
        self.src = ""
        self.lat = self.lon = 0.0
        self.alt = None
        self.table = self.sym = ""


def parse(frame: str) -> Pos | None:
    """Cualquier trama TNC2 con posicion (sin comprimir o comprimida; ! = / @), con simbolo y altitud si la lleva."""
    if frame[:3] == "<\xff\x01":
        frame = frame[3:]
    gt, colon = frame.find(">"), frame.find(":")
    if gt < 0 or colon < 0 or gt > colon:
        return None
    o = Pos()
    o.src = _upper(frame[:gt])
    p = frame[colon + 1:].rstrip("\r\n")
    if not p:
        return None
    if p[0] in "!=":
        b = p[1:]
    elif p[0] in "/@":
        b = p[8:]
    else:
        return None
    if len(b) < 13:
        return None
    try:
        if b[0].isdigit():
            if len(b) < 19 or b[4] != "." or b[14] != ".":
                return None
            la = int(b[0:2]) + float(b[2:7]) / 60.0
            lo = int(b[9:12]) + float(b[12:17]) / 60.0
            if b[7] not in "NnSs" or b[17] not in "EeWw":
                return None
            o.lat = -la if b[7] in "Ss" else la
            o.lon = -lo if b[17] in "Ww" else lo
            o.table, o.sym = b[8], b[18]
            o.alt = comment_alt(b[19:])
        else:
            if any(not 33 <= ord(ch) <= 124 for ch in b[1:9]):
                return None

            def b91(s):
                v = 0
                for ch in s:
                    v = v * 91 + ord(ch) - 33
                return v
            o.lat = 90.0 - b91(b[1:5]) / 380926.0
            o.lon = -180.0 + b91(b[5:9]) / 190463.0
            o.table, o.sym = b[0], b[9]
            c, s, ty = ord(b[10]) - 33, ord(b[11]) - 33, ord(b[12]) - 33
            if b[10] != " " and c >= 0 and (ty >> 3) & 3 == 2:
                o.alt = 1.002 ** (c * 91 + s) * 0.3048
            ca = comment_alt(b[13:])
            if ca is not None:
                o.alt = ca
    except ValueError:
        return None
    if not (-90 <= o.lat <= 90 and -180 <= o.lon <= 180) or (o.lat == 0 and o.lon == 0):
        return None
    return o


def is_balloon(o: Pos, min_alt: float) -> bool:
    if o.table == "/" and o.sym == "O":
        return True
    if "-" in o.src and o.src.split("-", 1)[1] == "11":
        return True
    plane = (o.sym == "^" and o.table in "/\\") or (o.table == "/" and o.sym in "'X")
    return min_alt > 0 and o.alt is not None and o.alt >= min_alt and not plane


def azel(la1, lo1, h1, la2, lo2, h2):
    """Acimut, elevacion (grados) y distancia (m), con la caida por la curvatura (como rc_hab.h y geo.azel)."""
    r = math.pi / 180.0
    p1, p2, dl = la1 * r, la2 * r, (lo2 - lo1) * r
    a = math.sin((p2 - p1) / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    d = 2 * R_EARTH * math.atan2(math.sqrt(a), math.sqrt(1 - a))
    az = math.degrees(math.atan2(math.sin(dl) * math.cos(p2), math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl))) % 360.0
    drop = d * d / (2 * R_EARTH)
    el = math.degrees(math.atan2((h2 - h1) - drop, d)) if d > 0 else (90.0 if h2 > h1 else 0.0)
    return az, el, d


def _adiff(a, b):
    d = (b - a) % 360.0
    return d - 360.0 if d > 180.0 else d


class MoveTarget:
    """Objetivo movil: estacion APRS, globo, barco (AIS) o avion (ADS-B). call = lo que se sigue (indicativo, MMSI o
    nombre del barco, direccion ICAO o vuelo)."""

    def __init__(self, kind: str = "aprs", cfg: dict | None = None):
        cfg = cfg or {}
        self.kind = kind
        self.call = str(cfg.get("call", "") or "")
        self.name = ""
        self.predict_s = float(cfg.get("predictS", 120))
        self.max_age_s = float(cfg.get("maxAgeS", 1800))
        self.last = None          # (lat, lon, alt|None, t)
        self.prev = None
        self.src = ""
        self.dist = 0.0
        self.now = 0.0

    def set_call(self, c: str):
        if _upper(c) != _upper(self.call):
            self.call, self.name, self.last, self.prev = c, "", None, None

    def matches(self, key: str, alt: str = "") -> bool:
        if not self.call:
            return False
        if self.kind in ("hab", "aprs"):
            return call_match(key, self.call)
        w = _upper(self.call)
        return (bool(key) and _upper(key) == w) or (bool(alt) and _upper(alt) == w)

    @property
    def have(self) -> bool:
        return self.last is not None

    def fix(self, lat, lon, alt, t, src=""):
        if self.last and t <= self.last[3] and (t == self.last[3] or t < self.last[3] - 60):
            return
        alt = alt if alt is not None else (self.last[2] if self.last else None)
        self.prev, self.last, self.src = self.last, (float(lat), float(lon), alt, float(t)), src

    def on_aprs(self, frame: str, t: float, src: str = "aprs") -> int:
        o = parse(frame)
        if o is None or not self.call or not call_match(o.src, self.call):
            return 0
        self.fix(o.lat, o.lon, o.alt, t, src)
        return 1

    def estimate(self, now: float):
        if not self.last or now - self.last[3] > self.max_age_s:
            return None
        la, lo, al, t2 = self.last
        al = al or 0.0
        if self.prev:
            dt = t2 - self.prev[3]
            if 1 <= dt <= 900:
                k = max(0.0, min(self.predict_s, now - t2))
                la += (self.last[0] - self.prev[0]) / dt * k
                lo += _adiff(self.prev[1], self.last[1]) / dt * k
                if self.last[2] is not None and self.prev[2] is not None:
                    al += (self.last[2] - self.prev[2]) / dt * k
        return la, lo, al

    def climb(self):
        if not self.last or not self.prev or self.last[2] is None or self.prev[2] is None:
            return None
        dt = self.last[3] - self.prev[3]
        return (self.last[2] - self.prev[2]) / dt if dt > 0 else None

    def position(self, lat, lon, alt, now):
        """(az, el) desde la estacion o None (sin posicion o vieja)."""
        self.now = now
        e = self.estimate(now)
        if e is None:
            return None
        az, el, self.dist = azel(lat, lon, alt, e[0], e[1], e[2])
        return az, el

    def info(self, d: dict):
        d["n"] = self.call
        if self.name and _upper(self.name) != _upper(self.call):
            d["name"] = self.name
        if not self.last:
            d["wait"] = "fix"
            return
        d["km"] = round(self.dist / 1000.0, 1)
        if self.last[2] is not None:
            d["alt"] = int(round(self.last[2]))
        v = self.climb()
        if v is not None:
            d["vr"] = round(v, 1)
        d["age"] = int(self.now - self.last[3])
        if self.now - self.last[3] > self.max_age_s:
            d["wait"] = "old"
        d["lat"], d["lon"] = round(self.last[0], 5), round(self.last[1], 5)
        if self.src:
            d["src"] = self.src


class HabTarget(MoveTarget):
    def __init__(self, cfg: dict | None = None):
        super().__init__("hab", cfg)
        cfg = cfg or {}
        self.auto = bool(cfg.get("auto", True))
        self.auto_alt = float(cfg.get("autoAlt", 6000))

    def on_frame(self, frame: str, t: float, src: str = "aprs") -> int:
        """1 = posicion del globo que se sigue; 2 = globo nuevo detectado (pasa a ser este); 0 = nada."""
        o = parse(frame)
        if o is None:
            return 0
        if self.call and call_match(o.src, self.call):
            self.fix(o.lat, o.lon, o.alt, t, src)
            return 1
        if not self.auto or not is_balloon(o, self.auto_alt):
            return 0
        if self.call and self.last and t - self.last[3] <= self.max_age_s:
            return 0
        self.call, self.name, self.last, self.prev = o.src, "", None, None
        self.fix(o.lat, o.lon, o.alt, t, src)
        return 2


def sbs_parse(line: str):
    """Linea SBS-1 / BaseStation (fr24feed, dump1090, readsb: puerto 30003) -> dict hex, flight, lat, lon, alt (m) o None."""
    if not line.startswith("MSG,"):
        return None
    f = line.rstrip("\r\n").split(",")
    if len(f) < 16 or not f[4].strip():
        return None

    def num(x):
        try:
            return float(x)
        except ValueError:
            return None
    alt = num(f[11]) if f[11].strip() else None
    la = num(f[14]) if f[14].strip() else None
    lo = num(f[15]) if f[15].strip() else None
    return {"hex": f[4].strip().upper(), "flight": f[10].strip(), "alt": alt * 0.3048 if alt is not None else None,
            "lat": la if lo is not None else None, "lon": lo if la is not None else None}


class TrafficTarget(MoveTarget):
    """Barco (AIS: por MMSI o nombre) o avion (ADS-B: por direccion ICAO o vuelo)."""

    def __init__(self, kind: str, cfg: dict | None = None):
        super().__init__(kind, cfg)
        self.hex = ""             # MMSI / ICAO del que se sigue (por si se eligio por nombre)
        self._alt = None

    def set_call(self, c: str):
        if _upper(c) != _upper(self.call):
            self.hex, self._alt = "", None
        super().set_call(c)

    def _mine(self, key: str, nm: str) -> bool:
        if not (self.matches(key, nm) or (self.hex and key == self.hex)):
            return False
        self.hex = key
        if nm:
            self.name = nm.strip()
        return True

    def ais(self, mmsi: int, nm: str, lat, lon, alt, t: float, src: str = "ais") -> bool:
        if not self._mine(str(mmsi), (nm or "").strip()):
            return False
        if lat is not None:
            self.fix(lat, lon, alt, t, src)
        return True

    def sbs(self, m: dict, t: float, src: str = "sbs") -> bool:
        if not self._mine(m["hex"], m["flight"]):
            return False
        if m["alt"] is not None:
            self._alt = m["alt"]
        if m["lat"] is not None:
            self.fix(m["lat"], m["lon"], m["alt"] if m["alt"] is not None else self._alt, t, src)
        return True


class ObjTable:
    """Lo oido de una clase (aprs, ais, adsb) para elegir a quien seguir; como RC::ObjTable del firmware."""

    def __init__(self, cap: int = 100, max_age_s: float = 3600):
        self.cap, self.max_age_s = cap, max_age_s
        self.v: dict[str, dict] = {}

    def up(self, oid: str) -> dict:
        e = self.v.get(oid)
        if e is None:
            if len(self.v) >= self.cap:
                del self.v[min(self.v, key=lambda k: self.v[k]["t"])]
            e = self.v[oid] = {"id": oid, "name": "", "src": "", "lat": None, "lon": None, "alt": None, "t": 0, "sym": ""}
        return e

    def pos(self, oid: str, lat, lon, alt, t, src: str = ""):
        e = self.up(oid)
        e["lat"], e["lon"], e["t"], e["src"] = float(lat), float(lon), float(t), src
        if alt is not None:
            e["alt"] = float(alt)

    def best(self, m: MoveTarget):
        """La entrada mas reciente con posicion que es el objetivo m."""
        b = None
        for e in self.v.values():
            if e["lat"] is not None and m.matches(e["id"], e["name"]) and (b is None or e["t"] > b["t"]):
                b = e
        return b

    def list(self, st, now: float, maxn: int = 50) -> list:
        """[id, nombre, lat, lon, alt, s, km, az, el, simbolo, origen] por distancia (st = (lat, lon, alt) o None)."""
        rows = []
        for e in self.v.values():
            if e["lat"] is None or now - e["t"] > self.max_age_s:
                continue
            if st:
                az, el, d = azel(st[0], st[1], st[2] or 0.0, e["lat"], e["lon"], e["alt"] or 0.0)
                rows.append((d, e, round(d / 1000.0, 1), round(az, 1), round(el, 1)))
            else:
                rows.append((-e["t"], e, None, None, None))
        rows.sort(key=lambda r: r[0])
        return [[e["id"], e["name"], round(e["lat"], 5), round(e["lon"], 5),
                 int(round(e["alt"])) if e["alt"] is not None else None, int(now - e["t"]), km, az, el, e["sym"], e["src"]]
                for _, e, km, az, el in rows[:maxn]]
