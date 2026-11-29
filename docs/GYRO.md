# Giroscopios junto a la antena

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Para seguir con precisión desde un barco o un vehículo en movimiento, y para que la antena no se quede girada cuando el viento la empuja. La placa con pantalla (o la Raspberry Pi) va en la estación, lejos de la antena, así que su IMU no sirve. Hacen falta dos sensores junto a la antena.

> **Sin probar** con sensores, nodos ni rotores reales. Los cálculos están probados en el PC: 819 comprobaciones del núcleo y `tests/test_gyro.py`.

## Qué hace

| Sensor | Dónde va | Para qué |
|---|---|---|
| **Base** | Mástil o base del rotor, fijo al barco | Mide el giro de la plataforma. Junto con el compás (HDT, o HDG + declinación, de la red local) da un rumbo suave varias veces por segundo y la velocidad de giro. El rotor apunta al rumbo de dentro de `leadMs` (lo que tarda en llegar), con cambios de `step` grados como mucho cada 200 ms. Sin el giroscopio, apunta con saltos de 3° como mucho una vez por segundo. |
| **Cabeza** | En la antena, gira con ella | Mide hacia dónde apunta de verdad. Restándole la base sale el acimut real del rotor. Si la antena se queda a más de `tol` grados del objetivo durante 0,8 s con el rotor parado, se vuelve a mandar el objetivo más el **patinazo** (lo que dice el rotor menos lo que miden los giroscopios), hasta `maxCorr`. |

- **Rotor con potenciómetro:** el rotor ve el empuje, así que el patinazo es casi 0 y basta con volver a mandar el objetivo.
- **Pasos perdidos o acople que patina:** la orden lleva la diferencia para que la antena llegue.
- **Fallo `SLIP`:** salta cuando el patinazo pasa de `maxCorr` con la antena a más de `slip` grados del objetivo, o cuando hay más de 6 empujes en 30 s. Significa que el viento gira la antena y el rotor no puede con él. Se quita con **Borrar fallo** (`clear`), con un objetivo nuevo o con el cero de la cabeza.
- Con viento fuerte sigue mandando la protección por viento (`wind.*`): aparca el rotor.

Los dos sensores son independientes:
- **Solo la base:** anticipa el giro del barco.
- **Solo la cabeza:** sujeta la antena (con el compás de la red en lugar de la base).
- **Los dos:** las dos cosas.

## Cómo llegan los datos

### NMEA 2000 (CAN): nodo XIAO + BNO085

Un nodo por sensor, con el firmware de `node/gyro_node`:

- **Placa:** Seeed Studio XIAO ESP32-S3 con la XIAO CAN Bus Expansion Board (MCP2515, CS en D7).
- **Sensor:** BNO085 por I2C: SDA en D4 (GPIO5), SCL en D5 (GPIO6), 3V3 y GND. Dirección 0x4A o 0x4B.
- **Envío:** cada 50 ms manda el PGN 127257 (yaw, cabeceo y escora) y el 127251 (velocidad de giro). El yaw va en sentido horario y el giro es positivo hacia estribor.
- **Ajustes por la consola USB (115200):**
  - `STATUS`: estado del nodo.
  - `ADDR n`: dirección preferida.
  - `ROLE B` / `ROLE H`: base o cabeza; solo cambia el nombre del equipo en el bus.
  - `MAG 1` / `MAG 0`: con o sin magnetómetro.
  - `PSIGN -1`: invierte el cabeceo.
  - `MHZ 8`: cristal de 8 MHz en el MCP2515.
- **Dirección real:** tras reclamarla en el bus puede cambiar. `STATUS` dice la que tiene, y esa es la que se pone en `gyro.base` / `gyro.head`.
- **Magnetómetro:** en la base, `MAG 1` da un yaw absoluto que el compás corrige. En la cabeza, junto al motor y a la antena, el magnetómetro puede tirar del yaw; `MAG 0` lo evita, pero entonces el yaw deriva despacio. Si la medida se va apartando, vuelve a hacer el cero de la cabeza.
- **Alimentación:** el XIAO necesita 5 V, por USB-C o con un regulador desde los 12 V del bus. El bus necesita sus dos terminaciones de 120 Ω.

En la caja del rotor:

- **Placas:** LCD-7 y LCD-7B, que tienen CAN. Necesitan `can.on`. Con los giroscopios encendidos el CAN da acuse de recibo (si los nodos son los únicos equipos del bus, sin acuse repetirían cada trama), pero la caja sigue sin mandar nada. El USB nativo deja de ir, como con cualquier uso del CAN.
- **Raspberry Pi:** SocketCAN (`gyro.can`, de serie `can0`):
  - Un adaptador USB-CAN con `gs_usb` (por ejemplo CANable) es lo más sencillo.
  - Un HAT MCP2515 usa el SPI0, que choca con el UART de GPIO8 / GPIO9 de `install.sh --link-uart`.
  - Para levantar la interfaz: `sudo ip link set can0 up type can bitrate 250000`.

### RS485 Modbus: IMU WitMotion

- **Sensores:** dos IMU WitMotion con RS485 en el mismo par, cada una con su dirección Modbus. La de fábrica es 0x50 = 80; la otra se cambia con el programa de WitMotion, por ejemplo a 0x51 = 81.
- **Lectura:** la caja pregunta los registros 0x34 a 0x3F de cada una por turnos, unas 25 lecturas por segundo entre las dos, a 9600 baudios por defecto.
- **Mapa de registros:** puesto de memoria. El CRC sí cuadra con el ejemplo del manual de WitMotion (`50 03 00 3D 00 03 99 86`). Compruébalo con el sensor.
- **Placas:** cualquier UART libre (`gyro.uart` 1 / 2, `gyro.rx`, `gyro.tx`) con un módulo RS485. `gyro.de` es el GPIO de DE / RE si el módulo no conmuta solo (−1 si lo hace).
  - No puede ser la misma UART que el GPS ni la de la pasarela serie. En la LCD-7 / 7B el RS485 de la placa suele ir a la pasarela GS-232: para los giroscopios hace falta otro.
- **Raspberry Pi:** un adaptador USB-RS485 (`gyro.dev`, de serie `/dev/ttyUSB0`).

## Configuración

Grupo `gyro` (WebUI: *Ajustes > Sensores > Giroscopios junto a la antena*; detalle en [CONFIG.md](CONFIG.md)):

```json
"gyro": {"on": true, "src": 1, "base": 40, "head": 41, "baseSign": 1, "headSign": 1,
         "baseOff": 0, "headOff": 0, "elOff": 0, "tau": 20, "leadMs": 300, "step": 0.5,
         "hold": true, "tol": 1.0, "maxCorr": 15, "slip": 10}
```

Para que el rumbo vaya al rotor hace falta además `lan.heading` = true, igual que con el rumbo de la red.

## Puesta en marcha

1. Monta los dos sensores con la flecha del eje X a lo largo de la antena (la cabeza) y de la proa (la base).
2. En la WebUI, comprueba en el Panel la línea *Giroscopios* y que los dos dan datos.
3. **Sentido:** gira el barco, o el rotor, a la derecha. El yaw de cada sensor tiene que subir; si baja, pon `baseSign` o `headSign` a −1.
4. **Cero de la base:** sin compás en la red, pon en `baseOff` lo que falta para que el rumbo de la WebUI sea el del barco. Con compás no hace falta: se corrige solo en unos `tau` segundos.
5. **Cero de la cabeza:** con la antena quieta donde dice el rotor, pulsa **Cero de la cabeza** (orden `{"c":"gyro","zero":true}`). Guarda `headOff` y `elOff`.
6. **Anticipación:** empieza con `leadMs` 300. Si en los giros del barco la antena va por detrás, súbelo; si se adelanta, bájalo.

## Lo que se ve

- **Evento `pos`, objeto `gyro`:** cada sensor (`b` y `h`, con `y`, `p`, `r`, `rt` y `age`), el rumbo y la velocidad de giro de la base (`hd`, `rot`), el acimut y la elevación medidos de la antena (`az`, `el`), el error (`err`), la corrección (`corr`), los empujes (`push`) y `slip`. Detalle en [CONTROL_PROTOCOL.md](CONTROL_PROTOCOL.md).
- **Fallo:** `SLIP` en `f`.
- **WebUI:** línea *Giroscopios* en el Panel.
- **Pantalla:** fila *Giroscopios* en *⚙ > Información*. El fallo `SLIP` sale en la línea de estado.

## Límites

- **Elevación:** se sujeta con el cabeceo de la cabeza solo sin la compensación de actitud (`att.on`). Con la plataforma inclinada, la medida no vale.
- **Placas:** S3 de 16 MB y C5. La ESP32 de 4 MB y la Pico no lo tienen.
- **App Android:** aún no muestra el objeto `gyro`. Se ve en la configuración en bruto y en la WebUI.
