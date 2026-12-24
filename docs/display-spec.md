# Display specifications from primary sources

<sup>Written in English (repo convention: German/English pairs; a German twin
was not created for this research note).</sup>

Research against manufacturer and protocol sources, 2026-12-23. Covers the
DWIN display module, the naming convention, the serial protocol, the touch
controller and the LCD panel behind it. Overview in [`stand.en.md`](stand.en.md),
part list in [`bauteile.md`](bauteile.md).

Evidence vocabulary as in [`bauteile.md`](bauteile.md): **✅ belegt** = confirmed
by a primary source (manufacturer doc, kernel source, official page);
**💡 vermutet** = own assessment, to be checked on the part.

Sources that were dead or blocked during this research: the data-modul.com
LQ035NC111 PDF (HTTP 403) and the ManualLib PDF download (Cloudflare). For the
panel, the official Innolux spec was read in a mirror; for the Mini DGUS
datasheet only the mirror's extracted spec table was available. Flagged where
it matters.

---

## 1. DWIN DMT32240M035 module

The exact type `DMT32240M035_07WTZ4` is not published anywhere (Z-suffix =
ODM, see §2). DWIN's current web shop no longer lists the DMT32240M035 at all;
the 3.5" COF pages now carry T5L0-based DGUS II models (DMG32240F035,
DMG48320F035). The closest published sibling with an extracted datasheet is
the **DM T32240M035_03W** (Chinese, 4 pages, DWIN document mirrored at
[ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)),
corroborated by DWIN's own B2B listing for the
[DMT32240M035_03W](https://www.tradekey.com/product-free/3-5-Inches-320x240-Consuming-Mini-Lcd-Module-Touch-Optional-5700224.html)
("Mini DGUS Series", Beijing DWIN Technology).

| Item | DMT32240M035_03W (datasheet) | Repo claim / measurement | |
|---|---|---|---|
| Resolution | 320×240, rotatable to 240×320 | 320×240 | ✅ match ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| Color | 65K (16-bit, 5R6G5B) | 65K per naming "T" | ✅ match |
| Viewing area | 73.2 × 55.6 mm | — | ✅ ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| Supply voltage | 3.3–6.0 V, recommended 5 V 0.5 A DC | "3,3–6 V (empfohlen 5 V, 0,5 A)"; module printed "5V ONLY" | ✅ match ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/), [TradeKey/DWIN](https://www.tradekey.com/product-free/3-5-Inches-320x240-Consuming-Mini-Lcd-Module-Touch-Optional-5700224.html)) |
| UART | 8N1, 3.3 V TTL/CMOS, 1200–691200 baud standard | 115200 8N1 (measured) | ✅ match; 115200 is inside the standard range ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| Brightness | 64 levels (N and T variants) | 64 levels | ✅ match |
| Temperature | working −20…70 °C, storage −30…70 °C, 10–90 % RH | "W = extended temp" | ✅ ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| Dimensions | 93.0 × 70.1 mm, 10.9 mm (N) / 11.9 mm (T) thick; 56 g / 68 g | — | ✅ ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| SD slot | yes, FAT32 micro SD/TF | not present on the Duo module (visible in photos) | ✅ spec, variant difference (Z4 ODM) |
| Memory | 32 MB font-library flash, 4 KB variable RAM, refresh 100/200 ms | two TSOP-48 chips | ✅ plausible match ([ManualLib](https://www.manuallib.com/file/dwin-dm-t32240m035-03w-datasheet/)) |
| Mini DGUS feature limits | no CRC checksum, no user-defined baud rate, no DWIN_OS, no SD-card firmware upgrade, no data export, only 2 dynamic curves | no CRC observed | ✅ match — "ohne CRC" is a platform property, not a config choice ([TradeKey/DWIN](https://www.tradekey.com/product-free/3-5-Inches-320x240-Consuming-Mini-Lcd-Module-Touch-Optional-5700224.html)) |

Not found in any accessible source: connector/pad layout of the 03W/07WT
variants, exact TXD output-voltage table for this model (the only TXD/RXD level
tables found, e.g. on [uge-one.com](https://uge-one.com/product/dgus-tft-lcd-module-dwin-dmt32240m035-03wt-3-5-inch-without-frame/),
belong to a 4.3" model and were copy-pasted onto a 32240 product page — not
trustworthy; 💡 the measured +3.2 V idle TXD stands on its own), and anything
Z4-specific.

## 2. Naming convention (official)

From DWIN's [Naming Convention page](https://www.dwin-global.com/naming-convention/),
worked example `DMT10768T080_A2WT`. Applied to `DMT32240M035_07WTZ4`:

| Part | Official meaning | Repo had | |
|---|---|---|---|
| DM | DWIN Smart LCM product line | Smart-LCM | ✅ confirmed |
| T | 65K colors (16-bit); G = 16.7M/262K | 65K | ✅ confirmed |
| 32 / 240 | horizontal / vertical resolution (320 / 240) | 320×240 | ✅ confirmed |
| M | **Application class: M or L = consumer grade** (C commercial, T industrial, K medical, Q automotive, S harsh, F COF, Y beauty) | "M-Serie, Mini DGUS" 💡 | ⚠️ correction — M is the consumer-grade class, not a Mini-DGUS marker. The modules are Mini DGUS by product family, not by this letter |
| 035 | 3.5 inch | 3,5" | ✅ confirmed |
| _0 | attribute code: "0" = basic type (1 = with shell, 2 = analog video, 3 = system products, 4 = digital video/Linux, A = DGUS II kernel) | part of "_07 Hardwarevariante" | ⚠️ refinement — the underscore is followed by two fields |
| 7 | hardware serial number 0–9 (different hardware versions) | "_07 = Hardwarevariante" ✅ | ✅ refined: hardware revision 7 of the basic design. The sibling 03W is hardware revision 3 |
| W | wide working temperature | extended temp | ✅ confirmed |
| T | touch: N = none, TR = resistive, TC = capacitive, **T = "with touch panel"** | "mit Touch (älteres Schema ohne C/R)" | ⚠️ nuance — the current scheme has TC for capacitive; a bare "T" is just "with touch". The official page documents no older scheme, so "older naming" stays 💡. The Duo panel is capacitive (SiS9252) yet carries plain T |
| Z4 | **Z\*\* = ODM product, \*\* = 01–99**; none = standard product | "Kundenversion Nr. 4" 💡 | ✅ scheme confirmed (Z4 = ODM unit no. 4, written without leading zero). That it belongs to Bezzera remains 💡 |

Also documented there: `F*` = extended flash (F0 512 MB, F1 1 GB, F2 2 GB) —
not present in this type number.

## 3. Serial protocol (DGUS / Mini DGUS)

Primary documents (DWIN official, mirrored):
[DGUS Command Demonstration, May 2013](https://papouch.com/data/user-content/old_eshop/files/DIS_DMT48270T043_3WT/dgus-command-demonstration.pdf),
[DGUS 开发指南 2016](https://datasheet.datasheetarchive.com/originals/crawler/dwin.com.cn/e1d8e0b3c8c61b71076cb19ee66973b3.pdf)
(Chinese, official DWIN development guide),
[T5L DGUS II guides](https://ecdn6.globalso.com/upload/p/1355/source/2025-01/T5L_DGUSII-Application-Development-Guide-V2.9-250109.pdf).

- **Frame header is configurable.** The DGUS guide states the factory default
  header is set by CONFIG.TXT registers R3 (high) / RA (low), default `5A A5`;
  any other pair makes the screen only answer to that pair
  ([开发指南](https://datasheet.datasheetarchive.com/originals/crawler/dwin.com.cn/e1d8e0b3c8c61b71076cb19ee66973b3.pdf):
  "DGUS 屏出厂预设通信帧头为 R3=5A，RA=A5"). ✅ So `C6 A5` is **not a DWIN
  variant** — it is the Bezzera project's CONFIG setting, exactly as
  [`versionen.en.md`](versionen.en.md) already concluded from the 2.2/2.1
  display comparison. 💡 Bezzera picked `C6 A5` presumably as a collision guard;
  no source says why.
- **Caveat for replacements:** on the newer DGUS II / T5L platform the header
  is fixed `5A A5` and unchangeable
  ([T5L DGUS II Serial Communication Protocol](https://ecdn6.globalso.com/upload/p/1355/source/2024-11/T5L_DGUSII-Serial-Communication-Protocol1.pdf)).
  A DGUS II screen can never speak `C6 A5`. ✅
- **Command set confirmed** ✅: `0x80` write register (ADR 0x00–0xFF + data,
  answer `4F 4B`), `0x81` read register (ADR + length → data), `0x82` write VP
  (word), `0x83` read VP (ADR + word count → words), `0x84` curve buffer
  ([Command Demonstration](https://papouch.com/data/user-content/old_eshop/files/DIS_DMT48270T043_3WT/dgus-command-demonstration.pdf)).
  Byte length counts command+data; words are big-endian. All match the repo's
  frames.
- **Register `0x00` = version, read-only, 1 byte, BCD**: `0x12` means V1.2
  ([开发指南](https://datasheet.datasheetarchive.com/originals/crawler/dwin.com.cn/e1d8e0b3c8c61b71076cb19ee66973b3.pdf),
  register table 5.1). So the Duo's `0x22` = **DGUS software V2.2 (BCD)** —
  the splash "TFT 2.0" and the register value disagree by design; the register
  is authoritative. Read via `81 00 01` ("Handshaking: read DGUS version" in
  the [Command Demonstration](https://papouch.com/data/user-content/old_eshop/files/DIS_DMT48270T043_3WT/dgus-command-demonstration.pdf)). ✅
- **Other official registers matching repo findings** ([开发指南](https://datasheet.datasheetarchive.com/originals/crawler/dwin.com.cn/e1d8e0b3c8c61b71076cb19ee66973b3.pdf)):
  `0x01` backlight, range 0x00–0x40 = 64 levels ✅ (matches the "64 Helligkeitsstufen");
  `0x02` buzzer time (unit 10 ms); `0x03` PIC_ID page switch; `0x05`–`0x07`
  touch flag/status/position (the repo's `tasten_scan.py` targets ✅);
  `0x20` RTC.
- **LibOP block 0x40–0x48 confirmed** ✅: official register table defines
  `0x40 En_Lib_OP` (write `0x5A` to trigger, auto-cleared after one cycle),
  `0x41 Lib_OP_Mode` (`0xA0` = read library space into variable memory),
  `0x42 Lib_ID` (0x40–0x7F), `0x43 Lib_Address` (3 bytes), `0x46 VP` (2 bytes),
  `0x48 OP_Length` (2 bytes) — exactly the block the repo uses to read the
  flash. Officially it is the font-library read path; the repo's use for
  config/flash dump is a repurposing. 💡
- **CRC**: standard DGUS CRC is configured via R2 in CONFIG.TXT (auto-answer
  after check when R2.4=1); Mini DGUS **does not support CRC at all**
  ([TradeKey/DWIN feature list](https://www.tradekey.com/product-free/3-5-Inches-320x240-Consuming-Mini-Lcd-Module-Touch-Optional-5700224.html)).
  The Duo's "no CRC" is therefore platform-fixed, ✅ consistent with
  [`mainboard.md`](mainboard.md).

## 4. Touch controller SiS9252 (Silicon Integrated Systems)

- **No public datasheet exists** ✅ — confirmed: the URL used in
  [`links.en.md`](links.en.md) (`sis.com/Product_9252_PH.aspx`) now redirects
  to the SiS corporate homepage with no product content
  (<https://www.sis.com/Product_9252_PH.aspx>). SiS lists "Touch Panel IC /
  capacitive touch" only as a product category.
- **Linux driver confirmed** ✅ ([sis,9200-ts DT binding](https://www.kernel.org/doc/Documentation/devicetree/bindings/input/touchscreen/sis%2C9200-ts.yaml),
  [sis_i2c.c](https://github.com/torvalds/linux/blob/master/drivers/input/touchscreen/sis_i2c.c)):
  driver `sis_i2c`, compatible `sis,9200-ts`, "SiS 9200 family I2C multiple
  touch controller", example I²C address `0x5c`, properties `interrupts`
  (required), optional `attn-gpios`, `reset-gpios`, `wakeup-source`. Present in
  kernels 4.8+ ([LKDDb](https://cateee.net/lkddb/web-lkddb/TOUCHSCREEN_SIS_I2C.html)).
  The repo's claims match.
- The 6-pin connector assignment (GND/VDD/SCL/SDA/INT/RST, VDD on pin 6)
  remains 💡 — no source; measure it.

## 5. LCD panel LQ035NC111 (Innolux)

Official spec read via mirror of **Innolux "Final Specification" v2.5,
2017-06-01** ([mirror PDF](https://v6-file.globalso.com/upload/p/7060/file/2026-07/lq035nc111-product-spec-v-1-20170601.pdf);
the data-modul.com link in the repo is currently HTTP 403). Cross-check:
[Panelook](https://www.panelook.com/LQ035NC111_Innolux_3.5_LCM_parameter_1418.html).

| Item | Datasheet | Repo claim | |
|---|---|---|---|
| Size / format | 3.45" diagonal, 320 RGB × 240, a-Si TFT, TN, normally white, transmissive | 3,5" (3,45), TN | ✅ |
| Active area | 70.08 × 52.56 mm | same | ✅ |
| Outline | 76.9 × 63.9 × 3.26 mm, 30 g | — | ✅ |
| Driver | built-in **HX8238-D** (T-CON in panel) | HX8238 | ✅ |
| Interface | Digital 24-bit RGB / SERIAL RGB / CCIR656 / CCIR601, plus SPI (SPENA/SPCLK/SPDAT) for configuration; 54-pin 0.5 mm FPC | digital RGB + SPI, 54-pin | ✅ |
| Logic supply | VCC 3.0–3.6 V (3.3 V), Icc 8.6 mA typ | 3,3 V | ✅ |
| Backlight | WLED, **1 group**, VL 15.9 / 18.6 / 21.3 V (min/typ/max) @ 20 mA, 400/420 mW, no driver in panel | "6 LEDs in Series, ~18–20 V @ 20 mA" 💡 | ✅ refined: datasheet gives one LED string 15.9–21.3 V @ 20 mA; Panelook lists the string as 6S1P |
| Brightness / contrast | 200/300 cd/m² min/typ; CR 300/400 | ~300 cd/m², 400:1 | ✅ |
| View direction | 6 o'clock | — | ✅ new detail |
| Touch pins on FPC | pins 5/6/43/44 = Y1/X1/Y2/X2 (4-wire resistive electrodes) | — | ✅ notable: the panel's native touch option is **resistive**; the Duo's capacitive SiS9252 rides on the separate `CDQ9439-3.5-A` flex, consistent with a CTP overlay added by the module assembler |

**Variants 111 / 121 / 211** (all 3.45", 320×240, AA 70.08 × 52.56, 54-pin
0.5 mm FPC, HX8238 family, 6 o'clock):

- **111**: LCM with WLED backlight, 3.26 mm ([datasheet mirror](https://v6-file.globalso.com/upload/p/7060/file/2026-07/lq035nc111-product-spec-v-1-20170601.pdf)).
- **121**: cell/FOG only, no backlight ([LQ035NC121 spec](https://www.distarltd.com/TFT/2/LQ035NC121.pdf),
  [Panelook](https://www.panelook.com/LQ035NC121_Innolux_3.5_CELL_overview_1420.html)) — same pin table, pins 1–4 floating.
- **211**: LCM with backlight **plus 4-wire resistive touch**, 4.4–4.56 mm
  thick ([LQ035NC211 spec](https://www.panelook.com/upload/202012/LQ035NC211_Ver03_20071126_202012182824.pdf),
  [Panelook](https://www.panelook.com/LQ035NC211_Innolux_3.5_LCM_overview_1422.html)).

✅ The repo's "traded as interchangeable" is true as a dealer claim (e.g.
[tactektouch](https://www.tactektouch.com/product/3-5-innolux-lq035nc111-lq035nc121-lo035nc211-lcd-display-for-replacement),
[DISEA](https://diseamicro.com/3-5-inch-tn-tft-lcd-display-with-resistive-touch-panel-compatible-with-lq035nc211)
sell 211-compatible modules). 💡 But they are not identical: 121 lacks the
backlight, 211 adds a resistive overlay and ~1.2 mm thickness — a drop-in swap
into the Duo module is not documented by any source.

## 6. Firmware register 0x00 and touch configuration (13.bin)

- Register `0x00`: officially documented as read-only BCD version ✅ (see §3).
- **Touch configuration file format** (the repo's `13.bin`): no public DWIN
  document describing a touch/key configuration file was found. DWIN publishes
  the DGUS/DGUS II development guides (variables, registers, Art engine), not
  the on-flash touch-map format. 💡 Nothing to confirm; the repo's own flash
  analysis stays the only source.

## Corrections to existing docs

Not edited here (owned elsewhere); list for the doc owners:

1. [`bauteile.md`](bauteile.md) naming table, **M = "M-Serie, Mini DGUS"
   (vermutet)** → official: **M = consumer-grade application class**; Mini DGUS
   is the product family, not encoded in this letter
   ([dwin-global.com/naming-convention](https://www.dwin-global.com/naming-convention/)).
2. [`bauteile.md`](bauteile.md), **_07 = "Hardwarevariante" (belegt)** → it is
   two official fields: attribute `0` (basic type) + hardware serial `7`
   (hardware revision). Same source.
3. [`bauteile.md`](bauteile.md), **Z4 = "Kundenversion Nr. 4" (vermutet)** →
   the scheme is official: `Z**` = ODM product, `**` = 01–99. The "for
   Bezzera" part stays vermutet. Same source.
4. [`bauteile.md`](bauteile.md), **T = "mit Touch (älteres Schema ohne C/R)"**
   → current official scheme distinguishes TR/TC; plain T officially means only
   "with touch panel". No "older scheme" is published, so that explanation
   should be marked vermutet. Same source.
5. [`links.en.md`](links.en.md) LQ035NC111 PDF link (data-modul.com) →
   currently HTTP 403; working mirror of the official Innolux v2.5 spec:
   <https://v6-file.globalso.com/upload/p/7060/file/2026-07/lq035nc111-product-spec-v-1-20170601.pdf>.
   Also the SiS link now lands on the corporate homepage (no product page any
   more) — keep it, but the claim "no public datasheet" is now doubly true.
6. [`mainboard.md`](mainboard.md) "CRC aus über DWIN-Register R2, Bit 4" →
   consistent with official docs, but note the stronger fact: **Mini DGUS has
   no CRC support at all** ([TradeKey/DWIN](https://www.tradekey.com/product-free/3-5-Inches-320x240-Consuming-Mini-Lcd-Module-Touch-Optional-5700224.html)),
   so it cannot be switched on for this module.
7. No correction needed for the `C6 A5` finding: the official CONFIG mechanism
   (R3/RA, factory default `5A A5`) confirms the repo's conclusion that the
   header is a per-project setting
   ([开发指南](https://datasheet.datasheetarchive.com/originals/crawler/dwin.com.cn/e1d8e0b3c8c61b71076cb19ee66973b3.pdf)).

## Still unknown

- Connector/pad layout and pin functions of DMT32240M035_03W/_07WT (datasheet
  PDF behind Cloudflare; DWIN web page delisted).
- What hardware revision 7 (`_07`) changes electrically vs revision 3 (`_03`).
- Why Bezzera chose frame header `C6 A5`.
- SiS9252 pin-out of the 6-pin ZIF connector, I²C address on this board
  (kernel example: `0x5c`).
- Touch/key configuration file format (`13.bin`).
- Whether the Duo module's SD-slot-less Z4 ODM build differs elsewhere
  (buzzer, RTC) from the published 03WT spec.