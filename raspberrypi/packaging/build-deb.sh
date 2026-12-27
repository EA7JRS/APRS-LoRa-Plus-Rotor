#!/bin/sh
# Copyright (C) 2026 Manuel - EA7JRS - GPL-3.0-or-later
# Construye el paquete Debian del rotor (aprs-lora-plus-rotor) con dpkg-deb.
# Paquete "all" (Python puro): vale para arm64 / armhf (Raspberry Pi) y amd64.
# Uso: raspberrypi/packaging/build-deb.sh [carpeta-de-salida]   (por defecto ./dist)
set -e

HERE=$(cd "$(dirname "$0")" && pwd)       # .../raspberrypi/packaging
RPI=$(cd "$HERE/.." && pwd)               # .../raspberrypi
REPO=$(cd "$RPI/.." && pwd)               # raiz del repositorio
OUT=${1:-$PWD/dist}
mkdir -p "$OUT"

VER=$(python3 -c "import sys; sys.path.insert(0, '$RPI'); from aprs_lora_plus_rotor import __version__; print(__version__)")
PKG=aprs-lora-plus-rotor
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT

# ---- contenido ------------------------------------------------------------------------------------------------------
install -d "$STAGE/opt/aprs-lora-plus-rotor/aprs_lora_plus_rotor"
# El paquete Python, sin __pycache__ ni las pruebas
( cd "$RPI/aprs_lora_plus_rotor" && find . -name '__pycache__' -prune -o -type f -print | \
  while IFS= read -r f; do install -D -m 644 "$f" "$STAGE/opt/aprs-lora-plus-rotor/aprs_lora_plus_rotor/$f"; done )
# La WebUI es la misma pagina que la del firmware
install -m 644 "$REPO/firmware/src/web_page.h" "$STAGE/opt/aprs-lora-plus-rotor/aprs_lora_plus_rotor/web_page.h"
# Fuentes de los descodificadores de balizas: se compilan en el equipo (bash /opt/aprs-lora-plus-rotor/native/build.sh /opt/aprs-lora-plus-rotor/decoders)
( cd "$RPI/native" && find . -type f -print | while IFS= read -r f; do install -D -m 644 "$f" "$STAGE/opt/aprs-lora-plus-rotor/native/$f"; done )
chmod 755 "$STAGE/opt/aprs-lora-plus-rotor/native/build.sh"
# La antena Sea Tel (seatel_rotctld) y el ntpsec.conf de referencia
install -D -m 644 "$RPI/seatel_rotctld.py" "$STAGE/opt/aprs-lora-plus-rotor/seatel_rotctld.py"
install -D -m 644 "$RPI/ntpsec.conf" "$STAGE/opt/aprs-lora-plus-rotor/ntpsec.conf"
# Servicio systemd
install -D -m 644 "$RPI/aprs-lora-plus-rotor.service" "$STAGE/lib/systemd/system/aprs-lora-plus-rotor.service"
install -D -m 644 "$RPI/hardening.conf" "$STAGE/lib/systemd/system/aprs-lora-plus-rotor.service.d/hardening.conf"
# Documentacion minima
install -D -m 644 "$REPO/README.md" "$STAGE/usr/share/doc/$PKG/README.md"

# ---- control + scripts de mantenimiento -----------------------------------------------------------------------------
install -d "$STAGE/DEBIAN"
SIZE=$(du -ks "$STAGE" | cut -f1)
sed -e "s/__VERSION__/$VER/" -e "s/__SIZE__/$SIZE/" "$HERE/debian/control.in" > "$STAGE/DEBIAN/control"
for s in postinst prerm postrm; do
    install -m 755 "$HERE/debian/$s" "$STAGE/DEBIAN/$s"
done
# conffile: la configuracion la gestiona el postinst (no se sobrescribe), no va como conffile de dpkg

DEB="$OUT/${PKG}_${VER}_all.deb"
dpkg-deb --root-owner-group --build "$STAGE" "$DEB"
echo "$DEB"
