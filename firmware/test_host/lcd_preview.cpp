/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 *
 * Pantalla táctil en el PC: comprueba los toques en las dos disposiciones (vertical 320 x 480 y apaisadas 600 x 450 y 1024 x 600)
 * y dibuja las pantallas en ficheros PPM (lcd_out/) para verlas.
 */

#include <cstdio>
#include <vector>
#include <algorithm>
#include <string>
#include "../src/lcd_ui.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static void writePpm(const Lcd::Fb& fb, const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { printf("no se puede escribir %s\n", path.c_str()); return; }
    fprintf(f, "P6\n%d %d\n255\n", fb.w, fb.h);
    for (int i = 0; i < fb.w * fb.h; i++) {
        const uint16_t v = Lcd::swap16(fb.px[i]);
        const uint8_t r = (uint8_t)(((v >> 11) & 31) * 255 / 31), g = (uint8_t)(((v >> 5) & 63) * 255 / 63), b = (uint8_t)((v & 31) * 255 / 31);
        fputc(r, f); fputc(g, f); fputc(b, f);
    }
    fclose(f);
}

static void center(const Lcd::Rect& r, int& x, int& y) { x = r.x + r.w / 2; y = r.y + r.h / 2; }

static void run(int W, int H, const std::string& out, int theme = Lcd::THEME_APP) {
    std::vector<uint16_t> buf(W * H);
    Lcd::Fb fb;
    fb.attach(buf.data(), W, H);
    Lcd::Ui ui(W, H, theme);
    const Lcd::Layout& L = ui.L;
    char pre[16];
    snprintf(pre, sizeof pre, "%s%dx%d_", theme == Lcd::THEME_LIGHT ? "light_" : "", W, H);
    const std::string p = out + "/" + pre;

    Lcd::UiState s;
    s.ver = "5.5.13"; s.name = "APRS-Rotor"; s.call = "EA7JRS-12"; s.board = W > H ? "waveshare_s3_amoled241" : "waveshare_c5_lcd35";
    s.chip = W > H ? "ESP32-S3" : "ESP32-C5";
    s.gpsOn = true; s.gpsSrc = "u-blox"; s.lat = 36.53020; s.lon = -6.28390; s.alt = 12; s.sats = 9;   // tarjeta GPS (apaisadas)
    s.drv = "direct (relays)"; s.ip = "192.168.1.57"; s.wifi = "Casa (-61 dBm)"; s.rotctld = 4533; s.apiPort = 4534;
    s.ble = true; s.bleConn = true; s.upS = 3 * 3600 + 25 * 60; s.maxAz = 450;
    s.az = 123.4; s.el = 32.5; s.taz = 210.0; s.tel = 45.0; s.maz = 123.4; s.moving = true;

    // ---- pantalla de arranque: el logo cabe entero, fondo #131A22 en las esquinas, texto debajo dentro de la pantalla
    ui.splash(fb, "5.5.13");
    writePpm(fb, p + "splash.ppm");
    const uint16_t sbg = Lcd::hex(LCD_SPLASH_BG);
    CHECK(fb.get(0, 0) == sbg && fb.get(W - 1, H - 1) == sbg);
    CHECK(LCD_SPLASH_W <= W && LCD_SPLASH_H + L.S->height + 6 <= H);
    const double sk = std::max(1.0, (double)(H - L.S->height - 18) / LCD_SPLASH_H);
    const int sh = (int)(LCD_SPLASH_H * sk);
    {
        int lit = 0;
        for (int yy = 0; yy < H; yy++) for (int xx = 0; xx < W; xx++) if (fb.get(xx, yy) != sbg) lit++;
        CHECK(lit > LCD_SPLASH_W * LCD_SPLASH_H / 4);
        CHECK(fb.get(W / 2, (H - sh - L.S->height - 6) / 2 + sh / 2) != sbg);
        int below = 0;                                            // "Rotor 5.5.13" bajo el logo
        const int y0 = (H - sh - L.S->height - 6) / 2 + sh + 4;
        for (int yy = y0; yy < y0 + L.S->height && yy < H; yy++) for (int xx = 0; xx < W; xx++) if (fb.get(xx, yy) != sbg) below++;
        CHECK(below > 20);
    }

    int x, y;
    // ---- botones: CCW mantenido, soltar = STOP
    center(L.btn[0], x, y);
    Lcd::UiCmd c = ui.touch(true, x, y, 1000, s);
    CHECK(c.cmd == Lcd::Cmd::MOVE && c.dir == 8);
    ui.setFrameTime(1100);
    ui.draw(fb, s);
    writePpm(fb, p + "main_ccw_pressed.ppm");
    c = ui.touch(true, x + 2, y + 2, 1200, s);
    CHECK(c.cmd == Lcd::Cmd::NONE);
    c = ui.touch(false, 0, 0, 1500, s);
    CHECK(c.cmd == Lcd::Cmd::STOP);
    const int dirs[6] = { 8, 0, 16, 4, 0, 2 };
    for (int i = 0; i < 6; i++) {
        center(L.btn[i], x, y);
        c = ui.touch(true, x, y, 2000 + i * 100, s);
        if (dirs[i]) CHECK(c.cmd == Lcd::Cmd::MOVE && c.dir == dirs[i]);
        else CHECK(c.cmd == (i == 1 ? Lcd::Cmd::STOP : Lcd::Cmd::PARK));
        c = ui.touch(false, 0, 0, 2050 + i * 100, s);
        CHECK(c.cmd == (dirs[i] ? Lcd::Cmd::STOP : Lcd::Cmd::NONE));
    }
    s.hasEl = false;
    center(L.btn[5], x, y);
    c = ui.touch(true, x, y, 3600, s);                       // UP sin elevación: nada
    CHECK(c.cmd == Lcd::Cmd::NONE);
    c = ui.touch(false, 0, 0, 3700, s);
    CHECK(c.cmd == Lcd::Cmd::NONE);
    s.hasEl = true;

    // ---- brújula: toque corto no hace nada; mantenido y soltado = ir a
    const int d = L.r * 8 / 10;
    c = ui.touch(true, L.cx + d, L.cy, 4000, s);             // este
    ui.touch(false, 0, 0, 4100, s);
    CHECK(c.cmd == Lcd::Cmd::NONE);
    ui.touch(true, L.cx + d, L.cy, 5000, s);
    ui.touch(true, L.cx, L.cy + d, 5300, s);                 // arrastra al sur
    ui.setFrameTime(5600);
    CHECK(ui.aiming(5600));
    ui.draw(fb, s);
    writePpm(fb, p + "main_aiming.ppm");
    c = ui.touch(false, 0, 0, 5700, s);
    CHECK(c.cmd == Lcd::Cmd::GOTO && fabs(c.az - 180) < 0.01);
    ui.touch(true, L.cx - d * 7 / 10, L.cy - d * 7 / 10, 6000, s);   // noroeste
    c = ui.touch(false, 0, 0, 6600, s);
    CHECK(c.cmd == Lcd::Cmd::GOTO && fabs(c.az - 315) < 0.01);

    // ---- reposo, fallo, sin elevación
    s.moving = false; s.taz = NAN; s.tel = NAN;
    ui.setFrameTime(7000);
    ui.draw(fb, s);
    writePpm(fb, p + "main_idle.ppm");
    // ---- en movimiento: rumbo y velocidad arriba, viento R / A en el borde, proa verde
    s.hdg = 247.3; s.sog = 6.4; s.twd = 300; s.awa = 38;
    ui.draw(fb, s);
    writePpm(fb, p + "main_motion.ppm");
    CHECK(L.rTop <= L.r && L.rTop > L.r * 6 / 10);
    {
        const double sc = (L.rTop + 2) / 106.0, k = 300 * M_PI / 180;
        const uint16_t c = fb.get(L.cx + (int)lround(sin(k) * 92 * sc), L.cy - (int)lround(cos(k) * 92 * sc));
        CHECK(c == Lcd::hex(0x4DA3FF) || c == Lcd::hex(0x060b14));
        const double ka = (247.3 + 38) * M_PI / 180;
        const uint16_t ca = fb.get(L.cx + (int)lround(sin(ka) * 92 * sc), L.cy - (int)lround(cos(ka) * 92 * sc));
        CHECK(ca == Lcd::hex(0xFF9F43) || ca == Lcd::hex(0x060b14));
    }
    s.hdg = s.sog = s.twd = s.awa = NAN;
    s.fault = 1; s.faultText = "STALL AZ";
    ui.draw(fb, s);
    writePpm(fb, p + "main_fault.ppm");
    center(L.status, x, y);
    c = ui.touch(true, x, y, 7100, s);
    CHECK(c.cmd == Lcd::Cmd::CLEAR_FAULT);
    ui.touch(false, 0, 0, 7200, s);
    // aparcado por viento: tarjeta roja y toque = liberar
    s.fault = 6; s.faultText = "WIND"; s.wind = "20/28 m/s";
    ui.draw(fb, s);
    writePpm(fb, p + "main_wind.ppm");
    CHECK(fb.get(L.status.x + 3, L.status.y + L.status.h / 2) == ui.FAULT_BG);
    { center(L.status, x, y); Lcd::UiCmd cw = ui.touch(true, x, y, 7400, s); CHECK(cw.cmd == Lcd::Cmd::CLEAR_FAULT); ui.touch(false, 0, 0, 7450, s); }
    s.wind.clear();
    s.fault = 0; s.faultText = "OK";
    // siguiendo la luna: estado en el color de acento
    s.sky = "Siguiendo la luna 162,4° / 22,7°"; s.trk = "Luna"; s.taz = 162.4; s.tel = 22.7;
    ui.draw(fb, s);
    writePpm(fb, p + "main_sky.ppm");
    s.sky.clear(); s.trk.clear();
    s.hasEl = false; s.el = NAN; s.az = 359.9; s.maz = 380; s.taz = 20; s.moving = true;
    ui.draw(fb, s);
    writePpm(fb, p + "main_az_only.ppm");
    s.hasEl = true; s.el = 32.5; s.maz = 123.4;

    // ---- información
    {   // botón claro / oscuro / auto: auto → claro → oscuro → auto
        s.themeMode = Lcd::MODE_AUTO;
        Lcd::UiCmd tc = ui.touch(true, L.themeX, L.infoY, 7900, s); ui.touch(false, 0, 0, 7910, s);
        CHECK(tc.cmd == Lcd::Cmd::THEME && tc.value == Lcd::MODE_LIGHT);
        s.themeMode = Lcd::MODE_DARK;
        tc = ui.touch(true, L.themeX, L.infoY, 7920, s); ui.touch(false, 0, 0, 7930, s);
        CHECK(tc.cmd == Lcd::Cmd::THEME && tc.value == Lcd::MODE_AUTO);
        CHECK(L.themeX + L.infoR < L.infoX - L.infoR && (!s.catOn || L.catBtn.x + L.catBtn.w < L.themeX - L.infoR));
        CHECK(L.catBtn.x + L.catBtn.w < L.themeX - L.infoR);
    }
    // ---- menú ⚙: Ajustes, Información (y Radio con CAT)
    ui.touch(true, L.infoX, L.infoY, 7950, s);
    ui.touch(false, 0, 0, 7960, s);
    CHECK(ui.page == Lcd::Ui::MENU);
    ui.draw(fb, s);
    writePpm(fb, p + "menu.ppm");
    for (int i = 0; i < 3; i++) { const Lcd::Rect r = ui.menuRectPublic(i, 3); CHECK(r.x >= 0 && r.x + r.w <= W && r.y + r.h <= H && r.y > L.hdrH); }
    // Ajustes
    center(ui.menuRectPublic(0, 2), x, y);
    ui.touch(true, x, y, 7970, s); ui.touch(false, 0, 0, 7980, s);
    CHECK(ui.page == Lcd::Ui::SET);
    s.hasBle = true; s.hasSpp = W == 320; s.btMode = 1; s.btRun = 1; s.dimS = 300; s.themeMode = Lcd::MODE_AUTO;
    ui.draw(fb, s);
    writePpm(fb, p + "settings.ppm");
    for (int i = 0; i < 3; i++) { const Lcd::Rect r = ui.setRowPublic(i); CHECK(r.y > L.hdrH && r.y + r.h <= H && r.h >= 40 && r.h <= H / 4); }
    for (int i = 0; i < 5; i++) { const Lcd::Rect r = ui.menuRectPublic(i, 5); CHECK(r.h >= 36 && r.h <= H / 7); }   // listas compactas
    {
        int sx, sy;
        center(ui.setOptPublic(0, 2, 3), sx, sy);
        Lcd::UiCmd sc = ui.touch(true, sx, sy, 7990, s); ui.touch(false, 0, 0, 7995, s);
        CHECK(sc.cmd == Lcd::Cmd::BRIGHT && sc.value == 90);
        center(ui.setOptPublic(1, 3, 4), sx, sy);
        sc = ui.touch(true, sx, sy, 8005, s); ui.touch(false, 0, 0, 8006, s);
        CHECK(sc.cmd == Lcd::Cmd::DIM && sc.value == 900);
        center(ui.setOptPublic(2, 0, 1), sx, sy);             // reiniciar: solo manteniendo pulsado
        sc = ui.touch(true, sx, sy, 8010, s);
        CHECK(sc.cmd == Lcd::Cmd::NONE);
        sc = ui.touch(true, sx, sy, 8500, s);
        CHECK(sc.cmd == Lcd::Cmd::NONE);
        sc = ui.touch(true, sx, sy, 9600, s);
        CHECK(sc.cmd == Lcd::Cmd::REBOOT);
        sc = ui.touch(true, sx, sy, 9700, s);
        CHECK(sc.cmd == Lcd::Cmd::NONE);                      // una sola vez
        ui.touch(false, 0, 0, 9800, s);
        sc = ui.touch(true, sx, sy, 9900, s); ui.touch(false, 0, 0, 9950, s);   // toque corto: nada
        CHECK(sc.cmd == Lcd::Cmd::NONE);
    }
    ui.touch(true, L.infoX, L.infoY, 7999, s);                // × vuelve al menú
    ui.touch(false, 0, 0, 7999, s);
    CHECK(ui.page == Lcd::Ui::MENU);
    // Conectividad: WiFi, IP y Bluetooth (como WebUI > Conectividad)
    center(ui.menuRectPublic(1, 3), x, y);
    ui.touch(true, x, y, 9990, s); ui.touch(false, 0, 0, 9995, s);
    CHECK(ui.page == Lcd::Ui::CONN);
    s.wifi = "Casa (-61 dBm)"; s.ip = "192.168.1.57 · aprs-rotor.local";
    {
        int sx, sy;
        const int bn = s.hasSpp ? 3 : 2;
        center(ui.setOptPublic(2, 0, bn), sx, sy);
        Lcd::UiCmd sc = ui.touch(true, sx, sy, 10000, s); ui.touch(false, 0, 0, 10005, s);
        CHECK(sc.cmd == Lcd::Cmd::BT && sc.value == 0);
        s.btMode = 0;                                         // pendiente de reiniciar
        ui.draw(fb, s);
        writePpm(fb, p + "conn.ppm");
        s.btMode = 1;
    }
    ui.touch(true, L.infoX, L.infoY, 10010, s); ui.touch(false, 0, 0, 10015, s);
    CHECK(ui.page == Lcd::Ui::MENU);
    center(ui.menuRectPublic(2, 3), x, y);
    ui.touch(true, x, y, 8000, s);
    ui.touch(false, 0, 0, 8100, s);
    CHECK(ui.page == Lcd::Ui::INFO);
    if (L.W >= 800) s.sd = "1820 MB libres · 245 líneas";     // LCD-7 / 7B: microSD del registro
    s.clock = L.W >= 800 ? "NTP hace 12 min" : "NTP hace 12 min · RTC";   // C5 / AMOLED: con el RTC
    if (L.W < 800) { s.bat = "78 % · 3,95 V · carga"; s.tilt = "1,2° / -0,4° · base"; }   // C5 / AMOLED
    if (L.W == 320) s.env = "31,2 °C · 45 %";                 // C5: SHTC3
    ui.draw(fb, s);
    writePpm(fb, p + "info.ppm");
    s.sd.clear(); s.clock.clear(); s.bat.clear(); s.env.clear(); s.tilt.clear();
    // QR del donativo: tocarlo lo amplía; cualquier toque vuelve
    {
        int qx = 0, qy = 0;
        center(ui.qrRectPublic(), qx, qy);
        CHECK(ui.qrRectPublic().w > 0);
        ui.touch(true, qx, qy, 8110, s); ui.touch(false, 0, 0, 8120, s);
        CHECK(ui.qrBig && ui.page == Lcd::Ui::INFO);
        ui.draw(fb, s);
        writePpm(fb, p + "qr.ppm");
        ui.touch(true, 5, L.H - 5, 8130, s); ui.touch(false, 0, 0, 8140, s);
        CHECK(!ui.qrBig);
        ui.draw(fb, s);
    }
    {   // el brillo ya no está en Información (está en Ajustes)
        Lcd::UiCmd bc = ui.touch(true, L.brMinus.x + 5, L.brMinus.y + 5, 8200, s); ui.touch(false, 0, 0, 8300, s);
        CHECK(bc.cmd != Lcd::Cmd::BRIGHT);
    }
    ui.touch(true, L.infoX, L.infoY, 8600, s);                // × al menú y × a la principal
    ui.touch(false, 0, 0, 8700, s);
    CHECK(ui.page == Lcd::Ui::MENU);
    ui.touch(true, L.infoX, L.infoY, 8710, s);
    ui.touch(false, 0, 0, 8720, s);
    CHECK(ui.page == Lcd::Ui::MAIN);

    // ---- CAT
    ui.touch(true, L.catBtn.x + 5, L.catBtn.y + 5, 9000, s);    // sin CAT configurado: nada
    ui.touch(false, 0, 0, 9050, s);
    CHECK(ui.page == Lcd::Ui::MAIN);
    s.catOn = true; s.catLink = true; s.rig = "IC-9700 · CI-V A2 · 19200"; s.freq = 145825000; s.mode = "FM"; s.vfo = 'A';
    s.smeter = 7; s.step = 5000; s.allowPtt = true; s.tracking = true; s.trackName = "ISS"; s.doppler = 2340;
    s.txFreq = 145990000; s.txMode = "FM"; s.tone = 670;
    ui.draw(fb, s);
    writePpm(fb, p + "main_with_cat.ppm");
    center(L.catBtn, x, y);
    ui.touch(true, x, y, 9100, s);
    ui.touch(false, 0, 0, 9150, s);
    CHECK(ui.page == Lcd::Ui::CAT);
    ui.draw(fb, s);
    writePpm(fb, p + "cat_sat.ppm");
    center(L.tuneUp, x, y);
    c = ui.touch(true, x, y, 9200, s);
    CHECK(c.cmd == Lcd::Cmd::CAT && c.cat == Lcd::CatOp::TUNE && c.value == 1);
    ui.touch(false, 0, 0, 9250, s);
    center(L.tuneDown, x, y);
    c = ui.touch(true, x, y, 9300, s);
    CHECK(c.cmd == Lcd::Cmd::CAT && c.cat == Lcd::CatOp::TUNE && c.value == -1);
    ui.touch(false, 0, 0, 9350, s);
    center(L.stepBtn, x, y);
    c = ui.touch(true, x, y, 9400, s);
    CHECK(c.cat == Lcd::CatOp::STEP && c.value == 12500);
    ui.touch(false, 0, 0, 9450, s);
    center(L.modeBtn[1], x, y);
    c = ui.touch(true, x, y, 9500, s);
    CHECK(c.cat == Lcd::CatOp::MODE && c.text == "USB");
    ui.touch(false, 0, 0, 9550, s);
    center(L.trackBtn, x, y);
    c = ui.touch(true, x, y, 9600, s);
    CHECK(c.cat == Lcd::CatOp::TRACK && c.value == 0);
    ui.touch(false, 0, 0, 9650, s);
    center(L.pttBtn, x, y);
    c = ui.touch(true, x, y, 9700, s);
    CHECK(c.cat == Lcd::CatOp::PTT_ON);
    s.ptt = true;
    ui.draw(fb, s);
    writePpm(fb, p + "cat_tx.ppm");
    c = ui.touch(false, 0, 0, 9900, s);
    CHECK(c.cmd == Lcd::Cmd::CAT && c.cat == Lcd::CatOp::PTT_OFF);
    s.ptt = false; s.allowPtt = false;
    c = ui.touch(true, x, y, 10000, s);                      // PTT desactivado
    CHECK(c.cmd == Lcd::Cmd::NONE);
    ui.touch(false, 0, 0, 10050, s);
    s.tracking = false; s.txFreq = 0; s.freq = 14074000; s.mode = "USB"; s.smeter = 12; s.step = 100; s.rig = "FT-991A · Yaesu · 38400";
    ui.draw(fb, s);
    writePpm(fb, p + "cat_hf.ppm");
    for (int i = 0; i < 6; i++) CHECK(L.modeBtn[i].x + L.modeBtn[i].w <= W && L.modeBtn[i].y + L.modeBtn[i].h <= H);
    CHECK(L.pttBtn.y + L.pttBtn.h <= H && L.trackCard.y + L.trackCard.h <= L.tuneDown.y);
    CHECK(Lcd::Ui::fmtFreqPublic(145825000) == "145.825.000" && Lcd::Ui::fmtFreqPublic(7074000) == "7.074.000");
    // ---- teclado y bandas (tocar la frecuencia)
    {
        static const char* const BN[15] = { "160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "4m", "2m", "70cm", "23cm" };
        s.bandNames.assign(BN, BN + 15); s.band = "20m";
        int kx, ky;
        center(L.freqCard, kx, ky);
        ui.touch(true, kx, ky, 10200, s); ui.touch(false, 0, 0, 10210, s);
        CHECK(ui.page == Lcd::Ui::KEY);
        for (int i = 0; i < 14; i++) { const Lcd::Rect r = ui.keyRectPublic(i); CHECK(r.x >= 0 && r.x + r.w <= W && r.y > L.hdrH && r.y + r.h <= H && r.h >= 30); }
        for (int i = 0; i < 15; i++) { const Lcd::Rect r = ui.bandRectPublic(i, 15); CHECK(r.x >= 0 && r.x + r.w <= W && r.y + r.h <= H && r.h >= 28); }
        auto key = [&](int i) { int a, b; center(ui.keyRectPublic(i), a, b); Lcd::UiCmd k = ui.touch(true, a, b, 10300, s); ui.touch(false, 0, 0, 10310, s); return k; };
        key(6); key(10); key(9); key(0); key(3); key(4);            // 7 0 . 1 4 5 -> "70.145"? (7, 0, ., 1, 4, 5)
        CHECK(ui.entryPublic() == "70.145");
        key(11); CHECK(ui.entryPublic() == "70.14");
        ui.draw(fb, s);
        writePpm(fb, p + "cat_key.ppm");
        Lcd::UiCmd k = key(13);
        CHECK(k.cmd == Lcd::Cmd::CAT && k.cat == Lcd::CatOp::FREQ && k.f == 70140000ULL && ui.page == Lcd::Ui::CAT);
        ui.touch(true, kx, ky, 10400, s); ui.touch(false, 0, 0, 10410, s);
        int bx, by; center(ui.bandRectPublic(12, 15), bx, by);
        k = ui.touch(true, bx, by, 10420, s); ui.touch(false, 0, 0, 10430, s);
        CHECK(k.cat == Lcd::CatOp::BAND && k.text == "2m" && ui.page == Lcd::Ui::CAT);
    }
    // ---- memorias (menú ⚙ > Memorias)
    {
        s.mems = { { "ISS", 145800000, "FM" }, { "SO-50", 436795000, "FM" }, { "FT8 20m", 14074000, "PKTUSB" }, { "Repetidor Jerez", 145650000, "FM" } };
        s.tone = 670; s.split = false; s.canBw = W == 320; s.bw = 12500; s.freq = 145800000;
        ui.touch(true, L.infoX, L.infoY, 10500, s); ui.touch(false, 0, 0, 10510, s);
        CHECK(ui.page == Lcd::Ui::MENU);
        ui.draw(fb, s);
        writePpm(fb, p + "menu_cat.ppm");
        for (int i = 0; i < 5; i++) { const Lcd::Rect r = ui.menuRectPublic(i, 5); CHECK(r.y + r.h <= H); }
        int mx, my; center(ui.menuRectPublic(4, 6), mx, my);
        ui.touch(true, mx, my, 10520, s); ui.touch(false, 0, 0, 10530, s);
        CHECK(ui.page == Lcd::Ui::MEM);
        ui.draw(fb, s);
        writePpm(fb, p + "cat_mem.ppm");
        for (int i = 0; i < 9; i++) { const Lcd::Rect r = ui.memBtnPublic(i); CHECK(r.x >= 0 && r.x + r.w <= W && r.y + r.h <= H && r.y > L.hdrH); }
        CHECK(ui.memRowPublic(0).y > L.hdrH && ui.memRowPublic(0).y + ui.memRowPublic(0).h <= ui.memBtnPublic(0).y);
        int rx, ry; center(ui.memRowPublic(1), rx, ry);
        Lcd::UiCmd m = ui.touch(true, rx, ry, 10540, s); ui.touch(false, 0, 0, 10550, s);
        CHECK(m.cat == Lcd::CatOp::MEM_GO && m.value == 1);
        center(ui.memBtnPublic(6), rx, ry);
        m = ui.touch(true, rx, ry, 10560, s); ui.touch(false, 0, 0, 10570, s);
        CHECK(m.cat == Lcd::CatOp::TONE && m.value == 693);
        center(ui.memBtnPublic(5), rx, ry);
        m = ui.touch(true, rx, ry, 10580, s); ui.touch(false, 0, 0, 10590, s);
        CHECK(m.cat == Lcd::CatOp::TONE && m.value == 0);
        center(ui.memBtnPublic(0), rx, ry);
        m = ui.touch(true, rx, ry, 10600, s); ui.touch(false, 0, 0, 10610, s);
        CHECK(m.cat == Lcd::CatOp::MEM_SAVE);
        center(ui.memBtnPublic(3), rx, ry);
        ui.touch(true, rx, ry, 10620, s); ui.touch(false, 0, 0, 10630, s);
        center(ui.memRowPublic(0), rx, ry);
        m = ui.touch(true, rx, ry, 10640, s); ui.touch(false, 0, 0, 10650, s);
        CHECK(m.cat == Lcd::CatOp::MEM_DEL && m.value == 0);
        if (s.canBw) {
            center(ui.memBtnPublic(8), rx, ry);
            m = ui.touch(true, rx, ry, 10660, s); ui.touch(false, 0, 0, 10670, s);
            CHECK(m.cat == Lcd::CatOp::BW && m.value == 15000);
        }
        ui.touch(true, L.infoX, L.infoY, 10680, s); ui.touch(false, 0, 0, 10690, s);   // × al menú
        CHECK(ui.page == Lcd::Ui::MENU);
        // ---- antena
        center(ui.menuRectPublic(5, 6), mx, my);
        ui.touch(true, mx, my, 10700, s); ui.touch(false, 0, 0, 10710, s);
        CHECK(ui.page == Lcd::Ui::ANT);
        s.sweepPts.clear();
        for (int a = 0; a < 360; a += 10) { const double d = std::fabs(std::remainder(a - 120.0, 360.0)); s.sweepPts.push_back({ (double)a, 12 - 0.004 * d * d + (a == 300 ? 6 : 0) }); }
        s.sweepDone = true; s.sweepBest = 120.4; s.sweepBestDb = 12.1; s.az = 118;
        s.ibpMode = 1; s.ibpText = "4U1UN New York · 20m · 296° · 5770 km · 7 s";
        ui.draw(fb, s);
        writePpm(fb, p + "cat_ant.ppm");
        for (int i = 0; i < 5; i++) { const Lcd::Rect r = ui.antBtnPublic(i); CHECK(r.x >= 0 && r.x + r.w <= W && r.y + r.h <= H && r.y > L.hdrH); }
        int ax, ay; center(ui.antBtnPublic(0), ax, ay);
        Lcd::UiCmd an = ui.touch(true, ax, ay, 10720, s); ui.touch(false, 0, 0, 10730, s);
        CHECK(an.cmd == Lcd::Cmd::SWEEP && an.value == 1);
        center(ui.antBtnPublic(3), ax, ay);
        an = ui.touch(true, ax, ay, 10740, s); ui.touch(false, 0, 0, 10750, s);
        CHECK(an.cmd == Lcd::Cmd::IBP && an.value == 2);
        center(ui.antBtnPublic(2), ax, ay);
        an = ui.touch(true, ax, ay, 10760, s); ui.touch(false, 0, 0, 10770, s);
        CHECK(an.cmd == Lcd::Cmd::IBP && an.value == 0);
        center(ui.antBtnPublic(4), ax, ay);
        an = ui.touch(true, ax, ay, 10780, s); ui.touch(false, 0, 0, 10790, s);
        CHECK(an.cmd == Lcd::Cmd::GOTO && std::fabs(an.az - 120.4) < 1e-9);
        s.sweepRun = true; s.sweepPeak = false; s.sweepI = 12; s.sweepN = 72; s.sweepAz = 60;
        ui.draw(fb, s);
        writePpm(fb, p + "cat_ant_run.ppm");
        center(ui.antBtnPublic(0), ax, ay);
        an = ui.touch(true, ax, ay, 10800, s); ui.touch(false, 0, 0, 10810, s);
        CHECK(an.cmd == Lcd::Cmd::SWEEP && an.value == 0);
        s.sweepRun = false; s.sweepDone = false; s.sweepPts.clear(); s.sweepBest = NAN; s.ibpMode = 0;
        ui.touch(true, L.infoX, L.infoY, 10820, s); ui.touch(false, 0, 0, 10830, s);
        ui.touch(true, L.infoX, L.infoY, 10840, s); ui.touch(false, 0, 0, 10850, s);
        CHECK(ui.page == Lcd::Ui::MAIN);
        s.mems.clear();
    }
    s.catOn = false;

    // ---- todo dentro de la pantalla
    for (int i = 0; i < 6; i++) CHECK(L.btn[i].x >= 0 && L.btn[i].x + L.btn[i].w <= W && L.btn[i].y + L.btn[i].h <= H);
    CHECK(L.cy + L.r + 3 <= (L.land ? L.btn[0].y : L.status.y));          // la esfera (radio dibujado r + 2) no pisa lo de abajo
    if (L.land) {   // esfera centrada a lo alto entre la línea de la cabecera y los botones
        CHECK(std::abs(2 * L.cy - (L.hdrH + L.btn[0].y)) <= 2);
        CHECK(L.cy - L.r >= L.hdrH && L.cy + L.r <= L.btn[0].y);
    }
    CHECK(Lcd::Fb::textWidth(FontV, "359.99") + 20 < W / 2);    // AZ / EL en las esquinas de la esfera
}

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "lcd_out";
    run(320, 480, out);
    run(600, 450, out);
    run(1024, 600, out);
    run(800, 480, out);                              // ESP32-S3-Touch-LCD-7 (sin B)
    run(320, 480, out, Lcd::THEME_LIGHT);            // tema claro (lcd.mode 1, o auto de día)
    run(800, 480, out, Lcd::THEME_LIGHT);
    {   // paletas: la de la app de serie; cambio en caliente
        Lcd::Ui u(320, 480);
        CHECK(u.theme == Lcd::THEME_APP && u.BG == Lcd::hex(0x131A22) && u.HDR == Lcd::hex(0x131A22) && u.SEL == Lcd::hex(0xFFB347));
        u.setTheme(Lcd::THEME_LIGHT);
        CHECK(u.BG == Lcd::hex(0xf6f7f9) && u.CARD == Lcd::hex(0xffffff) && u.HDR == Lcd::hex(0x131A22));
        u.setTheme(7);
        CHECK(u.theme == Lcd::THEME_APP && u.ACC == Lcd::hex(0x28B5E1));
        // S-meter como el de la app: S7 = 7 segmentos con su color, los demás al 15 %, lectura en el amarillo de S7
        std::vector<uint16_t> b(300 * 40);
        Lcd::Fb f; f.attach(b.data(), 300, 40); f.fill(u.BG);
        u.sMeter(f, { 0, 0, 300, 40 }, 7);
        auto has = [&](uint32_t c) { const uint16_t v = Lcd::hex(c); for (uint16_t p : b) if (p == v) return true; return false; };
        CHECK(has(Lcd::S_COLORS[0]) && has(Lcd::S_COLORS[6]) && !has(Lcd::S_COLORS[7]) && has(Lcd::mix(0x131A22, Lcd::S_COLORS[7], 0.15))
              && has(Lcd::mix(0x131A22, Lcd::S_COLORS[14], 0.15)) && !has(Lcd::S_COLORS[14]));
        f.fill(u.BG); u.sMeter(f, { 0, 0, 300, 40 }, 15);
        CHECK(has(Lcd::S_COLORS[14]) && has(Lcd::S_COLORS[9]));
        CHECK(Lcd::mix(0x000000, 0xFFFFFF, 0.15) == 0x262626);
    }
    // Texto
    CHECK(Lcd::Fb::textWidth(FontS, "°") > 0);
    CHECK(Lcd::Ui::wrap(FontS, "uno dos tres cuatro", Lcd::Fb::textWidth(FontS, "uno dos")).size() == 3);
    CHECK(Lcd::Ui::fit(FontS, "texto muy largo para el sitio", 60).find("…") != std::string::npos);
    CHECK(Lcd::Ui::fit(FontS, "corto", 200) == "corto");
    printf("%d comprobaciones de la pantalla, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
