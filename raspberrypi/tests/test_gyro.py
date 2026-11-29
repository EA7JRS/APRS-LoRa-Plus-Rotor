# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Giroscopios junto a la antena: los mismos casos que testGyro de firmware/test_host/test_core.cpp."""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import gyro as G  # noqa: E402
from aprs_lora_plus_rotor.heading import HeadingRotor  # noqa: E402
from aprs_lora_plus_rotor.protocols import ST_MOVING  # noqa: E402


class Fake:
    def __init__(self, az=0.0, el=0.0):
        self.az, self.el = az, el
        self.min_az, self.max_az, self.min_el, self.max_el = 0.0, 450.0, 0.0, 180.0
        self.moving = False

    def set_pos(self, a, e):
        self.az, self.el = a, e
        return True

    def set_az(self, a):
        self.az = a
        return True

    def get_pos(self):
        return self.az, self.el

    def status(self):
        return ST_MOVING if self.moving else 0

    def stop(self):
        return True

    def stop_az(self):
        return True

    def park(self):
        return True

    def move(self, d, s):
        return True


class TestGyro(unittest.TestCase):
    def test_n2k(self):
        i = G.n2k_id(127257, 0x23)
        self.assertEqual((G.n2k_pgn(i), G.n2k_src(i)), (127257, 0x23))
        self.assertEqual(G.n2k_pgn(0x09F80123), 129025)
        self.assertEqual(G.n2k_pgn(0x0CEA2301), 59904)
        y, p, r = G.parse_127257(G.make_127257(1, 270, -3.5, 12.25))
        self.assertAlmostEqual(y % 360, 270, 2)
        self.assertAlmostEqual(p, -3.5, 2)
        self.assertAlmostEqual(r, 12.25, 2)
        y, p, r = G.parse_127257(G.make_127257(1, None, 4, None))
        self.assertIsNone(y)
        self.assertAlmostEqual(G.parse_127251(G.make_127251(2, -7.5)), -7.5, 4)
        self.assertIsNone(G.parse_127251(G.make_127251(2, None)))

    def test_witmotion(self):
        self.assertEqual(G.crc16(bytes([0x50, 0x03, 0x00, 0x3D, 0x00, 0x03])), 0x8699)   # ejemplo del manual de WitMotion
        q = G.wit_request(0x50)
        self.assertEqual(q, bytes([0x50, 0x03, 0x00, 0x34, 0x00, 0x0C, 0x09, 0x80]))
        w = G.wit_reply(0x51, 200.0, 1.5, -2.0, 15.0)
        y, p, r, rt = G.wit_parse(w, 0x51)
        self.assertAlmostEqual(y % 360, 200, 1)
        self.assertAlmostEqual(p, 1.5, 1)
        self.assertAlmostEqual(r, -2, 1)
        self.assertAlmostEqual(rt, 15, 1)
        self.assertIsNone(G.wit_parse(w, 0x50))
        bad = bytearray(w)
        bad[10] ^= 1
        self.assertIsNone(G.wit_parse(bytes(bad), 0x51))

    def test_fusion(self):
        m = G.Mount(-1, 10)
        s = G.Sample()
        m.apply(s, 30, 2, 1)
        self.assertAlmostEqual(s.yaw, 340)
        f = G.HeadingFusion(10)
        f.compass(100, 0)
        f.base(40, None, 0)
        self.assertAlmostEqual(f.heading, 100)
        for i in range(1, 11):
            f.compass(100 + i, i * 0.1)
            f.base(40 + i, None, i * 0.1)
        self.assertAlmostEqual(f.heading, 110, delta=0.2)
        self.assertAlmostEqual(f.rate, 10, delta=0.5)
        self.assertAlmostEqual(f.predicted(0.5), 115, delta=0.5)
        for i in range(11, 301):
            f.compass(110, i * 0.1)
            f.base(50 + (i - 10) * 0.01, 0.0, i * 0.1)
        self.assertAlmostEqual(f.heading, 110, delta=1.0)
        self.assertEqual(f.rate, 0.0)

    def test_heading_lead(self):
        fr = Fake()
        h = HeadingRotor(fr, True, 0.5)
        h.min_interval, h.lead_s = 0.2, 0.5
        h.set_rate(10)
        h.set_heading(90, 1.0)
        self.assertTrue(h.set_az(180))
        self.assertAlmostEqual(fr.az, 85)
        h.set_heading(91, 1.1)
        self.assertAlmostEqual(fr.az, 85)
        h.set_heading(92, 1.25)
        self.assertAlmostEqual(fr.az, 83)

    def test_hold(self):
        sr = Fake(100, 20)
        hr = G.HoldRotor(sr, True, 1.0, 15.0, 10.0)
        self.assertTrue(hr.set_pos(100, 20))
        hr.measure(100.3, 20, 0)
        hr.tick(0.01)
        self.assertEqual(hr.pushes, 0)
        hr.measure(96, 20, 0.1)
        hr.tick(0.1)
        hr.tick(0.5)
        self.assertAlmostEqual(sr.az, 100)
        hr.tick(0.95)
        self.assertAlmostEqual(sr.az, 104)
        self.assertEqual(hr.pushes, 1)
        self.assertAlmostEqual(hr.get_pos()[0], 100)
        sr.az = 380
        hr.measure(19, None, 1.2)
        self.assertAlmostEqual(hr.measured_az(), 379)
        # potenciometro: el rotor ve el empuje -> vuelve a mandar el objetivo sin desfase
        pr = Fake(100, 0)
        ph = G.HoldRotor(pr, True)
        ph.set_pos(100, 0)
        pr.az = 97
        ph.measure(97, None, 0)
        ph.tick(0.001)
        ph.tick(0.9)
        self.assertAlmostEqual(pr.az, 100)
        self.assertEqual(ph.corr_az, 0)
        # moviendose no empuja
        sr.az, sr.moving = 104, True
        hr.measure(90, 20, 2)
        hr.tick(2)
        hr.tick(3)
        self.assertEqual(hr.pushes, 1)
        sr.moving = False
        for i in range(20):
            hr.measure(80, 20, 4 + i)
            hr.tick(4 + i)
            hr.tick(4.9 + i)
        self.assertTrue(hr.slip)
        self.assertAlmostEqual(hr.corr_az, 15)
        self.assertAlmostEqual(sr.az, 115)
        self.assertTrue(hr.set_pos(120, 10))
        self.assertFalse(hr.slip)

    def test_service(self):
        """De punta a punta: tramas NMEA 2000 de la base y la cabeza -> rumbo al HeadingRotor, medida y cero."""
        cfg = {"on": True, "src": 1, "base": 0x30, "head": 0x31, "baseSign": 1, "headSign": 1, "baseOff": 0.0, "headOff": 0.0,
               "elOff": 0.0, "tau": 20.0, "leadMs": 300, "step": 0.5, "hold": True, "tol": 1.0, "maxCorr": 15.0, "slip": 10.0,
               "can": "can0", "dev": "/dev/null", "baud": 9600}
        rot = Fake(30, 10)
        hold = G.HoldRotor(rot)
        hd = HeadingRotor(hold, True, 3.0)
        g = G.Gyro(cfg, hd, hold, True, False)
        self.assertTrue(hold.enabled)
        self.assertAlmostEqual(hd.min_interval, 0.2)
        g.compass(90, 0)
        g.can_frame(G.n2k_id(127257, 0x30), G.make_127257(0, 85, 0, 0), 0)      # base: 85 + sesgo -> 90
        self.assertTrue(g.steering(0.5) and hd.have)
        self.assertAlmostEqual(hd.heading, 90, 3)
        g.can_frame(G.n2k_id(127257, 0x31), G.make_127257(0, 112, 9, 0), 0.1)   # cabeza: 112 - 85 = 27
        self.assertAlmostEqual(hold.measured_az(), 27, 1)
        self.assertEqual(g.zero(0.2), "")                                       # el rotor dice 30: cero de la cabeza +3
        self.assertAlmostEqual(cfg["headOff"], 3, 1)
        self.assertAlmostEqual(cfg["elOff"], 1, 1)
        g.can_frame(G.n2k_id(127257, 0x31), G.make_127257(0, 112, 9, 0), 0.3)
        self.assertAlmostEqual(hold.measured_az(), 30, 1)
        g.can_frame(G.n2k_id(127257, 0x99), G.make_127257(0, 0, 0, 0), 0.3)     # otro equipo: nada
        ev = g.event(0.4)
        self.assertIn("b", ev)
        self.assertIn("h", ev)
        self.assertAlmostEqual(ev["az"], 30, 0)


if __name__ == "__main__":
    unittest.main()
