# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Giroscopios junto a la antena, como lib/RotorCore/src/rc_gyro.h y src/gyro.cpp del firmware. Dos sensores lejos de la
Pi: BASE (mastil, fijo al barco) y CABEZA (en la antena, gira con ella).

- Base + compas: rumbo suave y rapido (filtro complementario) y velocidad de giro; HeadingRotor apunta al rumbo de dentro
  de leadMs y como mucho cada 200 ms.
- Cabeza - base: acimut real de la antena; HoldRotor la sujeta contra el viento (pasos perdidos, acople que patina) y da
  el fallo SLIP si no puede.

Llegan por NMEA 2000 (PGN 127257 actitud y 127251 velocidad de giro; SocketCAN, p. ej. can0 de un HAT MCP2515 o un
adaptador USB) o por RS485 Modbus (IMU WitMotion, registros 0x34-0x3F; adaptador USB-RS485). Solo biblioteca estandar."""

from __future__ import annotations

import asyncio
import math
import socket
import struct
import time

from .protocols import ST_MOVING
from .serialport import SerialPort

R2D = 180.0 / math.pi


def wrap360(a: float) -> float:
    return a % 360.0


def ang_diff(a: float, b: float) -> float:
    """Diferencia con signo de a hasta b (-180, 180]."""
    d = (b - a) % 360.0
    return d - 360.0 if d > 180.0 else d


# ---- NMEA 2000 --------------------------------------------------------------------------------------------------------
def n2k_pgn(can_id: int) -> int:
    pf = (can_id >> 16) & 0xFF
    pgn = (can_id >> 8) & 0x3FFFF
    return pgn & 0x3FF00 if pf < 240 else pgn


def n2k_src(can_id: int) -> int:
    return can_id & 0xFF


def n2k_id(pgn: int, src: int, prio: int = 2) -> int:
    return (prio << 26) | (pgn << 8) | src


def parse_127257(d: bytes):
    """(yaw, pitch, roll) en grados; None donde no hay dato."""
    if len(d) < 7:
        return None
    v = struct.unpack_from("<hhh", d, 1)
    return tuple(None if x == 0x7FFF else x * 1e-4 * R2D for x in v)


def parse_127251(d: bytes):
    if len(d) < 5:
        return None
    v = struct.unpack_from("<i", d, 1)[0]
    return None if v == 0x7FFFFFFF else v * 3.125e-8 * R2D


def make_127257(sid: int, yaw, pitch, roll) -> bytes:
    def p(deg):
        if deg is None:
            return 0x7FFF
        r = deg / R2D
        if r > math.pi:
            r -= 2 * math.pi
        return int(round(r * 1e4))
    return struct.pack("<Bhhh", sid, p(yaw), p(pitch), p(roll)) + b"\xff"


def make_127251(sid: int, rate) -> bytes:
    v = 0x7FFFFFFF if rate is None else int(round(rate / R2D / 3.125e-8))
    return struct.pack("<Bi", sid, v) + b"\xff\xff\xff"


# ---- WitMotion por Modbus RTU -------------------------------------------------------------------------------------------
def crc16(b: bytes) -> int:
    c = 0xFFFF
    for x in b:
        c ^= x
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


def wit_request(addr: int) -> bytes:
    q = bytes([addr, 0x03, 0x00, 0x34, 0x00, 12])
    c = crc16(q)
    return q + bytes([c & 0xFF, c >> 8])


WIT_REPLY = 5 + 24


def wit_parse(p: bytes, addr: int):
    """(yaw, pitch, roll, rate) en grados o None si la trama no es de esa direccion o no cuadra."""
    if len(p) < WIT_REPLY or p[0] != addr or p[1] != 0x03 or p[2] != 24:
        return None
    c = crc16(p[:27])
    if p[27] != (c & 0xFF) or p[28] != (c >> 8):
        return None
    r = struct.unpack_from(">12h", p, 3)
    return r[11] / 32768.0 * 180.0, r[10] / 32768.0 * 180.0, r[9] / 32768.0 * 180.0, r[5] / 32768.0 * 2000.0


def wit_reply(addr: int, yaw: float, pitch: float, roll: float, rate: float) -> bytes:
    reg = [0] * 12
    reg[5] = int(round(rate / 2000.0 * 32768.0))
    reg[9] = int(round(roll / 180.0 * 32767.0))
    reg[10] = int(round(pitch / 180.0 * 32767.0))
    y = yaw - 360 if yaw > 180 else yaw
    reg[11] = int(round(y / 180.0 * 32767.0))
    b = bytes([addr, 0x03, 24]) + struct.pack(">12h", *reg)
    c = crc16(b)
    return b + bytes([c & 0xFF, c >> 8])


# ---- Lecturas, montaje y rumbo ----------------------------------------------------------------------------------------
class Sample:
    def __init__(self):
        self.yaw = self.pitch = self.roll = self.rate = None
        self.t = 0.0
        self.n = 0

    def fresh(self, now: float, max_s: float = 1.0) -> bool:
        return self.n > 0 and self.yaw is not None and now - self.t <= max_s


class Mount:
    def __init__(self, sign: int = 1, yaw_off: float = 0.0):
        self.sign, self.yaw_off = sign, yaw_off

    def apply(self, s: Sample, yaw, pitch, roll):
        if yaw is not None:
            s.yaw = wrap360(self.sign * yaw + self.yaw_off)
        if pitch is not None:
            s.pitch = pitch
        if roll is not None:
            s.roll = roll


class HeadingFusion:
    """rumbo = yaw de la base + sesgo; el sesgo va despacio (tau) hacia compas - yaw."""

    def __init__(self, tau_s: float = 20.0):
        self.tau = tau_s
        self._cmp = None
        self._cmp_t = 0.0
        self._yaw = None
        self._t = 0.0
        self.bias = 0.0
        self._rate_f = None
        self._rate_s = None

    def compass(self, hdg: float, now: float):
        self._cmp, self._cmp_t = wrap360(hdg), now

    def _cmp_ok(self, now):
        return self._cmp is not None and now - self._cmp_t <= 3.0

    def base(self, yaw, rate, now: float):
        if yaw is None:
            return
        if self._yaw is not None:
            dt = now - self._t
            if 0 < dt < 2:
                r = ang_diff(self._yaw, yaw) / dt
                self._rate_f = r if self._rate_f is None else self._rate_f + min(1.0, dt / 0.3) * (r - self._rate_f)
                if self._cmp_ok(now):
                    self.bias += min(1.0, dt / self.tau) * ang_diff(self.bias, ang_diff(yaw, self._cmp))
            elif self._cmp_ok(now):
                self.bias = ang_diff(yaw, self._cmp)
        elif self._cmp_ok(now):
            self.bias = ang_diff(yaw, self._cmp)
        self._yaw, self._t = yaw, now
        self._rate_s = rate

    def have(self, now: float, max_s: float = 1.0) -> bool:
        return self._yaw is not None and now - self._t <= max_s

    @property
    def heading(self) -> float:
        return wrap360(self._yaw + self.bias)

    @property
    def rate(self) -> float:
        if self._rate_s is not None:
            return self._rate_s
        return self._rate_f or 0.0

    def predicted(self, lead_s: float) -> float:
        return wrap360(self.heading + self.rate * lead_s)


# ---- Sujetar la antena ------------------------------------------------------------------------------------------------
class HoldRotor:
    """Por dentro de la actitud y por fuera del viento (acimut del rotor). Si la antena se queda a mas de tol del objetivo
    durante settle s con el rotor parado, vuelve a mandar el objetivo mas el patinazo (rotor - giroscopios, hasta max_corr).
    SLIP si el patinazo pasa de max_corr con la antena a mas de slip, o mas de max_push empujes en 30 s."""

    def __init__(self, inner, enabled=False, tol=1.0, max_corr=15.0, slip=10.0, settle=0.8, stale=1.0, max_push=6):
        self._inner = inner
        self.enabled, self.tol, self.max_corr, self.slip_deg = enabled, tol, max_corr, slip
        self.settle, self.stale, self.max_push = settle, stale, max_push
        self.target = None                 # (az, el o None)
        self._m = None
        self._m_el = None
        self._m_t = 0.0
        self.corr_az = self.corr_el = 0.0
        self.err_az = self.err_el = None
        self.slip = False
        self.pushes = 0
        self._n = 0
        self._win = -1e9
        self._over = None

    def __getattr__(self, name):
        return getattr(self._inner, name)

    def measure(self, az_rel, el, now: float):
        if az_rel is None:
            return
        self._m, self._m_el, self._m_t = wrap360(az_rel), el, now

    def have_meas(self, now: float) -> bool:
        return self._m is not None and now - self._m_t <= self.stale

    def measured_az(self) -> float:
        a = self._inner.get_pos()[0]
        return min((self._m + 360.0 * k for k in (-1, 0, 1, 2)), key=lambda c: abs(c - a))

    @property
    def measured_el(self):
        return self._m_el

    def clear_slip(self):
        self.slip = False
        self._n = 0

    def reset_corr(self):
        self.corr_az = self.corr_el = 0.0
        self.clear_slip()

    def tick(self, now: float):
        self.err_az = self.err_el = None
        if not self.enabled or not self.target or not self.have_meas(now):
            self._over = None
            return
        t_az, t_el = self.target
        self.err_az = t_az - self.measured_az()
        if t_el is not None and self._m_el is not None:
            self.err_el = t_el - self._m_el
        st = self._inner.status() if hasattr(self._inner, "status") else 0
        if st & ST_MOVING:
            self._over = None
            return
        over = abs(self.err_az) > self.tol or (self.err_el is not None and abs(self.err_el) > self.tol)
        if not over:
            self._over = None
            return
        if self._over is None:
            self._over = now
            return
        if now - self._over < self.settle:
            return
        self._over = None
        if now - self._win > 30:
            self._win, self._n = now, 0
        a, e = self._inner.get_pos()
        sa = a - self.measured_az()
        se = (e - self._m_el) if (t_el is not None and self._m_el is not None) else self.corr_el
        cl = lambda v: max(-self.max_corr, min(self.max_corr, v))  # noqa: E731
        if (abs(sa) > self.max_corr and abs(self.err_az) > self.slip_deg) or \
                (self.err_el is not None and abs(se) > self.max_corr and abs(self.err_el) > self.slip_deg):
            self.slip = True
        self._n += 1
        if self._n > self.max_push:
            self.slip = True
        self.corr_az, self.corr_el = cl(sa), cl(se)
        self.pushes += 1
        self._send()

    def _send(self) -> bool:
        az, el = self.target
        if not self.enabled:
            return self._inner.set_pos(az, el) if el is not None else self._inner.set_az(az)
        a = max(self._inner.min_az, min(self._inner.max_az, az + self.corr_az))
        if el is None:
            return self._inner.set_az(a)
        return self._inner.set_pos(a, max(self._inner.min_el, min(self._inner.max_el, el + self.corr_el)))

    def _new(self):
        self.slip, self._n, self._over = False, 0, None

    def set_pos(self, az: float, el: float) -> bool:
        self.target = (az, el)
        self._new()
        return self._send()

    def set_az(self, az: float) -> bool:
        self.target = (az, None)
        self._new()
        return self._send()

    def get_pos(self):
        az, el = self._inner.get_pos()
        if self.enabled:
            az -= self.corr_az
            if self.target and self.target[1] is not None:
                el -= self.corr_el
        return az, el

    def stop(self) -> bool:
        self.target = None
        return self._inner.stop()

    def stop_az(self) -> bool:
        self.target = None
        return self._inner.stop_az()

    def park(self) -> bool:
        self.target = None
        return self._inner.park()

    def move(self, direction: int, speed: int) -> bool:
        self.target = None
        return self._inner.move(direction, speed)


# ---- Servicio -----------------------------------------------------------------------------------------------------------
class Gyro:
    """Lee los dos sensores (SocketCAN o RS485), alimenta HeadingRotor y HoldRotor. cfg = config["gyro"]."""

    def __init__(self, cfg: dict, heading, hold: HoldRotor, head_comp: bool, att_on: bool):
        self.cfg = cfg
        self.on = bool(cfg["on"])
        self.heading, self.hold = heading, hold
        self.head_comp, self.att_on = head_comp, att_on
        self.sb, self.sh = Sample(), Sample()
        self.mb = Mount(int(cfg["baseSign"]), float(cfg["baseOff"]))
        self.mh = Mount(int(cfg["headSign"]), float(cfg["headOff"]))
        self.fus = HeadingFusion(float(cfg["tau"]))
        self.cmp = None
        self.cmp_t = 0.0
        self.errors = 0
        self._rate_b_t = self._rate_h_t = -1e9
        if self.on and int(cfg["base"]) >= 0:
            heading.min_interval = 0.2
            heading.lead_s = int(cfg["leadMs"]) / 1000.0
            heading.step = float(cfg["step"])
        hold.enabled = self.on and bool(cfg["hold"]) and int(cfg["head"]) >= 0
        hold.tol, hold.max_corr, hold.slip_deg = float(cfg["tol"]), float(cfg["maxCorr"]), float(cfg["slip"])

    def steering(self, now: float) -> bool:
        return self.on and int(self.cfg["base"]) >= 0 and self.fus.have(now)

    def compass(self, hdg: float, now: float):
        if self.on and hdg is not None:
            self.cmp, self.cmp_t = wrap360(hdg), now
            self.fus.compass(self.cmp, now)

    def on_base(self, yaw, pitch, roll, rate, now: float):
        self.mb.apply(self.sb, yaw, pitch, roll)
        if rate is not None:
            self.sb.rate, self._rate_b_t = self.mb.sign * rate, now
        self.sb.t, self.sb.n = now, self.sb.n + 1
        self.fus.base(self.sb.yaw, self.sb.rate if now - self._rate_b_t <= 0.5 else None, now)
        if self.head_comp:
            self.heading.set_rate(self.fus.rate)
            self.heading.set_heading(self.fus.heading, now)

    def on_head(self, yaw, pitch, roll, rate, now: float):
        self.mh.apply(self.sh, yaw, pitch, roll)
        if rate is not None:
            self.sh.rate, self._rate_h_t = self.mh.sign * rate, now
        self.sh.t, self.sh.n = now, self.sh.n + 1
        rel = None
        if self.sb.fresh(now):
            rel = wrap360(self.sh.yaw - self.sb.yaw)
        elif self.cmp is not None and now - self.cmp_t <= 3.0:
            rel = wrap360(self.sh.yaw - self.cmp)
        el = self.sh.pitch + float(self.cfg["elOff"]) if (not self.att_on and self.sh.pitch is not None) else None
        self.hold.measure(rel, el, now)

    def can_frame(self, can_id: int, data: bytes, now: float | None = None):
        if not self.on or int(self.cfg["src"]) != 1:
            return
        now = time.monotonic() if now is None else now
        src = n2k_src(can_id)
        is_b, is_h = src == int(self.cfg["base"]), src == int(self.cfg["head"])
        if not (is_b or is_h):
            return
        pgn = n2k_pgn(can_id)
        if pgn == 127251:
            rt = parse_127251(data)
            if rt is not None:
                if is_b:
                    self.sb.rate, self._rate_b_t = self.mb.sign * rt, now
                else:
                    self.sh.rate, self._rate_h_t = self.mh.sign * rt, now
        elif pgn == 127257:
            v = parse_127257(data)
            if v:
                (self.on_base if is_b else self.on_head)(v[0], v[1], v[2], None, now)

    def tick(self, now: float | None = None):
        if self.on:
            self.hold.tick(time.monotonic() if now is None else now)

    def zero(self, now: float | None = None) -> str:
        """La antena esta donde dice el rotor: cero de la cabeza. '' = hecho."""
        now = time.monotonic() if now is None else now
        if not self.on or int(self.cfg["head"]) < 0:
            return "no head sensor"
        if not self.sh.fresh(now):
            return "no head data"
        ref = self.sb.yaw if self.sb.fresh(now) else (self.cmp if self.cmp is not None and now - self.cmp_t <= 3 else None)
        if ref is None:
            return "no base / compass"
        a, e = self.hold._inner.get_pos()
        d = ang_diff(wrap360(self.sh.yaw - ref), wrap360(a))
        self.cfg["headOff"] = round(ang_diff(0.0, float(self.cfg["headOff"]) + d), 2)
        self.mh.yaw_off = float(self.cfg["headOff"])
        self.sh.yaw = wrap360(self.sh.yaw + d)
        if self.sh.pitch is not None and not self.att_on:
            self.cfg["elOff"] = round(e - self.sh.pitch, 2)
        self.hold.reset_corr()
        return ""

    def event(self, now: float | None = None) -> dict | None:
        """Objeto "gyro" del evento pos (como src/gyro.cpp)."""
        if not self.on:
            return None
        now = time.monotonic() if now is None else now
        g: dict = {}

        def one(k, s: Sample):
            if not s.n:
                return
            x = {}
            for key, v in (("y", s.yaw), ("p", s.pitch), ("r", s.roll), ("rt", s.rate)):
                if v is not None:
                    x[key] = round(v, 1)
            x["age"] = int(now - s.t)
            if not s.fresh(now):
                x["old"] = True
            g[k] = x
        one("b", self.sb)
        one("h", self.sh)
        if self.fus.have(now):
            g["hd"], g["rot"] = round(self.fus.heading, 1), round(self.fus.rate, 1)
        if self.hold.have_meas(now):
            g["az"] = round(self.hold.measured_az(), 1)
            if self.hold.measured_el is not None:
                g["el"] = round(self.hold.measured_el, 1)
        if self.hold.err_az is not None:
            g["err"] = round(self.hold.err_az, 1)
        if self.hold.corr_az:
            g["corr"] = round(self.hold.corr_az, 1)
        g["push"] = self.hold.pushes
        if self.hold.slip:
            g["slip"] = True
        return g

    def info(self) -> dict | None:
        if not self.on:
            return None
        return {"src": "n2k" if int(self.cfg["src"]) == 1 else "rs485", "base": self.sb.n, "head": self.sh.n, "errors": self.errors}

    # ---- lectores ---------------------------------------------------------------------------------------------------
    async def run(self):
        if not self.on:
            return
        asyncio.create_task(self._ticker())
        if int(self.cfg["src"]) == 1:
            await self._can_loop()
        else:
            await self._rs485_loop()

    async def _ticker(self):
        while True:
            self.tick()
            await asyncio.sleep(0.05)

    async def _can_loop(self):
        """SocketCAN (can0 a 250 kbit/s: ip link set can0 up type can bitrate 250000). Tramas extendidas."""
        fmt = "=IB3x8s"
        while True:
            try:
                s = socket.socket(socket.PF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
                s.bind((self.cfg["can"],))
                s.setblocking(False)
                loop = asyncio.get_running_loop()
                while True:
                    fr = await loop.sock_recv(s, 16)
                    can_id, n, data = struct.unpack(fmt, fr)
                    if can_id & socket.CAN_EFF_FLAG:
                        self.can_frame(can_id & socket.CAN_EFF_MASK, data[:n])
            except (OSError, AttributeError):
                self.errors += 1
                await asyncio.sleep(3)

    async def _rs485_loop(self):
        while True:
            port = SerialPort(self.cfg["dev"], int(self.cfg["baud"]))
            try:
                port.open()
            except OSError:
                self.errors += 1
                await asyncio.sleep(3)
                continue
            who = 0
            try:
                while True:
                    for _ in range(2):
                        who ^= 1
                        if int(self.cfg["head" if who else "base"]) >= 0:
                            break
                    addr = int(self.cfg["head" if who else "base"])
                    while not port.queue.empty():
                        port.queue.get_nowait()
                    port.write(wit_request(addr))
                    buf = b""
                    end = time.monotonic() + 0.06
                    while len(buf) < WIT_REPLY and time.monotonic() < end:
                        try:
                            chunk = await asyncio.wait_for(port.read(), end - time.monotonic())
                        except asyncio.TimeoutError:
                            break
                        if chunk == b"":
                            raise OSError("port lost")
                        buf += chunk
                    v = wit_parse(buf, addr)
                    if v:
                        (self.on_head if who else self.on_base)(v[0], v[1], v[2], v[3], time.monotonic())
                    else:
                        self.errors += 1
                    await asyncio.sleep(0.02)
            except OSError:
                self.errors += 1
                port.close()
                await asyncio.sleep(3)
