# ESPHome baseline and frame primitives for the duo_bridge port

Research findings for wayfinder ticket #3 ("Pin the ESPHome baseline and frame
primitives"). Researched 2026-12-23 against primary sources: the esphome/esphome
repository at release tags (raw.githubusercontent.com) and the esphome.io docs as
rendered for the current stable release. Every claim below is cited; the prior
exploratory claims were re-verified, and two needed correction (see
[Verdicts](#verdicts-on-prior-claims)).

## TL;DR — recommendation

- **Baseline: ESPHome 2026.12.x — minimum 2026.12.0, target current stable
  2026.12.2** (released 2026-12-20). No unreleased version is required.
- The ticket's prior assumption `uart.claim_exclusive ≥2027.1.0` is **wrong**:
  `claim_exclusive()` shipped in stable **2026.12.0**, and 2027.1.0 does not exist
  yet.
- `FrameReader` itself ships from 2026.11.0, but the `PayloadLengthU16BE`
  length-rule API the port needs is **2026.12.0+** — another reason the floor is
  2026.12.0.
- UART config for the bus-owning bridge: keep `rx_timeout` default (2), raise
  `rx_buffer_size` to 512–1024, and **set `tx_buffer_size`** (e.g. 256–512) or
  writes of ≥128 B block the loop.
- Cadence: slice all work under the 50 ms blocking warning, drain RX every loop
  pass (loop runs at 60 Hz by default), never spin via `set_interval(0)`;
  `HighFrequencyLoopRequester` is available but not needed at 115200 baud.
- Layout: ship the component as `components/duo_bridge/` (with `__init__.py`) at
  this repo root; consume it via a local path or
  `github://hcrohland/bezzera-duo-protocol@<tag>` with `ref:` pinned to a tag and
  `refresh: never`. There is no component API version handshake — pin both sides.

---

## Q1. Release baseline: FrameReader and uart.claim_exclusive

### Release landscape (as of 2026-12-23)

- Latest stable: **2026.12.2**, published 2026-12-20T23:53:06Z,
  `prerelease: false` (GitHub releases API, `repos/esphome/esphome/releases`).
  Prior: 2026.12.1 and 2026.12.0 (both 2026-12-16), 2026.11.3 (2026-12-10),
  2026.11.2 (2026-12-02). Scheme: `YYYY.MINO.PATCH` with `b`-suffixed betas.
- **2027.1.0 does not exist** (no such tag or release); the newest minor line is
  2026.12.x.
- Note: current release tags have **no `v` prefix** (e.g. `2026.12.2`); the `v`
  prefix only appears on old 1.x tags.

### FrameReader — `esphome/core/frame_reader.h`

- Existence per tag (HTTP status of the raw file): **404 at 2026.10.4**,
  **200 at 2026.11.0, 2026.11.3, 2026.12.0, 2026.12.1, 2026.12.2** → first
  shipped in **2026.11.0**. Git history of the file shows the introducing commit
  `26ee6865` (2026-10-26, "[core] Add FrameReader to collect fixed length binary
  frames (#21446)").
- API at 2026.12.2
  ([frame_reader.h](https://github.com/esphome/esphome/blob/2026.12.2/esphome/core/frame_reader.h)):
  `template<size_t N, uint8_t... Header> class FrameReader` — "Collects fixed
  length binary frames of N bytes that start with the header bytes Header…; the
  binary twin of LineReader." Header sync bytes are arbitrary template
  parameters, so **0xC6/0xA5 sync works by passing them as the header bytes**
  (nothing hardcodes those values; the class is protocol-agnostic).
- **`PayloadLengthU16BE` exists only from 2026.12.0**: grep of the raw file gives
  0 hits at 2026.11.0/2026.11.3 (that version is a 67-line fixed-length-only
  FrameReader) and hits at 2026.12.0/1/2, where the file (~396 lines) defines
  `LengthField`, `FrameLengthU8/U16BE/U16LE` and the aliases `PayloadLengthU8 /
  PayloadLengthU16BE / PayloadLengthU16LE` (added by `5952f278`, PR #22884,
  2026-11-25).
- In-tree components to model after: `ld2410`, `seeed_mr60bha2`, `gcja5`, and
  `tests/components/core/frame_reader_test.cpp`.

### uart.claim_exclusive — `esphome/components/uart/__init__.py`

- `def claim_exclusive` count per tag (grep of the raw file): **0 at 2026.11.0
  and 2026.11.3**, **1 at 2026.12.0, 2026.12.1, 2026.12.2** → shipped in stable
  **2026.12.0** (introduced by `e68344a3`, PR #20476, 2026-11-06, "[uart] Share
  uart_tcp's exclusive UART claim"; extended by `63455816`, PR #23985).
- Signature at 2026.12.2 (`__init__.py:971`):
  `claim_exclusive(config, owner, conf_key=CONF_UART_ID)` — "Claim the UART in
  config[conf_key] for owner alone; call it from final validation. Fails on a
  second owner entry for that UART, on another domain that names it by uart_id or
  conf_key (skipped in testing mode) and on a dummy_receiver in its debug."
- Precedent usage in-tree: `cdc_acm_uart` claims its interfaces with it (PR
  #22388). Companion helpers `subtree_references_uart()` and
  `new_uart_component()` also present.
- **The prior claim "≥2027.1.0" is refuted**: 2027.1.0 is unreleased, and the
  method already shipped in 2026.12.0.

**⇒ Minimum baseline for the port: ESPHome 2026.12.0** (both primitives at their
needed level); target 2026.12.2.

---

## Q2. UART buffer adequacy for 115200 Baud C6/A5 bursts and injection

Sources: [esphome.io/components/uart](https://esphome.io/components/uart/)
(rendered for 2026.12.2) and `esphome/components/uart/__init__.py` @ 2026.12.2.

### Defaults and ranges (verified in source)

| Option | Default | Range / notes | Source |
|---|---|---|---|
| `rx_buffer_size` | **256** | any positive int > hardware FIFO length | `__init__.py:478` (`cv.Optional(CONF_RX_BUFFER_SIZE, default=256): cv.validate_bytes`) |
| `rx_timeout` | **2** (ESP32 only) | 0–92; number of bytes used to derive the timeout duration (scales inversely with baud) | `__init__.py:485` (`cv.SplitDefault(CONF_RX_TIMEOUT, esp32=2)`) |
| `rx_full_threshold` | computed ≈10 ms of reception (~114 bytes at 115200) | max 120, ESP32 only | docs + `__init__.py:482-484` |
| `tx_buffer_size` | **unset** | must be > 128 if set; ESP32 only | `__init__.py:479` (no default) |

Docs on `tx_buffer_size`: "When no buffer is set, a write larger than the free
space in the 128-byte hardware FIFO blocks until the excess has gone out on the
wire, which stalls the device at low baud rates." (esphome.io/components/uart)

### Assessment for the duo_bridge workload

- **RX math**: 115200 baud ≈ 11,520 B/s ≈ **~1,152 bytes per 100 ms poll
  period** if the wire were saturated. The ESPHome main loop runs at 60 Hz
  (~16.7 ms/cycle), so worst-case continuous arrival is ~192 B per cycle against
  the 256 B default — **workable only if the bridge drains every pass**; a
  100+ byte frame per 100 ms poll leaves thin margin against the default.
  **Recommendation: raise `rx_buffer_size` to 512–1024** (just RAM). FrameReader
  tolerates byte-at-a-time feeding, so partial drains are not a correctness
  problem, only an overflow-risk question.
- **RX timing**: `rx_timeout` default 2 is fine; delivery is also signalled via
  `rx_full_threshold` (~114 B at 115200). No change needed.
- **TX / injection**: without `tx_buffer_size`, a write exceeding free FIFO
  space **blocks the caller** — i.e. it would stall `loop()`, trip the blocking
  warning, and risk a watchdog reset. For non-blocking injection of frames of
  ~100+ bytes: **set `tx_buffer_size`** (min 129; e.g. 256–512) **or** chunk
  writes into ≤128-byte pieces per loop pass.

---

## Q3. Cooperative main-loop cadence for a bus-owning sniffer component

All from the 2026.12.2 source snapshot.

- **"took a long time" warning — 50 ms threshold, confirmed**:
  `esphome/core/component.h:103` —
  `inline constexpr uint8_t WARN_IF_BLOCKING_OVER_CS = 5U; // 50ms in
  centiseconds`; emitted by `LoopBlockingGuard::warn_blocking` in
  `esphome/core/component.cpp:447` (`"%s took a long time for an operation
  (%" PRIu32 " ms), max is %" PRIu32 " ms"`). Guard logic:
  `esphome/core/application.h:587-634`. Escape hatch for genuinely long work:
  `UnavoidableBlockingScope` (application.h) — "The watchdog is not fed, so pair
  long work with watchdog::WatchdogManager."
- **Watchdog**: blocking too long can reset the device. In-tree evidence:
  `esphome/core/scheduler.cpp:149-160` coerces `set_interval(0)` to 1 ms because
  the item "would always be due, causing Scheduler::call() to spin and starve
  the main loop (WDT reset in the field)"; the uart docs also record a real
  hardware-watchdog reset from TX-interrupt-heavy traffic on ESP8266. The exact
  WDT trip time (ms) was not located in-tree; the 50 ms warning is the
  software-level guardrail.
- **`HighFrequencyLoopRequester`** (`esphome/core/helpers.h:2605`): "Helper
  class to request `loop()` to be called as fast as possible. Usually the
  ESPHome main loop runs at **60 Hz**, sleeping in between invocations of
  `loop()` if necessary." API: `set()/start()/stop()`, refcounted
  (`helpers.cpp:916`); consumed by the app loop
  (`application.h:764`: component phase runs when a wake is pending **or**
  `HighFrequencyLoopRequester::is_high_frequency()`).

### Cadence constraints the duo_bridge component must respect

1. Do all work in `loop()`/scheduler callbacks in small slices; anything >50 ms
   logs the warning and risks a watchdog reset.
2. Drain RX **every** loop pass (UART RX is ISR-fed into the ring buffer, so
   bytes are safe between passes); feed FrameReader byte-by-byte as it arrives —
   never busy-wait for a full frame.
3. Never spin: `set_interval(0)` is coerced to 1 ms with a "WDT reset in the
   field" warning; use the scheduler normally.
4. If byte-level cadence above 60 Hz were genuinely needed, hold a
   `HighFrequencyLoopRequester` while active — **not needed at 115200 baud**,
   where one 60 Hz pass sees ~192 B.
5. TX must stay non-blocking: set `tx_buffer_size` or chunk writes (see Q2).

---

## Q4. External-component source layout for this repo

Sources: [esphome.io/components/external_components](https://esphome.io/components/external_components/)
(rendered for 2026.12.2) and `esphome/components/external_components/__init__.py`,
`esphome/git.py`, `esphome/config_validation.py` @ 2026.12.2.

- **Layout requirement**: a git/local source must contain a **`components/` or
  `esphome/components/`** folder (external_components/__init__.py:86-92 raises
  "Could not find components folder for source…"); each component is a directory
  that is a Python package with **`__init__.py`**. The `esphome/components/`
  form exists to make sharing from a *forked ESPHome repository* easier — for a
  standalone repo like this one, plain **`components/duo_bridge/`** at the repo
  root is the right shape.
- **`source:` forms**: `type: local` + `path:` (bare-string shorthand, relative
  to the config dir); `type: git` + `url:` (`http(s):` remote or `file:` local);
  shorthand **`github://<user>/<repo>[@<branch-or-tag>]`** and
  **`github://pr#<number>`** — confirmed in config_validation.py:3098-3103 and
  the docs. **`git+https://` is not a supported form.**
- **Pinning / refresh**: `ref:` pins a branch or tag; clones are cached in the
  hidden `.esphome/` folder, and different refs are cached independently.
  **`refresh:` is a Time value, default `1day`** — the old
  `always/on_request/on_newer` enum is gone in 2026.12.x. Set `0s` to check every
  time (not recommended below a few minutes) or **`never`** to never update the
  clone ("useful e.g. when `ref` points to a tag"; internal sentinel
  `SOURCE_REFRESH_NEVER = "365250d"`, config_validation.py:2847).
  ⇒ **Practice: `ref:` pinned to a tag + `refresh: never`.**
- **No formal API version handshake**: nothing in the external-component loading
  path checks a component-declared ESPHome version (loader.py's
  `ALIAS_REMOVAL_VERSION` is ESPHome-internal migration bookkeeping, not an
  external contract). Compatibility is **implicit per ESPHome release**: the
  component is validated against the installed ESPHome's Python API and compiles
  against its C++ headers. Pinning the ESPHome version (and the component `ref`)
  is the only compatibility mechanism.

### Suggested consumption for this repo

```yaml
external_components:
  - source: github://hcrohland/bezzera-duo-protocol@<tag>   # or type: local, path: components
    components: [duo_bridge]
    refresh: never
```

with the component living at `components/duo_bridge/__init__.py` (+ `.h`/`.cpp`)
in this repo, and the firmware YAML pinning ESPHome 2026.12.x.

---

## Verdicts on prior claims

| Prior claim | Verdict |
|---|---|
| FrameReader exists ≥2026.11 | **Confirmed** — first shipped 2026.11.0 (404 at 2026.10.4). Nuance: `PayloadLengthU16BE` only from **2026.12.0**; if the port uses it (it does for length-prefixed C6/A5 frames), the effective floor is 2026.12.0. |
| `uart.claim_exclusive` ≥2027.1.0 | **Refuted** — exists since stable **2026.12.0** (2026-12-16); 2027.1.0 is unreleased. |
| Layout must be `components/<name>/` or `esphome/components/<name>/` with `__init__.py` | **Confirmed** (external_components/__init__.py:86-92; docs; loader.py). |
| `github://user/repo@ref` accepted | **Confirmed** (config_validation.py:3098; docs shorthand; `github://pr#N` too; `git+https` not supported). |
| No formal component API version handshake | **Confirmed** — compatibility is implicit per ESPHome release. |
| "took a long time" 50 ms threshold | **Confirmed** (component.h:103 `WARN_IF_BLOCKING_OVER_CS = 5U`; component.cpp:447). |

## Not verified / caveats

- Exact watchdog trip time (ms) for ESP32/ESP8266 hardware WDT not located
  in-tree; only the 50 ms software warning and qualitative WDT-reset references.
- Whether the legacy `refresh: always/on_request/on_newer` enum still parses in
  any 2026.12.x code path was not exhaustively traced; the documented and
  schema-level behaviour is Time-based (`never` = 365250d sentinel).
- ESPHome `dev`-branch (2027.1.0-era) behaviour beyond the release listing was
  not examined.