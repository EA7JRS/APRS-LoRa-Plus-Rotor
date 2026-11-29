/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// Barrido de señal con el rotor y el S-meter de la emisora (CAT): recorre el acimut de «from» a «to» con un paso, en cada
// punto espera a llegar y a que se asiente, mide el nivel (dB sobre S9) un rato y guarda la media; al final, el máximo
// (afinado con una parábola entre los vecinos). Diagrama polar de la antena o de dónde viene una señal (baliza, repetidor,
// ruido). El auto-pico es el mismo barrido alrededor del apuntado actual (±span) que termina apuntando al máximo.
// Sin Arduino: lo prueba test_host.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace RC {

    class SignalSweep {
    public:
        struct Pt { double az; double db; };          // db NaN: sin lectura (no llegó o sin S-meter)
        double   tolDeg = 1.5;                        // llegado: a menos de esto y parado
        uint32_t settleMs = 800, sampleMs = 1500, timeoutMs = 60000;
        enum Act { NONE, AIM, DONE };

        // false con parámetros que no valen (err dice cuál). peak: terminar apuntando al máximo
        bool start(double from, double to, double step, double el, bool peak, uint32_t now, std::string& err) {
            if (!(step >= 0.5 && step <= 45)) { err = "step 0.5-45"; return false; }
            if (!(to > from) || to - from > 450) { err = "from < to (max 450)"; return false; }
            const int n = (int)floor((to - from) / step + 1e-9) + 1;
            if (n < 3 || n > 400) { err = "3-400 points"; return false; }
            pts_.clear();
            for (int i = 0; i < n; i++) pts_.push_back({ from + i * step, NAN });
            step_ = step; el_ = el; peak_ = peak; i_ = 0; ph_ = GO; t0_ = now; running_ = true; done_ = false;
            sum_ = 0; cnt_ = 0; bestAz_ = NAN; bestDb_ = NAN;
            return true;
        }
        void stop() { running_ = false; }

        // Una vuelta: posición del rotor, si se mueve y el nivel actual (NaN sin dato). AIM: mandar el rotor a (az, el)
        Act tick(uint32_t now, double curAz, bool moving, double levelDb, double& az, double& el) {
            if (!running_) return NONE;
            el = el_;
            switch (ph_) {
                case GO:
                    az = norm(pts_[i_].az); ph_ = WAIT; t0_ = now;
                    return AIM;
                case WAIT:
                    if (!moving && angDiff(curAz, pts_[i_].az) <= tolDeg) { ph_ = SETTLE; t0_ = now; }
                    else if (now - t0_ > timeoutMs) next(now);          // no llega: sin lectura en ese punto
                    return NONE;
                case SETTLE:
                    if (now - t0_ >= settleMs) { ph_ = SAMPLE; t0_ = now; sum_ = 0; cnt_ = 0; }
                    return NONE;
                case SAMPLE:
                    if (!std::isnan(levelDb)) { sum_ += levelDb; cnt_++; }
                    if (now - t0_ >= sampleMs) { if (cnt_) pts_[i_].db = sum_ / cnt_; next(now); }
                    return NONE;
                case FINAL:
                    running_ = false; done_ = true;
                    findBest();
                    if (peak_ && !std::isnan(bestAz_)) { az = norm(bestAz_); return AIM; }
                    return DONE;
            }
            return NONE;
        }

        bool   running() const { return running_; }
        bool   done() const { return done_; }
        bool   peak() const { return peak_; }
        int    index() const { return i_; }
        int    count() const { return (int)pts_.size(); }
        double target() const { return running_ && i_ < (int)pts_.size() ? pts_[i_].az : NAN; }
        double bestAz() const { return bestAz_; }
        double bestDb() const { return bestDb_; }
        const std::vector<Pt>& points() const { return pts_; }

        // CSV: az,db (vacío sin lectura)
        std::string csv(const std::string& stamp) const {
            std::string s = "utc,az,db\n";
            char t[64];
            for (const Pt& p : pts_) {
                if (std::isnan(p.db)) snprintf(t, sizeof t, "%s,%.1f,\n", stamp.c_str(), p.az);
                else snprintf(t, sizeof t, "%s,%.1f,%.1f\n", stamp.c_str(), p.az, p.db);
                s += t;
            }
            return s;
        }

        // Máximo afinado con la parábola por el punto mayor y sus vecinos (si los dos tienen lectura)
        void findBest() {
            int k = -1;
            for (int i = 0; i < (int)pts_.size(); i++) if (!std::isnan(pts_[i].db) && (k < 0 || pts_[i].db > pts_[k].db)) k = i;
            if (k < 0) { bestAz_ = bestDb_ = NAN; return; }
            bestAz_ = pts_[k].az; bestDb_ = pts_[k].db;
            if (k > 0 && k + 1 < (int)pts_.size() && !std::isnan(pts_[k - 1].db) && !std::isnan(pts_[k + 1].db)) {
                const double a = pts_[k - 1].db, b = pts_[k].db, c = pts_[k + 1].db, den = a - 2 * b + c;
                if (den < -1e-9) {
                    const double d = 0.5 * (a - c) / den;           // -0,5..0,5 pasos
                    if (fabs(d) <= 0.5) { bestAz_ = pts_[k].az + d * step_; bestDb_ = b - 0.25 * (a - c) * d; }
                }
            }
        }

    private:
        enum Phase { GO, WAIT, SETTLE, SAMPLE, FINAL };
        std::vector<Pt> pts_;
        double   step_ = 5, el_ = 0, sum_ = 0, bestAz_ = NAN, bestDb_ = NAN;
        int      i_ = 0, cnt_ = 0;
        Phase    ph_ = GO;
        uint32_t t0_ = 0;
        bool     running_ = false, done_ = false, peak_ = false;

        void next(uint32_t now) {
            i_++;
            t0_ = now;
            ph_ = i_ < (int)pts_.size() ? GO : FINAL;
            if (ph_ == FINAL) i_ = (int)pts_.size() - 1;
        }
        static double norm(double a) { a = fmod(a, 360.0); return a < 0 ? a + 360 : a; }
        static double angDiff(double a, double b) { double d = fmod(fabs(norm(a) - norm(b)), 360.0); return d > 180 ? 360 - d : d; }
    };
}
