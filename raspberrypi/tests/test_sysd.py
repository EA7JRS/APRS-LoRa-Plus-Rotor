# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Robustez del demonio: avisos a systemd, guardado a prueba de cortes y tareas vigiladas."""

import asyncio
import json
import os
import socket
import sys
import tempfile
import types
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import sysd  # noqa: E402
from aprs_lora_plus_rotor.config import Config  # noqa: E402
from aprs_lora_plus_rotor.main import Daemon  # noqa: E402


class TestNotify(unittest.TestCase):
    def test_notify(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "notify")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
            srv.bind(path)
            try:
                self.assertTrue(sysd.notify("READY=1", env={"NOTIFY_SOCKET": path}))
                self.assertEqual(srv.recv(64), b"READY=1")
            finally:
                srv.close()
        self.assertFalse(sysd.notify("READY=1", env={}))                       # fuera de systemd: nada
        self.assertFalse(sysd.notify("READY=1", env={"NOTIFY_SOCKET": "/nonexistent/x"}))

    def test_watchdog_interval(self):
        self.assertIsNone(sysd.watchdog_interval(env={}))
        self.assertEqual(sysd.watchdog_interval(env={"WATCHDOG_USEC": "30000000"}), 15.0)
        self.assertEqual(sysd.watchdog_interval(env={"WATCHDOG_USEC": "30000000", "WATCHDOG_PID": "42"}, pid=42), 15.0)
        self.assertIsNone(sysd.watchdog_interval(env={"WATCHDOG_USEC": "30000000", "WATCHDOG_PID": "42"}, pid=7))
        self.assertIsNone(sysd.watchdog_interval(env={"WATCHDOG_USEC": "x"}))


class TestAtomic(unittest.TestCase):
    def test_write_and_backup(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "sub", "a.json")
            sysd.atomic_write(p, '{"v": 1}', mode=0o600)
            self.assertFalse(os.path.exists(p + ".bak"))
            self.assertEqual(os.stat(p).st_mode & 0o777, 0o600)
            sysd.atomic_write(p, '{"v": 2}', mode=0o600)
            self.assertEqual(json.load(open(p)), {"v": 2})
            self.assertEqual(json.load(open(p + ".bak")), {"v": 1})
            self.assertFalse(os.path.exists(p + ".tmp"))
            sysd.atomic_write(p, '{"v": 3}', backup=False)
            self.assertEqual(json.load(open(p + ".bak")), {"v": 1})         # sin backup la copia no cambia

    def test_read_json_fallback(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "a.json")
            with self.assertRaises(FileNotFoundError):
                sysd.read_json(p)
            sysd.atomic_write(p, '{"v": 1}')
            sysd.atomic_write(p, '{"v": 2}')
            self.assertEqual(sysd.read_json(p), ({"v": 2}, False))
            open(p, "w").close()                                               # vacio, como tras un corte de luz
            self.assertEqual(sysd.read_json(p), ({"v": 1}, True))
            os.unlink(p + ".bak")
            with self.assertRaises(ValueError):
                sysd.read_json(p)
            os.unlink(p)
            open(p + ".bak", "w").write("{roto")
            with self.assertRaises(FileNotFoundError):                         # sin principal: primera vez
                sysd.read_json(p)

    def test_config_uses_backup(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "config.json")
            c = Config(p)
            c.data["name"] = "uno"
            c.save()
            c.data["name"] = "dos"
            c.save()
            with open(p, "w") as f:
                f.write('{"name": "do')                                        # a medias
            c2 = Config(p)
            self.assertTrue(c2.load())
            self.assertEqual(c2.data["name"], "uno")
            self.assertEqual(os.stat(p + ".bak").st_mode & 0o777, 0o600)       # lleva el PIN


class TestSupervisor(unittest.TestCase):
    def _host(self):
        h = types.SimpleNamespace(task_errors={}, RESTART_MIN=0.01, RESTART_MAX=0.04, STABLE_S=120.0)
        h.supervise = types.MethodType(Daemon._supervise, h)
        return h

    def test_restart_after_error(self):
        h = self._host()
        runs = []

        async def work():
            runs.append(1)
            if len(runs) < 3:
                raise ZeroDivisionError("boom")

        with self.assertLogs(level="ERROR"):
            asyncio.run(asyncio.wait_for(h.supervise("sky", work), 2))
        self.assertEqual(len(runs), 3)                                         # dos fallos, a la tercera termina
        self.assertEqual(h.task_errors["sky"]["n"], 2)
        self.assertIn("ZeroDivisionError: boom", h.task_errors["sky"]["err"])

    def test_normal_end_and_cancel(self):
        h = self._host()
        runs = []

        async def done():
            runs.append(1)

        asyncio.run(h.supervise("tle", done))
        self.assertEqual((runs, h.task_errors), ([1], {}))

        async def forever():
            await asyncio.sleep(10)

        async def main():
            t = asyncio.create_task(h.supervise("x", forever))
            await asyncio.sleep(0.01)
            t.cancel()
            with self.assertRaises(asyncio.CancelledError):
                await t
        asyncio.run(main())
        self.assertNotIn("x", h.task_errors)


if __name__ == "__main__":
    unittest.main()
