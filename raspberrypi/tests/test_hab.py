# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Globos (HAB): los mismos casos que testHab de firmware/test_host/test_core.cpp."""

import math
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import hab as H  # noqa: E402
from aprs_lora_plus_rotor import sky  # noqa: E402


class Fake:
    def __init__(self):
        self.az, self.el = 0.0, 0.0
        self.min_az, self.max_az, self.min_el, self.max_el, self.has_el = 0.0, 450.0, 0.0, 180.0, True

    def set_pos(self, a, e):
        self.az, self.el = a, e
        return True

    def set_az(self, a):
        self.az = a
        return True

    def get_pos(self):
        return self.az, self.el

    def stop(self):
        return True

    def stop_az(self):
        return True

    def park(self):
        return True

    def move(self, *a, **k):
        return True


class TestHab(unittest.TestCase):
    def test_parse(self):
        p = H.parse("EA7XYZ-11>APRS,WIDE2-1:!3632.40N/00617.40WO/A=098425 Globo")
        self.assertEqual((p.src, p.table, p.sym), ("EA7XYZ-11", "/", "O"))
        self.assertAlmostEqual(p.lat, 36.54, 6)
        self.assertAlmostEqual(p.lon, -6.29, 6)
        self.assertAlmostEqual(p.alt, 30000.0, delta=0.1)
        self.assertTrue(H.is_balloon(p, 6000))
        p = H.parse("<\xff\x01EB1ABC>APLRT1:@123456z3632.40N/00617.40W>090/010")
        self.assertEqual(p.sym, ">")
        self.assertIsNone(p.alt)
        p = H.parse("N0CALL>APRS:=/5L!!<*e7OS]S")
        self.assertAlmostEqual(p.lat, 49.5, 4)
        self.assertAlmostEqual(p.lon, -72.75, 4)
        self.assertAlmostEqual(p.alt / 0.3048, 10004, delta=2)
        self.assertIsNone(H.parse("N0CALL>APRS:>estado"))
        q = H.Pos()
        q.src, q.table, q.sym = "EC1AA-11", "/", ">"
        self.assertTrue(H.is_balloon(q, 6000))
        q.src, q.alt = "EC1AA-9", 9000
        self.assertTrue(H.is_balloon(q, 6000))
        q.sym = "^"
        self.assertFalse(H.is_balloon(q, 6000))
        self.assertTrue(H.call_match("EA7XYZ-11", "EA7XYZ") and not H.call_match("EA7XYZ-12", "EA7XYZ-11"))
        az, el, d = H.azel(36.0, -6.0, 0, 36.0 + 100000.0 / 111195.0, -6.0, 30000)
        self.assertAlmostEqual(az, 0, 2)
        self.assertAlmostEqual(d, 100000, delta=50)
        self.assertTrue(16 < el < 16.6)

    def test_target(self):
        h = H.HabTarget({"predictS": 120})
        self.assertEqual(h.on_frame("EA7XYZ-11>APRS:!3600.00N/00600.00WO/A=016404", 1000), 2)
        self.assertEqual(h.call, "EA7XYZ-11")
        self.assertEqual(h.on_frame("EA7XYZ-11>APRS:!3601.00N/00600.00WO/A=019685", 1060), 1)
        self.assertEqual(h.on_frame("EB2ZZZ-11>APRS:!3700.00N/00600.00WO", 1070), 0)
        la, lo, al = h.estimate(1090)
        self.assertAlmostEqual(la, 36 + 1.5 / 60, 6)
        self.assertAlmostEqual(al, 6500, delta=1)
        self.assertAlmostEqual(h.estimate(1660)[0], 36 + 3.0 / 60, 6)
        self.assertAlmostEqual(h.climb(), 1000.0 / 60, 2)
        self.assertIsNone(h.estimate(1060 + 1801))
        self.assertEqual(h.on_frame("EB2ZZZ-11>APRS:!3700.00N/00600.00WO", 1060 + 1900), 2)

    def test_sky(self):
        f = Fake()
        s = sky.SkyRotor(f)
        s.hab = H.HabTarget({"call": "EA7XYZ-11"})
        self.assertEqual(sky.parse("hab"), sky.HAB)
        self.assertEqual(s.start(sky.HAB, (36.53, -6.29), t=2e9, now=0), "")
        self.assertEqual(s.info_event()["wait"], "fix")
        s.hab.fix(36.9, -6.29, 25000, 2e9)
        s.tick(2e9, 10)
        self.assertAlmostEqual(f.az, 0, 1)
        self.assertTrue(30 < f.el < 32)
        ev = s.info_event()
        self.assertEqual((ev["t"], ev["n"], ev["alt"]), ("hab", "EA7XYZ-11", 25000))
        s.set_pos(10, 10)
        self.assertFalse(s.tracking)
        self.assertGreater(s.client_t, 0)


if __name__ == "__main__":
    unittest.main()
