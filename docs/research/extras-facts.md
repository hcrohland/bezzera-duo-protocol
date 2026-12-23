# Extras-Feasibility Facts for duo_bridge (wayfinder ticket #6)

Facts only, gathered 2026-12-23 against **current ESPHome docs (2026.12.2)** and the
`esphome/esphome` repo at tag `2026.12.2`. No decisions here — the calls are made in the
verdict ticket. Sources are cited inline.

Corrections to the prior exploratory sweep are marked **⚠ CORRECTION**.

---

## 1. `ble_scale` and the five vendor protocols

**⚠ CORRECTION: ESPHome has no `ble_scale` component at all.** It is not in the core
component list (checked `esphome/components/` at tag `2026.12.2`, 892 entries — no
`ble_scale`), it has no docs page (`esphome.io/components/sensor/ble_scale.html` → 404,
not in the current component index), and no external `ble_scale` repo for coffee scales
was findable via GitHub search. The sweep's "covers a limited device list" was wrong;
there is nothing to cover.

What ESPHome *does* have for scales/weight:

- `xiaomi_body_scale`, `xiaomi_miscale`, `xiaomi_miscale2` — Xiaomi Mi Scale protocol
  only, not Acaia/Bookoo/Felicita/Decent
  (https://esphome.io/components/sensor/xiaomi_body_scale/).
- Generic BLE plumbing: `esp32_ble_tracker` + `ble_client` + `ble_client` sensor/text
  sensor platforms (below).

Cost of the five vendor protocols (Acaia old/new, Bookoo, Felicita, Decent — the bespoke
ident/notify/tara/heartbeat byte sequences in `bridge/duo_bridge/waage.h`) via
`ble_client`:

- **Connection management**: `ble_client` connects to one MAC (`mac_address`,
  `auto_connect`), requires `esp32_ble_tracker` for discovery, and logs all discovered
  services/characteristics on connect. **Max 3 simultaneous clients** per ESP32 (ESP32
  BLE stack limitation) — fine for one scale.
  (https://esphome.io/components/ble_client/)
- **Notify/parse**: the `ble_client` *sensor platform* (`type: characteristic`) supports
  `notify: true` and a `lambda` that receives the raw notification bytes as
  `std::vector<uint8_t> x` and returns a float — this maps 1:1 onto the per-protocol
  parsing in `waage.h` (Acaia 13/17-byte, Bookoo `03 0B …`, Felicita ASCII 18-byte,
  Decent `03 CE/CA …`). `on_notify` automation trigger also available.
  (https://esphome.io/components/sensor/ble_client/)
- **Tara/heartbeat writes**: `ble_client.ble_write` action writes an arbitrary byte
  list (static or lambda) to a service/characteristic UUID — covers the fixed
  tara/heartbeat sequences. (https://esphome.io/components/ble_client/#ble-client-ble-write-action)
- **Caveats documented by ESPHome**: the ESP32 BLE stack "consumes a significant amount
  of RAM" and crashes are likely with many extra components; `ble_client`-connected
  devices cannot be simultaneously handled by `esp32_ble_tracker`-based ad-only
  components; device matching in `waage.h` is by advertised *name*, while `ble_client`
  matches by *MAC* — name-based auto-detection of an unknown scale would need custom
  glue (e.g. tracker lambda → `ble_client` config is static per MAC).

**Fact summary**: no ready-made component; all five protocols are implementable as
config + lambdas on `ble_client`, one protocol ≈ one `ble_client` sensor entry with a
parsing lambda + a few `ble_write` actions; the name-based auto-detection and the
5-protocol multiplexer logic would live in lambdas/custom code, not in a component.

---

## 2. Weekday scheduling + idle auto-off + iCal RRULE

Native building blocks (current docs):

- **`time` component** with `on_time` trigger: cron-like syntax with 6 fields
  (seconds…dayofweek), `days_of_week: MON-FRI` etc., step/range/list operators, or a
  full `cron:` expression. This covers weekday scheduling natively. Known caveats:
  DST-skip/duplicate hours are not rescheduled; `L`/`#` cron specials unsupported.
  Time sources: sntp, homeassistant, DS3231/DS1307/…, template.
  (https://esphome.io/components/time/)
- **`switch` component**: `on_turn_on` / `on_turn_off` triggers, `restore_mode`,
  template switch with `turn_on_action`/`turn_off_action` — the native pattern for idle
  auto-off is an automation (`on_turn_on` → `delay`/interval check → `switch.turn_off`);
  there is no built-in "idle timeout" property on switch.
  (https://esphome.io/components/switch/)
- **`number` component** (template platform) for user-settable thresholds like idle
  minutes. (https://esphome.io/components/number/)
- **`datetime` component** for timestamp state. (https://esphome.io/components/datetime/)

**iCal RRULE gap**: ESPHome has **no RRULE/iCalendar parser or component** (nothing
matching rrule/ical/calendar in the current component index). What fetching + expanding
an RRULE would require:

- Fetch: `http_request` component (`http_request.get` with `capture_response: true`,
  response body available as `std::string` in lambdas) — **not** `rest_command`, which
  does not exist in ESPHome (that's a Home Assistant concept; ESPHome's equivalent is
  `http_request`). (https://esphome.io/components/http_request/)
- Expand: no library support — RRULE expansion would have to be hand-written in a
  lambda (painful) or in a small custom component. There is no native scheduler/cron
  component beyond `time.on_time` either.

**Fact summary**: weekday scheduling = native (`time.on_time`); idle auto-off =
automation pattern, no special component; iCal RRULE = fetch via `http_request` +
custom expansion logic (lambda or custom component), no native support.

---

## 3. Custom embedded web UI

`web_server` component (current docs, https://esphome.io/components/web_server/):

- Add-ons on the hosted UI: `css_url` / `js_url` (point at your own CSS/JS),
  `css_include` / `js_include` (local files; served as `/0.css` / `/0.js`). On
  version 2/3 the JS include is loaded as a **module**, so an add-on file can `import`
  further modules by URL and extend the interface while the main script keeps running
  ("Loading Add-on Modules" section). `local: true` embeds the interface in flash
  (~13 KB v2, ~78 KB v3) for offline use — but then `/0.js` add-ons do not load.
- Version 1 is deprecated (removal in 2027.1.0); default is version 2; version 3 is
  HA-styled with entity grouping/sorting.
- Heap note (verbatim): "each connected client uses some memory, so check your device's
  free heap if you combine it with many other features on a memory-constrained board."
  The web server is REST + event-source based and "still uses a good amount of flash".
- `web_server_idf` backend: `DEFAULT_HTTPD_MAX_OPEN_SOCKETS = 7` floor for the client
  limit (`esphome/components/web_server_idf/__init__.py` at 2026.12.2).

**⚠ CORRECTION (partially)**: `web_server_base` is real and is the shared base
(`AsyncStreamResponse` for non-blocking streaming responses exists both in
`web_server_base` (ESPAsyncWebServer/Arduino path) and `web_server_idf`), and custom
handlers register via `WebServerBase::add_handler()` — but `web_server_base` is an
internal component with **no user-facing docs page**, and it is **not ESP32-only**: on
Arduino it uses ESPAsyncWebServer, on ESP32 it uses the ESP-IDF httpd
(`web_server_idf`). Building a fully custom UI on it means writing a custom component
against internal APIs.

Ethernet note (prior-context claim, verified): the `ethernet` component supports W5500
(SPI) on ESP32 — `type: W5500` — yes, supported.
(https://esphome.io/components/ethernet/)

**Fact summary**: three effort tiers — (a) `js_include` add-on module on hosted v2/v3
UI (small, but not usable with `local: true`), (b) full replacement via `css_url`/
`js_url` pointing at own assets, (c) custom component on `web_server_base` internals
(`AsyncStreamResponse`, `add_handler`) — no documented/stable API, ESP32 uses ESP-IDF
httpd with ~7-socket default client budget; per-client heap cost is real and documented.

---

## 4. Matter support status

**ESPHome has no Matter support in any release** as of 2026.12.2 (no `matter` component
in the repo tree at that tag).

Open work visible upstream:

- PR `esphome/esphome#18499` "[matter] added new component matter over wifi and
  ethernet" — **open**, created 2026-08-18, last updated 2026-11-07, labeled
  `too-big`, `has-tests`, `new-component`. Built on Espressif's `esp_matter` managed
  component v1.6.0; Wi-Fi/Ethernet only (no Thread radio); auto-maps 11 entity
  platforms (switch, binary_sensor, sensor, cover, fan, lock, valve, select, button,
  light, climate) to Matter endpoints; bridge + composed topologies; on-network
  commissioning default, opt-in BLE commissioning.
- Feature requests `esphome/feature-requests#1430` (open, 63 comments, active through
  2026-08) and `#2722` (open, lightweight Matter-over-WiFi stack proposal).

**Fact summary**: not supported today; one large open community PR (unmerged,
labeled too-big) plus open feature requests; no committed roadmap date found in the
repo. Anything Matter-shaped is a "wait/watch" item, not a "build on it now" item.

---

## 5. Storage on ESP32-S3: history ring + settings

- **`psram` component**: enables PSRAM; on **ESP32-S3 `mode:` is required** (`quad` for
  2 MB modules, `octal` for 8/16 MB — check the module datasheet); speeds 40/80/120 MHz.
  PSRAM is ESP32-only. (https://esphome.io/components/psram/)
- **`ram_disk` storage platform**: RAM-backed storage device that **uses PSRAM when
  available**, up to 64 MB, volatile (lost on reboot), allocated at boot.
  (https://esphome.io/components/storage/ram_disk/)
- **`preferences` component**: NVS-backed key/value persistence on ESP32;
  `flash_write_interval` (default `1min`) throttles flash writes to protect wear;
  `rtc_storage: true` enables optional RTC-memory-backed preferences on ESP32.
  (https://esphome.io/components/preferences/)
- **Flash layout**: ESPHome auto-generates the partition table from `flash_size`;
  `esp32:` `partitions:` accepts a custom CSV or extra partitions (app partition is
  auto-shrunk to fit). OTA needs the usual dual-app layout, so a custom table must keep
  two app slots. `nvs_cache_in_psram` (esp32 component) can move the NVS page cache to
  PSRAM (~10 KB internal heap saved).
  (https://esphome.io/components/esp32/ — "Partitions", advanced options)

Sizing fact for the 24 h @ 1 Hz ring: 86 400 samples; at 4 bytes/sample ≈ 337 KB —
too big for NVS/`preferences` (key/value store with write throttling, wrong tool for a
ring) and trivial for PSRAM/`ram_disk` (or a plain static array in a custom component /
lambda-managed buffer). Settings (small KV) fit `preferences`/NVS natively.

---

## 6. ntfy and Telegram notifications

**⚠ CORRECTION: ESPHome has no `notify` component and no `rest_command` component.**
Both are Home Assistant concepts. Verified against `esphome/components/` at tag
`2026.12.2` (no `notify/`, no `rest_command/`) and the current docs index (no notify
platforms page; `esphome.io/components/notify/` → 404).

What ESPHome offers today for pushing messages out:

- **`http_request` component** — `http_request.get` / `http_request.post` /
  `http_request.send` (any method incl. PUT) actions; templatable URL, headers, JSON
  body, `capture_response`, `on_response`/`on_error` automations; HTTPS with bundled CA
  certs on ESP32; ESP32 HTTPS connection ≈ 40 kB memory per concurrent request,
  `max_concurrent_requests` 1–4. This covers **ntfy** (HTTP POST/PUT to a topic URL)
  and **Telegram** (HTTPS POST to `api.telegram.org/bot<token>/sendMessage`) with zero
  custom code. (https://esphome.io/components/http_request/)
- **`mqtt.publish` / `mqtt.publish_json` actions** — if a broker is present, publish a
  message and let Home Assistant fan it out to ntfy/Telegram (HA has native
  integrations for both). (https://esphome.io/components/mqtt/)

**Fact summary**: no notify-platform abstraction exists; both services are reachable
today via `http_request` (direct) or `mqtt.publish` (via HA). A "notify" layer would be
custom code wrapping `http_request` calls.

---

## Source index

- ESPHome docs 2026.12.2: `esphome.io/components/{ble_client, sensor/ble_client, time,
  switch, number, datetime, http_request, mqtt, web_server, psram, preferences,
  esp32, ethernet, storage/ram_disk}` (fetched 2026-12-23)
- `esphome/esphome` @ tag `2026.12.2` (component tree, `web_server_base/`,
  `web_server_idf/__init__.py`)
- `esphome/esphome` PR #18499; `esphome/feature-requests` #1430, #2722
- Repo context: `bridge/duo_bridge/waage.h` (five vendor protocols, byte layouts)