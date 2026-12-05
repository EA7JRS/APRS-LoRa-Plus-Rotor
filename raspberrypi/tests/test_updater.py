# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Buscar actualizacion: con un repositorio de pega (un origen y su clon), sin red."""

import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import updater as U  # noqa: E402
from aprs_lora_plus_rotor.api import ApiHost, ApiSession  # noqa: E402

GIT = shutil.which("git")


def git(cwd, *a):
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "init.defaultBranch=main", *a], cwd=cwd, check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def put_version(repo, v):
    p = os.path.join(repo, U.VERSION_FILE)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w") as f:
        f.write('"""x"""\n__version__ = "%s"\n' % v)
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "v" + v)


@unittest.skipUnless(GIT, "sin git")
class TestUpdater(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()
        self.origin = os.path.join(self.d, "origin")
        self.clone = os.path.join(self.d, "clone")
        os.makedirs(self.origin)
        git(self.origin, "init", "-q")
        put_version(self.origin, "5.5.5")
        git(self.d, "clone", "-q", self.origin, self.clone)
        self.script = os.path.join(self.d, "update.sh")
        with open(self.script, "w") as f:
            f.write('#!/bin/sh\nset -e\ncd "%s"\ngit pull --ff-only\n' % self.clone)

    def tearDown(self):
        shutil.rmtree(self.d, ignore_errors=True)

    def test_repo_from_script_and_version(self):
        self.assertEqual(U.script_repo(self.script), self.clone)
        self.assertEqual(U.script_repo(os.path.join(self.d, "nada.sh")), "")
        self.assertEqual(U.version_of('"""doc"""\n__version__ = "5.5.6"\n'), "5.5.6")
        self.assertEqual(U.version_of("nada"), "")

    def test_up_to_date_then_new_version(self):
        u = U.Updater(self.script, "5.5.5")
        d = u.check()
        self.assertEqual((d["st"], d.get("err"), d["behind"], d["avail"], d["dirty"]), ("done", None, 0, "5.5.5", 0))
        self.assertEqual(d["head"], d["new"])
        put_version(self.origin, "5.5.6")                  # sale una version en el origen
        with open(os.path.join(self.origin, "otro.txt"), "w") as f:
            f.write("x")
        git(self.origin, "add", "-A")
        git(self.origin, "commit", "-q", "-m", "mas")
        d = u.check()
        self.assertEqual((d["behind"], d["avail"]), (2, "5.5.6"))
        self.assertNotEqual(d["head"], d["new"])
        self.assertRegex(d["when"], r"^\d{4}-\d\d-\d\d$")
        # mirar no cambia nada: el clon sigue donde estaba
        self.assertEqual(U.version_of(open(os.path.join(self.clone, U.VERSION_FILE)).read()), "5.5.5")
        with open(os.path.join(self.clone, U.VERSION_FILE), "a") as f:
            f.write("# tocado\n")
        open(os.path.join(self.clone, "suelto.txt"), "w").close()
        self.assertEqual(u.check()["dirty"], 1)            # lo tocado cuenta; lo que no es del codigo, no

    def test_errors_are_told(self):
        self.assertEqual(U.Updater(os.path.join(self.d, "nada.sh"), "1").check()["err"], "no repo")
        shutil.rmtree(self.origin)                         # el origen ya no esta (como sin red)
        d = U.Updater(self.script, "5.5.5").check()
        self.assertTrue(d["err"])
        self.assertNotIn("behind", d)

    def test_background_check_and_api(self):
        u = U.Updater(self.script, "5.5.5")
        self.assertEqual(u.event(), {"st": "idle", "e": "upd", "inst": "5.5.5"})
        u.start_check()
        for _ in range(100):
            if u.event()["st"] == "done":
                break
            time.sleep(0.05)
        self.assertEqual((u.event()["st"], u.event()["behind"]), ("done", 0))

        class H(ApiHost):
            def __init__(s):
                s.asked = []

            def update_state(s, start=False, settings=None):
                s.asked.append(settings if settings else start)
                return {"e": "upd", "st": "checking" if start else "done", "inst": "5.5.5"}

            def self_update(s):
                s.asked.append("install")
                return ""
        h = H()
        api = ApiSession()
        api.authed = True
        import json
        self.assertEqual(json.loads(api.handle('{"c":"update","check":true}', h)[0])["st"], "checking")
        self.assertEqual(json.loads(api.handle('{"c":"update","get":true}', h)[0])["st"], "done")
        api.handle('{"c":"update","set":{"auto":true,"from":2}}', h)
        api.handle('{"c":"update"}', h)
        self.assertEqual(h.asked, [True, False, {"auto": True, "from": 2}, "install"])


class TestSchedule(unittest.TestCase):
    def test_window(self):
        self.assertTrue(U.in_window(3, 3, 5) and U.in_window(4, 3, 5))
        self.assertFalse(U.in_window(5, 3, 5) or U.in_window(2, 3, 5))
        self.assertTrue(U.in_window(23, 22, 2) and U.in_window(1, 22, 2))      # cruza la medianoche
        self.assertFalse(U.in_window(2, 22, 2) or U.in_window(12, 22, 2))
        self.assertFalse(U.in_window(3, 3, 3) or U.in_window(24, 0, 23))        # sin franja; hora imposible

    def test_when_to_check(self):
        s = U.Schedule(1000.0)
        on, off = {"notify": True}, {"notify": False, "auto": False}
        self.assertFalse(s.check_due(1000.0 + 60, on))
        self.assertTrue(s.check_due(1000.0 + U.FIRST_CHECK_S, on))
        self.assertFalse(s.check_due(1e6, off))
        self.assertTrue(s.check_due(1e6, {"auto": True}))
        s.last_check = 5000.0
        self.assertFalse(s.check_due(5000.0 + U.CHECK_EVERY_S - 1, on))
        self.assertTrue(s.check_due(5000.0 + U.CHECK_EVERY_S, on))

    def test_when_to_install(self):
        at = lambda h: time.mktime((2026, 12, 5, h, 30, 0, 0, 0, -1))  # noqa: E731
        s = U.Schedule(0.0)
        cfg = {"auto": True, "from": 3, "to": 5}
        new = {"st": "done", "behind": 2, "dirty": 0, "new": "abc1234"}
        self.assertTrue(s.install_due(at(3), cfg, new, False))
        self.assertFalse(s.install_due(at(12), cfg, new, False))                    # fuera de la franja
        self.assertFalse(s.install_due(at(3), dict(cfg, auto=False), new, False))   # modo manual
        self.assertFalse(s.install_due(at(3), cfg, new, True))                      # el rotor se mueve
        self.assertFalse(s.install_due(at(3), cfg, dict(new, behind=0), False))     # al dia
        self.assertFalse(s.install_due(at(3), cfg, dict(new, dirty=1), False))      # codigo tocado a mano
        self.assertFalse(s.install_due(at(3), cfg, dict(new, err="timeout"), False))
        self.assertFalse(s.install_due(at(3), cfg, {"st": "checking"}, False))
        self.assertFalse(s.install_due(1000.0, cfg, new, False))                    # reloj sin poner (1970)
        s.tried = "abc1234"
        self.assertFalse(s.install_due(at(3), cfg, new, False))                     # no insiste con la misma
        self.assertTrue(s.install_due(at(3), cfg, dict(new, new="def5678"), False))


if __name__ == "__main__":
    unittest.main()
