# M-Bus concentrator firmware

Firmware for the Olimex ESP32-S2-DevKit-Lipo with a TTL-to-M-Bus master module
(wiring: [`hardware/`](../../hardware/README.md)). It reads M-Bus meters (e.g.
Landis+Gyr heat meters) at a configurable interval and offers a web UI to scan
the bus, pick meters and view their values.

Built with [pioarduino](https://github.com/pioarduino/platform-espressif32)
(PlatformIO with Arduino-ESP32 3.x / ESP-IDF 5).

## Architecture

```mermaid
flowchart LR
    subgraph ESP32-S2
        WEB[web.cpp<br/>WebServer + UI] -- REST/JSON --> APP[app.cpp<br/>state, scan, polling]
        APP -- config --> NVS[(NVS<br/>Preferences)]
        APP --> MBUS[mbus.cpp<br/>UART I/O] --> PROTO[lib/mbus_proto<br/>frames + decoder]
        WIFI[wifi_setup.cpp<br/>.env / NVS / Improv]
    end
    Browser -- HTTP --> WEB
    MBUS -- UART1 2400 8E1 --> MOD[TTL-M-Bus<br/>master module]
    MOD -- M-Bus --> M1[Meter 1]
    MOD -- M-Bus --> M2[Meter n]
    USB[USB serial] -- Improv --> WIFI
```

The M-Bus worker runs as its own FreeRTOS task. It owns the UART and serves
scan requests first, then polls the configured meters whenever the interval has
elapsed or a poll is requested.

```mermaid
sequenceDiagram
    participant W as Worker task
    participant M as Meter
    W->>M: SND_NKE (10 40 A CS 16)
    M-->>W: E5
    W->>M: REQ_UD2, FCB=1 (10 7B A CS 16)
    M-->>W: RSP_UD (68 L L 68 08 A 72 ... 1F CS 16)
    Note over W: DIF 1F = more data follows
    W->>M: REQ_UD2, FCB toggled (10 5B A CS 16)
    M-->>W: RSP_UD (last telegram)
```

## WiFi

```mermaid
flowchart TD
    A[Boot] --> B{dev build and<br/>.env present?}
    B -- yes --> C[Connect with .env credentials]
    B -- no --> D{Credentials in NVS?}
    D -- yes --> E[Connect with stored credentials]
    D -- no --> F[Wait for Improv on USB serial]
    F --> G[Improv sends SSID/password] --> H[Connect, store in NVS]
```

* **Development** (`pio run -e dev`): copy `.env.example` to `.env` (git-ignored)
  and fill in `WIFI_SSID` / `WIFI_PASSWORD`. The values are compiled in.
* **Release** (`pio run -e release`): no credentials in the binary. Configure
  WiFi via [Improv](https://www.improv-wifi.com/) over the USB serial port, e.g.
  with ESP Web Tools in the browser. Improv is active in dev builds too.

After connecting, the device is reachable at `http://mbus-concentrator.local/`
(hostname configurable via `HOSTNAME` in `.env`).

## Build and flash

```sh
cd firmware/mbus-concentrator
cp .env.example .env   # edit
pio run -e dev -t upload
pio device monitor
```

## Tests

The M-Bus decoder lives in [`lib/mbus_proto`](lib/mbus_proto) and the SNTP packet
handling in [`lib/sntp_proto`](lib/sntp_proto), both plain C++17 without Arduino
dependencies. Their unit tests run on the host:

```sh
pio test -e native
```

They use telegrams recorded from a Zenner zelsius (four-telegram readout incl.
24 monthly values) plus synthetic records for BCD, real32, LVAR text, VIF
extension tables (e.g. Landis+Gyr MWh), storage/tariff decoding and broken
frames. CI ([`.github/workflows/firmware.yml`](../../.github/workflows/firmware.yml))
runs the tests and builds the `dev` and `release` firmware on every push and PR.

```mermaid
flowchart LR
    T[test/test_mbus_proto] --> P[lib/mbus_proto<br/>frames + decoder]
    S[src/mbus.cpp<br/>UART I/O] --> P
    TN[test/test_sntp_proto] --> N[lib/sntp_proto<br/>SNTP packets]
    C[src/ntp_client.cpp<br/>UDP + sync task] --> N
```

## Time (SNTP)

A small SNTP client of its own (no lwIP SNTP) sets the clock (time zone CET/CEST).
By default it asks the WiFi default gateway first, because most routers run an
NTP server. If the gateway does not answer within 2 × 1.5 s, it uses the NTP
server from the settings (default `pool.ntp.org`). With the gateway checkbox off,
it asks only that server. After a successful
sync it syncs again every hour; after a failure it retries after 30 s, doubling
up to 15 min. The active server, source, stratum and offset are in
`/api/status` → `ntp` and on the Übersicht tab.

```mermaid
flowchart TD
    W[WiFi connected] --> Q{"Use default<br/>gateway? (setting)"}
    Q -- yes --> G[ask default gateway]
    Q -- no --> F
    G -- answer --> OK[set clock,<br/>next sync in 1 h]
    G -- timeout / invalid --> F["ask NTP server from settings<br/>(default pool.ntp.org)"]
    F -- answer --> OK
    F -- timeout --> R[retry in 30 s … 15 min]
```

## Web UI and REST API

The web UI has three tabs:

* **Übersicht**: hardware, network and system info
* **Bus-Teilnehmer**: one collapsible panel per configured meter with its key
  current values; expanded, it shows a chart per measurement for the last hour
  plus all records and the raw telegrams. The bus scan sits below.
* **Einstellungen**: polling interval, meter list, NTP server, reboot

The device keeps only the latest reading per meter (raw frames, decoded per
request; the board has no PSRAM). The charts are collected in the browser: on
every poll the page stores the current (storage 0) variable values
(temperatures, power, flow, ...; not the monotonic counters like energy or
volume) of each meter, keeps the last hour and persists it in `localStorage`.
Values are only collected while the page is open.

### Live channel (WebSocket)

The page does not poll. One WebSocket per browser (port 81, `src/live.cpp`,
[arduinoWebSockets](https://github.com/Links2004/arduinoWebSockets)) pushes the
status and the log; all open tabs share it through a SharedWorker (`/ws.js`), so
the device keeps one socket per browser (browsers without SharedWorker open one per
tab). A status with a new `seq` makes the page fetch `/api/readings`, which feeds
the charts; the readings stay on REST because one full set is ~15 kB of JSON. If
the socket is down, the page falls back to polling `/api/status` and `/api/log`
and reconnects with backoff. With a password set, the browser first gets a
one-time ticket from `/api/live` (Basic Auth does not reach a WebSocket on another
port).

### Log messages about a busy loop

The web server, the WebSocket server, WiFi and the LED share one Arduino loop, and
the HTTP server is synchronous. When one pass takes longer than 0.5 s the log says
`loop: <part> blocked <n> ms` (`http`, `live` or `wifi`). Requests slower than
0.5 s are logged as `web: < GET /path <n> ms`. A `loop: http blocked` without such a
line comes from a connection that never finished its request: the server waits up to
5 s per header line, which browsers can cause with speculative or stale connections
right after a restart. The WebSocket server waits at most 1.5 s
(`WEBSOCKETS_TCP_TIMEOUT`).

### Languages

The web UI is German and English. It follows the browser language when it is one
of these and falls back to English; *Einstellungen → Gerät → Sprache* overrides it
per browser. All texts live in the table `L` in `src/web_ui.h` (static elements
carry `data-t`/`data-th`/`data-tp` keys); another language is one more entry there.

### Firmware update (OTA) and flash layout

`partitions.csv` (4 MB): two OTA app slots of 1.75 MB, `nvs` (WiFi, system,
password) and an own NVS partition `config` (64 kB) for the settings, one entry
per meter. `nvs` and `otadata` sit where the Arduino default table has them, so
the first USB flash with the new table keeps WiFi and moves the old settings
into `config` automatically. After that, updates go over the network:

* Web UI: *Einstellungen → Firmware-Update*, select `firmware.bin`.
* GitHub releases: the settings list the releases of this repository (newest
  first, latest preselected). The browser downloads the image from GitHub Pages
  (`https://the78mole.github.io/M-Bus-Concentrator/fw/<asset>.bin`) and uploads
  it to the device like a file; the device checks it against the SHA-256 GitHub
  publishes for the release asset and keeps the old firmware on a mismatch.
  Why not directly: release assets come without CORS headers (the browser may not
  read them), and the ESP32-S2 without PSRAM has too little RAM for TLS next to
  the web server. So after every release change `.github/workflows/pages.yml`
  redeploys GitHub Pages (source: GitHub Actions) with the images of all releases
  (triggered via `workflow_run`, so it only runs once it is on the default branch). Every push to `main` is
  a release (`.github/workflows/release.yml`; when several pushes arrive while a
  release builds, only the newest is published, the numbering still counts all); the version comes from the commit
  messages via `paulhatch/semantic-version`: each commit bumps the patch level,
  `feat:`/`fix:`/`refactor:`/`perf:` (optionally with a scope) the minor level, any
  type with `!` (`feat!:`, `fix(ota)!:`) the major level. The firmware gets the
  version through `FW_VERSION` (`scripts/version.py`, else `git describe`). A new build
  takes a few minutes to appear on Pages.
* Test builds: every pull request from this repository is published as
  pre-release `pr-<number>` (`.github/workflows/pr-firmware.yml`, removed when
  the PR closes, also from Pages); tick "Testversionen anzeigen" to list it. The
  build is named and versioned `pr-<number>-<commits in the PR>` (e.g. `pr-10-3`),
  so each push to the PR shows up as a new number.
* Any URL, with an optional SHA-256: `http://…` (e.g. `python -m http.server` in
  `.pio/build/dev` on the LAN) is downloaded by the device itself (polling pauses
  meanwhile); `https://…` is downloaded by the browser, so that server must send
  CORS headers.
* PlatformIO: `WEB_PASSWORD=… pio run -e ota -t upload` (uploads to
  `mbus-concentrator.local`; the password only if one is set).

A broken or incomplete image is rejected and the running firmware stays active.

### Web UI password

Optional HTTP Basic Auth (user `admin`) for the UI and the whole API, set under
*Einstellungen → Zugangsschutz*. Only a salted SHA-256 hash is stored in NVS.
`/api/status` and `/api/readings` can be left readable without password (for
Home Assistant). Forgotten password: hold the BOOT button for 5 s. Dev builds
take an initial password from `WEB_PASSWORD` in `.env` while none is stored.
The connection is plain HTTP, so the password can be sniffed on the WLAN.

| Method | Path | Purpose |
|---|---|---|
| GET | `/` | Web UI |
| GET | `/api/status` | uptime, overload, scan/poll state, seconds until next poll, time and NTP state |
| GET | `/api/info` | WiFi details |
| GET | `/api/readings` | last telegram per configured meter; only the raw frames are kept in RAM and decoded per request, sent chunked one meter at a time |
| GET | `/api/log?since=<offset>` | log text after byte offset `since` from a ~6 kB RAM ring buffer (`next`, `lost`, `text`); fallback for the Log tab when the live channel is down. Everything the firmware writes to the serial port also lands there |
| GET | `/api/live` | where to open the live WebSocket: `{"port":81}`, plus a one-time `ticket` (valid 30 s) while a password is set |
| WS | port 81, `/?t=<ticket>` | live channel (WebSocket, same scheme as the page): pushes `hello` (boot id), `status` (right after each meter read, scan or overload change, otherwise every 10 s; the UI counts uptime and the next-poll countdown down locally in between) and `log` (new log text, batched every 250 ms). At most 3 browsers at once |
| POST | `/api/poll` | poll all meters now |
| POST | `/api/ota` | multipart upload of `firmware.bin` into the inactive OTA slot, reboots on success; optional `?sha256=<hex or sha256:hex>`: the image must match |
| POST | `/api/ota/url` | `{"url":"http://…","sha256":"…"}`: device downloads and installs the firmware (plain HTTP only; `sha256` optional) |
| GET | `/api/ota/url` | download state: `state` (idle/download/done/error), `done`, `total`, `error` |
| GET | `/api/mqtt` | MQTT settings (without the password: `hasPassword`) and connection state |
| POST | `/api/mqtt` | changes MQTT settings: any of `enabled`, `host`, `port`, `user`, `password` (empty keeps it), `clientId`, `baseTopic`, `retain`, `discovery`, `discoveryPrefix` |
| POST | `/api/auth` | `{"password":"…"}` sets the web UI password (empty = no protection), `{"publicRead":true}` leaves status/readings readable without it |
| GET | `/api/wifi/aps` | APs with the configured SSID from the last scan (BSSID, channel, RSSI, connected) |
| POST | `/api/wifi/aps` | scan for APs in the background (~2–3 s, briefly disturbs WiFi) |
| POST | `/api/wifi/reconnect` | reconnect, picking the strongest AP of the SSID |
| POST | `/api/ntp/sync` | sync the clock now |
| GET/POST | `/api/scan` | scan state / start scan `{"from":0,"to":250,"bauds":[2400]}` or secondary scan `{"mode":"secondary","baud":2400}` |
| GET/POST | `/api/setaddress` | write a new primary address `{"secondary":"71748504A7320704","address":5,"baud":2400}`, then poll GET for the result |
| POST | `/api/scan/stop` | abort scan |
| GET/POST | `/api/config` | `{"interval":900,"ntpGateway":true,"ntp":"pool.ntp.org","meters":[{"name","address","baud"}]}` |
| POST | `/api/reboot` | restart |

### Secondary addressing

Meters can be configured by primary address or by secondary address (16 hex
characters as in libmbus: ID, manufacturer, version, medium, e.g.
`71748504A7320704`). A secondary meter is read by selecting it (SND_UD, CI 0x52,
to address 253) and sending REQ_UD2 to 253; afterwards it is deselected.

The secondary scan narrows the ID down digit by digit with wildcards: a clean E5
plus a valid telegram means one meter, anything garbled means several meters, so
the next digit is searched. In the result list each meter shows its current
primary address; **Setzen** writes a new one (EN 13757-3: SND_UD, CI 0x51,
DIF 01, VIF 7A) and verifies it by reading the meter at the new address.
Addresses already used by another found meter are refused.

Primary address 254 is the broadcast address: it works when exactly one meter
is connected. With several meters, each needs its own primary address.

## MQTT

After every successful read the device publishes the meter to
`<base topic>/<secondary address>` (default base `mbusmeters`), in the JSON that
libmbus-based setups publish: libmbus' XML converted to JSON, every value a string,
values unscaled with the scale in the unit text (`"Flow temperature (1e-1 deg C)"`),
XML entities kept (`"Landis &amp; Gyr Ultraheat T230"`), pretty-printed with two
spaces. `lib/mbus_proto/src/libmbus_fmt.cpp` ports the libmbus record split and its
unit, value and function strings; `test/test_libmbus` checks the output byte for byte
against a message of such a setup. Existing consumers (e.g. Home Assistant template
sensors on `mbusmeters/<secondary address>`) keep working when the old reader is
switched off.

| Topic | Payload |
|---|---|
| `<base>/<secondary address>` | the reading (not retained unless "Retain" is ticked) |
| `<client id>/status` | `online` / `offline` (last will, retained) |
| `<client id>/cmd/poll` | any message polls all meters right away |

The client runs in its own task, so a slow or unreachable broker never blocks the web
server; it reconnects with backoff (5 s up to 5 min). Payloads (5-15 kB) are streamed
in 512-byte chunks instead of being built in RAM. Plain TCP only: a TLS session needs
about 40 kB RAM, which this board does not have to spare. Settings are in the web UI
(Settings, MQTT); dev builds take `MQTT_*` from `.env` as defaults until settings are
saved on the device. The password is write-only in the API.

### Home Assistant discovery

With "Home Assistant discovery" ticked (default on, prefix `homeassistant`), the device
announces itself and every meter as retained MQTT discovery configs:

| Config topic | Entity |
|---|---|
| `<prefix>/binary_sensor/mbus_concentrator_<client id>/status/config` | concentrator connectivity (from `<client id>/status`) |
| `<prefix>/sensor/mbus_<secondary address>/<key>/config` | one sensor per measured value of a meter |

Each meter becomes its own device (name from the web UI, manufacturer, model and
serial number from the telegram) linked to the concentrator via `via_device`. Keys are
picked from the instantaneous, storage-0, untariffed records of the telegram:
`energy` (kWh, or `energy_gj` for GJ meters), `volume`, `power`, `flow`, `flow_temp`,
`return_temp`, `ext_temp`, `temp_diff` and `pressure`. The state topic is the reading
topic itself; a value template picks the record by its unit text and applies the
scale (e.g. `* 0.1` for `1e-1 deg C`), so the payload stays unchanged for existing
libmbus consumers. Configs are sent once per connection, and again when a meter's
name or its set of values changes; a failed announcement is retried every 30 s.
Switching discovery off, or changing its prefix or the client id, publishes empty
configs for the concentrator and the meters known at that moment, so HA removes them.
A meter deleted from the configuration keeps its HA device until you delete it in HA.
`lib/mbus_proto/src/ha_entities.cpp` holds the mapping table.

## LED

| Colour | Meaning |
|---|---|
| green | WiFi connected, bus ok |
| yellow | no WiFi |
| red | OVERLOAD from the M-Bus module (bus short or too many loads) |
| blue, flickering | bytes are sent or received on the M-Bus (overrides green/yellow) |
| red/blue/green, rolling | firmware update in progress (upload or download; overrides everything) |

## Bus duty cycle

Every complete poll run (all configured meters in a row) is timed. The status
page shows the average of the last 10 runs, the last run and the resulting bus
duty cycle `average run time / polling interval`, e.g. 2 s per run at a 60 s
interval = 3.3 %. Scans and address changes are not counted. `/api/status`
carries the values as `bus: {lastRunMs, avgRunMs, runs, dutyPct}`.
