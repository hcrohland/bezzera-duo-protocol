<p align="right"><b>Deutsch</b> · <a href="README.en.md">English</a></p>

# duo_bridge — Bezzera-Duo-Busbrücke (ESPHome-External-Komponente)

Eine ESPHome-Komponente, die **beide UART-Schnittstellen der geteilten
CN6-Leitung** einer Bezzera Duo / Matrix (Display-Seite + Mainboard-Seite)
steuert und die `pump()`-Funktion der Arduino-Bridge nachbildet:

- **transparentes Relay** in beide Richtungen — das Mainboard bleibt der Chef
  der Mini-DGUS-Leitung, das physische Display funktioniert unverändert weiter;
- **Rahmen-Sniffing** — jeder Rahmen wird dekodiert (Kopf-Reparatur, Länge,
  Kommando); `frame_log: true` loggt jeden auf Debug-Ebene, wie die
  USB-Protokoll-Ausgabe der Arduino-Bridge;
- **Mode-0-Injektion** — Tastencode (VP `0x0000`), Seite und Register-Writes
  (Uhr-VP `0x002E`), eingereiht mit den `ablauf`-Delays der Arduino-Bridge;
- **Own-Request-Filterung** — die eigenen Status-Polls der Bridge erreichen
  das Mainboard nie;
- **native ESPHome-Entities** — Maschinenzustand (Kesseltemperaturen, Drücke,
  Bezugszähler, Zustands-/Alarm-Texte, An/Aus) als `sensor`/`text_sensor`/
  `binary_sensor`/`switch`, dekodiert aus dem gesnifferten Statusblock VP
  `0x0050` und per Status-Poll frisch gehalten; **Events**
  `on_shot_done`/`on_ready` für die Benachrichtigungs-Verdrahtung in HA. Kein
  Firmware-UI: Dashboards, Automatisierungen und Benachrichtigungen leben in
  Home Assistant.

## Voraussetzungen

- **ESPHome ≥ 2026.12.0** (Untergrenze: die Komponente nutzt
  `PayloadLengthU16BE` und `uart.claim_exclusive`; validiert auf 2026.12.2).
  In der eigenen Konfiguration `esphome: min_version: "2026.12.0"` setzen.
- Ein ESP32-Board mit zwei freien UARTs — für die Referenz-Boards gibt es
  keine ESPHome-Board-Einträge; generisches Board + `variant` + die manuellen
  Pins unten verwenden.

## Installation

Die Komponente von GitHub mit **gepinntem Tag** und `refresh: never` einbinden,
damit Komponenten-Ref und ESPHome-Version beide gepinnt sind und der Build
reproduzierbar bleibt (kein Klonen nötig):

```yaml
external_components:
  - source: github://hcrohland/bezzera-duo-protocol@<tag>   # <tag> durch den gepinnten Release ersetzen
    components: [duo_bridge]
    refresh: never
```

`components: [duo_bridge]` zieht nur diese Komponente hinein; `refresh: never`
verhindert, dass ESPHome die Ref bei jedem Build neu holt.

## Minimal-Konfiguration (AtomS3-Lite-Verdrahtung)

Vollständige, kopierbare Konfiguration für die AtomS3 Lite (Pins pro Board
nach den Tabellen unten tauschen). Die leeren Plattform-Abschnitte sind
erforderlich — die Entities der Komponente registrieren sich auf ihnen. Jede
Entity existiert out of the box mit deutschem Standardnamen; umbenennen z. B.
via `kaffee_temp: {name: ...}`.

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
  - source: github://hcrohland/bezzera-duo-protocol@<tag>   # <tag> durch den gepinnten Release ersetzen
    components: [duo_bridge]
    refresh: never

# Eine duo_bridge-Instanz steuert beide UART-Schnittstellen — kein YAML-Byte-Routing.
# Puffergrößen nach der Machbarkeits-Recherche: rx 512–1024;
# tx_buffer_size muss gesetzt sein (>=256), sonst blockiert ein Write
# ab >=128 Bytes die Schleife.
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
  frame_log: true          # optional: jeden dekodierten Rahmen debug-gen loggen

sensor:

binary_sensor:

text_sensor:

switch:

button:

number:

logger:
```

Die eigenen `wifi:`/`ethernet:`- + `api:`-Blöcke wie üblich ergänzen.

## Pin-Tabellen pro Board

Die Verdrahtung ist die geteilte CN6-Leitung (vgl.
`bridge/duo_bridge/duo_bridge.ino`): Display-TXD (gelb, 3,3 V) und Bridge
teilen sich ein UART; der Mainboard-TX (weiß, 4,8 V) **braucht einen
Pegelteiler** in das zweite UART der Bridge. Die Referenz-YAMLs in diesem
Verzeichnis sind die Quelle der Wahrheit für die Pins; die Tabellen unten
stimmen damit überein.

### M5Stack AtomS3 Lite — [`atom-s3-lite.yaml`](atom-s3-lite.yaml)

Generisches `esp32-s3-devkitc-1` + `variant: esp32s3` + `flash_size: 8MB`.
Freie GPIOs: G5–G8, G38, G39.

| UART | Pin | Richtung | Signal |
|---|---|---|---|
| `uart_display` | GPIO5 (`rx_pin`) | Display → Bridge | Display-TXD (gelb, 3,3 V) |
| `uart_display` | GPIO6 (`tx_pin`) | Bridge → Mainboard | zum Mainboard-RX |
| `uart_mainboard` | GPIO7 (`rx_pin`) | Mainboard → Bridge | Mainboard-TX (weiß, 4,8 V — Teiler nötig) |
| `uart_mainboard` | GPIO8 (`tx_pin`) | Bridge → Display | zum Display-RXD |

### M5Stack NanoC6 — [`nanoc6.yaml`](nanoc6.yaml)

Generisches `esp32-c6-devkitc-1` + `variant: esp32c6` + `flash_size: 4MB`.
Freie Nicht-Strapping-GPIOs (schemaseitig verifiziert): G0, G6, G14, G18, G21,
G22, G23; G0, G6, G23 bleiben nach der Verdrahtung frei. Der Logger nutzt
standardmäßig USB_SERIAL_JTAG (USB-Pins 12/13) und braucht daher kein UART —
die Hardware-UARTs wählen beliebige zwei GPIOs über die GPIO-Matrix.

| UART | Pin | Richtung | Signal |
|---|---|---|---|
| `uart_display` | GPIO18 (`rx_pin`) | Display → Bridge | Display-TXD (gelb, 3,3 V) |
| `uart_display` | GPIO14 (`tx_pin`) | Bridge → Mainboard | zum Mainboard-RX |
| `uart_mainboard` | GPIO22 (`rx_pin`) | Mainboard → Bridge | Mainboard-TX (weiß, 4,8 V — Teiler nötig) |
| `uart_mainboard` | GPIO21 (`tx_pin`) | Bridge → Display | zum Display-RXD |

Netzwerkseite ist Wi-Fi (kein Ethernet am C6).

### Waveshare ESP32-S3-ETH — [`waveshare-s3-eth.yaml`](waveshare-s3-eth.yaml)

Generisches `esp32-s3-devkitc-1` + `variant: esp32s3` + `flash_size: 16MB`.
Dieselben GPIO-Nummern wie beim klassischen ESP32-Build
([`docs/pinbelegung.md`](../../docs/pinbelegung.md)). Der W5500 behält
GPIO9–14 (SPI + CS/IRQ/RST) und die LED GPIO21, damit die UART-Pins nie
kollidieren. Ethernet zuerst, Wi-Fi als Fallback (`network: priority:` ist mit
beiden Stations erforderlich).

| UART | Pin | Richtung | Signal |
|---|---|---|---|
| `uart_display` | GPIO15 (`rx_pin`) | Display → Bridge | Display-TXD (gelb, 3,3 V) |
| `uart_display` | GPIO16 (`tx_pin`) | Bridge → Mainboard | zum Mainboard |
| `uart_mainboard` | GPIO17 (`rx_pin`) | Mainboard → Bridge | Mainboard-TX (weiß, 4,8 V — Teiler 10 kΩ series + 20 kΩ nach GND) |
| `uart_mainboard` | GPIO18 (`tx_pin`) | Bridge → Display | zum Display-RXD |

## Optionen-Referenz

Jede Option trägt einen Doc-String im Schema (`Marker.description`, siehe
`_doc` in `__init__.py`) für Schema-Doc-Leser.

| Option | Pflicht | Default | Beschreibung |
|---|---|---|---|
| `id` | nein | auto | Komponenten-ID; genau eine `duo_bridge`-Instanz steuert beide UART-Schnittstellen. |
| `display_uart_id` | **ja** | — | `uart:`-id auf der Display-Seite der geteilten CN6-Leitung; exklusiv beansprucht. |
| `mainboard_uart_id` | **ja** | — | `uart:`-id auf der Mainboard-Seite; exklusiv beansprucht. |
| `frame_log` | nein | `false` | Jeden dekodierten gesnifferten Rahmen debug-gen loggen (Richtung, VP/Kommando, Nutzdaten hex). |
| `status_poll_interval` | nein | `5` | Sekunden zwischen den eigenen Status-Polls der Bridge auf VP `0x0050`. |
| `on_shot_done` | nein | — | Trigger, der feuert, wenn ein Bezug endet (Automatisierungen, z. B. HA-Benachrichtigung). |
| `on_ready` | nein | — | Trigger, der feuert, wenn die Maschine Brühtemperatur erreicht (Automatisierungen). |

### Maschinenzustands-Entities

Jeder Schlüssel erzeugt seine Entity out of the box (deutscher Standardname,
Device-Klasse, Icon); `name` benennt sie um. Die pollenden Entities nehmen
zusätzlich `update_interval` (Default `5s`) für die Nachlese-Periode des
Maschinenzustands; `maschine` hat kein `update_interval` (sein Zustand folgt
der Leitung).

| Schlüssel | Entity | Standardname | Wert |
|---|---|---|---|
| `kaffee_temp` | sensor (Temperatur) | Kaffeekessel | °C |
| `service_temp` | sensor (Temperatur) | Servicekessel | °C |
| `druck_pumpe` | sensor (Druck) | Pumpendruck | bar |
| `druck_kessel` | sensor (Druck) | Druck Servicekessel | bar |
| `bezuege` | sensor (total increasing) | Bezüge Maschine | Bezugszähler |
| `letzter_bezug` | sensor (Dauer) | Letzter Bezug | s |
| `zustand` | text_sensor | Zustand | Maschinenzustands-Text |
| `alarm_text` | text_sensor | Alarmtext | z. B. „Bitte Tank füllen“ |
| `alarm` | binary_sensor (problem) | Alarm | Alarm aktiv |
| `bereit` | binary_sensor | Bereit | Brühtemperatur erreicht |
| `bezug_laeuft` | binary_sensor (running) | Bezug läuft | Bezug läuft |
| `maschine` | switch | Maschine | An/Aus; Umschalten injiziert die Start/Standby-Codes (Tastencode 1/0 + Seite) |

### Zurückgestellt: die Waagen-Entities (Brew by Weight)

Die Arduino-Schicht `ha_mqtt.h` stellt weitere Entities bereit, die von
Waagen-Hardware abhängig sind: `gewicht`, `durchfluss`, `letzter_g`,
`letzter_s`, `bezuege` (waagen-erfasster Bezugszähler), `ziel`, `tara`, den
Diagnose-Text `waage` — plus den `stopp`-Button (GPIO-Impuls am
volumetrischen Stopp-Eingang, um einen Bezug bei Zielgewicht zu stoppen).
Keine davon ist in diesem Port, **per Verdikt, nicht per Versäumnis**: Das
[Port-Verdikt (Issue #7)](https://github.com/hcrohland/bezzera-duo-protocol/issues/7)
stellt Waagen aus der Firmware aus („läuft stattdessen über HAs Bluetooth-Stack“;
[ADR 0001](../../docs/adr/0001-esphome-port-go.md)), und die einzigen
Waagen-Quellen der Arduino-Bridge sind BLE- und WLAN-Polling/Push — es gibt
keinen verdrahteten Waagen-Pfad zum Abbilden. `bezuege_maschine` (der
Technikmenü-Gesamtwert, VP `0x0082`) ist **nicht** waagenabhängig und ist
portiert (`bezuege`-Schlüssel oben). Der `stopp`-Button existiert nur für den
Auto-Stopp im Waagen-Workflow; er hat keine Bus-VP-Zuordnung und bräuchte einen
neuen Ausgangsbinne-Mechanismus — zurückgestellt mit dem Waagen-Set. Waagen
stattdessen in HA anbinden (Bluetooth-Proxy / Sideboard); die maschinenseitigen
Werte kommen von dort als HA-Entities herein.

### `keypresses` (optionale Liste)

Tastencode-Injektions-Buttons aus der Touch-Konfiguration. Jeder Eintrag:

| Schlüssel | Pflicht | Beschreibung |
|---|---|---|
| `name` | **ja** | Button-Name. |
| `code` | **ja** | In VP `0x0000` geschriebener Tastencode (0–65535). |
| `page` | nein | Folgeseite, die nach dem Code geschrieben wird (0–299); weglassen, um nur den Code zu schreiben. |

**Code-Quelle:** [`docs/tasten.json`](../../docs/tasten.json) — die
Touch-Konfiguration aus dem Display-Flash. Einträge mit
`"funktion": "Tastencode"` tragen den Code als `wert` (VP `0x0000`) und die
Folgeseite als `folgeseite`. Beispiel (Spülung, Code 8, Seite 108):

```yaml
duo_bridge:
  keypresses:
    - name: Spuelung
      code: 8
      page: 108
```

### `clock` (optional)

Uhr, die von Home Assistant gestellt werden kann: fünf Zahlen (`stunde` 0–23,
`minute` 0–59, `tag` 1–31, `monat` 1–12, `jahr` 0–99) plus der **Uhr stellen**
einen Button, der die „Datum und Uhrzeit“-Sequenz des Displays ausführt
(Code 23 → Seite x57 → VP `0x002E` → OK). Umbenennen z. B. via
`clock: {stunde: {name: ...}}`.

### Events: `on_shot_done` / `on_ready`

Komponenten-Trigger, die **einmal pro Zustandsübergang** feuern (Spec-User-Story
22 — Parität zum MQTT-Topic `ereignis` der Arduino-Bridge):

| Trigger | Feuert, wenn | Arduino-`ereignis`-Wert |
|---|---|---|
| `on_shot_done` | ein Bezug endet (Ausgabe-Seite x06 > 1,5 s leer) | `bezug_fertig` |
| `on_ready` | die Maschine 60 s lang Brühtemperatur hält | `bereit`-Zustand |

Die Firmware erkennt nur; die Verdrahtung lebt in Home Assistant (die Komponente
ist by design ohne `event:`-Plattform — 2026.12 stellt Komponenten-Events als
Trigger bereit):

```yaml
duo_bridge:
  on_shot_done:
    - homeassistant.event:
        event: esphome.duo_shot_done   # dann: HA-Automatisierung -> ntfy/Telegram
  on_ready:
    - notify:
        - platform: ntfy
          message: "Duo is ready"
```

`bezug_start` und `ziel_erreicht` feuern nicht: beide sind waagen-/
durchflussbasiert (Brew by Weight) und mit dem Waagen-Entity-Set zurückgestellt
(siehe oben).

## Validieren

Vom Repo-Root (Komponente lokal eingebunden):

```sh
esphome config components/duo_bridge/atom-s3-lite.yaml
```

Die drei Referenz-YAMLs bestehen `esphome config` **und** `esphome compile` in
CI (`.github/workflows/yamls.yml`; Config-Gate: `tests/validate-yamls.sh`, das
lokal ohne ESPHome-Binary übersprungen wird; Compile braucht die ESP-IDF-
Toolchain und ist daher ein CI-only-Job).