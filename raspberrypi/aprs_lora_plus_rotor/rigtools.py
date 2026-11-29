# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Bandas y memorias de la emisora, barrido de señal / auto-pico con el S-meter y balizas IBP del NCDXF / IARU, como
rc_rigmem.h, rc_sweep.h y rc_ibp.h del firmware (mismos valores de prueba)."""

from __future__ import annotations

import math

# --------------------------------------------------------------------------------------------------------------- bandas
BANDS = [
    ("160m", 1800000, 2000000, 1840000, "LSB"), ("80m", 3500000, 4000000, 3700000, "LSB"),
    ("60m", 5250000, 5450000, 5357000, "USB"), ("40m", 7000000, 7300000, 7100000, "LSB"),
    ("30m", 10100000, 10150000, 10116000, "CW"), ("20m", 14000000, 14350000, 14200000, "USB"),
    ("17m", 18068000, 18168000, 18130000, "USB"), ("15m", 21000000, 21450000, 21200000, "USB"),
    ("12m", 24890000, 24990000, 24940000, "USB"), ("10m", 28000000, 29700000, 28500000, "USB"),
    ("6m", 50000000, 54000000, 50150000, "USB"), ("4m", 70000000, 70500000, 70200000, "USB"),
    ("2m", 144000000, 148000000, 145500000, "FM"), ("70cm", 420000000, 450000000, 433500000, "FM"),
    ("23cm", 1240000000, 1300000000, 1296200000, "USB"),
]
BAND_NAMES = [b[0] for b in BANDS]


def band_of(hz: int) -> int:
    for i, b in enumerate(BANDS):
        if b[1] <= (hz or 0) <= b[2]:
            return i
    return -1


def band_by_name(n: str) -> int:
    return BAND_NAMES.index(n) if n in BAND_NAMES else -1


class RigMemory:
    MAX = 20

    def __init__(self):
        self.last_f = [0] * len(BANDS)
        self.last_m = [""] * len(BANDS)
        self.mem: list[dict] = []              # {"n","f","m","tf","t"(décimas de Hz)}
        self.dirty = False

    def note(self, st) -> None:
        if not st.link or not st.freq or st.ptt:
            return
        b = band_of(st.freq)
        if b < 0:
            return
        self.last_f[b] = st.freq
        if st.mode:
            self.last_m[b] = st.mode

    def goto_band(self, b: int, rig) -> bool:
        if not 0 <= b < len(BANDS):
            return False
        self.note(rig.st)
        f = self.last_f[b] or BANDS[b][3]
        m = self.last_m[b] or BANDS[b][4]
        ok = rig.set_freq(f) is not False
        if m:
            ok &= rig.set_mode(m) is not False
        self.last_f[b], self.last_m[b] = f, m
        self.dirty = True
        return ok

    @staticmethod
    def default_name(f: int) -> str:
        return f"{f / 1e6:.4f}"

    def save(self, i: int, name: str, st) -> bool:
        if not st.freq:
            return False
        r = {"n": (name or self.default_name(st.freq))[:16], "f": st.freq, "m": st.mode, "tf": st.tx_freq if st.split and st.tx_freq else 0,
             "t": st.tone}
        if i < 0 or i >= len(self.mem):
            if len(self.mem) >= self.MAX:
                return False
            self.mem.append(r)
        else:
            self.mem[i] = r
        self.dirty = True
        return True

    def recall(self, i: int, rig) -> bool:
        if not 0 <= i < len(self.mem):
            return False
        r = self.mem[i]
        ok = rig.set_freq(r["f"]) is not False
        if r.get("m"):
            ok &= rig.set_mode(r["m"]) is not False
        if r.get("tf"):
            rig.set_tx_freq(r["tf"])
            rig.set_split(True)
        else:
            rig.set_split(False)
        rig.set_tone(r.get("t", 0))
        return ok

    def remove(self, i: int) -> bool:
        if not 0 <= i < len(self.mem):
            return False
        del self.mem[i]
        self.dirty = True
        return True

    def to_cfg(self, cat: dict) -> None:
        cat["bands"] = {BANDS[i][0]: [self.last_f[i], self.last_m[i]] for i in range(len(BANDS)) if self.last_f[i]}
        cat["mem"] = [{k: v for k, v in (("n", r["n"]), ("f", r["f"]), ("m", r["m"]), ("tf", r.get("tf")),
                                         ("t", r["t"] / 10 if r.get("t") else 0)) if v} for r in self.mem]

    def from_cfg(self, cat: dict) -> None:
        b = cat.get("bands")
        if isinstance(b, dict):
            for i, bd in enumerate(BANDS):
                a = b.get(bd[0])
                if isinstance(a, list) and a and isinstance(a[0], (int, float)) and band_of(round(a[0])) == i:
                    self.last_f[i] = round(a[0])
                    self.last_m[i] = str(a[1]) if len(a) > 1 else ""
        m = cat.get("mem")
        if isinstance(m, list):
            self.mem = []
            for o in m:
                if len(self.mem) >= self.MAX or not isinstance(o, dict):
                    break
                f, tf, t = o.get("f"), o.get("tf") or 0, o.get("t") or 0
                if not isinstance(f, (int, float)) or not 0 < f < 1e11:
                    continue
                f = round(f)
                self.mem.append({"n": str(o.get("n") or self.default_name(f)), "f": f, "m": str(o.get("m") or ""),
                                 "tf": round(tf) if isinstance(tf, (int, float)) and 0 < tf < 1e11 else 0,
                                 "t": round(t * 10) if isinstance(t, (int, float)) and 0 < t <= 260 else 0})

    def event(self, st) -> dict:
        d = {"e": "mem", "l": [{k: v for k, v in (("n", r["n"]), ("f", r["f"]), ("m", r["m"]), ("tf", r.get("tf")),
                                                  ("t", r["t"] / 10 if r.get("t") else 0)) if v} for r in self.mem],
             "bands": BAND_NAMES}
        b = band_of(st.freq) if st else -1
        if b >= 0:
            d["b"] = BANDS[b][0]
        return d


# --------------------------------------------------------------------------------------------------------------- barrido
def _norm(a: float) -> float:
    return a % 360.0


def _ang_diff(a: float, b: float) -> float:
    d = abs(_norm(a) - _norm(b)) % 360.0
    return 360.0 - d if d > 180 else d


class SignalSweep:
    """Barrido de acimut midiendo el S-meter (dB sobre S9) en cada punto; peak = auto-pico (termina apuntando al máximo)."""
    NONE, AIM, DONE = 0, 1, 2
    GO, WAIT, SETTLE, SAMPLE, FINAL = range(5)

    def __init__(self):
        self.tol, self.settle, self.sample, self.timeout = 1.5, 0.8, 1.5, 60.0
        self.pts: list[list] = []
        self.running = self.done = self.peak = False
        self.i, self.step, self.el = 0, 5.0, 0.0
        self.best_az = self.best_db = None
        self._ph, self._t0, self._sum, self._n = self.GO, 0.0, 0.0, 0

    def start(self, frm: float, to: float, step: float, el: float, peak: bool, now: float) -> str:
        if not 0.5 <= step <= 45:
            return "step 0.5-45"
        if not to > frm or to - frm > 450:
            return "from < to (max 450)"
        n = int(math.floor((to - frm) / step + 1e-9)) + 1
        if not 3 <= n <= 400:
            return "3-400 points"
        self.pts = [[frm + i * step, None] for i in range(n)]
        self.step, self.el, self.peak, self.i = step, el, peak, 0
        self._ph, self._t0, self.running, self.done = self.GO, now, True, False
        self.best_az = self.best_db = None
        return ""

    def stop(self):
        self.running = False

    def target(self):
        return self.pts[self.i][0] if self.running and self.i < len(self.pts) else None

    def _next(self, now):
        self.i += 1
        self._t0 = now
        if self.i < len(self.pts):
            self._ph = self.GO
        else:
            self._ph, self.i = self.FINAL, len(self.pts) - 1

    def tick(self, now: float, cur_az: float, moving: bool, level):
        """(acción, az, el); AIM: mandar el rotor ahí."""
        if not self.running:
            return self.NONE, None, None
        p = self._ph
        if p == self.GO:
            self._ph, self._t0 = self.WAIT, now
            return self.AIM, _norm(self.pts[self.i][0]), self.el
        if p == self.WAIT:
            if not moving and _ang_diff(cur_az, self.pts[self.i][0]) <= self.tol:
                self._ph, self._t0 = self.SETTLE, now
            elif now - self._t0 > self.timeout:
                self._next(now)
        elif p == self.SETTLE:
            if now - self._t0 >= self.settle:
                self._ph, self._t0, self._sum, self._n = self.SAMPLE, now, 0.0, 0
        elif p == self.SAMPLE:
            if level is not None:
                self._sum += level
                self._n += 1
            if now - self._t0 >= self.sample:
                if self._n:
                    self.pts[self.i][1] = self._sum / self._n
                self._next(now)
        elif p == self.FINAL:
            self.running, self.done = False, True
            self.find_best()
            if self.peak and self.best_az is not None:
                return self.AIM, _norm(self.best_az), self.el
            return self.DONE, None, None
        return self.NONE, None, None

    def find_best(self):
        k = -1
        for i, (_, db) in enumerate(self.pts):
            if db is not None and (k < 0 or db > self.pts[k][1]):
                k = i
        if k < 0:
            self.best_az = self.best_db = None
            return
        self.best_az, self.best_db = self.pts[k][0], self.pts[k][1]
        if 0 < k < len(self.pts) - 1 and self.pts[k - 1][1] is not None and self.pts[k + 1][1] is not None:
            a, b, c = self.pts[k - 1][1], self.pts[k][1], self.pts[k + 1][1]
            den = a - 2 * b + c
            if den < -1e-9:
                d = 0.5 * (a - c) / den
                if abs(d) <= 0.5:
                    self.best_az, self.best_db = self.pts[k][0] + d * self.step, b - 0.25 * (a - c) * d

    def csv(self, stamp: str) -> str:
        return "utc,az,db\n" + "".join(f"{stamp},{a:.1f},{'' if d is None else f'{d:.1f}'}\n" for a, d in self.pts)

    def info(self, points: bool) -> dict:
        d = {"run": self.running, "i": self.i, "n": len(self.pts)}
        if self.running:
            d["az"] = round(self.target(), 1)
        if self.done and self.best_az is not None:
            d["best"], d["db"] = round(self.best_az, 1), round(self.best_db, 1)
        if points:
            d["pts"] = [[round(a, 1), None if v is None else round(v, 1)] for a, v in self.pts]
        return d

    def peak_info(self) -> dict:
        d = {"running": self.running, "n": self.i + (1 if self.done else 0), "done": self.done}
        if self.done:
            if self.best_az is not None:
                c = (self.pts[0][0] + self.pts[-1][0]) / 2
                d["daz"], d["del"] = round(self.best_az - c, 1), 0
            else:
                d["err"] = "sin S-meter"
        return d


# --------------------------------------------------------------------------------------------------------------- IBP
BEACONS = [("4U1UN", "FN30as", "New York"), ("VE8AT", "CP38gh", "Inuvik"), ("W6WX", "CM97bd", "Mt. Umunhum"),
           ("KH6RS", "BL10ts", "Maui"), ("ZL6B", "RE78tw", "Masterton"), ("VK6RBP", "OF87av", "Rolystone"),
           ("JA2IGY", "PM84jk", "Mt. Asama"), ("RR9O", "NO14kx", "Novosibirsk"), ("VR2B", "OL72bg", "Hong Kong"),
           ("4S7B", "MJ96wv", "Colombo"), ("ZS6DN", "KG33xi", "Pretoria"), ("5Z4B", "KI88hr", "Kikuyu"),
           ("4X6TU", "KM72jb", "Tel Aviv"), ("OH2B", "KP20eh", "Lohja"), ("CS3B", "IM12jt", "Madeira"),
           ("LU4AA", "GF05tj", "Buenos Aires"), ("OA4B", "FH17mw", "Lima"), ("YV5B", "FK60nd", "Caracas")]
IBP_BANDS = [(14100, "20m", 0), (18110, "17m", 17), (21150, "15m", 16), (24930, "12m", 15), (28200, "10m", 14)]


def ibp_band_of(hz: int) -> int:
    for i, (k, _, _) in enumerate(IBP_BANDS):
        if abs((hz or 0) - k * 1000) <= 3000:
            return i
    return -1


def ibp_slot(t: float) -> int:
    return int((int(t) % 86400) % 180 // 10)


def ibp_left(t: float) -> int:
    return 10 - (int(t) % 86400) % 10


def ibp_on_air(band: int, t: float) -> int:
    return (ibp_slot(t) + IBP_BANDS[band][2]) % 18


def locator(g: str):
    if len(g) not in (4, 6):
        return None
    A, B = ord(g[0].upper()) - 65, ord(g[1].upper()) - 65
    if not (0 <= A <= 17 and 0 <= B <= 17 and g[2].isdigit() and g[3].isdigit()):
        return None
    lon, lat = -180 + A * 20 + int(g[2]) * 2, -90 + B * 10 + int(g[3])
    if len(g) == 6:
        e, f = ord(g[4].lower()) - 97, ord(g[5].lower()) - 97
        if not (0 <= e <= 23 and 0 <= f <= 23):
            return None
        return lat + f / 24 + 0.5 / 24, lon + e * 2 / 24 + 1 / 24
    return lat + 0.5, lon + 1


def bearing(lat1, lon1, lat2, lon2):
    k = math.pi / 180
    p1, p2, dl = lat1 * k, lat2 * k, (lon2 - lon1) * k
    az = (math.atan2(math.sin(dl) * math.cos(p2), math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl)) / k + 360) % 360
    a = math.sin((p2 - p1) / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return az, 6371.0 * 2 * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def ibp_aim(band: int, t: float, lat: float, lon: float, long_path: bool):
    """(acimut, km, índice de la baliza) o None."""
    if not 0 <= band <= 4:
        return None
    b = ibp_on_air(band, t)
    ll = locator(BEACONS[b][1])
    if ll is None:
        return None
    az, km = bearing(lat, lon, ll[0], ll[1])
    if long_path:
        az, km = (az + 180) % 360, 40030.0 - km
    return az, km, b
