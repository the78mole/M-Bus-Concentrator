# Hardware: M-Bus Concentrator

There are two hardware variants (one firmware image per board, see below):

| Board id | Directory | What it is |
|---|---|---|
| `olimex-s2-lipo` | [`kicad/`](kicad/) | Olimex ESP32-S2-DevKit-Lipo plus a cheap TTL-to-M-Bus module, wired on a breadboard |
| `mbc-s3-a` | [`kicad-s3/`](kicad-s3/) | Own PCB: ESP32-S3, USB-C PD supply, discrete M-Bus master, DIN-rail enclosure |

# Variant `olimex-s2-lipo`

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

# Variant `mbc-s3-a` (own PCB, draft Rev 0.1)

KiCad 7 project in [`kicad-s3/`](kicad-s3/), schematic plot in
[`kicad-s3/m-bus-concentrator-s3.pdf`](kicad-s3/m-bus-concentrator-s3.pdf).
The PCB file contains the board outline, the mounting holes and all footprints with their nets,
roughly placed by function. It is not routed yet.

## Enclosure and board

* Enclosure: apra Rail DB3-FO3 449-430-45 (90 × 54 × 33 mm, 3 modules, front window 42.4 × 49 mm).
* PCB: 86.5 × 49 × 1.6 mm, 4 layers. Its top side is flush with the seam between the two shells;
  it is screwed onto the two domes of the lower shell (PT 3 mm screws) at (+26.7, +16.95) and (−26.7, −16.95)
  relative to the enclosure centre.
* All connectors are on one short end face (+X): USB-C (z = −14), M-Bus (z = +12) and two side-looking LEDs.
  The upper shell needs cut-outs there.
* The ESP32-S3 antenna points to the opposite, closed end (−X), with a copper keep-out on all layers.
* Free height above the PCB is about 19 mm (17 mm under the front window).

## Power path

```mermaid
flowchart LR
  J1[USB-C J1] --> PD[STUSB4500 PD sink] --> Q1[AO3401A switch] --> VSYS[VSYS 5-20 V]
  VSYS --> BUCK[TPS62933 buck] --> V33[3V3 for ESP32-S3]
  VSYS --> EF[TPS2660 eFuse, IMON, SHDN] --> BOOST[TPS55340 boost 34 V] --> MB[M-Bus master] --> J2[M-Bus J2]
```

* The eFuse sits before the boost converter and switches only the M-Bus branch. Current limit 0.6 A (R_ILIM 20k),
  UVLO 4.3 V, OVP 21.9 V, auto-retry. IMON (30k1) goes to an ADC.
* M-Bus master after the Uni Paderborn mini-master: BC817 + BCP53 emitter follower in the MBus− leg,
  10 Ω shunt in MBus+ measured by an INA168 (33 mV/mA), PTC 50 mA, SMBJ36CA on both lines.
  The receiver is a TLV7031 comparator with a PWM-controlled threshold (RC from IO40).

## GPIOs (ESP32-S3-WROOM-1-N8R2)

| GPIO | Function |
|---|---|
| IO1 / IO2 | I²C SDA / SCL to the STUSB4500 (ALERT not connected, polled) |
| IO4 | VSYS sense (100k/12k) |
| IO5 | eFuse ~SHDN (100k pull-down, M-Bus off by default) |
| IO6 | eFuse ~FLT (needs the internal pull-up) |
| IO7 | eFuse IMON |
| IO8 | Bus current from the INA168 (through 1k) |
| IO9 | V_MBUS sense (220k/15k) |
| IO21 | M-Bus TX |
| IO38 | M-Bus RX from the comparator, inverted: the firmware must invert UART RX |
| IO40 | PWM for the RX threshold |
| IO47 / IO48 | LED green / red |
| IO19 / IO20 | USB D− / D+ (native USB, flashing without BOOT button) |

## Open points to check

* TPS2660 pinout in `mbus-s3.kicad_sym` was taken from a poorly extracted datasheet text; verify it.
* TPS55340: maximum duty cycle at 5 V in / 34 V out is tight; a 9 V or 12 V PD profile relaxes it.
* TPS62933: check EN and RT behaviour (RT is left open).
* M-Bus connector: a pluggable 5.08 mm terminal (MSTBA header + MSTB plug) is drawn, because the screws of a fixed
  terminal would sit under the upper shell.
* Lower-shell latch notches near X = ±20 mm may need notches in the board outline.
