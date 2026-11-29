/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Pantallas de las placas con pantalla táctil: mando del rotor e información / acerca de.
// Dos disposiciones: vertical 320 x 480 (Waveshare ESP32-C5-Touch-LCD-3.5) y apaisada 600 x 450 (ESP32-S3-Touch-AMOLED-2.41).
// Sin Arduino: dibuja en un Lcd::Fb y traduce los toques en órdenes. lcd_hw.cpp lo une al hardware y al rotor;
// firmware/test_host/lcd_preview.cpp lo dibuja en el PC.
#include <stdio.h>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include "lcd_gfx.h"
#include "lcd_fonts_smeter.h"
#include "lcd_logo.h"
#include "lcd_splash.h"
#include "lcd_qr.h"

namespace Lcd {

    // Paletas: la de la app Android (Theme.kt; la misma que APRS LoRa+ Display) para el modo oscuro y la clara de la WebUI
    struct Pal {
        uint32_t bg, card, cardB, fg, mut, acc, red, green, yel, line;
        uint32_t hdr, hdrLine, title, sub, linkOn, linkOff;              // cabecera
        uint32_t btn, btnB, btnText, btnPr, btnPrText, sel, selText;     // botones (normal, pulsado, elegido)
        uint32_t stop, stopPr, dis, faultBg, trackBg, pillMode, pillRx, overlap;
        uint32_t faint, off;                                             // escala y lectura apagada del S-meter
    };
    // Colores de los segmentos del S-meter, los de la app Android (Widgets.kt S_COLORS; escala IARU como en las emisoras
    // Yaesu / Icom actuales): S1-S5 verde claro a azul verdoso, S6-S8 amarillo, S9 naranja, +10 ... +60 dB rojo
    static const uint32_t S_COLORS[15] = {
        0x4FC3E0, 0x52D4C0, 0x5BDFA0, 0x72E688, 0x96EA74,
        0xD4E650, 0xF2DE3E, 0xFFCF33,
        0xFF9A2E,
        0xFF5A3C, 0xFF4636, 0xFF3A33, 0xFF3030, 0xFF2A2A, 0xFF2424 };
    // c sobre bg con opacidad a (como Color.copy(alpha) de Compose)
    inline uint32_t mix(uint32_t bg, uint32_t c, double a) {
        auto ch = [&](int sh) { const int b = (bg >> sh) & 255, f = (c >> sh) & 255; return (uint32_t)(b + (f - b) * a + 0.5) << sh; };
        return ch(16) | ch(8) | ch(0);
    }
    enum Theme { THEME_APP = 0, THEME_LIGHT = 2 };          // oscuro: la paleta de la app; claro: la de la WebUI
    enum Mode { MODE_AUTO = 0, MODE_LIGHT = 1, MODE_DARK = 2 };   // lcd.mode: claro / oscuro / auto (orto y ocaso), como la WebUI
    static const Pal PAL_APP = {    // fondo gris azulado, verde y cian del logo; ámbar para lo elegido
        0x131A22, 0x18222D, 0x263443, 0xE8EEF3, 0x9FB0BF, 0x28B5E1, 0xFF6B6B, 0x3CE68A, 0xFFB347, 0x263443,
        0x131A22, 0x263443, 0xE8EEF3, 0x28B5E1, 0x3CE68A, 0xFFB347,
        0x1E2A36, 0x2E3E4F, 0xE8EEF3, 0x28B5E1, 0x131A22, 0xFFB347, 0x131A22,
        0xD64545, 0xFF6B6B, 0x4A5868, 0x3A1E24, 0x15303D, 0x1E3A4A, 0x1C4030, 0xFFB347,
        0x6F8293, 0x4A5D70 };
    static const Pal PAL_LIGHT = {  // tema claro: el de la WebUI (fondo #f6f7f9, tarjetas blancas); la cabecera sigue oscura como allí
        0xf6f7f9, 0xffffff, 0xd8dde3, 0x1b1f24, 0x5b6670, 0x0b6bcb, 0xcf222e, 0x1a7f37, 0xb26a00, 0xd8dde3,
        0x131A22, 0x263443, 0xE8EEF3, 0x28B5E1, 0x3CE68A, 0xFFB347,
        0xeef1f4, 0xd8dde3, 0x1b1f24, 0x0b6bcb, 0xffffff, 0xb26a00, 0xffffff,
        0xd64545, 0xff6b6b, 0xa5b0bb, 0xfde2e4, 0xe3f0fb, 0xdbeafe, 0xdcf5e3, 0xff9a2e,
        0xc9d1d9, 0xa5b0bb };

    struct UiState {
        // Rotor
        double      az = NAN, el = NAN;             // posición
        double      taz = NAN, tel = NAN;           // objetivo
        double      maz = NAN;                      // acimut mecánico (solape > 360)
        double      hdg = NAN, sog = NAN;           // en movimiento: rumbo verdadero del barco (°) y velocidad (nudos)
        bool        hdgOld = false;                 // rumbo viejo (gris)
        double      twd = NAN, awa = NAN;           // viento: real de donde viene (°) y aparente desde la proa (°, + estribor)
        double      minAz = 0, maxAz = 360;
        bool        hasEl = true;
        bool        moving = false;
        bool        canMove = true;                 // Rot2Prog no admite mover a mano
        uint8_t     fault = 0;
        std::string faultText = "OK";
        std::string aprs;                           // última orden APRS
        std::string wind;                           // tiempo de internet de la app: "12/20 m/s F6" (medio / racha, Beaufort; vacío = sin datos)
        std::string sky;                            // siguiendo el sol o la luna: "Sol 202,9° / 32,4°" (vacío = no)
        std::string trk;                            // nombre corto de lo que se sigue ("Sol", "Luna"); vacío = «Objetivo»
        // GPS (tarjeta de la derecha en las apaisadas, como la WebUI): receptor u-blox de la placa o posición de la red
        bool        gpsOn = false;                  // hay GPS configurado (si no, la tarjeta dice «sin GPS»)
        std::string gpsSrc;                         // "u-blox", "red"
        double      lat = NAN, lon = NAN, alt = NAN;
        int         sats = -1;
        bool        gpsHeld = false;                // posición congelada por el filtro de equipo parado
        int         themeMode = MODE_AUTO;          // claro / oscuro / auto (botón de la cabecera)
        // Equipo
        std::string ver, name, call, board, chip, drv, ip, wifi;
        int         rotctld = 0, apiPort = 0;
        bool        ble = false, bleConn = false;
        uint32_t    upS = 0;
        int         bright = 80;
        // Ajustes (menú ⚙ > Ajustes)
        int         dimS = 300;                     // lcd.dimS: segundos sin tocar hasta atenuar (0 = nunca)
        int         btMode = 0, btRun = 0;          // bt.mode guardado y el arrancado (distintos = falta reiniciar)
        bool        hasBle = false, hasSpp = false; // la placa tiene BLE / Bluetooth clásico
        std::string bat, env, tilt;                 // caja: batería, temperatura / humedad, inclinación (vacío = no hay)
        std::string gyro;                           // giroscopios junto a la antena: «antena 123,1° · error 0,3° · 2 empujes»
        std::string clock;                          // «NTP hace 5 min · RTC al día» (vacío = no se muestra)
        std::string sd;                             // microSD del registro: "1820 MB libres · 245 líneas", "sin tarjeta" (vacío = sin microSD)
        // CAT (emisora)
        bool        catOn = false;                  // CAT configurado
        bool        catLink = false;                // la emisora contesta
        std::string rig;                            // "IC-9700 · CI-V A2 · 19200"
        uint64_t    freq = 0, txFreq = 0;           // Hz (txFreq > 0: split / satélite)
        std::string mode, txMode;                   // "FM", "USB"...
        char        vfo = 'A';
        bool        ptt = false, allowPtt = false;
        bool        rxOnly = false;                 // receptor (SDR): sin PTT ni A/B
        int         smeter = -1;                    // 0-15 (S0..S9 = 0..9, S9+10..+60 = 10..15); -1 sin dato
        int         tone = 0;                       // CTCSS de emisión, décimas de Hz (0 = no)
        uint32_t    step = 1000;                    // paso de sintonía (Hz)
        bool        tracking = false;               // seguimiento de satélite / Doppler
        std::string trackName;                      // "ISS"
        int32_t     doppler = 0;                    // Hz aplicados a la bajada
        // Frecuencia, bandas y memorias (páginas KEY / MEM)
        std::string band;                           // banda de la emisora ("20m"); vacío fuera de las bandas
        std::vector<std::string> bandNames;         // las 15 de RC::BANDS
        struct MemView { std::string name; uint64_t f = 0; std::string m; };
        std::vector<MemView> mems;
        bool        split = false, canBw = false;   // canBw: la emisora deja cambiar el filtro (SDRconnect)
        int         bw = 0;                         // Hz
        // Antena (página ANT): barrido de señal, auto-pico y balizas IBP
        bool        sweepRun = false, sweepPeak = false, sweepDone = false;
        int         sweepI = 0, sweepN = 0;
        double      sweepBest = NAN, sweepBestDb = NAN, sweepAz = NAN;
        std::vector<std::pair<double, double>> sweepPts;   // (az, dB sobre S9); dB NaN sin lectura
        int         ibpMode = 0;                    // 0 apagado, 1 camino corto, 2 largo
        std::string ibpText;                        // «4U1UN New York · 20m · 296° · 5770 km · 7 s» o lo que falta
        std::string ibpOnAir;                       // con la emisora en una frecuencia IBP: quién emite ahora
    };

    // THEME: value = lcd.mode nuevo; DIM = lcd.dimS; BT = bt.mode; REBOOT: guardar y reiniciar
    // SWEEP / PEAK: value 1 arranca, 0 para; IBP: value 0 apagado, 1 camino corto, 2 largo
    enum class Cmd { NONE, MOVE, STOP, PARK, GOTO, CLEAR_FAULT, BRIGHT, CAT, THEME, DIM, BT, REBOOT, SWEEP, PEAK, IBP };

    // Órdenes a la emisora desde la pantalla
    // FREQ: f (Hz); BAND: text; MEM_GO / MEM_DEL: value = índice; MEM_SAVE; SPLIT: value 0/1; TONE: décimas de Hz; BW: Hz
    enum class CatOp { NONE, TUNE, STEP, MODE, VFO, TRACK, PTT_ON, PTT_OFF, FREQ, BAND, MEM_GO, MEM_SAVE, MEM_DEL, SPLIT, TONE, BW };

    static const char* const CAT_MODES[6] = { "LSB", "USB", "CW", "FM", "AM", "DIG" };
    static const uint32_t CAT_STEPS[7] = { 10, 100, 1000, 5000, 12500, 25000, 100000 };

    struct UiCmd {
        Cmd    cmd = Cmd::NONE;
        int    dir = 0;          // MOVE: direcciones RC::MOVE_* (2 UP, 4 DOWN, 8 CCW, 16 CW)
        double az = NAN;         // GOTO
        int    value = 0;        // BRIGHT: nuevo brillo (%); CAT TUNE: +1 / -1 pasos; STEP: nuevo paso (Hz); TRACK: 0/1
        CatOp  cat = CatOp::NONE;
        std::string text;        // CAT MODE: "USB"...; BAND: "20m"
        uint64_t    f = 0;       // CAT FREQ: Hz
    };

    struct Rect {
        int x = 0, y = 0, w = 0, h = 0;
        bool in(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    };

    // Medidas de cada disposición
    struct Layout {
        bool          land = false;
        int           W = 320, H = 480;
        const LcdFont *S = &FontS, *M = &FontM, *L = &FontL;
        double        k = 1;                         // escala de grosores y flechas
        double        dp = 1.2;                      // puntos por dp de la app (S-meter con las medidas de Widgets.kt)
        const LcdFont* smL = &FontSmL1;              // escala del S-meter (10 sp) y lectura (18 sp)
        const LcdFont* smR = &FontSmR1;
        // Cabecera baja (como la WebUI): título y subtítulo en sus letras, logo a escala
        int           hdrH = 38, titleX = 44, titleY = 0, subY = 20, logoX = 7, logoY = 4, logoH = 30;
        const LcdFont *hT = &FontM, *hS = &FontS;
        int           infoX = 302, infoY = 19, infoR = 12, linkX = 262, link1Y = 6, link2Y = 26;
        int           themeX = 274;                  // botón claro / oscuro / auto, a la izquierda del de ajustes (⚙)
        int           cx = 160, cy = 154, r = 98, tickLabelR = 111;
        int           rTop = 98;                    // radio con rumbo / velocidad en las esquinas de arriba (fitDial)
        // AZ / EL en las esquinas de abajo de la zona de la esfera (de dialX0 a dialX1, hasta valBottom)
        int           dialX0 = 0, dialX1 = 320, valBottom = 328;
        const LcdFont* V = nullptr;                  // letra de los valores AZ / EL (la elige fitDial)
        // Lecturas: etiqueta y número (centro) de AZ y EL; con un solo eje, otra posición del AZ
        Rect          gpsCard = { 0, 0, 0, 0 }, trkCard = { 0, 0, 0, 0 };   // apaisada: columna de la derecha (como la WebUI de la Pi)
        Rect          status = { 8, 332, 304, 24 };
        int           statusLines = 1;
        Rect          btn[6];
        bool          stacked = false;               // icono arriba y texto abajo
        // Información
        Rect          infoCard = { 8, 54, 304, 222 }, aboutCard = { 8, 282, 304, 138 };
        int           infoValX = 118, lineH = 21;
        Rect          brMinus = { 16, 426, 80, 48 }, brPlus = { 224, 426, 80, 48 };
        int           brTextX = 160, brTextY = 441;
        // Botón CAT de la cabecera y página CAT
        Rect          catBtn = { 216, 7, 38, 24 };
        int           linkMode = 0;                  // 0: estado WiFi/BLE junto a la versión; 1: a la izquierda del botón CAT
        Rect          freqCard = { 8, 54, 304, 106 }, smeter = { 16, 163, 288, 37 }, trackCard = { 8, 202, 304, 50 };
        Rect          tuneDown = { 8, 260, 92, 52 }, stepBtn = { 106, 260, 108, 52 }, tuneUp = { 220, 260, 92, 52 };
        Rect          modeBtn[6], trackBtn = { 8, 414, 98, 60 }, vfoBtn = { 112, 414, 96, 60 }, pttBtn = { 214, 414, 98, 60 };

        static Layout make(int w, int h) {
            Layout l;
            l.W = w; l.H = h;
            if (w <= h) {                            // vertical 320 x 480: rejilla de 3 x 2 botones abajo
                const int gap = 6, bw = (w - 4 * gap) / 3, bh = 56, y0 = 362;
                for (int i = 0; i < 6; i++) l.btn[i] = { gap + (i % 3) * (bw + gap), y0 + (i / 3) * (bh + gap), bw, bh };
                const int mw = (w - 16 - 5 * 4) / 6;
                for (int i = 0; i < 6; i++) l.modeBtn[i] = { 8 + i * (mw + 4), 320, mw, 44 };
                // fila de modos (320-364); fila de TX / split (370-406); botones abajo (414-474)
                fitDial(l);
                return l;
            }
            if (w >= 800) return big(w, h);
            // Apaisada 600 x 450: brújula a la izquierda, lecturas a la derecha, fila de 6 botones abajo
            l.land = true;
            l.S = &FontS2; l.M = &FontM2; l.L = &FontL2; l.k = 1.4; l.dp = 1.4; l.smL = &FontSmL2; l.smR = &FontSmR2;
            l.hdrH = 42; l.titleX = 46; l.titleY = 0; l.subY = 21; l.logoX = 8; l.logoY = 6; l.logoH = 30;
            l.hT = &FontM; l.hS = &FontS;
            l.infoX = 578; l.infoY = 21; l.infoR = 14; l.linkX = 536; l.link1Y = 2; l.link2Y = 21;
            // Esfera a la izquierda con AZ y EL en sus esquinas de abajo; a la derecha, tarjetas GPS y Objetivo y el estado
            l.dialX0 = 0; l.dialX1 = 390; l.valBottom = 356;
            l.cx = 195; l.cy = 176; l.r = 108; l.tickLabelR = 122;
            l.gpsCard = { 396, 48, 196, 128 };
            l.trkCard = { 396, 182, 196, 108 };
            l.status = { 396, 296, 196, 60 };
            l.statusLines = 2;
            l.stacked = true;
            const int gap = 6, bw = (w - 7 * gap) / 6, bh = 82, y0 = h - bh - 6;
            for (int i = 0; i < 6; i++) l.btn[i] = { gap + i * (bw + gap), y0, bw, bh };
            l.infoCard = { 8, 64, 300, 380 }; l.aboutCard = { 316, 64, 276, 296 };
            l.infoValX = 130; l.lineH = 33;
            l.brMinus = { 336, 368, 72, 72 }; l.brPlus = { 512, 368, 72, 72 };
            l.brTextX = 460; l.brTextY = 392;
            l.themeX = 546;
            l.catBtn = { 452, 9, 58, 24 }; l.linkMode = 1; l.linkX = 440;
            l.freqCard = { 8, 62, 584, 132 }; l.smeter = { 16, 196, 568, 41 }; l.trackCard = { 8, 238, 584, 60 };
            const int bw2 = (288 - 2 * 6) / 3, bh2 = 64, ya = 308, yb = 380;
            l.tuneDown = { 8, ya, bw2, bh2 }; l.stepBtn = { 8 + bw2 + 6, ya, bw2, bh2 }; l.tuneUp = { 8 + 2 * (bw2 + 6), ya, bw2, bh2 };
            l.trackBtn = { 8, yb, bw2, bh2 }; l.vfoBtn = { 8 + bw2 + 6, yb, bw2, bh2 }; l.pttBtn = { 8 + 2 * (bw2 + 6), yb, bw2, bh2 };
            for (int i = 0; i < 6; i++) l.modeBtn[i] = { 304 + (i % 3) * (bw2 + 6), (i < 3 ? ya : yb), bw2, bh2 };
            fitDial(l);
            return l;
        }

        // Pantallas grandes apaisadas (1024 x 600 de la ESP32-S3-Touch-LCD-7B, 800 x 480 de la LCD-7): la disposición de
        // 600 x 450 a escala, con letras mayores en la de 600 filas; la brújula y los grosores con la escala vertical para
        // que sigan redondos.
        // Esfera centrada en el hueco (de dialX0 a dialX1, entre la cabecera y la fila de AZ / EL) y lo más grande posible sin
        // pisar los valores de las esquinas de abajo. Se prueba la letra de valor más grande que deja una esfera de al menos
        // el 40 % del alto del hueco; si ninguna llega, la que da la esfera mayor.
        static void fitDial(Layout& l) {
            const int pad = (int)(6 * l.k), degW = Fb::textWidth(*l.S, "°");
            const int cxA = (l.dialX0 + l.dialX1) / 2, areaW = l.dialX1 - l.dialX0;
            // Centrada a lo alto entre la línea de la cabecera y los botones de abajo (en la vertical, la línea de estado) y
            // lo más grande que cabe sin pisar AZ y EL, que van en las esquinas de abajo de la zona.
            const int bottom = l.land ? l.btn[0].y : l.status.y;
            const double cy = (l.hdrH + bottom) / 2.0;
            const double rMax = std::min(areaW / 2.0 - pad, (bottom - l.hdrH) / 2.0 - 3 * l.k);
            auto dist = [](double px, double py, double x0, double y0, double x1, double y1) {   // punto - rectángulo
                const double dx = px < x0 ? x0 - px : (px > x1 ? px - x1 : 0), dy = py < y0 ? y0 - py : (py > y1 ? py - y1 : 0);
                return std::hypot(dx, dy);
            };
            auto fit = [&](const LcdFont* f) {
                const int w = Fb::textWidth(*f, "359.99") + degW + 2;
                const double y0 = l.valBottom - f->height - l.S->height, y1 = l.valBottom;
                const double xl0 = l.dialX0 + pad, xl1 = xl0 + w, xr1 = l.dialX1 - pad, xr0 = xr1 - w;
                const double d = std::min(dist(cxA, cy, xl0, y0, xl1, y1), dist(cxA, cy, xr0, y0, xr1, y1));
                return std::min(rMax, d - 3 * l.k);
            };
            // Letra del valor: la mayor que deja casi la misma esfera (95 %) que la más pequeña
            const double o0 = fit(&FontV0);
            const LcdFont* const VF[] = { &FontV3, &FontVM, &FontV2, &FontV, &FontV0 };
            const LcdFont* best = &FontV0; double bestO = o0;
            for (const LcdFont* f : VF) {
                const int w = Fb::textWidth(*f, "359.99") + degW + 2;
                if (2 * pad + 2 * w > areaW) continue;                           // AZ y EL tienen que caber uno al lado del otro
                const double o = fit(f);
                if (o >= 0.95 * o0) { best = f; bestO = o; break; }
            }
            l.V = best;
            l.cx = cxA;
            l.cy = (int)std::lround(cy);
            l.r = (int)bestO - 2;
            l.tickLabelR = l.r + 6;
            // En movimiento, rumbo y velocidad en las esquinas de arriba: la misma esfera, algo menor si los pisaría
            {
                const int w = Fb::textWidth(*l.M, "359.9") + degW + 2;
                const double y0 = l.hdrH + pad, y1 = y0 + l.S->height + l.M->height;
                const double d = std::min(dist(cxA, cy, l.dialX0 + pad, y0, l.dialX0 + pad + w, y1), dist(cxA, cy, l.dialX1 - pad - w, y0, l.dialX1 - pad, y1));
                l.rTop = std::min(l.r, (int)(d - 3 * l.k) - 2);
            }
        }

        static Layout big(int w, int h) {
            Layout l = make(600, 450);
            const double sx = w / 600.0, sy = h / 450.0;
            auto X = [&](int& v) { v = (int)lround(v * sx); };
            auto Y = [&](int& v) { v = (int)lround(v * sy); };
            auto R = [&](Rect& r) { const int x2 = (int)lround((r.x + r.w) * sx), y2 = (int)lround((r.y + r.h) * sy); X(r.x); Y(r.y); r.w = x2 - r.x; r.h = y2 - r.y; };
            l.W = w; l.H = h;
            l.k = 1.4 * sy; l.dp = 1.4 * sy;
            if (sy >= 1.2) { l.S = &FontS3; l.M = &FontM3; l.L = &FontL3; l.smL = &FontSmL3; l.smR = &FontSmR3; }
            // 480 filas (sy 1,07): las letras de 600 x 450 (el S-meter con las suyas, 14 / 25 px)
            Y(l.hdrH); X(l.titleX); Y(l.titleY); Y(l.subY); X(l.logoX); Y(l.logoH); l.logoY = (l.hdrH - l.logoH) / 2;
            if (sy >= 1.2) { l.hT = &FontM2; l.hS = &FontS2; }
            X(l.infoX); Y(l.infoY); Y(l.infoR); X(l.linkX); Y(l.link1Y); Y(l.link2Y); X(l.themeX);
            X(l.cx); Y(l.cy); Y(l.r); Y(l.tickLabelR); Y(l.rTop);
            X(l.dialX0); X(l.dialX1); Y(l.valBottom);
            R(l.gpsCard); R(l.trkCard); R(l.status);
            for (Rect& b : l.btn) R(b);
            R(l.infoCard); R(l.aboutCard); X(l.infoValX); Y(l.lineH);
            R(l.brMinus); R(l.brPlus); X(l.brTextX); Y(l.brTextY);
            R(l.catBtn);
            R(l.freqCard); R(l.smeter); R(l.trackCard); R(l.tuneDown); R(l.stepBtn); R(l.tuneUp);
            for (Rect& b : l.modeBtn) R(b);
            R(l.trackBtn); R(l.vfoBtn); R(l.pttBtn);
            fitDial(l);
            return l;
        }
    };

    class Ui {
    public:
        explicit Ui(int w = 320, int h = 480, int theme = THEME_APP) : L(Layout::make(w, h)) { setTheme(theme); }
        const Layout L;
        enum Page { MAIN, MENU, SET, INFO, CAT, KEY, MEM, ANT, CONN };
        Page page = MAIN;
        bool qrBig = false;                          // INFO: el QR del donativo a toda la pantalla (se toca el QR)

        // Colores de la paleta elegida (lcd.theme)
        int theme = -1;
        uint16_t BG, CARD, CARDB, FG, MUT, ACC, RED, GREEN, YEL, LINE, HDR, HDRL, TITLE, SUB, LINK_ON, LINK_OFF;
        uint16_t BTN, BTNB, BTNT, BTN_ON, BTN_ONT, SEL, SELT, STOPC, STOP_PR, DIS, FAULT_BG, TRACK_BG, PILL_MODE, PILL_RX, OVERLAP;
        const uint16_t WHITE = hex(0xffffff);
        uint32_t bg888 = 0, fg888 = 0, faint888 = 0, off888 = 0;
        void setTheme(int t) {
            if (t != THEME_LIGHT) t = THEME_APP;
            if (t == theme) return;
            theme = t;
            const Pal& p = t == THEME_LIGHT ? PAL_LIGHT : PAL_APP;
            bg888 = p.bg; fg888 = p.fg; faint888 = p.faint; off888 = p.off;
            BG = hex(p.bg); CARD = hex(p.card); CARDB = hex(p.cardB); FG = hex(p.fg); MUT = hex(p.mut); ACC = hex(p.acc);
            RED = hex(p.red); GREEN = hex(p.green); YEL = hex(p.yel); LINE = hex(p.line);
            HDR = hex(p.hdr); HDRL = hex(p.hdrLine); TITLE = hex(p.title); SUB = hex(p.sub); LINK_ON = hex(p.linkOn); LINK_OFF = hex(p.linkOff);
            BTN = hex(p.btn); BTNB = hex(p.btnB); BTNT = hex(p.btnText); BTN_ON = hex(p.btnPr); BTN_ONT = hex(p.btnPrText);
            SEL = hex(p.sel); SELT = hex(p.selText); STOPC = hex(p.stop); STOP_PR = hex(p.stopPr); DIS = hex(p.dis);
            FAULT_BG = hex(p.faultBg); TRACK_BG = hex(p.trackBg); PILL_MODE = hex(p.pillMode); PILL_RX = hex(p.pillRx); OVERLAP = hex(p.overlap);
        }
        // Tarjeta o botón con borde (si la paleta lo lleva)
        void box(Fb& fb, int x, int y, int w, int h, int r, uint16_t fill, uint16_t border) {
            if (border == fill) { fb.fillRound(x, y, w, h, r, fill); return; }
            fb.fillRound(x, y, w, h, r, border);
            fb.fillRound(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : r, fill);
        }
        // S-meter como SMeterBar de la app: 9 segmentos S y 6 sobre S9 con los colores IARU, los apagados con el 15 % de su
        // color, marca entre S9 y +10, escala 1 3 5 7 9 / +20 +40 +60 debajo y la lectura («S7», «S9+20») a la derecha.
        // v: 0-9 = S0-S9, 10-15 = S9+10 ... +60, < 0 sin dato. Medidas en dp de la app por L.dp.
        void sMeter(Fb& fb, const Rect& sm, int v) {
            auto D = [&](double x) { return (int)std::lround(x * L.dp); };
            const int lit = v < 0 ? 0 : (v > 15 ? 15 : v);
            char lab[12];
            if (v < 0) snprintf(lab, sizeof lab, "S—");
            else if (v <= 9) snprintf(lab, sizeof lab, "S%d", v);
            else snprintf(lab, sizeof lab, "S9+%d", (lit - 9) * 10);
            const LcdFont& fl = *L.smL; const LcdFont& fr = *L.smR;
            const int readW = Fb::textWidth(fr, lab);
            const int colW = sm.w - D(8) - readW;                    // Row con spacedBy(8.dp): barra | lectura
            const int colH = D(16) + D(1) + fl.height, rowH = colH > fr.height ? colH : fr.height;
            const int top = sm.y + (sm.h - rowH) / 2, colY = top + (rowH - colH) / 2;
            const double wsum = colW - D(8), leftW = wsum * 9 / 15, rightW = wsum * 6 / 15;   // 3 + 2 + 3 dp de la marca
            const int bottom = colY + D(16), gap = D(2), r = D(2);
            auto seg = [&](int i, double x0, double w, int n, int k) {
                const double sw = (w - gap * (n - 1)) / n;
                const int x = (int)std::lround(x0 + k * (sw + gap)), x2 = (int)std::lround(x0 + k * (sw + gap) + sw);
                const int hgt = i <= 9 ? D(10) : D(13);
                const uint32_t c = S_COLORS[i - 1];
                fb.fillRound(x, bottom - hgt, x2 - x, hgt, r, hex(i <= lit ? c : mix(bg888, c, 0.15)));
            };
            const double x0 = sm.x, xr = sm.x + leftW + D(8);
            for (int i = 1; i <= 9; i++) seg(i, x0, leftW, 9, i - 1);
            fb.fillRound((int)std::lround(x0 + leftW) + D(3), bottom - D(16), D(2), D(16), D(1), hex(mix(bg888, fg888, 0.8)));
            for (int i = 10; i <= 15; i++) seg(i, xr, rightW, 6, i - 10);
            const int ly = bottom + D(1);
            static const char* const LEFT_T[5] = { "1", "3", "5", "7", "9" };
            for (int j = 0; j < 5; j++)
                fb.text((int)std::lround(x0 + leftW * (2 * j) / 9), ly, LEFT_T[j], fl, hex(j == 4 ? S_COLORS[8] : faint888));
            static const char* const RIGHT_T[3] = { "+20", "+40", "+60" };
            for (int j = 0; j < 3; j++)
                fb.text((int)std::lround(xr + rightW * (j + 1) / 3), ly, RIGHT_T[j], fl, hex(faint888), RIGHT);
            fb.text(sm.x + sm.w, top + (rowH - fr.height) / 2, lab, fr, hex(lit == 0 ? off888 : S_COLORS[lit - 1]), RIGHT);
        }
        void card(Fb& fb, const Rect& c, uint16_t fill) { box(fb, c.x, c.y, c.w, c.h, (int)(10 * L.k), fill, CARDB); }

        // ------------------------------------------------------------------------------------------------- dibujo
        // Pantalla de arranque: la de bienvenida de la app (logo sobre #131A22) y debajo "Rotor <versión>".
        // En las pantallas grandes se amplía (bilineal) hasta llenar el alto.
        void splash(Fb& fb, const char* ver) {
            const uint16_t bg = hex(LCD_SPLASH_BG);
            fb.fill(bg);
            const int th = L.S->height + 6;
            double k = (double)(L.H - th - 12) / LCD_SPLASH_H;
            if (k < 1) k = 1;
            const int sw = (int)(LCD_SPLASH_W * k), sh = (int)(LCD_SPLASH_H * k);
            const int x0 = (L.W - sw) / 2, y0 = (L.H - sh - th) / 2;
            for (int y = 0; y < sh; y++) {
                if (k == 1) {
                    const uint8_t* row = LCD_SPLASH + (size_t)y * LCD_SPLASH_W;
                    for (int x = 0; x < sw; x++) fb.set(x0 + x, y0 + y, LCD_SPLASH_PAL[row[x]]);
                    continue;
                }
                const double fy = (y + 0.5) / k - 0.5;
                const int iy = fy < 0 ? 0 : (int)fy, iy1 = iy + 1 < LCD_SPLASH_H ? iy + 1 : iy;
                const int wy = (int)((fy - iy) * 15 + 0.5);
                for (int x = 0; x < sw; x++) {
                    const double fx = (x + 0.5) / k - 0.5;
                    const int ix = fx < 0 ? 0 : (int)fx, ix1 = ix + 1 < LCD_SPLASH_W ? ix + 1 : ix;
                    const int wx = (int)((fx - ix) * 15 + 0.5);
                    const uint8_t* r0 = LCD_SPLASH + (size_t)iy * LCD_SPLASH_W;
                    const uint8_t* r1 = LCD_SPLASH + (size_t)iy1 * LCD_SPLASH_W;
                    const uint16_t a = blend(LCD_SPLASH_PAL[r0[ix]], LCD_SPLASH_PAL[r0[ix1]], (uint8_t)wx);
                    const uint16_t b = blend(LCD_SPLASH_PAL[r1[ix]], LCD_SPLASH_PAL[r1[ix1]], (uint8_t)wx);
                    fb.set(x0 + x, y0 + y, blend(a, b, (uint8_t)wy));
                }
            }
            const std::string sub = std::string("Rotor ") + (ver ? ver : "");
            fb.text(L.W / 2, y0 + sh + 4, sub.c_str(), *L.S, hex(0x28b5e1), CENTER);
        }

        void draw(Fb& fb, const UiState& s) {
            fb.fill(BG);
            header(fb, s);
            if ((page == CAT || page == KEY || page == MEM || page == ANT) && !s.catOn) page = MAIN;
            if (page != INFO) qrBig = false;
            if (page == MAIN) mainPage(fb, s);
            else if (page == MENU) menuPage(fb, s);
            else if (page == SET) setPage(fb, s);
            else if (page == CONN) connPage(fb, s);
            else if (page == INFO) (qrBig ? qrPage(fb) : infoPage(fb, s));
            else if (page == KEY) keyPage(fb, s);
            else if (page == MEM) memPage(fb, s);
            else if (page == ANT) antPage(fb, s);
            else catPage(fb, s);
        }

        // ------------------------------------------------------------------------------------------------- toques
        // down: dedo en la pantalla (x, y válidos); al levantarlo, down = false. Llamar con cada lectura del táctil.
        UiCmd touch(bool down, int x, int y, uint32_t nowMs, const UiState& s) {
            UiCmd c;
            if (down && !pressed_) {                                   // empieza un toque
                pressed_ = true; startMs_ = nowMs; held_ = -1; aiming_ = false; moveSent_ = false; rebootSent_ = false;
                const int dx = x - L.infoX, dy = y - L.infoY, rr = L.infoR + 14;
                if (dx * dx + dy * dy <= rr * rr) {                    // ⚙ menú; × atrás
                    page = page == MENU ? MAIN : page == KEY ? CAT : MENU;
                    qrBig = false; entry_.clear(); return c;
                }
                const int tx = x - L.themeX, ty = y - L.infoY, tr = L.infoR + 6;
                if (tx * tx + ty * ty <= tr * tr) { c.cmd = Cmd::THEME; c.value = (s.themeMode + 1) % 3; return c; }   // auto → claro → oscuro
                const Rect cb = { L.catBtn.x - 6, 0, L.catBtn.w + 12, L.hdrH };
                if (s.catOn && cb.in(x, y)) { page = page == CAT ? MAIN : CAT; return c; }
                if (page == KEY) return keyTouch(x, y, s);
                if (page == MEM) return memTouch(x, y, s);
                if (page == ANT) return antTouch(x, y, s);
                if (page == CAT) return catTouch(x, y, s);
                if (page == MENU) return menuTouch(x, y, s);
                if (page == SET) return setTouch(x, y, s);
                if (page == CONN) return connTouch(x, y, s);
                if (page == MAIN) {
                    const int b = buttonAt(x, y);
                    if (b >= 0) {
                        held_ = b;
                        switch (b) {
                            case 0: if (s.canMove) { c.cmd = Cmd::MOVE; c.dir = 8; } break;
                            case 1: c.cmd = Cmd::STOP; break;
                            case 2: if (s.canMove) { c.cmd = Cmd::MOVE; c.dir = 16; } break;
                            case 3: if (s.canMove && s.hasEl) { c.cmd = Cmd::MOVE; c.dir = 4; } break;
                            case 4: c.cmd = Cmd::PARK; break;
                            case 5: if (s.canMove && s.hasEl) { c.cmd = Cmd::MOVE; c.dir = 2; } break;
                        }
                        moveSent_ = c.cmd == Cmd::MOVE;
                        return c;
                    }
                    if (s.fault && L.status.in(x, y)) { c.cmd = Cmd::CLEAR_FAULT; return c; }   // antes que la esfera: el recuadro la roza
                    if (inCompass(x, y)) { aiming_ = true; aimAz_ = bearing(x, y); return c; }
                } else {
                    if (qrBig) { qrBig = false; return c; }                         // cualquier toque vuelve
                    if (qrRect_.w > 0 && qrRect_.in(x, y)) { qrBig = true; return c; }
                }
                return c;
            }
            if (down && pressed_) {                                    // arrastrando
                if (held_ == SET_REBOOT && !rebootSent_ && nowMs - startMs_ >= REBOOT_HOLD_MS) { rebootSent_ = true; c.cmd = Cmd::REBOOT; return c; }
                if (aiming_ && inCompass(x, y)) aimAz_ = bearing(x, y);
                return c;
            }
            if (!down && pressed_) {                                   // se levanta
                pressed_ = false;
                if (pttSent_) { pttSent_ = false; c.cmd = Cmd::CAT; c.cat = CatOp::PTT_OFF; held_ = -1; return c; }
                if (moveSent_) { moveSent_ = false; c.cmd = Cmd::STOP; }
                else if (aiming_ && nowMs - startMs_ >= AIM_HOLD_MS) { c.cmd = Cmd::GOTO; c.az = aimAz_; }
                aiming_ = false; held_ = -1;
            }
            return c;
        }

        static std::string fmtFreqPublic(uint64_t hz) { return fmtFreq(hz); }
        const Rect& qrRectPublic() const { return qrRect_; }
        Rect menuRectPublic(int i, int n) const { return menuRect(i, n); }          // pruebas (lcd_preview)
        Rect setOptPublic(int i, int j, int n) const { return setOpt(i, j, n); }
        Rect setRowPublic(int i) const { return setRow(i); }
        Rect keyRectPublic(int i) const { return keyRect(i); }
        Rect bandRectPublic(int i, int n) const { return bandRect(i, n); }
        Rect memRowPublic(int i) const { return memRow(i); }
        Rect memBtnPublic(int i) const { return memBtn(i); }
        Rect antBtnPublic(int i) const { return antBtn(i); }
        const std::string& entryPublic() const { return entry_; }
        bool aiming(uint32_t nowMs) const { return aiming_ && pressed_ && nowMs - startMs_ >= AIM_HOLD_MS; }
        bool busyTouch() const { return pressed_; }
        void setFrameTime(uint32_t ms) { frameMs_ = ms; }

        // Texto partido en líneas que caben en w (corta por espacios y '/'); devuelve las líneas
        static std::vector<std::string> wrap(const LcdFont& f, const std::string& t, int w) {
            std::vector<std::string> out;
            std::string line, word;
            auto flushWord = [&]() {
                if (word.empty()) return;
                std::string cand = line + word, trimmed = cand;
                while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
                if (!line.empty() && Fb::textWidth(f, trimmed.c_str()) > w) {
                    while (!line.empty() && line.back() == ' ') line.pop_back();
                    out.push_back(line); line = word;
                } else line = cand;
                word.clear();
            };
            for (char ch : t) { word += ch; if (ch == ' ' || ch == '/') flushWord(); }
            flushWord();
            if (!line.empty()) out.push_back(line);
            return out;
        }
        // Recorta con "…" si no cabe
        static std::string fit(const LcdFont& f, std::string t, int w) {
            if (Fb::textWidth(f, t.c_str()) <= w) return t;
            while (!t.empty()) {
                do { t.pop_back(); } while (!t.empty() && ((uint8_t)t.back() & 0xC0) == 0x80);   // UTF-8 entero
                const std::string c = t + "…";
                if (Fb::textWidth(f, c.c_str()) <= w) return c;
            }
            return "…";
        }

    private:
        static constexpr uint32_t AIM_HOLD_MS = 500;
        bool     pressed_ = false, moveSent_ = false, aiming_ = false, pttSent_ = false;
        int      held_ = -1;
        bool     rebootSent_ = false;
        std::string entry_;                          // KEY: lo tecleado (MHz)
        int      memPage_ = 0;                       // MEM: página de la lista
        bool     memDel_ = false;                    // MEM: tocar una memoria la borra
        uint32_t startMs_ = 0, frameMs_ = 0;
        double   aimAz_ = 0;

        bool inCompass(int x, int y) const { const int dx = x - L.cx, dy = y - L.cy, rr = L.r + 18; return dx * dx + dy * dy <= rr * rr; }
        double bearing(int x, int y) const {
            double a = atan2((double)(x - L.cx), (double)(L.cy - y)) * 180.0 / M_PI;
            if (a < 0) a += 360;
            return round(a);
        }
        int buttonAt(int x, int y) const { for (int i = 0; i < 6; i++) if (L.btn[i].in(x, y)) return i; return -1; }

        void header(Fb& fb, const UiState& s) {
            fb.fillRect(0, 0, L.W, L.hdrH, HDR);
            // línea de abajo con el degradado de la WebUI: verde #3ce68a a cian #28b5e1
            const int lw = std::max(2, (int)std::lround(2 * L.k));
            for (int x = 0; x < L.W; x++) {
                const double f = L.W > 1 ? (double)x / (L.W - 1) : 0;
                const uint16_t c = hex(mix(0x3ce68a, 0x28b5e1, f));
                fb.fillRect(x, L.hdrH - lw, 1, lw, c);
            }
            {   // logo a escala (el de 40 px, por muestreo)
                const uint16_t* lg = LCD_LOGO_APP;
                for (int y = 0; y < L.logoH; y++)
                    for (int x = 0; x < L.logoH; x++)
                        fb.set(L.logoX + x, L.logoY + y, lg[(y * LCD_LOGO_H / L.logoH) * LCD_LOGO_W + x * LCD_LOGO_W / L.logoH]);
            }
            fb.text(L.titleX, L.titleY, "APRS LoRa+", *L.hT, TITLE);
            const std::string sub = "Rotor " + s.ver;
            if (L.linkMode == 1 || !s.catOn) fb.text(L.titleX + 1, L.subY, sub.c_str(), *L.hS, SUB);
            // Botón de ajustes (⚙, como la WebUI; abre información, Acerca de y brillo) / volver (×)
            if (page == MENU || page == SET || page == INFO || page == KEY || page == MEM || page == ANT || page == CONN) {
                fb.ring(L.infoX, L.infoY, L.infoR, 2 * L.k, TITLE);
                fb.text(L.infoX, L.infoY - L.hT->height / 2 + 1, "×", *L.hT, TITLE, CENTER);
            } else gear(fb, L.infoX, L.infoY, L.infoR, TITLE);
            // Botón claro / oscuro / auto
            themeIcon(fb, L.themeX, L.infoY, L.infoR, s.themeMode, TITLE);
            // Botón CAT (si hay emisora configurada)
            if (s.catOn) {
                const Rect& b = L.catBtn;
                if (page == CAT) fb.fillRound(b.x, b.y, b.w, b.h, b.h / 2, TITLE);
                else { fb.fillRound(b.x, b.y, b.w, b.h, b.h / 2, TITLE); fb.fillRound(b.x + 2, b.y + 2, b.w - 4, b.h - 4, b.h / 2 - 2, HDR); }
                fb.text(b.x + b.w / 2, b.y + (b.h - L.hS->height) / 2, "CAT", *L.hS, page == CAT ? HDR : TITLE, CENTER);
                if (s.catLink) fb.fillCircle(b.x + b.w - 4, b.y + 4, (int)(4 * L.k), s.ptt ? YEL : GREEN);
            }
            // Enlaces: WiFi y BLE
            if (L.linkMode == 1) {                                  // WiFi, BLE y CAT en la misma línea
                int x = (s.catOn ? L.catBtn.x : L.themeX - L.infoR) - (int)(10 * L.k);
                const int y = (L.hdrH - L.hS->height) / 2;
                if (s.ble) x = fb.text(x, y, s.bleConn ? "BLE ●" : "BLE", *L.hS, s.bleConn ? LINK_ON : LINK_OFF, RIGHT) - Fb::textWidth(*L.hS, s.bleConn ? "BLE ●" : "BLE") - (int)(8 * L.k);
                fb.text(x, y, "WiFi", *L.hS, s.ip.empty() ? LINK_OFF : LINK_ON, RIGHT);
            } else {
                // vertical: sin sitio para la versión, WiFi / BLE y el botón CAT a la vez: con CAT, solo WiFi / BLE
                int x = s.catOn ? L.titleX + 1 : L.titleX + 1 + Fb::textWidth(*L.hS, sub.c_str()) + 8;      // blanco = conectado
                x = fb.text(x, L.subY, "WiFi", *L.hS, s.ip.empty() ? LINK_OFF : LINK_ON) + 5;
                if (s.ble) fb.text(x, L.subY, "BLE", *L.hS, s.bleConn ? LINK_ON : LINK_OFF);
            }
        }

        // Engranaje (⚙) dentro de un círculo de radio r
        void gear(Fb& fb, int cx, int cy, int r, uint16_t c) {
            const double ro = r * 0.92, ri = r * 0.62, w = r * 0.30;
            for (int i = 0; i < 8; i++) {
                const double a = i * M_PI / 4, sx = sin(a), sy = -cos(a);
                fb.line(cx + sx * ri, cy + sy * ri, cx + sx * ro, cy + sy * ro, w, c);
            }
            fb.fillCircle(cx, cy, (int)(r * 0.66), c);
            fb.fillCircle(cx, cy, (int)(r * 0.30), HDR);
        }
        // Claro (sol), oscuro (luna) o auto (círculo medio lleno, como el ◐ de la WebUI)
        void themeIcon(Fb& fb, int cx, int cy, int r, int mode, uint16_t c) {
            if (mode == MODE_LIGHT) {
                fb.fillCircle(cx, cy, (int)(r * 0.38), c);
                for (int i = 0; i < 8; i++) {
                    const double a = i * M_PI / 4, sx = sin(a), sy = -cos(a);
                    fb.line(cx + sx * r * 0.58, cy + sy * r * 0.58, cx + sx * r * 0.90, cy + sy * r * 0.90, r * 0.14, c);
                }
            } else if (mode == MODE_DARK) {
                fb.fillCircle(cx, cy, (int)(r * 0.70), c);
                fb.fillCircle(cx + (int)(r * 0.34), cy - (int)(r * 0.26), (int)(r * 0.58), HDR);
            } else {
                fb.ring(cx, cy, r * 0.72, r * 0.14, c);
                for (int dx = -(int)(r * 0.72); dx <= 0; dx++) {                  // mitad izquierda llena
                    const int h = (int)std::sqrt(std::max(0.0, r * 0.72 * r * 0.72 - dx * dx));
                    fb.fillRect(cx + dx, cy - h, 1, 2 * h + 1, c);
                }
            }
        }

        void needle(Fb& fb, double az, double len, double thick, uint16_t c, bool tip) {
            const double k = az * M_PI / 180.0, sx = sin(k), cy = -cos(k), t = L.k;
            const double ex = L.cx + sx * len, ey = L.cy + cy * len;
            fb.line(L.cx, L.cy, ex - sx * (tip ? 10 * t : 0), ey - cy * (tip ? 10 * t : 0), thick, c);
            if (tip) {
                const double px = -cy, py = sx;
                fb.triangle(ex, ey, ex - sx * 18 * t + px * 8 * t, ey - cy * 18 * t + py * 8 * t, ex - sx * 18 * t - px * 8 * t, ey - cy * 18 * t - py * 8 * t, c);
            }
        }

        void arrow(Fb& fb, int i, int mx, int my, uint16_t c) {
            const double a = 9 * L.k, b = 12 * L.k;
            switch (i) {
                case 0: fb.triangle(mx - b / 2, my, mx + b / 2, my - a, mx + b / 2, my + a, c); break;          // CCW ◄
                case 2: fb.triangle(mx + b / 2, my, mx - b / 2, my - a, mx - b / 2, my + a, c); break;          // CW ►
                case 3: fb.triangle(mx, my + b / 2, mx - a, my - b / 2, mx + a, my - b / 2, c); break;          // DOWN ▼
                case 5: fb.triangle(mx, my - b / 2, mx - a, my + b / 2, mx + a, my + b / 2, c); break;          // UP ▲
                case 1: fb.fillRect(mx - (int)(7 * L.k), my - (int)(7 * L.k), (int)(14 * L.k), (int)(14 * L.k), c); break;   // STOP ■
                case 4: fb.ring(mx, my, 8 * L.k, 2.5 * L.k, c); fb.fillCircle(mx, my, (int)(2 * L.k), c); break;            // PARK ◎
            }
        }

        void mainPage(Fb& fb, const UiState& s) {
            const LcdFont &S = *L.S, &M = *L.M;
            const bool motion = !std::isnan(s.hdg) || !std::isnan(s.sog);
            const int R = motion ? L.rTop : L.r;
            // Esfera con el estilo de sat-aprs (EquipoRotor.tsx), la app y el Display: fondo oscuro, graduada cada 5° (larga
            // cada 30, media cada 10), números cada 30, N roja, objetivo ámbar (línea de puntos e índice en el borde), aguja
            // azul en dos tonos con contrapeso. Medidas sobre una esfera de 106 de radio. Colores fijos en las dos paletas.
            const double sc = (R + 2) / 106.0;
            auto at = [&](double deg, double r, double side, double& x, double& y) {
                const double k = deg * M_PI / 180.0, ux = sin(k), uy = -cos(k);
                x = L.cx + (r * ux - side * uy) * sc; y = L.cy + (r * uy + side * ux) * sc;
            };
            auto seg = [&](double deg, double r0, double r1, double w, uint16_t c) {
                double x0, y0, x1, y1; at(deg, r0, 0, x0, y0); at(deg, r1, 0, x1, y1); fb.line(x0, y0, x1, y1, w * sc, c);
            };
            auto tri = [&](double deg, double r0, double s0, double r1, double s1, double r2, double s2, uint16_t c) {
                double ax, ay, bx, by, cx2, cy2; at(deg, r0, s0, ax, ay); at(deg, r1, s1, bx, by); at(deg, r2, s2, cx2, cy2);
                fb.triangle(ax, ay, bx, by, cx2, cy2, c);
            };
            for (int i = 0; i <= 12; i++) {                         // degradado radial: #060b14 en el borde, #16283a algo por encima del centro
                const double f = i / 12.0;
                auto mix = [&](int a0, int b0) { return (uint8_t)(a0 + (b0 - a0) * f); };
                fb.fillCircle(L.cx, L.cy - (int)(0.08 * 106 * sc * f), (int)((R + 2) * (1.0 - 0.62 * f)), rgb(mix(0x06, 0x16), mix(0x0b, 0x28), mix(0x14, 0x3a)));
            }
            fb.ring(L.cx, L.cy, R + 2, 2 * sc, hex(0x334155));
            fb.ring(L.cx, L.cy, 62 * sc, 1 * sc, hex(0x1e293b));
            if (s.maxAz - s.minAz < 360)                            // zona muerta entre el tope máximo y el mínimo
                for (double a = s.maxAz; a <= s.minAz + 360; a += 1) seg(fmod(a, 360.0), 102, 106, 2, hex(0xb85a5a));
            if (s.maxAz > 360)                                      // zona de solape (acimut mecánico > 360): naranja sobre el borde
                for (double a = 0; a <= s.maxAz - 360; a += 1) seg(a, 102, 106, 2, OVERLAP);
            for (int a = 0; a < 360; a += 5) {
                const bool mayor = a % 30 == 0, media = a % 10 == 0;
                seg(a, mayor ? 90 : media ? 94 : 97, 103, mayor ? 2 : 1, hex(mayor ? 0xe2e8f0 : media ? 0x94a3b8 : 0x475569));
            }
            const char* card[] = { "N", "E", "S", "W" };
            for (int a = 0; a < 360; a += 30) {
                double x, y;
                if (a % 90 == 0) {
                    at(a, 76, 0, x, y);
                    fb.text((int)x, (int)y - M.height / 2, card[a / 90], M, hex(a == 0 ? 0xf87171 : 0xf1f5f9), CENTER);
                } else {
                    char t[12]; snprintf(t, sizeof t, "%d", a);
                    at(a, 78, 0, x, y);
                    fb.text((int)x, (int)y - S.height / 2, t, S, hex(0x94a3b8), CENTER);
                }
            }
            // Viento como en la WebUI: triángulo en el borde que apunta hacia dentro (de donde viene), R real en azul y
            // A aparente en naranja (rumbo + ángulo aparente), con la letra dentro. Proa: triángulo verde con su línea.
            auto wind = [&](double a, uint32_t col, const char* lab) {
                a = fmod(fmod(a, 360.0) + 360.0, 360.0);
                tri(a, 84, 0, 107, -10, 107, 10, hex(col));
                double x, y; at(a, 100.5, 0, x, y);
                fb.text((int)x, (int)y - S.height / 2, lab, S, hex(0x060b14), CENTER);
            };
            if (!std::isnan(s.twd)) wind(s.twd, 0x4DA3FF, "R");
            if (!std::isnan(s.awa) && !std::isnan(s.hdg)) wind(s.hdg + s.awa, 0xFF9F43, "A");
            if (!std::isnan(s.hdg)) {
                const double h = fmod(s.hdg, 360.0);
                const uint16_t c = hex(s.hdgOld ? 0x64748b : 0xA7F3D0);
                seg(h, 16, 48, 1, hex(s.hdgOld ? 0x3b4656 : 0x5f8f7f));
                double ax, ay, bx, by, cx2, cy2; at(h, 60, 0, ax, ay); at(h, 48, -6, bx, by); at(h, 48, 6, cx2, cy2);
                fb.line(ax, ay, bx, by, 1.5 * sc, c); fb.line(bx, by, cx2, cy2, 1.5 * sc, c); fb.line(cx2, cy2, ax, ay, 1.5 * sc, c);
            }
            if (!std::isnan(s.taz)) {                               // objetivo: línea de puntos e índice en el borde
                const double t = fmod(s.taz, 360.0);
                for (double r = 14; r < 88; r += 8) seg(t, r, std::min(r + 3.0, 88.0), 1.5, hex(0xfbbf24));
                tri(t, 91, 0, 105, -7, 105, 7, hex(0xfbbf24));
            }
            if (aiming(frameMs_)) needle(fb, aimAz_, R - 6 * L.k, 4 * L.k, GREEN, true);
            if (!std::isnan(s.az)) {                                // aguja del acimut: contrapeso y punta en dos tonos
                const double a = fmod(s.az, 360.0);
                tri(a, 0, -5, -34, 0, 0, 5, hex(0x475569));
                tri(a, 0, -7, 86, 0, 0, 0, hex(0x7dd3fc));
                tri(a, 0, 0, 86, 0, 0, 7, hex(0x0284c7));
                seg(a, 6, 80, 0.8, hex(0x9fd4ef));
            }
            fb.fillCircle(L.cx, L.cy, (int)(9 * sc), hex(0x0f172a));
            fb.ring(L.cx, L.cy, 9 * sc, 2 * sc, hex(0x7dd3fc));
            fb.fillCircle(L.cx, L.cy, (int)(3 * sc) + 1, hex(0x7dd3fc));

            // Lecturas en las esquinas de abajo de la esfera, como la WebUI de la Raspberry: «Az» / «El» encima del primer /
            // último dígito, dos decimales y el grado pequeño arriba. La letra es la mayor que cabe sin pisar la esfera.
            char t[40];
            const int pad = (int)(6 * L.k), degW = Fb::textWidth(S, "°");
            const LcdFont* V = L.V ? L.V : &FontV0;
            auto corner = [&](bool right, const char* lab, double v) {
                if (std::isnan(v)) snprintf(t, sizeof t, "--"); else snprintf(t, sizeof t, "%.2f", v);
                const int tw = Fb::textWidth(*V, t), y = L.valBottom - V->height;
                const int x = right ? L.dialX1 - pad - degW - 2 - tw : L.dialX0 + pad;
                fb.text(right ? x + tw : x, y - S.height, lab, S, MUT, right ? RIGHT : LEFT);   // encima del primer / último dígito
                fb.text(x, y, t, *V, FG);
                if (!std::isnan(v)) fb.text(x + tw + 2, y + V->height / 10, "°", S, MUT);
            };
            corner(false, "Az", s.az);
            if (s.hasEl) corner(true, "El", s.el);
            // En movimiento, arriba: rumbo (verde; gris si es viejo) a la izquierda y velocidad en nudos a la derecha
            const int yTop = L.hdrH + pad;
            if (!std::isnan(s.hdg)) {
                snprintf(t, sizeof t, "%.1f", fmod(s.hdg, 360.0));
                const int x = L.dialX0 + pad;
                fb.text(x, yTop, "Rumbo", S, MUT);
                fb.text(x, yTop + S.height, t, M, s.hdgOld ? MUT : GREEN);
                fb.text(x + Fb::textWidth(M, t) + 2, yTop + S.height, "°", S, MUT);
            }
            if (!std::isnan(s.sog)) {
                snprintf(t, sizeof t, "%.1f", s.sog);
                const int kw = Fb::textWidth(S, " kn"), x1 = L.dialX1 - pad;
                fb.text(x1, yTop, "Velocidad", S, MUT, RIGHT);
                fb.text(x1 - kw, yTop + S.height, t, M, FG, RIGHT);
                fb.text(x1, yTop + S.height + M.height - S.height - 1, " kn", S, MUT, RIGHT);
            }

            // Apaisadas: tarjetas GPS y Objetivo a la derecha (como la WebUI de la Pi)
            const bool cards = L.trkCard.w > 0;
            if (cards) {
                const int cp = (int)(8 * L.k), rr = (int)(8 * L.k);
                auto head = [&](const Rect& c, const char* title, const std::string& right, uint16_t rc) {
                    box(fb, c.x, c.y, c.w, c.h, rr, CARD, CARDB);
                    fb.text(c.x + cp, c.y + cp, title, S, MUT);
                    const int tw = Fb::textWidth(S, title) + cp;
                    fb.text(c.x + c.w - cp, c.y + cp, fit(S, right, c.w - 2 * cp - tw).c_str(), S, rc, RIGHT);
                };
                // GPS
                {
                    const Rect& c = L.gpsCard;
                    const bool pos = !std::isnan(s.lat) && !std::isnan(s.lon);
                    std::string st = !s.gpsOn ? (pos ? "posición fija" : "sin GPS") : "● " + s.gpsSrc;
                    if (s.gpsOn && s.sats >= 0) {                       // si no cabe con el origen, solo los satélites
                        snprintf(t, sizeof t, " · %d sat", s.sats);
                        if (Fb::textWidth(S, (st + t).c_str()) + Fb::textWidth(S, "GPS") + 3 * cp > c.w) st = "●";
                        st += t;
                    }
                    if (s.gpsOn && s.gpsHeld) st += " · fijo";
                    head(c, "GPS", st, !s.gpsOn ? MUT : (pos ? GREEN : RED));
                    int y = c.y + cp + S.height + (int)(2 * L.k);
                    if (pos) {
                        // coordenadas en la letra mediana si caben a lo ancho y a lo alto; si no, en la pequeña
                        const LcdFont& CF = S;                          // letra pequeña: no se solapa con nada
                        fb.text(c.x + cp, y, fmtCoord(s.lat, true).c_str(), CF, FG); y += CF.height;
                        fb.text(c.x + cp, y, fmtCoord(s.lon, false).c_str(), CF, FG); y += CF.height;
                        std::string meta;
                        if (!std::isnan(s.alt)) { snprintf(t, sizeof t, "%.0f m · ", s.alt); meta = t; }
                        fb.text(c.x + cp, y, meta.c_str(), S, MUT);
                        fb.text(c.x + cp + Fb::textWidth(S, meta.c_str()), y, locator(s.lat, s.lon).c_str(), S, ACC);
                    } else if (s.gpsOn) fb.text(c.x + cp, y, "sin posición", S, MUT);
                    else fb.text(c.x + cp, y, "--", S, MUT);
                }
                // Objetivo
                {
                    const Rect& c = L.trkCard;
                    const bool tgt = !std::isnan(s.taz);
                    head(c, "Objetivo", tgt ? (s.trk.empty() ? "fijado" : s.trk) : "--", tgt ? ACC : MUT);
                    // letra mediana si las dos columnas caben; si no, la pequeña
                    const LcdFont& TF = S;                              // letra pequeña: no se solapa
                    const int y = c.y + c.h - cp - TF.height, ly = y - S.height;
                    auto col = [&](int cxm, const char* lab, double v) {
                        if (std::isnan(v)) snprintf(t, sizeof t, "--"); else snprintf(t, sizeof t, "%.2f", v);
                        const int tw = Fb::textWidth(TF, t);
                        fb.text(cxm, ly, lab, S, MUT, CENTER);
                        fb.text(cxm - tw / 2, y, t, TF, tgt ? FG : MUT);
                        if (!std::isnan(v)) fb.text(cxm + tw / 2 + 1, y + TF.height / 10, "°", S, MUT);
                    };
                    col(c.x + c.w / 4, "Az", tgt ? s.taz : NAN);
                    if (s.hasEl) col(c.x + 3 * c.w / 4, "El", tgt && !std::isnan(s.tel) ? s.tel : NAN);
                }
            }
            const bool tgtCorner = cards && !aiming(frameMs_);

            // Estado: objetivo, movimiento, fallo
            std::string st;
            bool hint = false;
            if (aiming(frameMs_)) { snprintf(t, sizeof t, "Soltar: ir a %.0f°", aimAz_); st = t; }
            else {
                if (!std::isnan(s.taz) && !tgtCorner) {
                    snprintf(t, sizeof t, "→ %.2f°", s.taz); st = t;
                    if (s.hasEl && !std::isnan(s.tel)) { snprintf(t, sizeof t, " / %.2f°", s.tel); st += t; }
                    st += "  ";
                }
                if (s.moving) st += "moviendo  ";
                if (!std::isnan(s.maz) && s.maz >= 360) st += "solape  ";
                while (!st.empty() && st.back() == ' ') st.pop_back();
            }
            const Rect& sr = L.status;
            uint16_t col = FG;
            if (s.fault == 6) {                                        // RC::F_WIND
                st = "Aparcado por viento" + (s.wind.empty() ? std::string() : " (" + s.wind + ")");
                if (L.statusLines > 1) st += " · toca para liberar";
                fb.fillRound(sr.x, sr.y, sr.w, sr.h, (int)(6 * L.k), FAULT_BG);
                col = RED;
            } else if (s.fault) {
                st = s.faultText + " (toca para borrar)";
                fb.fillRound(sr.x, sr.y, sr.w, sr.h, (int)(6 * L.k), FAULT_BG);
                col = RED;
            } else if (!s.sky.empty() && !aiming(frameMs_)) {
                const bool following = s.sky.compare(0, 9, "Siguiendo") == 0;          // si no, «bajo el horizonte: esperando»
                st = tgtCorner && following ? (s.moving ? "Siguiendo · moviendo" : "Siguiendo") : s.sky + (s.moving ? " · moviendo" : "");
                col = ACC;
            } else if (st.empty() && s.aprs.empty() && !s.wind.empty()) {
                st = "Viento " + s.wind;
            } else if (st.empty()) {
                hint = s.aprs.empty();
                st = hint ? (L.statusLines > 1 ? "Mantén pulsada la brújula para apuntar" : "Mantén la brújula para apuntar") : ("APRS: " + s.aprs);
                col = hint ? MUT : FG;
            }
            std::vector<std::string> lines = wrap(S, st, sr.w - 8);
            if ((int)lines.size() > L.statusLines) lines.resize(L.statusLines);
            const int lh = S.height + 2;
            const int ty = sr.y + (sr.h - lh * (int)lines.size()) / 2;
            for (size_t i = 0; i < lines.size(); i++)
                fb.text(sr.x + sr.w / 2, ty + (int)i * lh, fit(S, lines[i], sr.w - 8).c_str(), S, col, CENTER);

            // Botones
            const char* lab[] = { "CCW", "STOP", "CW", "DOWN", "PARK", "UP" };
            for (int i = 0; i < 6; i++) {
                const Rect& b = L.btn[i];
                const bool dis = ((i == 0 || i == 2 || i == 3 || i == 5) && !s.canMove) || ((i == 3 || i == 5) && !s.hasEl);
                const bool pr = held_ == i && pressed_ && !dis;
                const uint16_t bg = i == 1 ? (pr ? STOP_PR : STOPC) : (pr ? BTN_ON : BTN);
                box(fb, b.x, b.y, b.w, b.h, (int)(10 * L.k), bg, i == 1 || pr ? bg : BTNB);
                const uint16_t fg = dis ? DIS : (i == 1 ? WHITE : (pr ? BTN_ONT : BTNT));
                const int mx = b.x + b.w / 2, my = b.y + b.h / 2;
                if (L.stacked) {                                        // icono arriba, texto abajo
                    arrow(fb, i, mx, b.y + b.h / 3, fg);
                    fb.text(mx, b.y + b.h - S.height - (int)(6 * L.k), lab[i], S, fg, CENTER);
                } else {                                                // flecha y texto en la misma línea
                    const int tw = Fb::textWidth(M, lab[i]), aw = (i == 1 || i == 4) ? 0 : (int)(16 * L.k);
                    const int x0 = mx - (tw + aw + (aw ? 4 : 0)) / 2;
                    if (i == 2) {                                       // CW: texto y luego la flecha
                        fb.text(x0, my - M.height / 2, lab[i], M, fg);
                        arrow(fb, i, x0 + tw + 4 + aw / 2, my, fg);
                    } else {
                        if (aw) arrow(fb, i, x0 + aw / 2, my, fg);
                        fb.text(x0 + aw + (aw ? 4 : 0), my - M.height / 2, lab[i], M, fg);
                    }
                }
            }
        }


        // ------------------------------------------------------------------------------------------------- CAT
        // 36°31.812' N (grados y minutos, como la WebUI)
        static std::string fmtCoord(double v, bool lat) {
            const char h = lat ? (v < 0 ? 'S' : 'N') : (v < 0 ? 'W' : 'E');
            v = std::fabs(v);
            int d = (int)v; double m = (v - d) * 60.0;
            if (m >= 59.9995) { m = 0; d++; }
            char t[32];
            snprintf(t, sizeof t, lat ? "%02d°%06.3f' %c" : "%03d°%06.3f' %c", d, m, h);
            return t;
        }
        // Locator Maidenhead de 6 caracteres
        static std::string locator(double lat, double lon) {
            double lo = lon + 180.0, la = lat + 90.0;
            if (lo < 0 || lo >= 360 || la < 0 || la >= 180) return "";
            char t[7];
            t[0] = (char)('A' + (int)(lo / 20)); t[1] = (char)('A' + (int)(la / 10));
            lo = std::fmod(lo, 20.0); la = std::fmod(la, 10.0);
            t[2] = (char)('0' + (int)(lo / 2)); t[3] = (char)('0' + (int)la);
            lo = std::fmod(lo, 2.0); la = std::fmod(la, 1.0);
            t[4] = (char)('a' + (int)(lo * 12)); t[5] = (char)('a' + (int)(la * 24)); t[6] = 0;
            return t;
        }
        static std::string fmtFreq(uint64_t hz) {               // 145825000 -> "145.825.000"
            char t[24];
            snprintf(t, sizeof t, "%llu", (unsigned long long)hz);
            std::string d = t, o;
            const int n = (int)d.size();
            for (int i = 0; i < n; i++) { o += d[i]; const int r = n - 1 - i; if (r > 0 && r % 3 == 0) o += '.'; }
            return o;
        }
        static std::string dispMode(const std::string& m) {
            if (m == "PKTUSB") return "DIG-U";
            if (m == "PKTLSB") return "DIG-L";
            if (m == "PKTFM") return "DIG-FM";
            return m;
        }
        static std::string fmtStep(uint32_t hz) {
            char t[16];
            if (hz >= 1000) { if (hz % 1000) snprintf(t, sizeof t, "%.1f kHz", hz / 1000.0); else snprintf(t, sizeof t, "%u kHz", (unsigned)(hz / 1000)); }
            else snprintf(t, sizeof t, "%u Hz", (unsigned)hz);
            return t;
        }

        UiCmd catTouch(int x, int y, const UiState& s) {
            UiCmd c;
            c.cmd = Cmd::CAT;
            if (L.freqCard.in(x, y) && s.catLink) { page = KEY; entry_.clear(); c.cmd = Cmd::NONE; return c; }   // teclado y bandas
            if (L.tuneDown.in(x, y)) { held_ = 100; c.cat = CatOp::TUNE; c.value = -1; return c; }
            if (L.tuneUp.in(x, y))   { held_ = 101; c.cat = CatOp::TUNE; c.value = 1; return c; }
            if (L.stepBtn.in(x, y)) {
                held_ = 102;
                int i = 0;
                while (i < 7 && CAT_STEPS[i] != s.step) i++;
                c.cat = CatOp::STEP; c.value = (int)CAT_STEPS[(i + 1) % 7];
                return c;
            }
            for (int i = 0; i < 6; i++) if (L.modeBtn[i].in(x, y)) { held_ = 110 + i; c.cat = CatOp::MODE; c.text = CAT_MODES[i]; return c; }
            if (L.trackBtn.in(x, y)) { held_ = 103; c.cat = CatOp::TRACK; c.value = s.tracking ? 0 : 1; return c; }
            if (L.vfoBtn.in(x, y) && !s.rxOnly) { held_ = 104; c.cat = CatOp::VFO; return c; }
            if (L.pttBtn.in(x, y) && s.allowPtt && s.catLink) { held_ = 105; pttSent_ = true; c.cat = CatOp::PTT_ON; return c; }
            c.cmd = Cmd::NONE;
            return c;
        }

        void catButton(Fb& fb, const Rect& b, int id, const char* label, bool on, bool dis, uint16_t onColor, bool small = false) {
            const bool pr = held_ == id && pressed_ && !dis && !on;
            const uint16_t bg = on ? onColor : (pr ? BTN_ON : BTN);
            const uint16_t tc = dis ? DIS : (on ? (onColor == SEL ? SELT : WHITE) : (pr ? BTN_ONT : BTNT));
            box(fb, b.x, b.y, b.w, b.h, (int)(10 * L.k), bg, on || pr ? bg : BTNB);
            const bool big = !small && b.h >= 50 && Fb::textWidth(*L.M, label) <= b.w - 8;
            const LcdFont& f = big ? *L.M : *L.S;
            std::vector<std::string> ls = wrap(f, label, b.w - 8);
            const int lh = f.height, ty = b.y + (b.h - lh * (int)ls.size()) / 2;
            for (size_t i = 0; i < ls.size(); i++) fb.text(b.x + b.w / 2, ty + (int)i * lh, ls[i].c_str(), f, tc, CENTER);
        }

        // ------------------------------------------------------------------------------------------------- menú ⚙
        // Lista compacta como la barra de categorías de la WebUI: una fila por entrada con su nombre, lo que hay dentro y ›.
        enum MenuItem { MI_SET, MI_INFO, MI_CAT, MI_MEM, MI_ANT, MI_CONN };
        int menuItems(const UiState& s, int* ids) const {
            int n = 0;
            ids[n++] = MI_SET; ids[n++] = MI_CONN; ids[n++] = MI_INFO;
            if (s.catOn) { ids[n++] = MI_CAT; ids[n++] = MI_MEM; ids[n++] = MI_ANT; }
            return n;
        }
        // Alto de una fila de lista (menú y ajustes): la letra pequeña con aire, al menos 36 dp
        int listRowH() const { return std::max(L.S->height + (int)(16 * L.k), (int)(36 * L.k)); }
        Rect menuRect(int i, int n) const {
            (void)n;
            const int pad = (int)(6 * L.k), gap = (int)(4 * L.k), top = L.hdrH + pad, h = listRowH();
            return { pad, top + i * (h + gap), L.W - 2 * pad, h };
        }
        void menuPage(Fb& fb, const UiState& s) {
            int ids[8];
            const int n = menuItems(s, ids);
            static const char* const TT[6] = { "Ajustes", "Información", "Radio (CAT)", "Memorias", "Antena", "Conectividad" };
            static const char* const DD[6] = { "Brillo, atenuación, reiniciar", "Equipo, red, Acerca de",
                                               "Emisora, sintonía, modos, Doppler", "Memorias, split, CTCSS, filtro",
                                               "Barrido, auto-pico, balizas IBP", "WiFi, IP, Bluetooth" };
            int tw = 0;
            for (int i = 0; i < n; i++) tw = std::max(tw, Fb::textWidth(*L.S, TT[ids[i]]));
            for (int i = 0; i < n; i++) {
                const Rect r = menuRect(i, n);
                const bool pr = held_ == 400 + i && pressed_;
                box(fb, r.x, r.y, r.w, r.h, (int)(8 * L.k), pr ? BTN_ON : CARD, pr ? BTN_ON : CARDB);
                const int pad = (int)(10 * L.k), ty = r.y + (r.h - L.S->height) / 2;
                fb.text(r.x + pad, ty, TT[ids[i]], *L.S, pr ? BTN_ONT : FG);
                const int dx = r.x + pad + tw + (int)(16 * L.k), dw = r.x + r.w - dx - (int)(30 * L.k);
                if (dw > 40) fb.text(dx, ty, fit(*L.S, DD[ids[i]], dw).c_str(), *L.S, pr ? BTN_ONT : MUT);
                const double cx = r.x + r.w - pad - 3 * L.k, cy = r.y + r.h / 2.0, a = 5 * L.k;   // ›
                fb.line(cx - a / 2, cy - a, cx + a / 2, cy, 2 * L.k, MUT);
                fb.line(cx + a / 2, cy, cx - a / 2, cy + a, 2 * L.k, MUT);
            }
        }
        UiCmd menuTouch(int x, int y, const UiState& s) {
            UiCmd c;
            int ids[8];
            const int n = menuItems(s, ids);
            for (int i = 0; i < n; i++) {
                if (!menuRect(i, n).in(x, y)) continue;
                static const Page PG[6] = { SET, INFO, CAT, MEM, ANT, CONN };
                page = PG[ids[i]];
                held_ = -1;
                break;
            }
            return c;
        }

        // ------------------------------------------------------------------------------------------------- ajustes
        // Filas compactas con su nombre y botones de elegir (como WebUI > Ajustes). Se guardan al momento.
        static constexpr int SET_ROWS = 3, SET_REBOOT = 350;   // el tema (auto / claro / oscuro) va en su botón de la cabecera
        static constexpr uint32_t REBOOT_HOLD_MS = 1500;
        static constexpr int DIM_N = 4;
        int dimS(int j) const { static const int v[DIM_N] = { 0, 60, 300, 900 }; return v[j]; }
        // Opciones de Bluetooth que tiene la placa (0 apagado, 1 BLE, 2 SPP)
        int btOpts(const UiState& s, int* v) const {
            int n = 0;
            v[n++] = 0;
            if (s.hasBle) v[n++] = 1;
            if (s.hasSpp) v[n++] = 2;
            return n;
        }
        int setBtnH() const { return std::max(L.S->height + (int)(10 * L.k), (int)(32 * L.k)); }
        Rect setRow(int i) const {
            const int pad = (int)(6 * L.k), gap = (int)(4 * L.k), g = (int)(5 * L.k), top = L.hdrH + pad;
            const int h = L.land ? setBtnH() + 2 * g : L.S->height + setBtnH() + 3 * g;
            return { pad, top + i * (h + gap), L.W - 2 * pad, h };
        }
        Rect setOpt(int i, int j, int n) const {
            const Rect r = setRow(i);
            const int g = (int)(5 * L.k);
            int x0, y0, w;
            if (L.land) { x0 = r.x + r.w * 30 / 100; w = r.x + r.w - g - x0; y0 = r.y + g; }
            else        { x0 = r.x + g; w = r.w - 2 * g; y0 = r.y + L.S->height + 2 * g; }
            const int bw = (w - (n - 1) * g) / n;
            return { x0 + j * (bw + g), y0, bw, setBtnH() };
        }
        void setLabel(Fb& fb, int i, const char* t, const char* sub, uint16_t subC) {
            const Rect r = setRow(i);
            const LcdFont& S = *L.S;
            const int g = (int)(5 * L.k);
            if (L.land) {
                const int x = fb.text(r.x + 2 * g, r.y + (r.h - S.height) / 2, t, S, FG);
                if (sub && *sub) fb.text(x + g, r.y + (r.h - S.height) / 2, fit(S, sub, r.x + r.w * 30 / 100 - x - 2 * g).c_str(), S, subC);
            } else {
                const int x = fb.text(r.x + 2 * g, r.y + g, t, S, FG);
                if (sub && *sub) fb.text(x + 8, r.y + g, fit(S, sub, r.x + r.w - 2 * g - x - 8).c_str(), S, subC);
            }
        }
        void setPage(Fb& fb, const UiState& s) {
            char t[32];
            for (int i = 0; i < SET_ROWS; i++) card(fb, setRow(i), CARD);
            // Brillo
            setLabel(fb, 0, "Brillo", nullptr, MUT);
            catButton(fb, setOpt(0, 0, 3), 300, "−", false, s.bright <= 10, BTN, true);
            catButton(fb, setOpt(0, 2, 3), 302, "+", false, s.bright >= 100, BTN, true);
            { const Rect m = setOpt(0, 1, 3); snprintf(t, sizeof t, "%d %%", s.bright); fb.text(m.x + m.w / 2, m.y + (m.h - L.S->height) / 2, t, *L.S, FG, CENTER); }
            // Atenuar sin tocar
            setLabel(fb, 1, "Atenuar", nullptr, MUT);
            static const char* const DM[DIM_N] = { "Nunca", "1 min", "5 min", "15 min" };
            for (int j = 0; j < DIM_N; j++) catButton(fb, setOpt(1, j, DIM_N), 330 + j, DM[j], s.dimS == dimS(j), false, SEL, true);
            const bool pend = s.btMode != s.btRun;
            // Reiniciar (mantener pulsado)
            setLabel(fb, 2, "Reiniciar", L.land ? nullptr : "mantener pulsado", MUT);
            catButton(fb, setOpt(2, 0, 1), SET_REBOOT, pend ? "Reiniciar y aplicar (mantener)" : "Mantener para reiniciar", pend, false, STOPC, true);
        }
        UiCmd setTouch(int x, int y, const UiState& s) {
            UiCmd c;
            if (setOpt(0, 0, 3).in(x, y)) { held_ = 300; c.cmd = Cmd::BRIGHT; c.value = s.bright - 10 < 10 ? 10 : s.bright - 10; return c; }
            if (setOpt(0, 2, 3).in(x, y)) { held_ = 302; c.cmd = Cmd::BRIGHT; c.value = s.bright + 10 > 100 ? 100 : s.bright + 10; return c; }
            for (int j = 0; j < DIM_N; j++) if (setOpt(1, j, DIM_N).in(x, y)) { held_ = 330 + j; c.cmd = Cmd::DIM; c.value = dimS(j); return c; }
            if (setOpt(2, 0, 1).in(x, y)) held_ = SET_REBOOT;     // la orden sale al cumplir REBOOT_HOLD_MS
            return c;
        }

        // ------------------------------------------------------------------------------------------------- conectividad
        // Como WebUI > Conectividad: WiFi (red y señal), IP y nombre .local, y el Bluetooth (se aplica al reiniciar: Ajustes)
        void connPage(Fb& fb, const UiState& s) {
            for (int i = 0; i < 3; i++) card(fb, setRow(i), CARD);
            const int g = (int)(5 * L.k);
            auto val = [&](int row, const std::string& v) {
                const Rect r = setOpt(row, 0, 1);
                fb.text(r.x + g, r.y + (r.h - L.S->height) / 2, fit(*L.S, v.empty() ? "—" : v.c_str(), r.w - 2 * g).c_str(), *L.S, v.empty() ? MUT : FG);
            };
            setLabel(fb, 0, "WiFi", nullptr, MUT); val(0, s.wifi);
            setLabel(fb, 1, "IP", nullptr, MUT); val(1, s.ip);
            int bv[3];
            const int bn = btOpts(s, bv);
            const bool pend = s.btMode != s.btRun;
            setLabel(fb, 2, "Bluetooth", pend ? "al reiniciar" : nullptr, YEL);
            if (bn == 1) {
                const Rect r = setOpt(2, 0, 1);
                fb.text(r.x + r.w / 2, r.y + (r.h - L.S->height) / 2, "Esta placa no tiene", *L.S, MUT, CENTER);
            } else {
                static const char* const BT[3] = { "Apagado", "BLE", "SPP" };
                for (int j = 0; j < bn; j++) catButton(fb, setOpt(2, j, bn), 340 + j, BT[bv[j]], s.btMode == bv[j], false, SEL, true);
            }
        }
        UiCmd connTouch(int x, int y, const UiState& s) {
            UiCmd c;
            int bv[3];
            const int bn = btOpts(s, bv);
            if (bn > 1) for (int j = 0; j < bn; j++) if (setOpt(2, j, bn).in(x, y)) { held_ = 340 + j; c.cmd = Cmd::BT; c.value = bv[j]; return c; }
            return c;
        }

        // ------------------------------------------------------------------------------------------------- frecuencia y bandas
        Rect area() const { const int p = (int)(6 * L.k); return { p, L.hdrH + p, L.W - 2 * p, L.H - L.hdrH - 2 * p }; }
        static Rect cell(const Rect& a, int cols, int rows, int c, int r, int g) {
            const int w = (a.w - (cols - 1) * g) / cols, h = (a.h - (rows - 1) * g) / rows;
            return { a.x + c * (w + g), a.y + r * (h + g), w, h };
        }
        static constexpr int KEY_N = 14;             // 1-9 . 0 ← / C OK
        // Pantalla de lo tecleado, teclado (3 x 4 + C / OK) y bandas (vertical: debajo; apaisada: a la derecha)
        void keyAreas(Rect& disp, Rect& keys, Rect& bands) const {
            const Rect a = area();
            const int g = (int)(6 * L.k), dh = L.L->height + (int)(14 * L.k);
            if (L.land) {
                const int lw = a.w * 52 / 100;
                disp = { a.x, a.y, lw, dh };
                keys = { a.x, a.y + dh + g, lw, a.h - dh - g };
                bands = { a.x + lw + g, a.y, a.w - lw - g, a.h };
            } else {
                const int bh = (a.h - dh - 2 * g) * 30 / 100;
                disp = { a.x, a.y, a.w, dh };
                keys = { a.x, a.y + dh + g, a.w, a.h - dh - bh - 2 * g };
                bands = { a.x, a.y + a.h - bh, a.w, bh };
            }
        }
        Rect keyRect(int i) const {
            Rect d, k, b; keyAreas(d, k, b);
            const int g = (int)(5 * L.k);
            if (i < 12) return cell(k, 3, 5, i % 3, i / 3, g);
            const int rowH = (k.h - 4 * g) / 5, y = k.y + 4 * (rowH + g), w = (k.w - g) / 2;
            return { k.x + (i - 12) * (w + g), y, w, rowH };
        }
        Rect bandRect(int i, int n) const {
            Rect d, k, b; keyAreas(d, k, b);
            const int cols = L.land ? 3 : 5, rows = (n + cols - 1) / cols;
            return cell(b, cols, rows, i % cols, i / cols, (int)(5 * L.k));
        }
        void keyPage(Fb& fb, const UiState& s) {
            Rect d, k, b; keyAreas(d, k, b);
            card(fb, d, CARD);
            const LcdFont &F = *L.L, &S = *L.S;
            const bool typed = !entry_.empty();
            std::string shown = typed ? entry_ : (s.freq ? fmtFreq(s.freq) : "");
            const int mw = Fb::textWidth(S, "MHz") + 6;
            while (!shown.empty() && Fb::textWidth(F, shown.c_str()) > d.w - 24 - mw) shown.erase(0, 1);
            const int fw = Fb::textWidth(F, shown.c_str());
            fb.text(d.x + d.w - 12 - mw - fw, d.y + (d.h - F.height) / 2, shown.c_str(), F, typed ? FG : MUT);
            fb.text(d.x + d.w - 12 - mw + 6, d.y + (d.h - F.height) / 2 + F.ascent - S.ascent, typed ? "MHz" : "Hz", S, MUT);
            static const char* const K[KEY_N] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "←", "C", "OK" };
            for (int i = 0; i < KEY_N; i++) catButton(fb, keyRect(i), 200 + i, K[i], i == 13 && typed, false, SEL);
            for (int i = 0; i < (int)s.bandNames.size(); i++)
                catButton(fb, bandRect(i, (int)s.bandNames.size()), 230 + i, s.bandNames[i].c_str(), s.bandNames[i] == s.band, false, SEL);
        }
        UiCmd keyTouch(int x, int y, const UiState& s) {
            UiCmd c;
            for (int i = 0; i < KEY_N; i++) {
                if (!keyRect(i).in(x, y)) continue;
                held_ = 200 + i;
                if (i < 9 || i == 10) { if (entry_.size() < 11) entry_ += (char)('0' + (i == 10 ? 0 : i + 1)); }
                else if (i == 9) { if (entry_.find('.') == std::string::npos) entry_ += entry_.empty() ? "0." : "."; }
                else if (i == 11) { if (!entry_.empty()) entry_.pop_back(); }
                else if (i == 12) entry_.clear();
                else {                                                  // OK: MHz -> Hz
                    const double mhz = atof(entry_.c_str());
                    if (mhz >= 0.01 && mhz <= 11000) {
                        c.cmd = Cmd::CAT; c.cat = CatOp::FREQ; c.f = (uint64_t)llround(mhz * 1e6);
                        page = CAT; entry_.clear();
                    }
                }
                return c;
            }
            for (int i = 0; i < (int)s.bandNames.size(); i++) {
                if (!bandRect(i, (int)s.bandNames.size()).in(x, y)) continue;
                held_ = 230 + i;
                c.cmd = Cmd::CAT; c.cat = CatOp::BAND; c.text = s.bandNames[i];
                page = CAT; entry_.clear();
                return c;
            }
            return c;
        }

        // ------------------------------------------------------------------------------------------------- memorias
        static int ctcssStep(int dHz, int dir) {               // la tabla de 50 tonos (Yaesu) con 0 = apagado delante
            static const int T[50] = { 670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273,
                1318, 1365, 1413, 1462, 1514, 1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995,
                2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541 };
            int i = -1;
            for (int k = 0; k < 50; k++) if (dHz >= T[k] - 2 && dHz <= T[k] + 2) i = k;
            if (i < 0 && dHz > 0) { for (i = 0; i < 49 && T[i] < dHz; i++) {} }
            i += dir;
            if (i < -1) i = 49;
            if (i > 49) i = -1;
            return i < 0 ? 0 : T[i];
        }
        int memRowsPerPage() const {
            const Rect a = area();
            const int g = (int)(5 * L.k), bh = (int)(44 * L.k), rows = L.land ? 2 : 3;
            const int listH = a.h - rows * (bh + g), rh = L.M->height + L.S->height + (int)(8 * L.k);
            return std::max(2, listH / (rh + g) * (L.land ? 2 : 1));
        }
        Rect memRow(int i) const {                             // i dentro de la página
            const Rect a = area();
            const int g = (int)(5 * L.k), bh = (int)(44 * L.k), rows = L.land ? 2 : 3, cols = L.land ? 2 : 1;
            const Rect list = { a.x, a.y, a.w, a.h - rows * (bh + g) };
            const int per = memRowsPerPage() / cols;
            return cell(list, cols, per, i / per, i % per, g);
        }
        // Botones de abajo: 0 Guardar, 1 ◀, 2 ▶, 3 Borrar, 4 Split, 5 Tono −, 6 Tono +, 7 Filtro −, 8 Filtro +
        Rect memBtn(int i) const {
            const Rect a = area();
            const int g = (int)(5 * L.k), bh = (int)(44 * L.k), rows = L.land ? 2 : 3;
            const Rect bar = { a.x, a.y + a.h - rows * (bh + g) + g, a.w, rows * (bh + g) - g };
            if (L.land) {
                if (i < 4) return cell({ bar.x, bar.y, bar.w, bh }, 4, 1, i, 0, g);
                return cell({ bar.x, bar.y + bh + g, bar.w, bh }, 5, 1, i - 4, 0, g);
            }
            if (i < 4) return cell({ bar.x, bar.y, bar.w, bh }, 4, 1, i, 0, g);
            if (i < 7) return cell({ bar.x, bar.y + bh + g, bar.w, bh }, 3, 1, i - 4, 0, g);
            return cell({ bar.x, bar.y + 2 * (bh + g), bar.w, bh }, 2, 1, i - 7, 0, g);
        }
        void memPage(Fb& fb, const UiState& s) {
            const int per = memRowsPerPage(), n = (int)s.mems.size();
            const int pages = std::max(1, (n + per - 1) / per);
            if (memPage_ >= pages) memPage_ = pages - 1;
            char t[48];
            for (int i = 0; i < per; i++) {
                const Rect r = memRow(i);
                const int k = memPage_ * per + i;
                if (k >= n) { if (n == 0 && i == 0) fb.text(r.x + 8, r.y + 6, "Sin memorias: «Guardar» guarda lo que hay", *L.S, MUT); continue; }
                const UiState::MemView& m = s.mems[k];
                const bool here = m.f == s.freq;
                const bool pr = held_ == 300 + i && pressed_;
                box(fb, r.x, r.y, r.w, r.h, (int)(8 * L.k), pr ? BTN_ON : (memDel_ ? FAULT_BG : CARD), here ? ACC : CARDB);
                snprintf(t, sizeof t, "%d", k + 1);
                fb.text(r.x + 8, r.y + 4, t, *L.S, MUT);
                fb.text(r.x + 8 + Fb::textWidth(*L.S, "20 "), r.y + 4, fit(*L.M, m.name, r.w - 90).c_str(), *L.M, FG);
                const std::string fm = fmtFreq(m.f) + "  " + dispMode(m.m);
                fb.text(r.x + 8 + Fb::textWidth(*L.S, "20 "), r.y + 4 + L.M->height, fit(*L.S, fm, r.w - 16).c_str(), *L.S, here ? ACC : MUT);
            }
            snprintf(t, sizeof t, "%d / %d", memPage_ + 1, pages);
            catButton(fb, memBtn(0), 320, "Guardar", false, !s.catLink || n >= 20, BTN);
            catButton(fb, memBtn(1), 321, "◀", false, memPage_ == 0, BTN);
            catButton(fb, memBtn(2), 322, "▶", false, memPage_ >= pages - 1, BTN);
            catButton(fb, memBtn(3), 323, memDel_ ? "Borrando" : "Borrar", memDel_, n == 0, STOPC);
            catButton(fb, memBtn(4), 324, "Split", s.split, !s.catLink || s.rxOnly, SEL);
            if (s.tone > 0) snprintf(t, sizeof t, "%d,%d Hz", s.tone / 10, s.tone % 10); else snprintf(t, sizeof t, "sin tono");
            catButton(fb, memBtn(5), 325, (std::string("− ") + t).c_str(), false, !s.catLink || s.rxOnly, BTN);
            catButton(fb, memBtn(6), 326, "Tono +", false, !s.catLink || s.rxOnly, BTN);
            if (s.bw > 0) snprintf(t, sizeof t, "%.1f kHz", s.bw / 1000.0); else snprintf(t, sizeof t, "filtro");
            for (char* p = t; *p; p++) if (*p == '.') *p = ',';
            catButton(fb, memBtn(7), 327, (std::string("− ") + t).c_str(), false, !s.canBw, BTN);
            catButton(fb, memBtn(8), 328, "Filtro +", false, !s.canBw, BTN);
        }
        UiCmd memTouch(int x, int y, const UiState& s) {
            UiCmd c;
            const int per = memRowsPerPage(), n = (int)s.mems.size();
            for (int i = 0; i < per; i++) {
                const int k = memPage_ * per + i;
                if (k >= n || !memRow(i).in(x, y)) continue;
                held_ = 300 + i;
                c.cmd = Cmd::CAT; c.cat = memDel_ ? CatOp::MEM_DEL : CatOp::MEM_GO; c.value = k;
                if (memDel_ && n <= 1) memDel_ = false;
                return c;
            }
            static const int BW[] = { 500, 1800, 2400, 2700, 3000, 6000, 8000, 10000, 12500, 15000, 25000, 50000, 200000 };
            for (int i = 0; i < 9; i++) {
                if (!memBtn(i).in(x, y)) continue;
                held_ = 320 + i;
                c.cmd = Cmd::CAT;
                switch (i) {
                    case 0: if (s.catLink && n < 20) c.cat = CatOp::MEM_SAVE; break;
                    case 1: if (memPage_ > 0) memPage_--; break;
                    case 2: if ((memPage_ + 1) * per < n) memPage_++; break;
                    case 3: memDel_ = !memDel_ && n > 0; break;
                    case 4: if (s.catLink && !s.rxOnly) { c.cat = CatOp::SPLIT; c.value = s.split ? 0 : 1; } break;
                    case 5: case 6: if (s.catLink && !s.rxOnly) { c.cat = CatOp::TONE; c.value = ctcssStep(s.tone, i == 6 ? 1 : -1); } break;
                    case 7: case 8:
                        if (s.canBw) {
                            int k = 0;
                            while (k < 12 && BW[k] < s.bw) k++;
                            if (i == 7) k = k > 0 ? k - 1 : 0; else if (k < 12 && BW[k] <= s.bw) k++;
                            c.cat = CatOp::BW; c.value = BW[k];
                        }
                        break;
                }
                if (c.cat == CatOp::NONE) c.cmd = Cmd::NONE;
                return c;
            }
            return c;
        }

        // ------------------------------------------------------------------------------------------------- antena
        // Diagrama polar del último barrido, y botones: 0 Barrido 360° / Parar, 1 Auto-pico, 2 IBP corto, 3 IBP largo, 4 Al máximo
        void antAreas(Rect& plot, Rect& side) const {
            const Rect a = area();
            const int g = (int)(6 * L.k);
            if (L.land) { const int pw = std::min(a.h, a.w * 55 / 100); plot = { a.x, a.y, pw, a.h }; side = { a.x + pw + g, a.y, a.w - pw - g, a.h }; }
            else {
                const int sideH = 3 * (int)(44 * L.k) + 2 * g + 3 * L.S->height + 2 * g;
                const int ph = std::min(a.w, a.h - sideH - g);
                plot = { a.x, a.y, a.w, ph }; side = { a.x, a.y + ph + g, a.w, a.h - ph - g };
            }
        }
        Rect antBtn(int i) const {
            Rect p, sd; antAreas(p, sd);
            const int g = (int)(5 * L.k), bh = (int)(44 * L.k);
            const Rect bar = { sd.x, sd.y + sd.h - 3 * bh - 2 * g, sd.w, 3 * bh + 2 * g };
            if (i == 0) return { bar.x, bar.y, (bar.w - g) / 2, bh };
            if (i == 1) return { bar.x + (bar.w - g) / 2 + g, bar.y, (bar.w - g) / 2, bh };
            if (i == 2) return { bar.x, bar.y + bh + g, (bar.w - g) / 2, bh };
            if (i == 3) return { bar.x + (bar.w - g) / 2 + g, bar.y + bh + g, (bar.w - g) / 2, bh };
            return { bar.x, bar.y + 2 * (bh + g), bar.w, bh };
        }
        void antPage(Fb& fb, const UiState& s) {
            Rect p, sd; antAreas(p, sd);
            card(fb, p, CARD);
            const int R = std::min(p.w, p.h) / 2 - (int)(16 * L.k), cx = p.x + p.w / 2, cy = p.y + p.h / 2;
            for (int k = 1; k <= 3; k++) fb.ring(cx, cy, R * k / 3.0, 1, LINE);
            for (int a = 0; a < 360; a += 30) {
                const double r = a * M_PI / 180;
                fb.line(cx, cy, cx + sin(r) * R, cy - cos(r) * R, 1, LINE);
            }
            fb.text(cx, cy - R - L.S->height, "N", *L.S, RED, CENTER);
            // Puntos: radio por el nivel entre el mínimo y el máximo del barrido
            double lo = 1e9, hi = -1e9;
            for (const auto& q : s.sweepPts) if (!std::isnan(q.second)) { lo = std::min(lo, q.second); hi = std::max(hi, q.second); }
            if (hi > -1e9) {
                if (hi - lo < 3) lo = hi - 3;
                double px = NAN, py = NAN;
                for (const auto& q : s.sweepPts) {
                    if (std::isnan(q.second)) { px = py = NAN; continue; }
                    const double r = R * (0.1 + 0.9 * (q.second - lo) / (hi - lo)), a = q.first * M_PI / 180;
                    const double x = cx + sin(a) * r, y = cy - cos(a) * r;
                    if (!std::isnan(px)) fb.line(px, py, x, y, 2.5 * L.k, ACC);
                    fb.fillCircle((int)x, (int)y, (int)(2.5 * L.k), ACC);
                    px = x; py = y;
                }
            }
            if (!std::isnan(s.sweepBest)) {
                const double a = s.sweepBest * M_PI / 180;
                fb.line(cx, cy, cx + sin(a) * R, cy - cos(a) * R, 2 * L.k, GREEN);
            }
            if (!std::isnan(s.az)) {                                          // dónde está la antena
                const double a = s.az * M_PI / 180;
                fb.fillCircle((int)(cx + sin(a) * (R + 8 * L.k)), (int)(cy - cos(a) * (R + 8 * L.k)), (int)(4 * L.k), YEL);
            }
            // Estado
            char t[96];
            int y = sd.y + 2;
            if (s.sweepRun) snprintf(t, sizeof t, "%s %d / %d · %.0f°", s.sweepPeak ? "Auto-pico" : "Barrido", s.sweepI + 1, s.sweepN, s.sweepAz);
            else if (s.sweepDone && !std::isnan(s.sweepBest)) snprintf(t, sizeof t, "Máximo %.1f° (%+.1f dB S9)", s.sweepBest, s.sweepBestDb);
            else if (s.sweepDone) snprintf(t, sizeof t, "Sin lecturas del S-meter");
            else snprintf(t, sizeof t, "Barrido: el S-meter en cada punto");
            for (char* q = t; *q; q++) if (*q == '.') *q = ',';
            for (const std::string& l : wrap(*L.S, t, sd.w)) { fb.text(sd.x, y, l.c_str(), *L.S, FG); y += L.S->height; }
            const std::string ib = s.ibpMode ? s.ibpText : (s.ibpOnAir.empty() ? "IBP: sintoniza 14.100-28.200" : "En el aire: " + s.ibpOnAir);
            for (const std::string& l : wrap(*L.S, ib, sd.w)) { fb.text(sd.x, y, l.c_str(), *L.S, s.ibpMode ? ACC : MUT); y += L.S->height; }
            const bool busy = s.sweepRun;
            catButton(fb, antBtn(0), 400, busy && !s.sweepPeak ? "Parar" : "Barrido 360°", busy && !s.sweepPeak, (busy && s.sweepPeak) || !s.catLink, STOPC);
            catButton(fb, antBtn(1), 401, busy && s.sweepPeak ? "Parar" : "Auto-pico ±10°", busy && s.sweepPeak, (busy && !s.sweepPeak) || !s.catLink, STOPC);
            catButton(fb, antBtn(2), 402, "IBP corto", s.ibpMode == 1, busy, SEL);
            catButton(fb, antBtn(3), 403, "IBP largo", s.ibpMode == 2, busy, SEL);
            catButton(fb, antBtn(4), 404, "Apuntar al máximo", false, busy || std::isnan(s.sweepBest), BTN);
        }
        UiCmd antTouch(int x, int y, const UiState& s) {
            UiCmd c;
            for (int i = 0; i < 5; i++) {
                if (!antBtn(i).in(x, y)) continue;
                held_ = 400 + i;
                const bool busy = s.sweepRun;
                switch (i) {
                    case 0: if (!(busy && s.sweepPeak) && s.catLink) { c.cmd = Cmd::SWEEP; c.value = busy ? 0 : 1; } break;
                    case 1: if (!(busy && !s.sweepPeak) && s.catLink) { c.cmd = Cmd::PEAK; c.value = busy ? 0 : 1; } break;
                    case 2: case 3: if (!busy) { c.cmd = Cmd::IBP; c.value = s.ibpMode == i - 1 ? 0 : i - 1; } break;
                    case 4: if (!busy && !std::isnan(s.sweepBest)) { c.cmd = Cmd::GOTO; c.az = s.sweepBest; } break;
                }
                return c;
            }
            return c;
        }

        void catPage(Fb& fb, const UiState& s) {
            const LcdFont &S = *L.S, &F = *L.L;
            // Frecuencia
            const Rect& fc = L.freqCard;
            card(fb, fc, CARD);
            if (s.ptt) fb.fillRect(fc.x + 6, fc.y + fc.h - (int)(4 * L.k), fc.w - 12, (int)(3 * L.k), RED);
            fb.fillCircle(fc.x + fc.w - (int)(14 * L.k), fc.y + (int)(14 * L.k), (int)(5 * L.k), s.catLink ? GREEN : RED);
            // Tono CTCSS a la derecha de la línea de la emisora (en vertical no cabe con la subida)
            int rigW = fc.w - (int)(40 * L.k);
            if (s.tone > 0) {
                char tb[20]; snprintf(tb, sizeof tb, "CTCSS %d.%d", s.tone / 10, s.tone % 10);
                const int tx = fc.x + fc.w - (int)(26 * L.k);
                fb.text(tx, fc.y + 6, tb, S, YEL, RIGHT);
                rigW -= Fb::textWidth(S, tb) + 8;
            }
            fb.text(fc.x + 10, fc.y + 6, fit(S, s.rig.empty() ? "Emisora" : s.rig, rigW).c_str(), S, MUT);
            std::string fq = s.catLink && s.freq ? fmtFreq(s.freq) : "---.---.---";
            const int mhzW = Fb::textWidth(S, "MHz") + 6, fw = Fb::textWidth(F, fq.c_str());
            const int fx = fc.x + (fc.w - fw - mhzW) / 2, fy = fc.y + S.height + 8;
            fb.text(fx, fy, fq.c_str(), F, s.catLink ? FG : MUT);
            fb.text(fx + fw + 6, fy + F.ascent - S.ascent, "MHz", S, MUT);
            // Modo, VFO, RX/TX
            int px = fc.x + 10;
            const int py = fy + F.height + (int)(2 * L.k);
            auto pill = [&](const std::string& t, uint16_t bg, uint16_t fg) {
                const int w = Fb::textWidth(S, t.c_str()) + (int)(16 * L.k), h = S.height + 4;
                fb.fillRound(px, py, w, h, h / 2, bg);
                fb.text(px + w / 2, py + 2, t.c_str(), S, fg, CENTER);
                px += w + 6;
            };
            pill(s.mode.empty() ? "--" : dispMode(s.mode), PILL_MODE, FG);
            if (!s.rxOnly) pill(std::string("VFO ") + s.vfo, PILL_MODE, FG);
            pill(s.ptt ? "TX" : "RX", s.ptt ? RED : PILL_RX, s.ptt ? WHITE : FG);
            if (s.txFreq) {
                const std::string t = "↑ " + fmtFreq(s.txFreq) + (s.txMode.empty() ? "" : " " + s.txMode);
                fb.text(fc.x + fc.w - 10, py + 2, fit(S, t, fc.x + fc.w - 10 - px).c_str(), S, s.ptt ? RED : FG, RIGHT);
            }
            // S-meter: el de la app (Widgets.kt SMeterBar)
            sMeter(fb, L.smeter, s.smeter);
            char t[48];
            // Seguimiento (satélite / Doppler)
            const Rect& tc = L.trackCard;
            card(fb, tc, s.tracking ? TRACK_BG : CARD);
            if (s.tracking) {
                snprintf(t, sizeof t, "Siguiendo %s", s.trackName.empty() ? "satélite" : s.trackName.c_str());
                fb.text(tc.x + 10, tc.y + 4, t, S, ACC);
                snprintf(t, sizeof t, "Doppler %+.1f kHz", s.doppler / 1000.0);
                fb.text(tc.x + 10, tc.y + 4 + S.height, t, S, FG);
            } else {
                fb.text(tc.x + 10, tc.y + 4, "Seguimiento apagado", S, MUT);
                fb.text(tc.x + 10, tc.y + 4 + S.height, "SAT del tracker o rigctld (GPredict)", S, MUT);
            }
            // Sintonía
            catButton(fb, L.tuneDown, 100, "−", false, !s.catLink, BTN);
            catButton(fb, L.tuneUp, 101, "+", false, !s.catLink, BTN);
            catButton(fb, L.stepBtn, 102, ("Paso " + fmtStep(s.step)).c_str(), false, false, BTN);
            for (int i = 0; i < 6; i++) catButton(fb, L.modeBtn[i], 110 + i, CAT_MODES[i], s.mode == CAT_MODES[i] || (i == 5 && s.mode.rfind("PKT", 0) == 0), !s.catLink, SEL);
            if (!L.land) fb.text(L.W / 2, 378, s.rxOnly ? "Receptor: sin PTT" : (s.allowPtt ? "PTT: mantener pulsado para emitir" : "PTT desactivado (cat.ptt)"), S, MUT, CENTER);
            catButton(fb, L.trackBtn, 103, "Seguir", s.tracking, !s.catLink, SEL);
            catButton(fb, L.vfoBtn, 104, "A / B", false, !s.catLink || s.rxOnly, BTN);
            catButton(fb, L.pttBtn, 105, "PTT", s.ptt, !(s.allowPtt && s.catLink), STOPC);
        }

        Rect qrRect_;

        // QR del donativo con su margen claro de 2 módulos; qm = puntos por módulo
        void qr(Fb& fb, int x, int y, int qm) {
            const int qn = LCD_QR_N + 4;
            fb.fillRect(x, y, qn * qm, qn * qm, hex(0xFFFFFF));
            for (int yy = 0; yy < LCD_QR_N; yy++)
                for (int xx = 0; xx < LCD_QR_N; xx++)
                    if (LCD_QR[yy] >> xx & 1) fb.fillRect(x + (xx + 2) * qm, y + (yy + 2) * qm, qm, qm, hex(0x000000));
        }

        // El QR grande, para leerlo con el móvil en pantallas pequeñas (se toca el QR de «Acerca de»)
        void qrPage(Fb& fb) {
            const LcdFont& S = *L.S;
            const int qn = LCD_QR_N + 4, top = L.hdrH + 8, bottom = L.H - 8 - 2 * (S.height + 4);
            int qm = (bottom - top) / qn;
            if (qm * qn > L.W - 16) qm = (L.W - 16) / qn;
            const int x = (L.W - qn * qm) / 2, y = top + (bottom - top - qn * qm) / 2;
            qr(fb, x, y, qm);
            fb.text(L.W / 2, bottom + 4, "Donativos: paypal.me/ea7jrs", S, ACC, CENTER);
            fb.text(L.W / 2, bottom + 8 + S.height, "Toca para volver", S, MUT, CENTER);
        }

        Rect ic_, ac_;
        int  lh_ = 21;                               // tarjetas de información y Acerca de (el brillo está en Ajustes)
        void infoLine(Fb& fb, int& y, const char* k, const std::string& v) {
            const Rect& c = ic_;
            fb.text(c.x + 8, y, k, *L.S, MUT);
            fb.text(c.x + L.infoValX, y, fit(*L.S, v.empty() ? "-" : v, c.w - L.infoValX - 8).c_str(), *L.S, FG);
            y += lh_;
        }

        void infoPage(Fb& fb, const UiState& s) {
            const LcdFont &S = *L.S, &M = *L.M;
            // Hasta abajo: en apaisada, las dos columnas; en vertical, la de información a su medida y Acerca de debajo
            const int bottom = L.H - (int)(8 * L.k);
            const int extra = (!s.clock.empty()) + (!s.sd.empty()) + (!s.bat.empty()) + (!s.env.empty()) + (!s.tilt.empty()) + (!s.gyro.empty());
            const bool split = L.land && extra < 3;     // con muchas filas, rotctld y JSON en una
            const int nl = 10 + extra + (split ? 1 : 0);
            const int top = L.hdrH + (int)(6 * L.k), pad = (int)(6 * L.k);
            ic_ = L.infoCard; ac_ = L.aboutCard;
            ic_.y = ac_.y = top;
            if (L.land) {
                ic_.h = ac_.h = bottom - top;
                ic_.w = (L.W - 3 * pad) * 58 / 100;                     // más ancha: los valores largos (WiFi, Placa, Reloj)
                ac_.x = ic_.x + ic_.w + pad; ac_.w = L.W - pad - ac_.x;
                lh_ = std::min(L.lineH, (ic_.h - 2 * pad) / nl);
            } else {
                lh_ = L.lineH;
                ic_.h = 2 * pad + nl * lh_;
                ac_.y = ic_.y + ic_.h + 6; ac_.h = bottom - ac_.y;
            }
            const Rect& ic = ic_;
            card(fb, ic, CARD);
            int y = ic.y + pad + (lh_ - S.height) / 2;
            char t[64];
            infoLine(fb, y, "Nombre", s.name);
            infoLine(fb, y, "Indicativo", s.call);
            infoLine(fb, y, "Placa", s.board);
            infoLine(fb, y, "Chip", s.chip);
            infoLine(fb, y, "Mando", s.drv);
            infoLine(fb, y, "WiFi", s.wifi);
            infoLine(fb, y, "IP", s.ip);
            std::string p;
            if (s.rotctld) { snprintf(t, sizeof t, "%d", s.rotctld); p = t; } else p = "apagado";
            if (split) {                                // con muchas filas, rotctld y JSON en una línea para que quepa
                infoLine(fb, y, "rotctld", p);
                snprintf(t, sizeof t, "%d", s.apiPort);
                infoLine(fb, y, "JSON", s.apiPort ? t : "");
            } else {
                if (s.apiPort) { snprintf(t, sizeof t, " · JSON %d", s.apiPort); p += t; }
                infoLine(fb, y, "rotctld", p);
            }
            infoLine(fb, y, "Bluetooth", !s.ble ? "apagado" : (s.bleConn ? "BLE conectado" : "BLE esperando"));
            snprintf(t, sizeof t, "%luh %02lum · %s", (unsigned long)(s.upS / 3600), (unsigned long)(s.upS / 60 % 60), s.faultText.c_str());
            infoLine(fb, y, "Encendido", t);
            if (!s.clock.empty()) infoLine(fb, y, "Reloj", s.clock);
            if (!s.bat.empty()) infoLine(fb, y, "Batería", s.bat);
            if (!s.env.empty()) infoLine(fb, y, "Caja", s.env);
            if (!s.tilt.empty()) infoLine(fb, y, "Inclinación", s.tilt);
            if (!s.gyro.empty()) infoLine(fb, y, "Giroscopios", s.gyro);
            if (!s.sd.empty()) infoLine(fb, y, "microSD", s.sd);

            // Acerca de (como el tracker y la WebUI)
            const Rect& ac = ac_;
            card(fb, ac, CARD);
            // QR del donativo (como la Display): en apaisada, debajo del texto; en vertical, a la derecha del texto.
            // El título «Acerca de» solo si cabe con el QR.
            const int qn = LCD_QR_N + 4;                // con 2 módulos de margen claro
            const int titleH = M.height + 4;
            int qm = 0, qx = 0, qy = 0;
            if (!L.land) {
                qm = (ac.h - 12) / qn; if (qm > 3) qm = 3;
                qx = ac.x + ac.w - 6 - qn * qm; qy = ac.y + (ac.h - qn * qm) / 2;
            }
            const int aw = (L.land ? ac.w : qx - ac.x) - 16, lh = S.height + (L.land ? 0 : 1);
            std::vector<std::pair<std::string, uint16_t>> lines;
            auto para = [&](const std::string& txt, uint16_t c) { for (const std::string& l : wrap(S, txt, aw)) lines.push_back({l, c}); };
            para("APRS LoRa+ Rotor " + s.ver, FG);
            para("© 2026 Manuel - EA7JRS", FG);
            para("ea7jrs.github.io/APRS-LoRa-Plus", ACC);
            para("paypal.me/ea7jrs", ACC);
            para("GPL-3.0-or-later", MUT);                                               // fuentes DejaVu: NOTICE_FONTS.md
            const int textH = (int)lines.size() * lh;
            bool title;
            if (L.land) title = ac.h - 12 - textH - titleH >= qn * 3 + 4;
            else        title = 4 + titleH + textH <= ac.h - 4;
            int ay = ac.y + 4;
            if (title) { fb.text(ac.x + 8, ay, "Acerca de", M, MUT); ay += titleH; }
            for (const auto& l : lines) { fb.text(ac.x + 8, ay, l.first.c_str(), S, l.second); ay += lh; }
            if (L.land) {
                const int room = ac.y + ac.h - 8 - (ay + 4);
                qm = room / qn; if (qm * qn > ac.w - 16) qm = (ac.w - 16) / qn; if (qm > 8) qm = 8;
                qx = ac.x + (ac.w - qn * qm) / 2; qy = ay + 4 + (room - qn * qm) / 2;
            }
            qrRect_ = {};
            if (qm >= 2) { qr(fb, qx, qy, qm); qrRect_ = { qx, qy, qn * qm, qn * qm }; }
        }
    };
}
