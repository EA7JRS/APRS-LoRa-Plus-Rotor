# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
# This file is part of APRS LoRa+ Rotor.
"""Configuracion del demonio: /etc/aprs-lora-plus-rotor/config.json (se edita entera desde la WebUI o la app)."""

from __future__ import annotations

import copy
import json
import logging
import os

from .aprs import b32key
from . import geo, stepper, sysd

from . import __version__ as VERSION

log = logging.getLogger("config")
MASK = "********"
DEFAULT_PATH = "/etc/aprs-lora-plus-rotor/config.json"

DEFAULTS: dict = {
    "name": "APRS-Rotor",
    "pin": "123456",
    # rotctld de Hamlib: modelo (rotctl -l), puerto del controlador y velocidad. 603 = Yaesu GS-232B, 202 = EasyComm II,
    # 901 = SPID Rot2Prog, 1 = Dummy (pruebas sin rotor). minAz... = null: los que diga Hamlib
    "hamlib": {"model": 1, "device": "/dev/ttyUSB0", "speed": 9600, "conf": "", "port": 4535, "rotctld": "",
               "pollMs": 500, "minAz": None, "maxAz": None, "minEl": None, "maxEl": None, "hasEl": None},
    "park": {"az": 0.0, "el": 0.0},
    "net": {"rotctld": True, "rotctldPort": 4533, "apiPort": 4534, "web": True, "webPort": 8080,
            "webUser": "admin", "webPass": ""},
    # Bluetooth: BLE con el protocolo JSON (app) y/o SPP (Bluetooth clasico) con un protocolo de Hamlib para el tracker
    "bt": {"ble": True, "spp": False, "sppProto": 1, "adapter": "hci0"},
    # Puertos serie donde la Raspberry hace de controlador (p. ej. /dev/ttyGS0 de la Zero 2 W como USB gadget)
    "serialPorts": [],
    # APRS por un TNC KISS: "tcp:IP:8001" (tracker / iGate APRS LoRa+, Direwolf) o "serial:/dev/ttyACM0:115200"
    "aprs": {"enabled": False, "kiss": "tcp:127.0.0.1:8001", "call": "N0CALL-12", "tocall": "APZLRR", "path": "",
             "allow": "", "totp": "", "reply": True, "beaconMin": 0, "lat": 0.0, "lon": 0.0, "comment": "APRS LoRa+ Rotor"},
    # CAT de la emisora o del receptor: "none", "hamlib" (rigctld de Hamlib en 127.0.0.1:internalPort; model = rigctl -l,
    # p. ej. 3081 IC-9700, 1035 FT-991, 2014 TS-2000), "rigctl" (rigctld de la red: SDR++, gqrx) o "sdrconnect" (SDRplay)
    "cat": {"type": "none", "name": "", "model": 1, "device": "/dev/ttyUSB1", "speed": 19200, "civ": "", "conf": "",
            "internalPort": 4536, "rigctld": "", "host": "127.0.0.1", "port": 0, "pollMs": 300, "ptt": False,
            "pttMaxS": 180, "trackStep": 50, "server": True, "serverPort": 4532,
            "start": True,          # sdrconnect: arrancar el receptor si SDRconnect lo tiene parado (SDRconnect_headless)
            "antenna": "", "profile": "",   # sdrconnect: toma de antena y perfil de equipo (Bias-T...) que se ponen al arrancar
            "bands": {}, "mem": []},   # bands: última frecuencia y modo de cada banda; mem: memorias (rigtools.py)
}

DEFAULTS["wind"] = {"on": False, "park": 15.0, "resume": 10.0, "hold": 15}   # proteccion por viento (wind.py)
# Red local (lan.py): servidor TCP kind 0 ninguno, 1 NMEA 0183, 2 gpsd, 3 Signal K (host vacio = puerta de enlace); udp = NMEA por
# UDP (0 = no); OpenWeatherMap; wind / pos: usar su viento y su posicion; heading: acimut verdadero con el rumbo (heading.py)
DEFAULTS["lan"] = {"kind": 0, "host": "", "port": 10110, "udp": 0, "owmKey": "", "wind": True, "pos": True,
                   "heading": False, "headStep": 3.0, "magVar": 0.0, "magAuto": True}
DEFAULTS["sky"] = {"step": 0.01, "minEl": 0.0, "refraction": True}  # seguir el sol o la luna (orden "track"); reapunta al moverse "step" grados (az/el)
# Enlace punto a punto (P2P): apuntar a otra estacion (orden "track" p2p). src: fixed (loc/coords), net (app), aprs (baliza
# del indicativo "call"). La posicion propia sale del GPS / lan / fija; la del otro extremo, de src. curv = curvatura terrestre.
DEFAULTS["p2p"] = {"src": "fixed", "lat": 0.0, "lon": 0.0, "alt": 0.0, "loc": "", "call": "", "curv": True}
# Satelites (orden "track" sat): descarga el TLE amateur (Celestrak por defecto), lista los satelites con su proximo paso y
# sigue el elegido con SGP4 (sat.py; el calculo orbital en el subpaquete vendorizado sgp4). name = satelite recordado;
# refreshH = cada cuantas horas refresca el TLE (0 = nunca); horizonH = horizonte de la prediccion de pasos.
DEFAULTS["sat"] = {"tleUrl": "https://raw.githubusercontent.com/EA7JRS/APRS-LoRa-Plus/satdata/sats_all.txt",
                   "name": "", "refreshH": 12.0, "horizonH": 8.0,
                   "amsat": True, "amsatUrl": "https://status.amsat.org/api/v1/summary.php"}
# Compensacion de actitud (coche / barco, o giro del mastil por viento): escora / cabeceo / giro medidos por una IMU y un
# giroscopo (orden "att" r/p/y). Transforma el az/el del objetivo al marco inclinado del rotor (attitude.py). step = umbral
# de reapuntado (grados), staleS = segundos tras los que el dato se da por viejo; los signos calibran los ejes de la IMU.
# level: nivela la escora (balanceo) con el 3.er eje (inclinacion / cross-level) si la antena lo tiene (stepper.x);
# el eje X se lleva la escora hasta su tope y el az/el afina el resto. xSign calibra el sentido del eje.
# Giroscopios junto a la antena (gyro.py): base (mastil) y cabeza (en la antena). src 1 = NMEA 2000 por SocketCAN ("can",
# p. ej. can0 a 250 kbit/s), 2 = RS485 Modbus (IMU WitMotion por "dev"). base / head = direccion de cada sensor (origen NMEA
# 2000 o Modbus; -1 = no lo hay). La base con el compas da un rumbo rapido para apuntar adelantado (leadMs, step); la cabeza
# sujeta la antena contra el viento (hold, tol, maxCorr) y da el fallo SLIP (slip). La orden "gyro" zero pone headOff / elOff.
# Globos (HAB) por sus balizas APRS (hab.py): call fijo (vacio = el primero que se detecte); auto = al oir uno (simbolo /O,
# SSID -11 o por encima de autoAlt m sin ser avion) el rotor lo sigue si esta libre (sin otro seguimiento ni ordenes de los
# clientes en holdS s); predictS = segundos que estima tras la ultima baliza; maxAgeS = con la ultima mas vieja, espera.
DEFAULTS["hab"] = {"call": "", "auto": True, "autoAlt": 6000, "holdS": 300, "predictS": 120, "maxAgeS": 1800}
# Receptores de trafico (traffic.py) para las listas APRS / AIS / ADS-B: AIS por TCP (host:port, p. ej. AIS-catcher -S) o UDP
# (udp: AIS-catcher -u, AIS dispatcher de AISHub); ADS-B SBS / BaseStation de fr24feed, dump1090, readsb (30003);
# aprs.fi: clave de su API (busca la ultima posicion por indicativo).
DEFAULTS["ais"] = {"host": "", "port": 5012, "udp": 0}
DEFAULTS["adsb"] = {"host": "", "port": 30003}
DEFAULTS["aprsfi"] = {"key": ""}
DEFAULTS["gyro"] = {"on": False, "src": 1, "base": -1, "head": -1, "baseSign": 1, "headSign": 1,
                    "baseOff": 0.0, "headOff": 0.0, "elOff": 0.0, "tau": 20.0, "leadMs": 300, "step": 0.5,
                    "hold": True, "tol": 1.0, "maxCorr": 15.0, "slip": 10.0, "can": "can0", "dev": "/dev/ttyUSB0", "baud": 9600}
DEFAULTS["att"] = {"on": False, "step": 0.5, "staleS": 5.0, "rollSign": 1, "pitchSign": 1, "yawSign": 1,
                   "rollZero": 0.0, "pitchZero": 0.0, "yawZero": 0.0, "level": False, "xSign": 1}
# Que mueve el rotor: "hamlib" (rotctld de Hamlib con un controlador) o "stepper" (motores paso a paso en la propia Pi con
# el Waveshare Stepper Motor HAT, stepper.py; docs/RASPBERRY_HATS.md)
# Calibracion apuntando a un satelite geoestacionario Inmarsat (orden "inmarsat"): con la posicion GPS calcula az/el al
# satelite en la longitud "lon" (E+, O-); se afina a mano al maximo de la baliza y se fija el cero. 25 = I-4 F2 (EMEA).
DEFAULTS["inmarsat"] = {"lon": 25.0, "name": "Inmarsat I-4 F2 (25°E)"}
# Modelo de apuntado multipunto (pointing.py): corrige el desalineado mecanico con referencias de posicion conocida (Sol,
# Luna, Inmarsat, estrella). points = lista de [az_cielo, el_cielo, az_rotor, el_rotor]; ia/ca/np/ie/tf = coeficientes.
DEFAULTS["pointing"] = {"on": False, "ia": 0.0, "ca": 0.0, "np": 0.0, "ie": 0.0, "tf": 0.0, "points": []}
# Auto-pico con el SDR (peak.py): barre una rejilla y lleva la antena al maximo de potencia que lee una sonda por la red
# (kind 'line' = una linea con el numero; 'rigctl' = 'l STRENGTH' a un rigctld). span = medio lado, step = paso (grados).
DEFAULTS["peak"] = {"host": "", "port": 0, "kind": "line", "query": "", "span": 3.0, "step": 0.5, "dwell": 1.0}
# Barrido por deriva para radioastronomia (drift.py): apunta al meridiano a cada declinacion y espera dwell segundos
# mientras el cielo cruza el haz; registra el apuntado en un CSV. La latitud sale del GPS / posicion.
DEFAULTS["drift"] = {"decStart": 0.0, "decEnd": 60.0, "decStep": 5.0, "dwell": 300.0,
                     "csv": "/var/lib/aprs-lora-plus-rotor/drift.csv"}
DEFAULTS["driver"] = "hamlib"
DEFAULTS["stepper"] = copy.deepcopy(stepper.DEFAULTS)
# GPS propio (Uputronics GPS/RTC HAT con gpsd): su posicion manda sobre lan.pos y aprs.lat / aprs.lon (gnss.py)
# hold: congela la posicion con el equipo parado para que el baile del fix no mueva el apuntado (como el filtro de
# velocidad del tracker APRS LoRa+, gps_extras.cpp). Histeresis con dos umbrales y 3 lecturas seguidas: pasa a "en marcha"
# por encima de holdStart y vuelve a "parado" por debajo de holdStop (m/s de gpsd). holdM = salto en m que tambien lo da por
# movido cuando no hay velocidad fiable. Al moverse de verdad (coche / barco) sigue el fix en vivo.
# ublox: ademas, si el receptor es un u-blox le manda el static hold del receptor (como el tracker, gps_utils.cpp). "m8"
# (u-blox 8, el del Uputronics HAT) va por UBX-CFG-NAV5 (interfaz antigua por mensajes); "m10" (MAX-M10S) y "x20" (ZED-X20P
# de alta precision) van por UBX-CFG-VALSET (base de datos de configuracion, claves CFG-MOT); "" = no tocar el receptor.
# staticHoldCms = umbral de velocidad en cm/s (0,01 m/s), staticHoldDistM = distancia en m; 0 = deja los valores del
# firmware del receptor. Se envia por el socket de control de gpsd (ctrlSock; vacio = no tocar el receptor). dev = puerto.
# Actualizacion desde GitHub (Raspberry Pi / Linux), como la WebUI del iGate: notify = mirar cada 6 h y avisar en la
# WebUI si hay version nueva; auto = instalarla sola dentro de la franja horaria [from, to) en hora local (0-23;
# puede cruzar la medianoche; from = to es «sin franja» y no instala). Solo instala con el reloj en hora y el rotor quieto.
DEFAULTS["update"] = {"notify": True, "auto": False, "from": 3, "to": 5}

DEFAULTS["gps"] = {"on": False, "host": "127.0.0.1", "port": 2947,
                   "hold": True, "holdStart": 0.97, "holdStop": 0.5, "holdM": 15.0,
                   "ublox": "", "staticHoldCms": 20, "staticHoldDistM": 2,
                   "ctrlSock": "/run/gpsd.sock", "dev": "/dev/serial0"}

SECRETS = [("pin",), ("net", "webPass"), ("aprs", "totp"), ("lan", "owmKey"), ("aprsfi", "key")]


def _merge(base: dict, new: dict) -> dict:
    out = copy.deepcopy(base)
    for k, v in new.items():
        if k in out and isinstance(out[k], dict) and isinstance(v, dict):
            out[k] = _merge(out[k], v)
        else:
            out[k] = v
    return out


def validate(c: dict) -> str:
    """Texto del error o '' si vale."""
    try:
        if not 1 <= len(c["name"]) <= 24:
            return "name 1-24"
        if c["pin"] and not 4 <= len(c["pin"]) <= 16:
            return "pin 4-16"
        h = c["hamlib"]
        int(h["model"]); int(h["speed"]); int(h["port"])
        for p in ("rotctldPort", "apiPort", "webPort"):
            if not 1 <= int(c["net"][p]) <= 65535:
                return "net." + p
        if int(c["bt"]["sppProto"]) not in range(5):
            return "bt.sppProto 0-4"
        for sp in c["serialPorts"]:
            if not sp.get("device") or int(sp.get("proto", 1)) not in range(5):
                return "serialPorts"
        k = c["cat"]
        if k["type"] not in ("none", "hamlib", "rigctl", "sdrconnect"):
            return "cat.type none | hamlib | rigctl | sdrconnect"
        int(k["model"]); int(k["speed"])
        for p in ("internalPort", "serverPort"):
            if not 1 <= int(k[p]) <= 65535:
                return "cat." + p
        if not 0 <= int(k["port"]) <= 65535:
            return "cat.port"
        if k["type"] in ("rigctl", "sdrconnect") and not k["host"]:
            return "cat.host"
        if not 1 <= int(k["pttMaxS"]) <= 3600:
            return "cat.pttMaxS 1-3600"
        ports = [int(c["net"]["rotctldPort"]), int(c["net"]["apiPort"]), int(c["net"]["webPort"]), int(c["hamlib"]["port"])]
        if k["type"] != "none" and k["server"] and int(k["serverPort"]) in ports:
            return "cat.serverPort"
        if k["type"] == "hamlib" and int(k["internalPort"]) in ports + [int(k["serverPort"])]:
            return "cat.internalPort"
        w = c["wind"]
        if not (3 <= float(w["park"]) <= 60 and 0 < float(w["resume"]) <= float(w["park"]) and 0 <= int(w["hold"]) <= 720):
            return "wind: park 3-60 m/s, 0 < resume <= park, hold 0-720 min"
        ln = c["lan"]
        if int(ln["kind"]) not in range(4) or not 1 <= int(ln["port"]) <= 65535 or not 0 <= int(ln["udp"]) <= 65535:
            return "lan.kind 0-3 / port / udp"
        if int(ln["udp"]) and int(ln["udp"]) in ports:
            return "lan.udp"
        if not 0.5 <= float(ln["headStep"]) <= 45 or not -90 <= float(ln["magVar"]) <= 90:
            return "lan.headStep 0.5-45 / lan.magVar -90..90"
        if not -180.0 <= float(c["inmarsat"]["lon"]) <= 180.0:
            return "inmarsat.lon -180..180"
        pm = c["pointing"]
        for kk in ("ia", "ca", "np", "ie", "tf"):
            float(pm[kk])
        if not isinstance(pm["points"], list) or any(not (isinstance(q, list) and len(q) == 4) for q in pm["points"]):
            return "pointing.points: lista de [az,el,az,el]"
        pk = c["peak"]
        if not (0 <= int(pk["port"]) <= 65535 and 0.1 <= float(pk["span"]) <= 45 and 0.05 <= float(pk["step"]) <= float(pk["span"])):
            return "peak: port, span 0.1-45, step 0.05-span"
        dr = c["drift"]
        if not (-90 <= float(dr["decStart"]) <= 90 and -90 <= float(dr["decEnd"]) <= 90 and float(dr["decStep"]) > 0 and float(dr["dwell"]) > 0):
            return "drift: decStart/decEnd -90..90, decStep > 0, dwell > 0"
        if c["driver"] not in ("hamlib", "stepper"):
            return "driver hamlib | stepper"
        if c["driver"] == "stepper":
            e = stepper.validate(c["stepper"], bool(c["gps"]["on"]))
            if e:
                return e
        if not 1 <= int(c["gps"]["port"]) <= 65535 or not c["gps"]["host"]:
            return "gps.host / gps.port"
        if not 0 <= float(c["gps"]["holdM"]) <= 1000 or not 0 <= float(c["gps"]["holdStop"]) <= float(c["gps"]["holdStart"]) <= 100:
            return "gps.holdStart / gps.holdStop / gps.holdM"
        if not 0 <= int(c["gps"]["staticHoldCms"]) <= 10000 or not 0 <= int(c["gps"]["staticHoldDistM"]) <= 65535:
            return "gps.staticHoldCms / gps.staticHoldDistM"
        if str(c["gps"]["ublox"]).lower() not in ("", "m8", "m10", "x20"):
            return "gps.ublox ( | m8 | m10 | x20)"
        sk = c["sky"]
        if not 0.01 <= float(sk["step"]) <= 20 or not -5 <= float(sk["minEl"]) <= 60:
            return "sky.step 0.01-20 / sky.minEl -5..60"
        pp = c["p2p"]
        if pp["src"] not in ("fixed", "net", "aprs"):
            return "p2p.src fixed / net / aprs"
        if pp["loc"] and geo.locator_to_latlon(pp["loc"]) is None:
            return "p2p.loc (locator Maidenhead)"
        if not (-90 <= float(pp["lat"]) <= 90 and -180 <= float(pp["lon"]) <= 180):
            return "p2p.lat / p2p.lon"
        st = c["sat"]
        if not (st["tleUrl"].startswith("http://") or st["tleUrl"].startswith("https://")):
            return "sat.tleUrl http(s)://"
        if float(st["refreshH"]) < 0 or not 0.5 <= float(st["horizonH"]) <= 72:
            return "sat.refreshH >= 0 / sat.horizonH 0.5-72"
        if st["amsat"] and not (st["amsatUrl"].startswith("http://") or st["amsatUrl"].startswith("https://")):
            return "sat.amsatUrl http(s)://"
        hb = c["hab"]
        if len(str(hb["call"])) > 9 or not 0 <= float(hb["autoAlt"]) <= 50000 or not 0 <= float(hb["holdS"]) <= 86400 \
                or not 0 <= float(hb["predictS"]) <= 900 or not 60 <= float(hb["maxAgeS"]) <= 86400:
            return "hab.call (hasta 9) / autoAlt 0-50000 / holdS 0-86400 / predictS 0-900 / maxAgeS 60-86400"
        ai, ad = c["ais"], c["adsb"]
        if len(str(ai["host"])) > 63 or len(str(ad["host"])) > 63 or len(str(c["aprsfi"]["key"])) > 63:
            return "ais.host / adsb.host / aprsfi.key (63)"
        if not 1 <= int(ai["port"]) <= 65535 or not 1 <= int(ad["port"]) <= 65535 or not 0 <= int(ai["udp"]) <= 65535:
            return "ais.port / ais.udp / adsb.port 1-65535"
        if int(ai["udp"]) > 0 and int(ai["udp"]) == int(c["lan"]["udp"]):
            return "ais.udp: el mismo que lan.udp"
        g = c["gyro"]
        if g["on"]:
            if int(g["src"]) not in (1, 2):
                return "gyro.src 1 (NMEA 2000) / 2 (RS485)"
            amax = 253 if int(g["src"]) == 1 else 247
            b, hd = int(g["base"]), int(g["head"])
            if not (-1 <= b <= amax and -1 <= hd <= amax) or (b < 0 and hd < 0) or (b >= 0 and b == hd):
                return "gyro.base / gyro.head: direcciones distintas (-1 = no hay)"
            if int(g["baseSign"]) not in (-1, 1) or int(g["headSign"]) not in (-1, 1):
                return "gyro.baseSign / headSign 1 o -1"
            if not (1 <= float(g["tau"]) <= 600 and 0 <= int(g["leadMs"]) <= 3000 and 0.1 <= float(g["step"]) <= 10):
                return "gyro.tau 1-600 / leadMs 0-3000 / step 0.1-10"
            if not (0.2 <= float(g["tol"]) <= 10 and 0 <= float(g["maxCorr"]) <= 90 and 1 <= float(g["slip"]) <= 90):
                return "gyro.tol 0.2-10 / maxCorr 0-90 / slip 1-90"
        at = c["att"]
        if not 0.05 <= float(at["step"]) <= 30 or float(at["staleS"]) <= 0:
            return "att.step 0.05-30 / att.staleS > 0"
        if not all(int(at[k]) in (-1, 1) for k in ("rollSign", "pitchSign", "yawSign", "xSign")):
            return "att.rollSign / pitchSign / yawSign / xSign = -1 o 1"
        a = c["aprs"]
        if not 1 <= len(a["call"]) <= 9:
            return "aprs.call"
        if not (a["kiss"].startswith("tcp:") or a["kiss"].startswith("serial:")):
            return "aprs.kiss tcp:host:port | serial:/dev/x:baud"
        if a["totp"]:
            if len(b32key(a["totp"])) < 10:
                return "aprs.totp"
    except Exception as e:  # noqa: BLE001
        return f"config: {e}"
    return ""


class Config:
    def __init__(self, path: str = DEFAULT_PATH):
        self.path = path
        self.data = copy.deepcopy(DEFAULTS)

    def load(self) -> bool:
        try:
            raw, from_bak = sysd.read_json(self.path)        # roto tras un corte de luz: la copia .bak
        except FileNotFoundError:
            return False
        if from_bak:
            log.warning("%s no se puede leer: uso la copia %s.bak", self.path, self.path)
        d = _merge(DEFAULTS, raw)
        err = validate(d)
        if err:
            raise ValueError(err)
        self.data = d
        return True

    def save(self):
        """Escrita entera y forzada a la tarjeta (fsync), con la version anterior en .bak (lleva el PIN: 0600)."""
        sysd.atomic_write(self.path, json.dumps(self.data, indent=1, ensure_ascii=False), mode=0o600)

    def to_json(self, secrets: bool = True) -> str:
        d = copy.deepcopy(self.data)
        d["ver"] = VERSION
        if not secrets:
            for p in SECRETS:
                o = d
                for k in p[:-1]:
                    o = o[k]
                if o.get(p[-1]):
                    o[p[-1]] = MASK
        return json.dumps(d, separators=(",", ":"), ensure_ascii=False)

    def apply_json(self, text: str) -> str:
        """Configuracion nueva (entera o parcial). Devuelve el error o ''. Los secretos "********" no cambian."""
        try:
            new = json.loads(text)
            if not isinstance(new, dict):
                return "bad json"
        except ValueError:
            return "bad json"
        new.pop("ver", None)
        for p in SECRETS:
            o = new
            for k in p[:-1]:
                o = o.get(k, {}) if isinstance(o, dict) else {}
            if isinstance(o, dict) and o.get(p[-1]) == MASK:
                o.pop(p[-1])
        d = _merge(self.data, new)
        d["aprs"]["call"] = str(d["aprs"]["call"]).upper()
        err = validate(d)
        if err:
            return err
        self.data = d
        self.save()
        return ""
