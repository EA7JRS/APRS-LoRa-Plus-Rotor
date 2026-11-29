/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Reloj de la placa (RTC) PCF85063 / PCF85063A (I2C 0x51; ESP32-C5-Touch-LCD-3.5 y ESP32-S3-Touch-AMOLED-2.41):
// los 7 registros de la hora, de 0x04 (segundos) a 0x0A (año), en BCD y en UTC. Bit 7 de los segundos (OS): el oscilador
// se ha parado (sin pila) y la hora no vale. Registro 0x00 (Control_1): bit 5 STOP, bit 1 12_24 (0 = 24 h).
// Sin Arduino: lo prueba test_host.
#include <stdint.h>

namespace RC {
namespace Pcf85063 {

constexpr uint8_t ADDR = 0x51, REG_CTRL1 = 0x00, REG_TIME = 0x04;
constexpr uint8_t CTRL1_STOP = 0x20, CTRL1_12H = 0x02, SEC_OS = 0x80;
constexpr int64_t MIN_VALID = 1767225600;            // 2026-01-01: antes, el reloj no se ha puesto nunca

inline uint8_t toBcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
inline int fromBcd(uint8_t b) { return (b >> 4) * 10 + (b & 0x0f); }

// Días desde 1970-01-01 de una fecha (calendario gregoriano; H. Hinnant)
inline int64_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
inline void civilFromDays(int64_t z, int& y, int& m, int& d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    m = (int)(mp < 10 ? mp + 3 : mp - 9);
    y = (int)(yoe + era * 400 + (m <= 2));
}

// Registros 0x04-0x0A → segundos UNIX. false si el oscilador se paró, algún campo no vale o la fecha es anterior a 2026.
inline bool decode(const uint8_t r[7], int64_t& unixSec) {
    if (r[0] & SEC_OS) return false;
    const int s = fromBcd(r[0] & 0x7f), mi = fromBcd(r[1] & 0x7f), h = fromBcd(r[2] & 0x3f);
    const int d = fromBcd(r[3] & 0x3f), mo = fromBcd(r[5] & 0x1f), y = 2000 + fromBcd(r[6]);
    if (s > 59 || mi > 59 || h > 23 || d < 1 || d > 31 || mo < 1 || mo > 12) return false;
    if ((r[0] & 0x0f) > 9 || (r[1] & 0x0f) > 9 || (r[6] & 0x0f) > 9 || (r[6] >> 4) > 9) return false;
    unixSec = daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
    return unixSec >= MIN_VALID;
}

// Segundos UNIX → registros 0x04-0x0A (OS a 0; día de la semana 0 = domingo). Años 2000-2099.
inline void encode(int64_t unixSec, uint8_t r[7]) {
    const int64_t days = unixSec >= 0 ? unixSec / 86400 : (unixSec - 86399) / 86400;
    const int64_t secs = unixSec - days * 86400;
    int y, m, d;
    civilFromDays(days, y, m, d);
    r[0] = toBcd((int)(secs % 60));
    r[1] = toBcd((int)(secs / 60 % 60));
    r[2] = toBcd((int)(secs / 3600));
    r[3] = toBcd(d);
    r[4] = (uint8_t)(((days % 7) + 11) % 7);             // 1970-01-01 fue jueves (4)
    r[5] = toBcd(m);
    r[6] = toBcd(y - 2000);
}

}  // namespace Pcf85063
}  // namespace RC
