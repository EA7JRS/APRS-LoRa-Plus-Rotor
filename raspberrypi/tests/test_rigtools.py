# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
"""Bandas, memorias, barrido de señal e IBP (rigtools.py): los mismos valores que testRigMem / testSweep / testIbp del firmware."""

import json
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import api, rigtools as R, sky  # noqa: E402
from aprs_lora_plus_rotor.cat import Rig  # noqa: E402


class FakeRig(Rig):
    def __init__(self):
        super().__init__()
        self.st.link = True

    def set_freq(self, hz):
        self.st.freq = int(hz)
        return True

    def set_mode(self, m):
        self.st.mode = m
        return True

    def set_tone(self, d):
        self.st.tone = d
        return True

    def set_split(self, on):
        self.st.split = on
        return True

    def set_tx_freq(self, hz):
        self.st.tx_freq = hz
        return True


class FakeRotor:
    def __init__(self):
        self.az, self.el, self.has_el, self.stopped = 10.0, 20.0, True, False
        self.min_el, self.max_el = 0.0, 180.0

    def get_pos(self):
        return self.az, self.el

    def set_pos(self, a, e):
        self.az, self.el = a, e
        return True

    def set_az(self, a):
        self.az = a
        return True

    def stop(self):
        self.stopped = True
        return True

    def status(self):
        return 0


class TestRigMem(unittest.TestCase):
    def test_bands_and_memories(self):
        self.assertEqual(R.band_of(14074000), R.band_by_name("20m"))
        self.assertEqual(R.band_of(12000000), -1)
        g = FakeRig()
        g.set_freq(14074000)
        g.set_mode("PKTUSB")
        m = R.RigMemory()
        m.note(g.st)
        self.assertTrue(m.goto_band(R.band_by_name("2m"), g))
        self.assertEqual((g.st.freq, g.st.mode), (145500000, "FM"))
        g.set_freq(145825000)
        m.goto_band(R.band_by_name("20m"), g)
        self.assertEqual((g.st.freq, g.st.mode), (14074000, "PKTUSB"))
        self.assertEqual(m.last_f[R.band_by_name("2m")], 145825000)
        g.set_freq(145800000)
        g.set_mode("FM")
        g.set_tone(670)
        self.assertTrue(m.save(-1, "ISS", g.st))
        g.set_freq(7074000)
        self.assertTrue(m.save(-1, "", g.st))
        self.assertEqual(m.mem[1]["n"], "7.0740")
        self.assertTrue(m.recall(0, g))
        self.assertEqual(g.st.freq, 145800000)
        self.assertTrue(m.remove(1))
        self.assertFalse(m.recall(5, g))
        cat = {}
        m.to_cfg(cat)
        n = R.RigMemory()
        n.from_cfg(json.loads(json.dumps(cat)))
        self.assertEqual(n.mem[0]["n"], "ISS")
        self.assertEqual(n.mem[0]["t"], 670)
        self.assertEqual(n.last_f[R.band_by_name("20m")], 14074000)
        b = R.RigMemory()
        b.from_cfg({"bands": {"20m": [7074000, "USB"]}, "mem": [{"n": "a", "f": -5}, {"f": 1e12}, {"f": 432100000, "t": 300}]})
        self.assertEqual(b.last_f[R.band_by_name("20m")], 0)
        self.assertEqual(len(b.mem), 1)
        self.assertEqual((b.mem[0]["t"], b.mem[0]["n"]), (0, "432.1000"))


class TestSweep(unittest.TestCase):
    def run_sweep(self, sw, cur, level):
        t, aims, last = 0.0, 0, None
        while t < 200:
            a, az, el = sw.tick(t, cur, False, level(cur))
            if a == sw.AIM:
                aims += 1
                cur = last = az
                if not sw.running:
                    break
            if a == sw.DONE:
                break
            t += 0.05
        return aims, last

    def test_sweep_and_peak(self):
        lv = lambda az: -0.05 * (az - 23) ** 2 + 10   # noqa: E731
        sw = R.SignalSweep()
        self.assertEqual(sw.start(0, 355, 0.1, 0, False, 0), "step 0.5-45")
        self.assertEqual(sw.start(0, 40, 10, 0, False, 0), "")
        aims, _ = self.run_sweep(sw, 300, lv)
        self.assertEqual(aims, 5)
        self.assertAlmostEqual(sw.best_az, 23, places=2)
        self.assertAlmostEqual(sw.best_db, 10, places=2)
        self.assertIn("T,20.0,9.6", sw.csv("T"))
        self.assertEqual(sw.start(14, 26, 2, 5, True, 0), "")
        aims, last = self.run_sweep(sw, 20, lv)
        self.assertEqual(aims, 8)
        self.assertAlmostEqual(last, 23, places=2)
        self.assertAlmostEqual(sw.peak_info()["daz"], 3.0, places=1)


class TestIbp(unittest.TestCase):
    def test_schedule_and_aim(self):
        mid = 1795910400
        self.assertEqual([R.ibp_on_air(b, mid) for b in (0, 1, 2, 4)], [0, 17, 16, 14])
        self.assertEqual(R.ibp_on_air(0, mid + 10), 1)
        self.assertEqual(R.ibp_left(mid + 3), 7)
        az, km, b = R.ibp_aim(0, mid, 36.69, -6.13, False)
        self.assertAlmostEqual(az, 295.5, delta=1.5)
        self.assertAlmostEqual(km, 5770, delta=60)
        az2, km2, _ = R.ibp_aim(0, mid, 36.69, -6.13, True)
        self.assertAlmostEqual((az2 - az) % 360, 180, places=6)
        lat, lon = R.locator("IM76hr")
        self.assertAlmostEqual(lat, 36.7292, places=3)
        self.assertIsNone(R.locator("ZZ99"))

    def test_sky_target(self):
        g = FakeRig()
        g.set_freq(14100000)
        rot = FakeRotor()
        sk = sky.SkyRotor(rot)
        sk.ibp_rig = g
        self.assertEqual(sk.start(sky.IBP, (36.69, -6.13), t=1795910412, now=0), "")
        self.assertEqual(sk.ibp_beacon, 1)
        self.assertAlmostEqual(rot.az, sk.az)
        d = sk.info_event()
        self.assertEqual((d["t"], d["n"], d["band"], d["left"]), ("ibp", "VE8AT", "20m", 8))
        g.set_freq(7074000)
        rot.az = 0
        sk.tick(1795910430, 100)
        self.assertEqual(rot.az, 0)
        self.assertEqual(sk.info_event()["wait"], "freq")


class TestApi(unittest.TestCase):
    def test_mem_sweep_ibp(self):
        class Cat:
            def __init__(self):
                self.rig = FakeRig()

            def ptt_allowed(self):
                return False

        class H(api.ApiHost):
            def __init__(self):
                self.cat = Cat()
                self.rotor = FakeRotor()
                self.mem = R.RigMemory()
                self.saves = 0
                self.sw = R.SignalSweep()

            def rig_memory(self):
                return self.mem

            def save_rig_memory(self):
                self.saves += 1

            def sweep_start(self, frm, to, step, el):
                return self.sw.start(frm, to, step, el or 0, False, 0)

            def sweep_info(self):
                return self.sw.info(True)

        h = H()
        h.cat.rig.set_freq(14074000)
        s = api.ApiSession()
        s.authed = True
        out = s.handle('{"c":"catset","band":"2m"}', h)[0]
        self.assertIn('"e":"ok"', out)
        self.assertEqual(h.cat.rig.st.freq, 145500000)
        self.assertIn("band", s.handle('{"c":"catset","band":"3m"}', h)[0])
        out = s.handle('{"c":"mem","op":"save","n":"Repe"}', h)[0]
        self.assertIn('"n":"Repe"', out)
        self.assertIn('"bands":["160m"', out)
        self.assertIn('"e":"err"', s.handle('{"c":"mem","op":"go","i":4}', h)[0])
        self.assertIn('"e":"ok"', s.handle('{"c":"sweep","on":true,"from":0,"to":90,"step":10}', h)[0])
        self.assertIn('"pts":[[0', s.handle('{"c":"sweep"}', h)[0])


if __name__ == "__main__":
    unittest.main()
