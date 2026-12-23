# Can the M5Stack NanoC6 host the core of the UART-bridge port (ESPHome)?

Ticket: #9 — wayfinder research. Verdict up front, sources per claim below.

## Verdict

**Viable with tradeoffs** for the core (two UART hubs @ 115200 + HA/MQTT), with a comfortable
GPIO answer and two real constraints: RAM-bound history storage and no first-class board entry.

**GPIO bottom line: yes, ≥4 free GPIOs — 7 truly free, non-strapping pins.**
From the M5Stack schematic, these SoC pins are bonded on the ESP32-C6FH4 and have **no
onboard connection at all**: GPIO0, GPIO4, GPIO5, GPIO6, GPIO14, GPIO15, GPIO18, GPIO21,
GPIO22, GPIO23 (10 pins). Of those, GPIO4, GPIO5 and GPIO15 are strapping pins (ESPHome's
C6 pin spec: strapping = {4, 5, 8, 9, 15}), so the clean set is **GPIO0, GPIO6, GPIO14,
GPIO18, GPIO21, GPIO22, GPIO23 = 7 pins** — comfortably ≥4 for two UART hubs (e.g. UART1 =
TX GPIO14 / RX GPIO18, UART2/LP = TX GPIO21 / RX GPIO22). GPIO1/GPIO2 (Grove) can be added
if the Grove port goes unused; GPIO16/17 (U0TXD/U0RXD) are also usable as plain pins since
the logger does not need them (see next section).

## 1. UART controllers and logger placement

- ESP32-C6 has **three** UART interfaces: UART0, UART1 and the LP UART.
  Sources: Espressif ESP32-C6 datasheet ("three UART interfaces, i.e. UART0, UART1 and
  LP UART"); ESPHome docs, `esp32` component variant page (C6: "UART: 3").
- ESPHome's **default logger on ESP32-C6 is `USB_SERIAL_JTAG`** — confirmed twice:
  - ESPHome docs, `logger` component, "Default Hardware Interfaces": ESP32-C6 → `USB_SERIAL_JTAG`
    (USB pins 12/13 per the docs' default-pin table).
  - ESPHome 2026.12.2 source, `components/logger/__init__.py`, `cv.SplitDefault(CONF_HARDWARE_UART,
    … esp32_c6=USB_SERIAL_JTAG …)`.
  → The default logger config **frees all hardware UARTs**. Even if the logger were moved to
  UART0, two more hardware UARTs would remain; and UART0's default pins (16/17) are then free
  anyway.
- ESPHome's `uart:` component (ESP-IDF backend) **auto-assigns free hardware UARTs**
  (`next_uart_num` walks up to `SOC_UART_NUM`, `uart_component_esp_idf.cpp`), and any GPIO can
  be routed to any UART via the GPIO matrix — so two `uart:` buses with pins chosen from the
  free set above need no manual UART-number juggling.
- 115200 baud is trivial for all three controllers; no constraint here.

## 2. NanoC6 GPIO availability (schematic)

Read from the official schematic
([Sch_M5NanoC6_v0.0.1.pdf](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/505/Sch_M5NanoC6_v0.0.1.pdf))
and the M5Stack docs page:

| Pin(s) | Onboard use | Free for UART? |
| --- | --- | --- |
| GPIO1, GPIO2 | Grove HY2.0-4P | only if Grove unused |
| GPIO3 | IR LED | no |
| GPIO7 | blue LED | no |
| GPIO8 | pull-up only; strapping | avoid (strapping) |
| GPIO9 | button (pull-up + S1 to GND); strapping | no (button shorts to GND; strapping) |
| GPIO12, GPIO13 | USB D−/D+ (USB-Serial-JTAG) | no — reserved for flash/monitor |
| GPIO16, GPIO17 | U0TXD/U0RXD nets | yes as plain GPIOs (logger doesn't need them by default; ROM bootloader prints there regardless) |
| GPIO19 | RGB power enable (RGBPWR) | no (High = WS2812 powered) |
| GPIO20 | WS2812 data | no |
| GPIO0, GPIO4, GPIO5, GPIO6, GPIO14, GPIO15, GPIO18, GPIO21, GPIO22, GPIO23 | **no connection on schematic** | GPIO0/6/14/18/21/22/23 cleanly; GPIO4/5/15 strapping |

Package notes:
- ESP32-C6**FH4** = 4 MB **in-package** flash (QFN32/QFN40 module), which is why the schematic
  shows no external flash chip and why flash pins GPIO24–30 are not bonded out (ESPHome C6 pin
  spec maps 24–30 to SPICS0/SPIQ/SPIWP/VDD_SPI/SPIHD/SPICLK/SPID; ESPHome `max_pin=30` is the
  chip's limit, not this board's).
- The ticket's assumption "USB likely G12/G13" is confirmed by the schematic (USB_D_N=GPIO12,
  USB_D_P=GPIO13), matching ESPHome's logger default-pin table (12/13).

## 3. ESPHome board support

- There is **no `m5stack-nanoc6` board** in ESPHome 2026.12.2 (checked installed package:
  `components/esp32/boards.py` has M5Stack Atom/Core2/Fire/etc. but no NanoC6; `esphome config`
  with `board: m5stack-nanoc6` fails with "This board is unknown").
- Workable paths (both verified with `esphome config` on 2026.12.2):
  1. `board: esp32-c6-devkitc-1` (exists in the board list) — the board key is informational
     only; pins are set explicitly in YAML anyway.
  2. `board: m5stack-nanoc6` + `variant: ESP32C6` — accepted with a warning
     ("This board is unknown; the specified variant 'ESP32C6' will be used").
- Consequence: no board-supplied pin defaults; all pins (UART, button GPIO9, RGB GPIO20/GPIO19,
  IR GPIO3) must be declared manually. Minor, mechanical.

## 4. No-PSRAM / 4 MB flash / RISC-V consequences

- ESP32-C6: **512 KB SRAM + 16 KB LP SRAM, no PSRAM interface at all**; 4 MB flash (in-package
  on the FH4). Espressif product/datasheet; ESPHome docs C6 variant page.
- **24 h @ 1 Hz history ring (~1 MB) does not fit in RAM.** Even at ~12 bytes/sample it is
  larger than the entire SRAM budget shared with WiFi, BLE and the app. Options: downsample or
  shorten the ring (RAM-cheap at these sizes: e.g. 2 h @ 1 Hz ≈ 43 KB of raw samples), keep
  history HA-side (recorder), or write to flash with wear in mind. This is the biggest design
  change vs a PSRAM board.
- Shot/extract curves: tens of points — trivially small, no concern.
- **BLE scale client**: `ble_client` runs on ESP32-class chips incl. C6 (BLE 5.0), but ESPHome
  docs warn: "The BLE software stack on the ESP32 consumes a significant amount of RAM … Crashes
  are likely to occur if you include too many additional components." On C6 that warning +
  WiFi + web_server is the tightest combination; keep `max_connections` low (docs recommend ≤5).
- **web_server heap**: also RAM-hungry; on a 512 KB chip with WiFi+BLE coexisting, expect a few
  tens of KB free heap. Usable for occasional OTA/UI, but measure — this is the first thing to
  cut if memory gets tight.
- **4 MB flash / OTA**: a config with BLE client + web_server + API + MQTT will be sizeable;
  verify the compiled binary against the default 4 MB partition layout (dual-OTA slots) before
  committing to OTA updates — worst case, single-app partition or drop web_server.
- Known chip caveat: some ESP32-C6 **rev v0.2** chips have a system-timer hardware fault
  (clock jumps; ESPHome docs warning, esp-idf#19036); workaround `wifi: output_power: 15dB`.
  Check the revision at boot.

## 5. WiFi vs Ethernet

ESP32-C6 has **no Ethernet** (ESPHome docs: "Ethernet: None built-in"). For this bridge the
network side is simply WiFi; nothing ESPHome-side distinguishes priorities — `mqtt:`/`api:` ride
on the single WiFi interface. Nothing to decide here.

## Summary table

| Requirement | NanoC6 answer |
| --- | --- |
| 2× UART @ 115200 (4 GPIO) | ✅ 3 UART controllers, logger defaults to USB-Serial-JTAG, 7 free non-strapping GPIOs |
| HA/MQTT over WiFi | ✅ native |
| BLE scale client | ⚠️ works, RAM-hungry — budget carefully |
| Custom web UI | ⚠️ works, heap-tight on 512 KB SRAM |
| 1 MB history ring | ❌ not in RAM — redesign (shorter ring / HA-side / flash) |
| First-class ESPHome board | ❌ none — use `esp32-c6-devkitc-1` |

**Bottom line: the core is viable; the 1 MB RAM history assumption and the BLE+web_server RAM
budget are the tradeoffs to resolve during the port.**