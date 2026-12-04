# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Balizas: ranuras de tiempo, lectura de lo que dan los descodificadores y, si están compilados, FT8, WSPR y FST4W de
punta a punta con señales hechas por sus generadores de prueba (nunca emitidas)."""

import asyncio
import os
import subprocess
import sys
import tempfile
import time
import unittest
import wave

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import audio as A  # noqa: E402
from aprs_lora_plus_rotor import beacons as B  # noqa: E402
from aprs_lora_plus_rotor import decoder as D  # noqa: E402

# Los programas: NATIVE_OUT=<carpeta de raspberrypi/native/build.sh … test>; sin ella esas pruebas se saltan
NATIVE = os.environ.get("NATIVE_OUT", "")
HAVE = bool(NATIVE) and all(os.access(os.path.join(NATIVE, p), os.X_OK) for p in ("ft8dec", "wsprdec", "fst4wdec", "gen_ft8", "wspr_gen", "fst4w_gen"))


class TestBeacons(unittest.TestCase):
    def test_lines(self):
        d = B.parse_line("ft8", "000000 +17.0 +1.36 1200 ~  CQ EA7JRS IM76", 14074000)
        self.assertEqual((d["snr"], d["dt"], d["hz"], d["rf"], d["msg"]), (17.0, 1.36, 1200, 14075200, "CQ EA7JRS IM76"))
        self.assertEqual(B.parse_line("ft8", "000000 -12.0 +0.2 900 ~  K1ABC EA7JRS -15", 0)["rf"], 0)      # sin dial no se inventa
        self.assertIsNone(B.parse_line("ft8", "Decoded 1 messages, callsign hashtable size 1", 14074000))
        self.assertIsNone(B.parse_line("ft8", "000000 +1.0 +0.1 500 ~  Error [3] while unpacking", 0))
        w = B.parse_line("wspr", "WSPR +6 -0.0 14.097120 +0 EA7JRS IM76 23", 14095600)
        self.assertEqual((w["snr"], w["hz"], w["rf"], w["drift"], w["msg"]), (6.0, 1520, 14097120, 0, "EA7JRS IM76 23"))
        f = B.parse_line("fst4w120", "FST4W -28 +0.5 0.475698 +0 <EA7JRS> IM76HR 23", 474200)
        self.assertEqual((f["hz"], f["rf"]), (1498, 475698))
        self.assertIsNone(B.parse_line("wspr", "000000 +17.0 +1.36 1200 ~  CQ EA7JRS IM76", 0))

    def test_call_and_grid(self):
        self.assertEqual(B.call_and_grid("CQ EA7JRS IM76", False), ("EA7JRS", "IM76"))
        self.assertEqual(B.call_and_grid("CQ DX EA7JRS IM76", False), ("EA7JRS", "IM76"))
        self.assertEqual(B.call_and_grid("K1ABC EA7JRS -15", False), ("EA7JRS", ""))         # el segundo es quien transmite
        self.assertEqual(B.call_and_grid("K1ABC EA7JRS RR73", False), ("EA7JRS", ""))        # RR73 no es un locator
        self.assertEqual(B.call_and_grid("EA7JRS IM76 23", True), ("EA7JRS", "IM76"))
        self.assertEqual(B.call_and_grid("<EA7JRS> IM76HR 23", True), ("EA7JRS", "IM76HR"))
        self.assertEqual(B.call_and_grid("TNX 73 GL", False), ("", ""))

    def test_commands(self):
        self.assertEqual(B.command("ft8", "/x/ft8dec", "s.wav", 14074000, "st"), ["/x/ft8dec", "s.wav"])
        self.assertEqual(B.command("ft4", "/x/ft8dec", "s.wav", 0, "st"), ["/x/ft8dec", "-ft4", "s.wav"])
        self.assertEqual(B.command("wspr", "/x/wsprdec", "s.wav", 14095600, "st"), ["/x/wsprdec", "s.wav", "14095600"])
        self.assertEqual(B.command("fst4w300", "/x/fst4wdec", "s.wav", 474200, "st"), ["/x/fst4wdec", "s.wav", "474200", "300", "1500", "100", "st"])

    def test_slots(self):
        self.assertEqual(B.slot_start(1000007.3, 15.0), 1000005.0)
        self.assertEqual(B.slot_start(1000007.3, 7.5), 1000005.0)
        r = B.SlotRecorder(15.0)
        blk = bytes(1200)                                   # 50 ms a 12 kHz
        t, got = 1000003.0, []                              # se llega a media ranura: esa no vale
        while t < 1000036.0:
            t += 0.05
            x = r.feed(blk, t)
            if x:
                got.append((x[0], len(x[1]), t))
        self.assertEqual([(g[0], g[1]) for g in got], [(1000005.0, 360000), (1000020.0, 360000)])
        self.assertTrue(all(abs(g[2] - g[0] - 15.0) < 0.06 for g in got))       # se entrega nada más acabar
        # un corte de sonido de 5 s dentro de la ranura: no se entrega (le falta más de la décima parte)
        r = B.SlotRecorder(15.0)
        t, got = 1000004.96, 0
        while t < 1000021.0:
            t += 0.05
            if 1000008.0 < t < 1000013.0:
                continue
            got += 1 if r.feed(blk, t) else 0
        self.assertEqual(got, 0)
        self.assertEqual(B.wav_bytes(bytes(8))[:4] + B.wav_bytes(bytes(8))[8:12], b"RIFFWAVE")
        self.assertEqual(len(B.wav_bytes(bytes(8))), 52)

    def test_cw_beacons(self):
        c = B.CwBeacons()
        out = []
        # el texto llega a trozos, como lo va sacando el descodificador
        text = "VVV VVV DE ED7YAA ED7YAA IM76HR  VVV VVV DE ED7YAA ED7YAA IM76HR  VVV VVV DE ED7YAA IM76HR   "
        for i in range(0, len(text), 3):
            out += c.feed(text[i:i + 3], 100.0 + i * 0.3)
        self.assertEqual(out, [("ED7YAA", "IM76HR")])      # dos veces en 2 minutos y se da una vez
        self.assertEqual(c.feed("CQ CQ DE EA7JRS EA7JRS K            ", 200.0), [])          # una vez sola no basta
        self.assertEqual(c.feed("CQ CQ DE EA7JRS EA7JRS K            ", 230.0), [("EA7JRS", "")])
        self.assertEqual(c.feed("CQ DE EA7JRS K             ", 260.0), [])                   # ya dicho hace menos de 10 min
        self.assertEqual(c.feed("ABCDE FGH DE TEST DE 73          DE 5NN         ", 300.0), [])   # nada que parezca un indicativo
        self.assertEqual(B.CwBeacons().feed("", 1.0), [])

    def test_list_with_distance(self):
        b = B.Beacons(A.AudioHub(), dial=lambda: 14074000, position=lambda: (36.72, -4.42))
        b.add("FT8", 1000.0, {"snr": -12.0, "dt": 0.3, "hz": 1500, "rf": 14075500, "msg": "CQ K1ABC FN42", "call": "K1ABC", "grid": "FN42"})
        b.add("FT8", 1015.0, {"snr": -3.0, "hz": 900, "msg": "K1ABC EA7JRS -15", "call": "EA7JRS", "grid": ""})
        e = b.event()
        self.assertEqual((e["e"], e["on"], e["mode"], e["dial"], e["last"]), ("bcn", False, "ft8", 14074000, 2))
        k = e["rows"][0]
        self.assertEqual((k["id"], k["call"], k["grid"]), (1, "K1ABC", "FN42"))
        self.assertTrue(5400 < k["km"] < 5900 and 290 < k["az"] < 305)          # de Málaga a Nueva Inglaterra
        self.assertNotIn("km", e["rows"][1])                                    # sin locator no hay distancia
        self.assertEqual([r["id"] for r in b.event(since=1)["rows"]], [2])
        self.assertEqual(b.event(since=2)["rows"], [])
        self.assertFalse(b.set_mode("jt65"))
        self.assertTrue(b.set_mode("wspr") and b.event()["per"] == 120.0)
        self.assertEqual(set(b.event()["avail"]), set(B.MODES))
        self.assertFalse(any(b.event()["avail"].values()))                      # aquí no están instalados
        nb = B.Beacons(A.AudioHub())                                            # sin posición de la estación
        nb.add("WSPR", 1.0, {"msg": "K1ABC FN42 30", "call": "K1ABC", "grid": "FN42"})
        self.assertNotIn("km", nb.event()["rows"][0])

    def test_cw_beacon_from_the_decoder(self):
        hub = A.AudioHub()
        dec = D.Decoder(hub)
        dec.set_mode("cw", 700.0)
        b = B.Beacons(hub, dial=lambda: 28200000, position=lambda: (36.72, -4.42), decoder=dec)
        dec.on = True
        dec.text, dec.seq = "VVV DE ED7YAA IM76HR             ", 33
        b.cw_text(1000.0)
        self.assertEqual(b.heard, [])                                           # una vez sola no basta
        dec.text += "VVV DE ED7YAA IM76HR             "
        dec.seq += 33
        b.cw_text(1030.0)
        r = b.event()["rows"]
        self.assertEqual((len(r), r[0]["mode"], r[0]["call"], r[0]["grid"], r[0]["rf"]), (1, "CW", "ED7YAA", "IM76HR", 28200000))
        self.assertIn("km", r[0])

    @unittest.skipUnless(HAVE, "sin los descodificadores compilados (NATIVE_OUT)")
    def test_end_to_end(self):
        """La señal del generador de cada modo, metida por la central de sonido en su ranura, acaba en la lista."""
        def gen(args):
            subprocess.run(args, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        async def one(mode, wav_path, dial, expect):
            with wave.open(wav_path) as w:
                mono12 = w.readframes(w.getnframes())
            # 12 kHz -> 48 kHz repitiendo cada muestra (el filtro de entrada quita las imágenes)
            mv = memoryview(mono12).cast("h")
            up = b"".join(int(v).to_bytes(2, "little", signed=True) * 4 for v in mv)
            hub = A.AudioHub()
            with tempfile.TemporaryDirectory() as st:
                b = B.Beacons(hub, dial=lambda: dial, position=lambda: (36.72, -4.42), state_dir=st, program_dirs=(NATIVE,))
                self.assertTrue(b.available()[mode])
                b.set_mode(mode)
                period = B.MODES[mode][1]
                # el reloj de la prueba: se empieza una décima antes de una ranura y se corre sin esperar
                clock = [B.slot_start(time.time(), period) + period - 0.1]
                real = time.time
                B.time.time = lambda: clock[0]
                try:
                    b.set_on(True)
                    await asyncio.sleep(0)
                    blocks = [bytes(4800 * 2)] * 2 + [up[i:i + 9600] for i in range(0, len(up), 9600)] + [bytes(4800 * 2)] * 4
                    total = int((period + 0.5) * 20)
                    for i in range(total):
                        clock[0] += 0.05
                        hub.feed(blocks[i] if i < len(blocks) else bytes(9600))
                        await asyncio.sleep(0)
                        await asyncio.sleep(0)
                finally:
                    B.time.time = real
                for _ in range(600):                        # el descodificador corre aparte
                    if b.slots:
                        break
                    await asyncio.sleep(0.1)
                b.set_on(False)
                self.assertEqual(b.slots, 1, b.last_error)
                rows = b.event()["rows"]
                self.assertTrue(any(r["call"] == expect[0] and r["grid"] == expect[1] and r["mode"] == B.MODES[mode][0] for r in rows), rows)
                r = next(r for r in rows if r["call"] == expect[0])
                self.assertTrue(abs(r["rf"] - expect[2]) <= 3, r)
                self.assertIn("km", r)
        with tempfile.TemporaryDirectory() as d:
            gen([os.path.join(NATIVE, "gen_ft8"), "CQ EA7JRS IM76", os.path.join(d, "ft8.wav"), "1200"])
            asyncio.run(one("ft8", os.path.join(d, "ft8.wav"), 14074000, ("EA7JRS", "IM76", 14075200)))
            # FT4: el generador centra la señal en la ranura (empieza a 1,23 s) y el descodificador busca hasta ~1 s,
            # que es donde empieza una de verdad (0,5 s): se le quitan 0,73 s del principio
            gen([os.path.join(NATIVE, "gen_ft8"), "CQ EA7JRS IM76", os.path.join(d, "ft4c.wav"), "1000", "-ft4"])
            with wave.open(os.path.join(d, "ft4c.wav")) as w:
                raw = w.readframes(w.getnframes())
            cut = int(0.73 * 12000) * 2
            with wave.open(os.path.join(d, "ft4.wav"), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(12000)
                w.writeframes(raw[cut:] + bytes(cut))
            asyncio.run(one("ft4", os.path.join(d, "ft4.wav"), 14080000, ("EA7JRS", "IM76", 14081000)))
            gen([os.path.join(NATIVE, "wspr_gen"), "EA7JRS IM76 23", os.path.join(d, "wspr.wav"), "20", "0.2"])
            asyncio.run(one("wspr", os.path.join(d, "wspr.wav"), 14095600, ("EA7JRS", "IM76", 14097120)))
            gen([os.path.join(NATIVE, "fst4w_gen"), os.path.join(d, "fst.wav"), "120", "1", "0", "EA7JRS IM76 23", "1500", "-10", "0.5"])
            asyncio.run(one("fst4w120", os.path.join(d, "fst.wav"), 474200, ("EA7JRS", "IM76", 475698)))


if __name__ == "__main__":
    unittest.main()
