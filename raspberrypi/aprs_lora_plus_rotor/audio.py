# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Sonido del equipo que maneja la caja (CAT): de quien lo recibe a quien lo escucha.

El equipo (por ahora SDRconnect) entrega sonido de 48 kHz, 16 bits y un canal; aquí se reparte a los que lo piden
(la WebUI, y más adelante los descodificadores). Solo se le pide sonido al equipo mientras alguien escucha.
"""

from __future__ import annotations

import asyncio
import time

RATE = 48000                # muestras por segundo que salen de aquí
MAX_LISTENERS = 4
QUEUE_BLOCKS = 40           # ~2 s a 20 bloques por segundo; al que no da abasto se le tira lo más viejo


class AudioHub:
    def __init__(self):
        self._queues: set[asyncio.Queue] = set()
        self.last_rx = 0.0          # cuándo llegó sonido por última vez (reloj monótono)
        self.blocks = 0             # bloques recibidos desde que arrancó
        self.peak = 0               # mayor muestra del último bloque, 0..32767

    @property
    def listeners(self) -> int:
        return len(self._queues)

    @property
    def wanted(self) -> bool:
        return bool(self._queues)

    def receiving(self, now: float | None = None) -> bool:
        return (time.monotonic() if now is None else now) - self.last_rx < 2.0 and self.blocks > 0

    def subscribe(self) -> asyncio.Queue | None:
        """Una cola de bloques (bytes: 16 bits con signo, extremo menor primero, un canal); None si ya hay demasiados."""
        if len(self._queues) >= MAX_LISTENERS:
            return None
        q: asyncio.Queue = asyncio.Queue(QUEUE_BLOCKS)
        self._queues.add(q)
        return q

    def unsubscribe(self, q: asyncio.Queue):
        self._queues.discard(q)

    def feed(self, pcm: bytes, now: float | None = None):
        """Sonido que llega del equipo: un canal, 16 bits, 48 kHz."""
        if len(pcm) < 2:
            return
        self.last_rx = time.monotonic() if now is None else now
        self.blocks += 1
        # el pico, mirando una muestra de cada dieciséis: basta para un indicador y no cuesta
        mv = memoryview(pcm)[: len(pcm) & ~1].cast("h")
        self.peak = max((abs(v) for v in mv[::16]), default=0)
        for q in self._queues:
            if q.full():
                try:
                    q.get_nowait()
                except asyncio.QueueEmpty:
                    pass
            q.put_nowait(pcm)


def left_channel(stereo: bytes) -> bytes:
    """De dos canales intercalados de 16 bits, el izquierdo (SDRconnect pone lo mismo en los dos salvo en FM estéreo)."""
    n = len(stereo) & ~3
    return memoryview(stereo)[:n].cast("h")[0::2].tobytes() if n else b""
