# APRS LoRa+ Rotor — Guía rápida

*Versión 5.5.5 · © 2026 Manuel - EA7JRS · [English](QUICKSTART_EN.md) · Manual completo: [MANUAL_ES.md](MANUAL_ES.md)*

Controlador de rotores de antena compatible con Hamlib. Lo manejan el tracker APRS LoRa+, la app Android APRS LoRa+, la propia pantalla táctil (placas Waveshare) y cualquier programa con Hamlib (GPredict, Look4Sat, PstRotator…).

## 1. Elige la placa

| Placa | Para qué |
|---|---|
| ESP32 DevKit (`esp32dev`) | Control directo o pasarela; único con Bluetooth clásico (SPP) para el tracker con ESP32 original |
| ESP32-S3 DevKitC-1 (`esp32s3`) | Control directo o pasarela, BLE para la app |
| Waveshare ESP32-C5-Touch-LCD-3.5 (`waveshare_c5_lcd35`) | Caja con pantalla táctil de 3,5" (WiFi 2,4 y 5 GHz) |
| Waveshare ESP32-S3-Touch-AMOLED-2.41 (`waveshare_s3_amoled241`) | Caja con pantalla AMOLED apaisada |
| Waveshare ESP32-S3-Touch-LCD-7B (`waveshare_s3_lcd7b`) | Caja con pantalla de 7" (la de APRS LoRa+ Display); relés por una placa PCF8574 en el I2C |
| Waveshare ESP32-S3-Touch-LCD-7 (`waveshare_s3_lcd7`) | Caja con pantalla de 7" de 800 × 480; pasarela de serie o RS485 a un controlador (sin placa de relés: el expansor ocupa el I2C, ver [WAVESHARE_S3_LCD7.md](WAVESHARE_S3_LCD7.md)) |
| Raspberry Pi Pico 2 W / Pico 2 (`pico2w`, `pico2`) | Control directo o pasarela; LoRa con el HAT SX1262 |
| Raspberry Pi (Zero 2 W, 3B / 3B+, 4, 5; `install.sh` detecta el modelo) | Cualquier rotor de Hamlib por su controlador, o dos motores paso a paso con el Waveshare Stepper Motor HAT y GPS con el Uputronics GPS/RTC HAT (`install.sh --stepper --gps`, ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md)); con pantalla LCD-7 / 7B por WiFi (`driver` 2) o por cable (`--link-uart`) y la app por Bluetooth |

## 2. Instala el firmware

1. Abre **https://ea7jrs.github.io/APRS-LoRa-Plus/install/** en Chrome o Edge.
2. Elige **Rotor**, conecta la placa por USB y pulsa **Instalar**.
3. Pico 2: descarga el `.uf2`, mantén pulsado **BOOTSEL** al conectarla y copia el fichero a la unidad que aparece.

## 3. Primera configuración

1. Conéctate a la WiFi **APRS-Rotor** (contraseña `aprsrotor`).
2. Abre **http://192.168.4.1/** (usuario `admin`, contraseña `123456`).
3. En la WebUI (categorías en la columna que abre la rueda dentada ⚙ de la cabecera, un solo **Guardar** arriba):
   - **Conectividad**: *Buscar redes*, elige la tuya y escribe la contraseña.
   - **Estación**: tu indicativo con SSID (por ejemplo `EA7JRS-12`) y **cambia el PIN** `123456`.
   - **Rotor**: control directo, pasarela serie a un controlador comercial o el rotctld de otra caja.
   - Pulsa **Guardar**: la caja se reinicia.
4. Ya en tu red, la WebUI está en **http://aprs-rotor.local/** (o en la IP del router; la pantalla la muestra en *⚙ > Información*).

Si la placa no entra en tu WiFi en 30 s, abre el punto de acceso **APRS-Rotor** para corregirlo y sigue buscando tu red: cuando vuelve, entra y lo apaga.

## 4. Conecta el rotor

> ⚠️ Las placas trabajan a **3,3 V**. Nunca conectes las líneas del mando directamente a un pin.

**Control directo (Yaesu G-5500 por el DIN de 8 pines):**

| DIN | Función | A la placa |
|---|---|---|
| 6 | posición AZ (2-4,5 V) | divisor 10 kΩ / 18 kΩ → ADC AZ |
| 1 | posición EL (2-4,5 V) | divisor 10 kΩ / 18 kΩ → ADC EL |
| 2 / 4 | CW / CCW (a masa) | transistor NPN o ULN2003 ← pines AZ CW / CCW |
| 3 / 5 | UP / DOWN (a masa) | transistor NPN o ULN2003 ← pines EL UP / DOWN |
| 8 | masa | GND |

Pines por defecto de cada placa: [HARDWARE.md](HARDWARE.md).

**Pasarela serie:** UART de la placa → MAX3232 → controlador (GS-232A/B, Rot2Prog, MD-01/02, EasyComm II) o transceptor RS485 → controladores en bus (`serial.proto` 4, `busId`, `azId`, `elId`). Pon `serial.proto` y `serial.baud`. GS-232 / EasyComm / Rot2Prog por RS485: `serial.rs485: true` (en la LCD-7 / 7B, `rx` 16 / `tx` 15).

**microSD (LCD-7 / 7B):** registro de movimientos en `/rotor/AAAA-MM-DD.csv` (`log.sd`), descarga en `http://<caja>/sd`.

## 5. Calibra (solo control directo)

En la WebUI, **Calibración**: lleva el rotor a un extremo (por ejemplo 0°), escribe los grados y pulsa **Punto A aquí**; ve al otro extremo (450°) y pulsa **Punto B aquí**. Prueba con **Ir** a 90°, 180° y 270°.

## 6. Úsalo

- **WebUI**: posición, **Ir**, CCW / CW / UP / DOWN mientras pulsas, **STOP**, **Park**.
- **App Android** (pestaña *Rotor*): busca la caja por Bluetooth o escribe `APRS-Rotor.local`, pon el PIN y manéjala; en *Follow* la caja sigue al tracker, una estación APRS o una baliza CW.
- **Tracker APRS LoRa+**: WebUI del tracker → *Antenna rotor* → *Transport* = TCP, *Host* = `APRS-Rotor.local`, *Port* = 4533 (o Bluetooth SPP con un ESP32 original).
- **GPredict / Look4Sat / PstRotator**: Hamlib «NET rotctl», `IP:4533`.
- **PC por USB**: la placa se presenta como un GS-232B (`rotctl -m 603 -r /dev/ttyUSB0`).
- **Pantalla táctil**: mantén pulsado un botón para mover; mantén la brújula medio segundo, arrastra y suelta para apuntar. ◐ = auto / claro / oscuro; ⚙ = **Ajustes** (brillo, atenuar, reiniciar), **Conectividad** (WiFi, IP, Bluetooth) e **Información** (con el reloj y el QR del donativo). La C5 y la AMOLED guardan la hora en su reloj PCF85063 y miden su inclinación (IMU: compensar la base o leer la elevación) y la batería; microSD en la LCD-7, 7B, C5 y AMOLED (`log.sd`); CAN NMEA 2000 en la LCD-7 / 7B (`can.on`, apaga el USB nativo).
- **Viento (opcional)**: con `wind.on: true` y el tiempo de internet de la app activado, la caja aparca el rotor con rachas de `wind.park` m/s (15) o más. Con un anemómetro de cazoletas en la caja (`wind.anemoPin`, `wind.kmhPerHz`), usa el suyo en vez del de internet.
- **Red local (opcional)**: grupo `lan`: viento del instrumento de 4″ o de Signal K, posición de gpsd o del móvil y, en un barco o un coche, acimut verdadero con el rumbo (`lan.heading`). La hora sale del GPS de la red o de `ntp.roa.es` (hora oficial de España). Ver el [manual, apartado 19](MANUAL_ES.md#19-red-local-rumbo-y-hora).
- **Sol y luna**: WebUI > *Mando* > *Sol* / *Luna* (ruido solar, rebote lunar), con `aprs.lat` / `aprs.lon` y la hora. Ver el [apartado 20](MANUAL_ES.md#20-sol-luna-declinación-y-beaufort).
- **Satélites (SAT, solo Raspberry Pi)**: WebUI > *Mando* > *🛰 SAT* elige un satélite del TLE amateur (se descarga solo) y lo sigue con SGP4. Ver el [apartado 23](MANUAL_ES.md#23-seguimiento-de-satélites-sat) y [SAT.md](SAT.md).
- **Mensajes APRS por LoRa**: manda `P 123 45` al indicativo del rotor (placas con módulo LoRa).
- **Emisora o SDR (CAT, opcional)**: emisora a `cat.rx` / `cat.tx` (3,3 V; MAX3232 si es RS-232), `cat.proto` (1 Icom, 2 Yaesu, 3 FT-817/857/897, 4 Kenwood/Elecraft, 5 SDRconnect para el RSPdx-R2, 6 SDR++/gqrx), `cat.baud`, `cat.civ` (Icom). Se maneja con el botón **CAT** de la pantalla, la WebUI, la app (*Radio (CAT)*, con Doppler de satélites) o por rigctld en el puerto 4532. PTT apagado salvo `cat.ptt: true`. Tocar la frecuencia abre el teclado y las bandas; *⚙ > Memorias* (20 memorias, split, CTCSS, filtro) y *⚙ > Antena* (barrido de señal polar, auto-pico con el S-meter, balizas IBP). Ver [CAT.md](CAT.md).
- **Enlace punto a punto (P2P)**: `track` > *P2P* para apuntar a otra estación (locator, la app o APRS); dos cajas se alinean entre sí. Ver el [apartado 22](MANUAL_ES.md#22-enlace-punto-a-punto-p2p).
- **Raspberry Pi con HAT**: motores paso a paso (Waveshare Stepper Motor HAT, 2 ejes) + un **TMC2209** para el 3er eje de antenas estabilizadas (domo FB250+), con **selector de antenas** (`antenna`). El GPS **congela la posición con el equipo parado** (`gps.hold`) para que el apuntado no baile, y puede mandar el static hold al receptor u-blox (`gps.ublox`: `m8` Uputronics, `m10` MAX-M10S, `x20` ZED-X20P). Ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Raspberry Pi: se recupera sola**: una parte del programa que falla se relanza sola (aviso en *Información*), systemd la reinicia si se cuelga (watchdog 30 s), la configuración y la posición se guardan a prueba de cortes de luz y el servicio va encerrado por systemd (`hardening.conf`; `NO_HARDEN=1` al instalar no lo pone). Ver [RASPBERRY_PI.md](RASPBERRY_PI.md#si-algo-falla-se-recupera-solo).
- **APRS, AIS y ADS-B**: botones en *Seguir* con la lista de lo oído (radio, app y aprs.fi; receptor AIS como AIS-catcher / AISHub; fr24feed / dump1090 en el 30003); tocar uno lo sigue. Receptores en *Red local*, clave de aprs.fi en *Estación*.
- **Globos (HAB)**: botón HAB (símbolo APRS del globo) en *Seguir*; con `hab.auto` el rotor sigue solo al globo que oiga por APRS (símbolo /O, SSID −11 o muy alto).
- **Giroscopios junto a la antena** (base y cabeza, NMEA 2000 o RS485): apuntar adelantado en movimiento y sujetar la antena contra el viento (fallo SLIP). Ver [GYRO.md](GYRO.md).
- **En movimiento**: rumbo y velocidad arriba de la esfera, proa verde y viento real (R) / aparente (A) como triángulos en el borde (WebUI y pantalla).
- **Rotor + CAT**: pantalla dividida (rotor y radio a la vez, a la medida de la ventana); el botón **⛶** de la cabecera pone cualquier página a pantalla completa.
- **Aspecto de la WebUI**: botón ◐ de la cabecera, Automático / Claro / Oscuro / Nocturno (rojo) / Táctico (verde o azul) (se recuerda en el navegador). En **GPS**: **formato de coordenadas** (Decimal / GMS / GM náutico) y **unidades** (Métrico / Imperial / Náutico).

## Si algo falla

| Síntoma | Qué mirar |
|---|---|
| No se mueve y marca fallo | Pulsa **Borrar fallo**; revisa el atasco (`stallMs`), los topes y la lectura del potenciómetro |
| Gira al revés | Intercambia `pinA` / `pinB` del eje o los grados de los puntos A y B |
| La lectura salta | Condensador de 100 nF en la entrada del ADC; sube el filtro (`filter` más bajo) o usa un ADS1115 |
| La app no controla | El PIN de la app debe ser el de la caja (`pin`) |
| GPredict no conecta | Puerto 4533, `net.rotctld` activado, misma red |
