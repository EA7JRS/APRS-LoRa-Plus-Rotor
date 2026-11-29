# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""AIS: lo justo para la lista de barcos y para seguir uno (como el lector AIS del nucleo del plotter en las placas).

Sentencias !AIVDM / !AIVDO (varias partes), carga de 6 bits (ITU-R M.1371): posiciones de clase A (1, 2, 3), de clase B
(18, 19), de largo alcance (27), SAR en vuelo (9, con altitud) y nombres (5, 19, 24 A)."""

from __future__ import annotations


def _bits(payload: str, fill: int) -> str:
    out = []
    for ch in payload:
        v = ord(ch) - 48
        if v > 40:
            v -= 8
        if v < 0 or v > 63:
            return ""
        out.append(format(v, "06b"))
    b = "".join(out)
    return b[:len(b) - fill] if fill else b


def _u(b: str, i: int, n: int) -> int | None:
    return int(b[i:i + n], 2) if len(b) >= i + n else None


def _s(b: str, i: int, n: int) -> int | None:
    v = _u(b, i, n)
    if v is None:
        return None
    return v - (1 << n) if v & (1 << (n - 1)) else v


def _text(b: str, i: int, n: int) -> str:
    out = []
    for k in range(i, min(i + n, len(b) - 5), 6):
        c = int(b[k:k + 6], 2)
        out.append(chr(c + 64) if c < 32 else chr(c))
    return "".join(out).replace("@", " ").strip()


def _ll(b: str, ilon: int, ilat: int, nlon: int, nlat: int, div: float):
    lo, la = _s(b, ilon, nlon), _s(b, ilat, nlat)
    if lo is None or la is None:
        return None, None
    lo, la = lo / div, la / div
    if abs(la) > 90 or abs(lo) > 180:                 # 91 / 181 = sin posicion
        return None, None
    return la, lo


def checksum_ok(line: str) -> bool:
    if "*" not in line:
        return True
    body, cs = line[1:].split("*", 1)
    x = 0
    for ch in body:
        x ^= ord(ch)
    try:
        return x == int(cs[:2], 16)
    except ValueError:
        return False


class Decoder:
    """feed(linea) -> dict {mmsi, name, lat, lon, alt, own} o None. Junta las sentencias de varias partes."""

    def __init__(self):
        self._parts: dict = {}

    def feed(self, line: str):
        line = line.strip()
        i = line.find("!")
        if i < 0:
            return None
        line = line[i:]
        if not (line.startswith("!AIVDM") or line.startswith("!AIVDO")) or not checksum_ok(line):
            return None
        f = line.split("*")[0].split(",")
        if len(f) < 7:
            return None
        try:
            total, num = int(f[1]), int(f[2])
            fill = int(f[6] or 0)
        except ValueError:
            return None
        payload = f[5]
        if total > 1:
            key = (f[3], f[4], total)
            got = self._parts.setdefault(key, {})
            got[num] = payload
            if len(self._parts) > 16:
                self._parts.pop(next(iter(self._parts)))
            if len(got) < total:
                return None
            payload = "".join(got[k] for k in sorted(got))
            del self._parts[key]
        r = decode(_bits(payload, fill))
        if r is not None:
            r["own"] = line.startswith("!AIVDO")
        return r


def decode(b: str):
    t = _u(b, 0, 6)
    mmsi = _u(b, 8, 30)
    if t is None or not mmsi:
        return None
    r = {"type": t, "mmsi": mmsi, "name": "", "lat": None, "lon": None, "alt": None}
    if t in (1, 2, 3):
        r["lat"], r["lon"] = _ll(b, 61, 89, 28, 27, 600000.0)
    elif t == 18:
        r["lat"], r["lon"] = _ll(b, 57, 85, 28, 27, 600000.0)
    elif t == 19:
        r["lat"], r["lon"] = _ll(b, 57, 85, 28, 27, 600000.0)
        r["name"] = _text(b, 143, 120)
    elif t == 9:
        r["lat"], r["lon"] = _ll(b, 61, 89, 28, 27, 600000.0)
        a = _u(b, 38, 12)
        r["alt"] = float(a) if a is not None and a < 4095 else None
    elif t == 27:
        r["lat"], r["lon"] = _ll(b, 44, 62, 18, 17, 600.0)
    elif t == 5:
        r["name"] = _text(b, 112, 120)
    elif t == 24:
        if _u(b, 38, 2) != 0:
            return None                                # parte B: tipo y medidas, sin nombre
        r["name"] = _text(b, 40, 120)
    else:
        return None
    return r


def parse_json(line: str):
    """AIS ya decodificado: una linea JSON_FULL de AIS-catcher (campos de gpsdecode) -> como Decoder.feed, o None."""
    import json
    try:
        d = json.loads(line)
    except ValueError:
        return None
    if not isinstance(d, dict) or not isinstance(d.get("mmsi"), int) or not d["mmsi"]:
        return None
    r = {"type": d.get("type"), "mmsi": d["mmsi"], "name": "", "lat": None, "lon": None, "alt": None, "own": False}
    la, lo = d.get("lat"), d.get("lon")
    if isinstance(la, (int, float)) and isinstance(lo, (int, float)):
        if d.get("scaled") is False:                # sin escalar: 1/10000 de minuto
            la, lo = la / 600000.0, lo / 600000.0
        if abs(la) <= 90 and abs(lo) <= 180:        # 91 / 181 = sin posicion
            r["lat"], r["lon"] = float(la), float(lo)
    if isinstance(d.get("shipname"), str):
        r["name"] = d["shipname"].replace("@", " ").strip()
    if d.get("type") == 9 and isinstance(d.get("alt"), int) and d["alt"] < 4095:
        r["alt"] = float(d["alt"])
    return r if (r["lat"] is not None or r["name"]) else None
