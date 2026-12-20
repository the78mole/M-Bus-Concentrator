# Hardware: M-Bus Concentrator

There are two hardware variants (one firmware image per board, see below):

| Board id | Directory | What it is |
|---|---|---|
| `olimex-s2-lipo` | [`breadboard/`](breadboard/) | Olimex ESP32-S2-DevKit-Lipo plus a cheap TTL-to-M-Bus module, wired on a breadboard |
| `mbc-s3-a` | [`rail-mount/`](rail-mount/) | Own PCB: ESP32-S3, USB-C PD supply, discrete M-Bus master, DIN-rail enclosure |

# Variant `olimex-s2-lipo`

KiCad project in [`breadboard/`](breadboard/) (opens in KiCad 7, 8 and 9).
A PDF plot of the schematic is in [`breadboard/m-bus-concentrator.pdf`](breadboard/m-bus-concentrator.pdf).

## Components

| Ref | Part | Notes |
|-----|------|-------|
| U1 | Olimex ESP32-S2-DevKit-Lipo Rev.B | ESP32-S2-WROVER, USB, LiPo charger, RGB LED. Symbol pins 1–21 = EXT1.1–21, 22–42 = EXT2.1–21 |
| U2 | TTL-to-M-Bus master module | 6-pin TTL header (TTLVCC, OVERLOAD, TXD, RXD, GND, VIN), 2 pads M-Bus |
| J1 | 2-pin screw terminal 5.08 mm | M-Bus line (polarity-free) |

Project symbol library: `breadboard/m-bus-concentrator.kicad_sym` (nickname `mbus`).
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

KiCad 7 project in [`rail-mount/`](rail-mount/), schematic plot in
[`rail-mount/m-bus-concentrator-s3.pdf`](rail-mount/m-bus-concentrator-s3.pdf).
Design notes: [analog design](rail-mount/docs/analog-design.md) and [simulation of master and slave](rail-mount/docs/simulation.md)
(ngspice, sources in [`rail-mount/simulation/`](rail-mount/simulation/)).
The PCB file contains the board outline, the mounting holes and all footprints with their nets,
roughly placed by function. It is not routed yet.

## Enclosure and board

* Enclosure: apra Rail DB3-FO3 449-430-45 (90 × 54 × 33 mm, 3 modules, front window 42.4 × 49 mm).
* PCB: 86.5 × 49 × 1.6 mm, 4 layers. Its top side is flush with the seam between the two shells;
  it is screwed onto the two domes of the lower shell (PT 3 mm screws) at (+26.7, +16.95) and (−26.7, −16.95)
  relative to the enclosure centre.
* All connectors are on one short end face (+X): USB-C (z = −14), M-Bus (z = +12) and two side-looking LEDs.
  M-Bus connector: WAGO 734-162 header (3.5 mm, angled THT) with the WAGO 2734-102 push-in plug.
  The upper shell needs cut-outs there.
* The ESP32-S3 antenna points to the opposite, closed end (−X), with a copper keep-out on all layers.
* Free height above the PCB is about 19 mm (17 mm under the front window).

## Power path

```mermaid
flowchart LR
  J1[USB-C J1] --> PD[STUSB4500 PD sink] --> Q1[AO3401A switch] --> VSYS[VSYS 5-20 V]
  VSYS --> BUCK[TPS62933 buck] --> V33[3V3 for ESP32-S3]
  VSYS --> EF[TPS2660 eFuse 1.32 A, IMON, SHDN] --> BOOST[TPS55340 boost 34 V] --> MB[M-Bus master] --> J2[M-Bus J2]
  MB --> ADC[MCP3428 I2C ADC]
```

* The eFuse sits before the boost converter and switches only the M-Bus branch. Current limit 1.32 A (R_ILIM 9k09),
  enough for at least 80 slaves also on 5 V USB (source must offer 1.5 A). UVLO 4.3 V, OVP 21.9 V, auto-retry.
* M-Bus master after the Uni Paderborn mini-master, improved after simulation: complementary emitter follower
  (MJD45H11 + BCX56) in the MBus− leg with a 13 V zener reference, 0.5 Ω shunt in MBus+ measured by an INA169
  (3.4 mV/mA), PTC 1.5 A, SMBJ36CA on both lines. The receiver is a TLV7031 comparator with a PWM-controlled
  threshold (RC from IO40). Details in [analog-design.md](rail-mount/docs/analog-design.md).
* All analog measurements go through an MCP3428 I²C ADC (12 bit, 2.048 V reference, address 0x68):
  CH1 VSYS, CH2 eFuse IMON, CH3 bus current, CH4 V_MBUS.

## GPIOs (ESP32-S3-WROOM-1-N8R2)

| GPIO | Function |
|---|---|
| IO1 / IO2 | I²C SDA / SCL: STUSB4500 (0x28, ALERT not connected, polled) and MCP3428 ADC (0x68) |
| IO5 | eFuse ~SHDN (100k pull-down, M-Bus off by default) |
| IO6 | eFuse ~FLT (needs the internal pull-up) |
| IO21 | M-Bus TX |
| IO38 | M-Bus RX from the comparator, inverted: the firmware must invert UART RX |
| IO40 | PWM for the RX threshold |
| IO47 / IO48 | LED green / red |
| IO19 / IO20 | USB D− / D+ (native USB, flashing without BOOT button) |

## Open points to check

* TPS2660 and TPS55340 pinouts were checked against the datasheets (2026-12-19); TPS62933 RT open = 500 kHz.
* TPS55340: maximum duty cycle at 5 V in / 34 V out is tight; a 9 V or 12 V PD profile relaxes it.
  Re-check the compensation for the 33 µH inductor.
* Verify the XAL1010-333 saturation current and the cable ringing (overshoot) on the first board.
* Firmware must protect the output PNP: switch the eFuse off within about 20 ms on a short during transmission.
* Lower-shell latch notches near X = ±20 mm may need notches in the board outline.
