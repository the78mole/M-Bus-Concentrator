# M-Bus test firmware

Small PlatformIO/Arduino firmware to check the TTL-to-M-Bus master module on the
Olimex ESP32-S2-DevKit-Lipo. Wiring as in `hardware/breadboard`:
GPIO12 = TX -> module RXD, GPIO13 = RX <- module TXD, GPIO14 <- OVERLOAD.

## Build and flash

```sh
cd firmware/mbus-test
pio run -t upload
pio device monitor
```

## Console commands (115200 baud)

| Cmd | Action |
|---|---|
| `h` | Force TX high = bus idle (mark). Measure the bus voltage now, expected ~30 V |
| `l` | Force TX low = space. Bus should drop about 12 V |
| `u` | Back to UART mode (2400 8E1, TX idles high) |
| `p` | Toggle a continuous 0x55 pattern |
| `b <baud>` | Change baud rate |
| `n <addr>` | SND_NKE to a primary address, expects `E5` |
| `r <addr>` | REQ_UD2, dumps the response and checks the checksum |
| `s` | Scan primary addresses 0..250 |
| `x` | Swap TX/RX pins (GPIO12 <-> GPIO13) in case the module labels are host-side |
| `o` | Show the OVERLOAD input level |

The RGB LED is green in UART idle, blue while the pattern runs, yellow when TX
is forced, and red after the OVERLOAD input changed.

## Measuring

1. Disconnect all meters.
2. `h`: measure between the two M-Bus pads → mark voltage.
3. `l`: measure again → space voltage (should be ~12 V lower).
4. If the mark voltage is still ~15 V with TX high, VIN (5 V) is too low for the
   module's boost converter; try 12 V.
