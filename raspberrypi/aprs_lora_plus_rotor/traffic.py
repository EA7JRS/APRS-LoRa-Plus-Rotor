# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Receptores de trafico en la red y aprs.fi, para las listas de los botones APRS / AIS / ADS-B (como src/traffic.cpp y
src/aprsfi.cpp de las placas).

- AIS: NMEA !AIVDM o JSON ya decodificado (JSON_FULL de AIS-catcher) de AIS-catcher, AIS dispatcher (AISHub), OpenCPN... por TCP (cliente de ais.host:ais.port) o por UDP
  (escucha en ais.udp).
- ADS-B: SBS-1 / BaseStation (30003) de fr24feed (Flightradar24), dump1090, readsb... por TCP (adsb.host:adsb.port).
- aprs.fi: ultima posicion de uno o varios indicativos con la clave de su API (aprsfi.key). Solo por indicativo.
Solo biblioteca estandar."""

from __future__ import annotations

import asyncio
import json
import logging
import urllib.parse
import urllib.request

from . import __version__
from .ais import Decoder, parse_json

log = logging.getLogger("traffic")

APRSFI_URL = "https://api.aprs.fi/api/get"


def parse_aprsfi(doc: dict) -> tuple[list, str]:
    """Respuesta de aprs.fi -> ([(call, lat, lon, alt|None, t, sym)], error)."""
    if doc.get("result") != "ok":
        return [], "aprs.fi: " + str(doc.get("description", "error"))
    out = []
    for e in doc.get("entries", []) or []:
        try:
            la, lo = float(e.get("lat", 0)), float(e.get("lng", 0))
        except (TypeError, ValueError):
            continue
        if not e.get("name") or (la == 0 and lo == 0):
            continue
        alt = e.get("altitude")
        try:
            alt = float(alt) if alt not in (None, "") else None
        except (TypeError, ValueError):
            alt = None
        try:
            t = float(e.get("lasttime") or e.get("time") or 0)
        except (TypeError, ValueError):
            t = 0.0
        out.append((str(e["name"]).upper(), la, lo, alt, t, str(e.get("symbol", "") or "")))
    return out, ""


def clean_query(q: str) -> str:
    w = "".join(ch for ch in (q or "").upper() if ch != " ")
    if not w or len(w) > 200 or any(not (ch.isalnum() or ch in "-,/") for ch in w):
        return ""
    return w


class Traffic:
    def __init__(self, cfg: dict, on_ais, on_sbs, on_aprs):
        self.cfg = cfg                  # config entera (ais, adsb, aprsfi)
        self.on_ais, self.on_sbs, self.on_aprs = on_ais, on_sbs, on_aprs
        self.dec_tcp, self.dec_udp, self.dec_lan = Decoder(), Decoder(), Decoder()
        self.ais_up = self.adsb_up = False
        self.ais_lines = self.adsb_lines = 0
        self.fi = {"busy": False, "q": "", "found": None, "err": ""}

    # --- AIS -------------------------------------------------------------------------------------
    def ais_line(self, line: str, dec: Decoder | None = None):
        r = parse_json(line) if line[:1] == "{" else (dec or self.dec_lan).feed(line)   # JSON_FULL de AIS-catcher o NMEA
        if r and not r["own"]:
            self.on_ais(r["mmsi"], r["name"], r["lat"], r["lon"], r["alt"])

    async def _lines(self, host: str, port: int, what: str, on_line):
        while True:
            try:
                reader, writer = await asyncio.wait_for(asyncio.open_connection(host, port), 5)
                log.info("%s: conectado a %s:%d", what, host, port)
                setattr(self, what + "_up", True)
                while line := await reader.readline():
                    setattr(self, what + "_lines", getattr(self, what + "_lines") + 1)
                    on_line(line.decode("ascii", "replace").strip())
                writer.close()
            except (OSError, asyncio.TimeoutError) as e:
                log.debug("%s: %s", what, e)
            setattr(self, what + "_up", False)
            await asyncio.sleep(10)

    async def run(self):
        a, b = self.cfg["ais"], self.cfg["adsb"]
        if a["host"]:
            asyncio.create_task(self._lines(a["host"], int(a["port"]), "ais", lambda l: self.ais_line(l, self.dec_tcp)))
        if int(a["udp"]) > 0:
            tr = self

            class _Udp(asyncio.DatagramProtocol):
                def datagram_received(self, data, addr):
                    for line in data.decode("ascii", "replace").splitlines():
                        tr.ais_lines += 1
                        tr.ais_line(line, tr.dec_udp)
            try:
                await asyncio.get_running_loop().create_datagram_endpoint(_Udp, local_addr=("0.0.0.0", int(a["udp"])))
                log.info("AIS: escuchando UDP %d", int(a["udp"]))
            except OSError as e:
                log.warning("AIS: UDP %d: %s", int(a["udp"]), e)
        if b["host"]:
            asyncio.create_task(self._lines(b["host"], int(b["port"]), "adsb", self.on_sbs))

    # --- aprs.fi ---------------------------------------------------------------------------------
    def aprsfi(self, q: str) -> str:
        key = self.cfg["aprsfi"]["key"]
        if not key:
            return "no aprsfi.key"
        if self.fi["busy"]:
            return "busy"
        w = clean_query(q)
        if not w:
            return "q"
        self.fi.update(busy=True, q=w, found=None, err="")
        asyncio.get_running_loop().create_task(self._fetch(w, key))
        return ""

    async def _fetch(self, q: str, key: str):
        url = APRSFI_URL + "?" + urllib.parse.urlencode({"name": q, "what": "loc", "apikey": key, "format": "json"})

        def get():
            req = urllib.request.Request(url, headers={"User-Agent": "APRS-LoRa-Plus-Rotor/" + __version__ + " (+https://github.com/EA7JRS)"})
            with urllib.request.urlopen(req, timeout=10) as r:
                return json.loads(r.read().decode("utf-8", "replace"))
        try:
            doc = await asyncio.get_running_loop().run_in_executor(None, get)
            hits, err = parse_aprsfi(doc)
        except Exception as e:                       # red, HTTP o JSON
            hits, err = [], "aprs.fi: " + str(e)
        for h in hits:
            self.on_aprs(*h)
        self.fi.update(busy=False, found=None if err else len(hits), err=err)
        log.info("aprs.fi: %s -> %s", q, err or len(hits))

    def info(self, d: dict):
        a, b = self.cfg["ais"], self.cfg["adsb"]
        if a["host"] or int(a["udp"]) > 0:
            x = d["ais"] = {"lines": self.ais_lines}
            if a["host"]:
                x["host"], x["up"] = "%s:%d" % (a["host"], int(a["port"])), self.ais_up
            if int(a["udp"]) > 0:
                x["udp"] = int(a["udp"])
        if b["host"]:
            d["adsb"] = {"host": "%s:%d" % (b["host"], int(b["port"])), "up": self.adsb_up, "lines": self.adsb_lines}
        if self.cfg["aprsfi"]["key"]:
            f = {"busy": self.fi["busy"]}
            if self.fi["q"]:
                f["q"] = self.fi["q"]
            if self.fi["found"] is not None:
                f["found"] = self.fi["found"]
            if self.fi["err"]:
                f["err"] = self.fi["err"]
            d["aprsfi"] = f


