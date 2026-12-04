# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Descodificador de CW, RTTY y PSK: señales hechas aquí (nunca emitidas), con ruido, a 48 kHz como las da SDRconnect."""

import asyncio
import base64
import math
import os
import random
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import audio as A  # noqa: E402
from aprs_lora_plus_rotor import decoder as D  # noqa: E402

FS = 48000


def pcm(samples, noise=0.0, seed=1):
    """Muestras -1..1 -> bloques de 50 ms de 16 bits, con ruido gaussiano de esa desviación."""
    rnd = random.Random(seed)
    b = bytearray()
    for v in samples:
        v += rnd.gauss(0, noise) if noise else 0.0
        b += int(max(-1.0, min(1.0, v)) * 32767).to_bytes(2, "little", signed=True)
    return [bytes(b[i:i + 4800]) for i in range(0, len(b), 4800)]


def cw_signal(text, wpm=20, hz=700.0, amp=0.3):
    dit = int(FS * 1.2 / wpm)
    keyed = [0] * (dit * 10)
    for ch in text:
        if ch == " ":
            keyed += [0] * (dit * 4)                    # con los 3 de detrás de la letra, 7
            continue
        for el in D.MORSE_OF[ch]:
            keyed += [1] * (dit if el == "." else 3 * dit) + [0] * dit
        keyed += [0] * (2 * dit)
    keyed += [0] * (dit * 12)
    out, env = [], 0.0
    for i, k in enumerate(keyed):
        env += (k - env) * 0.004                        # flancos de unos 5 ms, como una emisora
        out.append(amp * env * math.sin(2 * math.pi * hz * i / FS))
    return out


def rtty_signal(text, center=1000.0, baud=45.45, shift=170.0, amp=0.3):
    bits = [1] * 30                                     # reposo en marca
    figs = False
    for ch in text:
        code, f = D.baudot(ch)
        if ch != " " and f != figs:
            sh = D.FIGS if f else D.LTRS
            bits += [0] + [(sh >> i) & 1 for i in range(5)] + [1, 1]
            figs = f
        bits += [0] + [(code >> i) & 1 for i in range(5)] + [1, 1]
        if ch == " ":
            figs = False                                # el receptor vuelve a letras tras un espacio
    bits += [1] * 20
    out, ph, per = [], 0.0, FS / baud
    n = int(len(bits) * per)
    for i in range(n):
        f = center + (shift / 2 if bits[int(i / per)] else -shift / 2)
        ph += 2 * math.pi * f / FS
        out.append(amp * math.sin(ph))
    return out


def psk_signal(text, center=1000.0, baud=31.25, amp=0.3):
    bits = [0] * 40                                     # preámbulo de inversiones
    for ch in text:
        bits += [int(b) for b in D.VARICODE[ord(ch)]] + [0, 0]
    bits += [0] * 10 + [1] * 20
    per = int(FS / baud)
    out, sign = [], 1.0
    for k, b in enumerate(bits):
        nxt = -sign if b == 0 else sign
        for i in range(per):
            # el símbolo va de centro a centro: en un cambio de fase la amplitud pasa por cero con forma de coseno
            a = sign if b == 1 else sign * math.cos(math.pi * i / per)
            out.append(amp * a * math.cos(2 * math.pi * center * (k * per + i) / FS))
        sign = nxt
    return out


def run(dec, blocks):
    for b in blocks:
        dec.feed(b)
    return dec.text


class TestDecoder(unittest.TestCase):
    def test_filters(self):
        h = D.low_pass(49, 3400.0, 48000)
        self.assertAlmostEqual(sum(h), 1.0, 9)
        d = D.Decimator(h, 6)
        # el estado se conserva entre bloques: en trozos da lo mismo que de una vez
        x = [math.sin(2 * math.pi * 1000 * i / 48000) for i in range(4800)]
        whole = D.Decimator(h, 6).process(x)
        parts = d.process(x[:1001]) + d.process(x[1001:1700]) + d.process(x[1700:])
        self.assertEqual(len(whole), 800)
        self.assertEqual(len(parts), 800)
        self.assertTrue(all(abs(a - b) < 1e-12 for a, b in zip(whole, parts)))
        self.assertAlmostEqual(max(abs(v) for v in whole[100:]), 1.0, 2)           # 1 kHz pasa entero
        hi = D.Decimator(h, 6).process([math.sin(2 * math.pi * 7000 * i / 48000) for i in range(4800)])
        self.assertLess(max(abs(v) for v in hi[100:]), 0.01)                       # 7 kHz, que se plegaría sobre 1 kHz, no

    def test_cw(self):
        dec = D.Decoder(A.AudioHub())
        dec.set_mode("cw", 700.0)
        text = run(dec, pcm(cw_signal("CQ CQ DE EA7JRS EA7JRS K"), noise=0.02))
        self.assertIn("CQ DE EA7JRS EA7JRS K", text)
        self.assertTrue(17 <= dec.modem.wpm <= 23)                                 # sigue la velocidad: 20 ppm
        self.assertEqual(dec.seq, len(text))
        # más rápido y con otro tono
        dec.set_mode("cw", 600.0)
        dec.clear()
        self.assertIn("TEST EA7JRS", run(dec, pcm(cw_signal("VVV TEST EA7JRS", wpm=28, hz=600.0), noise=0.02)))

    def test_cw_no_text_from_noise(self):
        dec = D.Decoder(A.AudioHub())
        dec.set_mode("cw", 700.0)
        text = run(dec, pcm([0.0] * (FS * 20), noise=0.05))
        self.assertLess(len(text.strip()), 3)                                      # de 20 s de ruido solo no salen letras
        # y una señal floja dentro de ese ruido (unos 14 dB sobre él en el filtro de CW) sí se lee
        dec.set_mode("cw", 700.0)
        dec.clear()
        self.assertIn("DE EA7JRS", run(dec, pcm(cw_signal("CQ CQ DE EA7JRS K", amp=0.05), noise=0.05)))

    def test_rtty(self):
        dec = D.Decoder(A.AudioHub())
        dec.set_mode("rtty", 1000.0)
        text = run(dec, pcm(rtty_signal("RYRYRY CQ DE EA7JRS 599 73"), noise=0.03))
        self.assertIn("CQ DE EA7JRS 599 73", text)
        # con los tonos al revés no sale; invertido, sí
        dec.set_mode("rtty", 1000.0)
        dec.clear()
        self.assertTrue(dec.set_reverse(True))
        self.assertNotIn("EA7JRS", run(dec, pcm(rtty_signal("RYRYRY CQ DE EA7JRS"), noise=0.03)))
        self.assertTrue(dec.event()["rev"])

    def test_psk31(self):
        dec = D.Decoder(A.AudioHub())
        dec.set_mode("psk31", 1000.0)
        text = run(dec, pcm(psk_signal("CQ CQ de EA7JRS EA7JRS pse k"), noise=0.03))
        self.assertIn("CQ de EA7JRS EA7JRS pse k", text)
        self.assertGreater(dec.modem.quality, 0.6)
        # desviado 2 Hz: el AFC lo sigue (más lejos no engancha: hay que tocar la señal en la cascada)
        dec.set_mode("psk31", 1002.0)
        dec.clear()
        self.assertIn("de EA7JRS", run(dec, pcm(psk_signal("CQ CQ CQ CQ de EA7JRS k"), noise=0.03)))
        self.assertLess(abs(dec.modem.center_hz - 1000.0), 0.7)

    def test_psk63(self):
        dec = D.Decoder(A.AudioHub())
        dec.set_mode("psk63", 1500.0)
        self.assertIn("de EA7JRS", run(dec, pcm(psk_signal("test test de EA7JRS k", center=1500.0, baud=62.5), noise=0.03)))

    def test_waterfall_and_event(self):
        dec = D.Decoder(A.AudioHub())
        self.assertFalse(dec.set_mode("olivia"))
        self.assertFalse(dec.set_hz(50) or dec.set_hz(5000))
        self.assertFalse(dec.set_reverse(True))                                    # no es RTTY
        run(dec, pcm([0.5 * math.sin(2 * math.pi * 1200 * i / FS) for i in range(FS)]))
        self.assertTrue(3 <= dec.row_seq <= 4)                                     # cuatro filas por segundo
        self.assertLess(abs(dec.peak_hz - 1200), 16)
        ev = dec.event()
        self.assertEqual((ev["e"], ev["on"], ev["mode"], ev["hz"]), ("dec", False, "cw", 700.0))
        row = base64.b64decode(ev["wf"][-1])
        self.assertEqual(len(row), D.WF_BINS)
        k = round(1200 * D.FFT_N / D.RATE)
        self.assertGreater(row[k], 225)                                            # media escala: unos −6 dB
        self.assertLess(row[k + 40], 80)                                           # lejos del tono, el fondo
        self.assertEqual(dec.event(wf_since=dec.row_seq)["wf"], [])                # nada nuevo
        self.assertEqual(len(dec.event(wf_since=dec.row_seq - 2)["wf"]), 2)
        # el texto: solo lo nuevo desde donde se quedó la página
        dec.text, dec.seq = "HOLA", 4
        self.assertEqual(dec.event(since=2)["t"], "LA")
        self.assertEqual(dec.event(since=4)["t"], "")
        first = dec.event(since=-1)
        self.assertEqual((first["t"], first.get("all")), ("HOLA", True))
        self.assertTrue(dec.event(since=99)["all"])                                # la caja se reinició: todo otra vez

    def test_runs_from_the_hub_only_while_on(self):
        async def go():
            hub = A.AudioHub()
            dec = D.Decoder(hub)
            dec.set_mode("cw", 700.0)
            self.assertFalse(hub.wanted)                                           # apagado no pide sonido
            dec.set_on(True)
            await asyncio.sleep(0)
            self.assertTrue(hub.wanted)
            for b in pcm(cw_signal("CQ DE EA7JRS"), noise=0.02):
                hub.feed(b)
                await asyncio.sleep(0)
                await asyncio.sleep(0)
            self.assertIn("EA7JRS", dec.text)
            dec.set_on(False)
            await asyncio.sleep(0)
            self.assertFalse(hub.wanted)
        asyncio.run(go())


if __name__ == "__main__":
    unittest.main()
