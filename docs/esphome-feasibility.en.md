# ESPHome port of the Duo bridge — feasibility verdict

> English version (repo default is German; a German edition can follow).
> Date: 2026-12-23 · Result of wayfinder map [#2](https://github.com/hcrohland/bezzera-duo-protocol/issues/2) · Decision record: [ADR 0001](adr/0001-esphome-port-go.md)

## Verdict

**GO.** Porting `duo_bridge` (Arduino/ESP32) to ESPHome is feasible. The hard core —
Mini DGUS sniffing and injection on the CN6 line — is expressible with **one** custom
external component, verified at desk scope (compiles against ESPHome 2026.12.2; the frame
parser decodes 3,496 real captured frames). Everything user-facing moves to Home Assistant.
Primary board: **M5Stack AtomS3 Lite**. The mainboard stays master; the bridge only sits
in the line.

## What was investigated

The Arduino bridge (`bridge/duo_bridge`, ~6,300 LOC) would be replaced by ESPHome firmware.
Motivations, in priority order: Home Assistant integration; maintainability; broader
hardware support; community distribution of the external component.

## Findings (sourced)

| Question | Answer | Source |
|---|---|---|
| ESPHome baseline | **2026.12.x** (floor 2026.12.0 for `PayloadLengthU16BE` + `uart.claim_exclusive`); rx_buffer_size 512–1024, `tx_buffer_size` must be set | [ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/3), `docs/research/esphome-baseline.md` on branch `research/esphome-baseline` |
| Sniff + inject in one component? | **Yes** — one component owns both UART hubs; the desk probe compiles and the frame sync decoded 3,496 real frames from `captures/` | [ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/4), prototype branch `probe/duo-probe` |
| NanoC6 as target? | Viable with tradeoffs (7 free GPIOs, no PSRAM) — superseded by the driver's AtomS3 Lite pick | [ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/9), `docs/research/nanoc6-feasibility.md` on branch `research/nanoc6-feasibility` |
| Extras (scale, schedule, Matter, …) | Facts gathered; calls below | [ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/6), `docs/research/extras-facts.md` on branch `research/extras-facts` |

## Architecture (locked — [core architecture ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/5))

- **One** external component (`components/duo_bridge/`, consumed via `github://…@<tag>` with
  `refresh: never`) owns **both** UART hubs (display side + mainboard side of the halved
  CN6 line) and does relay, sniffing, Override injection, and own-request filtering in C++.
- **Emulation: mode 0 only** (pass-through) + keypress/register injection — the
  machine-tested behavior. The Arduino bridge's emulation modes 1/2 (full display
  emulation, hybrid splice) were never machine-tested and port later only if the parity
  path demands them.
- **Native ESPHome entities** for all 19 states (temps, pressure, alarms, counters,
  events) — native API and MQTT discovery come free.
- **No firmware UI**: the display replica becomes an HA dashboard; the physical DWIN panel
  keeps working unchanged (pass-through is transparent to the machine and panel).
- **Board**: AtomS3 Lite primary (ESP32-S3FN8: dual-core, 8 MB flash, no PSRAM, 6 free
  GPIOs); NanoC6 and the Waveshare S3-ETH as documented second targets. No ESPHome board
  entry for the M5 boards — generic board + `variant` + manual pins (validated).

## Per-extra calls ([verdict ticket](https://github.com/hcrohland/bezzera-duo-protocol/issues/7))

| Feature | Call |
|---|---|
| Schedule / iCal | HA automations; iCal via HA's native calendar integration (the firmware-side RRULE gap closes itself) |
| Notifications | HA `notify` services (ntfy, Telegram, "machine ready") |
| Matter | HA's Matter bridge exposes the entities; the firmware never speaks Matter |
| Shot log / curves | HA recorder + companion dashboard; no firmware storage, no PSRAM problem |
| Web UI / SPA | Dropped (see above) |
| BLE scale | **Ruled out of the port** — stays an Arduino-bridge feature; post-archive it rides HA's Bluetooth stack or a side board |

## Migration

**Big switch**: build the port to feature parity, then swap in one go. The Arduino bridge
stays fully working until switch day; the BLE scale is the one feature consciously not
carried across.

## Open after this map

- **Hardware run**: desk verification answers bus ownership and parsing, not latency and
  watchdog behavior on the real line (Arduino reference: 57 ms keypress → machine start).
  Planned as a fresh effort; ruled out of this map (no real-machine testing here).
- **Building the component** itself — this map delivers decisions, not code.

## Source of truth

Every decision lives in its ticket (resolution comment + close); this file only links.
Raw research findings sit on the throwaway `research/*` branches (pushed, never merged);
the desk probe lives on `probe/duo-probe`.