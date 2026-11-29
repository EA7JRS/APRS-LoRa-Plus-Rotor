/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Comparar versiones «5.5.3» (actualizar el firmware desde la red): números separados por puntos; lo que no es número se ignora.
#include <cstdlib>

namespace RC {
    // > 0 si a es más nueva que b, < 0 si más vieja, 0 iguales («5.5» = «5.5.0»)
    inline int versionCmp(const char* a, const char* b) {
        if (!a) a = "";
        if (!b) b = "";
        while (*a || *b) {
            while (*a && (*a < '0' || *a > '9')) a++;
            while (*b && (*b < '0' || *b > '9')) b++;
            char* ea; char* eb;
            const long x = *a ? strtol(a, &ea, 10) : 0, y = *b ? strtol(b, &eb, 10) : 0;
            if (x != y) return x > y ? 1 : -1;
            if (*a) a = ea;
            if (*b) b = eb;
        }
        return 0;
    }
}
