# APRS LoRa+ Rotor — Quick start guide

*Version 5.5.5 · © 2026 Manuel - EA7JRS · [Español](QUICKSTART_ES.md) · Full manual: [MANUAL_EN.md](MANUAL_EN.md)*

Hamlib-compatible antenna rotor controller. It is driven by the APRS LoRa+ tracker, the APRS LoRa+ Android app, its own touch screen (Waveshare boards) and any Hamlib program (GPredict, Look4Sat, PstRotator…).

## 1. Choose a board

| Board | Use |
|---|---|
| ESP32 DevKit (`esp32dev`) | Direct drive or gateway; the only one with Classic Bluetooth (SPP) for a tracker with the original ESP32 |
| ESP32-S3 DevKitC-1 (`esp32s3`) | Direct drive or gateway, BLE for the app |
| Waveshare ESP32-C5-Touch-LCD-3.5 (`waveshare_c5_lcd35`) | Box with a 3.5" touch screen (2.4 and 5 GHz WiFi) |
| Waveshare ESP32-S3-Touch-AMOLED-2.41 (`waveshare_s3_amoled241`) | Box with a landscape AMOLED screen |
| Waveshare ESP32-S3-Touch-LCD-7B (`waveshare_s3_lcd7b`) | Box with a 7" screen (the APRS LoRa+ Display board); relays through a PCF8574 board on I2C |
| Waveshare ESP32-S3-Touch-LCD-7 (`waveshare_s3_lcd7`) | Box with an 800 × 480 7" screen; serial or RS485 gateway to a controller (no relay board: the expander takes the I2C, see [WAVESHARE_S3_LCD7.md](WAVESHARE_S3_LCD7.md), Spanish) |
| Raspberry Pi Pico 2 W / Pico 2 (`pico2w`, `pico2`) | Direct drive or gateway; LoRa with the SX1262 HAT |
| Raspberry Pi (Zero 2 W, 3B / 3B+, 4, 5; `install.sh` detects the model) | Any Hamlib rotor through its controller, or two stepper motors with the Waveshare Stepper Motor HAT and GPS with the Uputronics GPS/RTC HAT (`install.sh --stepper --gps`, see [RASPBERRY_HATS.md](RASPBERRY_HATS.md), Spanish); with an LCD-7 / 7B screen over WiFi (`driver` 2) or by cable (`--link-uart`) and the app over Bluetooth |

## 2. Install the firmware

1. Open **https://ea7jrs.github.io/APRS-LoRa-Plus/install/** in Chrome or Edge.
2. Choose **Rotor**, plug the board in by USB and press **Install**.
3. Pico 2: download the `.uf2`, hold **BOOTSEL** while plugging it in and copy the file to the drive that appears.

## 3. First setup

1. Join the **APRS-Rotor** WiFi (password `aprsrotor`).
2. Open **http://192.168.4.1/** (user `admin`, password `123456`).
3. In the WebUI (categories in the column opened by the header gear ⚙, a single **Guardar** = save at the top):
   - **Conectividad**: *Buscar redes* (scan), pick yours and type the password.
   - **Estación**: your callsign with an SSID (e.g. `EA7JRS-12`) and **change the PIN** `123456`.
   - **Rotor**: direct drive, serial gateway to a commercial controller or another box's rotctld.
   - Press **Guardar**: the box restarts.
4. Once on your network, the WebUI is at **http://aprs-rotor.local/** (or the router's IP; the screen shows it in *⚙ > Información*).

If the board cannot join your WiFi within 30 s, it opens the **APRS-Rotor** access point so you can fix it and keeps looking for your network: when it comes back, it joins and turns the access point off.

## 4. Connect the rotor

> ⚠️ The boards run at **3.3 V**. Never connect the controller lines straight to a pin.

**Direct drive (Yaesu G-5500 through the 8-pin DIN):**

| DIN | Function | To the board |
|---|---|---|
| 6 | AZ position (2-4.5 V) | 10 kΩ / 18 kΩ divider → AZ ADC |
| 1 | EL position (2-4.5 V) | 10 kΩ / 18 kΩ divider → EL ADC |
| 2 / 4 | CW / CCW (to ground) | NPN transistor or ULN2003 ← AZ CW / CCW pins |
| 3 / 5 | UP / DOWN (to ground) | NPN transistor or ULN2003 ← EL UP / DOWN pins |
| 8 | ground | GND |

Default pins for each board: [HARDWARE.md](HARDWARE.md).

**Serial gateway:** board UART → MAX3232 → controller (GS-232A/B, Rot2Prog, MD-01/02, EasyComm II), or RS485 transceiver → bus controllers (`serial.proto` 4, `busId`, `azId`, `elId`). Set `serial.proto` and `serial.baud`. GS-232 / EasyComm / Rot2Prog over RS485: `serial.rs485: true` (on the LCD-7 / 7B, `rx` 16 / `tx` 15).

**microSD (LCD-7 / 7B):** movement log in `/rotor/YYYY-MM-DD.csv` (`log.sd`), download at `http://<box>/sd`.

## 5. Calibrate (direct drive only)

In the WebUI, **Calibración**: take the rotor to one end (e.g. 0°), type the degrees and press **Punto A aquí** (point A here); go to the other end (450°) and press **Punto B aquí**. Test with **Ir** (go) to 90°, 180° and 270°.

## 6. Use it

- **WebUI**: position, **Ir** (go), CCW / CW / UP / DOWN while pressed, **STOP**, **Park**.
- **Android app** (*Rotor* tab): scan for the box by Bluetooth or type `APRS-Rotor.local`, enter the PIN and drive it; in *Follow* the box follows the tracker, an APRS station or a CW beacon.
- **APRS LoRa+ tracker**: tracker WebUI → *Antenna rotor* → *Transport* = TCP, *Host* = `APRS-Rotor.local`, *Port* = 4533 (or Bluetooth SPP with an original ESP32).
- **GPredict / Look4Sat / PstRotator**: Hamlib "NET rotctl", `IP:4533`.
- **PC over USB**: the board shows up as a GS-232B (`rotctl -m 603 -r /dev/ttyUSB0`).
- **Touch screen**: hold a button to move; hold the compass for half a second, drag and release to aim. ◐ = auto / light / dark; ⚙ = **Ajustes** (brightness, dimming, restart), **Conectividad** (WiFi, IP, Bluetooth) and **Información** (with the clock and the donation QR). The C5 and the AMOLED keep the time in their PCF85063 clock and measure their tilt (IMU: base compensation or elevation reading) and battery; microSD on the LCD-7, 7B, C5 and AMOLED (`log.sd`); NMEA 2000 CAN on the LCD-7 / 7B (`can.on`, turns native USB off).
- **Wind (optional)**: with `wind.on: true` and the app's internet weather on, the box parks the rotor on gusts of `wind.park` m/s (15) or more. With a cup anemometer on the box (`wind.anemoPin`, `wind.kmhPerHz`), it uses that one instead of the internet data.
- **APRS messages over LoRa**: send `P 123 45` to the rotor's callsign (boards with a LoRa module).
- **Local network (optional)**: `lan` group: wind from the 4″ instrument or Signal K, position from gpsd or the phone and, on a boat or a car, true azimuth using the heading (`lan.heading`). The time comes from the network GPS or from `ntp.roa.es` (Spain's official time). See the [manual, section 19](MANUAL_EN.md#19-local-network-heading-and-time).
- **Sun and moon**: WebUI > *Mando* > *Sol* / *Luna* (sun noise, moonbounce), with `aprs.lat` / `aprs.lon` and the time. See [section 20](MANUAL_EN.md#20-sun-moon-declination-and-beaufort).
- **Satellites (SAT, Raspberry Pi only)**: WebUI > *Mando* > *🛰 SAT* picks a satellite from the amateur TLE (downloaded automatically) and tracks it with SGP4. See [section 23](MANUAL_EN.md#23-satellite-tracking-sat) and [SAT.md](SAT.md).
- **Radio or SDR (CAT, optional)**: radio on `cat.rx` / `cat.tx` (3.3 V; MAX3232 for RS-232), `cat.proto` (1 Icom, 2 Yaesu, 3 FT-817/857/897, 4 Kenwood/Elecraft, 5 SDRconnect for the RSPdx-R2, 6 SDR++/gqrx), `cat.baud`, `cat.civ` (Icom). Drive it with the **CAT** button on the screen, the WebUI, the app (*Radio (CAT)*, with satellite Doppler) or over rigctld on port 4532. PTT off unless `cat.ptt: true`. Tap the frequency for the keypad and bands; *⚙ > Memorias* (20 memories, split, CTCSS, filter) and *⚙ > Antena* (polar signal sweep, S-meter auto-peak, IBP beacons). See [CAT.md](CAT.md).
- **Point-to-point (P2P)**: `track` > *P2P* to point at another station (locator, the app or APRS); two boxes align to each other. See [section 22](MANUAL_EN.md#22-point-to-point-link-p2p).
- **Raspberry Pi with HAT**: stepper motors (Waveshare Stepper Motor HAT, 2 axes) + a **TMC2209** for the 3rd axis of stabilised antennas (FB250+ dome), with an **antenna selector** (`antenna`). The GPS **freezes the position when stationary** (`gps.hold`) so the aim doesn't wander, and can push the static hold to the u-blox receiver (`gps.ublox`: `m8` Uputronics, `m10` MAX-M10S, `x20` ZED-X20P). See [RASPBERRY_HATS.md](RASPBERRY_HATS.md).
- **Raspberry Pi recovers by itself**: a failing part of the program is restarted (warning in *Información*), systemd restarts it if it hangs (30 s watchdog), configuration and position are saved power-cut-safe and the service is sandboxed by systemd (`hardening.conf`; `NO_HARDEN=1` at install leaves it out). See [RASPBERRY_PI.md](RASPBERRY_PI.md#si-algo-falla-se-recupera-solo) (Spanish).
- **APRS, AIS and ADS-B**: buttons in *Seguir* with the list of what is heard (radio, app and aprs.fi; AIS receiver such as AIS-catcher / AISHub; fr24feed / dump1090 on 30003); tap one to follow it. Receivers in *Red local*, aprs.fi key in *Estación*.
- **Balloons (HAB)**: HAB button (APRS balloon symbol) in *Seguir*; with `hab.auto` the rotor follows by itself any balloon it hears over APRS (symbol /O, SSID −11 or very high).
- **Gyros at the antenna** (base and head, NMEA 2000 or RS485): aim ahead on the move and hold the antenna against the wind (SLIP fault). See [GYRO.md](GYRO.md).
- **On the move**: heading and speed above the dial, green bow and true (R) / apparent (A) wind as triangles on the rim (WebUI and screen).
- **Rotor + CAT**: split screen (rotor and radio together, sized to the window); the header **⛶** button puts any page in full screen.
- **WebUI appearance**: header ◐ button, Automatic / Light / Dark / Night (red) / Tactical (green or blue) (remembered in the browser). In **GPS**: **coordinate format** (Decimal / DMS / DM nautical) and **units** (Metric / Imperial / Nautical).

## Troubleshooting

| Symptom | What to check |
|---|---|
| It does not move and shows a fault | Press **Borrar fallo** (clear fault); check the stall timer (`stallMs`), the limits and the potentiometer reading |
| It turns the wrong way | Swap the axis `pinA` / `pinB`, or the degrees of points A and B |
| The reading jumps | 100 nF capacitor on the ADC input; stronger filter (lower `filter`) or an ADS1115 |
| The app cannot control it | The app PIN must match the box (`pin`) |
| GPredict does not connect | Port 4533, `net.rotctld` on, same network |
