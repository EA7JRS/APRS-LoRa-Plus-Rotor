#!/usr/bin/env python3
# APRS LoRa+ Rotor - Copyright (C) 2026 Manuel - EA7JRS - GPL-3.0-or-later
# Uso: python3 ft891_falso.py <enlace al puerto> <registro>   y   rigctld -m 1036 -r <enlace> -s 9600 -t 4577
# FT-891 de pega en un pseudo-terminal, para probar contra el rigctld de Hamlib sin emisora. Nunca emite nada.
# Contesta lo básico del «CAT Operation Reference Book»; a lo que no conoce, «?;». Apunta todo lo que recibe.
import os, pty, sys, tty, time
m, s = pty.openpty(); tty.setraw(s)
link = sys.argv[1]
try: os.unlink(link)
except OSError: pass
os.symlink(os.ttyname(s), link)
st = {"FA": "014200000", "FB": "007100000", "MD0": "2", "DA": "08100808", "PS": "1", "SH0": "16", "NA0": "0", "CO00": "0000", "CO01": "1500",
      "TX": "0", "ST": "0", "VS": "0", "AG0": "100", "RG0": "255", "SQ0": "000", "PC": "100", "SM0": "120", "KS": "020", "RM1": "120", "RM6": "010",
      "MC": "001", "AI": "0", "FT": "0", "VX": "0", "LK": "0", "NB0": "0", "NR0": "0", "BC0": "0", "PA0": "0", "RA0": "0", "GT0": "2", "IS0": "+0000",
      "CN00": "000", "CT0": "0", "OS0": "0", "MG": "050", "PL": "050", "PR0": "0", "BP00": "000", "BI": "0", "KP": "10", "SD": "0200", "VG": "050",
      "VD": "0500", "ML0": "0", "ML1": "050", "NL0": "005", "RL0": "05", "AC": "000", "CF0": "00", "FS": "0", "BY": "00", "KR": "0", "MS": "2", "TS": "0"}
log = open(sys.argv[2], "w")
buf = b""
while True:
    d = os.read(m, 256)
    buf += d
    while b";" in buf:
        c, buf = buf.split(b";", 1)
        c = c.decode(errors="replace").strip()
        log.write(c + ";\n"); log.flush()
        if c == "ID": os.write(m, b"ID0650;"); continue
        if c == "IF": os.write(m, ("IF001" + st["FA"] + "+000000" + st["MD0"] + "0000000;").encode()); continue
        hit = None
        for k in sorted(st, key=len, reverse=True):
            if c.startswith(k): hit = k; break
        if hit is None:
            if c[:2] in ("KY", "PB", "SV", "AB", "BA", "MA", "AM", "BU", "BD", "SC", "KM", "MW", "QI", "QR", "UP", "DN", "ZI", "VM", "RC", "CH", "BS", "EX"): continue   # órdenes sin respuesta
            os.write(m, b"?;"); continue
        if c == hit: os.write(m, (hit + st[hit] + ";").encode())     # lectura
        else: st[hit] = c[len(hit):]                                   # escritura
