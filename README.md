# M-Bus Concentrator

Reads wired M-Bus meters (heat, water, gas, electricity) with an ESP32-S2 and a
cheap TTL-to-M-Bus master module, and shows them in a web UI on your WiFi.

The firmware polls the meters on the bus at a configurable interval and keeps the
latest telegram of each meter. A browser on the same network can scan the bus,
pick the meters to read, look at their values and charts, and update the firmware.
No cloud, no app, no extra server: everything runs on the device.

Typical use: reading the heat meters (e.g. Landis+Gyr Ultraheat) of a heat pump
and its heating circuits in a basement, where the meters only speak wired M-Bus.

## Screenshots

The screenshots show invented demo data. The UI follows the browser's light or
dark mode and language (English and German).

**Meters:** live values of every meter, and charts of the last hour. The browser
collects the chart history, so the device itself stays small.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/bus-dark.png">
  <img alt="Meters tab with a heat meter and its charts" src="docs/images/bus-light.png" width="800">
</picture>

**Bus scan:** finds meters by primary or secondary address, sets new primary
addresses and adds meters to the polling list with one click.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/scan-dark.png">
  <img alt="Bus scan with four meters found" src="docs/images/scan-light.png" width="800">
</picture>

**Overview:** hardware, network and system state, including all access points of
the WiFi network and the load on the M-Bus.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/overview-dark.png">
  <img alt="Overview tab with hardware, network and system state" src="docs/images/overview-light.png" width="800">
</picture>

**Firmware update:** installs a release from GitHub, a firmware from a URL, or an
uploaded file. For a GitHub release the device checks the image against the
release's SHA-256 before it switches to it; for a URL or a file the SHA-256 is
optional.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/update-dark.png">
  <img alt="Firmware update section" src="docs/images/update-light.png" width="800">
</picture>

## Features

- Polls primary or secondary addressed meters at 300, 2400 or 9600 baud.
- Primary and secondary (wildcard) bus scan; setting a meter's primary address.
- Decodes the M-Bus data records (energy, volume, power, flow, temperatures, …).
- REST/JSON API for the readings, e.g. for Home Assistant.
- MQTT publishing in the libmbus JSON format (`mbusmeters/<secondary address>`), drop-in for libmbus-based setups.
- Optional password for the web UI; status and readings can stay public.
- Time from the default gateway or an NTP server.
- Over-the-air update from GitHub releases (SHA-256 checked), a URL or a file upload.
- Status LED for bus traffic, WiFi, overload and updates.

## Repository

| Folder | Content |
|--------|---------|
| [`firmware/mbus-concentrator/`](firmware/mbus-concentrator/README.md) | The firmware (PlatformIO, Arduino-ESP32): build, flash, WiFi setup, REST API |
| [`firmware/mbus-test/`](firmware/mbus-test/) | Small test firmware for the first bus experiments |
| [`hardware/`](hardware/README.md) | Wiring and KiCad schematic for the Olimex ESP32-S2-DevKit-Lipo and the M-Bus module |
| [`docs/screenshots/`](docs/screenshots/) | Mock API and script that render the screenshots above |

## Getting started

1. Wire the board and the M-Bus module as shown in [`hardware/`](hardware/README.md).
2. Flash the factory image of the latest
   [release](https://github.com/the78mole/M-Bus-Concentrator/releases), or build
   the firmware yourself (see the [firmware README](firmware/mbus-concentrator/README.md)).
3. Set up the WiFi over USB with [Improv](https://www.improv-wifi.com/).
4. Open `http://mbus-concentrator.local/`, scan the bus and add your meters.

Releases are built from every push to `main` and numbered by semantic versioning
(see [`release.yml`](.github/workflows/release.yml)).
