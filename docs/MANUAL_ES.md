# APRS LoRa+ Rotor — Manual de usuario

*Versión 5.5.5 · © 2026 Manuel - EA7JRS · GPL-3.0-or-later · [English](MANUAL_EN.md) · [Guía rápida](QUICKSTART_ES.md)*

## Índice

1. [Qué es](#1-qué-es)
2. [Placas](#2-placas)
3. [Instalación del firmware](#3-instalación-del-firmware)
4. [Primera puesta en marcha](#4-primera-puesta-en-marcha)
5. [Conexión del rotor](#5-conexión-del-rotor)
6. [Calibración y ajuste del control](#6-calibración-y-ajuste-del-control)
7. [WebUI](#7-webui)
8. [Pantalla táctil](#8-pantalla-táctil)
9. [App Android](#9-app-android)
10. [Tracker APRS LoRa+](#10-tracker-aprs-lora)
11. [Programas con Hamlib y PC](#11-programas-con-hamlib-y-pc)
12. [Emisora y receptor SDR (CAT)](#12-emisora-y-receptor-sdr-cat)
13. [Control por mensajes APRS (LoRa)](#13-control-por-mensajes-aprs-lora)
14. [Raspberry Pi](#14-raspberry-pi)
15. [Seguridad](#15-seguridad)
16. [Actualizaciones y LED](#16-actualizaciones-y-led)
17. [Problemas frecuentes](#17-problemas-frecuentes)
18. [Referencia](#18-referencia)
19. [Red local, rumbo y hora](#19-red-local-rumbo-y-hora)
20. [Sol, luna, declinación y Beaufort](#20-sol-luna-declinación-y-beaufort)

---

## 1. Qué es

**APRS LoRa+ Rotor** es un controlador de rotores de antena compatible con **Hamlib**. Forma parte del ecosistema APRS LoRa+ junto con el tracker y la app Android, y se puede manejar desde:

- el **tracker APRS LoRa+**: sigue satélites, estaciones APRS (también en movimiento) y balizas CW;
- la **app Android APRS LoRa+**, por Bluetooth (BLE) o WiFi;
- su **WebUI** en cualquier navegador;
- su propia **pantalla táctil**, en las placas Waveshare;
- **cualquier programa con Hamlib**: GPredict, Look4Sat, PstRotator, CSN S.A.T…;
- un **PC por USB**, donde se presenta como un controlador GS-232B, EasyComm II o Rot2Prog;
- **mensajes APRS por LoRa**, desde cualquier estación autorizada.

Puede mover el rotor de dos maneras:

- **Control directo**: la placa sustituye al ordenador del mando. Activa los relés o transistores de giro y lee la posición del potenciómetro del rotor.
- **Pasarela serie**: la placa habla con un controlador comercial (Yaesu GS-232A/B, SPID Rot2Prog / MD-01 / MD-02, EasyComm II: K3NG, SatNOGS, ERC…) o controladores con encóder en un bus RS485 con direcciones.

En la **Raspberry Pi** el rotor lo maneja el `rotctld` de Hamlib, así que sirve **cualquier rotor que Hamlib conozca**.

## 2. Placas

| | ESP32 | ESP32-S3 | ESP32-C5 LCD 3,5" | ESP32-S3 AMOLED 2,41" | ESP32-S3 LCD 7" | Pico 2 W | Pico 2 | Raspberry Pi |
|---|---|---|---|---| --- |---|---|---|
| Control directo | ✔ | ✔ | relés + 1 ADC (o ADS1115) | ✔ | relés PCF8574 (I2C) + 1 ADC (o ADS1115) | ✔ | ✔ | — |
| Pasarela serie | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | cualquier modelo de Hamlib |
| WiFi (rotctld, JSON, WebUI) | ✔ | ✔ | ✔ (2,4 y 5 GHz) | ✔ | ✔ | ✔ | — | ✔ |
| BLE para la app (se puede apagar en ⚙ > Conectividad) | ✔ | ✔ | ✔ | ✔ | ✔ | pendiente | — | ✔ |
| Muestra el objetivo seguido desde la app (WebUI y pantalla) | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | — | ✔ |
| Bluetooth SPP (GS-232) para el tracker | ✔ | — | — | — | — | ✔ | — | ✔ |
| LoRa APRS | módulo externo | módulo externo | — | — | — | HAT SX1262 | HAT SX1262 | TNC KISS |
| Pantalla táctil | — | — | ✔ vertical | ✔ apaisada | ✔ apaisada 7" | — | — | — |
| USB como controlador | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | USB gadget (Zero 2 W) |
| Actualización por la WebUI | placas de 8 MB | ✔ | ✔ | ✔ | ✔ | ✔ | — | ✔ (tarjeta «Actualización»: buscar, avisar, manual o automática con franja horaria; o `git pull` + `install.sh`) |

Entornos de PlatformIO: `esp32dev`, `esp32s3`, `waveshare_c5_lcd35`, `waveshare_s3_amoled241`, `waveshare_s3_lcd7b`, `waveshare_s3_lcd7`, `pico2w`, `pico2`.

## 3. Instalación del firmware

### Instalador web (recomendado)

1. Abre **https://ea7jrs.github.io/APRS-LoRa-Plus/install/** en Chrome o Edge (necesitan Web Serial).
2. Elige **Rotor** y tu placa, conéctala por USB y pulsa **Instalar**. El instalador reconoce la placa conectada y la versión que lleva.
3. **Pico 2 / Pico 2 W**: descarga el fichero `.uf2`, conecta la placa con el botón **BOOTSEL** pulsado y copia el fichero a la unidad que aparece.

### PlatformIO

```sh
cd firmware
pio run -e esp32s3 -t upload        # o esp32dev, waveshare_c5_lcd35, waveshare_s3_amoled241, waveshare_s3_lcd7b, waveshare_s3_lcd7, pico2w, pico2
```

### Raspberry Pi

Ver el [apartado 14](#14-raspberry-pi).

## 4. Primera puesta en marcha

1. Al arrancar por primera vez, la placa abre la WiFi **APRS-Rotor** (contraseña `aprsrotor`).
2. Conéctate a ella y abre **http://192.168.4.1/**. Usuario `admin`, contraseña = el PIN (`123456`).
3. En la WebUI, categoría **Conectividad**: *Buscar redes*, elige la de casa, escribe la contraseña y pulsa **Guardar** (arriba a la derecha). En **Estación** pon el nombre, el indicativo con SSID (`EA7JRS-12`) y **cambia el PIN**; en **Rotor**, cómo se mueve la antena. Todo con un solo **Guardar**: la caja se reinicia y aplica los cambios.
4. Tras reiniciar, la caja está en tu red y la WebUI en **http://aprs-rotor.local/** (el nombre en minúsculas y sin espacios; también aparece así en el router) o en la IP que le dé el router. La pantalla la muestra en *⚙ > Información* (fila IP).

Si la placa no entra en tu WiFi en 30 s, abre el punto de acceso de rescate **APRS-Rotor** para que puedas corregirlo, y **sigue buscando la red de casa**: cuando vuelve (por ejemplo, el router arranca más tarde tras un corte de luz), entra en ella y apaga el punto de acceso.

Todas las opciones están en [CONFIG.md](CONFIG.md). La configuración se guarda en la placa (`/rotor_conf.json`), y la app y la WebUI la leen y la escriben entera.

## 5. Conexión del rotor

> ⚠️ Las placas trabajan a **3,3 V**. Ninguna entrada puede recibir más: usa divisores de tensión, y transistores u optoacopladores para las salidas. Las líneas del mando y de los motores nunca van directas a un pin.

### 5.1 Pines por defecto

| Placa | AZ CW | AZ CCW | EL UP | EL DOWN | ADC AZ | ADC EL | I2C (ADS1115) | UART pasarela RX/TX |
|---|---|---|---|---|---|---|---|---|
| ESP32 DevKit | 25 | 26 | 27 | 14 | 34 | 35 | 21 / 22 | 16 / 17 |
| ESP32-S3 DevKitC-1 | 4 | 5 | 6 | 7 | 1 | 2 | 8 / 9 | 18 / 17 |
| ESP32-C5-Touch-LCD-3.5 | EXIO8 | EXIO9 | EXIO10 | EXIO11 | EXIO_ADC | ADS1115 | 27 / 26 | 12 / 11 |
| ESP32-S3-Touch-AMOLED-2.41 | 38 | 39 | 40 | 41 | 1 | 7 | 47 / 48 | 44 / 43 |
| ESP32-S3-Touch-LCD-7B | PCF8574 P0 (120) | P1 (121) | P2 (122) | P3 (123) | GPIO6 (Sensor) | ADS1115 | 8 / 9 | 44 / 43 |
| ESP32-S3-Touch-LCD-7 | — (pasarela) | — | — | — | GPIO6 (Sensor) | ADS1115 | 8 / 9 | 44 / 43; RS485 16 / 15 |
| Pico 2 W / Pico 2 | GP6 | GP7 | GP8 | GP9 | GP26 | GP27 | GP4 / GP5 | GP1 / GP0 |

Todos se cambian en la configuración; `-1` significa sin usar. En el ESP32, usa solo pines del ADC1, porque el ADC2 no funciona con la WiFi encendida. Las placas con pantalla tienen su propia hoja: [WAVESHARE_C5_LCD35.md](WAVESHARE_C5_LCD35.md), [WAVESHARE_S3_AMOLED241.md](WAVESHARE_S3_AMOLED241.md) y [WAVESHARE_S3_LCD7B.md](WAVESHARE_S3_LCD7B.md). En la de 7" los relés van por una placa PCF8574 en el I2C (pines 120-127, activan con 0: `direct.activeHigh: false`).

### 5.2 Control directo: Yaesu G-5500 por el DIN de 8 pines

Conector «EXTERNAL CONTROL» de la parte trasera del mando:

| Pin DIN | Función | A la placa |
|---|---|---|
| 6 | 2-4,5 V = acimut 0-450° | divisor → ADC AZ |
| 1 | 2-4,5 V = elevación 0-180° | divisor → ADC EL |
| 2 | a masa = CW | transistor de AZ CW |
| 4 | a masa = CCW | transistor de AZ CCW |
| 3 | a masa = UP | transistor de EL UP |
| 5 | a masa = DOWN | transistor de EL DOWN |
| 8 | masa común | GND |

- **Posición**: en cada salida, un divisor de 10 kΩ (arriba) y 18 kΩ (abajo), con 100 nF a masa en la entrada del ADC. Los valores por defecto ya cuentan con este divisor.
- **Giro**: un NPN (BC547 / 2N2222, con 2,2 kΩ en la base y 10 kΩ de la base a masa) o un ULN2003 por línea. El colector va al pin del DIN y el emisor a masa. Con optoacopladores (PC817) las dos masas quedan aisladas.
- El G-5500 necesita una pausa antes de invertir el giro (`reverseMs` 1200).

### 5.3 Otros rotores con control directo

- **Un solo eje** (G-450, G-650, G-1000DXC…): `direct.elEnabled: false`.
- **Velocidad variable** (serie DXC, G-2800): pin en `pinPwm`, con un filtro RC hacia la entrada de velocidad del mando.
- **Hy-Gain con freno** (Ham-IV, T2X): relé del freno en `brakePin` y `brakeMs` de 2000 a 3000.
- **Motor de continua con puente H** (BTS7960, L298N, DRV8871): `outMode: 1`, con arranque suave (`rampMs`) y frenada progresiva (`slowZone`, `minSpeed`).
- **ADS1115** (16 bits por I2C): `sensor: 1` y el canal en `adsCh`.
- **Sin sensor** (`sensor: 2`): solo movimiento manual, que se para solo a los 90 s.

### 5.4 Pasarela serie

UART de la placa → controlador. Con RS-232, pon un MAX3232 a 3,3 V; con TTL de 5 V, un divisor en el RX.

| Controlador | `serial.proto` | Velocidad |
|---|---|---|
| Yaesu GS-232A | 0 | 9600 |
| Yaesu GS-232B, K3NG en modo Yaesu | 1 | 9600 |
| EasyComm II (K3NG, SatNOGS, ERC) | 2 | 9600 / 19200 |
| SPID Rot2Prog, MD-01, MD-02 | 3 | 600 / 460800 |
| Bus RS485 con direcciones (un controlador por eje; `serial.busId`, `azId`, `elId`) | 4 | 115200 |

`serial.hasEl: false` en rotores solo de acimut. `minAz`, `maxAz` y `maxEl` son los límites que se anuncian a Hamlib.

**Por RS485** (dos hilos, semidúplex): GS-232A/B, EasyComm II y Rot2Prog con `serial.rs485: true` (una trama cada vez, la siguiente tras la respuesta) y un convertidor RS485 ↔ RS232 / TTL en el controlador. Con un transceptor sin conmutación automática, su DE / RE en `serial.de` (solo ESP32). En la LCD-7 / 7B: `serial.rx` 16 / `tx` 15, y el conector UART queda para el CAT.

Más detalles en [HARDWARE.md](HARDWARE.md).

## 6. Calibración y ajuste del control

### Calibración de dos puntos

Desde la WebUI (*Calibración*) o la app (*Rotor* → calibración):

1. Lleva el rotor con los botones a un extremo conocido (por ejemplo 0°), escribe los grados y pulsa **Punto A aquí**.
2. Llévalo al otro extremo (por ejemplo 450° o 180°) y pulsa **Punto B aquí**.
3. **Corregir desfase**: si solo está desviado unos grados, escribe dónde apunta realmente y púlsalo.

La lectura en bruto (milivoltios o cuentas) se muestra junto a la posición.

### Ajustes de cada eje (`direct.az`, `direct.el`)

| Ajuste | Por defecto | Para qué |
|---|---|---|
| `min` / `max` | 0 / 450 (AZ), 0 / 180 (EL) | rango mecánico; con tope al sur, -180 / 180 |
| `deadband` | 1,0° | para cuando el error es menor |
| `restart` | 2,0° | vuelve a moverse si el error supera esto (evita oscilar) |
| `slowZone`, `minSpeed`, `maxSpeed` | 10°, 0,35, 1 | frenada cerca del objetivo (PWM) |
| `rampMs` | 600 | arranque suave |
| `reverseMs` | 1200 | pausa antes de invertir |
| `stallMs` / `stallDeg` | 5000 / 1,0 | atasco: si no avanza, para y da fallo |
| `limitMargin` | 0,5° | para antes del tope |
| `filter` | 0,35 | filtro de la lectura (1 = sin filtro) |

**Solape (rotores de 450°)**: si se pide un rumbo de 0 a 360°, el control elige el giro más corto que no pase por los topes. Con `reportMech: true`, el rotor devuelve el acimut mecánico (más de 360 en la zona de solape).

## 7. WebUI

En `http://aprs-rotor.local/` o la IP (placas) o en `http://IP:8080/` (Raspberry Pi). Usuario `admin`, contraseña = PIN (o `net.webPass`). La misma página en las placas y en la Raspberry, con el diseño de la WebUI del tracker: las **categorías** van en una columna a la izquierda que se abre con la **rueda dentada ⚙** de la cabecera y se recoge sola a los 10 s sin tocarla (o con Esc), y un solo botón **Guardar** en la cabecera. Cada categoría muestra solo lo que tiene el equipo (en la Raspberry no salen los pines; en las placas no salen Hamlib ni los motores paso a paso).

**Mando** (como la pantalla y su menú ⚙):

| Categoría | Qué hace |
|---|---|
| **Panel** | como la pantalla: esfera con **Az** y **El** en sus esquinas de abajo, columna derecha con las tarjetas **GPS**, **Objetivo** y el estado y, debajo, las tarjetas **Ir a** (Az / El, **Ir** y **Borrar fallo**) y **Seguir**: **Sol** / **Luna** (en la Raspberry, también **🛰 SAT** y **📡 H1**) o **Dejar de seguir**; botones **CCW · STOP · CW · DOWN · PARK · UP** (mover mientras se mantienen); con emisora, una tarjeta **Radio (CAT)** con la frecuencia, el modo, la banda, el S-meter, − / + y los modos (*Abrir* lleva a la página entera) |
| **Radio (CAT)** | (con emisora) frecuencia, paso, modos, A/B, PTT, Doppler, S-meter y bandas; con Hamlib, **mandos de la emisora** (potencia, AF / RF, silenciador, AGC, preamplificador, atenuador, NB / NR, notch, RIT / XIT, repetidor y medidores de TX; ver [CAT.md](CAT.md)) |
| **Memorias** | memorias de la emisora, *split*, tono CTCSS y filtro |
| **Antena** | barrido de señal 360°, auto-pico e IBP; en la Raspberry, perfil de la antena, calibración de ganancia, Inmarsat, modelo de apuntado y StallGuard |

**Ajustes** (se cambian y se guardan todos juntos con **Guardar**; lo cambiado se marca y el botón dice cuántos cambios hay; al guardar, la caja se reinicia y la página vuelve sola):

| Categoría | Qué hay |
|---|---|
| **Ajustes** | **Pantalla** (brillo, atenuar, tema auto / claro / oscuro; se aplican al momento, sin reiniciar) y **Reiniciar** |
| **Estación** | nombre, indicativo, latitud / longitud fijas, PIN, comentario de la baliza y LED; mando por APRS (tocall, ruta, permitidos, TOTP, baliza), globos (HAB), clave de aprs.fi y la radio LoRa (chip, frecuencia, pines) |
| **Conectividad** | estado de la WiFi (red, señal, IP y nombre `.local`), **WiFi** (modo, *Buscar redes*, contraseñas, NTP), **Bluetooth** (BLE / SPP), puertos de rotctld / JSON / WebUI, usuario de la WebUI y protocolos del USB y del SPP |
| **Rotor** | control directo, pasarela serie (controlador, UART, RS485, bus) o rotctld de otra caja; en la Raspberry, el modelo de Hamlib; aparcar y seguimiento del cielo |
| **Motores** | (Raspberry) motores paso a paso: general (gpiochip, ENABLE, micropasos por software, búsqueda al arrancar, topes) y, por eje (acimut, elevación, inclinación), pines, sentido, pasos, micropasos, reducción, velocidad, aceleración, finales de carrera, **encoder AS5600** y **TMC2209** |
| **Cielo y satélites** | (Raspberry) datos de satélites (TLE, refresco, AMSAT), **punto a punto**, **barrido por deriva H1**, **auto-pico con el SDR**, Inmarsat y modelo de apuntado |
| **Control directo** | (placas) salidas, I2C, ADS1115, placa de relés y, por eje, pines, sensor, topes, velocidades, rampas, atasco y calibración |
| **Calibración** | lectura en bruto, puntos A / B y corregir el desfase |
| **Emisora (CAT)** | protocolo, UART o equipo en red, CI-V, PTT, Doppler y rigctld |
| **GPS** | u-blox en un conector (placas) o gpsd (Raspberry), static hold y filtro de equipo parado; formato de coordenadas y unidades (en el navegador) |
| **Red local** | NMEA 0183 / gpsd / Signal K, UDP, OpenWeatherMap, rumbo y declinación |
| **Viento** | protección por viento y anemómetro |
| **Sensores** | IMU de la placa (C5, AMOLED), CAN NMEA 2000 (LCD-7 / 7B) y compensación de actitud |
| **microSD** | registro de movimientos (placas con microSD) |
| **Avanzado** | **Actualizar desde la red** (placas con WiFi y segunda ranura, todas las de pantalla: *Buscar actualización* mira la última versión publicada para la placa en el instalador web y *Instalar* la baja, comprueba su SHA-256, la graba y reinicia; necesita la red de casa con internet), el JSON entero (*Leer*, *Guardar y reiniciar*), **Actualizar firmware** con un `firmware.bin` (placas) o **Actualizar software** (Raspberry) |

**Información**: los datos de *⚙ > Información* de la pantalla (placa, mando, red, puertos, reloj, microSD, batería, sensores, CAN…) y **Acerca de** con el donativo.

**Rotor + CAT** (en *Mando*, con emisora): pantalla dividida con la esfera, los botones del rotor e *Ir a* a la izquierda y la radio (frecuencia, S-meter, modos, mandos y bandas) a la derecha; en vertical, arriba y abajo. Ocupa toda la ventana del navegador. El botón **⛶** de la cabecera, en todas las páginas, pasa la WebUI a **pantalla completa** (otra vez o Esc para salir). El Safari del iPhone no lo permite: allí, *Compartir > Añadir a pantalla de inicio* y abrirla desde ese icono, sin barras.

Botón **◐** de la cabecera: **Automático** (día / noche por el orto y el ocaso en tu posición; sin posición, de 7 a 19 h), **Claro**, **Oscuro**, **Nocturno (rojo)**, **Táctico (verde)** o **Táctico (azul)** (toda la página, también la esfera, en un solo color y con poca luz para no perder la visión nocturna); se recuerda en el navegador.

### 7.1 GPS y compensación de actitud en las pantallas ESP32

Las placas ESP32 con pantalla (no solo la Raspberry Pi) tienen ya las mismas funciones de posición y plataforma móvil:

- **GPS**: en la categoría **GPS** del menú ⚙, dos vías. *En red*: la posición de un **gpsd** o un flujo **NMEA** (configurado en la red local) pasa por el filtro de equipo parado. *Local*: un receptor **u-blox conectado a un conector de la placa** (NMEA por un **UART** libre de la pasarela serie y del CAT; elige UART 1 o 2 y los GPIO RX / TX). Al arrancar, con TX conectado, la placa le manda su **static hold** por UBX según el chip: `m8` (u-blox 8, Uputronics), `m10` (MAX-M10S) o `x20` (ZED-X20P). El **filtro de equipo parado** (histéresis de velocidad, como en la Pi) congela la posición mientras no te mueves, y la tarjeta de estado muestra «fijo».
- **Compensación de actitud**: la capa `att` transforma el az/el del objetivo al marco inclinado del rotor cuando la plataforma escora o cabecea, o el mástil gira con el viento (datos de una IMU por la orden `att`; tara `att zero` para el cero del montaje). Igual que en la Raspberry Pi. Ver [ATTITUDE.md](ATTITUDE.md) y [CONFIG.md](CONFIG.md).

## 8. Pantalla táctil

Placas **Waveshare ESP32-C5-Touch-LCD-3.5** (vertical), **ESP32-S3-Touch-AMOLED-2.41**, **ESP32-S3-Touch-LCD-7B** y **ESP32-S3-Touch-LCD-7** (apaisadas; en la LCD-7 la luz solo se enciende o se apaga).

- **Brújula** (la misma esfera que la WebUI, la app Android, APRS LoRa+ Display y sat-aprs): marcas cada 5° y números cada 30°, N en rojo; aguja azul con contrapeso = posición; índice ámbar en el borde y línea de puntos = objetivo; borde rojo = zona entre los topes (si no es una vuelta entera); arco naranja = zona de solape.
- **Lecturas en las esquinas de abajo** de la esfera (como la WebUI): **Az** a la izquierda y **El** a la derecha, con la etiqueta encima del valor, dos decimales y el grado pequeño arriba. La esfera, centrada en su hueco y lo más grande que cabe.
- **Tarjetas** (apaisadas, a la derecha, como la WebUI de la Raspberry): **GPS** (receptor u-blox de la placa o posición de la red: estado, satélites, latitud, longitud, altitud y locator; sin GPS, la posición fija) y **Objetivo** (lo que se sigue —Sol, Luna o fijado— con su Az / El); debajo, el estado (moviendo, viento, APRS o el fallo). En la vertical, el estado va debajo de la esfera.
- **Cabecera**: **◐** cambia entre auto (claro de orto a ocaso en la posición de la caja), claro y oscuro (`lcd.mode` 0 / 1 / 2; el oscuro con la paleta de la app); **⚙** abre el menú (**Ajustes**, **Información** y, con emisora, **Radio (CAT)**; × vuelve atrás).
- **Botones**: **CCW · STOP · CW · DOWN · PARK · UP**. Los de movimiento mueven mientras se mantienen pulsados.
- **Apuntar**: mantén la brújula pulsada medio segundo, arrastra hasta el rumbo (aguja verde) y suelta. Un toque corto no mueve nada.
- **Fallo**: aparece en rojo; tócalo para borrarlo.
- **CAT** (botón de la cabecera, con `cat.proto`): frecuencia, − / paso / +, LSB · USB · CW · FM · AM · DIG, *Seguir* (Doppler), A / B y PTT manteniendo pulsado. El tono CTCSS se ve junto al nombre de la emisora. El **S-meter** es el de la app Android: 9 segmentos S y 6 sobre S9 (+10 … +60 dB) con los colores IARU (verde-azul, amarillo, naranja en S9, rojo), los apagados tenues, escala 1 3 5 7 9 / +20 +40 +60 y la lectura («S7», «S9+20») del color del último segmento; «S—» sin dato.
- **⚙ > Ajustes**: brillo (−/+), atenuar sin tocar (Nunca / 1 / 5 / 15 min, `lcd.dimS`; en la AMOLED se apaga) y **Reiniciar** (mantener pulsado 1,5 s). Se guarda al momento.
- **⚙ > Conectividad** (como en la WebUI): WiFi (red y señal), IP con el nombre `.local` y **Bluetooth** (Apagado / BLE / SPP según la placa, `bt.mode`; se aplica al reiniciar y lo avisa en amarillo). El tema auto / claro / oscuro sigue en el botón ◐ de la cabecera.
- **⚙ > Información**: nombre, indicativo, placa, WiFi, IP, puertos, Bluetooth, tiempo encendida, **reloj** (quién puso la hora: GPS, NTP o RTC, y hace cuánto), microSD (LCD-7 / 7B: espacio libre y líneas del registro) y **Acerca de** con el QR del donativo (paypal.me/ea7jrs; tocarlo lo amplía, otro toque vuelve).
- **Reloj de la placa (RTC)**: la ESP32-C5-Touch-LCD-3.5 y la AMOLED de 2,41" llevan un PCF85063. Al arrancar se toma la hora de él (sin red ni GPS el tema automático, el sol, la luna y los registros ya tienen fecha); cuando el GPS o el NTP ponen la hora, se guarda en él (al cambiar y como mucho una vez por hora). Es la última fuente: GPS > NTP > RTC. La LCD-7 y la 7B no tienen RTC.
- **Colores**: en oscuro, la paleta de la app Android (la misma que APRS LoRa+ Display); en claro, la de la WebUI. El menú y los ajustes son listas compactas; los mismos ajustes están en la WebUI (Ajustes).
- **Brillo y apagado**: `lcd.bright` y `lcd.dimS`. La LCD se atenúa; la AMOLED se apaga para que no queden marcas. El primer toque solo la enciende.

## 9. App Android

Pestaña **Rotor** de la app APRS LoRa+:

1. **Conectar**: *Scan for rotor boxes* (BLE) o *Address* = `APRS-Rotor.local` / IP (WiFi, puerto 4534).
2. **PIN**: el de la caja (`pin`). Sin PIN correcto solo se puede consultar.
3. **Mando**: brújula, ir a, mover manteniendo pulsado, STOP, Park, *Clear fault*.
4. **Follow**: la caja sigue
   - la puntería del tracker (satélite, GO TO, objetivo fijo…);
   - una estación APRS de la lista del tracker, una concreta o la última que pase el filtro, con estimación si se mueve;
   - una baliza CW con locator (`VVV DE ED7YAA IM76HR`), del decodificador del tracker o del móvil.

   Los ángulos se calculan desde el GNSS del tracker.
5. **Radio (CAT)**: frecuencia, paso, modos, A/B, *split*, tono CTCSS, S-meter (la misma barra que la pantalla y la WebUI), PTT y Doppler del satélite del tracker ([apartado 12](#12-emisora-y-receptor-sdr-cat)).
6. **Calibración** (Point A / Point B / Offset), **configuración** completa (*Read*, *Save and restart*) y *Restart the rotor box*.
7. **Viento**: con el tiempo de internet de la app activado (*Sensors > Internet weather*, OpenWeatherMap o IQAir) la app manda el viento a la caja; con `wind.on: true` la caja aparca y bloquea el rotor con rachas de `wind.park` m/s o más (ver [apartado 15](#15-seguridad)).

No dejes que el tracker mueva el mismo rotor a la vez por WiFi o SPP: elige una sola vía.

## 10. Tracker APRS LoRa+

En la WebUI del tracker, **Antenna rotor**:

| Enlace | Rotor | Tracker |
|---|---|---|
| WiFi (rotctld) | `net.rotctld` activado (puerto 4533) | *Transport* = TCP, *Host* = `APRS-Rotor.local` o IP, *Port* = 4533 |
| Bluetooth SPP (tracker con ESP32 original) | `bt.mode: 2`, `bt.sppProto: 1` | *Transport* = Bluetooth SPP, *BT name* = nombre del rotor |
| App como puente | `bt.mode: 1` | *Send the rot event*; la app reenvía con *Follow* |

Qué sigue (*What the rotor follows*):

- **Satélite** del modo SAT, desde unos segundos antes del AOS hasta el LOS.
- **Estación con GO TO**, con su posición actualizada cada vez que se oye.
- **Objetivo fijo** (repetidor, baliza…).
- **Última estación APRS oída** (LoRa o FSK), con filtro de indicativos y antigüedad máxima.
- **Última baliza CW con locator** (modo MORSE, escucha CW).
- **GPredict a través del tracker**.

**Estaciones en movimiento**: el rotor apunta a la posición **estimada ahora**, calculada con la velocidad y el rumbo de su última posición durante el tiempo transcurrido (300 s como máximo). El nombre lleva `~` mientras es estimada.

## 11. Programas con Hamlib y PC

- **Por WiFi**: en GPredict, Look4Sat, PstRotator…, Hamlib «NET rotctl» (modelo 2) con `IP:4533`. Admite hasta 4 clientes a la vez. Prueba: `rotctl -m 2 -r APRS-Rotor.local:4533 p`.
- **Por USB**: la placa se presenta como un controlador según `usb.proto` (GS-232B por defecto): `rotctl -m 603 -r /dev/ttyUSB0`, `-m 202` (EasyComm II) o `-m 901` (Rot2Prog). Con `usb.proto: 5`, el USB saca el registro de depuración.
- **Más apps**: SatDump (en red), SkyRoof (con un `rotctld.exe -m 2` local que reenvía a la Pi) y el acceso desde fuera por VPN están en la guía [CONTROL_REMOTO.md](CONTROL_REMOTO.md).

## 12. Emisora y receptor SDR (CAT)

La caja maneja también una emisora o un receptor SDR: frecuencia, modo, VFO A/B, *split*, S-meter, tono CTCSS, PTT y Doppler de satélites. Detalles, conexiones y modelos en [CAT.md](CAT.md).

| `cat.proto` | Equipos | Enlace |
|---|---|---|
| 1 Icom CI-V | IC-705, IC-7300, IC-7610, IC-9700, IC-910… (`cat.civ` = dirección: A2 IC-9700, 94 IC-7300, A4 IC-705) | UART |
| 2 Yaesu | FT-991/A, FT-710, FTDX10, FTDX101, FT-891 | UART |
| 3 Yaesu 5 bytes | FT-817/818, FT-857, FT-897 | UART |
| 4 Kenwood / Elecraft | TS-2000, TS-480, TS-590, TS-890, K3, KX2, KX3, QMX | UART |
| 5 SDRconnect | **SDRplay RSPdx-R2** y demás RSP (API WebSocket, puerto 5454) | WiFi |
| 6 rigctl | SDR++ (4532), gqrx (7356), otro rigctld | WiFi |

En la Raspberry Pi, `cat.type: "hamlib"` usa el `rigctld` real de Hamlib con cualquier emisora (`cat.model` = número de `rigctl -l`).

1. **Conecta** la emisora a `cat.rx` / `cat.tx` (3,3 V; con RS-232 pon un MAX3232; CI-V con su interfaz TTL). Masa común.
2. **Configura** `cat.proto`, `cat.baud` (el de la emisora), `cat.civ` (Icom) y `cat.model` (nombre que se ve). Para SDRconnect o rigctl: `cat.host` y `cat.port`.
3. **Usa**: botón **CAT** de la pantalla táctil, tarjeta *CAT* de la WebUI, *Rotor > Radio (CAT)* en la app, o **rigctld** de la caja (puerto 4532) desde GPredict, WSJT-X…
4. **Satélites**: con el tracker en modo SAT, la app manda a la caja el transmisor elegido y la velocidad radial; la caja corrige el Doppler de bajada (y de subida), y al cambiar de satélite pone el modo, el *split* y el tono CTCSS (el que se escriba o el de la descripción del transmisor). GPredict puede hacerlo directamente con el rigctld de la caja.

**Escuchar** (Raspberry / Linux, receptor por SDRconnect): el botón *Escuchar* de Radio (CAT) trae el sonido del receptor al navegador, con volumen e indicador de nivel; solo se pide mientras alguien escucha. Detalle en [CAT.md](CAT.md).

**Descodificador** (Raspberry / Linux): la tarjeta *Descodificador* de Radio (CAT) pasa a texto lo que se recibe en CW, RTTY y BPSK31 / 63; se toca la señal en su cascada para poner el tono. Solo recibe.

**Balizas** (Raspberry / Linux): la tarjeta *Balizas* de Radio (CAT) lista lo oído en FT8, FT4, WSPR y FST4W, y las balizas de telegrafía que se identifican con «DE» (con el descodificador en CW): hora, modo, señal, frecuencia, mensaje y, con locator, distancia y rumbo, con *Apuntar* para girar el rotor hacia la estación. El receptor ha de estar en USB con el dial en la frecuencia de la banda, y el equipo con la hora bien puesta. Los descodificadores los compila el instalador; si faltan, el modo sale como «sin instalar». Solo recibe. Detalles en [CAT.md](CAT.md).

**PTT**: apagado por defecto (`cat.ptt: false`). Activado, solo emite mientras se mantiene pulsado y se suelta solo a los `cat.pttMaxS` segundos. Los receptores (SDRconnect, SDR++) no tienen PTT.

**Bandas y memorias**: cada banda de aficionado (160 m … 23 cm) recuerda su última frecuencia y modo; al volver a ella, se pone lo que había (`cat.bands`). Hasta **20 memorias** con nombre, frecuencia, modo, subida (*split*) y tono CTCSS (`cat.mem`). En la pantalla: tocar la frecuencia abre el **teclado** (MHz) con los botones de banda; *⚙ > Memorias* tiene la lista (tocar = sintonizar; *Borrar*), *Guardar*, *Split*, el **tono CTCSS** (− / +, la tabla de 50) y el **filtro** (SDRconnect). En la WebUI y la app, lo mismo (órdenes `catset` `band` / `bw` y `mem`).

**Raspberry / Linux con Hamlib**: la emisora se elige de la lista del Hamlib instalado (buscador en *Emisora (CAT)*), y *Radio (CAT)* tiene además **Funciones de la emisora**: texto en CW, memorias propias, escaneo, encendido y, con el FT-891, memorias del manipulador y mensajes de voz. Detalle en [CAT.md](CAT.md#funciones-de-la-emisora-hamlib).

**Antena** (*⚙ > Antena* en la pantalla, tarjeta CAT de la WebUI):
- **Barrido de señal**: el rotor gira (de serie 0-355° en pasos de 5°), espera en cada punto a que se asiente, mide el S-meter (`lv`, dB sobre S9) y dibuja el **diagrama polar**; al final dice el máximo (afinado con una parábola) y *Apuntar al máximo* lleva la antena allí. Con microSD, CSV en `/rotor/sweep-AAAAMMDD-HHMMSS.csv` (Raspberry: `/var/lib/aprs-lora-plus-rotor/sweeps`). Sirve para ver de dónde viene una señal o el diagrama de la antena con una baliza.
- **Auto-pico ±10°**: el mismo barrido en pasos de 2° alrededor de donde apunta, y termina en el máximo (orden `peak`). En la Raspberry con sonda del SDR (`peak.host`) usa esa en su lugar.
- **Balizas IBP** del NCDXF / IARU: con la emisora en 14.100, 18.110, 21.150, 24.930 o 28.200 MHz, el rotor apunta cada 10 s a la baliza que está emitiendo (18 balizas, ciclo de 3 min), por el camino **corto** o **largo** (`track` `ibp`). La pantalla y la WebUI dicen cuál es, dónde está, la distancia y los segundos que le quedan.

## 13. Control por mensajes APRS (LoRa)

En placas con módulo LoRa (ESP32 / ESP32-S3 con módulo externo, Pico con el HAT SX1262) o en la Raspberry Pi con un TNC KISS. Frecuencia por defecto: 433,775 MHz, SF12, BW 125 kHz, CR 4/5 (`lora.*`).

Manda un mensaje APRS al indicativo del rotor (`aprs.call`):

| Mensaje | Hace |
|---|---|
| `P 123 45` / `AZ 123 EL 45` | ir a acimut 123°, elevación 45° |
| `P 123` | solo acimut |
| `PARK` / `STOP` | reposo / parar |
| `?` | posición actual |
| `HELP` | lista de órdenes |

- **Quién puede mandar**: los indicativos de `aprs.allow`. `EA7JRS` vale para cualquier SSID; con la lista vacía, solo el indicativo base del rotor.
- **Código TOTP** (opcional, `aprs.totp`): secreto en base32 de cualquier app de autenticación. Se añade al final: `P 123 45 492039`. No se puede reutilizar y necesita la hora (NTP).
- **Respuestas**: `ack` y `GO AZ 123 EL 45`, `… OK`, `… MOVING` o `ERR …`.
- **Baliza de estado** cada `aprs.beaconMin` minutos.

LoRa APRS es lento: no sirve para seguir satélites. Más detalles en [APRS_CONTROL.md](APRS_CONTROL.md).

## 14. Raspberry Pi

Con tu usuario normal, no como `root`: solo llevan `sudo` las órdenes que lo necesitan.

```sh
sudo mkdir -p /opt/APRS-LoRa-Plus-Rotor && sudo chown "$USER" /opt/APRS-LoRa-Plus-Rotor
git clone https://github.com/EA7JRS/APRS-LoRa-Plus-Rotor /opt/APRS-LoRa-Plus-Rotor
cd /opt/APRS-LoRa-Plus-Rotor
sudo raspberrypi/install.sh    # Zero 2 W como GS-232B por USB para el PC: sudo raspberrypi/install.sh --gadget
```

Se instala con tu usuario normal y `sudo`, no desde una sesión de root (`su -`, `sudo -i`); `install.sh` avisa si se lanza así. El código queda en `/opt/APRS-LoRa-Plus-Rotor` y el programa instalado en `/opt/aprs-lora-plus-rotor` (en minúsculas: es otra carpeta); la configuración, en `/etc/aprs-lora-plus-rotor`, no se pisa. Al acabar, el instalador dice la dirección de la WebUI con su puerto. Paso a paso, actualización y fallos corrientes: [RASPBERRY_PI.md](RASPBERRY_PI.md#instalación).

Modelos: **Pi 3B / 3B+, 4B / 400, 5 y Zero 2 W** (Bookworm o posterior). `install.sh` detecta el modelo: en la 3B+ y la Zero 2 W el GPS va por el mini UART y no hay segundo UART para la pantalla por cable (adaptador USB-serie); en la Pi 5 el GPS va por `ttyAMA0`, la pantalla por `uart3-pi5` y su reloj propio se apaga para que mande el del Uputronics (`PI5_RTC=1` lo deja). Tabla en [RASPBERRY_PI.md](RASPBERRY_PI.md#modelos).

1. Busca tu controlador en `rotctl -l` (601 GS-232A, 603 GS-232B, 202 EasyComm II, 901 Rot2Prog, 903 MD-01/02, 1 Dummy para probar).
2. En la WebUI (`http://IP:8080`) o en `/etc/aprs-lora-plus-rotor/config.json`:
   ```json
   "hamlib": { "model": 603, "device": "/dev/serial/by-id/...", "speed": 9600 }
   ```
3. Puertos: rotctld 4533, JSON 4534, WebUI 8080. Bluetooth: BLE para la app y SPP para el tracker. APRS por un TNC KISS (`aprs.kiss` = `tcp:IP:8001` del tracker o iGate en KISS, o `serial:/dev/ttyACM0:115200`).
4. Registro: `journalctl -u aprs-lora-plus-rotor -f`.
5. **Se recupera solo**: si una parte del programa (seguimiento del cielo, emisora, TLE, GPS, red…) falla por un error, se vuelve a lanzar sola a los pocos segundos y *Información* muestra la tarea y el error. Si el programa entero se cuelga, systemd lo reinicia a los 30 s (`WatchdogSec`). La posición de los motores paso a paso y la configuración se guardan forzando la escritura en la tarjeta (un corte de luz no las deja vacías); la configuración guarda además la versión anterior en `config.json.bak`, que se usa si la principal no se puede leer.

**Sin controlador, con motores paso a paso** (Waveshare Stepper Motor HAT) y **GPS propio** (Uputronics GPS/RTC HAT):

```sh
sudo raspberrypi/install.sh --stepper --gps && sudo reboot
```

- `"driver": "stepper"`: motor 1 = acimut, motor 2 = elevación. En `stepper.az` / `stepper.el` pon los micropasos de los interruptores DIP (`micro`, de fábrica 32), la reducción (`gear`), la velocidad (`dps`) y la aceleración (`accel`). La WebUI (menú ⚙ > **Antena**) te muestra, para el micropaso elegido, la posición exacta de los DIP (D0-D2 acimut, D3-D5 elevación) y el ajuste de corriente y alimentación del HAT.
- La posición se cuenta en pasos y se guarda al parar. Se fija con **Corregir desfase** (calibración de la WebUI, *Offset* en la app) o con un final de carrera por eje (`home`, búsqueda al arrancar u orden `home`).
- **Calibrar la ganancia** (si no sabes la reducción exacta): menú ⚙ > **Antena** > *Calibrar ganancia*. Marca un punto, mueve el eje a mano a otra referencia, escribe los grados reales girados y el sistema calcula la `gear` real y la aplica (orden `calstep`). Ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Calibrar con Inmarsat**: el domo FB250+ es un terminal FleetBroadband; en *Calibrar con Inmarsat* apunta al satélite geoestacionario con el GPS, afina al máximo de su baliza y pulsa **Fijar aquí** para dejar el cero de acimut y elevación absolutos (orden `inmarsat`).
- **Fiabilidad del lazo abierto**: opcionalmente, un **encoder magnético AS5600** por eje detecta pasos perdidos (viento, hielo) y avisa o corrige la posición (`stepper.<eje>.enc`); y el **TMC2209 por UART** fija corriente, micropasos y StallGuard, con **homing sensorless** (sin final de carrera: el bloqueo del motor hace de tope). Ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Modelo de apuntado y auto-pico**: para afinar la puntería, añade varias referencias de posición conocida (Sol, Luna, Inmarsat), céntralas y pulsa *Ajustar*: corrige el desalineado mecánico del montaje y se aplica a todo el apuntado. Con una sonda de potencia del SDR, el **auto-pico** barre una rejilla y busca el máximo solo. Ver [POINTING.md](POINTING.md).
- `gps.on`: la posición del GPS manda para la baliza, el sol y la luna y la declinación; la hora con PPS va a NTPsec y el reloj del HAT la guarda sin red.
- **Posición fija con el equipo parado** (`gps.hold`, de serie encendido): el fix de un GPS baila unos metros aunque la antena no se mueva, y eso haría bailar el apuntado del sol, la luna o un satélite. El filtro congela la posición mientras estás parado y solo sigue el fix en vivo cuando te mueves de verdad (coche / barco); es el mismo filtro de velocidad del tracker (histéresis con dos umbrales, `gps.holdStart`/`gps.holdStop`, y 3 lecturas). En la tarjeta GPS de la WebUI aparece «fijo». Además, con `gps.ublox` el propio receptor hace su static hold: `m8` para el Uputronics GPS/RTC HAT (u-blox 8), `m10` para un MAX-M10S y `x20` para una ZED-X20P. Ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Los dos HAT usan el GPIO18** (STEP del motor 2 y PPS): lleva con un cable el pin 12 del Stepper HAT al pin 37 de la Pi (GPIO26) y pon `stepper.el.step: 26` (`install.sh` lo pone), o usa solo acimut.
- **Tercer eje (inclinación / cross-level)** para antenas estabilizadas como el domo Satlink FB250+: va en un driver aparte (**TMC2209**) en GPIO libres (STEP 5, DIR 6, ENABLE 23, activo bajo); de serie apagado (`stepper.x.on`). Es independiente de az/el; se manda por API / WebUI / app (orden `axis`). En **móvil** (coche / barco), con la compensación de actitud (`att.on`) y `att.level`, el eje nivela **solo** la escora (el balanceo): gira para cancelarla hasta su tope y el az/el afina el resto, así la antena sigue apuntada. Topes `stepper.minX`/`maxX` (±41,25° de serie). Ver [ATTITUDE.md](ATTITUDE.md) y [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Selector de antenas**: la misma caja mueve distintas antenas eligiendo su perfil. De serie `fb250plus` (domo FB250+, 3 ejes, micropaso 1/16) y `generic-2axis`; los tuyos en `/etc/aprs-lora-plus-rotor/antennas/`. Órdenes `antennas` (lista) y `antenna` (elegir): carga los datos mecánicos sobre `stepper` y reinicia. Ver [RASPBERRY_HATS.md](RASPBERRY_HATS.md#selector-de-antenas).
- **Radioastronomía (línea H1, 1420 MHz)**: el rotor sigue un **punto fijo del cielo** con el giro sidéreo (botón **📡 H1** de la WebUI): escribe RA/Dec (J2000) o coordenadas galácticas *l*/*b*, o elige una fuente (centro galáctico, Cygnus, Casiopea A…). Para un barrido por deriva, apunta y para el seguimiento. Solo apuntado; la recepción va en el SDR. Ver [RADIOASTRONOMIA.md](RADIOASTRONOMIA.md).
- **Antena marina Sea Tel**: con `sudo raspberrypi/install.sh --seatel` la caja maneja una antena Sea Tel por RS422 (el programa `seatel_rotctld` la presenta como rotor de Hamlib en el puerto 4543; el demonio la usa con `driver` hamlib `model` 2). Sol/Luna/satélites/H1, app y WebUI funcionan con ella. **Sin orden de parada: no es una parada de emergencia.** Ver [SEATEL.md](SEATEL.md) y el [manual](Manual_seatel_rotctld.pdf).

**Emparejar la Pi** (se pueden usar las tres a la vez):

- **Pantalla LCD-7 / LCD-7B por WiFi**: en la pantalla, `"driver": 2` y `"remote": {"host": "<IP de la Pi>", "port": 4533}`. Es cliente del rotctld de la Pi: toma sus límites, lee la posición y manda mover, parar y aparcar; sin respuesta, fallo **LINK** y vuelve a conectar sola.
- **Pantalla por cable**: `sudo raspberrypi/install.sh --link-uart` (Pi 4: `uart4`, Pi 5: `uart3-pi5`, en GPIO8 TX / GPIO9 RX; `/dev/rotor-link` como GS-232B a 9600; Pi 3 y Zero 2 W con un adaptador USB-serie de 3,3 V). Cable: TX de la pantalla (GPIO43) al pin 21 de la Pi, RX (GPIO44) al pin 24, GND al pin 25. En la pantalla, `driver` 1, `serial.proto` 1, `serial.baud` 9600.
- **App por Bluetooth**: pestaña Rotor → buscar → la Pi; Android pide vincular sin número y la app manda el PIN de la caja. No pongas `dtoverlay=disable-bt`.

Más detalles en [RASPBERRY_PI.md](RASPBERRY_PI.md) y [RASPBERRY_HATS.md](RASPBERRY_HATS.md).

## 15. Seguridad

- **Cambia el PIN** (`pin`): protege la app, la WebUI y el protocolo JSON. Si la WebUI va a ser accesible fuera de tu red, pon también `net.webPass`.
- **El rotor se protege solo**: para en los topes (`limitMargin`), da fallo si se atasca (`stallMs`) y lo apaga todo si el sensor deja de leer. Tras un fallo, una orden de posición nueva o *Borrar fallo* lo rearma.
- **Al arrancar**, los pines quedan al aire un instante: pon resistencias de 10 kΩ de la base a masa (o usa un ULN2003) para que el rotor no se mueva.
- **Viento** (`wind`): `on` (apagado por defecto), `park` (m/s de racha para aparcar, 15), `resume` (m/s para volver, 10), `hold` (minutos sin rachas fuertes, 15). Mientras está aparcado la pantalla, la WebUI y la app muestran «WIND» y el viento, y el rotor rechaza cualquier movimiento (STOP y Park sí). Sin datos nuevos sigue aparcado; *Borrar fallo* lo libera a mano hasta la siguiente racha fuerte. El dato es de internet (la estación meteorológica más cercana, cada 15 min): no sustituye a un anemómetro en la torre.
- **Anemómetro en la caja** (`wind.anemoPin`, `wind.kmhPerHz`, `wind.pullup`): uno de cazoletas con ampolla reed (cierra el contacto al pasar el imán), entre un pin de la placa y masa. La caja cuenta los impulsos y cada segundo pasa a la protección el viento medio de 2 min y la racha (la mayor media de 3 s de los últimos 2 min); el tiempo de internet de la app deja de usarse. `kmhPerHz` = km/h por impulso por segundo: 2,4 en los de las estaciones baratas (Misol, Fine Offset, SparkFun), 3,62 en el Davis 6410; si no lo sabes, compáralo con otro anemómetro: *Datos de la caja* muestra los impulsos por segundo. Conexión en [HARDWARE.md](HARDWARE.md). Un cable cortado da 0 m/s: compruébalo de vez en cuando.
- **PTT de la emisora**: apagado salvo `cat.ptt: true`; solo mientras se mantiene pulsado y con límite de tiempo (`cat.pttMaxS`).
- **APRS**: lista de indicativos y, mejor, código TOTP. El contenido viaja sin cifrar, como piden las normas de radioaficionado.
- **Raspberry / Linux**: el servicio corre como root (lo necesitan el Bluetooth, el GPIO y los puertos serie) pero encerrado por systemd (`hardening.conf`): no puede escribir en el sistema fuera de su configuración, `/var/lib/aprs-lora-plus-rotor` y `/opt`, ni cargar módulos del núcleo, cambiar el nombre del equipo o ganar privilegios. Si algo deja de funcionar con ello, se quita (ver [RASPBERRY_PI.md](RASPBERRY_PI.md#seguridad-del-servicio)).

## 16. Actualizaciones y LED

- **WebUI → Actualizar firmware** (o `http://APRS-Rotor.local/update`): sube el `firmware.bin` de la release. No está disponible en los ESP32 de 4 MB; usa el instalador web.
- **Raspberry Pi → WebUI → Acerca de → tarjeta «Actualización»** (*Buscar actualización*, aviso de versión nueva en el panel, modo manual o automático con franja horaria; *Actualizar ahora*): hace `git pull` y vuelve a lanzar `install.sh` con las opciones que usaste al instalar (conserva tu configuración y reinicia). Ya no hace falta SSH. (Sigue valiendo hacerlo a mano, con tu usuario: `cd /opt/APRS-LoRa-Plus-Rotor && git pull && sudo raspberrypi/install.sh --stepper --gps`, con las opciones que usaste. Detalle en [RASPBERRY_PI.md](RASPBERRY_PI.md#actualizar).)
- **Instalador web**: siempre vale y conserva la configuración, salvo que elijas borrar.
- **Versión**: todos los proyectos APRS LoRa+ llevan el mismo número; actualiza a la vez el tracker, el rotor y la app.
- **LED de estado** (placas que lo tienen): fijo = moviéndose; parpadeo rápido = fallo; destello lento = en reposo.

## 17. Problemas frecuentes

| Síntoma | Qué hacer |
|---|---|
| No veo la WiFi APRS-Rotor | Espera 30 s tras encender; si estaba en modo cliente y no entra en tu red, vuelve a abrirla |
| `APRS-Rotor.local` no responde | Usa la IP (en tu router o en la pantalla ⚙); Android antiguo no resuelve `.local` |
| No se mueve y da fallo | *Borrar fallo*; revisa topes, atasco (`stallMs`) y la lectura en bruto |
| Gira al revés | Intercambia `pinA` / `pinB` o recalibra los puntos A y B |
| La lectura salta | 100 nF en la entrada del ADC, `filter` más bajo, ADS1115 |
| Se pasa y vuelve | Sube `deadband` / `restart`; con PWM, amplía `slowZone` |
| La app no manda órdenes | PIN distinto del de la caja; *Send PIN* |
| GPredict no conecta | Puerto 4533, `net.rotctld: true`, misma red, cortafuegos |
| La emisora no responde (CAT) | Baudios iguales en la caja y la emisora (CI-V: no «Auto»), dirección CI-V, RX/TX cruzados, masa común; con SDRconnect, su API activada y el puerto 5454 |
| `catset: rejected` con un SDRplay | El rotor no tiene enlace con la API WebSocket de SDRconnect: el CAT apunta al 50000 (ese es el modo servidor, `SDRconnect --server`, y no vale), no está arrancado `SDRconnect_headless --websocket_port=5454`, u otro programa tiene el SDRplay (Navtex, Wefax, SDR++). Detalle en [CAT.md](CAT.md#sdrconnect-en-linux-sin-pantalla-dos-programas-y-dos-puertos) |
| El tracker no mueve el rotor | *Antenna rotor* activado, transporte y host correctos; prueba `rotctl -m 2 -r IP:4533 p` desde un PC |
| APRS responde `ERR no time` | Sin hora para el TOTP: la placa necesita WiFi con NTP |
| He olvidado el PIN | Instala de nuevo con el instalador web eligiendo **borrar** (vuelve a la configuración de fábrica) |

## 18. Referencia

| Puerto | Servicio |
|---|---|
| 80 (placas) / 8080 (Raspberry Pi) | WebUI y `/update` |
| 4533 | rotctld (Hamlib NET rotctl) |
| 4534 | protocolo JSON (app por WiFi) |
| 4532 | rigctld de la emisora (Hamlib NET rigctl, con CAT) |
| BLE `4c6f5261-2b00-4ea7-b000-000000000001` | protocolo JSON (app) |

Documentos: [CONFIG.md](CONFIG.md) (todas las opciones) · [CAT.md](CAT.md) (emisoras y SDR) · [HARDWARE.md](HARDWARE.md) (conexiones) · [CONTROL_PROTOCOL.md](CONTROL_PROTOCOL.md) (protocolo JSON) · [APRS_CONTROL.md](APRS_CONTROL.md) · [INTEGRATION.md](INTEGRATION.md) · [RASPBERRY_PI.md](RASPBERRY_PI.md) · [WAVESHARE_C5_LCD35.md](WAVESHARE_C5_LCD35.md) · [WAVESHARE_S3_AMOLED241.md](WAVESHARE_S3_AMOLED241.md) · [WAVESHARE_S3_LCD7B.md](WAVESHARE_S3_LCD7B.md).

**Acerca de**: APRS LoRa+ Rotor · © 2026 Manuel - EA7JRS · GPL-3.0-or-later · https://github.com/EA7JRS/APRS-LoRa-Plus. Formatos de protocolo tomados de Hamlib; letras de la pantalla: DejaVu Sans.

## 19. Red local, rumbo y hora

La caja usa la misma conectividad que el plotter y APRS LoRa+ Display (`firmware/lib/aprs_links` y `firmware/lib/plotter_core`, copiadas del plotter con `tools/sync_links.sh`). Va con la WiFi de la caja, como cliente o con su punto de acceso; en la Pico no está. En la Raspberry la hace `lan.py`. Se configura en el grupo `lan` (WebUI, app > *Rotor* > configuración, [CONFIG.md](CONFIG.md)):

- **Servidor TCP** (`lan.kind`): 1 NMEA 0183 (`lan.port` 10110), 2 gpsd (2947), 3 Signal K (8375). Con `lan.host` vacío se conecta al equipo que da la WiFi: el móvil con la app y su servidor NMEA encendido.
- **UDP** (`lan.udp`): NMEA que se difunde en la red, por ejemplo el instrumento de viento de 4″ (10110).
- **OpenWeatherMap** (`lan.owmKey`): el tiempo de internet sin la app, en la posición de la red o en `aprs.lat` / `aprs.lon`.

Para qué sirve:

1. **Viento** (`lan.wind`, de serie sí, con `wind.on`): el mayor de viento aparente y real que lleguen por la red (MWV, Signal K) o el de OpenWeatherMap va a la protección por viento. El medido manda sobre el tiempo de la app (`wx` se contesta `ok` y no se usa); el anemómetro de la caja, sobre todo.
2. **Posición** (`lan.pos`, de serie sí): la de gpsd, el NMEA o Signal K sustituye a `aprs.lat` / `aprs.lon` en la baliza APRS y en la consulta del tiempo.
3. **Rumbo** (`lan.heading`, de serie no): con el rotor en un barco o un coche, el acimut que se pide y el que se da son **verdaderos**. La caja resta el rumbo del barco (HDT, VHW o `navigation.headingTrue`; con un compás magnético HDG / HDM, más la declinación: apartado 20) y vuelve a apuntar cuando el rumbo cambia `lan.headStep` grados (3) o más. Parar, aparcar o mover a mano dejan de seguir. Sin rumbo nuevo sigue con el último (`hdg.old` en el evento `pos`). El reposo (`parkAz`) sigue siendo respecto a la proa. En plataforma móvil o si el **mástil se gira con el viento**, la **compensación de actitud** (`att.on`) corrige además la **escora y el cabeceo** (y el giro del mástil) transformando el az/el al marco inclinado del rotor, para antenas de 2 y 3 ejes, con los datos de una IMU y un giróscopo (orden `att`). Con la antena nivelada y quieta, `att zero` toma la actitud actual como **cero del montaje** (parte de escora y cabeceo 0), así un sensor con una inclinación fija no desvía el apuntado. Ver [ATTITUDE.md](ATTITUDE.md).

**Hora**: el reloj de la caja se pone con la hora del GPS que llegue por la red (RMC / ZDA de gpsd, del móvil o del plotter) y, sin GPS, con NTP: `wifi.ntp` es de serie `ntp.roa.es`, la hora oficial de España (Real Instituto y Observatorio de la Armada), con `hora.roa.es` y `pool.ntp.org` de reserva. Mientras la del GPS esté al día (6 h), NTP no la sustituye. El evento `info` dice de dónde viene (`clock`). En la Raspberry, `install.sh` pone **NTPsec** con `nts1.roa.es` (hora firmada con NTS), `hora.roa.es`, `minuto.roa.es`, `pool.ntp.org` y el GPS de gpsd si lo hay (con PPS, del orden del microsegundo); `NO_NTP=1` lo deja como estaba. `ntpq -p` enseña los servidores.

**En movimiento** (barco o vehículo con la red local): arriba de la esfera, en la WebUI y en la pantalla, el **rumbo** a la izquierda (verde; gris si es viejo) y la **velocidad** a la derecha (en la WebUI en la unidad de *GPS*; en la pantalla, en nudos). En la esfera, la **proa** con un triangulito verde, y el **viento** con un triángulo en el borde que apunta hacia dentro desde donde viene: **R** azul el real y **A** naranja el aparente (necesita el rumbo). Sin esos datos no se dibuja nada.

**Giroscopios junto a la antena** (placas S3 / C5 y Raspberry Pi; [GYRO.md](GYRO.md)): un sensor en la **base** (mástil) y otro en la **cabeza** (antena), lejos de la placa. Llegan por NMEA 2000 (nodo XIAO ESP32-S3 + CAN + BNO085, `node/gyro_node`) o por RS485 Modbus (IMU WitMotion). La base, con el compás, da un rumbo rápido para apuntar **adelantado** (`gyro.leadMs`) y cada 200 ms. La cabeza mide hacia dónde apunta la antena y la **sujeta** si el viento la gira; si no puede, fallo **SLIP**. Ajustes en *Ajustes > Sensores*, línea *Giroscopios* en el Panel, fila en *⚙ > Información* de la pantalla y botón **Cero de la cabeza**.

## 20. Sol, luna, declinación y Beaufort

Las fórmulas son las del plotter (`firmware/lib/plotter_core`: `astro`, `wmm`, `wind`; en la Raspberry, `astro.py`, `wmm.py`), las mismas en todos los equipos APRS LoRa+.

**Seguir el sol o la luna**, para medir la antena con el ruido solar o para el rebote lunar (EME): WebUI > *Mando* > **Sol** / **Luna** / **Dejar de seguir**, la app (*Rotor*) o la orden `{"c":"track","t":"sun"}` (`moon`, `off`). La caja calcula la posición cada 2 s con la de la estación (`aprs.lat` / `aprs.lon`, o la de la red con `lan.pos`) y la hora (GPS o NTP), y apunta cuando el astro se ha movido `sky.step` grados (1) o más; la luna lleva el paralaje (hasta 1°) y, con `sky.refraction` (de serie sí), las dos llevan la refracción media, que es lo que ve la antena. Por debajo de `sky.minEl` (0°) espera sin moverse y vuelve a apuntar al salir. Cualquier orden de mover, parar o aparcar (de la app, rotctld, APRS, la pantalla) deja de seguir; también aparcar por viento. Precisión: unos 0,03°. Sin posición o sin hora contesta `err` y lo dice. La pantalla táctil muestra «Siguiendo la luna 162,4° / 22,7°» o «Luna bajo el horizonte (−17°): esperando»; el evento `pos` lleva `trk`.

**Declinación magnética**: con un compás que solo da rumbo magnético (HDG / HDM), la caja suma la declinación del **Modelo Magnético Mundial** (WMM2025, de NOAA y el British Geological Survey, válido hasta 2030) en la posición de la estación (`lan.magAuto`, de serie sí). Sin posición, o con `lan.magAuto` en `false`, usa `lan.magVar`. El evento `pos` lleva la que se aplica en `hdg.dec`.

**Fuerza Beaufort**: junto al viento en la pantalla («12/20 m/s F6»), en la WebUI y en el evento `pos` (`wind.bf`, con el viento medio).

**Globos (HAB)**: botón **HAB** (con el símbolo APRS del globo) en la tarjeta *Seguir* del Panel (con el indicativo del globo o vacío) u orden `{"c":"track","t":"hab","call":"EA7XYZ-11"}`. El rotor apunta en acimut y **elevación** al globo con la altura de su baliza («/A=» o la de la posición comprimida), la de la estación y la curvatura, y entre balizas estima dónde está con su velocidad (hasta `hab.predictS`). **Automático** (`hab.auto`, de serie): al oír un globo (símbolo APRS «/O», SSID −11 o por encima de `hab.autoAlt` sin ser un avión) el rotor lo sigue solo si está libre, sin otro seguimiento ni órdenes en `hab.holdS` (5 min). Las balizas llegan por la radio LoRa de la placa, el TNC KISS de la Raspberry o la app (orden `hab`). Ajustes en *Estación > Globos (HAB)*; la tarjeta *Objetivo* muestra indicativo, altura, velocidad vertical, distancia y antigüedad de la baliza, y la pantalla de la placa lo pone en la línea de estado.

**Estaciones APRS, barcos y aviones**: botones **APRS**, **AIS** y **ADS-B** en *Seguir*. Cada uno abre su lista, ordenada por distancia con acimut, elevación, altura y antigüedad; tocar una fila la sigue (acimut y elevación con la estimación entre posiciones). La lista **APRS** viene de lo que oye la caja por radio (LoRa de la placa, TNC KISS de la Raspberry), de la app y de **aprs.fi**: con la clave de su API (*Estación > aprs.fi*) se escriben indicativos y se busca su última posición (aprs.fi solo busca por indicativo, no da estaciones cercanas). La **AIS** viene de un receptor AIS en la red: AIS-catcher (servidor TCP `-S 5012` o envío UDP `-u <ip de la caja> <puerto>`; en NMEA o ya decodificado con `JSON_FULL on`, la caja lo reconoce sola), AIS dispatcher de AISHub, OpenCPN…, del NMEA de la red local y del NMEA 2000. La **ADS-B** viene del puerto SBS / BaseStation (30003) de fr24feed de Flightradar24 (activarlo en su configuración), dump1090 o readsb. Receptores en *Red local > Receptores AIS y ADS-B*. Con un avión el rotor reapunta cada medio segundo; hace falta un rotor rápido. Las tarjetas *Ir a* y *Seguir* se recogen y despliegan tocando su título.

## 21. Registro de movimientos (microSD)

LCD-7, LCD-7B, ESP32-C5-Touch-LCD-3.5 y AMOLED de 2,41": con una tarjeta FAT32, `log.sd` guarda un CSV por día (UTC) en `/rotor/AAAA-MM-DD.csv`: órdenes (`MOVE` con el objetivo), posición cada `log.everyS` s (5) mientras se mueve, `STOP`, `MANUAL` y fallos (`FAULT` / `CLEAR`, también el viento). Borra lo de hace más de `log.keepDays` días (90). Lista y descarga en `http://<caja>/sd` (enlace en la línea de información de la WebUI). De serie encendido en la LCD-7; en la 7B, la C5 y la AMOLED apagado (en la 7B el GPIO de relleno `log.cs` 6 es el del potenciómetro: elige otro). La **C5** comparte el bus SPI de la pantalla (CS GPIO 9) y necesita el **interruptor 2 de JP8 en ON**; la **AMOLED** usa SDMMC de 1 bit (CLK 4, CMD 5, D0 6). En las dos, `log.cs` no se usa. Detalles en [WAVESHARE_S3_LCD7.md](WAVESHARE_S3_LCD7.md#registro-de-movimientos-microsd).

## 22. Enlace punto a punto (P2P)

Apuntar a **otra estación** calculando el azimut y la elevación desde la posición propia (GPS, red o fija). Si las dos unidades lo hacen, quedan **alineadas mutuamente**: enlaces SHF punto a punto, o dos estaciones móviles (barco, vehículo) que se siguen en vivo. Es un objetivo de la orden `track`: `p2p` (junto a sol y luna).

La posición del otro extremo viene de `p2p.src`: **fija** (locator Maidenhead o coordenadas), **red** (la app la envía con la orden `peer`) o **APRS** (oye la baliza del indicativo `p2p.call`). El evento `pos` lleva `trk` con el az/el hacia el otro extremo y la distancia en km. Detalles en [P2P.md](P2P.md).

## 23. Seguimiento de satélites (SAT)

**Solo en la Raspberry Pi.** Seguir un satélite con el rotor: la caja descarga los datos de satélites, calcula az/el con **SGP4** desde la posición propia (GPS, red o fija) y apunta la antena. WebUI > *Mando* > **🛰 SAT** abre el selector: lista con el próximo paso (hora UTC y culminación), los visibles ahora arriba, **buscador**, **filtros por categoría** (Amateur, CubeSats, SatNOGS, Meteo, Geo, LoRa, Estaciones…) y filtro **Activos** (los que AMSAT ha oído en 24 h, con punto verde), y **Actualizar TLE**. Al elegir uno, la tarjeta *Objetivo* muestra `🛰 nombre`, az/el, culminación máxima, LOS y distancia. Los datos salen del **mismo fichero del proyecto que usa la app Android** (rama `satdata`, `sats_all.txt`; configurable en `sat.tleUrl`, también admite un TLE plano); los activos, de **AMSAT Status** (`sat.amsat`). Órdenes: `{"c":"sats"}` (lista, con `grp` y `act`), `{"c":"track","t":"sat","id":"ISS (ZARYA)"}` (elegir y seguir; `id` = nombre o número de catálogo), `{"c":"tle"}` (actualizar). Se refresca cada `sat.refreshH` horas y el satélite elegido se recuerda en `sat.name`. Cálculo con el subpaquete vendorizado `sgp4` (MIT). Detalles en [SAT.md](SAT.md).

## 24. Sensores de la placa y bus CAN

- **Inclinómetro (IMU QMI8658; C5-LCD-3.5 y AMOLED de 2,41")**: la placa mide su inclinación con el acelerómetro (filtrado). Dos usos:
  - **Base del rotor** (`imu.use` 1): la caja va fija a la base (pantalla arriba) y su escora y cabeceo entran como la orden `att` de la app; con `att.on` el rotor compensa la inclinación (barco, coche, mástil torcido). Signos y cero con `att.*` (tara con `{"c":"att","zero":true}`).
  - **Sensor de elevación** (`direct.el.sensor` 3): la placa va en el brazo de la antena con el eje `imu.axis` (0 X, 1 Y, 2 Z; `imu.sign` −1 si va al revés) a lo largo del brazo; la lectura ya son grados (sin calibrar, 0 = horizontal); con *Punto A / B* se afina. Sin potenciómetro de elevación.
- **Temperatura y humedad (SHTC3, C5)** de dentro de la caja (la electrónica la calienta unos grados).
- **Batería**: C5 con el AXP2101 (%, tensión, cargando, USB); AMOLED por la tensión del GPIO17 (divisor 1/3, % aproximado).
- Se ven en la pantalla (*⚙ > Información*: Batería, Caja, Inclinación), en la WebUI y en la app (evento `info`, objeto `box`; `caps.imu`).
- **CAN (LCD-7 y LCD-7B)**: `can.on` escucha un bus **NMEA 2000** (250 kbit/s, `can.kbps`) por el conector CAN de la placa, sin transmitir ni confirmar tramas. Rumbo, viento, posición y hora del barco entran como la red local (§19): el rumbo compensa el acimut (`lan.heading`), el viento protege el rotor (`lan.wind`, origen `n2k`), la posición sirve para el sol, la luna, los satélites y la baliza (`lan.pos`) y la hora del GPS del barco pone el reloj. **Con el CAN encendido, el puerto USB nativo deja de funcionar** (comparten las patillas 19 / 20; el expansor elige uno): la caja se maneja por WiFi. El bus necesita su terminación de 120 Ω en los extremos (la red NMEA 2000 ya la tiene).
- Todo **sin probar en las placas**.
