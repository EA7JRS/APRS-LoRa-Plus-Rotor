# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Estaciones APRS, barcos (AIS) y aviones (ADS-B): listas y seguimiento (los casos de testHab del firmware)."""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import hab as H  # noqa: E402
from aprs_lora_plus_rotor import sky  # noqa: E402
from aprs_lora_plus_rotor import api  # noqa: E402
from aprs_lora_plus_rotor.ais import Decoder, parse_json  # noqa: E402
from aprs_lora_plus_rotor.traffic import Traffic  # noqa: E402
from aprs_lora_plus_rotor.traffic import parse_aprsfi, clean_query  # noqa: E402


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

    def park(self):
        return True


class TestAis(unittest.TestCase):
    def test_decode(self):
        d = Decoder()
        r = d.feed("!AIVDM,1,1,,A,15RTgt0PAso;90TKcjM8h6g208CQ,0*4A")
        self.assertEqual(r["mmsi"], 371798000)
        self.assertAlmostEqual(r["lat"], 48.38163, 4)
        self.assertAlmostEqual(r["lon"], -123.39538, 4)
        self.assertFalse(r["own"])
        self.assertIsNone(d.feed("!AIVDM,2,1,1,A,55?MbV02;H;s<HtKR20EHE:0@T4@Dn2222222216L961O5Gf0NSQEp6ClRp8,0*1C"))
        r = d.feed("!AIVDM,2,2,1,A,88888888880,2*25")
        self.assertEqual((r["mmsi"], r["name"]), (351759000, "EVER DIADEM"))
        self.assertIsNone(d.feed("!AIVDM,1,1,,A,15RTgt0PAso;90TKcjM8h6g208CQ,0*4B"))   # suma mal
        self.assertIsNone(d.feed("$GPRMC,,"))

    def test_json(self):
        r = parse_json('{"class":"AIS","device":"AIS-catcher","type":1,"mmsi":371798000,"scaled":true,"lon":-123.395383,"lat":48.381633}')
        self.assertEqual(r["mmsi"], 371798000)
        self.assertAlmostEqual(r["lat"], 48.381633)
        self.assertEqual(parse_json('{"type":5,"mmsi":351759000,"shipname":"EVER DIADEM@@@"}')["name"], "EVER DIADEM")
        self.assertIsNone(parse_json('{"type":1,"mmsi":1,"lat":91,"lon":181}'))
        self.assertEqual(parse_json('{"type":9,"mmsi":111224500,"alt":300,"lat":36.5,"lon":-6.3}')["alt"], 300.0)
        got = []
        tr = Traffic({"ais": {"host": "", "port": 5012, "udp": 0}, "adsb": {"host": "", "port": 30003}, "aprsfi": {"key": ""}},
                     lambda *a: got.append(a), None, None)
        tr.ais_line('{"type":1,"mmsi":224000001,"lat":36.5,"lon":-6.2}')
        tr.ais_line("!AIVDM,1,1,,A,15RTgt0PAso;90TKcjM8h6g208CQ,0*4A")
        self.assertEqual([g[0] for g in got], [224000001, 371798000])


class TestTraffic(unittest.TestCase):
    def test_sbs(self):
        m = H.sbs_parse("MSG,3,1,1,3443C1,1,2026/11/29,22:00:01.000,2026/11/29,22:00:01.000,,35000,,,36.75000,-6.29000,,,0,0,0,0")
        self.assertEqual(m["hex"], "3443C1")
        self.assertAlmostEqual(m["alt"], 10668, 0)
        self.assertAlmostEqual(m["lat"], 36.75)
        m1 = H.sbs_parse("MSG,1,1,1,3443C1,1,,,,,IBE1234 ,,,,,,,,,,,0")
        self.assertEqual((m1["flight"], m1["lat"]), ("IBE1234", None))
        self.assertIsNone(H.sbs_parse("STA,,,"))
        t = H.TrafficTarget("adsb")
        t.set_call("ibe1234")
        self.assertTrue(t.sbs(m1, 100))
        self.assertTrue(t.sbs(m, 100) and t.have)
        self.assertFalse(t.sbs(H.sbs_parse("MSG,3,1,1,ABCDEF,1,,,,,,1000,,,36.0,-6.0,,,0,0,0,0"), 100))
        a = H.TrafficTarget("ais")
        a.set_call("MI BARCO")
        self.assertTrue(a.ais(224123456, "MI BARCO  ", None, None, None, 1))
        self.assertTrue(a.ais(224123456, "", 36.5, -6.2, None, 2) and a.have)    # despues, por el MMSI

    def test_table(self):
        tb = H.ObjTable(3, 600)
        tb.pos("LEJOS", 37.53, -6.29, None, 1000)
        tb.pos("CERCA", 36.63, -6.29, 500, 1000, "lora")
        tb.up("CERCA")["sym"] = "/>"
        tb.up("SINPOS")["name"] = "x"
        rows = tb.list((36.53, -6.29, 0), 1100)
        self.assertEqual([r[0] for r in rows], ["CERCA", "LEJOS"])
        self.assertAlmostEqual(rows[0][6], 11.1, 1)
        self.assertEqual((rows[0][4], rows[0][5], rows[0][9], rows[0][10]), (500, 100, "/>", "lora"))
        self.assertEqual(tb.list((0, 0, 0), 1601), [])
        tb.pos("NUEVA", 36.6, -6.3, None, 2000)
        self.assertEqual(len(tb.v), 3)
        self.assertNotIn("SINPOS", tb.v)

    def test_aprsfi(self):
        hits, e = parse_aprsfi({"result": "ok", "entries": [{"name": "ea7jrs-9", "lat": "36.53", "lng": "-6.29",
                                                              "altitude": "12", "lasttime": "1794490200", "symbol": "/>"}]})
        self.assertEqual((e, hits[0][0], hits[0][3], hits[0][5]), ("", "EA7JRS-9", 12.0, "/>"))
        self.assertEqual(parse_aprsfi({"result": "fail", "description": "bad key"})[1], "aprs.fi: bad key")
        self.assertEqual(clean_query(" ea7jrs-9, eb1abc"), "EA7JRS-9,EB1ABC")
        self.assertEqual(clean_query("x&y"), "")

    def test_api(self):
        f = Fake()
        s = sky.SkyRotor(f)
        objs = {sky.APRS: H.ObjTable()}
        s.movers = {sky.APRS: H.MoveTarget("aprs")}

        class Host(api.ApiHost):
            rotor = s
            sky = s

            def sky_start(self, t):
                return s.start(t, (36.53, -6.29), t=2e9, now=0)

            def mover_call(self, t, oid):
                m = s.mover(t)
                m.set_call(oid)
                b = objs[t].best(m)
                if b and not m.have:
                    m.fix(b["lat"], b["lon"], b["alt"], b["t"])
                return "" if m.call else "id"

            def obj_put(self, t, d):
                objs[t].pos(d["id"], d["lat"], d["lon"], None, 2e9 - 5, "app")
                return ""

            def obj_list(self, t):
                return {"pos": True, "rows": objs[t].list((36.53, -6.29, 0), 2e9)}
        h, ses = Host(), api.ApiSession()
        out = ses.handle('{"c":"obj","k":"aprs","id":"EA7AAA-9","lat":36.63,"lon":-6.29}', h)
        self.assertIn('"ok"', out[0])
        out = ses.handle('{"c":"objlist","k":"aprs"}', h)
        self.assertIn('objlist', out[0])
        self.assertIn("EA7AAA-9", out[0])
        self.assertIn("err", ses.handle('{"c":"objlist","k":"sun"}', h)[0])
        ses.handle('{"c":"track","t":"aprs","id":"EA7AAA-9"}', h)
        self.assertEqual(s.target, sky.APRS)
        self.assertAlmostEqual(f.az, 0, 0)
        self.assertEqual(s.info_event()["n"], "EA7AAA-9")
        self.assertIn("no aprs.fi", ses.handle('{"c":"aprsfi","q":"EA7AAA"}', h)[0])


if __name__ == "__main__":
    unittest.main()
