#!/usr/bin/env bash
# Copyright (C) 2026 Manuel - EA7JRS. GPL-3.0-or-later.
# Descodificadores de balizas para la caja en Raspberry / Linux: ft8dec (FT8 / FT4), wsprdec (WSPR) y fst4wdec (FST4W).
#   raspberrypi/native/build.sh <carpeta de salida> [test]
# Necesita gcc, git y salida a GitHub (baja ft8_lib y wsprd en commits fijos). Con «test» compila además los
# generadores de señales de prueba (wspr_gen, fst4w_gen, gen_ft8).
set -euo pipefail
OUT="${1:?carpeta de salida}"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="${NATIVE_WORK:-$OUT/.src}"
FT8SHA=9fec6ca39886edbf96f4f5e71edc76da5074e871       # kgoba/ft8_lib, 2025-08-24
WSPRSHA=1ca9b83dd2562ce9ef2453aacdd5bc3aab982c7d      # Guenael/rtlsdr-wsprd, 2026-03-05
CC="${CC:-gcc}"
mkdir -p "$WORK" "$OUT"; WORK="$(cd "$WORK" && pwd)"; OUT="$(cd "$OUT" && pwd)"
fetch() { if [ ! -d "$WORK/$3/.git" ]; then git init -q "$WORK/$3"; git -C "$WORK/$3" fetch -q --depth 1 "https://github.com/$1" "$2"; git -C "$WORK/$3" -c advice.detachedHead=false checkout -q FETCH_HEAD; fi; }
fetch kgoba/ft8_lib "$FT8SHA" ft8_lib
fetch Guenael/rtlsdr-wsprd "$WSPRSHA" wsprd
F="$WORK/ft8_lib"; W="$WORK/wsprd/wsprd"; K="$F/fft"

FT8SRC=("$F"/ft8/*.c "$F"/common/wave.c "$F"/common/monitor.c "$F"/common/audio.c "$F"/fft/*.c)
"$CC" -O3 -DHAVE_STPCPY -I"$F" -w "${FT8SRC[@]}" "$F"/demo/decode_ft8.c -lm -o "$OUT/ft8dec"

WSRC=("$W"/wsprd.c "$W"/wsprd_utils.c "$W"/wsprsim_utils.c "$W"/fano.c "$W"/tab.c "$W"/nhash.c "$K"/kiss_fft.c)
"$CC" -O2 -w -I"$HERE/wspr" -I"$W" -I"$K" "${WSRC[@]}" "$HERE/wspr/wspr_main.c" -lm -o "$OUT/wsprdec"

"$CC" -O2 -Wall -Wno-unused-function -I"$HERE/fst4w" -I"$K" "$HERE/fst4w/fst4w_dec.c" "$K/kiss_fft.c" "$K/kiss_fftr.c" -lm -o "$OUT/fst4wdec"

if [ "${2:-}" = test ]; then
  "$CC" -O2 -w -I"$HERE/wspr" -I"$W" -I"$K" "${WSRC[@]}" "$HERE/test/wspr_gen.c" -lm -o "$OUT/wspr_gen"
  "$CC" -O2 -Wall -Wno-unused-function -I"$HERE/fst4w" "$HERE/test/fst4w_gen.c" -lm -o "$OUT/fst4w_gen"
  "$CC" -O2 -DHAVE_STPCPY -I"$F" -w "${FT8SRC[@]}" "$F"/demo/gen_ft8.c -lm -o "$OUT/gen_ft8"
fi
strip "$OUT/ft8dec" "$OUT/wsprdec" "$OUT/fst4wdec" 2>/dev/null || true
ls -la "$OUT"/ft8dec "$OUT"/wsprdec "$OUT"/fst4wdec
