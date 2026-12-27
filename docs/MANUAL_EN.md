# APRS LoRa+ Rotor — User manual

*Version 5.5.5 · © 2026 Manuel - EA7JRS · GPL-3.0-or-later · [Español](MANUAL_ES.md) · [Quick start](QUICKSTART_EN.md)*

The WebUI and the touch screen are in Spanish; their labels are given here as they appear, with the English meaning in brackets.

## Contents

1. [What it is](#1-what-it-is)
2. [Boards](#2-boards)
3. [Installing the firmware](#3-installing-the-firmware)
4. [First start](#4-first-start)
5. [Connecting the rotor](#5-connecting-the-rotor)
6. [Calibration and control tuning](#6-calibration-and-control-tuning)
7. [WebUI](#7-webui)
8. [Touch screen](#8-touch-screen)
9. [Android app](#9-android-app)
10. [APRS LoRa+ tracker](#10-aprs-lora-tracker)
11. [Hamlib programs and PC](#11-hamlib-programs-and-pc)
12. [Radio and SDR receiver (CAT)](#12-radio-and-sdr-receiver-cat)
13. [Control by APRS messages (LoRa)](#13-control-by-aprs-messages-lora)
14. [Raspberry Pi](#14-raspberry-pi)
15. [Safety and security](#15-safety-and-security)
16. [Updates and LED](#16-updates-and-led)
17. [Troubleshooting](#17-troubleshooting)
18. [Reference](#18-reference)
19. [Local network, heading and time](#19-local-network-heading-and-time)
20. [Sun, moon, declination and Beaufort](#20-sun-moon-declination-and-beaufort)

---

## 1. What it is

**APRS LoRa+ Rotor** is a **Hamlib-compatible** antenna rotor controller. It belongs to the APRS LoRa+ ecosystem together with the tracker and the Android app, and it can be driven from:

- the **APRS LoRa+ tracker**: it follows satellites, APRS stations (moving ones too) and CW beacons;
- the **APRS LoRa+ Android app**, over Bluetooth (BLE) or WiFi;
- its **WebUI** in any browser;
- its own **touch screen**, on the Waveshare boards;
- **any Hamlib program**: GPredict, Look4Sat, PstRotator, CSN S.A.T…;
- a **PC over USB**, where it presents itself as a GS-232B, EasyComm II or Rot2Prog controller;
- **APRS messages over LoRa**, from any authorised station.

It can move the rotor in two ways:

- **Direct drive**: the board replaces the controller's computer interface. It switches the rotation relays or transistors and reads the position from the rotor potentiometer.
- **Serial gateway**: the board talks to a commercial controller (Yaesu GS-232A/B, SPID Rot2Prog / MD-01 / MD-02, EasyComm II: K3NG, SatNOGS, ERC…) or encoder controllers on an addressed RS485 bus.

On the **Raspberry Pi** the rotor is run by Hamlib's `rotctld`, so **any rotor Hamlib knows** will work.

## 2. Boards

| | ESP32 | ESP32-S3 | ESP32-C5 LCD 3.5" | ESP32-S3 AMOLED 2.41" | ESP32-S3 LCD 7" | Pico 2 W | Pico 2 | Raspberry Pi |
|---|---|---|---|---| --- |---|---|---|
| Direct drive | ✔ | ✔ | relays + 1 ADC (or ADS1115) | ✔ | PCF8574 relays (I2C) + 1 ADC (or ADS1115) | ✔ | ✔ | — |
| Serial gateway | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | any Hamlib model |
| WiFi (rotctld, JSON, WebUI) | ✔ | ✔ | ✔ (2.4 and 5 GHz) | ✔ | ✔ | ✔ | — | ✔ |
| BLE for the app (can be turned off in ⚙ > Conectividad) | ✔ | ✔ | ✔ | ✔ | ✔ | pending | — | ✔ |
| Shows the target followed from the app (WebUI and screen) | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | — | ✔ |
| Bluetooth SPP (GS-232) for the tracker | ✔ | — | — | — | — | ✔ | — | ✔ |
| LoRa APRS | external module | external module | — | — | — | SX1262 HAT | SX1262 HAT | KISS TNC |
| Touch screen | — | — | ✔ portrait | ✔ landscape | ✔ landscape 7" | — | — | — |
| USB as a controller | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | ✔ | USB gadget (Zero 2 W) |
| Update from the WebUI | 8 MB boards | ✔ | ✔ | ✔ | ✔ | ✔ | — | ✔ ("Actualización" card: check, notify, manual or automatic within a time window; or `git pull` + `install.sh`) |

PlatformIO environments: `esp32dev`, `esp32s3`, `waveshare_c5_lcd35`, `waveshare_s3_amoled241`, `waveshare_s3_lcd7b`, `waveshare_s3_lcd7`, `pico2w`, `pico2`.

## 3. Installing the firmware

### Web installer (recommended)

1. Open **https://ea7jrs.github.io/APRS-LoRa-Plus/install/** in Chrome or Edge (they have Web Serial).
2. Choose **Rotor** and your board, plug it in by USB and press **Install**. The installer recognises the connected board and the version it runs.
3. **Pico 2 / Pico 2 W**: download the `.uf2` file, plug the board in with **BOOTSEL** held down and copy the file to the drive that appears.

### PlatformIO

```sh
cd firmware
pio run -e esp32s3 -t upload        # or esp32dev, waveshare_c5_lcd35, waveshare_s3_amoled241, waveshare_s3_lcd7b, waveshare_s3_lcd7, pico2w, pico2
```

### Raspberry Pi

See [section 14](#14-raspberry-pi).

## 4. First start

1. On first boot the board opens the **APRS-Rotor** WiFi network (password `aprsrotor`).
2. Join it and open **http://192.168.4.1/**. User `admin`, password = the PIN (`123456`).
3. In the WebUI, **Conectividad** (connectivity): *Buscar redes* (scan), pick your home network, type the password and press **Guardar** (save, top right). In **Estación** (station) set the name, the callsign with SSID (`EA7JRS-12`) and **change the PIN**; in **Rotor**, how the antenna is driven. A single **Guardar** saves everything: the box restarts and applies it.
4. After the restart the box is on your network and the WebUI is at **http://aprs-rotor.local/** (the name in lower case without spaces; the router lists it the same way) or at the IP your router gives it. The screen shows it in *⚙ > Información* (IP row).

If the board cannot join your WiFi within 30 s, it opens the **APRS-Rotor** rescue access point so you can fix it, and **keeps looking for your home network**: when it comes back (e.g. the router boots later after a power cut), it joins it and turns the access point off.

Every option is listed in [CONFIG.md](CONFIG.md). The configuration is stored on the board (`/rotor_conf.json`), and the app and the WebUI read and write all of it.

## 5. Connecting the rotor

> ⚠️ The boards run at **3.3 V**. No input may receive more: use voltage dividers, and transistors or optocouplers for the outputs. Controller and motor lines never go straight to a pin.

### 5.1 Default pins

| Board | AZ CW | AZ CCW | EL UP | EL DOWN | AZ ADC | EL ADC | I2C (ADS1115) | Gateway UART RX/TX |
|---|---|---|---|---|---|---|---|---|
| ESP32 DevKit | 25 | 26 | 27 | 14 | 34 | 35 | 21 / 22 | 16 / 17 |
| ESP32-S3 DevKitC-1 | 4 | 5 | 6 | 7 | 1 | 2 | 8 / 9 | 18 / 17 |
| ESP32-C5-Touch-LCD-3.5 | EXIO8 | EXIO9 | EXIO10 | EXIO11 | EXIO_ADC | ADS1115 | 27 / 26 | 12 / 11 |
| ESP32-S3-Touch-AMOLED-2.41 | 38 | 39 | 40 | 41 | 1 | 7 | 47 / 48 | 44 / 43 |
| ESP32-S3-Touch-LCD-7B | PCF8574 P0 (120) | P1 (121) | P2 (122) | P3 (123) | GPIO6 (Sensor) | ADS1115 | 8 / 9 | 44 / 43 |
| ESP32-S3-Touch-LCD-7 | — (gateway) | — | — | — | GPIO6 (Sensor) | ADS1115 | 8 / 9 | 44 / 43; RS485 16 / 15 |
| Pico 2 W / Pico 2 | GP6 | GP7 | GP8 | GP9 | GP26 | GP27 | GP4 / GP5 | GP1 / GP0 |

All of them can be changed in the configuration; `-1` means unused. On the ESP32, use only ADC1 pins, because ADC2 does not work while WiFi is on. The boards with a screen have their own sheets: [WAVESHARE_C5_LCD35.md](WAVESHARE_C5_LCD35.md), [WAVESHARE_S3_AMOLED241.md](WAVESHARE_S3_AMOLED241.md) and [WAVESHARE_S3_LCD7B.md](WAVESHARE_S3_LCD7B.md) (in Spanish). On the 7" board the relays go through a PCF8574 board on I2C (pins 120-127, active on 0: `direct.activeHigh: false`).

### 5.2 Direct drive: Yaesu G-5500 through the 8-pin DIN

"EXTERNAL CONTROL" socket on the back of the controller:

| DIN pin | Function | To the board |
|---|---|---|
| 6 | 2-4.5 V = azimuth 0-450° | divider → AZ ADC |
| 1 | 2-4.5 V = elevation 0-180° | divider → EL ADC |
| 2 | to ground = CW | AZ CW transistor |
| 4 | to ground = CCW | AZ CCW transistor |
| 3 | to ground = UP | EL UP transistor |
| 5 | to ground = DOWN | EL DOWN transistor |
| 8 | common ground | GND |

- **Position**: on each output, a divider of 10 kΩ (top) and 18 kΩ (bottom), with 100 nF to ground at the ADC input. The defaults already account for this divider.
- **Rotation**: one NPN (BC547 / 2N2222, 2.2 kΩ to the base and 10 kΩ from base to ground) or one ULN2003 channel per line. The collector goes to the DIN pin and the emitter to ground. With optocouplers (PC817) the two grounds stay isolated.
- The G-5500 needs a pause before reversing (`reverseMs` 1200).

### 5.3 Other rotors in direct drive

- **Single axis** (G-450, G-650, G-1000DXC…): `direct.elEnabled: false`.
- **Variable speed** (DXC series, G-2800): a pin in `pinPwm`, with an RC filter into the controller's speed input.
- **Hy-Gain with brake** (Ham-IV, T2X): brake relay on `brakePin` and `brakeMs` of 2000 to 3000.
- **DC motor with an H-bridge** (BTS7960, L298N, DRV8871): `outMode: 1`, with soft start (`rampMs`) and gradual braking (`slowZone`, `minSpeed`).
- **ADS1115** (16-bit, I2C): `sensor: 1` and the channel in `adsCh`.
- **No sensor** (`sensor: 2`): manual movement only, which stops by itself after 90 s.

### 5.4 Serial gateway

Board UART → controller. With RS-232, use a MAX3232 at 3.3 V; with 5 V TTL, a divider on RX.

| Controller | `serial.proto` | Speed |
|---|---|---|
| Yaesu GS-232A | 0 | 9600 |
| Yaesu GS-232B, K3NG in Yaesu mode | 1 | 9600 |
| EasyComm II (K3NG, SatNOGS, ERC) | 2 | 9600 / 19200 |
| SPID Rot2Prog, MD-01, MD-02 | 3 | 600 / 460800 |
| Addressed RS485 bus (one controller per axis; `serial.busId`, `azId`, `elId`) | 4 | 115200 |

`serial.hasEl: false` for azimuth-only rotors. `minAz`, `maxAz` and `maxEl` are the limits announced to Hamlib.

**Over RS485** (two wires, half duplex): GS-232A/B, EasyComm II and Rot2Prog with `serial.rs485: true` (one frame at a time, the next after the reply) and an RS485 ↔ RS232 / TTL converter at the controller. With a transceiver without automatic direction, its DE / RE on `serial.de` (ESP32 only). On the LCD-7 / 7B: `serial.rx` 16 / `tx` 15, leaving the UART connector for CAT.

More in [HARDWARE.md](HARDWARE.md) (in Spanish).

## 6. Calibration and control tuning

### Two-point calibration

From the WebUI (*Calibración*) or the app (*Rotor* → calibration):

1. Drive the rotor with the buttons to a known end (e.g. 0°), type the degrees and press **Punto A aquí** (point A here).
2. Drive it to the other end (e.g. 450° or 180°) and press **Punto B aquí** (point B here).
3. **Corregir desfase** (fix offset): if it is only a few degrees out, type where it really points and press it.

The raw reading (millivolts or counts) is shown next to the position.

### Axis settings (`direct.az`, `direct.el`)

| Setting | Default | Purpose |
|---|---|---|
| `min` / `max` | 0 / 450 (AZ), 0 / 180 (EL) | mechanical range; with the stop to the south, -180 / 180 |
| `deadband` | 1.0° | stops when the error is smaller |
| `restart` | 2.0° | moves again if the error exceeds this (no hunting) |
| `slowZone`, `minSpeed`, `maxSpeed` | 10°, 0.35, 1 | slowing down near the target (PWM) |
| `rampMs` | 600 | soft start |
| `reverseMs` | 1200 | pause before reversing |
| `stallMs` / `stallDeg` | 5000 / 1.0 | stall: if it does not advance, it stops and reports a fault |
| `limitMargin` | 0.5° | stops before the end stop |
| `filter` | 0.35 | reading filter (1 = no filter) |

**Overlap (450° rotors)**: when asked for a heading of 0 to 360°, the controller chooses the shortest turn that does not cross the end stops. With `reportMech: true`, the rotor reports the mechanical azimuth (above 360 in the overlap zone).

## 7. WebUI

At `http://aprs-rotor.local/` or the IP (boards) or at `http://IP:8080/` (Raspberry Pi). User `admin`, password = PIN (or `net.webPass`). The same page on the boards and the Raspberry, laid out like the tracker WebUI: the **categories** are in a left column opened with the header **gear ⚙** that folds away by itself after 10 s untouched (or with Esc), and a single **Guardar** (save) button in the header. Each category shows only what the device has (no pins on the Raspberry; no Hamlib or stepper motors on the boards).

**Mando** (control, like the screen and its ⚙ menu): **Panel** (as on the screen: dial with **Az** and **El** in its lower corners, right column with the **GPS**, **Objetivo** (target) and status cards and, below them, the **Ir a** (go to Az / El, clear fault) and **Seguir** (follow) cards: follow Sun / Moon (on the Raspberry, also SAT and H1) or stop following; **CCW · STOP · CW · DOWN · PARK · UP**; with a radio, a **Radio (CAT)** card with frequency, mode, band, S-meter, − / + and the modes), **Radio (CAT)** (frequency, step, modes, A/B, PTT, Doppler, S-meter, bands; with Hamlib, the **radio controls**: power, AF / RF, squelch, AGC, preamp, attenuator, NB / NR, notch, RIT / XIT, repeater shift and TX meters), **Memorias** (memories, split, CTCSS, filter) and **Antena** (360° signal sweep, auto-peak, IBP; on the Raspberry also antenna profile, gain calibration, Inmarsat, pointing model, StallGuard).

**Ajustes** (settings; changed together and saved with **Guardar**, which shows how many changes are pending; the box restarts and the page comes back by itself): **Ajustes** (display brightness, dimming and theme, applied at once without restarting; restart), **Estación** (name, callsign, fixed position, PIN, beacon comment, LED; APRS control, balloons (HAB), aprs.fi key and the LoRa radio), **Conectividad** (WiFi status with network, signal, IP and `.local` name; WiFi mode, network scan, passwords, NTP; Bluetooth (BLE / SPP); rotctld / JSON / WebUI ports, WebUI user, USB and SPP protocols), **Rotor** (direct drive, serial gateway with UART / RS485 / bus, or another box's rotctld; Hamlib model on the Raspberry; park and sky tracking), **Motores** (Raspberry: stepper motors, general and per axis, with limit switches, AS5600 encoder and TMC2209), **Cielo y satélites** (Raspberry: satellite data, point-to-point, H1 drift scan, SDR auto-peak, Inmarsat, pointing model), **Control directo** (boards: outputs, I2C, ADS1115, relay board and, per axis, pins, sensor, limits, speeds, ramps, stall and calibration), **Calibración**, **Emisora (CAT)** (protocol, UART or network, CI-V, PTT, Doppler, rigctld), **GPS** (plus coordinate format and units, kept in the browser), **Red local** (NMEA 0183 / gpsd / Signal K, UDP, OpenWeatherMap, heading), **Viento** (wind protection, anemometer), **Sensores** (board IMU, NMEA 2000 CAN, attitude compensation), **microSD** and **Avanzado** (**update from the network** on WiFi boards with a second slot, all the screen boards: *Buscar actualización* looks up the latest version published for the board on the web installer and *Instalar* downloads it, checks its SHA-256, flashes it and restarts; it needs the home network with internet. Also the whole JSON, uploading a `firmware.bin` on the boards or the software update on the Raspberry).

**Información**: the data of the screen's *⚙ > Información* and **Acerca de** (about) with the donation button. **Rotor + CAT** (under *Mando*, with a radio): split screen with the dial, rotor buttons and *go to* on the left and the radio (frequency, S-meter, modes, controls and bands) on the right; top and bottom in portrait. It fills the browser window. The header **⛶** button, on every page, switches the WebUI to **full screen** (press again or Esc to leave). iPhone Safari does not allow it: there, *Share > Add to Home Screen* and open it from that icon, without bars. Header **◐**: automatic (day / night from sunrise and sunset at your position), light, dark, **night (red)**, **tactical (green)** or **tactical (blue)** (the whole page, dial included, in one dim colour to keep night vision); kept in the browser.

### 7.1 GPS and attitude compensation on the ESP32 screens

The ESP32 screen boards (not only the Raspberry Pi) now have the same position and moving-platform features:

- **GPS**: in the **GPS** category of the ⚙ menu, two ways. *Networked*: the position from a **gpsd** or an **NMEA** stream (set in the local network) goes through the stationary filter. *Local*: a **u-blox receiver wired to a board connector** (NMEA over a **UART** free from the serial gateway and CAT; pick UART 1 or 2 and the RX / TX GPIOs). On start, with TX wired, the board sends it the UBX **static hold** for its chip: `m8` (u-blox 8, Uputronics), `m10` (MAX-M10S) or `x20` (ZED-X20P). The **stationary filter** (speed hysteresis, as on the Pi) freezes the position while you are not moving, and the status card shows "fijo" (held).
- **Attitude compensation**: the `att` layer transforms the target az/el into the tilted rotor frame when the platform heels or pitches, or the mast turns in the wind (IMU data via the `att` command; `att zero` tares the mount zero). Same as on the Raspberry Pi. See [ATTITUDE.md](ATTITUDE.md) and [CONFIG.md](CONFIG.md).

## 8. Touch screen

**Waveshare ESP32-C5-Touch-LCD-3.5** (portrait), **ESP32-S3-Touch-AMOLED-2.41**, **ESP32-S3-Touch-LCD-7B** and **ESP32-S3-Touch-LCD-7** (landscape; on the LCD-7 the backlight is only on or off) boards.

- **Compass** (the same dial as the WebUI, the Android app, APRS LoRa+ Display and sat-aprs): ticks every 5° and numbers every 30°, N in red; blue needle with a counterweight = position; amber index on the rim and dotted line = target; red rim = the zone between the stops (when it is not a full turn); orange arc = overlap zone.
- **Readouts in the bottom corners** of the dial (as in the WebUI): **Az** left and **El** right, label above the value, two decimals and a small degree sign. The dial is centred in its space and as large as it fits.
- **Cards** (landscape, on the right, as in the Raspberry Pi WebUI): **GPS** (the board's u-blox receiver or the network position: status, satellites, latitude, longitude, altitude and locator; without GPS, the fixed position) and **Objetivo** (target: Sun, Moon or fixed, with its Az / El); below them, the status (moving, wind, APRS or the fault). On the portrait screen the status stays below the dial.
- **Header**: **◐** switches between auto (light from sunrise to sunset at the box position), light and dark (`lcd.mode` 0 / 1 / 2; dark uses the Android app palette); **⚙** opens the menu (**Ajustes** / settings, **Información** / information and, with a radio, **Radio (CAT)**; × goes back).
- **Buttons**: **CCW · STOP · CW · DOWN · PARK · UP**. The movement buttons move while held.
- **Aiming**: hold the compass for half a second, drag to the heading (green needle) and release. A short tap does not move anything.
- **Fault**: shown in red; tap it to clear it.
- **CAT** (header button, with `cat.proto`): frequency, − / step / +, LSB · USB · CW · FM · AM · DIG, *Seguir* (Doppler), A / B and PTT while held. The CTCSS tone shows next to the radio's name. The **S-meter** is the Android app's: 9 S segments and 6 over S9 (+10 … +60 dB) in the IARU colours (green-blue, yellow, orange at S9, red), unlit ones dimmed, scale 1 3 5 7 9 / +20 +40 +60 and the reading ("S7", "S9+20") in the colour of the last segment; "S—" with no data.
- **⚙ > Ajustes** (settings): brightness (−/+), dim when idle (Never / 1 / 5 / 15 min, `lcd.dimS`; the AMOLED turns off) and **Reiniciar** (restart; hold 1.5 s). Saved at once.
- **⚙ > Conectividad** (connectivity, like the WebUI): WiFi (network and signal), IP with the `.local` name and **Bluetooth** (Off / BLE / SPP depending on the board, `bt.mode`; applied on restart, shown in yellow). Auto / light / dark stays on the ◐ header button.
- **⚙ > Información** (information): name, callsign, board, WiFi, IP, ports, Bluetooth, uptime, **clock** (who set the time: GPS, NTP or RTC, and how long ago), microSD (LCD-7 / 7B: free space and log lines) and **Acerca de** (about) with the donation QR code (paypal.me/ea7jrs; tap it to enlarge, tap again to go back).
- **Board clock (RTC)**: the ESP32-C5-Touch-LCD-3.5 and the 2.41" AMOLED have a PCF85063. At boot the time is taken from it (with no network or GPS the auto theme, sun, moon and logs already have a date); when GPS or NTP set the time, it is stored back (on change and at most once an hour). It is the last source: GPS > NTP > RTC. The LCD-7 and 7B have no RTC.
- **Colours**: dark, the Android app palette (the same as APRS LoRa+ Display); light, the WebUI one. The menu and settings are compact lists; the same settings are in the WebUI (Ajustes).
- **Brightness and sleep**: `lcd.bright` and `lcd.dimS`. The LCD dims; the AMOLED turns off so it does not get burn-in. The first touch only wakes it.

## 9. Android app

**Rotor** tab of the APRS LoRa+ app:

1. **Connect**: *Scan for rotor boxes* (BLE) or *Address* = `APRS-Rotor.local` / IP (WiFi, port 4534).
2. **PIN**: the box PIN (`pin`). Without the right PIN you can only read.
3. **Control**: compass, go to, move while held, STOP, Park, *Clear fault*.
4. **Follow**: the box follows
   - the tracker's aim (satellite, GO TO, fixed target…);
   - an APRS station from the tracker's list, a given one or the latest that passes the filter, with estimation when it moves;
   - a CW beacon with a locator (`VVV DE ED7YAA IM76HR`), from the tracker's or the phone's CW decoder.

   Angles are computed from the tracker's GNSS position.
5. **Radio (CAT)**: frequency, step, modes, A/B, split, CTCSS tone, S-meter (the same bar as the screen and the WebUI), PTT and the Doppler of the tracker's satellite ([section 12](#12-radio-and-sdr-receiver-cat)).
6. **Calibration** (Point A / Point B / Offset), full **configuration** (*Read*, *Save and restart*) and *Restart the rotor box*.
7. **Wind**: with the app's internet weather on (*Sensors > Internet weather*, OpenWeatherMap or IQAir) the app sends the wind to the box; with `wind.on: true` the box parks and locks the rotor on gusts of `wind.park` m/s or more (see [section 15](#15-safety-and-security)).

Do not let the tracker drive the same rotor at the same time over WiFi or SPP: pick only one path.

## 10. APRS LoRa+ tracker

In the tracker's WebUI, **Antenna rotor**:

| Link | Rotor | Tracker |
|---|---|---|
| WiFi (rotctld) | `net.rotctld` on (port 4533) | *Transport* = TCP, *Host* = `APRS-Rotor.local` or IP, *Port* = 4533 |
| Bluetooth SPP (tracker with the original ESP32) | `bt.mode: 2`, `bt.sppProto: 1` | *Transport* = Bluetooth SPP, *BT name* = rotor name |
| App as a bridge | `bt.mode: 1` | *Send the rot event*; the app forwards it with *Follow* |

What it follows (*What the rotor follows*):

- **Satellite** in SAT mode, from a few seconds before AOS until LOS.
- **Station with GO TO**, with its position updated every time it is heard.
- **Fixed target** (repeater, beacon…).
- **Last APRS station heard** (LoRa or FSK), with a callsign filter and a maximum age.
- **Last CW beacon with a locator** (MORSE mode, CW listening).
- **GPredict through the tracker**.

**Moving stations**: the rotor points at the position **estimated now**, worked out from the speed and course of the station's last position over the elapsed time (300 s at most). The name shows `~` while the position is estimated.

## 11. Hamlib programs and PC

- **Over WiFi**: in GPredict, Look4Sat, PstRotator…, Hamlib "NET rotctl" (model 2) with `IP:4533`. Up to 4 clients at once. Test: `rotctl -m 2 -r APRS-Rotor.local:4533 p`.
- **Over USB**: the board presents itself as a controller according to `usb.proto` (GS-232B by default): `rotctl -m 603 -r /dev/ttyUSB0`, `-m 202` (EasyComm II) or `-m 901` (Rot2Prog). With `usb.proto: 5`, USB outputs the debug log.
- **More apps**: SatDump (over the network), SkyRoof (with a local `rotctld.exe -m 2` that forwards to the Pi) and access from outside over a VPN are in the [CONTROL_REMOTO.md](CONTROL_REMOTO.md) guide (Spanish).

## 12. Radio and SDR receiver (CAT)

The box also drives a radio or an SDR receiver: frequency, mode, VFO A/B, split, S-meter, CTCSS tone, PTT and satellite Doppler. Details, wiring and models in [CAT.md](CAT.md) (Spanish).

| `cat.proto` | Radios | Link |
|---|---|---|
| 1 Icom CI-V | IC-705, IC-7300, IC-7610, IC-9700, IC-910… (`cat.civ` = address: A2 IC-9700, 94 IC-7300, A4 IC-705) | UART |
| 2 Yaesu | FT-991/A, FT-710, FTDX10, FTDX101, FT-891 | UART |
| 3 Yaesu 5-byte | FT-817/818, FT-857, FT-897 | UART |
| 4 Kenwood / Elecraft | TS-2000, TS-480, TS-590, TS-890, K3, KX2, KX3, QMX | UART |
| 5 SDRconnect | **SDRplay RSPdx-R2** and other RSPs (WebSocket API, port 5454) | WiFi |
| 6 rigctl | SDR++ (4532), gqrx (7356), another rigctld | WiFi |

On the Raspberry Pi, `cat.type: "hamlib"` runs Hamlib's real `rigctld` with any radio (`cat.model` = number from `rigctl -l`).

1. **Wire** the radio to `cat.rx` / `cat.tx` (3.3 V; with RS-232 use a MAX3232; CI-V with its TTL interface). Common ground.
2. **Set** `cat.proto`, `cat.baud` (the radio's), `cat.civ` (Icom) and `cat.model` (display name). For SDRconnect or rigctl: `cat.host` and `cat.port`.
3. **Use** it: **CAT** button on the touch screen, *CAT* card in the WebUI, *Rotor > Radio (CAT)* in the app, or the box's **rigctld** (port 4532) from GPredict, WSJT-X…
4. **Satellites**: with the tracker in SAT mode, the app sends the chosen transmitter and the range rate to the box; the box corrects the downlink (and uplink) Doppler, and on a new satellite sets the mode, split and CTCSS tone (the one typed in the app or the one in the transmitter's description). GPredict can do it directly through the box's rigctld.

**Listen** (Raspberry / Linux, receiver through SDRconnect): the *Escuchar* button of Radio (CAT) brings the sound of the receiver to the browser, with a volume control and a level indicator; it is only asked for while somebody listens. Details in [CAT.md](CAT.md).

**Decoder** (Raspberry / Linux): the *Descodificador* card of Radio (CAT) turns what is received in CW, RTTY and BPSK31 / 63 into text; touch the signal on its waterfall to set the tone there. Receive only.

**Beacons** (Raspberry / Linux): the *Balizas* card of Radio (CAT) lists what is heard in FT8, FT4, WSPR and FST4W, and the CW beacons that identify with "DE" (with the decoder in CW): time, mode, signal, frequency, message and, when a locator is given, distance and bearing, with *Apuntar* to turn the rotor towards the station. The receiver must be in USB with the dial on the band frequency, and the computer clock must be right. The installer builds the decoders; when they are missing the mode shows «sin instalar». Receive only. Details in [CAT.md](CAT.md).

**PTT**: off by default (`cat.ptt: false`). When on, it only transmits while held and is released after `cat.pttMaxS` seconds. Receivers (SDRconnect, SDR++) have no PTT.

**Bands and memories**: every ham band (160 m … 23 cm) remembers its last frequency and mode; going back to it restores them (`cat.bands`). Up to **20 memories** with name, frequency, mode, uplink (split) and CTCSS tone (`cat.mem`). On the screen, tapping the frequency opens the **keypad** (MHz) with the band buttons; *⚙ > Memorias* has the list (tap = tune; *Borrar* = delete), *Guardar* (save), *Split*, the **CTCSS tone** (− / +, the 50-tone table) and the **filter** (SDRconnect). Same in the WebUI and the app (`catset` `band` / `bw` and `mem` commands).

**Raspberry / Linux with Hamlib**: the radio is picked from the list of the installed Hamlib (search box in *Emisora (CAT)*), and *Radio (CAT)* also has **Funciones de la emisora** (radio functions): CW text, the radio's own memories, scan, power and, with the FT-891, keyer memories and voice messages. Details in [CAT.md](CAT.md#funciones-de-la-emisora-hamlib) (in Spanish).

**Antenna** (*⚙ > Antena* on the screen, CAT card in the WebUI):
- **Signal sweep**: the rotor turns (0-355° in 5° steps by default), waits at each point to settle, reads the S-meter (`lv`, dB over S9) and draws the **polar plot**; at the end it gives the maximum (refined with a parabola) and *Apuntar al máximo* points there. With a microSD, CSV in `/rotor/sweep-YYYYMMDD-HHMMSS.csv` (Raspberry Pi: `/var/lib/aprs-lora-plus-rotor/sweeps`). Shows where a signal comes from, or the antenna pattern with a beacon.
- **Auto-peak ±10°**: the same sweep in 2° steps around where it points, ending at the maximum (`peak` command). On the Raspberry Pi with an SDR probe (`peak.host`) that one is used instead.
- **IBP beacons** of the NCDXF / IARU: with the radio on 14.100, 18.110, 21.150, 24.930 or 28.200 MHz, the rotor points every 10 s at the beacon on the air (18 beacons, 3-minute cycle), short or long path (`track` `ibp`). The screen and the WebUI show which one, where, the distance and the seconds left.

## 13. Control by APRS messages (LoRa)

On boards with a LoRa module (ESP32 / ESP32-S3 with an external module, Pico with the SX1262 HAT), or on the Raspberry Pi with a KISS TNC. Default radio settings: 433.775 MHz, SF12, BW 125 kHz, CR 4/5 (`lora.*`).

Send an APRS message to the rotor's callsign (`aprs.call`):

| Message | Action |
|---|---|
| `P 123 45` / `AZ 123 EL 45` | go to azimuth 123°, elevation 45° |
| `P 123` | azimuth only |
| `PARK` / `STOP` | park / stop |
| `?` | current position |
| `HELP` | list of commands |

- **Who may send**: the callsigns in `aprs.allow`. `EA7JRS` matches any SSID; with an empty list, only the rotor's base callsign.
- **TOTP code** (optional, `aprs.totp`): a base32 secret from any authenticator app. Append it at the end: `P 123 45 492039`. It cannot be reused and it needs the time (NTP).
- **Replies**: `ack` and `GO AZ 123 EL 45`, `… OK`, `… MOVING` or `ERR …`.
- **Status beacon** every `aprs.beaconMin` minutes.

LoRa APRS is slow: it is not for satellite tracking. More in [APRS_CONTROL.md](APRS_CONTROL.md) (in Spanish).

## 14. Raspberry Pi

As your normal user, not as `root`: only the commands that need it carry `sudo`.

```sh
sudo mkdir -p /opt/APRS-LoRa-Plus-Rotor && sudo chown "$USER" /opt/APRS-LoRa-Plus-Rotor
git clone https://github.com/EA7JRS/APRS-LoRa-Plus-Rotor /opt/APRS-LoRa-Plus-Rotor
cd /opt/APRS-LoRa-Plus-Rotor
sudo raspberrypi/install.sh    # Zero 2 W as a USB GS-232B for the PC: sudo raspberrypi/install.sh --gadget
```

Install with your normal user and `sudo`, not from a root session (`su -`, `sudo -i`); `install.sh` warns if run that way. The code stays in `/opt/APRS-LoRa-Plus-Rotor` and the installed program in `/opt/aprs-lora-plus-rotor` (lower case: a different folder); the configuration, in `/etc/aprs-lora-plus-rotor`, is never overwritten. When it ends, the installer prints the WebUI address with its port. Step by step, updating and common failures (in Spanish): [RASPBERRY_PI.md](RASPBERRY_PI.md#instalación).

Models: **Pi 3B / 3B+, 4B / 400, 5 and Zero 2 W** (Bookworm or later). `install.sh` detects the model: on the 3B+ and the Zero 2 W the GPS uses the mini UART and there is no second UART for the screen by cable (USB-serial adapter); on the Pi 5 the GPS uses `ttyAMA0`, the screen `uart3-pi5`, and its own clock is turned off so the Uputronics one rules (`PI5_RTC=1` keeps it). Table in [RASPBERRY_PI.md](RASPBERRY_PI.md#modelos) (Spanish).

1. Find your controller in `rotctl -l` (601 GS-232A, 603 GS-232B, 202 EasyComm II, 901 Rot2Prog, 903 MD-01/02, 1 Dummy for testing).
2. In the WebUI (`http://IP:8080`) or in `/etc/aprs-lora-plus-rotor/config.json`:
   ```json
   "hamlib": { "model": 603, "device": "/dev/serial/by-id/...", "speed": 9600 }
   ```
3. Ports: rotctld 4533, JSON 4534, WebUI 8080. Bluetooth: BLE for the app and SPP for the tracker. APRS through a KISS TNC (`aprs.kiss` = `tcp:IP:8001` for a tracker or iGate in KISS mode, or `serial:/dev/ttyACM0:115200`).
4. Log: `journalctl -u aprs-lora-plus-rotor -f`.
5. **Recovers by itself**: if one part of the program (sky tracking, radio, TLE, GPS, network…) fails with an error, it is restarted a few seconds later and *Información* shows the task and the error. If the whole program hangs, systemd restarts it after 30 s (`WatchdogSec`). The stepper motor position and the configuration are saved with the write forced to the card (a power cut does not leave them empty); the configuration also keeps the previous version in `config.json.bak`, used if the main file cannot be read.

**No controller, with stepper motors** (Waveshare Stepper Motor HAT) and **its own GPS** (Uputronics GPS/RTC HAT):

```sh
sudo raspberrypi/install.sh --stepper --gps && sudo reboot
```

- `"driver": "stepper"`: motor 1 = azimuth, motor 2 = elevation. In `stepper.az` / `stepper.el` set the microsteps of the DIP switches (`micro`, 32 from the factory), the gear ratio (`gear`), the speed (`dps`) and the acceleration (`accel`). The WebUI (⚙ menu > **Antena** / Antenna) shows, for the chosen microstep, the exact DIP positions (D0-D2 azimuth, D3-D5 elevation) and the HAT's current/supply settings.
- The position is counted in steps and saved when it stops. Set it with **Corregir desfase** (offset fix: WebUI calibration, *Offset* in the app) or with one limit switch per axis (`home`, searched at start-up or with the `home` command).
- **Gain calibration** (if you don't know the exact gear ratio): ⚙ menu > **Antena** > *Calibrar ganancia*. Mark a point, move the axis by hand to another reference, type the real degrees turned and the system computes the real `gear` and applies it (`calstep` command).
- **Inmarsat calibration**: the FB250+ dome is a FleetBroadband terminal; in *Calibrar con Inmarsat* point at the geostationary satellite using the GPS, peak its beacon and press **Fijar aquí** to make the azimuth/elevation zero absolute (`inmarsat` command).
- **Open-loop reliability**: optionally, a magnetic **AS5600 encoder** per axis detects lost steps (wind, ice) and warns or corrects the position (`stepper.<axis>.enc`); and the **TMC2209 over UART** sets current, microsteps and StallGuard, with **sensorless homing** (no limit switch: the motor stall acts as the stop). See [RASPBERRY_HATS.md](RASPBERRY_HATS.md) (Spanish).
- **Pointing model and auto-peak**: to refine pointing, add several references of known position (Sun, Moon, Inmarsat), centre them and press *Ajustar* (fit): it corrects the mount's mechanical misalignment and applies to all pointing. With an SDR power probe, **auto-peak** scans a grid and finds the maximum by itself. See [POINTING.md](POINTING.md) (Spanish).
- `gps.on`: the GPS position is used for the beacon, the sun and moon and the declination; the time with PPS goes to NTPsec and the HAT's clock keeps it without a network.
- **Frozen position when stationary** (`gps.hold`, on by default): a GPS fix wanders a few metres even when the antenna isn't moving, which would make the sun/moon/satellite aim wander too. The filter freezes the position while you're stopped and only follows the live fix when you actually move (car / boat); it's the same speed filter as the tracker (hysteresis with two thresholds, `gps.holdStart`/`gps.holdStop`, and 3 reads). The WebUI GPS card shows "fijo". Also, with `gps.ublox` the receiver does its own static hold: `m8` for the Uputronics GPS/RTC HAT (u-blox 8), `m10` for a MAX-M10S and `x20` for a ZED-X20P. See [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Both HATs use GPIO18** (motor 2 STEP and PPS): wire pin 12 of the Stepper HAT to pin 37 of the Pi (GPIO26) and set `stepper.el.step: 26` (`install.sh` does it), or use azimuth only.
- **Third axis (inclination / cross-level)** for stabilised antennas such as the Satlink FB250+ dome: it goes on a separate driver (**TMC2209**) on free GPIOs (STEP 5, DIR 6, ENABLE 23, active low); off by default (`stepper.x.on`). It is independent of az/el; commanded from API / WebUI / app (`axis` command). On a **mobile** install (car / boat), with attitude compensation (`att.on`) and `att.level`, the axis **auto-levels** the roll: it turns to cancel the heel up to its limit and the az/el trims the rest, keeping the antenna on target. Limits `stepper.minX`/`maxX` (±41.25° by default). See [ATTITUDE.md](ATTITUDE.md) and [RASPBERRY_HATS.md](RASPBERRY_HATS.md) (Spanish).
- **Antenna selector**: the same box drives different antennas by choosing a profile. `fb250plus` (FB250+ dome, 3 axes, 1/16 microstep) and `generic-2axis` ship in; your own go in `/etc/aprs-lora-plus-rotor/antennas/`. Commands `antennas` (list) and `antenna` (select): it loads the mechanical data over `stepper` and reboots. See [RASPBERRY_HATS.md](RASPBERRY_HATS.md#selector-de-antenas).
- **Radio astronomy (H1 line, 1420 MHz)**: the rotor tracks a **fixed point in the sky** with Earth's sidereal rotation (WebUI **📡 H1** button): type RA/Dec (J2000) or galactic *l*/*b*, or pick a source (galactic centre, Cygnus, Cassiopeia A…). For a drift scan, point and stop tracking. Pointing only; reception is on the SDR. See [RADIOASTRONOMIA.md](RADIOASTRONOMIA.md) (Spanish).
- **Sea Tel marine antenna**: with `sudo raspberrypi/install.sh --seatel` the box drives a Sea Tel antenna over RS422 (the `seatel_rotctld` program presents it as a Hamlib rotor on port 4543; the daemon uses it with `driver` hamlib `model` 2). Sun/Moon/satellite/H1 tracking, the app and the WebUI all work with it. **No stop command: it is not an emergency stop.** See [SEATEL.md](SEATEL.md) and the [manual](Manual_seatel_rotctld.pdf) (Spanish).

**Pairing the Pi** (all three can be used at the same time):

- **LCD-7 / LCD-7B screen over WiFi**: on the screen, `"driver": 2` and `"remote": {"host": "<Pi IP>", "port": 4533}`. It is a client of the Pi's rotctld: it takes its limits, reads the position and sends move, stop and park; with no answer it shows the **LINK** fault and reconnects by itself.
- **Screen by cable**: `sudo raspberrypi/install.sh --link-uart` (Pi 4: `uart4`, Pi 5: `uart3-pi5`, on GPIO8 TX / GPIO9 RX; `/dev/rotor-link` as a GS-232B at 9600; Pi 3 and Zero 2 W with a 3.3 V USB-serial adapter). Wiring: screen TX (GPIO43) to Pi pin 21, RX (GPIO44) to pin 24, GND to pin 25. On the screen, `driver` 1, `serial.proto` 1, `serial.baud` 9600.
- **App over Bluetooth**: Rotor tab → scan → the Pi; Android asks to pair with no number and the app sends the box PIN. Do not set `dtoverlay=disable-bt`.

More in [RASPBERRY_PI.md](RASPBERRY_PI.md) and [RASPBERRY_HATS.md](RASPBERRY_HATS.md) (in Spanish).

## 15. Safety and security

- **Change the PIN** (`pin`): it protects the app, the WebUI and the JSON protocol. If the WebUI will be reachable from outside your network, also set `net.webPass`.
- **The rotor protects itself**: it stops at the end stops (`limitMargin`), reports a fault on a stall (`stallMs`) and switches everything off if the sensor stops reading. After a fault, a new position command or *Borrar fallo* (clear fault) re-arms it.
- **At power-up** the pins float for a moment: fit 10 kΩ base-to-ground resistors (or use a ULN2003) so the rotor does not move.
- **Wind** (`wind`): `on` (off by default), `park` (gust in m/s to park, 15), `resume` (m/s to resume, 10), `hold` (minutes without strong gusts, 15). While parked the screen, WebUI and app show "WIND" and the wind, and the rotor rejects any movement (STOP and Park still work). Without new data it stays parked; *Borrar fallo* (clear fault) releases it by hand until the next strong gust. The data comes from the internet (the nearest weather station, every 15 min): it does not replace an anemometer on the tower.
- **Anemometer on the box** (`wind.anemoPin`, `wind.kmhPerHz`, `wind.pullup`): a cup anemometer with a reed switch (closes as the magnet passes), between a board pin and ground. The box counts the pulses and every second feeds the protection with the 2-minute average wind and the gust (the highest 3-second average of the last 2 minutes); the app's internet weather is no longer used. `kmhPerHz` = km/h per pulse per second: 2.4 for cheap weather-station ones (Misol, Fine Offset, SparkFun), 3.62 for the Davis 6410; if unknown, compare it with another anemometer: the box data shows the pulses per second. Wiring in [HARDWARE.md](HARDWARE.md). A cut cable reads 0 m/s: check it now and then.
- **Radio PTT**: off unless `cat.ptt: true`; only while held and with a time limit (`cat.pttMaxS`).
- **Raspberry / Linux**: the service runs as root (Bluetooth, GPIO and serial ports need it) but sandboxed by systemd (`hardening.conf`): it cannot write to the system outside its configuration, `/var/lib/aprs-lora-plus-rotor` and `/opt`, load kernel modules, change the hostname or gain privileges. If something stops working because of it, remove it (see [RASPBERRY_PI.md](RASPBERRY_PI.md#seguridad-del-servicio)).
- **APRS**: callsign list and, better, a TOTP code. The content travels unencrypted, as amateur radio rules require.

## 16. Updates and LED

- **WebUI → Actualizar firmware** (or `http://APRS-Rotor.local/update`): upload the release `firmware.bin`. Not available on 4 MB ESP32 boards; use the web installer.
- **Raspberry Pi → WebUI → Acerca de → "Actualización" card** (*Buscar actualización* checks GitHub, a notice on the panel when there is a new version, manual or automatic mode within a local time window; *Actualizar ahora*): runs `git pull` and re-runs `install.sh` with the options you installed with (keeps your configuration and restarts). No SSH needed. (You can still do it by hand: `cd ~/APRS-LoRa-Plus-Rotor && git pull && cd raspberrypi && sudo raspberrypi/install.sh --stepper --gps`.)
- **Web installer**: always works and keeps the configuration unless you choose to erase.
- **Version**: all APRS LoRa+ projects share the same number; update the tracker, the rotor and the app together.
- **Status LED** (boards that have one): steady = moving; fast blink = fault; slow flash = idle.

## 17. Troubleshooting

| Symptom | What to do |
|---|---|
| I cannot see the APRS-Rotor WiFi | Wait 30 s after power-up; in client mode, it reopens when it cannot join your network |
| `APRS-Rotor.local` does not answer | Use the IP (from your router or the ⚙ screen); older Android versions do not resolve `.local` |
| It does not move and reports a fault | *Borrar fallo* (clear fault); check the end stops, the stall timer (`stallMs`) and the raw reading |
| It turns the wrong way | Swap `pinA` / `pinB` or recalibrate points A and B |
| The reading jumps | 100 nF at the ADC input, lower `filter`, ADS1115 |
| It overshoots and comes back | Raise `deadband` / `restart`; with PWM, widen `slowZone` |
| The app cannot send commands | PIN differs from the box; *Send PIN* |
| GPredict does not connect | Port 4533, `net.rotctld: true`, same network, firewall |
| The radio does not answer (CAT) | Same baud rate on box and radio (CI-V: not "Auto"), CI-V address, RX/TX crossed, common ground; with SDRconnect, its API on and port 5454 |
| `catset: rejected` with an SDRplay | The rotor has no link to SDRconnect's WebSocket API: the CAT points at port 50000 (that is server mode, `SDRconnect --server`, and it will not do), `SDRconnect_headless --websocket_port=5454` is not running, or another program holds the SDRplay (Navtex, Wefax, SDR++). Details in [CAT.md](CAT.md#sdrconnect-en-linux-sin-pantalla-dos-programas-y-dos-puertos) (in Spanish) |
| The tracker does not move the rotor | *Antenna rotor* enabled, right transport and host; try `rotctl -m 2 -r IP:4533 p` from a PC |
| APRS replies `ERR no time` | No time for the TOTP: the board needs WiFi with NTP |
| I forgot the PIN | Reinstall with the web installer choosing **erase** (back to factory settings) |

## 18. Reference

| Port | Service |
|---|---|
| 80 (boards) / 8080 (Raspberry Pi) | WebUI and `/update` |
| 4533 | rotctld (Hamlib NET rotctl) |
| 4534 | JSON protocol (app over WiFi) |
| 4532 | radio rigctld (Hamlib NET rigctl, with CAT) |
| BLE `4c6f5261-2b00-4ea7-b000-000000000001` | JSON protocol (app) |

Documents (in Spanish): [CONFIG.md](CONFIG.md) (all options) · [CAT.md](CAT.md) (radios and SDR) · [HARDWARE.md](HARDWARE.md) (wiring) · [CONTROL_PROTOCOL.md](CONTROL_PROTOCOL.md) (JSON protocol) · [APRS_CONTROL.md](APRS_CONTROL.md) · [INTEGRATION.md](INTEGRATION.md) · [RASPBERRY_PI.md](RASPBERRY_PI.md) · [WAVESHARE_C5_LCD35.md](WAVESHARE_C5_LCD35.md) · [WAVESHARE_S3_AMOLED241.md](WAVESHARE_S3_AMOLED241.md) · [WAVESHARE_S3_LCD7B.md](WAVESHARE_S3_LCD7B.md).

**About**: APRS LoRa+ Rotor · © 2026 Manuel - EA7JRS · GPL-3.0-or-later · https://github.com/EA7JRS/APRS-LoRa-Plus. Protocol formats taken from Hamlib; screen font: DejaVu Sans.

## 19. Local network, heading and time

The box uses the same connectivity as the plotter and APRS LoRa+ Display (`firmware/lib/aprs_links` and `firmware/lib/plotter_core`, copied from the plotter with `tools/sync_links.sh`). It runs over the box's WiFi, as a client or with its own access point; the Pico does not have it. On the Raspberry Pi it is `lan.py`. It is set up in the `lan` group (WebUI, app > *Rotor* > configuration, [CONFIG.md](CONFIG.md)):

- **TCP server** (`lan.kind`): 1 NMEA 0183 (`lan.port` 10110), 2 gpsd (2947), 3 Signal K (8375). With `lan.host` empty it connects to the device providing the WiFi: the phone with the app and its NMEA server on.
- **UDP** (`lan.udp`): NMEA broadcast on the network, for example the 4″ wind instrument (10110).
- **OpenWeatherMap** (`lan.owmKey`): internet weather without the app, at the network position or at `aprs.lat` / `aprs.lon`.

What it is for:

1. **Wind** (`lan.wind`, on by default, with `wind.on`): the higher of apparent and true wind arriving over the network (MWV, Signal K) or the OpenWeatherMap wind goes to the wind protection. Measured wind takes precedence over the app's weather (`wx` is answered `ok` and ignored); the box's own anemometer takes precedence over everything.
2. **Position** (`lan.pos`, on by default): the gpsd, NMEA or Signal K position replaces `aprs.lat` / `aprs.lon` in the APRS beacon and the weather request.
3. **Heading** (`lan.heading`, off by default): with the rotor on a boat or a car, the azimuth requested and reported is **true**. The box subtracts the boat's heading (HDT, VHW or `navigation.headingTrue`; with a magnetic compass HDG / HDM, plus the declination: section 20) and re-aims when the heading changes by `lan.headStep` degrees (3) or more. Stopping, parking or moving by hand stops following. With no new heading it keeps the last one (`hdg.old` in the `pos` event). The park position (`parkAz`) is still relative to the bow. On a moving platform, or if the **mast is turned by the wind**, **attitude compensation** (`att.on`) additionally corrects **roll and pitch** (and mast yaw) by transforming az/el into the tilted rotor frame, for 2- and 3-axis antennas, from an IMU and a gyroscope (command `att`). With the antenna level and still, `att zero` takes the current attitude as the **mount zero** (starts from roll and pitch 0), so a sensor with a fixed tilt doesn't bias the aim. See [ATTITUDE.md](ATTITUDE.md) (Spanish).

**Time**: the box clock is set from the GPS time arriving over the network (RMC / ZDA from gpsd, the phone or the plotter) and, without GPS, from NTP: `wifi.ntp` defaults to `ntp.roa.es`, Spain's official time (Real Instituto y Observatorio de la Armada), with `hora.roa.es` and `pool.ntp.org` as backups. While the GPS time is current (6 h), NTP does not replace it. The `info` event says where it came from (`clock`). On the Raspberry Pi, `install.sh` sets up **NTPsec** with `nts1.roa.es` (time signed with NTS), `hora.roa.es`, `minuto.roa.es`, `pool.ntp.org` and the gpsd GPS if present (with PPS, around a microsecond); `NO_NTP=1` leaves it untouched. `ntpq -p` shows the servers.

**On the move** (boat or vehicle with the local network): above the dial, on the WebUI and the screen, the **heading** on the left (green; grey when stale) and the **speed** on the right (WebUI in the *GPS* unit; screen in knots). On the dial, the **bow** as a small green triangle, and the **wind** as a triangle on the rim pointing inwards from where it blows: **R** blue the true wind and **A** orange the apparent (needs the heading). Without that data nothing is drawn.

**Gyros at the antenna** (S3 / C5 boards and Raspberry Pi; [GYRO.md](GYRO.md), in Spanish): one sensor on the **base** (mast) and one on the **head** (antenna), away from the board. They arrive over NMEA 2000 (XIAO ESP32-S3 + CAN + BNO085 node, `node/gyro_node`) or RS485 Modbus (WitMotion IMU). The base, with the compass, gives a fast heading to aim **ahead** (`gyro.leadMs`) every 200 ms. The head measures where the antenna really points and **holds** it when the wind turns it; if it cannot, fault **SLIP**. Settings in *Ajustes > Sensores*, *Giroscopios* line on the Panel, row in the screen's *⚙ > Información* and the **Cero de la cabeza** (head zero) button.

## 20. Sun, moon, declination and Beaufort

The formulas are the plotter's (`firmware/lib/plotter_core`: `astro`, `wmm`, `wind`; on the Raspberry Pi, `astro.py`, `wmm.py`), the same in every APRS LoRa+ device.

**Tracking the sun or the moon**, to measure the antenna with sun noise or for moonbounce (EME): WebUI > *Mando* > **Sol** («sun») / **Luna** («moon») / **Dejar de seguir** («stop tracking»), the app (*Rotor*) or the command `{"c":"track","t":"sun"}` (`moon`, `off`). The box computes the position every 2 s from the station position (`aprs.lat` / `aprs.lon`, or the network one with `lan.pos`) and the time (GPS or NTP), and aims when the body has moved `sky.step` degrees (1) or more; the moon includes the parallax (up to 1°) and, with `sky.refraction` (on by default), both include the mean refraction, which is what the antenna sees. Below `sky.minEl` (0°) it waits without moving and aims again when it rises. Any move, stop or park command (from the app, rotctld, APRS, the screen) stops tracking; so does parking for wind. Accuracy: about 0.03°. With no position or no time it answers `err` and says so. The touch screen shows «Siguiendo la luna 162,4° / 22,7°» («tracking the moon») or «Luna bajo el horizonte (−17°): esperando» («moon below the horizon: waiting»); the `pos` event carries `trk`.

**Magnetic declination**: with a compass that only gives a magnetic heading (HDG / HDM), the box adds the declination from the **World Magnetic Model** (WMM2025, by NOAA and the British Geological Survey, valid until 2030) at the station position (`lan.magAuto`, on by default). Without a position, or with `lan.magAuto` set to `false`, it uses `lan.magVar`. The `pos` event reports the one applied in `hdg.dec`.

**Beaufort force**: next to the wind on the screen («12/20 m/s F6»), in the WebUI and in the `pos` event (`wind.bf`, from the mean wind).

**Balloons (HAB)**: **HAB** (with the APRS balloon symbol) button in the Panel *Seguir* (follow) card (with the balloon callsign, or empty) or `{"c":"track","t":"hab","call":"EA7XYZ-11"}`. The rotor points in azimuth and **elevation** at the balloon using the altitude in its beacon («/A=» or the compressed position's), the station height and the Earth's curvature, and between beacons it estimates where it is from its speed (up to `hab.predictS`). **Automatic** (`hab.auto`, on by default): when it hears a balloon (APRS symbol «/O», SSID −11 or above `hab.autoAlt` without being an aircraft) the rotor follows it if it is free, with no other tracking or commands within `hab.holdS` (5 min). Beacons come from the board's LoRa radio, the Raspberry's KISS TNC or the app (`hab` command). Settings in *Estación > Globos (HAB)*; the *Objetivo* (target) card shows callsign, altitude, vertical speed, distance and beacon age, and the board screen shows it in the status line.

**APRS stations, ships and aircraft**: **APRS**, **AIS** and **ADS-B** buttons in *Seguir*. Each opens its list, sorted by distance with azimuth, elevation, altitude and age; tapping a row follows it (azimuth and elevation, estimated between positions). The **APRS** list comes from what the box hears on the air (board LoRa, Raspberry KISS TNC), from the app and from **aprs.fi**: with its API key (*Estación > aprs.fi*) you type callsigns and fetch their last position (aprs.fi only searches by callsign, it has no "nearby stations"). The **AIS** list comes from an AIS receiver on the network: AIS-catcher (TCP server `-S 5012` or UDP output `-u <box ip> <port>`; NMEA or already decoded with `JSON_FULL on`, detected automatically), AISHub's AIS dispatcher, OpenCPN…, from the local network NMEA and from NMEA 2000. The **ADS-B** list comes from the SBS / BaseStation port (30003) of Flightradar24's fr24feed (enable it in its settings), dump1090 or readsb. Receivers in *Red local > Receptores AIS y ADS-B*. With an aircraft the rotor re-aims every half second; it needs a fast rotor. Tap the *Ir a* (go to) or *Seguir* card title to collapse or expand it.

## 21. Movement log (microSD)

LCD-7, LCD-7B, ESP32-C5-Touch-LCD-3.5 and 2.41" AMOLED: with a FAT32 card, `log.sd` writes one CSV per day (UTC) to `/rotor/YYYY-MM-DD.csv`: commands (`MOVE` with the target), position every `log.everyS` s (5) while moving, `STOP`, `MANUAL` and faults (`FAULT` / `CLEAR`, wind included). Days older than `log.keepDays` (90) are deleted. List and download at `http://<box>/sd` (link in the WebUI info line). On by default on the LCD-7; off on the 7B, the C5 and the AMOLED (on the 7B the dummy CS GPIO `log.cs` 6 is the potentiometer pin: pick another). The **C5** shares the display SPI bus (CS GPIO 9) and needs **JP8 switch 2 ON**; the **AMOLED** uses 1-bit SDMMC (CLK 4, CMD 5, D0 6). On both, `log.cs` is not used. Details in [WAVESHARE_S3_LCD7.md](WAVESHARE_S3_LCD7.md#registro-de-movimientos-microsd) (Spanish).

## 22. Point-to-point link (P2P)

Point at **another station** by computing azimuth and elevation from your own position (GPS, network or fixed). If both units do it they end up **mutually aligned**: fixed SHF point-to-point links, or two mobile stations (boat, vehicle) tracking each other live. It is a `track` target: `p2p` (alongside sun and moon).

The other end's position comes from `p2p.src`: **fixed** (Maidenhead locator or coordinates), **network** (the app sends it with the `peer` command) or **APRS** (it hears the beacon of callsign `p2p.call`). The `pos` event carries `trk` with the az/el toward the other end and the distance in km. Details in [P2P.md](P2P.md) (Spanish).

## 23. Satellite tracking (SAT)

**Raspberry Pi only.** Track a satellite with the rotor: the box downloads the satellite data, computes az/el with **SGP4** from your own position (GPS, network or fixed) and points the antenna. WebUI > *Mando* > **🛰 SAT** opens the picker: satellites with their next pass (UTC time and max elevation), the ones up now on top, a **search box**, **category filters** (Amateur, CubeSats, SatNOGS, Weather, Geo, LoRa, Stations…) and an **Activos** (active) filter — the ones AMSAT heard in 24 h, with a green dot — and **Actualizar TLE** (update TLE). On selecting one, the *Objetivo* card shows `🛰 name`, az/el, max elevation, LOS and distance. The data comes from the **same project file the Android app uses** (`satdata` branch, `sats_all.txt`; set `sat.tleUrl`, plain TLE also accepted); active status from **AMSAT Status** (`sat.amsat`). Commands: `{"c":"sats"}` (list, with `grp` and `act`), `{"c":"track","t":"sat","id":"ISS (ZARYA)"}` (select and track; `id` = name or catalog number), `{"c":"tle"}` (update). Refreshes every `sat.refreshH` hours and the chosen satellite is remembered in `sat.name`. Computed with the vendored `sgp4` sub-package (MIT). Details in [SAT.md](SAT.md) (Spanish).

## 24. Board sensors and CAN bus

- **Inclinometer (QMI8658 IMU; C5-LCD-3.5 and 2.41" AMOLED)**: the board measures its tilt with the (filtered) accelerometer. Two uses:
  - **Rotor base** (`imu.use` 1): the box is fixed to the base (screen up) and its roll and pitch go in like the app's `att` command; with `att.on` the rotor compensates the tilt (boat, car, leaning mast). Signs and zero with `att.*` (tare with `{"c":"att","zero":true}`).
  - **Elevation sensor** (`direct.el.sensor` 3): the board is mounted on the antenna boom with axis `imu.axis` (0 X, 1 Y, 2 Z; `imu.sign` −1 if reversed) along the boom; the reading is already degrees (uncalibrated, 0 = horizontal); fine-tune with *Point A / B*. No elevation potentiometer needed.
- **Temperature and humidity (SHTC3, C5)** inside the box (the electronics warm it a few degrees).
- **Battery**: C5 through the AXP2101 (%, voltage, charging, USB); AMOLED through the GPIO17 voltage (1/3 divider, approximate %).
- Shown on the screen (*⚙ > Información*: Batería, Caja, Inclinación), in the WebUI and in the app (`info` event, `box` object; `caps.imu`).
- **CAN (LCD-7 and LCD-7B)**: `can.on` listens to an **NMEA 2000** bus (250 kbit/s, `can.kbps`) on the board CAN connector, without transmitting or acknowledging frames. The boat's heading, wind, position and time go in like the local network (§19): heading compensates azimuth (`lan.heading`), wind protects the rotor (`lan.wind`, source `n2k`), position feeds sun, moon, satellites and the beacon (`lan.pos`) and the boat GPS time sets the clock. **With CAN on, the native USB port stops working** (they share pins 19 / 20; the expander selects one): use the box over Wi-Fi. The bus needs its 120 Ω termination at the ends (an NMEA 2000 network already has it).
- All **untested on the boards**.
