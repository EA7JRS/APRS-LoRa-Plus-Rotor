#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
#
# Comprobacion de la instalacion de APRS LoRa+ Rotor en Raspberry Pi / Linux: paquetes, Hamlib, programa,
# configuracion, servicio, WebUI, Bluetooth, hora y descodificadores. Solo lee: no cambia nada, y de la
# configuracion solo ensena datos sin secreto (nunca el PIN, las contrasenas ni las claves).
#
#   sudo sh raspberrypi/comprobar.sh      (con sudo, porque la configuracion solo la lee root)

# ---- salida
N_OK=0; N_AV=0; N_MAL=0
ok()    { N_OK=$((N_OK+1));   printf '  [ OK ]    %s\n' "$*"; }
aviso() { N_AV=$((N_AV+1));   printf '  [AVISO]   %s\n' "$*"; }
mal()   { N_MAL=$((N_MAL+1)); printf '  [FALTA]   %s\n' "$*"; }
dato()  { printf '            %s\n' "$*"; }
titulo(){ printf '\n== %s\n' "$*"; }
tiene() { command -v "$1" >/dev/null 2>&1; }
paquete() {  # paquete de Debian instalado: nombre [opcional]
  if dpkg-query -W -f='${Status}' "$1" 2>/dev/null | grep -q "install ok installed"; then
    ok "$1 $(dpkg-query -W -f='${Version}' "$1" 2>/dev/null)"
  elif [ -n "$2" ]; then aviso "$1 no está instalado ($2)"
  else mal "$1 no está instalado: sudo apt install $1"; fi
}
servicio() { # servicio de systemd: nombre [opcional]
  a=$(systemctl is-active "$1" 2>/dev/null); e=$(systemctl is-enabled "$1" 2>/dev/null)
  if [ "$a" = active ]; then ok "$1: en marcha (arranque: ${e:-?})"
  elif [ -n "$2" ]; then aviso "$1: ${a:-no existe} ($2)"
  else mal "$1: ${a:-no existe} (arranque: ${e:-?})  ->  journalctl -u $1 -n 20 --no-pager"; fi
}
escucha() { # ¿hay alguien escuchando en ese puerto TCP?
  if tiene ss; then ss -ltn 2>/dev/null | awk '{print $4}' | grep -q ":$1\$"; else return 2; fi
}
usb() { # equipo USB por fabricante:producto
  tiene lsusb && lsusb 2>/dev/null | grep -qi "$1"
}
resumen() {
  printf '\n== Resumen: %s bien, %s avisos, %s faltan\n' "$N_OK" "$N_AV" "$N_MAL"
  [ "$N_MAL" -eq 0 ] && echo "   Nada que falte." || echo "   Lo marcado [FALTA] hay que arreglarlo; cada línea dice cómo."
  echo "   Este informe no contiene contraseñas ni claves: se puede pegar tal cual."
}
titulo "Equipo"
[ -r /proc/device-tree/model ] && dato "$(tr -d '\0' < /proc/device-tree/model)"
[ -r /etc/os-release ] && dato "$(. /etc/os-release; echo "$PRETTY_NAME") · $(uname -m) · núcleo $(uname -r)"
dato "Usuario: $(id -un)$( [ "$(id -u)" = 0 ] && echo '  (root)')"
dato "Hora: $(date -u '+%Y-%m-%d %H:%M:%S UTC')$( tiene timedatectl && [ "$(timedatectl show -p NTPSynchronized --value 2>/dev/null)" = yes ] && echo ' · sincronizada' )"
dato "Disco libre en /opt: $(df -h /opt 2>/dev/null | awk 'NR==2{print $4}') · memoria libre: $(free -h 2>/dev/null | awk '/^Mem/{print $7}')"

DEST=/opt/aprs-lora-plus-rotor
CONF=/etc/aprs-lora-plus-rotor/config.json
SVC=aprs-lora-plus-rotor
cfg() { # un dato de la configuracion por su ruta (net.webPort); vacio si no se puede leer
  python3 - "$CONF" "$1" 2>/dev/null <<'PY'
import json, sys
try:
    d = json.load(open(sys.argv[1]))
    for k in sys.argv[2].split('.'):
        d = d[k]
    print(str(d).lower() if isinstance(d, bool) else d)
except Exception:
    pass
PY
}

titulo "Rotor · paquetes"
paquete python3
paquete libhamlib-utils
paquete python3-dbus-next
paquete bluez
paquete ntpsec "la hora; NO_NTP=1 al instalar lo deja fuera"
paquete git
paquete gcc "solo para compilar los descodificadores de balizas"

titulo "Rotor · Hamlib"
for p in rotctld rigctld; do
  if tiene "$p"; then ok "$p: $(command -v "$p") · $("$p" --version 2>/dev/null | head -1)"
  else mal "$p no está: sudo apt install libhamlib-utils"; fi
done
N=$(ls /usr/local/bin/rotctld /usr/bin/rotctld 2>/dev/null | wc -l)
[ "$N" -gt 1 ] && aviso "hay dos Hamlib (en /usr/bin y en /usr/local/bin): se usa el primero de la lista de arriba"

titulo "Rotor · programa instalado ($DEST)"
if [ -f "$DEST/aprs_lora_plus_rotor/main.py" ]; then
  VINST=$(sed -n 's/^__version__ *= *"\([^"]*\)".*/\1/p' "$DEST/aprs_lora_plus_rotor/__init__.py" | head -1)
  ok "versión instalada: ${VINST:-?} ($(date -r "$DEST/aprs_lora_plus_rotor/main.py" '+%Y-%m-%d %H:%M'))"
  [ -f "$DEST/aprs_lora_plus_rotor/web_page.h" ] && ok "página de la WebUI instalada" || mal "falta la página de la WebUI: sudo raspberrypi/install.sh"
  if (cd "$DEST" && python3 -c "import aprs_lora_plus_rotor.main" 2>/dev/null); then ok "el programa carga con este Python ($(python3 -V 2>&1 | cut -d' ' -f2))"
  else mal "el programa no carga: cd $DEST && python3 -c 'import aprs_lora_plus_rotor.main'"; fi
  python3 -c "import dbus_next" 2>/dev/null && ok "dbus_next para el Bluetooth" || aviso "sin dbus_next: no habrá Bluetooth (sudo apt install python3-dbus-next)"
else mal "no está instalado: sudo raspberrypi/install.sh"; fi

titulo "Rotor · descodificadores de balizas (para un receptor por SDRconnect)"
F=""
for p in ft8dec wsprdec fst4wdec; do [ -x "$DEST/decoders/$p" ] || F="$F $p"; done
[ -z "$F" ] && ok "ft8dec, wsprdec y fst4wdec compilados" || aviso "faltan:$F (solo los usa la tarjeta Balizas; ver /tmp/aprs-rotor-decoders.log y repetir install.sh con red)"

titulo "Rotor · carpeta del código"
REPO=$(sed -n 's/^cd "\(.*\)"$/\1/p' "$DEST/update.sh" 2>/dev/null | head -1)
[ -n "$REPO" ] || REPO=$(cd "$(dirname "$0")/.." 2>/dev/null && pwd)
if [ -d "$REPO/.git" ]; then
  ok "$REPO (dueño: $(stat -c %U "$REPO"))"
  [ "$REPO" = /opt/APRS-LoRa-Plus-Rotor ] || aviso "no está en /opt/APRS-LoRa-Plus-Rotor (docs/RASPBERRY_PI.md, Instalación)"
  VCOD=$(sed -n 's/^__version__ *= *"\([^"]*\)".*/\1/p' "$REPO/raspberrypi/aprs_lora_plus_rotor/__init__.py" | head -1)
  dato "versión del código: ${VCOD:-?} · rama $(git -C "$REPO" rev-parse --abbrev-ref HEAD 2>/dev/null) · $(git -C "$REPO" log -1 --format='%h %cd' --date=short 2>/dev/null)"
  if [ -f "$DEST/aprs_lora_plus_rotor/main.py" ]; then
    if diff -rq -x __pycache__ -x web_page.h "$REPO/raspberrypi/aprs_lora_plus_rotor" "$DEST/aprs_lora_plus_rotor" >/dev/null 2>&1 \
       && cmp -s "$REPO/firmware/src/web_page.h" "$DEST/aprs_lora_plus_rotor/web_page.h"; then ok "lo instalado es lo mismo que el código"
    else aviso "lo instalado no es lo mismo que el código: sudo raspberrypi/install.sh"; fi
  fi
  [ -x "$DEST/update.sh" ] && ok "botón «Actualizar software» de la WebUI: preparado" || aviso "botón «Actualizar software» sin preparar: sudo raspberrypi/install.sh"
  OPC=$(sed -n 's/.*install\.sh"\(.*\)$/\1/p' "$DEST/update.sh" 2>/dev/null | tail -1); dato "opciones con que se instaló:${OPC:- (ninguna)}"
else mal "no encuentro la carpeta del código (debería ser /opt/APRS-LoRa-Plus-Rotor)"; fi

titulo "Rotor · configuración ($CONF)"
if [ ! -f "$CONF" ]; then mal "no existe: sudo raspberrypi/install.sh la crea"
elif [ ! -r "$CONF" ]; then aviso "no la puedo leer con este usuario: repita con sudo"
elif ! python3 -c "import json,sys; json.load(open(sys.argv[1]))" "$CONF" 2>/dev/null; then mal "no es un JSON válido: el servicio no arrancará"
else
  ok "se lee y es un JSON válido (permisos $(stat -c %a "$CONF"))"
  [ "$(stat -c %a "$CONF")" = 600 ] || aviso "debería tener permisos 600 (guarda el PIN): sudo chmod 600 $CONF"
  PUERTO=$(cfg net.webPort)
  dato "rotor: driver $(cfg driver) · modelo de Hamlib $(cfg hamlib.model) · puerto $(cfg hamlib.device)"
  [ "$(cfg hamlib.model)" = 1 ] && [ "$(cfg driver)" != stepper ] && aviso "el modelo de Hamlib es el 1 (Dummy, de pruebas): no mueve ningún rotor"
  dato "radio (CAT): $(cfg cat.type)$( [ "$(cfg cat.type)" = hamlib ] && echo " · modelo $(cfg cat.model)" )"
  [ "$(cfg cat.type)" = hamlib ] && [ "$(cfg cat.model)" = 1 ] && aviso "la radio es el modelo 1 de Hamlib (Dummy, de pruebas)"
  dato "red: WebUI $(cfg net.web) en el $PUERTO · rotctld en el $(cfg net.rotctldPort) · API en el $(cfg net.apiPort)"
  dato "Bluetooth: BLE $(cfg bt.ble) · SPP $(cfg bt.spp) · GPS: $(cfg gps.on)"
fi
PUERTO=${PUERTO:-8080}

titulo "Rotor · servicio"
servicio "$SVC"
U=$(systemctl show -p User --value "$SVC" 2>/dev/null); dato "corre como: ${U:-root}"
W=$(systemctl show -p WatchdogUSec --value "$SVC" 2>/dev/null)
case "$W" in ""|0|infinity) aviso "sin watchdog de systemd: reinstala con install.sh para que reinicie solo si se cuelga" ;; *) ok "watchdog de systemd: $W" ;; esac
[ -f /etc/systemd/system/$SVC.service.d/hardening.conf ] || [ -f /lib/systemd/system/$SVC.service.d/hardening.conf ] \
  && ok "limitaciones de seguridad puestas (hardening.conf)" || dato "sin limitaciones de seguridad (hardening.conf; NO_HARDEN=1 o instalación antigua)"
R=$(systemctl show -p NRestarts --value "$SVC" 2>/dev/null); [ "${R:-0}" -gt 0 ] 2>/dev/null && aviso "se ha reiniciado solo $R veces desde que arrancó: journalctl -u $SVC -b --no-pager | grep -i -B5 traceback"
for p in rotctld rigctld; do pgrep -x "$p" >/dev/null 2>&1 && dato "$p en marcha: $(pgrep -a -x "$p" | head -1 | cut -d' ' -f2- | cut -c1-90)"; done
systemctl is-active gpsd >/dev/null 2>&1 && ok "gpsd en marcha" || dato "gpsd: parado o sin instalar (solo hace falta con GPS)"

titulo "Rotor · WebUI (puerto $PUERTO)"
escucha "$PUERTO"; r=$?
[ $r -eq 0 ] && ok "hay un programa escuchando en el $PUERTO" || { [ $r -eq 1 ] && mal "nadie escucha en el $PUERTO"; }
if tiene curl; then
  H=$(curl -s -m 5 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$PUERTO/" 2>/dev/null)
  case "$H" in 401) ok "responde y pide usuario y contraseña (lo normal)";; 200) ok "responde";; *) mal "no responde como la WebUI del rotor (código ${H:-ninguno})";; esac
fi
IP=$(hostname -I 2>/dev/null | awk '{print $1}'); [ -n "$IP" ] && dato "Dirección: http://$IP:$PUERTO/   (usuario admin)"
for q in 8080 8081 8082 8083; do [ "$q" != "$PUERTO" ] && escucha "$q" && dato "en el $q hay otro programa"; done

titulo "Rotor · Bluetooth"
if tiene bluetoothctl; then
  B=$(bluetoothctl show 2>/dev/null)
  if [ -z "$B" ]; then aviso "no hay adaptador Bluetooth (o bluetoothd está parado)"
  else
    echo "$B" | grep -q "Powered: yes" && ok "adaptador encendido · nombre: $(echo "$B" | sed -n 's/^[[:space:]]*Alias: //p')" || aviso "adaptador apagado: rfkill unblock bluetooth; bluetoothctl power on"
    echo "$B" | grep -q "ActiveInstances: 0x00" && aviso "no hay ningún anuncio BLE activo: la app no verá la caja" || ok "hay un anuncio BLE activo"
  fi
else aviso "sin bluetoothctl"; fi
E=$(journalctl -u "$SVC" -b --no-pager 2>/dev/null | grep -c "LEAdvertisement1")
[ "${E:-0}" -gt 0 ] && aviso "en este arranque salió $E veces el error del anuncio BLE (corregido tras la 5.5.5: actualice y reinicie el servicio)"

titulo "Rotor · hora"
if tiene timedatectl; then [ "$(timedatectl show -p NTPSynchronized --value 2>/dev/null)" = yes ] && ok "reloj sincronizado" || aviso "reloj sin sincronizar (FT8, FT4 y WSPR lo necesitan): ntpq -p"; fi
tiene ntpq && ntpq -pn 2>/dev/null | awk 'NR>2 && /^[*+o]/{print "            servidor en uso: " $1 " · desfase " $9 " ms"}' | head -3

titulo "Rotor · últimos avisos del registro (este arranque)"
journalctl -u "$SVC" -b --no-pager -o cat 2>/dev/null | grep -E "^(ERROR|WARNING|Traceback)|Error:" | tail -8 | sed 's/^/            /' | cut -c1-200
resumen
