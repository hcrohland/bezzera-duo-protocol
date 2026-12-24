<p align="right"><a href="README.md">Deutsch</a> · <b>English</b></p>

# duo_bridge — Bezzera Duo bus bridge (ESPHome external component)

One ESPHome component that owns **both UART hubs of the halved CN6 line** of a
Bezzera Duo / Matrix (display side + mainboard side) and mirrors the Arduino
bridge's `pump()`:

- **transparent relay** in both directions — the mainboard stays master of the
  Mini DGUS line, the physical display keeps working unchanged;
- **frame sniffing** — every frame is decoded (header repair, length, command);
  `frame_log: true` logs each one at debug level, like the Arduino bridge's USB
  protocol output;
- **mode-0 injection** — keypress (Tastencode VP `0x0000`), page, and register
  writes (clock VP `0x002E`), queued with the Arduino `ablauf` delays;
- **own-request filtering** — the bridge's own status polls never reach the
  mainboard;
- **native ESPHome entities** — machine state (boiler temperatures, pressures,
  shot counter, state/alarm texts, on/off) as `sensor`/`text_sensor`/
  `binary_sensor`/`switch`, decoded from the sniffed VP `0x0050` status block
  and kept fresh by a status poll; **events** `on_shot_done`/`on_ready` for
  HA-side notification wiring. No firmware UI: dashboards, automations and
  notifications live in Home Assistant.

## Requirements

- **ESPHome ≥ 2026.12.0** (floor: the component uses `PayloadLengthU16BE` and
  `uart.claim_exclusive`; validated on 2026.12.2). Set
  `esphome: min_version: "2026.12.0"` in your config.
- An ESP32 board with two free UARTs — no ESPHome board entries exist for the
  reference boards; use a generic board + `variant` + the manual pins below.

## Installation

Add the component from GitHub with a **pinned tag** and `refresh: never`, so
the component ref and the ESPHome version are both pinned and the build is
reproducible (no clone needed):

```yaml
external_components:
  - source: github://hcrohland/bezzera-duo-protocol@<tag>   # replace <tag> with the release you pin
    components: [duo_bridge]
    refresh: never
```

`components: [duo_bridge]` pulls in only this component; `refresh: never`
stops ESPHome re-fetching the ref on every build.

## Minimal configuration (AtomS3 Lite wiring)

Complete, copy-pasteable config for the AtomS3 Lite (swap the pins for your
board per the tables below). The empty platform sections are required — the
component's entities register on them. Every entity exists out of the box with
its German default name; rename via e.g. `kaffee_temp: {name: ...}`.

```yaml
esphome:
  name: duo-bridge
  friendly_name: "Bezzera Duo Bridge"
  min_version: "2026.12.0"

esp32:
  board: esp32-s3-devkitc-1
  variant: esp32s3
  flash_size: 8MB

external_components:
  - source: github://hcrohland/bezzera-duo-protocol@<tag>   # replace <tag> with the release you pin
    components: [duo_bridge]
    refresh: never

# One duo_bridge instance owns both hubs — no YAML byte-routing. Buffer sizes
# per the feasibility research: rx 512–1024; tx_buffer_size must be set
# (>=256) or >=128-byte writes block the loop.
uart:
  - id: uart_display
    rx_pin: 5
    tx_pin: 6
    baud_rate: 115200
    rx_buffer_size: 1024
    tx_buffer_size: 256
  - id: uart_mainboard
    rx_pin: 7
    tx_pin: 8
    baud_rate: 115200
    rx_buffer_size: 1024
    tx_buffer_size: 256

duo_bridge:
  display_uart_id: uart_display
  mainboard_uart_id: uart_mainboard
  frame_log: true          # optional: debug-log every decoded frame

sensor:

binary_sensor:

text_sensor:

switch:

button:

number:

logger:
```

Add your own `wifi:`/`ethernet:` + `api:` blocks as usual.

## Pin tables per board

Wiring is the halved CN6 line (cf. `bridge/duo_bridge/duo_bridge.ino`): the
display TXD (yellow, 3.3 V) and the bridge share one UART; the mainboard TX
(white, 4.8 V) **needs a level divider** into the bridge's second UART. The
reference YAMLs in this directory are the source of truth for the pins; the
tables below match them.

### M5Stack AtomS3 Lite — [`atom-s3-lite.yaml`](atom-s3-lite.yaml)

Generic `esp32-s3-devkitc-1` + `variant: esp32s3` + `flash_size: 8MB`. Free
GPIOs: G5–G8, G38, G39.

| UART | Pin | Direction | Signal |
|---|---|---|---|
| `uart_display` | GPIO5 (`rx_pin`) | display → bridge | display TXD (yellow, 3.3 V) |
| `uart_display` | GPIO6 (`tx_pin`) | bridge → mainboard | to mainboard RX |
| `uart_mainboard` | GPIO7 (`rx_pin`) | mainboard → bridge | mainboard TX (white, 4.8 V — divider required) |
| `uart_mainboard` | GPIO8 (`tx_pin`) | bridge → display | to display RXD |

### M5Stack NanoC6 — [`nanoc6.yaml`](nanoc6.yaml)

Generic `esp32-c6-devkitc-1` + `variant: esp32c6` + `flash_size: 4MB`. Free
non-strapping GPIOs (schematic-verified): G0, G6, G14, G18, G21, G22, G23;
G0, G6, G23 stay free after wiring. The logger defaults to USB_SERIAL_JTAG
(USB pins 12/13), so it needs no UART — the hardware UARTs pick any two GPIOs
via the GPIO matrix.

| UART | Pin | Direction | Signal |
|---|---|---|---|
| `uart_display` | GPIO18 (`rx_pin`) | display → bridge | display TXD (yellow, 3.3 V) |
| `uart_display` | GPIO14 (`tx_pin`) | bridge → mainboard | to mainboard RX |
| `uart_mainboard` | GPIO22 (`rx_pin`) | mainboard → bridge | mainboard TX (white, 4.8 V — divider required) |
| `uart_mainboard` | GPIO21 (`tx_pin`) | bridge → display | to display RXD |

Network side is Wi-Fi (no Ethernet on the C6).

### Waveshare ESP32-S3-ETH — [`waveshare-s3-eth.yaml`](waveshare-s3-eth.yaml)

Generic `esp32-s3-devkitc-1` + `variant: esp32s3` + `flash_size: 16MB`. Same
GPIO numbers as the classic ESP32 build ([`docs/pinbelegung.en.md`](../../docs/pinbelegung.en.md)).
The W5500 keeps GPIO9–14 (SPI + CS/IRQ/RST) and the LED GPIO21, so the UART
pins never collide. Ethernet first, Wi-Fi as fallback (`network: priority:` is
required with both stations configured).

| UART | Pin | Direction | Signal |
|---|---|---|---|
| `uart_display` | GPIO15 (`rx_pin`) | display → bridge | display TXD (yellow, 3.3 V) |
| `uart_display` | GPIO16 (`tx_pin`) | bridge → mainboard | to mainboard |
| `uart_mainboard` | GPIO17 (`rx_pin`) | mainboard → bridge | mainboard TX (white, 4.8 V — 10 kΩ series + 20 kΩ to GND divider) |
| `uart_mainboard` | GPIO18 (`tx_pin`) | bridge → display | to display RXD |

## Option reference

Every option carries a doc string in the schema (`Marker.description`, see
`_doc` in `__init__.py`) for schema-doc readers.

| Option | Req. | Default | Description |
|---|---|---|---|
| `id` | no | auto | Component id; exactly one `duo_bridge` instance owns both UART hubs. |
| `display_uart_id` | **yes** | — | `uart:` id on the display side of the halved CN6 line; claimed exclusively. |
| `mainboard_uart_id` | **yes** | — | `uart:` id on the mainboard side; claimed exclusively. |
| `frame_log` | no | `false` | Debug-log every decoded sniffed frame (direction, VP/cmd, payload hex). |
| `status_poll_interval` | no | `5` | Seconds between the bridge's own VP `0x0050` status polls. |
| `on_shot_done` | no | — | Trigger fired when a shot ends (automations, e.g. HA notify). |
| `on_ready` | no | — | Trigger fired when the machine reaches brew temperature (automations). |

### Machine-state entities

Each key creates its entity out of the box (German default name, device class,
icon); `name` renames it. The polling entities also take `update_interval`
(default `5s`) for how often they re-read the machine state; `maschine` has no
`update_interval` (its state follows the line).

| Key | Entity | Default name | Value |
|---|---|---|---|
| `kaffee_temp` | sensor (temperature) | Kaffeekessel | °C |
| `service_temp` | sensor (temperature) | Servicekessel | °C |
| `druck_pumpe` | sensor (pressure) | Pumpendruck | bar |
| `druck_kessel` | sensor (pressure) | Druck Servicekessel | bar |
| `bezuege` | sensor (total increasing) | Bezüge Maschine | shot count |
| `letzter_bezug` | sensor (duration) | Letzter Bezug | s |
| `zustand` | text_sensor | Zustand | machine state text |
| `alarm_text` | text_sensor | Alarmtext | e.g. "Bitte Tank füllen" |
| `alarm` | binary_sensor (problem) | Alarm | alarm active |
| `bereit` | binary_sensor | Bereit | brew temperature reached |
| `bezug_laeuft` | binary_sensor (running) | Bezug läuft | shot in progress |
| `maschine` | switch | Maschine | on/off; toggling injects the start/standby codes (Tastencode 1/0 + page) |

### Deferred: the scale entities (Brew by Weight)

The Arduino `ha_mqtt.h` layer exposes further entities that are conditional on
scale hardware: `gewicht`, `durchfluss`, `letzter_g`, `letzter_s`, `bezuege`
(scale-tracked shot count), `ziel`, `tara`, the `waage` diagnostic text — plus
the `stopp` button (GPIO pulse to the volumetric stop input, used to stop a
shot at target weight). None of them are in this port, **by verdict, not by
omission**: the [port verdict (issue #7)](https://github.com/hcrohland/bezzera-duo-protocol/issues/7)
rules scales out of the firmware ("rides HA's Bluetooth stack instead";
[ADR 0001](../../docs/adr/0001-esphome-port-go.md)), and the
Arduino bridge's only scale sources are BLE and WLAN polling/push — there is
no wired-scale path to map. `bezuege_maschine` (the Technikmenue total, VP
`0x0082`) is **not** scale-dependent and is ported (`bezuege` key above).
The `stopp` button exists only for the scale workflow's auto-stop; it has no
bus VP mapping and would need a new output-pin mechanism — deferred with the
scale set. Wire scales in HA instead (Bluetooth proxy / side board); the
machine-side values arrive as HA entities from there.

### `keypresses` (optional list)

Tastencode injection buttons from the touch configuration. Each entry:

| Key | Req. | Description |
|---|---|---|
| `name` | **yes** | Button name. |
| `code` | **yes** | Tastencode written to VP `0x0000` (0–65535). |
| `page` | no | Follow page written after the code (0–299); omit to write the code only. |

**Code source:** [`docs/tasten.json`](../../docs/tasten.json) — the touch
configuration read from the display flash. Entries with
`"funktion": "Tastencode"` carry the code as `wert` (VP `0x0000`) and the
follow page as `folgeseite`. Example (Spülung, code 8, page 108):

```yaml
duo_bridge:
  keypresses:
    - name: Spuelung
      code: 8
      page: 108
```

### `clock` (optional)

Clock settable from Home Assistant: five numbers (`stunde` 0–23, `minute`
0–59, `tag` 1–31, `monat` 1–12, `jahr` 0–99) plus the **Uhr stellen** button,
which runs the display's "Datum und Uhrzeit" sequence (code 23 → page x57 →
VP `0x002E` → OK). Rename via e.g. `clock: {stunde: {name: ...}}`.

### Events: `on_shot_done` / `on_ready`

Component triggers fired **once per state transition** (spec user story 22 —
parity with the Arduino bridge's `ereignis` MQTT topic):

| Trigger | Fires when | Arduino `ereignis` value |
|---|---|---|
| `on_shot_done` | a shot ends (Ausgabe page x06 left > 1.5 s) | `bezug_fertig` |
| `on_ready` | the machine holds brew temperature for 60 s | `bereit` state |

The firmware only detects; wiring lives in Home Assistant (the component is
`event:`-platform-free by design — 2026.12 exposes component events as
triggers):

```yaml
duo_bridge:
  on_shot_done:
    - homeassistant.event:
        event: esphome.duo_shot_done   # then: HA automation -> ntfy/Telegram
  on_ready:
    - notify:
        - platform: ntfy
          message: "Duo is ready"
```

`bezug_start` and `ziel_erreicht` are not fired: both are scale/flow-based
(Brew by Weight) and deferred with the scale entity set (see below).

## Validate

From the repo root (component consumed locally):

```sh
esphome config components/duo_bridge/atom-s3-lite.yaml
```

The three reference YAMLs pass `esphome config` **and** `esphome compile` in
CI (`.github/workflows/yamls.yml`; config gate: `tests/validate-yamls.sh`,
which skips locally without an ESPHome binary; compile needs the ESP-IDF
toolchain, so it is a CI-only job).