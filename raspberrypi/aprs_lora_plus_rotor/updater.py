# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Actualizacion desde la WebUI (Raspberry Pi / Linux): mirar en GitHub si hay una version nueva.

La carpeta del codigo es la que anoto install.sh en update.sh. git se ejecuta con el dueno de esa carpeta
(el servicio corre como root y git no trabaja en una carpeta ajena). Mirar no cambia nada: solo hace
«git fetch» y compara; instalar lo hace update.sh, lanzado aparte por el programa principal."""

from __future__ import annotations

import os
import pwd
import re
import subprocess
import threading
import time

VERSION_FILE = "raspberrypi/aprs_lora_plus_rotor/__init__.py"


def script_repo(script: str) -> str:
    """La carpeta del codigo que recuerda update.sh (su linea «cd "..."»); '' si no hay."""
    try:
        with open(script, encoding="utf-8") as f:
            for line in f:
                m = re.match(r'\s*cd "(.+)"\s*$', line)
                if m:
                    return m.group(1)
    except OSError:
        pass
    return ""


def version_of(text: str) -> str:
    m = re.search(r'^__version__\s*=\s*"([^"]+)"', text or "", re.M)
    return m.group(1) if m else ""


CHECK_EVERY_S = 6 * 3600.0       # cada cuanto se mira sola
FIRST_CHECK_S = 120.0            # la primera, a los dos minutos de arrancar


def in_window(hour: int, frm: int, to: int) -> bool:
    """¿La hora local esta dentro de la franja [frm, to)? Puede cruzar la medianoche; frm = to no es ninguna franja."""
    if not (0 <= hour <= 23) or frm == to:
        return False
    if frm < to:
        return frm <= hour < to
    return hour >= frm or hour < to


class Schedule:
    """Cuando mirar sola y cuando instalar sola. No hace nada por si misma: dice que toca."""

    def __init__(self, started: float):
        self.started = started
        self.last_check = 0.0
        self.tried = ""              # ultima version (commit) que se intento instalar sola: no se insiste con la misma

    def check_due(self, now: float, cfg: dict) -> bool:
        if not (cfg.get("notify") or cfg.get("auto")):
            return False
        if self.last_check == 0.0:
            return now - self.started >= FIRST_CHECK_S
        return now - self.last_check >= CHECK_EVERY_S

    def install_due(self, now: float, cfg: dict, state: dict, moving: bool, clock_ok: bool = True) -> bool:
        if not cfg.get("auto") or moving or not clock_ok:
            return False
        if state.get("st") != "done" or state.get("err") or not state.get("behind") or state.get("dirty"):
            return False
        if state.get("new") == self.tried:
            return False
        lt = time.localtime(now)
        if lt.tm_year < 2024:                       # sin hora no hay franja: no se instala a ciegas
            return False
        try:
            return in_window(lt.tm_hour, int(cfg.get("from", 3)), int(cfg.get("to", 5)))
        except (TypeError, ValueError):
            return False


class Updater:
    def __init__(self, script: str, installed: str, run=subprocess.run):
        self.script = script
        self.installed = installed
        self._run = run
        self._lock = threading.Lock()
        self.state: dict = {"st": "idle"}       # idle | checking | done

    def repo(self) -> str:
        return script_repo(self.script)

    def _git(self, repo: str, *args: str, timeout: float = 20.0) -> str:
        argv = ["git", "-C", repo, *args]
        try:
            owner = pwd.getpwuid(os.stat(repo).st_uid).pw_name
        except (OSError, KeyError):
            owner = ""
        if owner and owner != "root" and os.geteuid() == 0:
            argv = ["runuser", "-u", owner, "--"] + argv
        r = self._run(argv, capture_output=True, text=True, timeout=timeout)
        if r.returncode != 0:
            raise RuntimeError((r.stderr or r.stdout or "git").strip().splitlines()[-1][:160])
        return r.stdout.strip()

    def check(self) -> dict:
        """Mira en el origen si hay algo nuevo (bloquea unos segundos: se llama desde un hilo)."""
        d: dict = {"st": "done", "t": int(time.time())}
        repo = self.repo()
        if not repo or not os.path.isdir(os.path.join(repo, ".git")):
            d["err"] = "no repo"
            return d
        d["repo"] = repo
        try:
            branch = self._git(repo, "rev-parse", "--abbrev-ref", "HEAD")
            d["branch"] = branch
            self._git(repo, "fetch", "--quiet", "origin", branch, timeout=90.0)
            d["head"] = self._git(repo, "rev-parse", "--short=7", "HEAD")
            d["new"] = self._git(repo, "rev-parse", "--short=7", "origin/" + branch)
            d["behind"] = int(self._git(repo, "rev-list", "--count", "HEAD..origin/" + branch) or 0)
            d["avail"] = version_of(self._git(repo, "show", "origin/" + branch + ":" + VERSION_FILE))
            d["when"] = self._git(repo, "log", "-1", "--format=%cs", "origin/" + branch)
            # cambios hechos a mano en archivos del codigo: git pull podria negarse
            d["dirty"] = sum(1 for ln in self._git(repo, "status", "--porcelain").splitlines() if ln and not ln.startswith("??"))
        except subprocess.TimeoutExpired:
            d["err"] = "timeout"
        except (RuntimeError, OSError, ValueError) as e:
            d["err"] = str(e) or "git"
        return d

    def start_check(self) -> None:
        with self._lock:
            if self.state.get("st") == "checking":
                return
            self.state = {"st": "checking"}

        def work():
            d = self.check()
            with self._lock:
                self.state = d
        threading.Thread(target=work, name="update-check", daemon=True).start()

    def event(self) -> dict:
        with self._lock:
            d = dict(self.state)
        d.update(e="upd", inst=self.installed)
        return d
