# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Balizas oídas con el equipo que maneja la caja: FT8, FT4, WSPR, FST4W y las balizas de telegrafía.

El sonido del receptor (audio.AudioHub, 48 kHz) se baja a 12 kHz y se guarda por ranuras de tiempo UTC (15 s en FT8,
7,5 s en FT4, 2 minutos en WSPR y FST4W-120, 5 en FST4W-300). Al acabar cada ranura se escribe como WAV y se le pasa
el descodificador, que es un programa aparte (raspberrypi/native: ft8_lib, wsprd y el porte de FST4W, los mismos de la
app APRS LoRa+ para Android). De cada línea que da sale una entrada de la lista: hora, modo, señal, frecuencia,
mensaje, indicativo y locator. Las balizas de telegrafía («VVV DE ED7YAA IM76HR») salen del texto del descodificador
de CW (decoder.py). Solo recibe.

La emisora tiene que estar en banda lateral superior con el dial en la frecuencia del modo (14 074 kHz para FT8 en
20 m, 14 095,6 kHz para WSPR...), y el reloj del equipo en hora: las ranuras empiezan en segundos exactos.
"""

from __future__ import annotations

import asyncio
import logging
import os
import re
import tempfile
import time

from .decoder import Decimator, low_pass

log = logging.getLogger("rotor.beacons")

RATE = 12000                # lo que quieren los descodificadores
IN_RATE = 48000
KEEP = 200                  # entradas que se guardan
STATE_DIR = "/var/lib/aprs-lora-plus-rotor"
PROGRAM_DIRS = ("/opt/aprs-lora-plus-rotor/decoders", "/usr/local/lib/aprs-lora-plus-rotor")

# modo: (rótulo, segundos de la ranura, programa, opción)
MODES = {
    "ft8": ("FT8", 15.0, "ft8dec", None),
    "ft4": ("FT4", 7.5, "ft8dec", "-ft4"),
    "wspr": ("WSPR", 120.0, "wsprdec", None),
    "fst4w120": ("FST4W-120", 120.0, "fst4wdec", None),
    "fst4w300": ("FST4W-300", 300.0, "fst4wdec", None),
}
FST4W_RX_HZ, FST4W_TOL_HZ = 1500, 100

GRID = re.compile(r"^[A-R]{2}[0-9]{2}([A-X]{2})?$")
CALL = re.compile(r"^[A-Z0-9]{1,3}[0-9][A-Z0-9]{0,4}(/[A-Z0-9]+)?$")
FT_LINE = re.compile(r"^\s*(\d{6})\s+([+-]?\d+(?:\.\d+)?)\s+([+-]?\d+(?:\.\d+)?)\s+(\d+)\s+~\s+(.*)$")
WSPR_LINE = re.compile(r"^(?:WSPR|FST4W)\s+([+-]?\d+)\s+([+-]?\d+(?:\.\d+)?)\s+(\d+\.\d+)\s+([+-]?\d+)\s+(.+)$")
# baliza de telegrafía: «DE indicativo» y, si lo da, su locator
CW_BEACON = re.compile(r"\bDE ([A-Z0-9]{1,3}[0-9][A-Z0-9]{0,4}(?:/[A-Z0-9]+)?)(?: (?:\1 )*([A-R]{2}[0-9]{2}(?:[A-X]{2})?))?(?= |$)")


def slot_start(t: float, period: float) -> float:
    """Comienzo (segundos UTC) de la ranura que contiene t."""
    return t - (t % period)


def is_call(w: str) -> bool:
    return bool(CALL.match(w)) and any(c.isalpha() for c in w) and not GRID.match(w)


def call_and_grid(msg: str, wspr: bool) -> tuple[str, str]:
    """De un mensaje, quién transmite y su locator («CQ EA7JRS IM76» -> EA7JRS, IM76; «K1ABC EA7JRS -12» -> EA7JRS)."""
    words = [w.strip("<>") for w in msg.split()]
    grid = next((w for w in reversed(words) if GRID.match(w) and w != "RR73"), "")
    if wspr:                                            # «EA7JRS IM76 23» o «<EA7JRS> IM76HR 23»
        call = next((w for w in words if is_call(w)), "")
        return call, grid
    calls = [w for w in words if is_call(w)]
    if not calls:
        return "", grid
    # en FT8 / FT4 el que transmite es el segundo indicativo («destino origen informe»), o el único tras CQ
    return (calls[1] if len(calls) > 1 and words[0] != "CQ" else calls[-1] if words[0] == "CQ" else calls[0]), grid


def parse_line(mode: str, line: str, dial_hz: int) -> dict | None:
    """Una línea del descodificador -> {snr, dt, hz (del sonido), rf (Hz, si se sabe el dial), msg}; None si no es una."""
    if MODES[mode][2] == "ft8dec":
        m = FT_LINE.match(line)
        if not m:
            return None
        msg = m.group(5).strip()
        if not msg or msg.startswith("Error ["):
            return None
        hz = int(m.group(4))
        return {"snr": float(m.group(2)), "dt": float(m.group(3)), "hz": hz, "rf": dial_hz + hz if dial_hz > 0 else 0, "msg": msg}
    m = WSPR_LINE.match(line.strip())
    if not m:
        return None
    rf = round(float(m.group(3)) * 1e6)                 # wsprd da la frecuencia ya sumada al dial
    return {"snr": float(m.group(1)), "dt": float(m.group(2)), "hz": rf - dial_hz if dial_hz > 0 else rf,
            "rf": rf if dial_hz > 0 else 0, "msg": m.group(5).strip(), "drift": int(m.group(4))}


def command(mode: str, program: str, wav: str, dial_hz: int, state_file: str) -> list[str]:
    _, period, prog, flag = MODES[mode]
    if prog == "wsprdec":
        return [program, wav, str(dial_hz)]
    if prog == "fst4wdec":
        return [program, wav, str(dial_hz), str(int(period)), str(FST4W_RX_HZ), str(FST4W_TOL_HZ), state_file]
    return [program] + ([flag] if flag else []) + [wav]


def wav_bytes(samples: bytes) -> bytes:
    """WAV de 16 bits, un canal, 12 kHz."""
    n = len(samples)
    return (b"RIFF" + (36 + n).to_bytes(4, "little") + b"WAVEfmt " + (16).to_bytes(4, "little") + (1).to_bytes(2, "little")
            + (1).to_bytes(2, "little") + RATE.to_bytes(4, "little") + (RATE * 2).to_bytes(4, "little")
            + (2).to_bytes(2, "little") + (16).to_bytes(2, "little") + b"data" + n.to_bytes(4, "little") + samples)


class SlotRecorder:
    """Junta el sonido por ranuras. Solo entrega las que se oyeron desde su principio y casi enteras."""

    def __init__(self, period: float):
        self.period = period
        self.length = int(period * RATE) * 2            # bytes
        self.buf = bytearray()
        self.slot = -1.0
        self.complete = False

    def feed(self, pcm: bytes, t_end: float) -> tuple[float, bytes] | None:
        """pcm: 12 kHz, 16 bits; t_end: hora (UTC) de su última muestra. Devuelve (comienzo, ranura) al acabar una."""
        out = None
        t0 = t_end - len(pcm) / 2 / RATE
        s = slot_start(t_end, self.period)
        if s != self.slot:
            # lo de este bloque que aún es de la ranura anterior se queda en ella
            cut = max(0, min(len(pcm), int((s - t0) * RATE) * 2)) if self.slot >= 0 else 0
            self.buf += pcm[:cut]
            if self.slot >= 0 and self.complete and len(self.buf) >= self.length * 9 // 10:
                out = (self.slot, bytes(self.buf[:self.length]).ljust(self.length, b"\0"))
            self.buf = bytearray(pcm[cut:])
            self.complete = self.slot >= 0 or (t0 - s) < 0.2     # se llegó menos de 0,2 s tarde a esta ranura
            self.slot = s
        elif len(self.buf) < self.length:
            self.buf += pcm
        return out


class CwBeacons:
    """Del texto del descodificador de CW, los indicativos que se identifican con «DE», vistos dos veces en 2 minutos."""

    WAIT = 9                    # letras que se espera tras el indicativo, por si detrás viene su locator

    def __init__(self):
        self.buf = ""
        self.base = 0           # posición en todo lo recibido de la primera letra de buf
        self.done = 0           # hasta dónde se han mirado ya las coincidencias
        self.seen: dict[str, tuple[float, str]] = {}    # indicativo -> (cuándo, locator)
        self.said: dict[str, float] = {}

    def feed(self, text: str, now: float) -> list[tuple[str, str]]:
        """Texto nuevo -> [(indicativo, locator)] que dar por oídos ahora (cada uno, una vez cada 10 minutos)."""
        out: list[tuple[str, str]] = []
        if not text:
            return out
        self.buf += text.upper()
        limit = len(self.buf) - self.WAIT
        for m in CW_BEACON.finditer(self.buf):
            if m.end() > limit:
                break                                   # aún puede seguir: se mira con el trozo siguiente
            if self.base + m.end() <= self.done:
                continue
            self.done = self.base + m.end()
            call, grid = m.group(1), m.group(2) or ""
            if not is_call(call):
                continue
            prev = self.seen.get(call)
            self.seen[call] = (now, grid or (prev[1] if prev else ""))
            if prev and now - prev[0] <= 120 and now - self.said.get(call, -1e9) >= 600:
                self.said[call] = now
                out.append((call, self.seen[call][1]))
        if len(self.buf) > 160:
            self.base += len(self.buf) - 120
            self.buf = self.buf[-120:]
        return out


class Beacons:
    def __init__(self, hub, dial=lambda: 0, position=lambda: None, decoder=None, state_dir: str = STATE_DIR, program_dirs=PROGRAM_DIRS):
        self.hub = hub
        self.dial = dial                # frecuencia del dial de la emisora, Hz
        self.position = position        # (lat, lon) de la estación, o None
        self.decoder = decoder          # decoder.Decoder, para las balizas de telegrafía
        self.state_dir = state_dir
        self.program_dirs = tuple(program_dirs)
        self.on = False
        self.mode = "ft8"
        self.heard: list[dict] = []     # la más nueva, la última
        self.next_id = 1
        self.status = ""                # recording / decoding / no program / no clock...
        self.slots = 0                  # ranuras descodificadas
        self.last_error = ""
        self._task: asyncio.Task | None = None
        self._jobs: set[asyncio.Task] = set()
        self._cw = CwBeacons()
        self._cw_seq = 0
        self._rec: SlotRecorder | None = None

    # -- programas
    def program(self, mode: str) -> str:
        name = MODES[mode][2]
        for d in self.program_dirs:
            p = os.path.join(d, name)
            if os.path.isfile(p) and os.access(p, os.X_OK):
                return p
        return ""

    def available(self) -> dict:
        return {m: bool(self.program(m)) for m in MODES}

    # -- mandos
    def set_mode(self, mode: str) -> bool:
        if mode not in MODES:
            return False
        if mode != self.mode:
            self.mode = mode
            self._rec = None            # la ranura a medias era de otro modo
        return True

    def set_on(self, on: bool):
        on = bool(on)
        if on == self.on:
            return
        self.on = on
        if on:
            self._task = asyncio.get_running_loop().create_task(self._run())
        else:
            if self._task:
                self._task.cancel()
                self._task = None
            self.status = ""

    def clear(self):
        self.heard.clear()

    # -- lista
    def add(self, mode_label: str, t: float, d: dict):
        call, grid = d.get("call", ""), d.get("grid", "")
        e = {"id": self.next_id, "t": int(t), "mode": mode_label, "snr": d.get("snr"), "dt": d.get("dt"), "hz": d.get("hz", 0),
             "rf": d.get("rf", 0), "msg": d.get("msg", ""), "call": call, "grid": grid}
        if "wpm" in d:
            e["wpm"] = d["wpm"]
        here = self.position()
        if grid and here:
            from . import rigtools
            ll = rigtools.locator(grid[:6])
            if ll:
                az, km = rigtools.bearing(here[0], here[1], ll[0], ll[1])
                e["az"], e["km"] = round(az), round(km)
        self.next_id += 1
        self.heard.append(e)
        del self.heard[:-KEEP]

    def cw_text(self, now: float | None = None):
        """Mira lo nuevo del descodificador de CW (se llama cada segundo)."""
        dec = self.decoder
        if dec is None or not dec.on or dec.mode != "cw":
            self._cw_seq = dec.seq if dec is not None else 0
            return
        new = dec.seq - self._cw_seq
        self._cw_seq = dec.seq
        if new <= 0:
            return
        now = time.time() if now is None else now
        dial = int(self.dial() or 0)
        for call, grid in self._cw.feed(dec.text[-new:], now):
            m = dec.modem
            self.add("CW", now, {"snr": round(getattr(m, "snr_db", 0.0)), "hz": round(m.center_hz), "rf": dial, "msg": "DE " + call + (" " + grid if grid else ""),
                                 "call": call, "grid": grid, "wpm": getattr(m, "wpm", 0)})

    # -- sonido y ranuras
    async def _run(self):
        q = self.hub.subscribe()
        if q is None:
            self.on = False
            self.status = "busy"
            return
        down = Decimator(low_pass(49, 5200.0, IN_RATE), IN_RATE // RATE)
        self._rec = None
        try:
            while True:
                pcm = await q.get()
                if not self.program(self.mode):
                    self.status = "no program"
                    continue
                if time.time() < 1.7e9:                 # sin hora (reloj sin poner): las ranuras no valdrían
                    self.status = "no clock"
                    continue
                if self._rec is None:
                    self._rec = SlotRecorder(MODES[self.mode][1])
                    dial_at_start = int(self.dial() or 0)
                mv = memoryview(pcm)[: len(pcm) & ~1].cast("h")
                x = down.process([float(v) for v in mv])
                block = b"".join(int(max(-32768.0, min(32767.0, v))).to_bytes(2, "little", signed=True) for v in x)
                self.status = "recording"
                done = self._rec.feed(block, time.time())
                if done:
                    job = asyncio.get_running_loop().create_task(self._decode(self.mode, done[0], done[1], dial_at_start))
                    self._jobs.add(job)
                    job.add_done_callback(self._jobs.discard)
                    dial_at_start = int(self.dial() or 0)
                await asyncio.sleep(0)
        finally:
            self.hub.unsubscribe(q)

    async def _decode(self, mode: str, start: float, samples: bytes, dial_hz: int):
        program = self.program(mode)
        if not program:
            return
        label = MODES[mode][0]
        path = ""
        try:
            os.makedirs(self.state_dir, exist_ok=True)
            fd, path = tempfile.mkstemp(prefix="slot-", suffix=".wav", dir=self.state_dir)
            with os.fdopen(fd, "wb") as f:
                f.write(wav_bytes(samples))
            args = command(mode, program, path, dial_hz, os.path.join(self.state_dir, "fst4w_state.txt"))
            proc = await asyncio.create_subprocess_exec(*args, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.DEVNULL,
                                                        cwd=self.state_dir)          # wsprd guarda ahí su tabla de indicativos
            try:
                out, _ = await asyncio.wait_for(proc.communicate(), max(20.0, MODES[mode][1]))
            except asyncio.TimeoutError:
                proc.kill()
                self.last_error = "timeout"
                return
            self.slots += 1
            self.last_error = ""
            for line in out.decode("ascii", "replace").splitlines():
                d = parse_line(mode, line, dial_hz)
                if d:
                    d["call"], d["grid"] = call_and_grid(d["msg"], MODES[mode][2] != "ft8dec")
                    self.add(label, start, d)
        except OSError as e:
            self.last_error = str(e)[:80]
            log.warning("balizas: %s", e)
        finally:
            if path:
                try:
                    os.unlink(path)
                except OSError:
                    pass

    # -- lo que ve la WebUI
    def event(self, since: int = 0, max_rows: int = 60) -> dict:
        period = MODES[self.mode][1]
        now = time.time()
        d = {"e": "bcn", "on": self.on, "mode": self.mode, "st": self.status if self.on else "", "left": round(period - (now % period)),
             "per": period, "slots": self.slots, "dial": int(self.dial() or 0), "avail": self.available(), "last": self.next_id - 1}
        if self.last_error:
            d["err"] = self.last_error
        rows = [e for e in self.heard if e["id"] > since]
        d["rows"] = rows[-max_rows:]
        return d
