# Hardware: M-Bus Concentrator

KiCad project in [`kicad/`](kicad/) (opens in KiCad 7, 8 and 9).
A PDF plot of the schematic is in [`kicad/m-bus-concentrator.pdf`](kicad/m-bus-concentrator.pdf).

## Components

| Ref | Part | Notes |
|-----|------|-------|
| U1 | Olimex ESP32-S2-DevKit-Lipo Rev.B | ESP32-S2-WROVER, USB, LiPo charger, RGB LED. Symbol pins 1–21 = EXT1.1–21, 22–42 = EXT2.1–21 |
| U2 | TTL-to-M-Bus master module | 6-pin TTL header (TTLVCC, OVERLOAD, TXD, RXD, GND, VIN), 2 pads M-Bus |
| J1 | 2-pin screw terminal 5.08 mm | M-Bus line (polarity-free) |

Project symbol library: `kicad/m-bus-concentrator.kicad_sym` (nickname `mbus`).
The two modules have no footprints yet; they are needed only once a carrier PCB is drawn.

## Wiring

All connections are drawn as direct wires in the schematic (no net labels).

| ESP32-S2-DevKit-Lipo | M-Bus module | Other |
|---|---|---|
| EXT1.21 3V3 | TTLVCC | |
| EXT1.1 GND | GND | |
| EXT1.8 GPIO12 (UART TX) | TXD | |
| EXT1.7 GPIO13 (UART RX) | RXD | |
| EXT1.6 GPIO14 (input) | OVERLOAD | |
| EXT1.2 +5V | VIN | |
| | MBUS1 / MBUS2 | J1.1 / J1.2 |

EXT2.21 (GND) is connected to EXT1.1 on the DevKit itself and is left open in the schematic.
TTLVCC is fed from 3V3 so the module's logic levels match the ESP32-S2.
The DevKit itself is powered via USB or LiPo.

### Why these GPIOs

Avoided pins on this board:

* GPIO0, GPIO45, GPIO46: strapping pins (GPIO46 is input-only)
* GPIO15/16: 32 kHz crystal pins of the ESP32-S2
* GPIO18: on-board RGB LED
* GPIO19/20: native USB D-/D+
* GPIO26: PSRAM chip-select inside the WROVER module
* GPIO43/44: UART0, kept free for logs
* GPIO4/5: routed to the board's measurement solder jumpers

GPIO12–14 are adjacent on EXT1, so the three signal wires stay together.

## Open points to check

* The header pinout was read from the board silkscreen (photo); compare with the Olimex schematic before soldering.
* The module's TXD/RXD pins are labelled from the host side: TXD is the module's input (connect to ESP TX), RXD its output. Verified by measurement: TX high gives 27 V (mark), TX low 15 V (space).
* VIN from the DevKit's +5V (USB) gives about 27 V bus idle voltage (measured without meters). Check it under load with several meters; in LiPo-only operation the +5V pin may not be powered.
* OVERLOAD output type is unknown; enable the internal pull-up on GPIO14 if it is open-collector.
