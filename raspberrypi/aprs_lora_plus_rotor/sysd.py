# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Lo que el demonio necesita de systemd y del disco, sin dependencias.

- notify(): avisos a systemd (READY=1 al arrancar, WATCHDOG=1 mientras el programa vive, STATUS=...). Fuera de
  systemd (sin NOTIFY_SOCKET) no hace nada.
- watchdog_interval(): cada cuanto avisar (la mitad del WatchdogSec de la unidad), o None si no hay vigilancia.
- atomic_write() / read_json(): guardar sin dejar archivos a medias en la tarjeta SD tras un corte de luz
  (archivo temporal + fsync + rename + fsync de la carpeta) y con una copia «.bak» de la version anterior,
  que read_json() usa si el archivo principal no se puede leer."""

from __future__ import annotations

import json
import os
import socket


def notify(msg: str, env=os.environ) -> bool:
    """Manda un aviso a systemd (sd_notify). True si salio."""
    path = env.get("NOTIFY_SOCKET", "")
    if not path:
        return False
    if path[0] == "@":                                  # socket abstracto
        path = "\0" + path[1:]
    try:
        with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM | socket.SOCK_CLOEXEC) as s:
            s.connect(path)
            s.sendall(msg.encode("utf-8", "replace"))
        return True
    except OSError:
        return False


def watchdog_interval(env=os.environ, pid: int | None = None) -> float | None:
    """Segundos entre avisos WATCHDOG=1 (la mitad de WatchdogSec), o None si systemd no vigila este proceso."""
    try:
        usec = int(env.get("WATCHDOG_USEC", "0"))
    except ValueError:
        return None
    if usec <= 0:
        return None
    wpid = env.get("WATCHDOG_PID", "")
    if wpid and wpid != str(os.getpid() if pid is None else pid):
        return None
    return max(0.5, usec / 1e6 / 2.0)


def _fsync_dir(d: str) -> None:
    try:
        fd = os.open(d or ".", os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
    except OSError:
        return
    try:
        os.fsync(fd)
    except OSError:
        pass
    finally:
        os.close(fd)


def atomic_write(path: str, text: str, mode: int = 0o644, backup: bool = True) -> None:
    """Escribe text en path sin pasar nunca por un archivo vacio o a medias. Con backup, la version anterior
    queda en path + '.bak'. Lanza OSError si no se puede."""
    d = os.path.dirname(path) or "."
    os.makedirs(d, exist_ok=True)
    data = text.encode("utf-8")
    if backup and os.path.exists(path):
        try:
            with open(path, "rb") as f:
                old = f.read()
            if old and old != data:                     # una copia vacia o igual no sirve de reserva
                _write_synced(path + ".bak", old, mode)
        except OSError:
            pass
    _write_synced(path, data, mode)
    _fsync_dir(d)


def _write_synced(path: str, data: bytes, mode: int) -> None:
    tmp = path + ".tmp"
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, mode)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.chmod(tmp, mode)
        os.replace(tmp, path)
    except BaseException:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


def read_json(path: str):
    """(datos, de_la_copia) del archivo JSON; si el principal falta o esta roto, la copia '.bak'.
    FileNotFoundError si no hay ninguno; ValueError si los dos estan rotos."""
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f), False
    except FileNotFoundError:
        missing: Exception = FileNotFoundError(path)    # sin principal: como si fuera la primera vez
    except ValueError as e:                             # vacio o a medias (corte de luz)
        missing = e
    try:
        with open(path + ".bak", encoding="utf-8") as f:
            return json.load(f), True
    except (OSError, ValueError):
        raise missing from None
