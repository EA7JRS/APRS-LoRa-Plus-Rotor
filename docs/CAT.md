# CAT: emisoras y receptores SDR

Además del rotor, la caja maneja una emisora o un receptor SDR: frecuencia, modo, VFO A/B, *split*, tono CTCSS, S-meter, PTT y seguimiento con Doppler de satélites (con modo, split y tono del satélite). Se controla desde la pantalla táctil (placas Waveshare), la WebUI, la app Android (pestaña *Rotor > Radio (CAT)*) y cualquier programa con Hamlib por el **rigctld** de la caja (puerto 4532: GPredict, WSJT-X, Look4Sat, SatPC32 con un puente...).

## Protocolos

| `cat.proto` | Equipos | Enlace |
|---|---|---|
| 0 | — (apagado) | |
| 1 Icom CI-V | IC-705, IC-7100, IC-7300, IC-7610, IC-9100, IC-910, IC-9700, IC-821... | UART (`civ` = dirección: A2 IC-9700, 94 IC-7300, A4 IC-705, 98 IC-7610, 7C IC-9100, 60 IC-910) |
| 2 Yaesu (texto) | FT-991/A, FT-710, FTDX10, FTDX101, FT-891, FT-DX3000... | UART |
| 3 Yaesu (5 bytes) | FT-817/818, FT-857, FT-897 | UART (4800 / 9600 / 38400) |
| 4 Kenwood / Elecraft | TS-2000, TS-480, TS-590, TS-890, K3, K4, KX2, KX3; QRP Labs QMX/QDX | UART |
| 5 SDRconnect | SDRplay **RSPdx-R2**, RSPdx, RSP1B, RSP2, RSPduo con SDRconnect (Windows, macOS, Linux, Raspberry Pi 4/5 sin pantalla) | WiFi, WebSocket, puerto 5454 |
| 6 rigctl | SDR++, gqrx, un `rigctld` de Hamlib de la red, otra caja | WiFi, TCP (4532 SDR++, 7356 gqrx) |

En la **Raspberry Pi** la sección `cat` es distinta (ver abajo): `hamlib` arranca el `rigctld` real de Hamlib con cualquiera de sus 300+ emisoras.

### SDRplay RSPdx-R2

El RSPdx-R2 no tiene puerto CAT: lo maneja el programa que lo usa. **SDRconnect** trae una API WebSocket (puerto 5454; con pantalla se activa en sus ajustes, y sin pantalla es el programa `SDRconnect_headless`: véase [más abajo](#sdrconnect-en-linux-sin-pantalla-dos-programas-y-dos-puertos)) y la caja la usa: frecuencia del VFO (si se sale de la banda que se ve, mueve también el centro), demodulador (NFM, WFM, AM, SAM, USB, LSB, CW), nivel de señal (S-meter aproximado: dBm + 73 = S9). Es receptor: no hay PTT ni frecuencia de subida. SDRconnect puede ir sin pantalla en una Raspberry Pi 4/5 y la misma Pi llevar el demonio del rotor (`cat.type: "sdrconnect"`, `host: "127.0.0.1"`). Con **SDR++** o **gqrx** se usa el protocolo 6 (rigctl). SDRuno no sirve: su CAT es un puerto COM virtual del PC.

### SDRconnect en Linux sin pantalla: dos programas y dos puertos

En Linux, SDRconnect instala dos programas distintos, y solo uno sirve para el CAT:

| Programa | Puerto | Qué es | ¿Sirve para el CAT? |
|---|---|---|---|
| `SDRconnect --server` | 50000 | Modo servidor: para que **otro SDRconnect** se conecte a distancia. Protocolo propio | **No** |
| `SDRconnect_headless --websocket_port=5454` | 5454 | La **API WebSocket**, sin pantalla | **Sí** |
| `SDRconnect` (con pantalla) | 5454 | La API se activa en *Preferences > WebSocket Server* | Sí |

Las opciones de `SDRconnect_headless` (las da `--help`): `--websocket_port=<puerto>`, `--websocket_user=<usuario> --websocket_pass=<clave>`, `--websocket_pfxfile` / `--websocket_pfxpassword` (certificado) y `--websocket_configfile`. El rotor no manda usuario ni clave y no usa certificado: no los ponga.

```bash
cd /opt/sdrconnect && ./SDRconnect_headless --websocket_port=5454
ss -ltnp | grep 5454        # en otra terminal: debe salir SDRconnect_headless
```

Al arrancar dice `Websocket port set 5454` y `Websocket Server listening on 0.0.0.0`: escucha en todas las direcciones del equipo y sin contraseña. Si el rotor va en el mismo equipo (`host` `127.0.0.1`), **no abra el 5454 en el cortafuegos**.

En el rotor: CAT de tipo SDRconnect, equipo `127.0.0.1` (o la dirección del equipo de SDRconnect) y puerto `5454` (o `0`, que es el de serie).

**Si sale `catset: rejected`** con un SDRplay, el rotor no tiene enlace con la API. Las tres causas vistas:

| Qué pasa | Cómo se ve | Arreglo |
|---|---|---|
| El CAT apunta al 50000 (modo servidor) | En el registro de SDRconnect, un cliente de la dirección del rotor entra y sale cada pocos segundos (`Client connected` / `Client disconnected`) | Puerto 5454 y `SDRconnect_headless` |
| Solo está el modo servidor | `ss -ltnp \| grep -i sdrconnect` enseña el 50000 y no el 5454 | Arrancar `SDRconnect_headless` |
| SDRconnect está parado | `ss` no enseña ninguno de los dos | Otro programa tiene el SDRplay: véase abajo |

**Un SDRplay, un programa.** El receptor solo lo puede abrir un programa a la vez: `SDRconnect --server`, `SDRconnect_headless`, SDR++ y los receptores de [Navtex](https://github.com/EA7JRS/Navtex) y [Wefax](https://github.com/EA7JRS/Wefax) (que usan la API de SDRplay directamente) se lo quitan unos a otros. El instalador de Navtex deja su receptor 1 incompatible con los servicios `sdrconnect` y `sdrpp-server`: arrancar uno para el otro. Para tener a la vez el CAT del rotor y NAVTEX o radiofacsímil hace falta un segundo receptor (RTL-SDR, HackRF o KiwiSDR) para estos. Cuando ocurre, cada programa dice quién puede tenerlo: la tarjeta Radio del rotor pone «receptor parado: puede tenerlo Navtex» (Navtex 1.11.0 y Wefax 0.8.0 dejan una nota en `/tmp/aprs-lora-plus-sdr` mientras tienen un receptor), y Navtex y Wefax nombran a SDRconnect. Es un aviso, no un bloqueo.

Como servicio (ajuste el usuario). No lleva `enable` a propósito: así no arranca solo y no le quita el SDRplay a otro programa sin que usted lo decida (`sudo systemctl start sdrconnect-api`):

```ini
# /etc/systemd/system/sdrconnect-api.service
[Unit]
Description=SDRconnect headless (API WebSocket para el CAT)
After=network.target sdrplay.service
Wants=sdrplay.service
# el mismo SDRplay: uno para a los otros
Conflicts=sdrconnect.service sdrpp-server.service navtex-receiver@1.service

[Service]
User=ea7jrs
Environment=HOME=/home/ea7jrs
WorkingDirectory=/opt/sdrconnect
ExecStart=/opt/sdrconnect/SDRconnect_headless --websocket_port=5454
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
```

**El receptor arranca parado.** `SDRconnect_headless` elige el receptor (la API contesta `active_device` «RSPdxR2 (serie)») pero no lo pone en marcha (`started` «false»): sin pantalla nadie pulsa «Play». Desde la versión siguiente a la 5.5.3, el demonio de la Raspberry / Linux lo arranca él: al conectar pregunta `started` y, si está parado, manda `device_stream_enable` una vez. Se apaga con `cat.start: false` (por ejemplo, con SDRconnect con pantalla, si no quiere que el rotor lo ponga en marcha). Las placas ESP32 no lo hacen todavía.

**Antena, ganancia y Bias-T.** Con el receptor en marcha, la WebUI (Radio / CAT) enseña:

- **Antena**: un botón por cada toma que dice SDRconnect (`valid_antennas`; el RSPdx-R2 tiene tres). Los nombres son los suyos. `cat.antenna` deja una puesta al arrancar (el nombre exacto que sale en el botón).
- **Ganancia RF (paso)**: `lna_state`, entre los límites que da el receptor. En SDRplay un paso mayor es **menos** ganancia.
- **Perfil**: la API de SDRconnect (1.0.4) **no tiene propiedad para el Bias-T**, ni para los filtros de rechazo ni el HDR. La única vía es un *perfil de equipo*: se crea en SDRconnect con pantalla, con el Bias-T como se quiera, y aquí se aplica por su nombre (`apply_device_profile`); `cat.profile` lo aplica al arrancar. En el RSPdx-R2 el Bias-T solo existe en la toma B. **No alimente una antena o un previo que no lo admita.**

**Escuchar en el navegador** (Raspberry / Linux). En la página Radio (CAT), con un receptor por SDRconnect, el botón **Escuchar** trae el sonido del receptor a la página, con su volumen y un indicador de nivel. La caja solo se lo pide a SDRconnect mientras alguien escucha (`audio_stream_enable`), toma su canal izquierdo (48 kHz, 16 bits) y lo reparte sin tocarlo; como mucho cuatro oyentes a la vez, con un retardo de unas tres décimas de segundo. Son unos 770 kbit/s por oyente: pensado para la red local. El mismo sonido está en `GET /audio.pcm` (16 bits con signo, extremo menor primero, un canal, 48 kHz, sin cabecera), con la contraseña de la WebUI si la hay. Si SDRconnect no lo manda, la página lo dice («SDRconnect no manda el sonido»): cómo quiere el valor de esa orden no está en la documentación que se pudo leer, y la caja prueba tres formas antes de darlo por perdido. Con el AGC de SDRconnect apagado el sonido puede saturar. Con una emisora por Hamlib todavía no hay sonido (será por su tarjeta USB). **Probado con un SDRconnect de pega y Chrome; sin probar con SDRconnect de verdad.**

**Descodificador** (Raspberry / Linux). Debajo, en la misma página, la tarjeta *Descodificador* escribe en texto lo que se recibe en **CW**, **RTTY** (45 baudios, 170 Hz) y **BPSK31 / BPSK63**, sacado de ese mismo sonido. *Encender* lo pone en marcha (y pide el sonido aunque nadie escuche); si la emisora está en CW o RTTY elige ese modo, y si no, el del desplegable. La cascada enseña de 0 a 3 kHz: **toque la señal** para poner ahí el tono, o *Al pico* para ir a la más fuerte. En CW sigue la velocidad de quien transmite y la enseña; en PSK el control automático corrige unos 2 Hz, no más; en RTTY, *Invertir* cambia marca y espacio. El ruido solo no escribe letras en CW (hace falta que el tono pase unos 12 dB sobre el ruido del filtro). Solo recibe.

Gasta procesador mientras está encendido: en un PC de sobremesa, del 2 al 4 % de un núcleo en CW y PSK y un 8 % en RTTY; en una Raspberry Pi será varias veces más (**sin medir**), así que en una Pi Zero 2 W puede no dar abasto con RTTY. Orden `dec` de la API (`on`, `mode`, `hz`, `rev`, `clear`; `since` y `ws` para pedir solo el texto y las filas nuevas) y evento `dec`. Los módems son los de la app Android pasados a Python, con la tabla varicode, las tablas Baudot y la sincronía de símbolo de fldigi (GPL-3). **Probado con señales hechas para la prueba, con ruido, nunca emitidas; sin probar con señales del aire.**

**Balizas** (Raspberry / Linux). La tarjeta *Balizas*, debajo, lista lo que se oye en **FT8**, **FT4**, **WSPR** y **FST4W** (120 y 300 s): hora UTC, modo, señal en dB, desfase de tiempo, frecuencia, mensaje y, cuando el mensaje trae locator, la distancia y el rumbo desde la estación, con *Apuntar* para llevar ahí el rotor. Se elige el modo y se pulsa *Encender*; la caja graba cada ranura entera (15 s, 7,5 s, 2 min o 5 min) y la descodifica al acabar, así que lo oído sale unos segundos después del final de la ranura, y la primera, si se enciende a medias, no cuenta. Hace falta:

- el receptor en **USB** y el dial en la frecuencia de la banda (14,074 MHz en FT8 de 20 m, 14,0956 MHz en WSPR…); la frecuencia que se muestra es dial + tono, así que con el dial mal puesto sale mal. FST4W busca alrededor de 1500 Hz (± 100 Hz);
- la **hora** del equipo bien puesta (el instalador deja NTPsec): con más de un segundo de error se pierde casi todo, sobre todo en FT4;
- los **descodificadores**, que `install.sh` compila en el propio equipo (necesita `gcc`, `git` y salida a GitHub; `NO_DECODERS=1` lo salta). Si no se pudo, el modo sale como «sin instalar» y el motivo queda en `/tmp/aprs-rotor-decoders.log`. Con el paquete apt se compilan a mano: `sudo bash /opt/aprs-lora-plus-rotor/native/build.sh /opt/aprs-lora-plus-rotor/decoders`. Créditos en `raspberrypi/native/NOTICE.md` (ft8_lib de Kārlis Goba, MIT; wsprd de K1JT / K9AN vía Guenael, GPL-3; FST4W portado de WSJT-X, GPL-3).

Las **balizas de telegrafía** entran en la misma lista sin elegir nada: con el *Descodificador* encendido en CW, un indicativo que se identifica con «DE» dos veces en dos minutos (`VVV DE ED7YAA IM76HR`) se apunta una vez cada diez minutos, con su locator si lo da.

La lista guarda las últimas 200 y se pierde al reiniciar el servicio. No sube nada a PSK Reporter ni a WSPRnet. FT8 con este descodificador saca algo menos que WSJT-X (en torno al 80 % en sus grabaciones de prueba). Grabar gasta un 2 % de un núcleo de un PC; descodificar una ranura de FT8 es un momento, y una de FST4W-300 puede llevar varios segundos en una Raspberry (**sin medir**). Orden `bcn` de la API (`on`, `mode`: `ft8`, `ft4`, `wspr`, `fst4w120`, `fst4w300`; `clear`; `since` = último `id` visto). Probado con señales hechas por los generadores de prueba, nunca emitidas; **sin probar con señales del aire**.

**Sonido y filtros.** En *Mandos de la emisora* salen los que la API de SDRconnect deja tocar: silenciador (sí / no y umbral), reducción de ruido (sí / no y fuerza), AGC de audio (sí / no y umbral), filtros de audio, limitador, silencio, volumen, deénfasis de FM, estéreo en WFM y corte de graves del modo en uso; el ancho del filtro pasabanda está en *Memorias > Filtro*, y junto al estado del receptor, la relación señal / ruido que mide SDRconnect. **No están** el supresor de ruido impulsivo (NB) ni los filtros de rechazo (notch) manual y automático: la API 1.0.4 no tiene propiedades para ellos, y solo se manejan desde SDRconnect con pantalla (o guardados en un perfil). Las unidades de los dos umbrales no las da la especificación: se muestran y se mandan tal cual.

Las placas ESP32 y las pantallas táctiles no tienen estos mandos todavía. **Sin probar con un SDRconnect de verdad**: los nombres de las tomas y el efecto del perfil están por ver en el equipo; probado contra un servidor simulado.

**Ojo con Ctrl+C.** Lanzado a mano, `SDRconnect_headless` se cierra al pulsar Ctrl+C en su terminal, y el rotor se queda sin enlace (`SDRconnect: 0 bytes read…` en su registro). Para probar, use dos terminales; para dejarlo, el servicio de arriba.

Comprobado el 03-12-2026 en un Intel NUC con Debian 13 y un RSPdx-R2 (API 1.0.4): los dos programas, las opciones de `SDRconnect_headless`, que el modo servidor solo abre el 50000, que `--websocket_port=5454` abre la API, el servicio de arriba, y que el rotor enlaza con ella y se mantiene. **Sin confirmar todavía** en ese equipo que la orden `device_stream_enable` ponga el receptor en marcha (está escrita según la especificación de la API y probada contra un servidor simulado).

## Conexión (UART de las placas)

Pines por defecto (`cat.rx` / `cat.tx`):

| Placa | RX | TX | Notas |
|---|---|---|---|
| ESP32 (`esp32dev`) | 32 | 33 | UART1 |
| ESP32-S3 | 15 | 16 | UART1 |
| Waveshare ESP32-C5-Touch-LCD-3.5 | 12 | 11 | U0RXD / U0TXD: la misma UART que la pasarela serie (el C5 solo tiene dos); CAT **o** pasarela |
| Waveshare ESP32-S3-Touch-AMOLED-2.41 | 8 | 42 | UART1 |
| Pico 2 / Pico 2 W | — | — | se eligen; la UART libre que admita esos pines (UART0: RX GP1, 13, 17, 29; UART1: el resto) |

Niveles: las placas son de **3,3 V**. Nunca directamente a un RS-232 (±12 V).

- **Icom CI-V** (jack de 3,5 mm, una sola línea): interfaz CI-V a TTL (p. ej. diodo 1N4148 de TX a la línea con el cátodo hacia TX, RX directo a la línea, resistencia de 10 k a 3,3 V) o el CT-17. RX y TX en la misma línea: la caja ignora su propio eco. Baudios como *CI-V Baud Rate* de la emisora (19200 por defecto; no «Auto»). *CI-V Transceive* puede quedar en ON.
- **Yaesu / Kenwood con RS-232 (DB-9)**: convertidor MAX3232 (3,3 V). Con USB solamente (FT-991A, IC-7300, IC-9700, TS-590SG...) las placas no sirven de anfitrión USB: usar el puerto de datos / RS-232 si lo tiene, o la Raspberry Pi (USB y Hamlib).
- **FT-817/857/897**: conector ACC / CAT de 8 pines con cable TTL (CT-62 o equivalente a 3,3 V).
- **QMX / QDX / KX2 / KX3**: TTL directo si el equipo es de 3,3 V; si no, divisor en RX.

Masa común entre la caja y la emisora.

## Configuración

Placas (`/rotor_conf.json`, sección `cat`; ver [CONFIG.md](CONFIG.md)):

```json
"cat": {"proto": 1, "baud": 19200, "rx": 15, "tx": 16, "civ": 162, "model": "IC-9700", "pollMs": 120,
        "ptt": false, "pttMaxS": 180, "trackStep": 50, "rigctld": true, "rigctldPort": 4532, "host": "", "port": 0}
```

Raspberry Pi (`/etc/aprs-lora-plus-rotor/config.json`, sección `cat`; ver [RASPBERRY_PI.md](RASPBERRY_PI.md)):

```json
"cat": {"type": "hamlib", "name": "IC-9700", "model": 3081, "device": "/dev/ttyUSB1", "speed": 19200, "civ": "0xA2",
        "ptt": false, "pttMaxS": 180, "trackStep": 50, "server": true, "serverPort": 4532}
```

`type`: `none`, `hamlib` (`rigctl -l` da el número de modelo: 3081 IC-9700, 3073 IC-7300, 3085 IC-705, 1035 FT-991, 2014 TS-2000, 1022 FT-857...; comprobar con `rigctl -l | grep <equipo>`), `rigctl` (`host`, `port`) o `sdrconnect` (`host`, `port` 5454).

## S-meter

La caja lo da de 0 a 15 (`sm`: S0-S9 y S9+10 … +60; −1 sin dato). La pantalla, la WebUI y la app lo dibujan igual: la barra de la app Android (9 segmentos S y 6 sobre S9 con los colores IARU, los apagados al 15 %, marca entre S9 y +10, escala 1 3 5 7 9 / +20 +40 +60 y la lectura «S7» / «S9+20» del color del último segmento). En los receptores SDR es aproximado (dBm + 73 = S9).

## Seguridad del PTT

- Apagado por defecto: hay que poner `cat.ptt: true` para que la pantalla, la WebUI, la app o rigctld puedan transmitir (sin eso responden `ptt not allowed` / `RPRT -9`).
- En la pantalla, la WebUI y la app el PTT solo transmite **mientras se mantiene pulsado**.
- Se suelta solo pasados `pttMaxS` segundos (180 por defecto).
- Los receptores (SDRconnect, rigctl de un SDR) no tienen PTT.

## Doppler de satélites

La caja corrige la frecuencia con la velocidad radial: bajada `f·(1 − v/c)`, subida `f·(1 + v/c)`. La alimenta:

- la **app**: con el tracker en modo SAT, *Rotor > Radio (CAT) > Doppler del satélite* manda con cada evento `sat` del tracker la frecuencia nominal del transmisor elegido (y la subida, si se quiere) y la velocidad radial;
- cualquier cliente con la orden `cattrack` ([CONTROL_PROTOCOL.md](CONTROL_PROTOCOL.md));
- o **GPredict** directamente por el rigctld de la caja (*Radio Interface*: host de la caja, puerto 4532, tipo RX / TX / Duplex).

Sin datos nuevos en 15 s el seguimiento se para. Solo se resintoniza cuando el cambio supera `trackStep` Hz (50 por defecto), como mucho cada 0,5 s.

## Tono CTCSS (subida de satélites FM y repetidores)

`catset` con `tone` (Hz, 0 = apagado), el campo *Tono* de la WebUI, *CTCSS Hz* en la app o `C` + `U TONE 1` por rigctld. Al seguir un satélite con subida, la app pone el tono escrito en ella o, si está vacío, el que trae la descripción del transmisor («FM voice, 67 Hz CTCSS»).

| Emisora | Órdenes |
|---|---|
| Icom CI-V | `1B 00` (tono de repetidor, 3 bytes BCD) y `16 42 01` / `00` |
| Yaesu (texto) | `CN00nnn;` (tabla de 50 tonos) y `CT02;` (solo al emitir) / `CT00;` |
| Kenwood | `TNnn;` (tabla de 42: desde 01 en el TS-2000; desde 00 si `cat.model` contiene 480, 590, 890 o 990) y `TO1;` / `TO0;` |
| FT-817/857/897 | `0B` (tono) y `0A` con `4A` (codificador) / `8A` (apagado) |
| rigctl / Hamlib | `C décimas` y `U TONE 1` / `0` |
| SDRconnect | — (receptor) |

Solo se admiten los tonos estándar de cada tabla. SO-50 necesita además 74,4 Hz durante 2 s para encender el repetidor: ponlo a mano, transmite y vuelve a 67 Hz.

## rigctld de la caja

Servidor Hamlib NET rigctl (protocolo 0, como gqrx) en `rigctldPort` (4532): `f`/`F`, `m`/`M`, `v`/`V`, `t`/`T`, `s`/`S`, `i`/`I`, `x`/`X`, `c`/`C`, `u`/`U TONE`, `l STRENGTH`, `\dump_state`, `\chk_vfo`, `\get_powerstat`, `q`. En Hamlib: `rigctl -m 2 -r IP:4532`; en WSJT-X: *Rig: Hamlib NET rigctl*, *Network Server* `IP:4532`. Lo anuncia por mDNS (`_rigctld._tcp`).

Si la emisora se usa a la vez desde el PC con su propio programa, no conectar ese programa al mismo puerto serie: usar el rigctld de la caja.

## Mandos de la emisora (Hamlib)

Con una emisora por **Hamlib** (en la Raspberry, `cat.type` `hamlib` o `rigctl`; en las placas, `cat.proto` 6 contra un rigctld) la caja pregunta al conectar qué niveles y funciones tiene (`l ?`, `L ?`, `u ?`, `U ?`) y los lee uno por vuelta; al emitir, los medidores. La WebUI (*Radio (CAT)* > **Mandos de la emisora**) muestra solo los que hay y cambia al momento los que la emisora deja:

- **Niveles**: potencia, volumen (AF), ganancia de RF, silenciador, micrófono, compresor, reducción de ruido, VOX, **AGC**, **preamplificador**, **atenuador**, velocidad del manipulador, IF shift y notch.
- **Funciones**: NB, NR, notch automático y manual, compresor, VOX, acoplador de antena, bloqueo.
- **RIT / XIT** en Hz, **repetidor** (símplex / + / −) y su desplazamiento.
- **Medidores** al emitir: potencia, ROE y ALC.

Con los **motores propios de las placas** también (sin Hamlib):

- **Icom CI-V**: potencia, AF, RF, silenciador, micrófono, compresor, NR (nivel), velocidad del manipulador (14 xx), AGC (16 12), preamplificador (16 02), atenuador (11), NB / NR / notch auto y manual / compresor / VOX / bloqueo (16 xx), acoplador (1C 01), RIT y ΔTX (21 00-02), dúplex del repetidor (0F) y medidores de potencia, ROE y ALC (15 11-13).
- **Yaesu de texto** (FT-991A, FT-891, FT-710, FTDX10 / 101): PC, AG0, RG0, SQ0, MG, PL, KS, GT0, PA0, RA0, NB0, NR0, BC0, PR0, VX, LK, AC, OS0 y medidores RM4 / RM5 / RM6. Sin RIT (el clarificador de Yaesu va aparte).
- **Kenwood / Elecraft**: PC, AG0, RG, SQ0, MG, KS, PA, RA, NB, NR, BC, VX, LK, OS / OF (repetidor y separación) y RIT / XIT (separación del IF; RC + RU / RD, RT / XT).

Lo que la emisora contesta con «?» o NG se quita (ni se lee ni se ofrece). El ROE de los medidores es aproximado (tabla de Icom / Yaesu). Con SDRconnect, aún no. Órdenes de la API: `catset` con `lvl` + `v`, `fn` + `on`, `rit`, `xit`, `rs` + `ro` ([CONTROL_PROTOCOL.md](CONTROL_PROTOCOL.md)). **Sin probar con emisoras reales.**

## Elegir la emisora y el puerto (Raspberry / Linux)

En *Emisora (CAT)* de la WebUI, con el tipo **Hamlib**, hay un buscador **Elegir emisora** con la lista del Hamlib instalado en ese equipo (la de `rigctl -l`; 283 modelos en Hamlib 4.5.5): se escribe «yaesu 891» o «ic-7300», se elige y rellena el modelo y el nombre. Al lado, **Puertos serie del equipo** (primero por su nombre fijo, `/dev/serial/by-id/…`, que no cambia al enchufar otra cosa). Sin Hamlib instalado el buscador no sale y el número de modelo se escribe a mano. Después, *Guardar*.

## Funciones de la emisora (Hamlib)

Además de los mandos, la tarjeta **Funciones de la emisora** de *Radio (CAT)*:

| Función | Cómo va | Con qué emisoras |
|---|---|---|
| Enviar texto en CW (50 caracteres), y parar | `b texto` y `\stop_morse` de rigctld. **En las Yaesu, Hamlib graba el texto en la memoria 1 del manipulador (`KM1…`), sustituyendo lo que hubiera, y la reproduce** | Las que Hamlib sabe manipular |
| Memoria de la emisora: ir a un canal, memoria → VFO, VFO → memoria (pide confirmar) | `E n`, `G TO_VFO`, `G FROM_VFO` | Hamlib |
| Banda − / + | `G BAND_DOWN` / `G BAND_UP` | Hamlib |
| Escanear y parar | `g VFO 0` / `g STOP 0`; en el FT-891, `SC1;` / `SC0;` | Hamlib |
| Encender y apagar (pide confirmar) | `\set_powerstat` | Las que lo admiten |
| Memorias del manipulador y mensajes de CW 1–5 | `KY1`–`KY5`, `KY6`–`KYA` | **FT-891** |
| Mensajes de voz 1–5, y parar | `PB01`–`PB05`, `PB00` | **FT-891** |
| Tecla V/M, luz de la pantalla | `VM`, `DA` (se lee y solo se cambia la luz) | **FT-891** |

Lo que hace emitir (texto en CW, memorias del manipulador, mensajes) va con la misma llave que el PTT: solo con `cat.ptt: true`. Las órdenes propias del FT-891 (modelo 1036 de Hamlib) son las de su «CAT Operation Reference Book» (1909-C) y van por `W orden 0` de rigctld.

Mandos nuevos (salen si la emisora los contesta): nivel del supresor de ruido, del monitor y anti-VOX, tono de CW, retardo del break-in y del VOX, manipulador electrónico, contour y su frecuencia, frecuencia del APF; funciones break-in, monitor y APF; medidores de compresión y de corriente. El **ancho del filtro** se lee de la emisora y se cambia desde *Memorias > Filtro* (Hamlib lo lleva al más cercano que tenga).

**Con el FT-891** (USB: dos puertos serie, el CAT es el «Enhanced»; menú `05-06 CAT RATE`): modos LSB, USB, CW, CW-R, AM, FM, RTTY, RTTY-R, DIG y DIG-L; no tiene FM ancha, AM síncrona ni DSB, ni orden de antena. El botón A / B intercambia los VFO (`G XCHG`): Hamlib no le fija el VFO. El USB de la emisora no lleva audio; con la interfaz **SCU-17** de Yaesu sí hay una tarjeta de sonido USB («USB Audio CODEC») y el PTT va por RTS y la FSK por DTR de su segundo puerto (opciones de Hamlib `ptt_type=RTS,ptt_pathname=…`). El rotor no lleva todavía el audio a la WebUI.

**Versiones de Hamlib.** El rotor habla con su `rigctld` por el **protocolo extendido** (`+orden`, cada respuesta acaba en `RPRT n`), porque el corto cambia entre versiones: la 4.5.5 contesta a `l ?` con una línea y la 5.0 con dos, y la 5.0 acaba las respuestas de `W` con un carácter nulo y sin salto de línea. Con un `rigctld` de la red (SDR++, gqrx), que no tiene el extendido, sigue el corto.

**Probado** con el `rigctld` de Hamlib 4.5.5 y el de la 5.0.0~git (e08e3978, 08-2026) y un FT-891 simulado en un pseudo-terminal (`raspberrypi/tests/tools/ft891_falso.py`) que contesta según la guía: todas las órdenes llegan con la forma correcta. **Sin probar con un FT-891 de verdad.** En esas pruebas salió un fallo que ya estaba: con el protocolo corto las respuestas se quedaban una por detrás (modo y frecuencia cruzados con cualquier emisora por Hamlib), de forma distinta en cada versión. Corregido con el protocolo extendido. El envío de texto en CW no se pudo comprobar con la emisora simulada.

## Bandas, memorias, barrido de señal e IBP

- **Bandas**: 15 de aficionado (160 m … 23 cm, límites amplios de las tres regiones). Cada una recuerda su última frecuencia y modo (`cat.bands`, se guarda al cambiar de banda); sin nada guardado, la de partida de la Región 1 (14.200 USB, 145.500 FM…). Orden `catset` `band`.
- **Memorias**: hasta 20 con nombre, frecuencia, modo, subida (*split*) y tono (`cat.mem`). Orden `mem` (`save`, `go`, `del`).
- **Nivel**: además del S-meter 0-15, `lv` en dB sobre S9 con la resolución de la emisora (Icom / Yaesu 0-255, Kenwood 0-30, FT-817 0-15, SDRconnect dBm, rigctl `STRENGTH`).
- **Filtro**: `catset` `bw` (Hz), solo SDRconnect (`filter_bandwidth`).
- **Barrido de señal** (`sweep`): el rotor va punto a punto, espera a llegar (±1,5°) y 0,8 s, promedia el nivel 1,5 s; el máximo se afina con una parábola. CSV en la microSD (placas) o en `/var/lib/aprs-lora-plus-rotor/sweeps` (Raspberry). **Auto-pico** (`peak`): ±10° en pasos de 2° y termina en el máximo.
- **Balizas IBP** (`track` `ibp`, `lp` camino largo): 4U1UN, VE8AT, W6WX, KH6RS, ZL6B, VK6RBP, JA2IGY, RR9O, VR2B, 4S7B, ZS6DN, 5Z4B, 4X6TU, OH2B, CS3B, LU4AA, OA4B, YV5B, 10 s cada una en 14.100 → 18.110 → 21.150 → 24.930 → 28.200 (ciclo de 3 min desde las 00:00 UTC). Locator de la tabla de www.ncdxf.org (centro del cuadro de 6 caracteres). Necesita la posición de la estación y la hora.
- Pantalla: tocar la frecuencia (teclado y bandas), *⚙ > Memorias*, *⚙ > Antena* (diagrama polar). WebUI: tarjeta CAT. Sin probar con emisoras reales.
