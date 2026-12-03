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

```sh
git clone https://github.com/EA7JRS/APRS-LoRa-Plus-Rotor
cd APRS-LoRa-Plus-Rotor/raspberrypi
sudo ./install.sh              # Zero 2 W como GS-232B por USB para el PC: sudo ./install.sh --gadget
```

Instala `libhamlib-utils`, `python3-dbus-next`, `bluez` y **NTPsec** (hora: `nts1.roa.es` con NTS, `hora.roa.es`, `minuto.roa.es` del Real Instituto y Observatorio de la Armada, `pool.ntp.org` y el GPS / PPS de gpsd si lo hay; `raspberrypi/ntpsec.conf`, el original queda en `/etc/ntpsec/ntp.conf.orig`; `NO_NTP=1 sudo ./install.sh` no lo toca), copia el programa a `/opt/aprs-lora-plus-rotor`, crea `/etc/aprs-lora-plus-rotor/config.json` y arranca el servicio `aprs-lora-plus-rotor`.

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

## Probar sin Raspberry

```sh
cd raspberrypi
python3 -m unittest discover -s tests -v
python3 -m aprs_lora_plus_rotor.main -c /tmp/rotor.json -v      # con "model": 1 (Dummy) y rotctld instalado
```
