# Port the Duo bridge to ESPHome as one bus-owning component, HA-side everything else

We decided (2026-12-23, [verdict](https://github.com/hcrohland/bezzera-duo-protocol/issues/7), full case in [`docs/esphome-feasibility.en.md`](../esphome-feasibility.en.md)) to port `duo_bridge` to ESPHome: one external component owns both UART hubs and does pass-through + injection (mode 0 only), all machine state surfaces as native ESPHome entities, and every user-facing extra (UI, shots, schedule, notifications, Matter) moves to Home Assistant. The desk probe proved bus ownership and frame parsing ([prototype](https://github.com/hcrohland/bezzera-duo-protocol/issues/4)); the AtomS3 Lite is the primary board.

## Considered Options

- **Stay on Arduino** — rejected: ~6,300 LOC single sketch, HA integration via hand-rolled MQTT, no community distribution path.
- **Split components (one per UART hub) with YAML glue** — rejected: byte-level relay/override logic cannot live in YAML; one C++ component mirroring the Arduino `pump()` is the honest shape.
- **Port emulation modes 1/2 (display emulation / hybrid splice)** — rejected for now: never machine-tested even on Arduino; the verdict's parity path may revisit.
- **Firmware web UI (web_server_base port of the SPA)** — rejected: HA dashboards cover it and HA integration is the top motivation.
- **BLE scale in the port** — rejected: fully custom `ble_client` work on a RAM-tight board; rides HA's Bluetooth stack instead.

## Consequences

- The bridge is no longer HA-independent: a dead Home Assistant means a dumb inline sniffer (a minimal fallback YAML is trivial to ship).
- The Arduino bridge is archived at the big switch; the BLE scale is consciously left behind.
- A real-machine hardware run (latency/watchdog on the CN6 line) is still owed before the port can be trusted on the machine — it is a fresh effort, not part of the feasibility map.