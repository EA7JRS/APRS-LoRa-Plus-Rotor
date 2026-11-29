/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Sensores de la caja de las placas con pantalla, sin Arduino (lo prueba test_host):
// - Inclinación con el acelerómetro de la IMU (QMI8658 en la C5-LCD-3.5 y la AMOLED-2.41): escora y cabeceo de la placa
//   tumbada con la pantalla arriba (actitud de la base del rotor) o la elevación de un eje de la placa montada en el brazo
//   de la antena. Filtro de paso bajo del vector de gravedad (la vibración del motor no mueve la lectura).
// - SHTC3 (temperatura y humedad, C5): conversión y CRC-8 de Sensirion.
// - Batería: tensión → % aproximado de una celda de litio (curva de descarga típica); registros del AXP2101 (C5).
#include <math.h>
#include <stdint.h>

namespace RC {

namespace Imu {
    constexpr double RAD = 180.0 / M_PI;
    // Placa con la pantalla hacia arriba: X a la derecha, Y hacia arriba de la pantalla, Z saliendo de ella.
    // Quieta, el acelerómetro mide +1 g en el eje que mira hacia arriba.
    inline void tilt(double ax, double ay, double az, double& roll, double& pitch) {
        roll = atan2(ay, az) * RAD;                                  // giro alrededor de X (escora)
        pitch = atan2(-ax, sqrt(ay * ay + az * az)) * RAD;           // giro alrededor de Y (cabeceo)
    }
    // Ángulo sobre la horizontal del eje 0 = X, 1 = Y, 2 = Z de la placa (sign -1: el eje al revés). NaN sin gravedad.
    inline double axisElevation(double ax, double ay, double az, int axis, int sign) {
        const double g = sqrt(ax * ax + ay * ay + az * az);
        if (g < 0.2) return NAN;                                      // en caída o sin dato
        const double a = axis == 1 ? ay : axis == 2 ? az : ax;
        double s = sign < 0 ? -a / g : a / g;
        if (s > 1) s = 1; else if (s < -1) s = -1;
        return asin(s) * RAD;
    }
    // Media exponencial del vector (alfa por lectura); first = la primera lectura se toma tal cual
    struct Lowpass {
        double alpha = 0.2, x = 0, y = 0, z = 0;
        bool   have = false;
        void add(double ax, double ay, double az) {
            if (!have) { x = ax; y = ay; z = az; have = true; return; }
            x += alpha * (ax - x); y += alpha * (ay - y); z += alpha * (az - z);
        }
    };
    // QMI8658: 6 bytes desde AX_L (0x35), little endian, ±2 g = 16384 LSB/g
    inline void accelFromRegs(const uint8_t r[6], double& ax, double& ay, double& az) {
        ax = (int16_t)(r[0] | r[1] << 8) / 16384.0;
        ay = (int16_t)(r[2] | r[3] << 8) / 16384.0;
        az = (int16_t)(r[4] | r[5] << 8) / 16384.0;
    }
}

namespace Shtc3 {
    inline uint8_t crc(const uint8_t* d, int n) {
        uint8_t c = 0xFF;
        for (int i = 0; i < n; i++) {
            c ^= d[i];
            for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
        }
        return c;
    }
    // Respuesta de 6 bytes a 0x7866 (temperatura primero): T MSB LSB CRC, HR MSB LSB CRC. false si falla el CRC.
    inline bool decode(const uint8_t r[6], double& tempC, double& rh) {
        if (crc(r, 2) != r[2] || crc(r + 3, 2) != r[5]) return false;
        tempC = -45.0 + 175.0 * (r[0] << 8 | r[1]) / 65536.0;
        rh = 100.0 * (r[3] << 8 | r[4]) / 65536.0;
        return true;
    }
}

namespace Battery {
    // % de una celda de litio a partir de la tensión en reposo (mV), interpolado; aproximado (con carga o en carga engaña)
    inline int percent(int mv) {
        static const int V[11] = { 3300, 3550, 3650, 3700, 3740, 3780, 3830, 3890, 3960, 4060, 4170 };
        if (mv <= V[0]) return 0;
        if (mv >= V[10]) return 100;
        for (int i = 1; i < 11; i++)
            if (mv < V[i]) return (int)lround(10.0 * (i - 1) + 10.0 * (mv - V[i - 1]) / (V[i] - V[i - 1]));
        return 100;
    }
    // AXP2101: STATUS1 (0x00) bit 3 batería, bit 5 USB bueno; STATUS2 (0x01) bits 7-5: 1 carga, 2 descarga;
    // 0x34 / 0x35 tensión de la batería en mV (13 bits)
    struct Axp {
        bool bat = false, usb = false, charging = false;
        int  mv = 0;
        void decode(uint8_t st1, uint8_t st2, uint8_t vh, uint8_t vl) {
            bat = st1 & 0x08; usb = st1 & 0x20; charging = (st2 >> 5) == 1;
            mv = bat ? ((vh & 0x1F) << 8 | vl) : 0;
        }
    };
}

}  // namespace RC
