# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""CAT de la emisora o del receptor SDR en la Raspberry Pi (lo mismo que rc_cat.h del firmware).

- ``hamlib``: el rigctld real de Hamlib (cualquier emisora de Hamlib: Icom, Yaesu, Kenwood, Elecraft...) en 127.0.0.1:4536,
  arrancado y vigilado por el demonio, y un cliente que lo usa.
- ``rigctl``: cliente de un rigctld de la red (SDR++, gqrx, otro rigctld).
- ``sdrconnect``: SDRconnect de SDRplay (RSPdx-R2, RSP1B...) por su API WebSocket (puerto 5454); puede ir en la misma Pi.

Encima, el servidor rigctld público (4532) para GPredict, WSJT-X..., las órdenes ``cat`` / ``catset`` / ``cattrack`` del
protocolo JSON y el seguimiento con Doppler (:class:`CatTracker`)."""

from __future__ import annotations

import asyncio
import base64
import glob
import json
import logging
import os
import re
import shutil
import subprocess
import time

from . import rigtools

from .audio import AudioHub, left_channel
from .beacons import Beacons
from .decoder import Decoder

log = logging.getLogger("cat")

C_KMS = 299792.458


def norm_mode(m: str) -> str:
    u = "".join(c for c in str(m).upper() if c not in "-_ ")
    table = {"DIG": "PKTUSB", "DATA": "PKTUSB", "DATAU": "PKTUSB", "USBD": "PKTUSB", "PKT": "PKTUSB", "DIGU": "PKTUSB",
             "DATAL": "PKTLSB", "LSBD": "PKTLSB", "DIGL": "PKTLSB", "DATAFM": "PKTFM", "FMD": "PKTFM",
             "FMN": "FM", "NFM": "FM", "AMN": "AM", "CWU": "CW", "CWL": "CWR", "CWREV": "CWR", "FSK": "RTTY",
             "FSKR": "RTTYR", "RTTYREV": "RTTYR"}
    return table.get(u, u)


def passband(m: str) -> int:
    if m in ("FM", "PKTFM"):
        return 15000
    if m == "WFM":
        return 230000
    if m in ("AM", "AMS", "DSB"):
        return 6000
    if m in ("CW", "CWR"):
        return 500
    if m.startswith("PKT"):
        return 3000
    return 2400


def smeter_db(s: int) -> int:
    """dB sobre S9 como STRENGTH de Hamlib (S9 = 0, S0 = -54)."""
    if s < 0:
        return -54
    return (s - 9) * 6 if s <= 9 else (s - 9) * 10


def smeter_from_db(db: float) -> int:
    s = round(9 + db / 6.0) if db <= 0 else round(9 + db / 10.0)
    return max(0, min(15, int(s)))


def doppler_rx(f: int, rr: float) -> int:
    return int(round(f * (1.0 - rr / C_KMS)))


def doppler_tx(f: int, rr: float) -> int:
    return int(round(f * (1.0 + rr / C_KMS)))


# Mandos de Hamlib que se leen y se pueden cambiar (como RC::RigExt de rc_cat.h)
EXT_LEVELS = ("RFPOWER", "AF", "RF", "SQL", "MICGAIN", "COMP", "NR", "AGC", "PREAMP", "ATT", "KEYSPD", "IF", "NOTCHF", "VOXGAIN",
              "NB", "MONITOR_GAIN", "CWPITCH", "BKINDL", "VOXDELAY", "ANTIVOX", "KEYER", "CONTOUR", "CONTOUR_FREQ", "APF_FREQ")
EXT_METERS = ("SWR", "ALC", "RFPOWER_METER", "COMP_METER", "ID_METER")
EXT_FUNCS = ("NB", "NR", "ANF", "MN", "COMP", "VOX", "TUNER", "LOCK", "RIT", "XIT", "FBKIN", "MON", "APF")

# Acciones de la emisora (catset con "act"): las de Hamlib valen para cualquier emisora que las tenga; las «en bruto» son
# órdenes del CAT de Yaesu que Hamlib no tiene, y solo se ofrecen con el FT-891 (modelo 1036 de Hamlib), contrastadas con su
# «CAT Operation Reference Book» (1909-C): KY (memorias del manipulador), PB (mensajes de voz), SC (escaneo), VM (tecla V/M)
# y DA (luz de la pantalla). Van por «W orden 0» de rigctld (sin esperar respuesta); «w» se queda esperando y no vale.
ACT_HAMLIB = ("cw", "cwstop", "scan", "power", "mem", "m2v", "v2m", "bandup", "banddown")
ACT_FT891 = ("kmem", "kmsg", "voice", "vm", "dimmer")
ACT_TX = ("cw", "kmem", "kmsg", "voice")               # las que hacen emitir: solo con cat.ptt permitido
CW_CHARS = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /?.,=-+@")
HAMLIB_FT891 = 1036


_RIGS: dict[str, list] = {}


def parse_rig_list(text: str) -> list[list]:
    """La lista de «rigctl -l»: [número, fabricante, modelo]. Las columnas van separadas por dos o más espacios."""
    out = []
    for line in text.splitlines():
        p = [x for x in re.split(r"\s{2,}", line.strip()) if x]
        if len(p) >= 3 and p[0].isdigit():
            out.append([int(p[0]), p[1][:24], p[2][:28]])
    return out


def hamlib_rigs(rigctld: str = "") -> list[list]:
    """Las emisoras que conoce el Hamlib instalado en este equipo (el «rigctl» que acompaña al rigctld que se usa).
    Lista vacía si no hay Hamlib. Se pregunta una vez y se recuerda."""
    exe = ""
    if rigctld and os.path.basename(rigctld).startswith("rigctld"):
        cand = os.path.join(os.path.dirname(rigctld), "rigctl")
        exe = cand if os.path.isfile(cand) else ""
    exe = exe or shutil.which("rigctl") or ""
    if not exe:
        return []
    if exe not in _RIGS:
        try:
            r = subprocess.run([exe, "-l"], capture_output=True, text=True, timeout=10, check=False)
            _RIGS[exe] = sorted(parse_rig_list(r.stdout), key=lambda x: (x[1].lower(), x[2].lower()))
        except (OSError, subprocess.SubprocessError):
            return []
    return _RIGS[exe]


def serial_ports() -> list[str]:
    """Puertos serie del equipo: primero por su nombre fijo (/dev/serial/by-id), que no cambia al enchufar otra cosa."""
    out = sorted(glob.glob("/dev/serial/by-id/*"))
    seen = {os.path.realpath(p) for p in out}
    for p in sorted(glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*")):
        if os.path.realpath(p) not in seen:
            out.append(p)
    return out[:40]


def cw_text(text: str) -> str:
    """El texto que se manda a manipular: mayúsculas, solo signos de telegrafía, 50 caracteres como mucho (lo que cabe en
    una memoria del manipulador de las Yaesu, que es donde Hamlib lo graba antes de reproducirlo)."""
    t = " ".join(str(text).upper().split())
    return t if t and len(t) <= 50 and all(c in CW_CHARS for c in t) else ""


class RigExt:
    def __init__(self):
        self.lv: dict[str, float] = {}
        self.fn: dict[str, bool] = {}
        self.set_lv: list[str] = []
        self.set_fn: list[str] = []
        self.has_rit = self.has_xit = self.has_rptr = self.has_ro = False
        self.rit = self.xit = 0
        self.rs = ""
        self.ro = 0

    def any(self) -> bool:
        return bool(self.lv or self.fn or self.set_lv or self.set_fn or self.has_rit or self.has_xit or self.has_rptr)

    def event(self) -> dict:
        """El objeto "x" del evento cat (como rc_api.h: pares [nombre, valor])."""
        x = {"lv": [[k, round(v, 3)] for k, v in self.lv.items()], "fn": [[k, v] for k, v in self.fn.items()],
             "set": list(self.set_lv) + ["fn:" + n for n in self.set_fn]}
        if self.has_rit:
            x["rit"] = self.rit
            x["set"].append("RIT")
        if self.has_xit:
            x["xit"] = self.xit
            x["set"].append("XIT")
        if self.has_rptr:
            x["rs"] = self.rs
            if self.has_ro:                             # Hamlib: «o» da la separación
                x["ro"] = self.ro
            x["set"].append("RPTR")
        return x


class RigState:
    def __init__(self):
        self.link = False
        self.freq = 0
        self.tx_freq = 0
        self.mode = ""
        self.tx_mode = ""
        self.vfo = "A"
        self.ptt = False
        self.split = False
        self.smeter = -1
        self.tone = 0           # CTCSS de emisión, décimas de Hz (0 = no)
        self.level = None       # nivel en dB sobre S9 (más fino que smeter: barrido y auto-pico)
        self.bw = 0             # ancho del filtro en Hz (si la emisora lo dice)


class Rig:
    """Interfaz común (como RC::Rig)."""

    receiver = False
    name = ""

    def __init__(self):
        self.st = RigState()
        self.allow_ptt = False

    def set_freq(self, hz: int) -> bool: return False
    def set_mode(self, mode: str) -> bool: return False
    def set_tx_freq(self, hz: int) -> bool: return False
    def set_split(self, on: bool) -> bool: return False
    def toggle_vfo(self) -> bool: return False
    def set_tone(self, dhz: int) -> bool: return False
    def set_bandwidth(self, hz: int) -> bool: return False
    def ext(self) -> RigExt | None: return None
    def set_level(self, name: str, v: float) -> bool: return False
    def set_func(self, name: str, on: bool) -> bool: return False
    def set_rit(self, hz: int) -> bool: return False
    def set_xit(self, hz: int) -> bool: return False
    def set_rptr(self, shift: str, offs: int = -1) -> bool: return False
    def set_antenna(self, name: str) -> bool: return False            # toma de antena (receptores con varias)
    def set_rf_gain(self, v: int) -> bool: return False               # paso de ganancia de RF del receptor
    def apply_profile(self, name: str) -> bool: return False          # perfil de equipo guardado en el programa del receptor
    def extra_event(self) -> dict: return {}                          # lo propio del equipo, para el evento cat
    def actions(self) -> list[str]: return []                         # acciones que admite (catset act)
    def modes(self) -> list[str]: return []                           # modos que tiene (nombres de Hamlib); vacío = no se sabe
    def action(self, name: str, arg=None) -> bool: return False

    def set_vfo(self, v: str) -> bool:
        return True if v == self.st.vfo else self.toggle_vfo()

    def set_ptt(self, on: bool) -> bool:
        if on and (not self.allow_ptt or self.receiver):
            return False
        return self._ptt(on)

    def _ptt(self, on: bool) -> bool: return False

    def info(self) -> str:
        return self.name


# ---------------------------------------------------------------------------------------------------------------------- rigctl
class RigctlClientRig(Rig):
    """Cliente de rigctld: el interno de Hamlib o uno de la red (SDR++, gqrx...)."""

    def __init__(self, host: str, port: int, name: str = "", poll_ms: int = 300):
        super().__init__()
        self.host, self.port, self.name = host, int(port), name
        self.poll = max(0.1, poll_ms / 1000)
        self._q: asyncio.Queue[str] = asyncio.Queue()
        self._wake = asyncio.Event()
        self._no = set()                # consultas que el servidor no admite
        self.x = RigExt()               # mandos de Hamlib (potencia, AGC, NB, RIT...)
        self._get_lv: list[str] = []
        self._get_fn: list[str] = []
        self._ext_i = 0
        self._meter_i = 0
        self.act: tuple[str, ...] = ()  # acciones que se ofrecen (las pone Cat según el tipo y el modelo)
        self._modes: list[str] = []     # los modos que dice tener la emisora («M ?»)
        self.extended = False           # protocolo extendido: sí con el rigctld de Hamlib; no con SDR++ o gqrx, que no lo tienen

    def modes(self) -> list[str]:
        return [norm_mode(m) for m in self._modes]

    def actions(self) -> list[str]:
        return list(self.act)

    def set_bandwidth(self, hz: int) -> bool:
        if not self.st.mode:
            return False
        self.st.bw = int(hz)
        self._send(f"M {self.st.mode} {int(hz)}")           # Hamlib lo lleva al ancho más cercano que tenga la emisora
        return True

    def action(self, name: str, arg=None) -> bool:
        if name not in self.act:
            return False
        n = arg if isinstance(arg, int) and not isinstance(arg, bool) else None
        if name == "cw":
            t = cw_text(arg if isinstance(arg, str) else "")
            if not t:
                return False
            self._send("b " + t)
        elif name == "cwstop":
            self._send("\\stop_morse")
        elif name == "scan":
            if "vm" in self.act:                            # FT-891, SC: 1 hacia arriba, 0 para (Hamlib no sabe pararlo)
                self._send("W SC1; 0" if arg else "W SC0; 0")
            else:
                self._send("g VFO 0" if arg else "g STOP 0")
        elif name == "power":
            self._send("\\set_powerstat 1" if arg else "\\set_powerstat 0")
        elif name == "mem":                                 # canal de memoria de la propia emisora
            if n is None or not 1 <= n <= 999:
                return False
            self._send(f"E {n}")
        elif name in ("m2v", "v2m", "bandup", "banddown"):
            self._send("G " + {"m2v": "TO_VFO", "v2m": "FROM_VFO", "bandup": "BAND_UP", "banddown": "BAND_DOWN"}[name])
        elif name == "vm":                                  # FT-891, VM: la tecla [V/M], entre VFO y memoria
            self._send("W VM; 0")
        elif name in ("kmem", "kmsg"):                      # FT-891, KY: 1-5 memorias del manipulador, 6-A mensajes
            if n is None or not 1 <= n <= 5:
                return False
            self._send("W KY" + ("12345"[n - 1] if name == "kmem" else "6789A"[n - 1]) + "; 0")
        elif name == "voice":                               # FT-891, PB: mensajes de voz 1-5; 0 para
            if n is None or not 0 <= n <= 5:
                return False
            self._send(f"W PB0{n}; 0")
        elif name == "dimmer":                              # FT-891, DA: luz de la pantalla 1-15 (contraste y demás, como estén)
            if n is None or not 1 <= n <= 15:
                return False
            self._send(f"dimmer {n}")
        else:
            return False
        return True

    async def _dimmer(self, r, w, n: int):
        """DA lleva cuatro valores (contraste, luz, LCD, TX / BUSY): se leen y solo se cambia la luz."""
        res = await self._cmd(r, w, "W DA; 11")             # «DA» + ocho cifras + «;»
        a = res[0].strip() if res else ""
        if len(a) >= 10 and a.startswith("DA") and a[2:10].isdigit():
            await self._cmd(r, w, f"W DA{a[2:4]}{n:02d}{a[6:10]}; 0")
        else:
            log.info("rigctl: la emisora no contesta a DA (%s)", a[:20])

    def _send(self, line: str):
        if self._q.qsize() < 32:
            self._q.put_nowait(line)
        self._wake.set()

    def set_freq(self, hz: int) -> bool:
        self.st.freq = int(hz)
        self._send(f"F {int(hz)}")
        return True

    def set_mode(self, mode: str) -> bool:
        m = norm_mode(mode)
        self.st.mode = m
        self._send(f"M {m} 0")
        return True

    def set_tx_freq(self, hz: int) -> bool:
        self.st.tx_freq = int(hz)
        self._send(f"I {int(hz)}")
        return True

    def set_split(self, on: bool) -> bool:
        self.st.split = on
        self._send("S 1 VFOB" if on else "S 0 VFOA")
        return True

    def toggle_vfo(self) -> bool:
        if "vm" in self.act:                                # FT-891: Hamlib no le fija el VFO; sí intercambia A y B (SV)
            self._send("G XCHG")
            return True
        self.st.vfo = "B" if self.st.vfo == "A" else "A"
        self._send("V VFOB" if self.st.vfo == "B" else "V VFOA")
        return True

    def _ptt(self, on: bool) -> bool:
        self.st.ptt = on
        self._send("T 1" if on else "T 0")
        return True

    def set_tone(self, dhz: int) -> bool:
        if not 0 <= dhz <= 2600:
            return False
        if dhz:
            self._send(f"C {int(dhz)}")
        self._send("U TONE 1" if dhz else "U TONE 0")
        self.st.tone = int(dhz)
        return True

    def ext(self) -> RigExt | None:
        return self.x if self.x.any() else None

    def set_level(self, name: str, v: float) -> bool:
        if name not in self.x.set_lv:
            return False
        self.x.lv[name] = float(v)
        self._send(f"L {name} {float(v):g}")
        return True

    def set_func(self, name: str, on: bool) -> bool:
        if name not in self.x.set_fn:
            return False
        self.x.fn[name] = bool(on)
        self._send(f"U {name} {1 if on else 0}")
        return True

    def set_rit(self, hz: int) -> bool:
        if not self.x.has_rit:
            return False
        self.x.rit = int(hz)
        self._send(f"J {int(hz)}")
        return True

    def set_xit(self, hz: int) -> bool:
        if not self.x.has_xit:
            return False
        self.x.xit = int(hz)
        self._send(f"Z {int(hz)}")
        return True

    def set_rptr(self, shift: str, offs: int = -1) -> bool:
        if not self.x.has_rptr:
            return False
        v = shift if shift in ("+", "-") else "0"
        self._send(f"R {v}")
        if offs is not None and offs >= 0:
            self.x.ro = int(offs)
            self._send(f"O {int(offs)}")
        self.x.rs = "" if v == "0" else v
        return True

    async def _discover(self, r, w):
        """Qué mandos tiene la emisora: l ? / L ? / u ? / U ? (una línea de nombres)."""
        out = []
        for q in ("l ?", "L ?", "u ?", "U ?", "M ?"):
            res = await self._query(r, w, q, q)
            out.append(res[0].split() if res and not res[0].startswith("RPRT") else [])
            if not self.extended and q[0] in "LUM" and res and not res[0].startswith("RPRT"):
                # rigctld (visto en Hamlib 4.5.5) contesta a «L ?» y «U ?» con la lista y, además, «RPRT 0», por ser órdenes
                # de escritura. Si esa línea se queda sin leer, todas las respuestas siguientes van una por detrás.
                try:
                    await asyncio.wait_for(r.readline(), 0.4)
                except asyncio.TimeoutError:
                    pass                                    # un servidor que no la manda
        self._get_lv, self.x.set_lv, self._get_fn, self.x.set_fn, self._modes = out

    async def _ext_poll(self, r, w):
        """Lee un mando por vuelta (al emitir, los medidores)."""
        if self.st.ptt:
            for _ in range(len(EXT_METERS)):
                n = EXT_METERS[self._meter_i % len(EXT_METERS)]
                self._meter_i += 1
                if n in self._get_lv and ("l " + n) not in self._no:
                    res = await self._query(r, w, "l " + n, "l " + n)
                    if res:
                        self.x.lv[n] = float(res[0])
                    return
        items = [("l", n) for n in EXT_LEVELS if n in self._get_lv] + [("u", n) for n in EXT_FUNCS if n in self._get_fn] + \
                [("j", ""), ("z", ""), ("r", ""), ("o", "")]
        for _ in range(len(items)):
            k, n = items[self._ext_i % len(items)]
            self._ext_i += 1
            key = (k + " " + n).strip()
            if key in self._no:
                continue
            res = await self._query(r, w, key, key)
            if not res:
                continue
            v = res[0].strip()
            if k == "l":
                self.x.lv[n] = float(v)
            elif k == "u":
                self.x.fn[n] = v not in ("0", "")
            elif k == "j":
                self.x.rit, self.x.has_rit = int(float(v)), True
            elif k == "z":
                self.x.xit, self.x.has_xit = int(float(v)), True
            elif k == "r":
                self.x.rs, self.x.has_rptr = (v if v in ("+", "-") else ""), True
            elif k == "o":
                self.x.ro, self.x.has_ro = int(float(v)), True
            return

    _RPRT = re.compile(r"RPRT (-?\d+)\s*$")
    _LABEL = re.compile(r"^[A-Za-z][A-Za-z ]*: ?")

    async def _cmd_ext(self, r, w, line: str) -> list[str]:
        """Una orden por el protocolo extendido de rigctld («+orden»): la respuesta acaba siempre en «RPRT n», así que no
        hay que saber cuántas líneas trae. Hace falta porque el protocolo corto cambia entre versiones de Hamlib: la 4.5.5
        contesta a «l ?» con una línea y la 5.0 con dos, y la 5.0 acaba las de «W» con un carácter nulo y sin salto de línea.
        Da los valores sin su rótulo («Frequency: 14200000» -> «14200000»), o [«RPRT n»] si la orden falla."""
        w.write(("+" + line + "\n").encode())
        await w.drain()
        vals: list[str] = []
        first = True
        while True:
            raw = await asyncio.wait_for(r.readline(), 6)
            if not raw:
                raise ConnectionError("rigctld cerró la conexión")
            s = raw.decode(errors="replace").replace("\x00", "\n")
            for part in s.split("\n"):
                part = part.strip()
                m = self._RPRT.search(part)
                if m:
                    head = part[:m.start()].strip()
                    if head and not first:
                        vals.append(self._LABEL.sub("", head, 1))
                    code = int(m.group(1))
                    return (vals or ["RPRT 0"]) if code == 0 else [f"RPRT {code}"]
                if first:                               # la primera línea repite la orden
                    first = False
                    continue
                if part:
                    vals.append(self._LABEL.sub("", part, 1).strip())

    async def _cmd(self, r, w, line: str, n: int = 1) -> list[str]:
        if self.extended:
            return await self._cmd_ext(r, w, line)
        w.write((line + "\n").encode())
        await w.drain()
        out = []
        while len(out) < n:
            raw = await asyncio.wait_for(r.readline(), 6)     # un mando que la emisora no contesta tarda ~2,6 s en dar error
            if not raw:
                raise ConnectionError("rigctld cerró la conexión")
            s = raw.decode(errors="replace").strip()
            out.append(s)
            if s.startswith("RPRT"):
                break
        return out

    async def _query(self, r, w, key: str, line: str, n: int = 1) -> list[str] | None:
        if key in self._no:
            return None
        res = await self._cmd(r, w, line, n)
        if res and res[0].startswith("RPRT") and res[0] != "RPRT 0":
            self._no.add(key)
            return None
        return res

    async def run(self):
        while True:
            w = None
            try:
                r, w = await asyncio.wait_for(asyncio.open_connection(self.host, self.port), 3)
                self._no.clear()
                self.x = RigExt()
                log.info("rigctl conectado a %s:%s", self.host, self.port)
                await self._discover(r, w)
                while True:
                    while not self._q.empty():
                        line = self._q.get_nowait()
                        if line.startswith("dimmer "):
                            await self._dimmer(r, w, int(line[7:]))
                            continue
                        res = await self._cmd(r, w, line)
                        if res and res[-1] != "RPRT 0":
                            log.info("rigctl: %s", res[-1])
                    f = await self._query(r, w, "f", "f")
                    if f and f[0].replace(".", "", 1).isdigit():
                        self.st.freq = int(float(f[0]))
                    m = await self._query(r, w, "m", "m", 2)
                    if m:
                        self.st.mode = norm_mode(m[0])
                        if len(m) > 1 and m[1].strip().isdigit() and int(m[1]) > 0:
                            self.st.bw = int(m[1])              # ancho del filtro que dice la emisora
                    t = await self._query(r, w, "t", "t")
                    if t:
                        self.st.ptt = t[0].strip() not in ("0", "")
                    lv = await self._query(r, w, "l", "l STRENGTH")
                    if lv:
                        try:
                            self.st.smeter = smeter_from_db(float(lv[0]))
                            self.st.level = float(lv[0])
                        except ValueError:
                            pass
                    i = await self._query(r, w, "i", "i")
                    if i and i[0].replace(".", "", 1).isdigit():
                        self.st.tx_freq = int(float(i[0]))
                    v = await self._query(r, w, "v", "v")
                    if v and v[0] in ("VFOA", "VFOB", "Main", "Sub"):
                        self.st.vfo = "B" if v[0] in ("VFOB", "Sub") else "A"
                    try:
                        await self._ext_poll(r, w)
                    except ValueError:
                        pass
                    self.st.link = True
                    self._wake.clear()
                    try:
                        await asyncio.wait_for(self._wake.wait(), self.poll)
                    except asyncio.TimeoutError:
                        pass
            except asyncio.CancelledError:
                raise
            except (OSError, ConnectionError, asyncio.TimeoutError, ValueError) as e:
                if self.st.link:
                    log.warning("rigctl %s:%s: %s", self.host, self.port, e)
                self.st.link = False
                self.st.smeter = -1
                self.st.level = None
                if w:
                    w.close()
                await asyncio.sleep(2)


class RigctldProcess:
    """Arranca y vigila ``rigctld -m MODELO -r PUERTO -s BAUDIOS -T 127.0.0.1 -t 4536``."""

    def __init__(self, cfg: dict):
        self.cfg = cfg
        self.proc = None
        self.last_error = ""

    def argv(self) -> list[str]:
        c = self.cfg
        exe = c.get("rigctld") or shutil.which("rigctld") or "rigctld"
        a = [exe, "-m", str(c["model"]), "-T", "127.0.0.1", "-t", str(c["internalPort"])]
        if int(c["model"]) not in (1, 2):              # 1 = Dummy, 2 = NET rigctl
            a += ["-r", c["device"], "-s", str(c["speed"])]
        if c.get("civ"):
            a += ["-c", str(c["civ"])]
        if c.get("conf"):
            a += ["-C", c["conf"]]
        return a

    async def run(self):
        backoff = 2
        while True:
            try:
                argv = self.argv()
                log.info("arrancando %s", " ".join(argv))
                self.proc = await asyncio.create_subprocess_exec(*argv, stdout=asyncio.subprocess.DEVNULL,
                                                                 stderr=asyncio.subprocess.PIPE)
                err = await self.proc.stderr.read()
                rc = await self.proc.wait()
                tail = err.decode(errors="replace").strip().splitlines()
                self.last_error = tail[-1] if tail else f"exit {rc}"
                log.warning("rigctld terminó (%s): %s", rc, self.last_error)
            except FileNotFoundError:
                self.last_error = "rigctld no instalado (apt install libhamlib-utils)"
                log.error(self.last_error)
            except asyncio.CancelledError:
                await self.stop()
                raise
            await asyncio.sleep(backoff)
            backoff = min(backoff * 2, 30)

    async def stop(self):
        if self.proc and self.proc.returncode is None:
            self.proc.terminate()
            try:
                await asyncio.wait_for(self.proc.wait(), 3)
            except asyncio.TimeoutError:
                self.proc.kill()


# ---------------------------------------------------------------------------------------------------------------------- SDRconnect
def ws_frame(opcode: int, payload: bytes) -> bytes:
    """Trama de cliente WebSocket (con máscara)."""
    mask = os.urandom(4)
    n = len(payload)
    h = bytes([0x80 | opcode])
    if n < 126:
        h += bytes([0x80 | n])
    elif n < 65536:
        h += bytes([0x80 | 126]) + n.to_bytes(2, "big")
    else:
        h += bytes([0x80 | 127]) + n.to_bytes(8, "big")
    return h + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(payload))


async def ws_read(r, max_bytes: int = 1 << 16) -> tuple[int, bytes]:
    h = await r.readexactly(2)
    op = h[0] & 0x0F
    n = h[1] & 0x7F
    if n == 126:
        n = int.from_bytes(await r.readexactly(2), "big")
    elif n == 127:
        n = int.from_bytes(await r.readexactly(8), "big")
    mask = await r.readexactly(4) if h[1] & 0x80 else None
    if n > max_bytes:                                   # espectro, audio: se descarta
        left = n
        while left:
            left -= len(await r.readexactly(min(left, 65536)))
        return op, b""
    p = await r.readexactly(n)
    if mask:
        p = bytes(b ^ mask[i % 4] for i, b in enumerate(p))
    return op, p


SDR_NOTES = "/tmp/aprs-lora-plus-sdr"


def sdr_held_by(kind: str = "sdrplay", notes: str = SDR_NOTES, proc: str = "/proc") -> list[str]:
    """Qué programas dicen tener un receptor de esa clase. Navtex y Wefax dejan una nota mientras lo tienen
    (<programa>.<pid>, con «sdrplay» o «rtlsdr» y el número de serie); la de un proceso que ya no existe no cuenta.
    Es una pista para el aviso de la página, no un bloqueo."""
    out: list[str] = []
    try:
        names = sorted(os.listdir(notes))
    except OSError:
        return out
    for fn in names:
        prog, _, pid = fn.rpartition(".")
        if not prog or not pid.isdigit() or not os.path.isdir(os.path.join(proc, pid)):
            continue
        try:
            with open(os.path.join(notes, fn), "r", encoding="ascii", errors="replace") as f:
                first = f.readline(100).split()
        except OSError:
            continue
        prog = re.sub(r"[^A-Za-z0-9 +_.-].*", "", prog)[:30].strip()      # acaba en una página: solo letras y poco más
        if first and first[0] == kind and prog and prog not in out:
            out.append(prog)
    return out


class SdrConnectRig(Rig):
    """SDRconnect de SDRplay: API WebSocket 1.0.x (JSON event_type / property / device / value). Solo recibe."""

    receiver = True
    READ = ("device_vfo_frequency", "demodulator", "device_center_frequency", "device_sample_rate", "signal_power")
    AUDIO_FORMS = (("true", "false"), (True, False), ("1", "0"))    # cómo decir «encendido» / «apagado»
    BIN_AUDIO = 1                                       # mensajes binarios: 2 bytes de tipo (1 sonido, 2 I/Q, 3 espectro)

    @staticmethod
    def audio_msg(value) -> str:
        return json.dumps({"event_type": "audio_stream_enable", "property": "", "device": "primary", "value": value}, separators=(",", ":"))

    def audio_sync(self, now: float | None = None):
        """Pide o deja de pedir el sonido según haya quien escuche. Se llama cada medio segundo."""
        hub = self.audio
        if hub is None or not self._w:
            return
        now = time.monotonic() if now is None else now
        want = hub.wanted and self.started is True
        if want and not self._audio_on:
            self._audio_on, self._audio_since, self.audio_failed = True, now, False
            self._send(self.audio_msg(self.AUDIO_FORMS[self._audio_form][0]))
        elif not want and self._audio_on:
            self._audio_on = False
            self._send(self.audio_msg(self.AUDIO_FORMS[self._audio_form][1]))
        elif want and not hub.receiving(now) and now - self._audio_since > 3.0 and not self.audio_failed:
            # pedido hace 3 s y no llega nada: se prueba con la siguiente forma del valor
            if self._audio_form + 1 < len(self.AUDIO_FORMS):
                self._audio_form += 1
                self._audio_since = now
                log.info("SDRconnect: no llega sonido; se pide de otra forma (%r)", self.AUDIO_FORMS[self._audio_form][0])
                self._send(self.audio_msg(self.AUDIO_FORMS[self._audio_form][0]))
            else:
                self.audio_failed = True
                self._audio_form = 0
                log.warning("SDRconnect: se pidió el sonido de todas las formas y no llega")

    def on_binary(self, p: bytes):
        """Mensaje binario de SDRconnect: 2 bytes de tipo y los datos. El sonido: 48 kHz, dos canales, 16 bits."""
        if self.audio is not None and len(p) > 6 and int.from_bytes(p[:2], "little") == self.BIN_AUDIO:
            self.audio.feed(left_channel(p[2:]))

    def __init__(self, host: str, port: int = 5454, name: str = "", autostart: bool = True):
        super().__init__()
        self.host, self.port, self.name = host, int(port), name
        # SDRconnect sin pantalla (SDRconnect_headless) arranca con el receptor elegido pero parado: nadie pulsa «Play».
        # Con autostart, si al conectar dice que está parado, se le manda que empiece (una vez por conexión).
        self.autostart = bool(autostart)
        self.started: bool | None = None                # lo que dice SDRconnect; None = aún no lo ha dicho
        self._start_sent = False
        # Sonido: solo se le pide mientras alguien escucha (audio.AudioHub). La orden es «audio_stream_enable»; cómo
        # quiere el valor no está en la documentación que se pudo leer, así que si no llega sonido se prueban otras formas.
        self.audio = None                               # AudioHub, lo pone Cat
        self._audio_on = False
        self._audio_form = 0                            # índice en AUDIO_FORMS
        self._audio_since = 0.0
        self.audio_failed = False                       # se pidió de todas las formas y no llegó nada
        # Tomas de antena (RSPdx / RSPdx-R2: tres; RSP2, RSPduo...): los nombres los da SDRconnect, aquí no se inventan.
        self.antennas: list[str] = []
        self.antenna = ""
        self.lna: int | None = None                     # paso de ganancia de RF (lna_state) y sus límites
        self.lna_min: int | None = None
        self.lna_max: int | None = None
        self.want_antenna = ""                          # cat.antenna: la toma que se pone al arrancar
        self.want_profile = ""                          # cat.profile: perfil de equipo que se aplica al arrancar
        self.x = RigExt()                               # sonido y filtros de SDRconnect
        self.snr: float | None = None                   # relación señal / ruido que mide SDRconnect, dB
        self.center = 0
        self.sample_rate = 0.0
        self.dbm = -200.0
        self._w = None

    DEVICE = ("valid_antennas", "active_antenna", "lna_state", "lna_state_min", "lna_state_max")
    # Sonido y filtros de SDRconnect que su API deja tocar (1.0.4). No hay supresor de ruido impulsivo (NB) ni filtros de
    # rechazo (notch) en la API: esos solo se manejan desde SDRconnect con pantalla.
    # nombre del mando en la WebUI -> propiedad de SDRconnect
    FUNCS = {"SQL": "squelch_enable", "NR": "noise_reduction_enable", "AAGC": "agc_enable", "AFILT": "audio_filter",
             "ALIM": "audio_limiters", "MUTE": "audio_mute", "DEEMP": "nfm_deemphasis_enable", "STEREO": "wfm_stereo_enable"}
    LEVELS = {"AF": "audio_volume_percent", "NR": "noise_reduction_strength", "SQLT": "squelch_threshold", "AAGCT": "agc_threshold"}
    PERCENT = ("AF", "NR")                              # van de 0 a 100 en SDRconnect y de 0 a 1 en la WebUI
    LOWCUT = {"AM": "am_lowcut_frequency", "AMS": "am_lowcut_frequency", "USB": "ssb_lowcut_frequency", "LSB": "ssb_lowcut_frequency",
              "CW": "ssb_lowcut_frequency", "CWR": "ssb_lowcut_frequency", "PKTUSB": "ssb_lowcut_frequency", "PKTLSB": "ssb_lowcut_frequency",
              "RTTY": "ssb_lowcut_frequency", "RTTYR": "ssb_lowcut_frequency", "FM": "nfm_lowcut_frequency", "PKTFM": "nfm_lowcut_frequency"}

    def modes(self) -> list[str]:
        return ["LSB", "USB", "CW", "AM", "AMS", "FM", "WFM"]         # los siete demoduladores de la API 1.0.4

    def _audio_props(self) -> list[str]:
        lc = self.LOWCUT.get(self.st.mode)
        return list(self.FUNCS.values()) + list(self.LEVELS.values()) + ([lc] if lc else []) + ["signal_snr"]

    def ext(self) -> RigExt | None:
        return self.x if self.x.any() else None

    def set_func(self, name: str, on: bool) -> bool:
        p = self.FUNCS.get(name)
        if not self._w or not p or name not in self.x.fn:   # solo lo que SDRconnect ha contestado tener
            return False
        self.x.fn[name] = bool(on)
        self._send(self.msg("set_property", p, "true" if on else "false"))
        self._send(self.msg("get_property", p))
        return True

    def set_level(self, name: str, v: float) -> bool:
        if name == "LOWCUT":
            p = self.LOWCUT.get(self.st.mode)
            if not self._w or not p or "LOWCUT" not in self.x.lv or not 0 <= v <= 5000:
                return False
            val = str(int(v))
        else:
            p = self.LEVELS.get(name)
            if not self._w or not p or name not in self.x.lv or not -200 <= v <= 200:
                return False
            if name in self.PERCENT and not 0 <= v <= 1:
                return False
            val = str(int(round(v * 100))) if name in self.PERCENT else f"{v:g}"
        self.x.lv[name] = float(v)
        self._send(self.msg("set_property", p, val))
        self._send(self.msg("get_property", p))
        return True

    def _audio_text(self, prop: str, v: str) -> bool:
        """Una respuesta de sonido o filtros. True si era una de ellas."""
        for name, p in self.FUNCS.items():
            if p == prop:
                if v.strip().lower() in ("true", "false"):
                    self.x.fn[name] = v.strip().lower() == "true"
                    if name not in self.x.set_fn:
                        self.x.set_fn.append(name)
                return True
        try:
            for name, p in self.LEVELS.items():
                if p == prop:
                    if v.strip() != "":
                        self.x.lv[name] = float(v) / 100.0 if name in self.PERCENT else float(v)
                        if name not in self.x.set_lv:
                            self.x.set_lv.append(name)
                    return True
            if prop in self.LOWCUT.values():
                if prop == self.LOWCUT.get(self.st.mode) and v.strip() != "":
                    self.x.lv["LOWCUT"] = float(v)
                    if "LOWCUT" not in self.x.set_lv:
                        self.x.set_lv.append("LOWCUT")
                return True
            if prop == "signal_snr":
                if v.strip() != "":
                    self.snr = float(v)
                return True
        except ValueError:
            return True
        return False

    def set_antenna(self, name: str) -> bool:
        name = str(name).strip()
        # solo una de las que SDRconnect dice tener; sin lista (receptor parado) no se sabe cuáles hay
        if not self._w or not name or name not in self.antennas:
            return False
        self._send(self.msg("set_property", "active_antenna", name))
        self._send(self.msg("get_property", "active_antenna"))
        return True

    def set_rf_gain(self, v: int) -> bool:
        if not self._w or self.lna_min is None or self.lna_max is None or not self.lna_min <= int(v) <= self.lna_max:
            return False
        self._send(self.msg("set_property", "lna_state", str(int(v))))
        self._send(self.msg("get_property", "lna_state"))
        return True

    def apply_profile(self, name: str) -> bool:
        """Perfil de equipo de SDRconnect (se crea en SDRconnect con pantalla). Es la única vía de la API para lo que no
        tiene propiedad: Bias-T, filtros de rechazo, HDR."""
        name = str(name).strip()
        if not self._w or not name or len(name) > 60:
            return False
        self._send(self.msg("apply_device_profile", "", name))
        for p in self.READ + self.DEVICE:
            self._send(self.msg("get_property", p))
        return True

    def extra_event(self) -> dict:
        d: dict = {}
        if self.started is not None:
            d["run"] = self.started
            if not self.started:
                held = sdr_held_by("sdrplay")
                if held:
                    d["busy"] = ", ".join(held)        # parado y otro programa dice tener el SDRplay
        if self.antennas:
            d["ants"], d["ant"] = self.antennas, self.antenna
        if self.lna is not None and self.lna_min is not None and self.lna_max is not None:
            d["lna"], d["lnaR"] = self.lna, [self.lna_min, self.lna_max]
        if self.snr is not None and self.started:
            d["snr"] = round(self.snr, 1)
        if self.audio is not None:
            # sonido: quién escucha, si llega y su nivel (0 a 100); «fail» = SDRconnect no lo manda
            a = {"n": self.audio.listeners, "rx": self.audio.receiving()}
            if a["rx"]:
                a["pk"] = round(self.audio.peak * 100 / 32767)
            if self.audio_failed:
                a["fail"] = True
            d["au"] = a
        return d

    @staticmethod
    def msg(event: str, prop: str, value: str = "") -> str:
        return json.dumps({"event_type": event, "property": prop, "device": "primary", "value": value}, separators=(",", ":"))

    def _send(self, text: str):
        if self._w:
            self._w.write(ws_frame(1, text.encode()))

    def set_freq(self, hz: int) -> bool:
        if not self._w:
            return False
        hz = int(hz)
        # sin saber aún el centro o el ancho (receptor recién arrancado), se mueve también el centro
        if self.sample_rate <= 0 or self.center <= 0 or abs(hz - self.center) > self.sample_rate * 0.4:
            self._send(self.msg("set_property", "device_center_frequency", str(hz)))
            self.center = hz
        self._send(self.msg("set_property", "device_vfo_frequency", str(hz)))
        self.st.freq = hz
        return True

    def set_tone(self, dhz: int) -> bool:
        return True                     # receptor: nada que emitir

    def set_bandwidth(self, hz: int) -> bool:
        if not self._w:
            return False
        self._send(self.msg("set_property", "filter_bandwidth", str(int(hz))))
        self.st.bw = int(hz)
        return True

    def set_mode(self, mode: str) -> bool:
        m = norm_mode(mode)
        # nombres de Hamlib -> demoduladores de SDRconnect (AMS = AM síncrona, «SAM»). RTTY no lo tiene: banda lateral
        # (la API 1.0.4 da siete demoduladores: AM, USB, LSB, CW, SAM, NFM y WFM; no hay DSB)
        d = {"FM": "NFM", "PKTFM": "NFM", "WFM": "WFM", "AM": "AM", "AMS": "SAM", "SAM": "SAM",
             "USB": "USB", "PKTUSB": "USB", "RTTYR": "USB", "LSB": "LSB", "PKTLSB": "LSB", "RTTY": "LSB",
             "CW": "CW", "CWR": "CW"}.get(m)
        if not d or not self._w:
            return False
        self._send(self.msg("set_property", "demodulator", d))
        self.st.mode = m
        return True

    def on_text(self, text: str):
        try:
            d = json.loads(text)
        except ValueError:
            return
        prop, v = d.get("property") or "", d.get("value")
        if not prop:
            return
        v = "" if v is None else str(v)
        if prop == "started":
            was, self.started = self.started, v.strip().lower() == "true"
            if self.started:
                if was is not True:                     # acaba de arrancar: ahora sí hay frecuencia, centro, ancho y antenas
                    if self.want_profile:
                        self._send(self.msg("apply_device_profile", "", self.want_profile))
                    for p in self.READ + self.DEVICE + tuple(self._audio_props()):
                        self._send(self.msg("get_property", p))
            elif self.autostart and not self._start_sent:
                self._start_sent = True
                log.info("SDRconnect: el receptor está parado; se le manda arrancar")
                self._send(self.msg("device_stream_enable", "", "true"))
                self._send(self.msg("get_property", "started"))
            return
        if self._audio_text(prop, v):
            return
        if prop == "valid_antennas":
            self.antennas = [a.strip() for a in v.split(",") if a.strip()][:8]
            if self.want_antenna and self.want_antenna in self.antennas and self.antenna != self.want_antenna:
                self._send(self.msg("set_property", "active_antenna", self.want_antenna))
                self._send(self.msg("get_property", "active_antenna"))
            return
        if prop == "active_antenna":
            self.antenna = v.strip()
            return
        try:
            if prop in ("lna_state", "lna_state_min", "lna_state_max"):
                if v != "":
                    setattr(self, {"lna_state": "lna", "lna_state_min": "lna_min", "lna_state_max": "lna_max"}[prop], int(float(v)))
                return
            if prop == "device_vfo_frequency" and float(v) > 0:
                self.st.freq = int(round(float(v)))
            elif prop == "device_center_frequency" and float(v) > 0:
                self.center = int(round(float(v)))
            elif prop == "device_sample_rate":
                self.sample_rate = float(v)
            elif prop == "demodulator":
                # lo que se pidió manda mientras SDRconnect siga en el demodulador que le corresponde (DIG = USB, RTTY = LSB…)
                mine = {"NFM": "FM", "SAM": "AMS"}.get(v, v)
                same = {"PKTFM": "FM", "PKTUSB": "USB", "RTTYR": "USB", "PKTLSB": "LSB", "RTTY": "LSB", "CWR": "CW"}
                if same.get(self.st.mode) != mine:
                    self.st.mode = mine
            elif prop == "signal_power" and v:
                self.dbm = float(v)
                self.st.smeter = smeter_from_db(self.dbm + 73.0)
                self.st.level = self.dbm + 73.0
            elif prop == "filter_bandwidth" and v:
                self.st.bw = int(float(v))
        except ValueError:
            pass

    async def run(self):
        while True:
            w = None
            try:
                r, w = await asyncio.wait_for(asyncio.open_connection(self.host, self.port), 3)
                key = base64.b64encode(os.urandom(16)).decode()
                w.write((f"GET / HTTP/1.1\r\nHost: {self.host}:{self.port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                         f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\nUser-Agent: APRS-LoRa-Plus-Rotor\r\n\r\n").encode())
                await w.drain()
                head = await asyncio.wait_for(r.readuntil(b"\r\n\r\n"), 5)
                if b" 101" not in head.split(b"\r\n", 1)[0]:
                    raise ConnectionError("no es un servidor WebSocket")
                self._w = w
                self.st.link = True
                log.info("SDRconnect conectado a %s:%s", self.host, self.port)
                self.started, self._start_sent = None, False
                self._audio_on = False
                self.x, self.snr = RigExt(), None
                self._send(self.msg("get_property", "started"))
                for p in self.READ:
                    self._send(self.msg("get_property", p))
                poller = asyncio.create_task(self._poll())
                try:
                    while True:
                        op, p = await asyncio.wait_for(ws_read(r), 8)
                        if op == 1:
                            self.on_text(p.decode(errors="replace"))
                        elif op == 2:
                            self.on_binary(p)
                        elif op == 9:
                            w.write(ws_frame(10, p))
                        elif op == 8:
                            raise ConnectionError("SDRconnect cerró")
                finally:
                    poller.cancel()
            except asyncio.CancelledError:
                raise
            except (OSError, ConnectionError, asyncio.TimeoutError, asyncio.IncompleteReadError, asyncio.LimitOverrunError) as e:
                if self.st.link:
                    log.warning("SDRconnect: %s", e)
            self._w = None
            self.st.link = False
            self.st.smeter = -1
            if w:
                w.close()
            await asyncio.sleep(3)

    async def _poll(self):
        i = 0
        while True:
            await asyncio.sleep(0.5)
            self.audio_sync()
            self._send(self.msg("get_property", "signal_power"))
            i += 1
            if i % 4 == 0:
                self._send(self.msg("get_property", "device_vfo_frequency"))
                self._send(self.msg("get_property", "demodulator"))
            if i % 20 == 0:                             # cada 10 s: ¿sigue en marcha? ¿qué antena y ganancia tiene?
                self._send(self.msg("get_property", "started"))
                if self.started:
                    for p in list(self.DEVICE) + self._audio_props():
                        self._send(self.msg("get_property", p))
            elif i % 20 == 10 and self.started:         # entre medias, la relación señal / ruido
                self._send(self.msg("get_property", "signal_snr"))
            if self._w:
                await self._w.drain()


# ---------------------------------------------------------------------------------------------------------------------- seguimiento
class CatTracker:
    """Doppler: el cliente (app, tracker) manda bajada / subida nominales y la velocidad radial (km/s, + = se aleja)."""

    def __init__(self, min_step: int = 50, min_s: float = 0.5, timeout_s: float = 15.0):
        self.enabled = True
        self.active = False
        self.name = ""
        self.dl = self.ul = 0
        self.rr = 0.0
        self.upd = 0.0
        self.min_step, self.min_s, self.timeout_s = min_step, min_s, timeout_s
        self.doppler = 0
        self._sent_dl = self._sent_ul = 0
        self._last = 0.0

    def update(self, name: str, dl: int, ul: int, rr: float, now: float | None = None):
        self.name, self.dl, self.ul, self.rr = name, int(dl), int(ul), float(rr)
        self.upd = time.monotonic() if now is None else now
        self.active = True

    def reset(self):
        self._sent_dl = self._sent_ul = 0

    def step(self, rig: Rig, now: float | None = None):
        now = time.monotonic() if now is None else now
        if self.active and now - self.upd > self.timeout_s:
            self.active, self.doppler = False, 0
        if not self.active or not self.enabled or not rig.st.link or now - self._last < self.min_s:
            return
        if self.dl:
            f = doppler_rx(self.dl, self.rr)
            self.doppler = f - self.dl
            if not self._sent_dl or abs(f - self._sent_dl) >= self.min_step:
                rig.set_freq(f)
                self._sent_dl, self._last = f, now
        if self.ul:
            f = doppler_tx(self.ul, self.rr)
            if not self._sent_ul or abs(f - self._sent_ul) >= self.min_step:
                if rig.set_tx_freq(f):
                    self._sent_ul = f
                self._last = now


# ---------------------------------------------------------------------------------------------------------------------- servidor rigctld
DUMP_STATE = ("0\n2\n2\n"
              "100000.000000 3000000000.000000 0x1dff -1 -1 0x3 0x0\n0 0 0 0 0 0 0\n"
              "1800000.000000 3000000000.000000 0x1dbf 1000 100000 0x3 0x0\n0 0 0 0 0 0 0\n"
              "0x1dff 1\n0x1dff 10\n0x1dff 100\n0x1dff 1000\n0 0\n"
              "0x82 500\n0x82 200\n0x82 2000\n0x0c 2400\n0x0c 1800\n0x0c 3000\n0xc00 3000\n"
              "0x1021 15000\n0x1021 6000\n0x1021 10000\n0x40 230000\n0 0\n"
              "0\n0\n0\n0\n0\n0\n0x10\n0x10\n0x40000000\n0\n0\n0\n")

SHORT = {"f": "get_freq", "F": "set_freq", "m": "get_mode", "M": "set_mode", "v": "get_vfo", "V": "set_vfo",
         "t": "get_ptt", "T": "set_ptt", "s": "get_split_vfo", "S": "set_split_vfo", "i": "get_split_freq",
         "I": "set_split_freq", "x": "get_split_mode", "X": "set_split_mode", "l": "get_level", "L": "set_level",
         "c": "get_ctcss_tone", "C": "set_ctcss_tone", "u": "get_func", "U": "set_func",
         "_": "get_info", "1": "dump_caps", "q": "quit", "Q": "quit"}


class RigctlSession:
    """Servidor del protocolo de rigctld (Hamlib NET rigctl), como rc_rigctld.h."""

    def __init__(self):
        self.buf = b""
        self.last_tone = 0

    def feed(self, data: bytes, rig: Rig) -> tuple[bytes, bool]:
        self.buf += data
        out, close = [], False
        while b"\n" in self.buf:
            line, self.buf = self.buf.split(b"\n", 1)
            o, c = self.handle(line.decode(errors="replace").strip("\r").strip(), rig)
            out.append(o)
            close = close or c
            if c:
                break
        if len(self.buf) > 256:
            self.buf = b""
        return "".join(out).encode(), close

    @staticmethod
    def _rprt(code: int) -> str:
        return f"RPRT {-code if code else 0}\n"

    def handle(self, raw: str, rig: Rig) -> tuple[str, bool]:
        if not raw:
            return "", False
        if raw[0] in "+;|,":
            return self._rprt(4), False
        if raw[0] == "\\":
            t = raw[1:].split()
            if not t:
                return "", False
            cmd, t = t[0], t[1:]
        else:
            cmd = SHORT.get(raw[0])
            t = raw[1:].split()
            if not cmd:
                return self._rprt(4), False
        st = rig.st

        def num(s):
            try:
                v = float(s)
                return int(round(v)) if 0 < v < 1e11 else None
            except ValueError:
                return None
        if cmd == "get_freq":
            return f"{st.freq}\n", False
        if cmd == "set_freq":
            f = num(t[-1]) if t else None
            return (self._rprt(1) if f is None else self._rprt(0 if rig.set_freq(f) else 9)), False
        if cmd == "get_mode":
            m = st.mode or "USB"
            return f"{m}\n{passband(m)}\n", False
        if cmd == "set_mode":
            if not t:
                return self._rprt(1), False
            if t[0] == "?":
                return "LSB USB CW CWR AM FM WFM RTTY RTTYR PKTLSB PKTUSB PKTFM\n", False
            return self._rprt(0 if rig.set_mode(t[0]) else 1), False
        if cmd == "get_vfo":
            return ("VFOB\n" if st.vfo == "B" else "VFOA\n"), False
        if cmd == "set_vfo":
            if not t:
                return self._rprt(1), False
            if t[0] == "?":
                return "VFOA VFOB Main Sub currVFO\n", False
            want = {"VFOA": "A", "Main": "A", "MAIN": "A", "VFOB": "B", "Sub": "B", "SUB": "B"}.get(t[0])
            if want is None and t[0] not in ("currVFO", "VFO"):
                return self._rprt(1), False
            return self._rprt(0 if rig.set_vfo(want or st.vfo) else 9), False
        if cmd == "get_ptt":
            return ("1\n" if st.ptt else "0\n"), False
        if cmd == "set_ptt":
            try:
                on = float(t[-1]) != 0
            except (ValueError, IndexError):
                return self._rprt(1), False
            return self._rprt(0 if rig.set_ptt(on) else 9), False
        if cmd == "get_split_vfo":
            return ("1\n" if st.split else "0\n") + ("VFOA\n" if st.vfo == "B" else "VFOB\n"), False
        if cmd == "set_split_vfo":
            try:
                on = float(t[0]) != 0
            except (ValueError, IndexError):
                return self._rprt(1), False
            return self._rprt(0 if rig.set_split(on) else 9), False
        if cmd == "get_split_freq":
            return f"{st.tx_freq}\n", False
        if cmd == "set_split_freq":
            f = num(t[-1]) if t else None
            return (self._rprt(1) if f is None else self._rprt(0 if rig.set_tx_freq(f) else 9)), False
        if cmd == "get_split_mode":
            m = st.tx_mode or st.mode or "USB"
            return f"{m}\n{passband(m)}\n", False
        if cmd == "set_split_mode":
            return self._rprt(0), False
        if cmd == "get_level":
            if t and t[-1] == "STRENGTH":
                return f"{smeter_db(st.smeter)}\n", False
            if t and t[-1] == "RAWSTR":
                return f"{max(0, st.smeter) * 16}\n", False
            if t and t[0] == "?":
                return "STRENGTH RAWSTR\n", False
            return self._rprt(4), False
        if cmd == "get_ctcss_tone":
            return f"{st.tone}\n", False
        if cmd == "set_ctcss_tone":
            try:
                v = int(round(float(t[-1])))
            except (ValueError, IndexError):
                return self._rprt(1), False
            if not 0 <= v <= 2600:
                return self._rprt(1), False
            if v:
                self.last_tone = v
            return self._rprt(0 if rig.set_tone(v) else 9), False
        if cmd == "get_func":
            if t and t[0] == "?":
                return "TONE\n", False
            if t and t[-1] == "TONE":
                return ("1\n" if st.tone else "0\n"), False
            return self._rprt(4), False
        if cmd == "set_func":
            if len(t) < 2 or t[-2] != "TONE":
                return self._rprt(4 if len(t) >= 2 else 1), False
            try:
                on = float(t[-1]) != 0
            except ValueError:
                return self._rprt(1), False
            if not on:
                return self._rprt(0 if rig.set_tone(0) else 9), False
            return self._rprt(0 if st.tone or rig.set_tone(self.last_tone or 670) else 9), False
        if cmd == "get_info":
            return f"{rig.info()}\n", False
        if cmd == "get_powerstat":
            return "1\n", False
        if cmd == "chk_vfo":
            return "0\n", False
        if cmd == "dump_state":
            return DUMP_STATE, False
        if cmd == "dump_caps":
            return "Model name:\tAPRS LoRa+ Rotor CAT\nMfg name:\tEA7JRS\n", False
        if cmd == "quit":
            return self._rprt(0), True
        return self._rprt(4), False


# ---------------------------------------------------------------------------------------------------------------------- conjunto
class Cat:
    """Lo que arranca el demonio según ``cat.type``."""

    def __init__(self, cfg: dict):
        self.cfg = cfg
        self.proc: RigctldProcess | None = None
        self.rig: Rig | None = None
        self.audio: AudioHub | None = None              # sonido del equipo, si lo da (por ahora, SDRconnect)
        self.decoder: Decoder | None = None             # CW, RTTY y PSK sobre ese sonido
        self.beacons: Beacons | None = None             # FT8, FT4, WSPR, FST4W y balizas de CW sobre ese sonido
        self.tracker = CatTracker(int(cfg.get("trackStep", 50)))
        self._ptt_since = 0.0
        t = cfg.get("type", "none")
        model = cfg.get("name") or ""
        if t == "hamlib":
            self.proc = RigctldProcess(cfg)
            self.rig = RigctlClientRig("127.0.0.1", int(cfg["internalPort"]),
                                       f"{model or 'Hamlib ' + str(cfg['model'])} · Hamlib {cfg['model']} · {cfg['speed']}",
                                       int(cfg.get("pollMs", 300)))
            self.rig.extended = True
            self.rig.act = ACT_HAMLIB + (ACT_FT891 if int(cfg.get("model") or 0) == HAMLIB_FT891 else ())
        elif t == "rigctl":
            port = int(cfg.get("port") or 4532)
            self.rig = RigctlClientRig(cfg["host"], port, f"{model or 'SDR'} · rigctl {cfg['host']}:{port}", int(cfg.get("pollMs", 300)))
        elif t == "sdrconnect":
            port = int(cfg.get("port") or 5454)
            self.rig = SdrConnectRig(cfg["host"], port, f"{model or 'SDRplay'} · SDRconnect {cfg['host']}:{port}",
                                     autostart=cfg.get("start", True) is not False)
            self.audio = AudioHub()
            self.rig.audio = self.audio
            self.decoder = Decoder(self.audio)
            self.beacons = Beacons(self.audio, dial=lambda: self.rig.st.freq, decoder=self.decoder)   # la posición la pone el programa
            self.rig.want_antenna = str(cfg.get("antenna") or "").strip()[:40]
            self.rig.want_profile = str(cfg.get("profile") or "").strip()[:60]
        if self.rig:
            self.rig.allow_ptt = bool(cfg.get("ptt")) and not self.rig.receiver

    def ptt_allowed(self) -> bool:
        return bool(self.rig and self.rig.allow_ptt)

    async def run(self):
        if not self.rig:
            return
        if self.proc:
            asyncio.create_task(self.proc.run())
            await asyncio.sleep(1)
        asyncio.create_task(self.rig.run())
        max_s = float(self.cfg.get("pttMaxS", 180))
        while True:
            await asyncio.sleep(0.25)
            self.tracker.step(self.rig)
            if self.rig.st.ptt:
                if not self._ptt_since:
                    self._ptt_since = time.monotonic()
                elif time.monotonic() - self._ptt_since > max_s:
                    log.warning("PTT soltado por tiempo")
                    self.rig.set_ptt(False)
                    self._ptt_since = 0
            else:
                self._ptt_since = 0

    def event(self) -> dict:
        r, s, t = self.rig, self.rig.st, self.tracker
        d = {"e": "cat", "rig": r.info(), "l": s.link, "f": s.freq, "m": s.mode, "sp": s.split, "v": s.vfo,
             "ptt": s.ptt, "sm": s.smeter, "pa": self.ptt_allowed(),
             "tr": {"en": t.enabled, "on": t.active, "n": t.name, "dop": t.doppler}}
        if s.tx_freq and not r.receiver:
            d["tf"] = s.tx_freq
        if s.tone:
            d["tn"] = s.tone / 10
        if s.level is not None:
            d["lv"] = round(s.level, 1)
        if s.bw:
            d["bw"] = s.bw
        x = r.ext()
        if x:
            d["x"] = x.event()
        d.update(r.extra_event())
        if self.decoder is not None:
            d["dc"] = 1 if self.decoder.on else 0       # hay descodificador, y si está encendido
        if self.beacons is not None:
            d["bc"] = 1 if self.beacons.on else 0       # hay balizas, y si están encendidas
        ms = r.modes()
        if ms:
            d["modes"] = ms
        a = r.actions()
        if a:
            d["act"] = a
            d["txok"] = self.ptt_allowed()
        b = rigtools.band_of(s.freq)
        if b >= 0:
            d["band"] = rigtools.BANDS[b][0]
        b = rigtools.ibp_band_of(s.freq)
        if b >= 0:
            d["ibp"] = rigtools.BEACONS[rigtools.ibp_on_air(b, time.time())][0]
        return d

    async def rigctld_client(self, reader, writer):
        s = RigctlSession()
        try:
            while data := await reader.read(256):
                out, close = s.feed(data, self.rig)
                if out:
                    writer.write(out)
                    await writer.drain()
                if close:
                    break
        except ConnectionError:
            pass
        finally:
            writer.close()
