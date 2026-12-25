# mbc-s3-a: simulation of the M-Bus master and slave

The analog parts of the M-Bus interface were simulated with ngspice 42: the master transmitter, the receiver
(INA169 + comparator), overload behaviour and the comparator threshold, together with a behavioural M-Bus slave
and a cable model. The circuit itself is described in [analog-design.md](analog-design.md).

All sources are in [`../simulation/`](../simulation/):

| File | Content |
|---|---|
| [`models.lib`](../simulation/models.lib) | device models and subcircuits: transistors, INA169, TLV7031, master stages, slave, load, cable |
| [`run.py`](../simulation/run.py) | generates the testbenches, runs ngspice, measures and plots |
| `cir/*.cir` | generated testbenches (one per case, can be run alone: `cd cir && ngspice <file>.cir`) |
| [`results.md`](../simulation/results.md) | complete table of all measured cases |
| [`schematics.py`](../simulation/schematics.py) | draws the simplified schematics below (schemdraw, IEC symbols) |

Run everything (about 1 minute):

```sh
sudo apt install ngspice python3-matplotlib python3-numpy
cd hardware/rail-mount/simulation
python3 run.py
pip install schemdraw && python3 schematics.py   # only after changes to the schematics
```

## Models

```mermaid
flowchart LR
  subgraph Master["MASTER (as built)"]
    VM[V_MBUS 34 V<br/>boost as ideal source] --> SH[0.5 Ω shunt + INA169<br/>3.4 mV/mA, input + output clamp, 1 Ω series]
    SH --> PTC[PTC 0.1 Ω]
    TX[TX = IO21] --> DRV[BC817 + 39k / 13 V zener]
    DRV --> PP[MJD45H11 + BCX56<br/>complementary follower]
  end
  PTC --> CAB[CABLE<br/>5-section RLC ladder]
  PP --> CAB
  CAB --> SL[SLAVE<br/>430 Ω, bridge, 1.5 mA +<br/>11-20 mA when sending,<br/>receiver Vmax - 6.85 V]
  CAB --> LD[LOAD<br/>N-1 unit loads]
  SH --> CMP[TLV7031<br/>3 µs delay] --> RX[IO38]
  PWM[IO40 PWM 20 kHz<br/>10k / 1 µF] --> CMP
```

* **Transistors:** generic Gummel-Poon models derived from the datasheet ratings (BC817-25, BCX56, BCP53, MJD45H11).
  They are good for operating points and edge timing at M-Bus baud rates. Vendor models can be dropped into
  `models.lib` for a final check.
* **INA169:** ideal transconductance 1 mA/V into the load resistor with the datasheet bandwidth (≈ 800 kHz at 5 kΩ).
* **TLV7031:** ideal comparator with 3 µs propagation delay, no offset and no hysteresis. The offset is handled by the
  firmware calibration described in [analog-design.md](analog-design.md#m-bus-receiver-slaves--master).
* **Slave:** behaves like a TSS721-based meter. 2 × 215 Ω protection resistors (430 Ω total), polarity-free bridge,
  1.5 mA quiescent current (1 unit load, UL), 11 mA (minimum) or 20 mA (maximum) extra current while it sends a space.
  Its receiver tracks the bus maximum V_max and detects a space below V_max − 6.85 V
  (EN 13757-2: mark above V_max − 5.5 V, space below V_max − 8.2 V).
* **Further slaves:** one lumped current sink of (N − 1) × 1.5 mA at the far end.
* **Cable:** two cases. *Short*: 10 m, 0.8 Ω, 1 nF. *Long*: the EN 13757-2 limit for the standard configuration,
  350 m, 29 Ω loop resistance, 180 nF.
* **Supply:** the boost is an ideal 34 V source with 0.2 Ω and the output capacitors; in the receiver cases with an extra
  400 kHz ripple of 50 mVpp. In the overload case its output current is limited to the eFuse limit of 1.32 A.
* **Signals:** UART 8E1 frames 0x55 (an edge every bit) and 0x00 (longest space: start bit + 8 data bits),
  at 2400 Bd (default of most meters) and 9600 Bd (the M-Bus maximum).
* **Pass criterion:** for every edge of the sent signal the delay until the receiver output follows. A UART samples in
  the middle of the bit, so a delay below 30 % of a bit is counted as OK.

`MASTER_ORIG` in `models.lib` is the original Uni Paderborn stage (PNP follower only, 39k/22k divider) with the
first draft's measurement parts; it is kept for comparison.

### Simplified schematics

The schematics show the circuits as they are modelled; reference designators are those of the KiCad schematic.

**Master transmitter (as built):** BC817 level shifter, 13 V zener for the space level, complementary emitter
follower MJD45H11/BCX56 on MBus−, MBus+ through shunt, pulse resistor and PTC.

![Master transmitter](img/sch-master.svg)

**Original Uni Paderborn stage (`MASTER_ORIG`):** PNP follower only, 39k/22k divider, 10 Ω shunt and 50 mA PTC.

![Original stage](img/sch-master-orig.svg)

**Receiver and current measurement:** INA169 with input clamp (R39, D9/D10) and output clamp (D6), comparator
TLV7031 with the PWM threshold from IO40, ADC channel CH3.

![Receiver](img/sch-receiver.svg)

**Slave model:** protection resistors, polarity-free bridge, quiescent current I_Q, modulation current I_MOD and a
receiver that compares the bus voltage with its peak value minus 6.85 V.

![Slave](img/sch-slave.svg)

**Cable model:** five equal RLC sections per cable.

![Cable](img/sch-cable.svg)

## 1. DC levels

![DC](img/sim-dc.png)

| Load | Original stage: mark / space | As built: mark / space | As built: PNP in space |
|---|---|---|---|
| 1 UL (1.5 mA) | 33.4 V / 21.0 V | 33.4 V / 20.6 V | 0.02 W |
| 20 UL (30 mA) | 32.8 V / 18.0 V | 33.3 V / 20.5 V | 0.4 W |
| 80 UL + answer (140 mA) | 30.9 V / **7.0 V** | 33.1 V / 20.2 V | 1.9 W |
| 200 UL (300 mA) | 28.1 V / **< 0 V** | 32.8 V / 19.9 V | 4.1 W |

The original stage loses its space level with growing load, because the base current of the output PNP lifts the
39k/22k divider. With the 13 V zener the swing stays at 12.9 V up to 300 mA. The dissipation of the output PNP in
space is about 13.5 V × I_bus, but only during space bits of the master's own transmission.

## 2. Transmitter: master → slave

![TX](img/sim-tx.png)

* Top: the original stage works on a short cable (edge delay ≤ 5 % of a bit).
* Middle: on the long cable with one slave the original stage **fails completely**. After the PNP turns off, MBus− is
  only charged by the 1.5 mA slave current: 12 V on 180 nF take about 1.4 ms, longer than a bit even at 2400 Bd.
  With 20 UL it still fails at 9600 Bd (41 % of a bit).
* Bottom: with the NPN pull-up (as built) the same case passes: 3 % (2400 Bd) and 12 % (9600 Bd) of a bit.

With 80 slaves on the long cable (as built):

![TX 80 UL](img/sim-tx-80ul.png)

| Case (as built) | 2400 Bd | 9600 Bd |
|---|---|---|
| 10 m, 1 / 20 / 80 UL | 1 / 0 / 0 % | 3 / 2 / 1 % |
| 350 m 180 nF, 1 / 20 / 80 UL | 3 / 3 / 2 % | 12 / 11 / 8 % |

At the far end of the long cable with 80 UL the space level is 19 V (cable drop 29 Ω × 120 mA = 3.5 V), well above
the 12 V minimum.

**Overshoot:** the fast space → mark edge rings in the cable model. At the slave the peaks reach 38-41 V, still below
the 42 V M-Bus maximum. The lossless lumped cable model is pessimistic; check this on the first board. If needed, a
few ohms in series with J2.2 or an RC snubber across the bus damp it.

**Currents while transmitting** (as built, 350 m cable, 9600 Bd):

![TX currents](img/sim-tx-current.png)

| Load | Static bus current | Peak at space → mark | Peak at mark → space |
|---|---|---|---|
| 1 UL | 1.5 mA | 718 mA through the output PNP Q3 | 159 mA through the push-pull NPN Q4, −215 mA back through the shunt |
| 80 UL | 120 mA | 844 mA through Q3 | 141 mA through Q4, −142 mA back through the shunt |

The edges recharge the 180 nF of the cable by 13 V within a few microseconds. Q3 (MJD45H11, 8 A continuous) and
Q4 (BCX56, 1 A continuous / 1.5 A peak) carry these pulses easily. The negative current flows back into the 56 µF of
the boost output. The INA169 only measures one direction, so its output stays at 0 V then; that is harmless, because
the master does not listen while it transmits. The far slave draws a constant current, it only sees the voltage.

## 3. Receiver: slave → master

![RX](img/sim-rx.png)

The slave sends 0x55 0x00 with the minimum current step of 11 mA, the master's comparator threshold is set to
idle + 5.5 mA (PWM with its real ripple). All cases pass:

| Case | Step at IN+ | Threshold | Worst edge delay |
|---|---|---|---|
| 1 UL, 10 m / 350 m, 9600 Bd | 37 mV | 24 mV | 3 % / 6 % of a bit |
| 20 UL, 10 m / 350 m, 9600 Bd | 37 mV | 121 mV | 3 % / 6 % |
| 80 UL, 10 m / 350 m, 9600 Bd | 37 mV | 427 mV | 3 % / 6 % |
| 20 mA step, any load | 68 mV | as above | ≤ 7 % |

The step at the comparator is small (18.7 mV margin on each side), so the comparator offset (TLV7031: a few mV) must
be calibrated in firmware, see [analog-design.md](analog-design.md#m-bus-receiver-slaves--master).
The 400 kHz boost ripple is common mode for the shunt and does not disturb the receiver.

**Currents during the answer** (350 m cable, 9600 Bd, 11 mA step):

![RX currents](img/sim-rx-current.png)

The bus current at the master follows the slave's current step with a short ringing of the cable (a few µs, up to
about ±4 mA); the INA169 reading stays within 0.5 mA of the true current. With 80 UL the 11 mA step sits on 120 mA of
idle current; the comparator threshold follows the idle current, so the step is detected just as well as with one
slave. The bus voltage changes by only 0.07 V at the master and 0.13 V at the far slave, so the answer is visible
only in the current.

## 4. Overload and short circuit

![Short](img/sim-short.png)

Load resistance across J2 swept from 0.05 Ω to 1 kΩ, supply limited to the eFuse limit of 1.32 A:

| Short while | Bus current | Output PNP | Shunt | INA169 reading |
|---|---|---|---|---|
| mark (idle) | 1.32 A | 1.05 W | 0.87 W | clamped (≈ 1 A) |
| space (transmitting) | 1.32 A | **18 W** | 0.87 W | clamped (≈ 1 A) |

Short circuits in idle are harmless for all parts. During space bits the output PNP must be protected by the
firmware (switch off within about 20 ms), see the firmware requirements in
[analog-design.md](analog-design.md#overload-and-short-circuit-firmware-protection).
A hardware current limiter (pass PNP at the shunt) was simulated as an alternative and dropped (decision 2026-12-19):
it limits the current but starves the bus during the edges on long cables and still needs the firmware switch-off.

**Short circuit in time:** the bus is shorted with 0.1 Ω at 5 ms while the master sends 0x00 bytes at 2400 Bd:

![Short in time](img/sim-short-tran.png)

* At the moment of the short the 56 µF of the boost output discharge through the shunt, the 1 Ω series resistor
  R40, the PTC and the output PNP: **9.4 A peak** for some 10 µs, 166 W peak and 25 mJ in the PNP. The same happens
  on a smaller scale at every space → mark edge, because V_MBUS recovers to about 15 V during the space bits.
  Without R40 the peak was 15.7 A, close to the MJD45H11's 16 A pulse rating; R40 was added for this (2026-12-19).
* The sense voltage across the shunt reaches 4.7 V in the pulse; the input clamp (R39 1k, D9/D10) keeps the INA169
  inputs at max. 0.65 V (absolute maximum +2 V).
* After that the eFuse limits the current to 1.32 A. The output PNP dissipates 18 W in space bits and about 1 W in
  mark bits (mean 13.9 W while transmitting 0x00), as in the DC sweep above; R40 dissipates 1.7 W.
* The INA169 reading clamps at about 1 A, far above any normal bus current, so it is a clear short indication for
  the firmware.

The simulation is pessimistic (no ESR of the output capacitors, no wiring inductance, ideal short); check the pulse
on the first board.

## 5. Comparator threshold (PWM on IO40)

![PWM](img/sim-pwm.png)

A 20 kHz PWM through 10 kΩ / 1 µF settles to 1 % in 43 ms with 2.5 mV ripple (duty 15 %; worst case at 50 %:
≈ 4 mV). The firmware has to wait about 50 ms after changing the threshold.

## Not simulated

* Boost converter switching and control loop (TPS55340): it is modelled as an ideal source. Its load steps at the
  edges are small (slave currents), but the compensation should be checked with TI's design tools for the final
  inductor (33 µH) and the 5-20 V input range.
* eFuse internals (TPS2660 current limit and thermal behaviour).
* ESD/surge on the bus (SMBJ36CA only as a simple diode model).
* Thermal behaviour of the DPAK; the 20 ms firmware limit is an estimate from typical transient thermal impedance.
