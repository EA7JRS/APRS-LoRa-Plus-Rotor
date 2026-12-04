# Descodificadores de balizas: programas de terceros

`build.sh` compila tres programas aparte, que el demonio ejecuta sobre cada ranura grabada (WAV de 12 kHz). Son los
mismos que usa la app APRS LoRa+ para Android (`native/ft8`, `native/wspr`, `native/fst4w` de su repositorio).

- **ft8dec** (FT8 / FT4): ft8_lib (https://github.com/kgoba/ft8_lib, commit 9fec6ca), Copyright (c) 2018 Kārlis Goba,
  licencia MIT; su `demo/decode_ft8.c` es el programa. Incluye KISS FFT (BSD-3-Clause).
- **wsprdec** (WSPR): wsprd tal como está en https://github.com/Guenael/rtlsdr-wsprd (commit 1ca9b83): Copyright 2001-2015
  Joe Taylor K1JT, 2014-2015 Steven Franke K9AN, 2016 Guenael Jouchet VA2GKA; GPL-3.0. FFT: KISS FFT de ft8_lib, a través
  de `wspr/fftw3.h`. `wspr/wspr_main.c` y `wspr/fftw3.h`: Copyright (C) 2026 Manuel - EA7JRS, GPL-3.0-or-later.
- **fst4wdec** (FST4W): `fst4w/fst4w_dec.c` y `fst4w_common.h` son un porte a C de la parte FST4W de WSJT-X 3.3.0-beta5
  (Joe Taylor K1JT, Steven Franke K9AN y otros; GPL-3.0); `ldpc_240_74.h` son sus tablas. Porte: Copyright (C) 2026
  Manuel - EA7JRS, GPL-3.0-or-later. FFT: KISS FFT de ft8_lib.

ft8_lib y wsprd no están en este repositorio: `build.sh` los baja de GitHub en esos commits.
