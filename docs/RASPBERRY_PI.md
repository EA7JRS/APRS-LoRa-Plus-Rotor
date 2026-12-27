# Raspberry Pi (Zero 2 W, 3B / 3B+, 4, 5)

```
   rotor ── controlador (GS-232, SPID, EasyComm, K3NG, ARS, ERC…) ── USB / serie ──┐
                                                                                   │
   rotctld de Hamlib (127.0.0.1:4535, lo arranca y vigila el demonio) ◄────────────┘
        ▲
   demonio aprs-lora-plus-rotor (Python, asyncio)
        ├─ rotctld público ............ 4533  (tracker, GPredict, Look4Sat…)
        ├─ protocolo JSON ............. 4534  (app por WiFi)
        ├─ WebUI ...................... 8080
        ├─ BLE (BlueZ) ................ app Android
        ├─ SPP (Bluetooth clásico) .... tracker con GS-232B
        ├─ puertos serie .............. la Pi como controlador (USB gadget de la Zero 2 W)
        └─ APRS por TNC KISS .......... mensajes "P az el" desde LoRa / VHF
```

Vale cualquier rotor que Hamlib conozca: el demonio no habla con el rotor, lo hace el `rotctld` real.

Sin controlador: con `"driver": "stepper"` el demonio mueve él mismo dos motores paso a paso con el **Waveshare Stepper Motor HAT**, y con `gps.on` toma la posición de la estación del **Uputronics GPS/RTC HAT**. Instalación (`./install.sh --stepper --gps`), pines, mecánica, finales de carrera y el choque de los dos HAT en el GPIO18: [RASPBERRY_HATS.md](RASPBERRY_HATS.md). Allí también cómo emparejarla con una pantalla LCD-7 / LCD-7B (WiFi o cable, `--link-uart`) y con la app por Bluetooth.

## Modelos

Raspberry Pi OS Bookworm o posterior (32 o 64 bits). `install.sh` mira el modelo (`/proc/device-tree/model`, `aprs_lora_plus_rotor/board.py`) y pone lo que toca; el evento `info` lo da en `chip` (texto) y `family` (`pi3`, `pi4`, `pi5`, `zero2`).

| | Pi 3B / 3B+ | Pi 4B / 400 | Pi 5 | Zero 2 W |
|---|---|---|---|---|
| GPIO del conector (lgpio) | `pinctrl-bcm2835` | `pinctrl-bcm2711` | `pinctrl-rp1` (gpiochip0, o 4 con núcleos antiguos) | `pinctrl-bcm2835` |
| UART de los pines 8 / 10 (GPS) | mini UART, `/dev/serial0` (el PL011 es del Bluetooth) | mini UART, `/dev/serial0` | `/dev/ttyAMA0` (`dtparam=uart0=on`) | mini UART, `/dev/serial0` |
| Segundo UART en GPIO8 / 9 (`--link-uart`) | no: adaptador USB-serie | `uart4` | `uart3-pi5` | no: adaptador USB-serie |
| Reloj | RV-3028 del HAT | RV-3028 del HAT | el suyo se apaga (`dtparam=rtc=off`) y manda el RV-3028; `PI5_RTC=1` deja el suyo | RV-3028 del HAT |
| Pasos por segundo (dos motores juntos) | 10000 | 16000 | 20000 | 10000 |
| USB gadget (`--gadget`) | no | — | — | sí |
| Alimentación por el Stepper HAT (5 V, 3 A) | sí (pide 2,5 A) | sí (pide 3 A) | sí, con los USB en 600 mA (ver abajo) | sí |

Los pasos por segundo son un tope estimado (los pulsos los da Python con lgpio; sin medir en cada modelo): la configuración rechaza `stepper` si la suma de los dos motores (`dps` × pasos por grado) pasa del de esa Pi.

**Pi 5**: pide 5 V y 5 A. Alimentada por el Stepper HAT (su regulador da hasta 3 A) arranca con el aviso de fuente y deja los USB en 600 mA: basta para un adaptador USB-serie, no para discos o un RTL-SDR. Con el HAT alimentado, la Pi ya recibe sus 5 V por el conector: no le pongas también la USB-C (serían dos fuentes de 5 V unidas). Lo mismo en los demás modelos.

## Instalación

> **Con qué usuario.** Todo se hace con **tu usuario normal**, no como `root`: las órdenes que necesitan permisos de administrador llevan `sudo` delante y las demás no. No abras una sesión de root (`sudo su`): `git` protesta en una carpeta que no es suya y `~` pasa a ser `/root`.

| Paso | Quién |
|---|---|
| 1. Descargar el código | `sudo` solo para crear la carpeta; el `git clone`, tu usuario |
| 2. Instalar | `sudo` |
| Actualizar a mano | `git pull`, tu usuario; `install.sh`, `sudo` |

Hay dos carpetas en `/opt`, y no son la misma: **`/opt/APRS-LoRa-Plus-Rotor`** es el código (el clon de git; aquí se hace `git pull`) y **`/opt/aprs-lora-plus-rotor`**, en minúsculas, es el programa instalado, que crea y renueva `install.sh`. La configuración está aparte, en `/etc/aprs-lora-plus-rotor/config.json`, y ninguna instalación ni actualización la pisa.

**1. Descargar el código.** *(tu usuario; `sudo` solo para crear la carpeta)*

```sh
sudo mkdir -p /opt/APRS-LoRa-Plus-Rotor && sudo chown "$USER" /opt/APRS-LoRa-Plus-Rotor
git clone https://github.com/EA7JRS/APRS-LoRa-Plus-Rotor /opt/APRS-LoRa-Plus-Rotor
cd /opt/APRS-LoRa-Plus-Rotor
```

*Ha ido bien si* `ls` enseña `raspberrypi`, `firmware` y `docs`.

**2. Instalar.** *(con `sudo`)* Una sola orden, con las opciones de tu equipo (se pueden juntar; la lista completa está al principio de `raspberrypi/install.sh`):

```sh
sudo raspberrypi/install.sh                     # rotor de Hamlib por su controlador
sudo raspberrypi/install.sh --stepper --gps     # motores paso a paso (Waveshare Stepper Motor HAT) + Uputronics GPS/RTC HAT
sudo raspberrypi/install.sh --gadget            # Zero 2 W como GS-232B por USB para el PC
```

Qué hace, por este orden:

1. Mira el modelo de Raspberry y lo dice (`== Raspberry Pi 5 Model B Rev 1.1 (pi5)`).
2. Instala los paquetes: `libhamlib-utils`, `python3-dbus-next`, `bluez` y lo que pidan las opciones.
3. Pone la hora con **NTPsec** (`nts1.roa.es` con NTS, `hora.roa.es`, `minuto.roa.es` del Real Instituto y Observatorio de la Armada, `pool.ntp.org` y el GPS / PPS de gpsd si lo hay; `raspberrypi/ntpsec.conf`, el original queda en `/etc/ntpsec/ntp.conf.orig`). `NO_NTP=1 sudo raspberrypi/install.sh` no la toca.
4. Copia el programa a `/opt/aprs-lora-plus-rotor`.
5. Compila los descodificadores de balizas (FT8, FT4, WSPR, FST4W) para un receptor por SDRconnect. Necesita salida a GitHub y tarda un par de minutos la primera vez; si no puede, lo dice y sigue (`/tmp/aprs-rotor-decoders.log`). `NO_DECODERS=1` lo salta.
6. La primera vez crea `/etc/aprs-lora-plus-rotor/config.json`; si ya existe, la conserva.
7. Deja el ayudante de la tarjeta *Actualización* (`/opt/aprs-lora-plus-rotor/update.sh`), que recuerda la carpeta del código y las opciones usadas.
8. Arranca el servicio `aprs-lora-plus-rotor` y lo deja puesto para cada arranque.

*Ha ido bien si* al final sale `Active: active (running)` y la línea `Listo. WebUI: http://<IP>:<puerto>`. Con `--gps` o `--link-uart` hay que reiniciar la Raspberry después (`sudo reboot`).

**3. Abrir la WebUI:** la dirección de esa última línea, desde cualquier equipo de la red. Usuario `admin`; la contraseña es el PIN (`123456` de serie) mientras no pongas otra. El puerto de serie es el **8080**; si lo usa otro programa, cámbialo en la WebUI (Configuración, campo *Puerto WebUI*) o en `net.webPort` del fichero de configuración, y reinicia el servicio.

**Si algo no arranca:**

```sh
systemctl status aprs-lora-plus-rotor --no-pager | head -12
journalctl -u aprs-lora-plus-rotor -b --no-pager | tail -40
```

### Comprobar la instalación

Un guion repasa todo y dice qué está bien y qué falta: paquetes, Hamlib, el programa instalado y si coincide con el código, la configuración, el servicio, la WebUI y su puerto, el Bluetooth, la hora y los descodificadores de balizas. Solo lee, no cambia nada, y de la configuración enseña únicamente datos sin secreto (nunca el PIN ni las contraseñas), así que su salida se puede pegar tal cual para pedir ayuda.

```sh
cd /opt/APRS-LoRa-Plus-Rotor
sudo sh raspberrypi/comprobar.sh
```

Lleva `sudo` porque la configuración solo la puede leer root. Cada línea sale como `[ OK ]`, `[AVISO]` (no impide funcionar, o es opcional) o `[FALTA]` (hay que arreglarlo; la propia línea dice cómo), y al final hay un resumen.

### Actualizar

Hay dos formas, y hacen lo mismo:

- **Desde la WebUI:** Acerca de > tarjeta **Actualización** > *Actualizar ahora*. Hace `git pull` en la carpeta del código y vuelve a lanzar `install.sh` con las opciones que usaste al instalar. Conserva la configuración y reinicia el servicio.
  - *Buscar actualización* mira en GitHub si hay versión nueva y no cambia nada.
  - *Avisar cuando haya una versión nueva* (encendido de serie): el equipo mira a los 2 minutos de arrancar y cada 6 horas, y lo dice en el panel.
  - *Modo*: **Manual** (de serie) o **Automática**, que instala sola dentro de la franja horaria elegida (de serie de 03:00 a 05:00, hora local), con el reloj en hora, el rotor quieto y el código sin tocar a mano.
  - Tras actualizar a esta versión desde una anterior, lanza una vez a mano `sudo raspberrypi/install.sh`: instala el ayudante nuevo, que hace el `git pull` con el usuario dueño de la carpeta del código.
- **A mano**, con tu usuario:

```sh
cd /opt/APRS-LoRa-Plus-Rotor
git pull
sudo raspberrypi/install.sh        # con las mismas opciones que al instalar (--stepper --gps…)
```

`git pull` debe listar los archivos que cambian o decir «Ya está actualizado». Después recarga la WebUI con Ctrl+F5: la versión se lee en Acerca de.

| Lo que sale | Por qué | Qué hacer |
|---|---|---|
| `fatal: no es un repositorio git` | Estás en `/opt/aprs-lora-plus-rotor` (el programa instalado), no en el código | `cd /opt/APRS-LoRa-Plus-Rotor` |
| `fatal: detected dubious ownership` («posesión dudosa detectada») | La carpeta es de otro usuario (por ejemplo, se clonó con `sudo`) | `sudo chown -R "$USER" /opt/APRS-LoRa-Plus-Rotor`, o usa `sudo git pull` |
| Al instalar sale «AVISO: estas en una sesion de root» | Se lanzó `install.sh` desde una sesión de root (`su -`, `sudo -i`), no con tu usuario y `sudo` | Funciona, pero la carpeta del código puede quedar a nombre de `root` y la actualización fallará. Sal de root (`exit`), `sudo chown -R $USER /opt/APRS-LoRa-Plus-Rotor` y repite `sudo raspberrypi/install.sh` |
| `git pull` dice que hay cambios locales | Se tocó algún archivo del código | `git status` los enseña; `git stash` los aparta |
| La WebUI no abre | El puerto no es el que crees | La última línea de `install.sh` dice cuál es; o `sudo ss -ltnp \| grep python3` |
| Un modo de Balizas sale «sin instalar» | No se pudieron compilar los descodificadores | Mira `/tmp/aprs-rotor-decoders.log` y repite `install.sh` con red |

**Si el código está en tu carpeta personal** (instalaciones anteriores, `~/APRS-LoRa-Plus-Rotor`), llévalo a `/opt` y reinstala para que el botón de la WebUI anote la carpeta nueva:

```sh
sudo mv ~/APRS-LoRa-Plus-Rotor /opt/APRS-LoRa-Plus-Rotor
cd /opt/APRS-LoRa-Plus-Rotor && sudo raspberrypi/install.sh
```

### Hamlib más reciente (opcional)

`install.sh` pone el Hamlib de Debian (`libhamlib-utils`), que basta para casi todo. Si tu rotor o tu emisora necesitan un modelo o una corrección que solo está en una versión posterior, se compila el de GitHub y se instala en `/usr/local`, sin quitar el de Debian. Con tu usuario normal:

```sh
sudo apt install git build-essential autoconf automake libtool pkg-config libusb-1.0-0-dev libreadline-dev
sudo mkdir -p /opt/hamlib-src && sudo chown "$USER" /opt/hamlib-src
git clone https://github.com/Hamlib/Hamlib.git /opt/hamlib-src
cd /opt/hamlib-src
git tag | sort -V | tail -3        # opcional: git checkout <la etiqueta más alta> para la última publicada; sin esto, la de desarrollo
./bootstrap && ./configure --prefix=/usr/local
make -j4                           # en una Pi Zero 2 W, make -j2 (tarda bastante)
sudo make install && sudo ldconfig
which rotctld rigctld; rotctld --version
sudo systemctl restart aprs-lora-plus-rotor
```

`which` debe dar `/usr/local/bin/…`: el servicio busca `rotctld` y `rigctld` por ese orden de carpetas y pasa a usar los nuevos al reiniciar. Para fijar uno concreto, pon su ruta en `hamlib.rotctld` o en `cat.rigctld` de la configuración. Comprueba después que el rotor responde y que el modelo sigue siendo el mismo número (`rotctl -l`, `rigctl -l`).

- **Actualizarlo:** `cd /opt/hamlib-src && git pull && make -j4 && sudo make install && sudo ldconfig` y reiniciar el servicio.
- **Volver al de Debian:** `cd /opt/hamlib-src && sudo make uninstall && sudo ldconfig` y reiniciar el servicio.
- Los programas de los repositorios compilados contra el Hamlib de Debian (WSJT-X, fldigi, JS8Call…) siguen con su biblioteca; no se rompen.

### Desinstalar

```sh
sudo systemctl disable --now aprs-lora-plus-rotor
sudo rm /etc/systemd/system/aprs-lora-plus-rotor.service && sudo systemctl daemon-reload
```

El programa (`/opt/aprs-lora-plus-rotor`), el código (`/opt/APRS-LoRa-Plus-Rotor`) y la configuración (`/etc/aprs-lora-plus-rotor`) no se borran: quítalos a mano si ya no los quieres.

## Primer ajuste

Elige el modelo de tu controlador (`rotctl -l | less`) y edítalo en la WebUI (`http://IP:8080`, usuario `admin`, contraseña = PIN) o en el fichero:

```json
"hamlib": { "model": 603, "device": "/dev/ttyUSB0", "speed": 9600 }
```

Modelos frecuentes: 601 GS-232A, 603 GS-232B, 202 EasyComm II, 901 SPID Rot2Prog, 903 SPID MD-01/02, 1 Dummy (pruebas sin rotor). Opciones propias del modelo con `"conf": "clave=valor,..."` (se pasan con `-C`). Los límites salen del `\dump_state` del rotctld; se pueden forzar con `minAz`, `maxAz`, `minEl`, `maxEl`, `hasEl`.

Para un nombre de puerto fijo usa `/dev/serial/by-id/...`.

## Configuración

| Clave | Por defecto | |
|---|---|---|
| `name` | `APRS-Rotor` | nombre Bluetooth y de la WebUI |
| `pin` | `123456` | PIN de control (app, WebUI) |
| `hamlib.*` | Dummy | modelo, puerto, velocidad, `conf`, `port` interno (4535), `pollMs` |
| `park.az` / `park.el` | 0 / 0 | posición de reposo |
| `net.*` | 4533 / 4534 / 8080 | rotctld público, JSON, WebUI (`web`, `webUser`, `webPass`; vacía = PIN) |
| `bt.ble` / `bt.spp` | sí / no | BLE para la app; SPP para el tracker (`sppProto` 1 = GS-232B) |
| `serialPorts` | `[]` | `[{"device":"/dev/ttyGS0","baud":9600,"proto":1}]`: la Pi se hace pasar por un controlador (0 GS-232A, 1 GS-232B, 2 EasyComm II, 3 Rot2Prog, 4 rotctld) |
| `cat.*` | apagado | emisora o receptor: `type` `hamlib` (rigctld real de Hamlib en 127.0.0.1:`internalPort` 4536; `model` de `rigctl -l`, `device`, `speed`, `civ`, `conf`), `rigctl` (`host`, `port`: SDR++, gqrx) o `sdrconnect` (`host`, `port` 5454: SDRplay RSPdx-R2) — en Linux sin pantalla la API es `SDRconnect_headless --websocket_port=5454`, no `SDRconnect --server` (puerto 50000): [CAT.md](CAT.md#sdrconnect-en-linux-sin-pantalla-dos-programas-y-dos-puertos); `ptt`, `pttMaxS`, `trackStep`, servidor rigctld público `server` / `serverPort` (4532). Ver [CAT.md](CAT.md) |
| `aprs.*` | apagado | `kiss` = `tcp:IP:8001` (tracker / iGate APRS LoRa+ en KISS, Direwolf) o `serial:/dev/ttyACM0:115200`; `call`, `allow`, `totp`, `reply`, `beaconMin`, `lat`, `lon`, `comment` |

Al guardar desde la WebUI o la app el demonio se reinicia (systemd lo levanta con la configuración nueva).

## Bluetooth

- **BLE**: el demonio registra en BlueZ el servicio GATT del rotor y un anuncio con su nombre. El emparejamiento es «Just Works» (agente sin E/S); el control lo protege el PIN de la orden `auth`.
- **SPP**: perfil Serial Port en el canal 1; el adaptador queda visible con el nombre del rotor para que el tracker lo encuentre.

Comprueba con `bluetoothctl show` que el adaptador está encendido. En la Zero 2 W BLE y WiFi comparten antena: si el enlace va justo, acerca el móvil.

## Registro

```sh
journalctl -u aprs-lora-plus-rotor -f
```

## Si algo falla: se recupera solo

- **Una parte del programa falla** (seguimiento del cielo, emisora, TLE, GPS, red local, puertos serie, APRS…): se vuelve a lanzar sola a los 2 s, y si sigue fallando espera cada vez más, hasta 60 s entre intentos. El error sale en el registro con su traza y en la WebUI, en *Información*, como «⚠ Tarea …» con cuántas veces ha fallado.
- **El programa entero se cuelga** (no responde, pero no se cae): el servicio es `Type=notify` con `WatchdogSec=30`. El programa avisa a systemd cada 15 s; si deja de hacerlo, o si se para el hilo de los motores paso a paso, systemd lo reinicia. Se ve con `systemctl show -p WatchdogUSec,NRestarts aprs-lora-plus-rotor`.
- **Corte de luz**: la configuración y la posición contada de los motores se escriben enteras y forzadas a la tarjeta (`fsync`), así que no quedan vacías ni a medias. La configuración guarda además la versión anterior en `/etc/aprs-lora-plus-rotor/config.json.bak` y se usa si la principal no se puede leer (sale un aviso en el registro). La posición de los motores no tiene copia a propósito: una posición vieja sería peor que «sin fijar» (`NOPOS`), que obliga a fijarla.

## Seguridad del servicio

El servicio corre como root, porque el Bluetooth (D-Bus de BlueZ), el GPIO de los motores, los puertos serie, el I2C y el CAN lo piden, pero encerrado por systemd con `/etc/systemd/system/aprs-lora-plus-rotor.service.d/hardening.conf` (lo pone `install.sh`; en el paquete .deb va en `/lib/systemd/system/aprs-lora-plus-rotor.service.d/`):

- solo puede escribir en su configuración (`/etc/aprs-lora-plus-rotor`), en `/var/lib/aprs-lora-plus-rotor`, en `/opt` y en `/tmp`; `/usr`, `/boot` y el resto de `/etc` quedan de solo lectura;
- no puede ganar privilegios (`NoNewPrivileges`), cargar módulos del núcleo, cambiar sus ajustes (`/proc/sys`, `/sys`) ni el nombre del equipo, crear espacios de nombres, usar tiempo real ni crear archivos con setuid.

No se cierran `/tmp` (Navtex y Wefax dejan ahí la nota de que tienen el SDRplay), `/home` (instalaciones antiguas con el código ahí) ni `/dev`.

Si algo deja de funcionar con esto, quítalo como root (o con `sudo`) y cuéntalo para ajustarlo:

```sh
sudo rm /etc/systemd/system/aprs-lora-plus-rotor.service.d/hardening.conf
sudo systemctl daemon-reload && sudo systemctl restart aprs-lora-plus-rotor
```

Para que las actualizaciones no lo vuelvan a poner, instala con `NO_HARDEN=1` (como tu usuario normal, con `sudo`): `NO_HARDEN=1 sudo sh raspberrypi/install.sh`. `comprobar.sh` dice si está puesto y si hay watchdog.

## Probar sin Raspberry

```sh
cd raspberrypi
python3 -m unittest discover -s tests -v
python3 -m aprs_lora_plus_rotor.main -c /tmp/rotor.json -v      # con "model": 1 (Dummy) y rotctld instalado
```
