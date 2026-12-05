# Protocolo de control JSON (v1)

Mismo protocolo en todos los equipos (ESP32, ESP32-S3, Pico 2 W y Raspberry Pi) y por todos los transportes:

| Transporte | Dónde | Notas |
|---|---|---|
| BLE | servicio `4c6f5261-2b00-4ea7-b000-000000000001` | Órdenes: escribir en `…0002` (con o sin respuesta). Eventos: notificaciones de `…0003`. Enlace cifrado (emparejamiento «Just Works» con vinculación). |
| TCP | puerto **4534** | Una línea JSON por orden, respuestas y eventos terminados en `\n`. |
| HTTP | `POST /api` (WebUI) | Varias órdenes, una por línea; la respuesta es un array JSON. Autenticación HTTP básica (usuario `admin`, contraseña = PIN o la de la WebUI). |

Las líneas pueden llegar troceadas (BLE con MTU pequeño): se juntan hasta el `\n`.

Los UUID siguen el esquema del tracker APRS LoRa+ (`4c6f5261-2b00-4ea7-a000-…` es el servicio de control del tracker; el rotor usa `…-b000-…`).

## Autorización

Si el equipo tiene PIN (por defecto `123456`), las órdenes que mueven o configuran exigen antes:

```json
{"c":"auth","pin":"123456"}          →  {"e":"ok","c":"auth"}   |   {"e":"err","c":"auth","m":"bad pin"}
```

Sin PIN previo responden `{"e":"err","c":"pos","m":"auth required"}`. Sin exigir PIN: `info`, `get`, `raw`, `sub`, `antennas`, `sats`, `sg`, `pointinfo`.
El PIN viaja en claro dentro del enlace: el BLE va cifrado; por TCP/HTTP úsalo solo en una red de confianza.

## Órdenes

| Orden | Campos | Respuesta |
|---|---|---|
| `info` | — | evento `info` |
| `get` | — | evento `pos` |
| `sub` | `ms` (200-…; 0 = apagar) | `ok`. Desde entonces el equipo manda `pos` cada `ms` mientras se mueve y cada 5 s parado, y al empezar / terminar de moverse |
| `pos` | `az`, `el` (opcional), `name` (opcional) | `ok` / `err` (`az`, `rejected`). El acimut puede ser 0-360 o mecánico (p. ej. 400 en un rotor de 450°); la elevación se recorta a sus límites. `name` (≤ 24 car.) etiqueta un **objetivo seguido** (estación APRS, baliza CW, puntería del tracker): la caja lo publica como `trk` de tipo `app` en el evento `pos` (si no hay seguimiento del cielo), para que la WebUI y la pantalla lo muestren; caduca a los 12 s sin recibir más. Un `pos` sin `name` (un «ir» suelto), o `stop`/`park`/`move`/`track`, borra ese objetivo |
| `stop` | — | `ok` |
| `park` | — | `ok` / `err` |
| `move` | `d`: `cw`, `ccw`, `up`, `down` (o el número `ROT_MOVE_*` de Hamlib); `s`: velocidad 1-100 (opcional) | `ok`. Se mueve hasta `stop` o hasta el tope |
| `axis` | `axis` (`x` = inclinación / cross-level), `deg` | `ok` / `err` (`deg`, `rejected`). Mueve un eje auxiliar, independiente de az/el (motores paso a paso de la Raspberry con `stepper.x.on`). Se recorta a `minX` / `maxX` |
| `clear` | — | `ok`: borra el fallo (atasco, sensor) y libera el bloqueo por viento hasta la siguiente racha fuerte |
| `cal` | `axis` (`az`/`el`), `pt` (`a`/`b`), `deg` | `ok` / `err`. Toma la lectura actual del sensor como punto de calibración (solo control directo) |
| `here` | `axis`, `deg` | `ok` / `err`. Corrige el desfase: la posición actual pasa a valer `deg` (control directo y motores paso a paso de la Raspberry) |
| `home` | — | `ok` / `err`. Busca los finales de carrera (motores paso a paso de la Raspberry con `stepper.*.home`) |
| `calstep` | `axis` (`az`/`el`/`x`), y o bien `mark` (`true`) o bien `deg` (grados reales A→B) y opcional `apply` (`true`) | Calibración de ganancia de los motores paso a paso (dos puntos). Con `mark` marca el punto A; con `deg` calcula y responde `{"e":"ok","gear","spd","steps"}`; con `apply` además guarda la `gear` y reinicia. `err` (`deg`, `mark first`, `axis`) |
| `inmarsat` | `lon` (longitud del satélite, opcional; si no, `inmarsat.lon`), `fix` (bool) | Calibración con un satélite geoestacionario Inmarsat, con la posición del GPS. Sin `fix` apunta a su az/el; con `fix` corrige el cero (la orientación actual pasa a valer ese az/el). Responde `{"az","el","km","lon"[,"fixed"]}`. `err` (`no position`, `below horizon`, `only direct drive`) con el az/el calculado |
| `raw` | — | evento `raw` |
| `antennas` | — | evento `{"e":"antennas","list":[{"name","title","axes","desc"}]}`: antenas disponibles para el selector (motores paso a paso de la Raspberry) |
| `sg` | — | evento `{"e":"sg","x":<SG_RESULT>,…}`: lectura de StallGuard de los ejes con driver TMC2209 (para afinar `sgthrs` del homing sensorless) |
| `pointinfo` | — | evento `{"e":"point","on","n","params","rms"}`: estado del modelo de apuntado (sin PIN) |
| `pointadd` | `az`+`el` (grados) o `target` (`sun`/`moon`/`inmarsat`) | Añade una referencia al modelo de apuntado (la posición verdadera y el ángulo actual del rotor). `ok` con `n`, `sky`, `rotor`; `err` (`no position`, `az/el or target`) |
| `pointfit` | — | Ajusta el modelo a las referencias y lo activa. `ok` con `params`, `rms`, `n`; `err` (`no points`) |
| `pointclear` | — | Borra las referencias |
| `pointset` | `on` (bool) | Activa / desactiva el modelo |
| `peak` | `on` (bool) | Auto-pico con el SDR: `on` true arranca el barrido, false lo para. `err` (`no probe …`, `already running`). El progreso va en `peak` del evento `pos` |
| `drift` | `on` (bool) | Barrido por deriva (radioastronomía H1): `on` true recorre las declinaciones de `drift.*` en el meridiano (fijo `dwell` s en cada una, registra en CSV), false lo para. `err` (`no position`, `nothing above horizon`, `already running`). El progreso (`i`, `n`, `dec`) va en `drift` del evento `pos` |
| `antenna` | `name` | `ok` / `err` (`unknown antenna`). Carga el perfil de esa antena sobre `stepper`, pasa a `driver` `stepper`, guarda y reinicia |
| `cfgget` | — | eventos `cfg` con la configuración entera en trozos |
| `cfgset` | `i`, `n`, `d` | `ok` por trozo; con el último, `{"e":"ok","c":"cfgset","i":…,"done":true}` y el equipo se reinicia para aplicarla |
| `cat` | — | evento `cat` (sin PIN) o `err` `no cat` |
| `catset` | `f` (Hz), `m` (modo de Hamlib: LSB, USB, CW, CWR, AM, FM, WFM, PKTUSB…), `txf` (Hz de subida), `split` (bool), `vfo` (`A`, `B`, `swap`), `tone` (CTCSS en Hz, 0 = apagado), `bw` (filtro en Hz; solo SDRconnect), `band` (`"20m"`: lo último que hubo en esa banda o su frecuencia de partida), `ptt` (bool); mandos de la emisora, uno por orden: `lvl` + `v` (nivel de Hamlib: `RFPOWER`, `AF`, `RF`, `SQL`, `MICGAIN`, `COMP`, `NR`, `VOXGAIN` de 0 a 1; `AGC` código de Hamlib; `PREAMP` / `ATT` en dB; `KEYSPD`; `IF` / `NOTCHF` en Hz), `fn` + `on` (`NB`, `NR`, `ANF`, `MN`, `COMP`, `VOX`, `TUNER`, `LOCK`, `RIT`, `XIT`), `rit` / `xit` (Hz), `rs` (`"+"`, `"-"`, `""`) con `ro` (Hz); los que se quieran. El evento `cat` lleva entonces `"x":{"lv":[["RFPOWER",0.5],…],"fn":[["NB",true],…],"set":["RFPOWER",…,"fn:NB",…,"RIT","RPTR"],"rit":0,"rs":"-","ro":600000}` (`set` = lo que se puede cambiar; los medidores `SWR`, `ALC`, `RFPOWER_METER` se leen al emitir) | `ok` / `err` (`no cat`, `rejected`, `band`, `ptt not allowed`) |
| `catset` (Raspberry / Linux) | Además: `ant` (toma de antena), `lna` (paso de ganancia de RF) y `prof` (perfil) con SDRconnect; `act` + `arg` con Hamlib: `cw` (texto), `cwstop`, `scan` (bool), `power` (bool), `mem` (canal), `m2v`, `v2m`, `bandup`, `banddown`, y con el FT-891 `kmem` / `kmsg` / `voice` (1–5; `voice` 0 para), `vm`, `dimmer` (1–15). Las que emiten (`cw`, `kmem`, `kmsg`, `voice`) dan `ptt not allowed` sin `cat.ptt` |
| `riglist` (Raspberry / Linux) | Evento `riglist`: `rigs` = `[[número, fabricante, modelo], …]` del Hamlib del equipo (`rigctl -l`) y `ports` = puertos serie |
| `mem` | `op`: `save` (guarda lo que hay; `i` índice para sobrescribir, `n` nombre ≤ 16), `go` (`i`), `del` (`i`); sin `op`, la lista | evento `mem`: `{"e":"mem","l":[{"n":"ISS","f":145800000,"m":"FM","tf":437800000,"t":67.0}],"bands":["160m",…,"23cm"],"b":"2m"}` (hasta 20) o `err` (`full`, `i`) |
| `sweep` | `on` true con `from`, `to`, `step` (°, 0,5-45, 3-400 puntos) y `el`; `on` false para; sin `on`, el último resultado | `ok`; evento `sweep`: `{"run":false,"i":71,"n":72,"best":23.4,"db":12.1,"pts":[[0,-12.5],[5,null],…]}` (dB sobre S9; `null` sin lectura). En `pos`, `sweep` sin `pts` mientras se mueve |
| `peak` | `on` true (`span` ±° 1-90, de serie 10; `step` 2) / false | auto-pico en acimut con el S-meter del CAT alrededor de donde apunta, termina en el máximo; en `pos`, `peak` {`running`, `n`, `done`, `daz`, `del`}. En la Raspberry, con `peak.host` usa la sonda del SDR (rejilla az/el) |
| `cattrack` | `on` (bool: seguir o no) y/o `name`, `dl`, `ul` (Hz nominales de bajada y subida, 0 = no), `rr` (velocidad radial, km/s, + = se aleja) | `ok`. La caja corrige el Doppler y sintoniza; sin datos en 15 s deja de seguir |
| `wx` | `ws` (viento medio, m/s), `wg` (racha, m/s, opcional), `wd` (grados, opcional), `age` (s desde la observación), `src` (`OWM`, `IQAir`…) | `ok` / `err` (`no wind`, `ws`, `range`). Tiempo de internet de la app. Con `wind.on` y racha (o viento medio sin racha) ≥ `wind.park` m/s el rotor para, va a *park* y rechaza `pos` / `move` (y los de rotctld, GS-232, APRS, pantalla…) con `rejected` hasta que el viento baja de `wind.resume` y pasan `wind.hold` minutos sin rachas fuertes. Sin datos nuevos sigue aparcado; `clear` lo libera a mano. Con anemómetro en la caja (`wind.anemoPin`) contesta `ok` y no lo usa |
| `track` | `t`: `sun`, `moon`, `p2p`, `sat`, `radec`, `ibp` (baliza del NCDXF / IARU que emite en la frecuencia del CAT; `lp` true = camino largo), `hab` (globo por sus balizas APRS; `call` / `id` opcional: sin él, el configurado o el primero que se oiga), `aprs` (estación APRS), `ais` (barco: MMSI o nombre), `adsb` (avión: dirección ICAO o vuelo) —con `id` obligatorio; si ya está en su lista, empieza con su última posición— u `off`; con `sat`, `id` opcional (nombre o número de catálogo); con `radec`, `ra`+`dec` (J2000, grados) o `l`+`b` (galácticas) y `name` opcional | `ok` / `err` (`t`, `no station position…`, `no time…`, `no peer position…`, `no satellite selected`, `unknown satellite`, `radec: ra/dec or l/b`, `no sky`). Sigue el sol, la luna, la **otra estación (P2P)**, un **satélite (SAT)** o un **punto fijo del cielo (RADEC**, radioastronomía / línea H1 1420 MHz, con el giro sidéreo); cualquier `pos`, `stop`, `park` o `move` lo para. El evento `trk` de `radec` lleva `ra`, `dec` y `name` |
| `peer` | `lat`, `lon`, `alt` (m, opcional) o `loc` (locator Maidenhead) | `ok` / `err` (`lat/lon or loc`). Posición del otro extremo del enlace **P2P** en vivo (app / red). Con `p2p.src=net` y siguiendo `p2p`, re-apunta al momento |
| `sats` | `grp` (letra de categoría, opcional), `act` (bool, solo activos) — sin PIN | evento `{"e":"sats","list":[{"name","grp","act","az","el","rng","up","aos","maxel","los"}],"n","updated","name","haspos","groups":[[letra,nombre]],"amsat","amsatAt","nactive"}`: satélites con posición actual, próximo paso (unix UTC), categoría (`grp`) y si AMSAT los oyó en 24 h (`act`). Solo Raspberry Pi |
| `tle` | — | `ok` / `err` (`no sky`). Descarga/actualiza el TLE amateur en segundo plano |
| `gyro` | `zero` (bool) | `ok` / `err` (`no head sensor`, `no head data`, `no base / compass`, `no gyro`). Giroscopios junto a la antena: con la antena quieta donde dice el rotor, pone el cero de la cabeza (`gyro.headOff` / `elOff`, guardados) y quita la corrección. Ver `docs/GYRO.md` |
| `hab` | `lat`, `lon`, `alt` (m, opcional), `call` (opcional), `t` (hora Unix, opcional), `src` | `ok` / `err` (`lat/lon`, `other call`). Posición del globo desde la app (lo que oye el tracker o SondeHub) para el seguimiento `hab`. Ver «Globos (HAB)» en el manual |
| `obj` | `k` (`aprs` / `ais` / `adsb`), `id`, `lat`, `lon`, `alt` (m), `name`, `sym` (símbolo APRS, 2 caracteres), `t` (Unix), `src` (todos opcionales salvo `k`, `lat`, `lon`) | `ok` / `err` (`k`, `lat/lon`). Posición desde la app: entra en la lista de su clase y, si es el objetivo que se sigue, en el seguimiento |
| `objlist` | `k` (`aprs` / `ais` / `adsb`) | `{"e":"objlist","k":"ais","pos":true,"rows":[[id, nombre, lat, lon, alt, s, km, az, el, símbolo, origen]…]}`: lo oído de esa clase (hasta 50), por distancia desde la estación (`pos` false: por antigüedad, sin `km` / `az` / `el`). `err` `k` |
| `aprsfi` | `q` (uno o varios indicativos separados por comas) | `ok` / `err` (`q`, `no aprsfi.key`, `busy`, `no internet`, `no aprs.fi`). Busca en aprs.fi en segundo plano; lo encontrado entra en la lista `aprs` (origen `aprs.fi`). Estado en `info.aprsfi` {`busy`, `q`, `found`, `err`} |
| `att` | `r` (escora/roll °), `p` (cabeceo/pitch °), `y` (giro del mástil/yaw °, opcional), o `zero` (bool) | `ok` / `err` (`no attitude`). Actitud de la base (IMU / giróscopo) para compensar en una plataforma móvil o si el mástil gira con el viento. Con `att.on`, transforma el az/el del objetivo al marco inclinado del rotor (2 y 3 ejes). `{"c":"att","zero":true}` toma la actitud actual como cero del montaje (tara: parte de escora y cabeceo 0, guarda `att.rollZero`/`pitchZero`/`yawZero`) |
| `reboot` | — | `ok` y reinicio |
| `fw` | `op` `check` (buscar) / `install` (instalar lo encontrado) / nada (estado) | placas con WiFi y segunda ranura (`caps.fwnet`): `{"e":"fw","st":"idle|checking|uptodate|available|downloading|verifying|done|error","cur":"5.5.3","new":"5.5.4","pct":42,"msg":"…","net":true}`. Lee `https://ea7jrs.github.io/APRS-LoRa-Plus/rotor/ota/<placa>.json`, baja el `firmware.bin`, comprueba tamaño y SHA-256, lo graba y reinicia. `err` `no fw` / `no ota` / `busy or no network` / `nothing to install` |
| `lcd` | `bright` 10-100, `dimS` (s, 0 = nunca), `mode` 0 auto / 1 claro / 2 oscuro (cualquiera; -1 o ausente = no cambiar) | pantalla de la placa al momento y guardado sin reiniciar (WebUI > Ajustes); `err` «no lcd» sin pantalla |
| `update` | — o `check` / `get` / `set` | solo Raspberry Pi (`caps.update`). Sin campos: `git pull` + `install.sh` y reinicio (lanza `/opt/aprs-lora-plus-rotor/update.sh` desacoplado; `ok` si se lanzó). `check:true` mira en GitHub (no cambia nada), `get:true` da lo último que se supo y `set:{notify,auto,from,to}` guarda el aviso, el modo automático y la franja horaria (horas locales 0–23); las tres contestan con el evento `upd`: `st` (`idle` / `checking` / `done`), `inst`, `head`, `new`, `behind`, `avail`, `when`, `dirty`, `err`, `t`, y `notify`, `auto`, `from`, `to` |

Orden desconocida: `{"e":"err","c":"…","m":"unknown"}`. Línea que no es JSON: `{"e":"err","m":"bad json"}`.

## Eventos

### `info`

```json
{"e":"info","api":1,"lim":{"minAz":0,"maxAz":450,"minEl":0,"maxEl":180},"hasEl":true,"hasX":false,"pin":true,
 "dev":"APRS LoRa+ Rotor","ver":"5.5.0","board":"esp32s3","chip":"ESP32-S3","name":"APRS-Rotor",
 "drv":"direct (relays)","call":"EA7JRS-12",
 "caps":{"wifi":true,"ble":true,"spp":false,"lora":false,"cal":true,"move":true},
 "ip":"192.168.1.50","rotctld":4533,"heap":187000,"up":3600,"utc":1762500000}
```

Con CAT configurado: `"cat":true`, `caps.cat` y `"rigctld":4532` (0 = apagado). Con protección por viento (desde la 5.4.0): `"wind":true` y `caps.wind`. Con la orden `track`: `"sky":true` y `caps.sky`. Enlace punto a punto: `caps.p2p` (ver `docs/P2P.md`). Seguimiento de satélites (solo Raspberry Pi): `caps.sat` (ver `docs/SAT.md`). Seguimiento de un punto fijo del cielo para radioastronomía (línea H1): `track` con `t:"radec"` (ver `docs/RADIOASTRONOMIA.md`).

WiFi (placas ESP32): `"wifi":{"host":"aprs-rotor.local","mode":"sta","ssid":"Casa","rssi":-61,"ip":"192.168.1.57"}` (`mode` `sta`, `ap`, `sta+ap`, `connecting` u `off`; con el punto de acceso, `ap` y `apIp`; `rescue` = no encontró la red de casa y la sigue buscando). La WebUI tiene además `GET /scan`: redes a la vista `[{"ssid":"Casa","rssi":-61,"open":false}]`.

Red local (ESP32 y Raspberry Pi, `caps.lan`): `"clock":{"src":"GPS","age":120,"ntp":"ntp.roa.es"}` (quién puso la hora: `GPS`, `NTP`, `RTC` o `-`; solo ESP32; con reloj PCF85063 en la placa, además `"rtc":{"chip":"PCF85063","ok":true,"setS":300}`: `ok` = tiene hora buena, `setS` = segundos desde que se guardó con GPS / NTP) y, con algo configurado en `lan`, `"lan":{"kind":3,"wifi":true,"tcp":true,"lines":5210,"sk":18000,"udp":120,"age":0,"wxOk":3,"wxFail":0,"wxAge":400,"lat":36.53,"lon":-6.28}`.

Sensores de la placa (C5-LCD-3.5, AMOLED-2.41): `"box":{"imu":{"roll":1.2,"pitch":-0.4,"el":32.5,"use":1},"temp":31.2,"rh":45,"bat":{"mv":3950,"pct":78,"chg":true,"usb":true,"present":true}}` (cada parte solo si la placa la tiene; `bat.chg` / `usb` / `present` solo con el AXP2101 de la C5), `caps.imu` (IMU que contesta) y `caps.imuHw` (la placa la lleva). CAN (LCD-7 / 7B con `can.on`; `caps.canHw` = la placa lo lleva): `"can":{"kbps":250,"frames":12000,"state":"running","rxErr":0,"missed":0,"msgs":3100,"known":2800}`, `caps.can`.

`board` es el entorno de PlatformIO (`esp32dev`, `esp32s3`, `waveshare_c5_lcd35`, `waveshare_s3_amoled241`, `waveshare_s3_lcd7b`, `waveshare_s3_lcd7`, `pico2w`, `pico2`) o `raspberrypi`. En la Raspberry `chip` es el modelo (`Raspberry Pi 3 Model B Plus Rev 1.3`), `family` es `pi3`, `pi4`, `pi5`, `zero2` u `other`, y `drv` es `hamlib <modelo>` y se añade `hamlib` (estado del rotctld); con motores paso a paso, `drv` es `stepper` y `caps.cal` vale `true` (solo `here`, no `cal`). Con `driver` 2 (mando de otra caja por su rotctld), `drv` es `rotctld (network)` y `raw` lleva `link` y `remote` (host). En la LCD-7 / 7B, `caps.sd` y `sd` (`on`, `ok`, `file`, `freeMB`, `lines`, `err`): registro de movimientos en la microSD.

GPS propio de la Raspberry (`gps.on`, `caps.gps`): `"gps":{"link":true,"fix":3,"sats":9,"seen":14,"pps":true,"held":true,"lat":36.72,"lon":-4.42,"alt":12.5}` (`fix` 0 sin posición, 2 = 2D, 3 = 3D; `pps` = pulso en los últimos 3 s; `held` = la posición está congelada por el filtro de equipo parado, `gps.hold`).

Receptor u-blox local de una pantalla ESP32 (`gps.on` por UART, sin `caps.gps`): `"gps":{"lines":842,"lat":36.72,"lon":-4.42,"held":true}` (`lines` = sentencias NMEA leídas; `held` = la posición está congelada por el filtro de equipo parado, que en ESP32 es el de `lan.hold*`).

### `pos`

```json
{"e":"pos","az":123.4,"el":45.0,"st":38,"mv":true,"f":"OK","maz":483.4,"taz":125.0,"tel":45.0,"aprs":"EA7JRS-9: P 125 45 -> GO AZ 125 EL 45"}
```

- `az` 0-360 (o el mecánico si *reportMech*), `el` solo si hay elevación, `x` solo con tercer eje (inclinación / cross-level; `hasX` en `info`).
- `st`: banderas de estado de Hamlib (`rot_status_t`): 1 BUSY, 2 MOVING, 4 MOVING_AZ, 8 MOVING_LEFT, 16 MOVING_RIGHT, 32 MOVING_EL, 64 MOVING_UP, 128 MOVING_DOWN, 256 LIMIT_UP, 512 LIMIT_DOWN, 1024 LIMIT_LEFT, 2048 LIMIT_RIGHT, 4096 OVERLAP_UP, 16384 OVERLAP_LEFT, 65536 OVERLAP_RIGHT.
- `f`: `OK`, `STALL AZ`, `STALL EL`, `SENSOR`, `NO LINK` (pasarela serie o rotctld sin respuesta), `WIND` (aparcado por viento), `SLIP` (los giroscopios ven que el viento gira la antena y el rotor no puede sujetarla; `clear` lo quita).
- `wind` (con `wind.on` o tras recibir `wx`): `{"on":true,"park":15,"lk":true,"ws":20,"wg":28.4,"wd":250,"pk":28.4,"bf":8,"age":150,"src":"OWM","hold":870}`: `lk` = aparcado, `pk` = el mayor de medio y racha, `bf` = fuerza Beaufort del viento medio, `age` = segundos de la observación, `hold` = segundos que faltan como mínimo para liberar. Con anemómetro: `"src":"anemo","local":true`, y `raw` lleva `anemoHz` y `anemoPulses` para calibrarlo.
- `trk` (siguiendo el sol o la luna): `{"t":"moon","az":162.4,"el":22.7,"below":false}`: posición del astro (con la refracción si `sky.refraction`); `below` = bajo `sky.minEl`, esperando.
- `trk` en modo **P2P**: `{"t":"p2p","az":74.3,"el":-0.1,"below":false,"km":42.5}`: az/el hacia la otra estación y distancia en km; `below` siempre `false` (el enlace apunta aunque la elevación sea ~0 o negativa).
- `trk` en modo **SAT**: `{"t":"sat","name":"ISS (ZARYA)","az":218.4,"el":41.2,"below":false,"km":1764,"maxel":41,"los":"09:53"}`: az/el del satélite, distancia en km, culminación máxima del paso (`maxel`) y hora UTC de LOS (`los`); `below` = bajo `sky.minEl`, esperando el siguiente paso.
- `trk` en modo **HAB** (globo): `{"t":"hab","az":12.4,"el":31.2,"below":false,"n":"EA7XYZ-11","km":41.2,"alt":25120,"vr":5.2,"age":14,"lat":36.9,"lon":-6.29,"src":"lora"}`: indicativo, distancia, altura de la última baliza (m), velocidad vertical (m/s), segundos desde la última baliza, su posición y de dónde llegó (`lora`, `aprs` = TNC KISS, `app`); `wait` `fix` (aún sin baliza) u `old` (más de `hab.maxAgeS`). Az / el con la posición estimada (velocidad de las dos últimas balizas, hasta `hab.predictS`), la altura de la estación y la curvatura.
- `trk` en modo **APRS / AIS / ADS-B**: como el de **HAB** (`n` = lo que se sigue: indicativo, MMSI o nombre, ICAO o vuelo; `name` = nombre del barco o vuelo si se conoce; sin `vr` en AIS). `wait` `fix` = aún sin posición. `info.ais` {`host`, `up`, `udp`, `lines`} e `info.adsb` {`host`, `up`, `lines`} con los receptores configurados; `caps.obj`, `caps.traffic`, `caps.aprsfi`.
- `trk` de tipo **app** (objetivo seguido desde la app, sin seguimiento del cielo activo): `{"t":"app","name":"EA7XYZ","az":123.4,"el":45.0}`: nombre y az/el del objetivo que la app está siguiendo (estación APRS, baliza CW, puntería del tracker). Se fija con el `name` de la orden `pos` y caduca a los 12 s sin más `pos`.
- `gyro` (con `gyro.on`): `{"b":{"y":247.3,"p":1.2,"r":-4.5,"rt":2.1,"age":0},"h":{"y":10.7,"p":32.0,"r":0.3,"age":0},"hd":247.3,"rot":2.1,"az":123.1,"el":32.4,"err":0.3,"corr":0.4,"push":2}`: lecturas de la base (`b`) y la cabeza (`h`) con `old` si son viejas, rumbo y velocidad de giro de la base con el compás (`hd`, `rot` °/s), acimut y elevación de la antena medidos (`az`, `el`), error al objetivo (`err`), corrección que lleva la orden (`corr`), empujes (`push`) y `slip` (true con el fallo). `info.gyro` {`src` n2k / rs485, `base`, `head` (lecturas), `errors`}; `caps.gyro` (encendido) y `caps.gyroHw` (la placa lo admite). Ver `docs/GYRO.md`.
- `att` (con `att.on` o tras recibir `att`): `{"on":true,"r":5.0,"p":-2.0,"y":0.0,"age":1}` y `old` si el dato se quedó viejo: escora / cabeceo / giro del mástil aplicados (compensación de actitud, `caps.att`; ver `docs/ATTITUDE.md`). `lvl` true si está nivelando la escora con el 3.er eje (cross-level, `att.level` con `stepper.x`).
- `hdg` (con `lan.heading` o si llega rumbo por la red): `{"on":true,"v":123.4,"age":1,"dec":0.9}`; `dec` = declinación que se suma a un rumbo magnético (WMM o `lan.magVar`); `on` = el acimut del evento es verdadero (compensado con el rumbo), `old` = sin rumbo nuevo hace más de 10 s, `sog` = velocidad sobre el fondo en nudos (también sin rumbo). Con viento de la red, `wind` lleva además `awa` (ángulo aparente desde la proa, −180 a 180, + a estribor), `aws` (aparente, m/s) y `wd` (de dónde viene el real). La WebUI y la pantalla los dibujan en la esfera. Con viento medido por la red, `wind` lleva `"src":"lan"` o `"signalk"` y `"local":true`; con el de OpenWeatherMap de la caja, `"src":"owm"`.
- `maz`: acimut mecánico (control directo; > 360 = en el solape). `taz` / `tel`: objetivo. `aprs`: última orden APRS.

### `cat`

```json
{"e":"cat","rig":"IC-9700 · CI-V A2 · 19200","l":true,"f":436795000,"m":"FM","tf":145850000,"sp":true,"v":"A",
 "ptt":false,"sm":7,"lv":-12.5,"tn":67.0,"pa":false,"band":"70cm","tr":{"en":true,"on":true,"n":"SO-50","dop":-4210}}
```

`l` enlace con la emisora, `f` / `tf` Hz (bajada / subida), `sp` split, `v` VFO, `sm` S-meter 0-15 (S0-S9, S9+10…+60; -1 sin dato), `lv` nivel en dB sobre S9 (más fino que `sm`), `bw` filtro (Hz, si la emisora lo dice), `band` banda de aficionado, `ibp` baliza del NCDXF que emite ahora (con la emisora en 14.100 / 18.110 / 21.150 / 24.930 / 28.200), `tn` tono CTCSS (si está puesto), `pa` PTT permitido, `tr` seguimiento (`en` activado, `on` con datos recientes, `n` nombre, `dop` Hz de Doppler de bajada). Con `sub`, la caja lo manda cada segundo.

### `raw`

Control directo: `{"e":"raw","az":2105,"el":1460,"unit":"mV"}` (`mV` ESP32, `adc` cuentas de 12 bits RP2350, `ads` ADS1115). Pasarela / Raspberry: `{"e":"raw","link":true}`. Motores paso a paso: `{"e":"raw","link":true,"known":true,"homing":false,"azSteps":24000,"azStepsDeg":266.667,"elSteps":8000,"elStepsDeg":266.667,"azHome":false}` (`known` = posición fijada; `fault` si no encontró el final de carrera). Con encoder magnético por eje, `azEnc` / `elEnc` / `xEnc` llevan el ángulo medido. En `pos`, `f` vale `NOPOS` (posición sin fijar), `HOME AZ` / `HOME EL` o `ENCODER AZ` / `ENCODER EL` / `ENCODER X` (pasos perdidos detectados por el encoder).

### `cfg`

`{"e":"cfg","i":0,"n":9,"d":"{\"ver\":\"5.5.0\",\"name\":…"}`: se concatenan los `d` en orden. Las contraseñas van incluidas (la orden exige PIN). Para subir: los mismos trozos (≤ 180 caracteres) con `{"c":"cfgset","i":k,"n":N,"d":"…"}` en orden; un trozo fuera de orden responde `order` y hay que empezar de nuevo. Vale una configuración parcial (solo las claves que cambian); `"********"` en un campo secreto lo deja como estaba.
