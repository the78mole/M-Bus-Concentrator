# mbc-s3-a: analog design notes

This document explains the analog parts of the `mbc-s3-a` board (draft Rev 0.1):
power path, M-Bus master (transmitter and receiver) and the measurement chain.
The values were checked against the TI and ST datasheets in [`hardware/datasheets/`](../../datasheets/) (TPS2660, TPS55340, TPS62933, STUSB4500).
The circuits are verified by ngspice simulations, see [simulation.md](simulation.md).

## Overview

```mermaid
flowchart LR
  USB[USB-C J1] --> PD[STUSB4500<br/>PD sink, I²C 0x28] --> Q1[AO3401A<br/>VBUS switch] --> VSYS[VSYS<br/>5-20 V]
  VSYS --> BUCK[TPS62933<br/>buck 3.3 V] --> ESP[ESP32-S3]
  VSYS --> EF[TPS2660 eFuse<br/>1.32 A, IMON, ~SHDN] --> BOOST[TPS55340<br/>boost 34 V] --> VMB[V_MBUS]
  VMB --> SH[0.5 Ω shunt<br/>INA169] --> RS[1 Ω pulse<br/>resistor] --> PTC[PTC 1.5 A] --> BP[MBus+ J2.1]
  VMB --> TXS[TX stage<br/>MJD45H11 + BCX56] --> BN[MBus− J2.2]
  SH --> CMP[TLV7031<br/>comparator] --> ESP
  SH --> ADC[MCP3428<br/>I²C ADC 0x68] --> ESP
```

## Power path

| Block | Part | Setting | Value | Datasheet check |
|---|---|---|---|---|
| PD sink | STUSB4500 | ADDR0/ADDR1 = GND, VSYS pin = GND (powered from VDD) | I²C address 0x28 | VSYS to GND is the recommended configuration |
| VBUS switch | AO3401A | gate from VBUS_EN_SNK through 100k/100k | \|V_GS\| ≤ 10 V at 20 V | |
| Buck | TPS62933 | FB 100k / 31k6 | 0.8 V × (1 + 100/31.6) = 3.33 V | V_FB = 0.8 V |
| | | EN 100k / 47k from VSYS | starts at 1.21 V × 147/47 = 3.8 V | V_EN,rise = 1.21 V |
| | | RT open | 500 kHz | RT floating = 500 kHz |
| eFuse | TPS2660 (TPS26600PWP) | R_ILIM = 9k09 | I_LIM = 12 kΩ·A / 9.09 kΩ = 1.32 A | 12 kΩ → 1 A, 120 kΩ → 0.1 A |
| | | R_IMON = 16k9 | 78.4 µA/A × 16.9 kΩ = 1.32 V/A (1.32 A → 1.75 V) | GAIN(IMON) = 78.4 µA/A typ. (72-85) |
| | | UVLO/OVP divider 133k / 41k2 / 10k | UVLO 1.19 V × 184.2/51.2 = 4.28 V, OVP 1.19 V × 184.2/10 = 21.9 V | V_UVLOR = V_OVPR = 1.19 V |
| | | MODE = RTN | current limiting with auto-retry | |
| | | ~SHDN 100k to GND | M-Bus supply off until the firmware enables it | |
| Boost | TPS55340 | FB 267k / 10k | 1.229 V × 27.7 = 34.0 V | V_REF = 1.229 V |
| | | R_FREQ = 120k | 57500 × 400^−1.03 ≈ 120 kΩ → 400 kHz | eq. (1) |
| | | L1 33 µH Coilcraft XAL1010-333, D2 B360B (60 V / 3 A), 2 × 4.7 µF / 50 V + 47 µF | | |

The pin assignments of the custom TPS2660 and TPS55340 symbols (`mbus-s3.kicad_sym`) were compared with the
pin tables of the datasheets and match (HTSSOP-16 and HTSSOP-14; TPS55340 pin 11 "NC" is connected to ground as required).

Duty cycle at 5 V input: D = 1 − 5 V × 0.9 / 34.5 V ≈ 0.87. The TPS55340 guarantees D_max ≥ 89 %, so
plain 5 V USB works but is tight. A 9 V or 12 V PD contract relaxes it.

### Load capability (decided 2026-12-19: at least 80 slaves, also on 5 V USB)

80 slaves are 120 mA quiescent plus up to 20 mA answer current, about 140 mA or 4.8 W at 34 V.
With 85 % boost efficiency the eFuse branch needs 5.6 W, i.e. 1.12 A at 5 V. Therefore:

* eFuse limit 1.32 A (R_ILIM 9k09). At 5 V this allows about 5.6 W into the boost (80-85 slaves), at 9 V and above
  the boost and the bus parts, not the eFuse, set the limit.
* A 5 V source must offer at least 1.5 A (USB-C Rp "1.5 A" or "3.0 A"; the STUSB4500 reports it). The firmware
  should read the source capability and refuse to enable the M-Bus supply above its power budget.
* The boost inductor must not saturate at the eFuse limit (a bus short drives the boost into pass-through, so the full
  1.32 A flows through L1 and D2): XAL1010-333 (33 µH, saturation current well above 2 A, verify with the datasheet) and a 3 A Schottky.
  33 µH instead of 68 µH keeps the size at 10 × 10 mm; the ripple at 5 V input is
  5 V × 0.87 / (33 µH × 400 kHz) ≈ 0.33 A. Check the compensation (R21/C15/C16) again with the final inductor.
* All parts in the bus current path are rated for a continuous short at 1.32 A, except the output PNP during
  space bits (see below).

## M-Bus transmitter (master → slaves)

The M-Bus master is based on the Uni Paderborn mini master (as used in libmbus `hardware/MBus_USB.pdf`).
MBus+ is the V_MBUS rail (through shunt and PTC). The transmitter switches the MBus− leg:

| TX (IO21) | BC817 (Q2) | node R28/R29 | MBus− | Bus voltage | M-Bus state |
|---|---|---|---|---|---|
| high (UART idle) | on | ≈ 0.1 V | ≈ 0.8 V (MJD45H11 conducts) | ≈ 33.4 V | mark (1) |
| low | off | 13 V (zener D3) | ≈ 13.5 V | ≈ 20.6 V | space (0) |

EN 13757-2 asks for a space level about 12 V below the mark level and never below 12 V. The simulation gives a swing
of 12.9 V, independent of the load (1.5 mA to 300 mA).

**Changes against the original Paderborn stage** (all found with the simulation, see [simulation.md](simulation.md)):

1. **NPN pull-up (BCX56, Q4).** The original stage only has the PNP emitter follower. It pulls MBus− down quickly
   (space → mark), but on mark → space MBus− only rises as fast as the bus load current charges the cable capacitance.
   On a long, lightly loaded bus (EN 13757-2 allows 180 nF) this takes milliseconds and the slaves miss the space bits.
   The NPN forms a complementary emitter follower with the PNP; in steady state it is off.
2. **13 V zener (BZX84C13, D3) instead of the 22k divider resistor.** The base current of the output PNP flows into
   the divider node and lifts the space level with growing load: with the original 39k/22k divider the space level
   drops from 21 V (1 UL) to 7 V at 140 mA. The zener keeps it at 13 V; R28 (39k) supplies about 0.5 mA.
3. **Output PNP MJD45H11 (DPAK, 80 V / 8 A)** instead of the BCP53, for 80+ slaves and the 1.32 A short-circuit current.
4. **Shunt 0.5 Ω / 2 W (R30), PTC 1.5 A (F1)** instead of 10 Ω and 50 mA: the original values would drop 1.4 V and
   dissipate 0.2 W at 140 mA, and burn on a short.
5. **1 Ω pulse-proof series resistor (R38, 2512)** behind the shunt. On a hard bus short the boost output capacitors
   (56 µF at 34 V) discharge through the shunt and the output PNP: without R38 the peak is 15.7 A, close to the
   16 A pulse rating of the MJD45H11; with R38 it is 9.4 A. It costs 0.14 V at 140 mA and dissipates 1.7 W during a
   continuous short (decision 2026-12-19). Use a pulse-proof type (anti-surge thick film, e.g. Vishay CRCW-HP or
   Bourns CRS/CHP series).

R29 (220k) pre-loads MBus− so the stage has a defined level without slaves.

## M-Bus receiver (slaves → master)

Slaves answer by drawing an extra 11-20 mA on top of their quiescent current (1.5 mA per unit load, UL).

* R30 (0.5 Ω, 2512, 2 W) in MBus+ is the shunt. The INA169 (transconductance g_m = 1 mA/V) converts it: 0.5 Ω × 1 mA/V × 6k8 = **3.4 mV/mA**
  (600 mA = 2.04 V). A slave answer (11-20 mA) is a step of 37-68 mV.
  Not the INA168: it has the same pinout but g_m = 200 µA/V and would give only 0.68 mV/mA with 6k8
  (first drafts up to 2026-12-19 named the INA168 by mistake; corrected 2026-12-20).
* INA169 input protection: the sense voltage reaches 4.7 V during the discharge pulse of a short (absolute maximum
  of the INA169: +2 V differential). IN+ connects directly to the shunt, IN− through R37 (1k); D9/D10 (1N4148WS,
  antiparallel) clamp IN+ − IN− to one diode drop (simulated max. 0.65 V), R37 limits their current to a few mA
  (datasheet allows 10 mA). IN− is a high-impedance input, so R37 does not change the gain. Silicon diodes, not
  Schottky: their leakage at the ≤ 70 mV of normal operation is negligible, a Schottky's µA leakage through 1k would
  shift the reading by several mA.
* The INA169 output goes to the TLV7031 comparator (through 1k) and to the ADC (through 1k).
* The comparator threshold is a PWM on IO40, filtered by 10k/1 µF (τ = 10 ms, ripple ≤ 2 mV at 20 kHz).
  The firmware sets it to `3.4 mV/mA × (I_idle + 5.5 mA)`, i.e. half of the minimum 11 mA step (18.7 mV) above the
  idle level. Because the step is small, offsets matter: the firmware should calibrate the threshold against the
  comparator itself while the bus is idle (ramp the PWM down until RX starts toggling, that is the idle level including
  the comparator offset; then add 18.7 mV). Use at least 10-bit PWM (3.2 mV steps).
* A space (current step) gives a high comparator output, so the UART RX on IO38 must be inverted in firmware.
* D6 (BAT54WS) clamps the INA169 output to 3V3. In normal operation (≤ 600 mA → 2.04 V) it does not conduct;
  at the 1.32 A limit or on the current spike of a hard short the INA169 would drive its output above 3.3 V.
  Its leakage at high temperature adds a few 10 mV offset, which the idle measurement calibrates out.

## Measurement chain (MCP3428)

The ESP32-S3 ADC is too inaccurate, so all analog values go to an MCP3428 (Microchip, 4 channels, delta-sigma,
internal 2.048 V reference, I²C address 0x68 with Adr0 = Adr1 = GND, shared bus with the STUSB4500).
It runs in 12-bit mode (240 samples/s, 1 mV per LSB); 14/16 bit are available for slow, precise readings.

| Channel | Signal | Scaling | Full scale (2.048 V) |
|---|---|---|---|
| CH1 | VSYS | 100k / 10k → ÷ 11 | 22.5 V (OVP is 21.9 V) |
| CH2 | eFuse IMON | 1.32 V/A | 1.55 A (I_LIM 1.32 A = 1.75 V) |
| CH3 | Bus current (INA169) | 3.4 mV/mA | 600 mA (0.25 mA per LSB) |
| CH4 | V_MBUS | 220k / 12k → ÷ 19.3 | 39.6 V (nominal 34 V = 1.76 V) |

All CHx− inputs are tied to GND (single-ended use). The source impedances (≤ 11 kΩ) against the MCP3428 input
impedance (2.25 MΩ typ. at PGA = 1) give a gain error below 0.5 %, which is calibrated together with the resistor
tolerances. IO4, IO7, IO8 and IO9 of the ESP32-S3 are free now.

## Overload and short circuit (firmware protection)

There is no separate hardware current limiter on the bus (decided 2026-12-19). On a short the bus current is set by
the eFuse: the boost can not regulate below its input voltage, so it runs in pass-through and the full 1.32 A flow
through L1, D2, the shunt and the bus. Simulated dissipation ([simulation.md](simulation.md#4-overload-and-short-circuit)):

| Short while | Output PNP (MJD45H11) | Shunt 0.5 Ω | Series resistor 1 Ω | Note |
|---|---|---|---|---|
| first ≈ 50 µs (capacitor discharge) | 166 W peak, 25 mJ | | | 9.4 A peak, limited by R38 |
| mark (idle) | ≈ 1.05 W | 0.87 W | 1.7 W | firmware switches off as well (R38 near its rating) |
| space bits (master transmits) | up to 18 W | 0.87 W | 1.7 W | firmware must stop within ≈ 20 ms |

The PNP only drops voltage while it holds a space (MBus− at about 13.5 V); in idle it is saturated.
So the PNP is at risk only while the master transmits; the 1.7 W in R38 makes a continuous idle short undesirable
as well.

Firmware requirements:

1. Also in idle, poll the bus current (MCP3428 CH3) at least once per second and switch the M-Bus supply off
   (eFuse ~SHDN, IO5) above about 400 mA. A short clamps the reading at about 1 A.
2. Before every transmission read the bus current (MCP3428 CH3). Do not transmit if it exceeds the expected idle
   current by far (e.g. above 300 mA, or more than 30 mA above the value learned at the last scan).
3. During a transmission run the MCP3428 in continuous mode on CH3 (240 SPS = 4.2 ms per sample) and pull eFuse
   ~SHDN (IO5) low after two consecutive readings above the limit (< 10 ms). Retry only after a pause (e.g. 10 s)
   and log the event.
4. Treat a clamped reading (CH3 at full scale) or eFuse ~FLT (IO6) as a bus short.
5. Check the USB source capability (STUSB4500) before enabling the M-Bus supply.

Layout: give Q3 (MJD45H11) a copper area of at least 2 cm² on top plus thermal vias to inner/bottom planes.
