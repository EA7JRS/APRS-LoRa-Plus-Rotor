# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Descodificador de modos de texto sobre el sonido del equipo: CW, RTTY y BPSK31 / 63.

Solo recibe. Es el mismo trabajo que `Modems.kt` de la app APRS LoRa+ para Android, pasado a Python sin más que la
biblioteca estándar. Como allí, la tabla varicode, las tablas Baudot y el método de sincronía de símbolo de PSK
(syncbuf / bitclk) vienen de fldigi 4.1 (W1HKJ y colaboradores, GPL-3.0-or-later: psk.cxx, pskvaricode.cxx,
rtty.cxx); lo demás está escrito aquí.

El sonido entra a 48 kHz (audio.AudioHub), se baja a 8 kHz y va al módem elegido. Además se calcula un espectro
(0 a 4 kHz) para la cascada de la WebUI.
"""

from __future__ import annotations

import asyncio
import base64
import cmath
import math
from operator import mul

RATE = 8000                 # con lo que trabajan los módems
IN_RATE = 48000             # lo que da audio.AudioHub
DECIM_IN = IN_RATE // RATE

MODES = ("cw", "rtty", "psk31", "psk63")
TEXT_MAX = 4000             # letras que se guardan
WF_BINS = 256               # puntos de cada fila de la cascada: 0 a 4 kHz, 15,6 Hz cada uno
WF_KEEP = 40                # filas que se guardan (unas 4 por segundo)
FFT_N = 512


# ---------------------------------------------------------------------------------------------------------------------- filtros
def low_pass(taps: int, cutoff: float, rate: float) -> list[float]:
    """Paso bajo: sinc con ventana de Blackman, ganancia 1."""
    n = taps + 1 if taps % 2 == 0 else taps
    fc = cutoff / rate
    m = n - 1
    h = []
    for i in range(n):
        x = i - m / 2.0
        s = 2 * fc if x == 0 else math.sin(2 * math.pi * fc * x) / (math.pi * x)
        h.append(s * (0.42 - 0.5 * math.cos(2 * math.pi * i / m) + 0.08 * math.cos(4 * math.pi * i / m)))
    t = sum(h)
    return [v / t for v in h]


class Decimator:
    """Paso bajo y una muestra de cada `decim`, sobre números reales. Guarda su estado entre bloques."""

    def __init__(self, taps: list[float], decim: int):
        self.h, self.decim, self.n = taps, decim, len(taps)
        self.tail: list[float] = [0.0] * (self.n - 1)
        self.skip = 0                                   # muestras del bloque siguiente que faltan hasta la próxima salida

    def process(self, x: list[float]) -> list[float]:
        buf = self.tail + x
        n, h, d = self.n, self.h, self.decim
        out = [sum(map(mul, h, buf[i:i + n])) for i in range(self.skip, len(x), d)]
        self.skip = (self.skip - len(x)) % d
        self.tail = buf[len(buf) - (n - 1):]
        return out


class Downconverter:
    """Mezclador complejo y paso bajo con diezmado: sonido a RATE -> banda base a RATE / decim."""

    def __init__(self, cutoff: float, decim: int, taps: int = 0, max_taps: int = 511):
        n = taps if taps > 0 else max(31, min(max_taps, int(4.0 * RATE / cutoff)))
        self.h = low_pass(n, cutoff, RATE)
        self.n, self.decim = len(self.h), decim
        self.re: list[float] = [0.0] * (self.n - 1)
        self.im: list[float] = [0.0] * (self.n - 1)
        self.skip = 0
        self.phase = 0.0

    def process(self, x: list[float], freq_hz: float) -> tuple[list[float], list[float]]:
        w = 2 * math.pi * freq_hz / RATE
        ph = self.phase
        cos, sin = math.cos, math.sin
        phs = [ph + w * i for i in range(len(x))]
        self.phase = (ph + w * len(x)) % (2 * math.pi)
        re = self.re + [v * cos(p) for v, p in zip(x, phs)]
        im = self.im + [-v * sin(p) for v, p in zip(x, phs)]
        n, h, d = self.n, self.h, self.decim
        idx = range(self.skip, len(x), d)
        out_re = [sum(map(mul, h, re[i:i + n])) for i in idx]
        out_im = [sum(map(mul, h, im[i:i + n])) for i in idx]
        self.skip = (self.skip - len(x)) % d
        self.re, self.im = re[len(re) - (n - 1):], im[len(im) - (n - 1):]
        return out_re, out_im


class ComplexFir:
    """Paso bajo sin diezmar sobre una señal compleja (el filtro adaptado de PSK)."""

    def __init__(self, taps: list[float]):
        self.h, self.n = taps, len(taps)
        self.re: list[float] = [0.0] * (self.n - 1)
        self.im: list[float] = [0.0] * (self.n - 1)

    def process(self, xr: list[float], xi: list[float]) -> tuple[list[float], list[float]]:
        re, im = self.re + xr, self.im + xi
        n, h = self.n, self.h
        out_re = [sum(map(mul, h, re[i:i + n])) for i in range(len(xr))]
        out_im = [sum(map(mul, h, im[i:i + n])) for i in range(len(xr))]
        self.re, self.im = re[len(re) - (n - 1):], im[len(im) - (n - 1):]
        return out_re, out_im


# ---------------------------------------------------------------------------------------------------------------------- módems
class Modem:
    label = ""

    def __init__(self, center_hz: float):
        self.center_hz = float(center_hz)
        self.afc = True
        self.quality = 0.0          # 0..1: calidad de fase en PSK, contraste en RTTY y CW
        self.out: list[str] = []    # lo descodificado desde la última vez que se recogió

    def process(self, x: list[float]):
        raise NotImplementedError

    def take(self) -> str:
        t = "".join(self.out)
        self.out.clear()
        return t


# ---- PSK (BPSK31, BPSK63)
VARICODE = (
    "1010101011", "1011011011", "1011101101", "1101110111", "1011101011", "1101011111", "1011101111", "1011111101",
    "1011111111", "11101111", "11101", "1101101111", "1011011101", "11111", "1101110101", "1110101011", "1011110111",
    "1011110101", "1110101101", "1110101111", "1101011011", "1101101011", "1101101101", "1101010111", "1101111011",
    "1101111101", "1110110111", "1101010101", "1101011101", "1110111011", "1011111011", "1101111111", "1", "111111111",
    "101011111", "111110101", "111011011", "1011010101", "1010111011", "101111111", "11111011", "11110111", "101101111",
    "111011111", "1110101", "110101", "1010111", "110101111", "10110111", "10111101", "11101101", "11111111", "101110111",
    "101011011", "101101011", "110101101", "110101011", "110110111", "11110101", "110111101", "111101101", "1010101",
    "111010111", "1010101111", "1010111101", "1111101", "11101011", "10101101", "10110101", "1110111", "11011011",
    "11111101", "101010101", "1111111", "111111101", "101111101", "11010111", "10111011", "11011101", "10101011",
    "11010101", "111011101", "10101111", "1101111", "1101101", "101010111", "110110101", "101011101", "101110101",
    "101111011", "1010101101", "111110111", "111101111", "111111011", "1010111111", "101101101", "1011011111", "1011",
    "1011111", "101111", "101101", "11", "111101", "1011011", "101011", "1101", "111101011", "10111111", "11011", "111011",
    "1111", "111", "111111", "110111111", "10101", "10111", "101", "110111", "1111011", "1101011", "11011111", "1011101",
    "111010101", "1010110111", "110111011", "1010110101", "1011010111", "1110110101")
VARIDECODE = {int(s, 2): chr(i) for i, s in enumerate(VARICODE)}


class Psk(Modem):
    def __init__(self, center_hz: float, baud: float = 31.25):
        super().__init__(center_hz)
        self.baud = baud
        self.label = "BPSK%d" % int(baud)
        sps = RATE / baud                                   # muestras por símbolo (256 en PSK31)
        self.decim = max(1, int(sps / 16))                  # 16 muestras por símbolo tras el primer filtro
        self.dc = Downconverter(baud * 1.5, self.decim)
        self.matched = ComplexFir(low_pass(65, baud * 0.65, RATE / self.decim))
        self.syncbuf = [0.0] * 16
        self.bitclk = 0.0
        self.prev = (1.0, 0.0)
        self.shreg = 0
        self.qual = 0.0
        self.squelch = 0.35

    def process(self, x: list[float]):
        dr, di = self.dc.process(x, self.center_hz)
        mr, mi = self.matched.process(dr, di)
        sb = self.syncbuf
        for re, im in zip(mr, mi):
            mag = math.hypot(re, im)
            idx = min(15, max(0, int(self.bitclk)))
            sb[idx] = 0.8 * sb[idx] + 0.2 * mag
            a, b = sum(sb[:8]), sum(sb[8:])
            s = (a - b) / (a + b) if a + b > 0 else 0.0
            self.bitclk += 1.0 - s / 5.0
            if self.bitclk < 0:
                self.bitclk += 16.0
            if self.bitclk >= 16.0:
                self.bitclk -= 16.0
                self._symbol(re, im)

    def _symbol(self, re: float, im: float):
        pr, pi = self.prev
        ph = math.atan2(im * pr - re * pi, re * pr + im * pi)      # fase de este símbolo contra el anterior
        self.prev = (re, im)
        bit = 1 if abs(ph) < math.pi / 2 else 0
        self.qual = 0.95 * self.qual + 0.05 * math.cos(2 * ph)     # cerca de 0 o de π: cos 2φ = 1
        self.quality = min(1.0, max(0.0, self.qual))
        if self.afc and self.quality > 0.3:
            if ph > math.pi / 2:
                ph -= math.pi
            elif ph < -math.pi / 2:
                ph += math.pi
            self.center_hz += ph * self.baud / (2 * math.pi) * 0.05
        self.shreg = ((self.shreg << 1) | bit) & 0xFFFFFF
        if self.shreg & 3 == 0:
            code = self.shreg >> 2
            if code and self.quality >= self.squelch:
                c = VARIDECODE.get(code)
                if c is not None and (ord(c) >= 32 or c == "\n"):
                    self.out.append(c)
            self.shreg = 0


# ---- RTTY (Baudot ITA2: 1 de arranque, 5 de datos, 1,5 de parada)
LTRS, FIGS = 0x1F, 0x1B
LETTERS = "\0E\nA SIU\rDRJNFCKTZLWHYPQOBG MXV "
FIGURES = "\0003\n- \a87\r$4',!:(5\")2#6019?& ./; "


def baudot(c: str):
    """Código Baudot de una letra y si necesita cifras (para pruebas)."""
    u = c.upper()
    i = LETTERS.find(u)
    if i > 0 and i not in (LTRS, FIGS):
        return i, False
    i = FIGURES.find(u)
    if i > 0 and i not in (LTRS, FIGS):
        return i, True
    return None


class Rtty(Modem):
    def __init__(self, center_hz: float, baud: float = 45.45, shift: float = 170.0, reverse: bool = False):
        super().__init__(center_hz)
        self.baud, self.shift, self.reverse = baud, shift, reverse
        self.label = "RTTY %s/%d" % ("45" if baud < 46 else str(int(baud)), int(shift))
        self.decim = 4                                      # 2 kHz por dentro
        self.mark_dc = Downconverter(baud * 0.75, self.decim, max_taps=255)
        self.space_dc = Downconverter(baud * 0.75, self.decim, max_taps=255)
        self.bit_len = RATE / self.decim / baud
        self.state = 0                                      # 0 reposo, 1 arranque, 2 datos, 3 parada
        self.counter = 0.0
        self.bits = self.nbits = 0
        self.figures = False
        self.unshift_on_space = True
        self.m_avg = self.s_avg = 1e-6

    def process(self, x: list[float]):
        sh = -self.shift if self.reverse else self.shift
        mr, mi = self.mark_dc.process(x, self.center_hz + sh / 2)
        sr, si = self.space_dc.process(x, self.center_hz - sh / 2)
        q = self.quality
        for a, b, c, d in zip(mr, mi, sr, si):
            mk, sp = math.hypot(a, b), math.hypot(c, d)
            # seguimiento lento del pico de cada tono (desvanecimiento selectivo): se decide con la diferencia normalizada
            self.m_avg = 0.9 * self.m_avg + 0.1 * mk if mk > self.m_avg else 0.999 * self.m_avg + 0.001 * mk
            self.s_avg = 0.9 * self.s_avg + 0.1 * sp if sp > self.s_avg else 0.999 * self.s_avg + 0.001 * sp
            q = 0.995 * q + 0.005 * min(1.0, abs(mk - sp) / (mk + sp + 1e-9))
            self._uart(mk / self.m_avg - sp / self.s_avg > 0)
        self.quality = min(1.0, max(0.0, q))

    def _uart(self, mark: bool):
        st = self.state
        if st == 0:
            if not mark:                                    # flanco de bajada: bit de arranque
                self.state, self.counter = 1, self.bit_len / 2
            return
        self.counter -= 1
        if self.counter > 0:
            return
        if st == 1:
            if not mark:
                self.state, self.counter, self.bits, self.nbits = 2, self.bit_len, 0, 0
            else:
                self.state = 0
        elif st == 2:
            if mark:
                self.bits |= 1 << self.nbits
            self.nbits += 1
            self.counter = self.bit_len
            if self.nbits == 5:
                self.state = 3
        else:
            if mark:                                        # hay bit de parada: letra buena
                self._char(self.bits)
            self.state = 0

    def _char(self, code: int):
        if code == LTRS:
            self.figures = False
            return
        if code == FIGS:
            self.figures = True
            return
        c = (FIGURES if self.figures else LETTERS)[code]
        if c == " " and self.unshift_on_space:
            self.figures = False
        if c in "\0\r\a":
            return
        self.out.append(c)


# ---- CW (tono manipulado)
MORSE = {
    ".-": "A", "-...": "B", "-.-.": "C", "-..": "D", ".": "E", "..-.": "F", "--.": "G", "....": "H", "..": "I", ".---": "J",
    "-.-": "K", ".-..": "L", "--": "M", "-.": "N", "---": "O", ".--.": "P", "--.-": "Q", ".-.": "R", "...": "S", "-": "T",
    "..-": "U", "...-": "V", ".--": "W", "-..-": "X", "-.--": "Y", "--..": "Z",
    "-----": "0", ".----": "1", "..---": "2", "...--": "3", "....-": "4", ".....": "5", "-....": "6", "--...": "7",
    "---..": "8", "----.": "9",
    ".-.-.-": ".", "--..--": ",", "..--..": "?", "-..-.": "/", "-...-": "=", ".-.-.": "+", "-....-": "-", ".--.-.": "@",
    "-.--.": "(", "-.--.-": ")", "---...": ":", ".----.": "'", ".-..-.": '"', "-.-.--": "!",
}
MORSE_OF = {v: k for k, v in MORSE.items()}


class CwTiming:
    """De los instantes de bajar y subir el manipulador (ms) a letras; sigue la velocidad de quien transmite."""

    def __init__(self, wpm: int = 18):
        self.dit = 1200.0 / min(60, max(5, wpm))
        self.pattern = ""
        self.down_at = self.up_at = -1
        self.word_done = True

    @property
    def wpm(self) -> int:
        return int(1200.0 / self.dit)

    def key_down(self, t: int):
        self.down_at = t

    def key_up(self, t: int):
        if self.down_at < 0:
            return
        mark = float(t - self.down_at)
        self.down_at = -1
        if mark < 2 * self.dit:
            self.pattern += "."
            self.dit = 0.8 * self.dit + 0.2 * mark
        else:
            self.pattern += "-"
            self.dit = 0.8 * self.dit + 0.2 * (mark / 3)
        self.dit = min(240.0, max(20.0, self.dit))
        self.up_at = t
        self.word_done = False

    def tick(self, t: int) -> str:
        if self.down_at >= 0 or self.up_at < 0:
            return ""
        gap = t - self.up_at
        out = ""
        if self.pattern and gap > 2 * self.dit:
            out += MORSE.get(self.pattern, "*")
            self.pattern = ""
        if not self.word_done and not self.pattern and gap > 5 * self.dit:
            out += " "
            self.word_done = True
        return out


class Cw(Modem):
    """El tono se da por presente solo si su envolvente pasa bien por encima del ruido del propio filtro: así el
    ruido solo no escribe letras (su envolvente rara vez llega a 4 veces su media)."""
    label = "CW"
    GATE = 4.0                                              # pico / suelo para dar el tono por presente (12 dB)

    def __init__(self, center_hz: float, wpm: int = 18, bandwidth_hz: float = 120.0):
        super().__init__(center_hz)
        self.dc = Downconverter(bandwidth_hz / 2, 16)       # envolvente a 500 Hz: pasos de 2 ms
        self.timing = CwTiming(wpm)
        self.t = 0
        self.floor = 0.0                                    # media de la envolvente sin tono (el ruido en el filtro)
        self.peak = 0.0
        self.down = False

    @property
    def wpm(self) -> int:
        return self.timing.wpm

    @property
    def snr_db(self) -> float:
        return min(60.0, max(0.0, 20 * math.log10(max(self.peak, 1e-9) / max(self.floor, 1e-9))))

    def process(self, x: list[float]):
        er, ei = self.dc.process(x, self.center_hz)
        tm = self.timing
        for a, b in zip(er, ei):
            e = math.hypot(a, b)
            self.t += 2
            if self.t < 300:                                # los primeros 0,3 s: el filtro se llena y se mide el suelo
                self.floor += (e - self.floor) * 0.05
                continue
            self.peak = 0.7 * self.peak + 0.3 * e if e > self.peak else max(0.9995 * self.peak, 1e-9)
            present = self.peak > self.GATE * self.floor
            span = self.peak - self.floor
            hi, lo = self.floor + 0.6 * span, self.floor + 0.4 * span
            if not self.down and e < (hi if present else 2.0 * self.floor):
                self.floor += (e - self.floor) * 0.002      # con el manipulador arriba, lo que hay es ruido (1 s de memoria)
            self.quality = min(1.0, max(0.0, span / (self.peak + 1e-12))) if present else 0.0
            if not self.down and present and e > hi:
                self.down = True
                tm.key_down(self.t)
            elif self.down and e < lo:
                self.down = False
                tm.key_up(self.t)
            if not self.down and self.t % 10 == 0:
                s = tm.tick(self.t)
                if s:
                    self.out.append(s)


def create(mode: str, center_hz: float) -> Modem:
    if mode == "cw":
        return Cw(center_hz)
    if mode == "rtty":
        return Rtty(center_hz)
    if mode == "psk63":
        return Psk(center_hz, 62.5)
    return Psk(center_hz, 31.25)


# ---------------------------------------------------------------------------------------------------------------------- espectro
_TW = [cmath.exp(-2j * math.pi * k / FFT_N) for k in range(FFT_N // 2)]
_WIN = [0.5 - 0.5 * math.cos(2 * math.pi * i / (FFT_N - 1)) for i in range(FFT_N)]
_REV = [int(format(i, "0%db" % (FFT_N.bit_length() - 1))[::-1], 2) for i in range(FFT_N)]


def fft(x: list[complex]) -> list[complex]:
    """FFT de base 2 de FFT_N puntos."""
    a = [x[i] for i in _REV]
    n = FFT_N
    size = 2
    while size <= n:
        half, step = size // 2, n // size
        for i in range(0, n, size):
            for k in range(half):
                t = a[i + k + half] * _TW[k * step]
                u = a[i + k]
                a[i + k], a[i + k + half] = u + t, u - t
        size *= 2
    return a


def spectrum_row(samples: list[float]) -> tuple[bytes, float]:
    """De las últimas FFT_N muestras (a RATE), una fila de la cascada: WF_BINS bytes (0 = −100 dB, 255 = 0 dB respecto
    al fondo de escala) y la frecuencia del pico entre 200 y 3000 Hz."""
    spec = fft([complex(v * w) for v, w in zip(samples, _WIN)])
    row = bytearray(WF_BINS)
    best, best_p = 0, -1.0
    lo, hi = int(200 * FFT_N / RATE), int(3000 * FFT_N / RATE)
    for k in range(WF_BINS):
        c = spec[k]
        p = c.real * c.real + c.imag * c.imag
        if lo <= k <= hi and p > best_p:
            best, best_p = k, p
        # una senoide a fondo de escala (amplitud 1) da |X| = N / 4 con la ventana de Hann
        db = 10 * math.log10(p / (FFT_N / 4) ** 2 + 1e-12)
        row[k] = min(255, max(0, int((db + 100) * 2.55)))
    return bytes(row), best * RATE / FFT_N


# ---------------------------------------------------------------------------------------------------------------------- el conjunto
class Decoder:
    """Lo que se maneja desde la WebUI: encendido, modo, tono, y lo que va saliendo (texto y cascada)."""

    DEFAULT_HZ = {"cw": 700.0, "rtty": 1000.0, "psk31": 1000.0, "psk63": 1000.0}

    def __init__(self, hub):
        self.hub = hub
        self.on = False
        self.mode = "cw"
        self.modem: Modem = create("cw", 700.0)
        self.down = Decimator(low_pass(49, 3400.0, IN_RATE), DECIM_IN)
        self.text = ""
        self.seq = 0                # letras descodificadas desde que arrancó (para pedir solo las nuevas)
        self.rows: list[bytes] = []
        self.row_seq = 0
        self.peak_hz = 0.0
        self._recent: list[float] = []
        self._since_row = 0
        self._task: asyncio.Task | None = None

    # -- mandos
    def set_on(self, on: bool):
        on = bool(on)
        if on == self.on:
            return
        self.on = on
        if on:
            self._task = asyncio.get_running_loop().create_task(self._run())
        elif self._task:
            self._task.cancel()
            self._task = None

    def set_mode(self, mode: str, hz: float | None = None) -> bool:
        if mode not in MODES:
            return False
        if hz is None:
            hz = self.modem.center_hz if mode == self.mode else self.DEFAULT_HZ[mode]
        self.mode = mode
        self.modem = create(mode, hz)
        return True

    def set_hz(self, hz: float) -> bool:
        if not 100.0 <= hz <= 3800.0:
            return False
        self.modem = create(self.mode, hz)                  # módem nuevo: sin restos del tono anterior
        return True

    def set_reverse(self, rev: bool) -> bool:
        if not isinstance(self.modem, Rtty):
            return False
        self.modem.reverse = bool(rev)
        return True

    def clear(self):
        self.text = ""

    # -- sonido
    def feed(self, pcm: bytes):
        """Un bloque de audio.AudioHub: 48 kHz, 16 bits, un canal."""
        mv = memoryview(pcm)[: len(pcm) & ~1].cast("h")
        x = self.down.process([v / 32768.0 for v in mv])
        if not x:
            return
        self.modem.process(x)
        t = self.modem.take()
        if t:
            self.seq += len(t)
            self.text = (self.text + t)[-TEXT_MAX:]
        self._recent = (self._recent + x)[-FFT_N:]
        self._since_row += len(x)
        if self._since_row >= RATE // 4 and len(self._recent) == FFT_N:      # cuatro filas por segundo
            self._since_row = 0
            row, self.peak_hz = spectrum_row(self._recent)
            self.rows.append(row)
            del self.rows[:-WF_KEEP]
            self.row_seq += 1

    async def _run(self):
        q = self.hub.subscribe()
        if q is None:
            self.on = False
            return
        try:
            while True:
                self.feed(await q.get())
                await asyncio.sleep(0)                      # deja sitio al resto de la caja entre bloque y bloque
        finally:
            self.hub.unsubscribe(q)

    # -- lo que ve la WebUI
    def event(self, since: int = -1, wf_since: int = -1, max_rows: int = 8) -> dict:
        m = self.modem
        d = {"e": "dec", "on": self.on, "mode": self.mode, "hz": round(m.center_hz, 1), "q": round(m.quality, 2),
             "seq": self.seq, "ws": self.row_seq, "pk": round(self.peak_hz)}
        if isinstance(m, Cw):
            d["wpm"] = m.wpm
        if isinstance(m, Rtty):
            d["rev"] = m.reverse
        # texto: lo nuevo desde `since`; si pide de antes de lo que se guarda (o es la primera vez), todo lo que hay
        new = self.seq - since if 0 <= since <= self.seq else TEXT_MAX
        d["t"] = self.text[-new:] if new > 0 else ""
        if new > len(self.text):
            d["all"] = True                                 # no es continuación: la página lo pone entero
        n = self.row_seq - wf_since if 0 <= wf_since <= self.row_seq else max_rows
        n = min(n, max_rows, len(self.rows))
        d["wf"] = [base64.b64encode(r).decode() for r in self.rows[-n:]] if n > 0 else []
        return d
