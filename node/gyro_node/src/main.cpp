/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor.
 *
 * APRS LoRa+ Rotor is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * APRS LoRa+ Rotor is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with APRS LoRa+ Rotor. If not, see <https://www.gnu.org/licenses/>.
 */

// Nodo de giroscopio junto a la antena: XIAO ESP32-S3 + XIAO CAN Bus Expansion Board + BNO085.
// Cada 50 ms manda por NMEA 2000 la actitud (PGN 127257: yaw / pitch / roll) y la velocidad de giro (127251). La caja del
// rotor reconoce cada nodo por su direccion de origen (gyro.base / gyro.head). Yaw en sentido horario (como un compas) y
// giro positivo a estribor / a derechas. Ajustes por la consola USB (115200), guardados en la NVS:
//   STATUS             estado (direccion, lecturas, envios)
//   ADDR n             direccion preferida (0-251; tras reclamarla en el bus puede cambiar: STATUS dice la que tiene)
//   ROLE B | H         base (mastil) o cabeza (antena): solo el nombre del equipo en el bus
//   MAG 1 | 0          con magnetometro (rotation vector, yaw absoluto) o sin el (game rotation vector, sin tirones
//                      magneticos cerca de motores, pero con deriva lenta)
//   PSIGN 1 | -1       sentido del cabeceo (elevacion de la antena hacia arriba = positivo)
//   MHZ 16 | 8         cristal del MCP2515
//   APRS-INFO?         la pregunta del instalador web
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_BNO08x.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wvolatile"            // cabeceras de NMEA2000_mcp (++ / -- de volatile)
#include <NMEA2000_mcp.h>
#pragma GCC diagnostic pop
#include <N2kMessages.h>

static const int PIN_SDA = 5, PIN_SCL = 6;          // D4 / D5
static const int PIN_CAN_CS = 44;                    // D7 (XIAO CAN Bus Expansion Board)
static const uint32_t PERIOD_MS = 50;

static Preferences prefs;
static Adafruit_BNO08x bno(-1);
static tNMEA2000_mcp* bus = nullptr;
static uint8_t  addr = 40, role = 0, mhz = 16;
static bool     useMag = true;
static int      pitchSign = 1;
static bool     imuOk = false;
static double   yaw = NAN, pitch = NAN, roll = NAN, rate = NAN;   // radianes, radianes/s
static uint32_t reads = 0, sent = 0, sendErr = 0, lastSend = 0, lastRead = 0;
static uint8_t  sid = 0;

static const unsigned long TX_PGNS[] = {127257L, 127251L, 0};

static void imuReports() {
    bno.enableReport(useMag ? SH2_ROTATION_VECTOR : SH2_GAME_ROTATION_VECTOR, 20000);   // 50 Hz
    bno.enableReport(SH2_GYROSCOPE_CALIBRATED, 20000);
}

static void imuBegin() {
    Wire.begin(PIN_SDA, PIN_SCL);
    imuOk = bno.begin_I2C(0x4A, &Wire) || bno.begin_I2C(0x4B, &Wire);
    if (imuOk) imuReports();
    Serial.printf("BNO085: %s\n", imuOk ? "ok" : "no contesta (0x4A / 0x4B)");
}

static void canBegin() {
    bus = new tNMEA2000_mcp((unsigned char)PIN_CAN_CS, mhz == 8 ? MCP_8MHz : MCP_16MHz);
    bus->SetN2kCANMsgBufSize(8);
    char serial[16];
    const uint64_t efuse = ESP.getEfuseMac();
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) mac[i] = (uint8_t)(efuse >> (8 * i));
    snprintf(serial, sizeof serial, "%02X%02X%02X", mac[3], mac[4], mac[5]);
    bus->SetProductInformation(serial, 5306, role ? "APRS LoRa+ Rotor gyro (head)" : "APRS LoRa+ Rotor gyro (base)",
                               NODE_VERSION " (EA7JRS)", "XIAO ESP32-S3 + CAN + BNO085");
    // Navegacion (60), actitud del barco (140); fabricante 2046 = sin registrar
    const unsigned long unique = ((unsigned long)mac[3] << 16 | (unsigned long)mac[4] << 8 | mac[5]) & 0x1FFFFF;
    bus->SetDeviceInformation(unique, 140, 60, 2046);
    bus->ExtendTransmitMessages(TX_PGNS);
    bus->SetMode(tNMEA2000::N2km_NodeOnly, addr);
    bus->EnableForward(false);
    const bool ok = bus->Open();
    Serial.printf("NMEA 2000: %s, direccion preferida %u\n", ok ? "abierto" : "sin MCP2515", addr);
}

static void readImu() {
    if (!imuOk) return;
    if (bno.wasReset()) imuReports();
    sh2_SensorValue_t v;
    while (bno.getSensorEvent(&v)) {
        if (v.sensorId == SH2_ROTATION_VECTOR || v.sensorId == SH2_GAME_ROTATION_VECTOR) {
            const bool rv = v.sensorId == SH2_ROTATION_VECTOR;
            const double w = rv ? v.un.rotationVector.real : v.un.gameRotationVector.real;
            const double x = rv ? v.un.rotationVector.i : v.un.gameRotationVector.i;
            const double y = rv ? v.un.rotationVector.j : v.un.gameRotationVector.j;
            const double z = rv ? v.un.rotationVector.k : v.un.gameRotationVector.k;
            const double yawCcw = atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z));
            yaw = fmod(-yawCcw + 4 * M_PI, 2 * M_PI);          // sentido horario, 0-2pi
            const double sp = 2 * (w * y - z * x);
            pitch = pitchSign * (fabs(sp) >= 1 ? copysign(M_PI / 2, sp) : asin(sp));
            roll = atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y));
            reads++; lastRead = millis();
        } else if (v.sensorId == SH2_GYROSCOPE_CALIBRATED) {
            rate = -v.un.gyroscope.z;                           // positivo a derechas
        }
    }
}

static void sendData() {
    if (!bus || isnan(yaw) || millis() - lastRead > 500) return;
    tN2kMsg m;
    SetN2kPGN127257(m, sid, yaw, pitch, roll);
    if (bus->SendMsg(m)) sent++; else sendErr++;
    if (!isnan(rate)) {
        SetN2kPGN127251(m, sid, rate);
        if (!bus->SendMsg(m)) sendErr++;
    }
    sid = (uint8_t)((sid + 1) % 253);
}

static void status() {
    Serial.printf("APRS LoRa+ Rotor gyro node %s, %s, direccion %u (preferida %u), BNO085 %s, %s, lecturas %lu, envios %lu, errores %lu\n",
                  NODE_VERSION, role ? "cabeza" : "base", bus ? bus->GetN2kSource() : 0, addr, imuOk ? "ok" : "no",
                  useMag ? "con magnetometro" : "sin magnetometro", (unsigned long)reads, (unsigned long)sent, (unsigned long)sendErr);
    if (!isnan(yaw)) Serial.printf("yaw %.1f pitch %.1f roll %.1f giro %.2f grados/s\n", yaw * 180 / M_PI, pitch * 180 / M_PI,
                                   roll * 180 / M_PI, isnan(rate) ? 0.0 : rate * 180 / M_PI);
}

static void console() {
    static String line;
    while (Serial.available()) {
        const char c = (char)Serial.read();
        if (c != '\n' && c != '\r') { if (line.length() < 64) line += c; continue; }
        line.trim();
        if (!line.length()) continue;
        String up = line; up.toUpperCase();
        const int val = line.indexOf(' ') > 0 ? line.substring(line.indexOf(' ') + 1).toInt() : 0;
        if (up == "APRS-INFO?") Serial.printf("APRS-LoRa-Plus: device=rotor-gyro board=xiao_gyro_node version=%s chip=esp32s3 ota=0\n", NODE_VERSION);
        else if (up == "STATUS") status();
        else if (up.startsWith("ADDR ") && val >= 0 && val <= 251) { addr = (uint8_t)val; prefs.putUChar("addr", addr); Serial.println("ok, reinicia"); }
        else if (up == "ROLE B" || up == "ROLE H") { role = up.endsWith("H"); prefs.putUChar("role", role); Serial.println("ok, reinicia"); }
        else if (up == "MAG 1" || up == "MAG 0") { useMag = up.endsWith("1"); prefs.putBool("mag", useMag); if (imuOk) imuReports(); Serial.println("ok"); }
        else if (up == "PSIGN 1" || up == "PSIGN -1") { pitchSign = up.endsWith("-1") ? -1 : 1; prefs.putChar("psign", (int8_t)pitchSign); Serial.println("ok"); }
        else if (up == "MHZ 16" || up == "MHZ 8") { mhz = up.endsWith("8") ? 8 : 16; prefs.putUChar("mhz", mhz); Serial.println("ok, reinicia"); }
        else Serial.println("? STATUS | ADDR n | ROLE B|H | MAG 1|0 | PSIGN 1|-1 | MHZ 16|8");
        line = "";
    }
}

void setup() {
    Serial.begin(115200);
    delay(300);
    prefs.begin("gyro", false);
    addr = prefs.getUChar("addr", 40);
    role = prefs.getUChar("role", 0);
    useMag = prefs.getBool("mag", true);
    pitchSign = prefs.getChar("psign", 1) < 0 ? -1 : 1;
    mhz = prefs.getUChar("mhz", 16);
    Serial.printf("\nAPRS LoRa+ Rotor gyro node %s\n[INFO][Main] APRS LoRa+ (c) 2026 Manuel - EA7JRS\n", NODE_VERSION);
    imuBegin();
    canBegin();
}

void loop() {
    readImu();
    if (bus) {
        bus->ParseMessages();
        if (bus->ReadResetAddressChanged()) {               // otra direccion tras reclamarla: se recuerda
            addr = bus->GetN2kSource();
            prefs.putUChar("addr", addr);
            Serial.printf("NMEA 2000: direccion %u\n", addr);
        }
    }
    if (millis() - lastSend >= PERIOD_MS) { lastSend = millis(); sendData(); }
    console();
}
