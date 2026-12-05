# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Manuel - EA7JRS
"""Bluetooth: los objetos D-Bus conservan el nombre de su interfaz (BlueZ los busca por él)."""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from aprs_lora_plus_rotor import bluez as B  # noqa: E402


@unittest.skipUnless(B.HAVE_DBUS, "sin python3-dbus-next")
class TestBluez(unittest.TestCase):
    def test_interface_names(self):
        adv = B.Advertisement("APRS-Rotor")
        self.assertEqual(adv.name, "org.bluez.LEAdvertisement1")       # el nombre del equipo no pisa el de la interfaz
        self.assertEqual(adv.local_name, "APRS-Rotor")
        self.assertEqual(B.Agent().name, "org.bluez.Agent1")
        self.assertEqual(B.GattService().name, "org.bluez.GattService1")
        self.assertEqual(B.GattChar(B.EVT_UUID, ["notify"]).name, "org.bluez.GattCharacteristic1")
        self.assertEqual(B.SppProfile(lambda *a: None).name, "org.bluez.Profile1")

    def test_advertisement_properties_can_be_read(self):
        """Lo que hace BlueZ al registrar el anuncio: pedir todas las propiedades de la interfaz por su nombre."""
        adv = B.Advertisement("APRS-Rotor")
        props = {p.name: p.prop_getter(adv) for p in B.ServiceInterface._get_properties(adv)}
        self.assertEqual(props["Type"], "peripheral")
        self.assertEqual(props["LocalName"], "APRS-Rotor")
        self.assertEqual(props["ServiceUUIDs"], [B.SVC_UUID])


if __name__ == "__main__":
    unittest.main()
