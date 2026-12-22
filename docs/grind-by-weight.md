# Grind by Weight: Fremdprojekte und Bauteile

Recherche für das Mahlen nach Gewicht an der Isomac Macinino, Stand 2026-12-22.
Die Mühle selbst hat ein eigenes Repo (`macinino-gbw`, ESP32, Relais parallel
zum Taster, HX711 oder Bluetooth-Waage); hier steht nur, **was die
Fremdprojekte lösen** und **welche Bauteile dafür in Frage kommen**. Brew by
Weight an der Duo ist im [README](../README.md) beschrieben, die Linksammlung
in [`links.md`](links.md).

Stufen wie in [`bauteile.md`](bauteile.md) und [`stand.md`](stand.md):

- **Belegt** — aus dem Quelltext des Projekts, einem Datenblatt oder einer
  Hersteller-/Händlerseite nachgelesen.
- **Vermutet** — eigene Einschätzung aus dem Gelesenen, am Teil zu prüfen.
- **Ungeprüft** — Quelle ist genannt, aber nicht eingesehen (Videos, Apps,
  Dateien, die sich nicht öffnen ließen).

> **Fremder Code wird nicht übernommen.** Die Quelltexte wurden gelesen, um die
> Verfahren zu verstehen; in diesem Dokument stehen nur Beschreibungen und
> Links. Nichts davon ist in eine Firmware kopiert worden, und nichts davon
> soll kopiert werden.

## Lizenzlage

| Projekt | Lizenz | Folge |
|---|---|---|
| [techdregs/Mignon_BLE](https://github.com/techdregs/Mignon_BLE) | keine | Belegt (GitHub meldet keine Lizenzdatei): ohne Lizenz gilt das volle Urheberrecht. Lesen ja, kopieren nein — auch keine Schnipsel. |
| [techdregs/BLE-Logging-Scale](https://github.com/techdregs/BLE-Logging-Scale) | keine | dito |
| [techdregs/Gravmietric-Espresso](https://github.com/techdregs/Gravmietric-Espresso) | keine | dito |
| [jb-xyz/openGBW](https://github.com/jb-xyz/openGBW) | GPL-3.0 | Dieses Repo steht unter GPL-2.0 ([LICENSE](../LICENSE)), ohne „oder später“. GPL-3.0-Code lässt sich damit **nicht** verbinden. |
| [jaapp/smart-grind-by-weight](https://github.com/jaapp/smart-grind-by-weight) | GPL-3.0 (Code) + CERN-OHL-S v2 (Hardware) | dito; die Hardware-Lizenz ist zusätzlich stark reziprok (abgeleitete Entwürfe müssen wieder offen sein). |
| [preetpatel/smart-grind-by-weight](https://github.com/preetpatel/smart-grind-by-weight) | wie oben (Fork) | dito |
| [tatemazer/AcaiaArduinoBLE](https://github.com/tatemazer/AcaiaArduinoBLE) | MIT | Vereinbar; dient schon als Vorlage für die Waagenprotokolle der Bridge. |

Konzepte sind von alledem nicht betroffen: Ein Verfahren („Nachlauf lernen und
vorher abschalten“) ist keine geschützte Form. Geschützt ist der Quelltext.

## Was die Fremdprojekte lösen

| Projekt | Aufgabe | Hardware | Stoppverfahren |
|---|---|---|---|
| Mignon_BLE | Mühle nach Gewicht, Waage und Steuerung in einem Gerät | Xiao ESP32-C3, HX711, OLED 128×64, Android-App | fester Abstand zum Ziel + Stoßbetrieb |
| BLE-Logging-Scale | reine Protokollwaage, kein Mahlen | Xiao ESP32-C3, HX711, OLED | — |
| Gravmietric-Espresso | **Brew** by Weight an der Maschine, Waage und Schalter getrennt | zwei ESP32-C3: Waage + Schalter, Android-App | Stopp, wenn das Ziel erreicht ist (ohne Vorhalt) |
| Besson / openGBW | Mühle nach Gewicht, bedienbar ohne Compiler | ESP32, HX711, OLED, Drehgeber, Relais | Offset, nach jedem Mahlen nachgeführt |
| jaapp (+ Fork preetpatel) | Mühle nach Gewicht mit gelerntem Verhalten | ESP32-S3 mit Touch-AMOLED, HX711 | gelernter Verzug + Flussrate, prädiktiver Stopp, dann Stöße |
| Baratza Sette 270Wi | Serienmühle mit eingebauter Waage | Acaia-Wägetechnik ab Werk | Herstellerverfahren, nicht offengelegt |

### Mignon_BLE (Tech Dregs, 2023)

Belegt aus `Arduino Code/ESP32C3_Scale/ESP32C3_Scale.ino`: Waage und
Mühlensteuerung sitzen im selben Gerät. HX711 an GPIO10 (DOUT) und GPIO8 (SCK),
OLED 128×64 über I²C mit `Adafruit_SSD1306` (Adresse 0x3C), Motorausgang an
`D1`, Kalibrierwert im EEPROM. Über `ArduinoBLE` macht das Gerät einen
GATT-Server auf: ein Dienst, darin Merkmale für Masse (float, Notify), Tasten
(1 = Stopp, 2 = Tara) und **zwei Zielgewichte** als Vorwahlen — ein Schreiben
auf eins davon startet den Mahlvorgang. Bedient wird das von einer Android-App
aus MIT App Inventor; die braucht laut `readme.txt` eine Beta-BLE-Erweiterung
(ungeprüft, die `.aia`-Datei wurde nicht geöffnet).

Das Stoppverfahren, belegt aus derselben Datei:

1. Ist das Gewicht mehr als ein fester Abstand (im Quelltext 1,00 g, Kommentar
   „increase if too heavy“) vom Ziel entfernt, läuft der Motor durch.
2. Näher am Ziel wechselt die Firmware zwischen 2000 ms Motorpause (Waage
   beruhigen) und 100 ms Motorstoß.
3. Schluss ist bei Ziel + 0,04 g.

Der Abstand von 1 g wird **nicht gelernt**: Er steht im Quelltext und muss für
jede Bohne, jeden Mahlgrad von Hand nachgezogen werden. Die 2-Sekunden-Pause je
Stoß macht die letzte Gramm-Strecke zudem langsam. Vermutet: Dieselbe Pause ist
nötig, weil die Waage sonst noch den herabfallenden Kaffee mitwiegt — das
Problem löst jaapp mit einer Flussratenrechnung statt mit Warten.

### BLE-Logging-Scale (Tech Dregs, 2023)

Belegt: dieselbe Waagenhardware ohne Motorausgang; statt `Adafruit_SSD1306`
nun `U8g2`, zusätzlich ein Merkmal zum Protokollieren. Die Android-App im Repo
schreibt Messreihen mit (ungeprüft, nur die Projektdateien liegen bei). Für
Grind by Weight gibt es hier nichts außer dem Gedanken, das Protokollieren als
eigenen Kanal zu führen.

### Gravmietric-Espresso (Tech Dregs, 2025)

Der Name im Repo trägt einen Tippfehler, die URL ebenso. Belegt aus
`Arduino_Code/`: zwei Geräte.

- **Waage** (`Scale_Working.ino`): Xiao ESP32-C3, HX711 an GPIO10/8, U8g2-Display,
  drei Tasten (Schlaf, Tara, Start/Stopp), Akkuspannung über A2, Tiefschlaf mit
  GPIO-Weckung. Sie ist zugleich GATT-Server fürs Telefon (Masse, Tara, Ziel,
  Bezugszustand, Protokoll) **und** BLE-Client zum Schalter.
- **Schalter** (`Switch_Working.ino`): GATT-Server mit einem Merkmal, das ein
  Byte annimmt (1 = Relais ein, sonst aus); Relais an GPIO21, Status-LED an
  GPIO20.

Zwei Dinge daran sind lehrreich, weil sie **nicht** übernommen werden sollten:

- **Kein Vorhalt.** Belegt: Der Bezug endet, sobald das gemessene Gewicht das
  Ziel erreicht. Was nach dem Abschalten noch aus der Brühgruppe läuft, zieht
  niemand ab. Genau dafür hat die Duo-Bridge einen Vorlauf-Wert.
- **Abschalten bei Verbindungsverlust dauert zu lange.** Belegt: Reißt die
  BLE-Verbindung mitten im Bezug, bleibt das Relais an und fällt erst **30 s
  nach Bezugsbeginn** ab. Vermutet: Für eine Mühle wäre das ein ganzer Trichter
  Kaffee; die Macinino-Firmware stoppt nach 1 s ohne Waagenwerte, und das soll
  so bleiben.

Dazu eine Fußangel bei den Pins: Belegt, GPIO20/GPIO21 sind auf dem ESP32-C3 die
UART0-Pins U0RXD/U0TXD
([Espressif, DevKitC-02](https://docs.espressif.com/projects/esp-idf/en/v5.1.2/esp32c3/hw-reference/esp32c3/user-guide-devkitc-02.html)).
Vermutet: Auf dem Xiao fällt das nicht auf, weil die serielle Ausgabe über
USB-CDC läuft. Hängt die Konsole dagegen an UART0, klappert das Relais beim
Booten mit den Startmeldungen mit. Für eine Mühle an 230 V ist das ein
Ausschlusskriterium — der Steuerpin muss einer sein, der beim Reset sicher low
bleibt.

### Besson und openGBW

Belegt aus openGBWs README: Weiterentwicklung von Guillaume Bessons Aufbau, mit
Drehgeber, Menü ohne Neukompilieren, Relais, Nur-Waage-Betrieb und einem
Offset, der nach jedem Mahlen nachgeführt wird (Startwert −2 g beim Mignon XL,
Kalibrierung mit 100 g, Gewicht des Dosierbechers als Einstellung).

Wichtig für die Macinino ist openGBWs Unterscheidung zweier Mahlarten (belegt):
**impulse** drückt den Taster der Mühle kurz — gedacht für Mühlen, die auf
Tastendruck umschalten, etwa einen Mignon mit Timer. **continuous** legt das
Relais in den Motorkreis. Auf die Macinino passt keine der beiden: Sie mahlt,
solange der Taster gedrückt ist, das Relais muss also die ganze Mahldauer
geschlossen bleiben — vom Zeitverhalten her „continuous“, von der Verdrahtung
her am Taster statt am Motor. Für diesen Mischfall hat keines der Fremdprojekte
eine fertige Einstellung, dabei ist er der einfachste: kein Schalten von
Motorstrom, nur ein Kontakt parallel zu zwei Adern.

### jaapp und preetpatel

Belegt aus jaapps README: ESP32-S3 mit Touch-AMOLED und HX711. Der Ablauf heißt
dort „predictive“: Verzug (`latency`) und Flussrate werden während des Mahlens
gemessen, daraus wird ein Stoppgewicht **vor** dem Ziel berechnet; danach folgen
begrenzte Nachstöße mit der effektiven Flussrate, bis der Fehler in der Toleranz
liegt oder die Stoßzahl erreicht ist. Angegebene Zieltoleranz: ±0,03 g, ohne
manuelles Einstellen („zero-shot“). Ungeprüft: ob ±0,03 g in der Praxis
herauskommt — es ist eine Projektangabe, eine unabhängige Messung ist nicht
auffindbar. Der Autor schreibt selbst, der Code sei weitgehend mit KI-Agenten
entstanden und dementsprechend uneinheitlich (belegt). Als Ideengeber taugt das
Projekt, als Referenzimplementierung nicht.

`preetpatel/smart-grind-by-weight` ist ein Fork davon mit Diagnose, Telemetrie
und Korrekturen am Motor- und BLE-Verhalten (belegt: Repo-Beschreibung, letzter
Stand 09/2026).

### Baratza Sette 270Wi

Das Serienvorbild. Belegt: eingebaute Waage mit Acaia-Technik, Herstellerangabe
„Zehntelgramm“, Nachkalibrieren mit einem 500-g-Gewicht
([Produktführer bei Seattle Coffee Gear](https://www.seattlecoffeegear.com/pages/product-resources/baratza-sette-270wi-espresso-grinder-product-guide)).
Messungen am Vorgänger 270W nennen dagegen Streuungen von 0,3 bis 0,5 g
([Seattle Coffee Gear](https://www.seattlecoffeegear.com/blogs/scg-blog/crew-review-baratza-sette-270w),
[Whole Latte Love](https://www.wholelattelove.com/blogs/reviews/baratza-sette-270-270w-coffee-grinders)).
Vermutet: Eine ehrliche Erwartung an den Eigenbau sind ±0,1 bis ±0,3 g — die
±0,03 g aus Projektangaben sind eher Laborwert als Alltag.

### Videos

Titel und Kanal sind belegt (YouTube-oEmbed), der Inhalt ist **ungeprüft** —
die Videos wurden nicht angesehen.

| Video | Kanal | Gehört zu |
|---|---|---|
| [DIY Gravimetric Espresso with Bluetooth and Android connectivity](https://www.youtube.com/watch?v=F2MHTHJ8umk) | Tech Dregs | Gravmietric-Espresso |
| [Giving my Coffee Grinder a Brain (w/ source code)](https://www.youtube.com/watch?v=cGao4EKNTic) | Tech Dregs | Mignon_BLE |
| [DIY Data Logging Scale with Android App (w/source)](https://www.youtube.com/watch?v=ksemL5_kvDw) | Tech Dregs | BLE-Logging-Scale |
| [Baratza Sette 270 Wi Espressomühle im Test – Waage sinnvoll?](https://www.youtube.com/watch?v=fVxnGhkCxL4) | Kaffeemacher | Sette 270Wi |

## Der Nachlauf — das eigentliche Problem

Nach dem Abschalten fällt weiter Kaffee: aus dem Mahlwerk, aus dem Auswurf, und
die Waage hinkt ohnehin hinterher. Vier Antworten darauf:

| Verfahren | Projekt | Wie | Urteil für die Macinino |
|---|---|---|---|
| fester Abstand + Stöße | Mignon_BLE | 1,00 g Abstand, dann 100 ms Stoß / 2 s Pause, Ende bei Ziel + 0,04 g | zu grob; der Wert muss je Bohne von Hand stimmen |
| Offset, selbst nachgeführt | openGBW | Startwert von Hand (−2 g), nach jedem Mahlen korrigiert | das Minimum, das taugt |
| gelernter Verzug + Flussrate, prädiktiver Stopp, begrenzte Stöße | jaapp | Stoppgewicht während des Mahlens vorausberechnet | das sauberste Verfahren; die Macinino-Firmware arbeitet im Kern schon so (gleitend gelernter Nachlauf, Stoßlänge aus der Mahlrate, höchstens 5 Stöße) |
| gar keiner | Gravmietric-Espresso | Stopp, wenn das Ziel erreicht ist | für eine Mühle unbrauchbar |

Vermutet: Der Nachlauf ist keine Konstante, sondern hängt an Mahlgrad,
Füllstand und Bohne. Deshalb ist das gleitende Lernen (gewichtet statt Mittel
über alles) richtig — und deshalb ist ein zweiter, langsamer Lernwert für die
Flussrate sinnvoll, wie bei jaapp: Mit ihr lässt sich die Stoßlänge rechnen,
statt zwischen Stößen zu warten.

## Bauteile

### Wägezelle

Belegt (openGBW-Verdrahtungstabelle): Zelle mit vier Adern, schwarz E−, rot E+,
grün A+, weiß A−. Vermutet: Die Farben sind nicht genormt, bei einer
ausgeschlachteten Küchenwaage erst durchmessen (die beiden Adern mit dem
höchsten Widerstand untereinander sind die Speisung).

Bereich: openGBW wiegt einen Dosierbecher, dafür reichen 500 g. Vermutet, und
vor dem Kauf zu entscheiden: Soll der **Siebträger** direkt auf die Waage, ist
500 g zu knapp — ein 58-mm-Siebträger aus verchromtem Messing liegt grob
zwischen 350 und 500 g, dazu kommen Kaffee und Ablage. Händlerseiten nennen
dieses Gewicht fast nie, also den eigenen Siebträger auf die Küchenwaage legen,
bevor die Zelle bestellt wird; bei über 400 g gehört eine 1-kg-Zelle hin, sonst
arbeitet man am Anschlag. Die Autostart-Schwelle der Firmware (über 100 g,
1,5 s ruhig) passt zu beiden Varianten.

### HX711

- **Abtastrate.** Belegt (Datenblatt): RATE-Pin auf GND = 10 Werte/s mit 400 ms
  Einschwingzeit, RATE auf DVDD = 80 Werte/s mit 50 ms
  ([HX711-Datenblatt](https://e2e.ti.com/cfs-file/__key/communityserver-discussions-components-files/73/HX711.pdf),
  [Adafruit](https://learn.adafruit.com/adafruit-hx711-24-bit-adc)). Belegt
  ebenfalls: Die üblichen Module liefern den Pin fest auf GND, 80 Werte/s gibt
  es erst nach Auftrennen einer Brücke auf der Rückseite
  ([SparkFun-Forum](https://community.sparkfun.com/t/switching-hx711-sampling-frequency-to-80hz/38826),
  [Anleitung bei Instructables](https://www.instructables.com/How-to-Convert-Your-HX-711-Board-From-10Hz-to-80Hz)).
  Warum das zählt: Bei 10 Werten/s liegen 100 ms zwischen zwei Messungen; bei
  einer Mahlrate um 1,1 g/s fallen in dieser Zeit 0,11 g — mehr als die
  Toleranz von 0,1 g, die die Firmware anstrebt. Am gekauften Modul also erst
  die Pads durchmessen.
- **Versorgung.** Belegt: Der Chip arbeitet von 2,6 bis 5,5 V, der Regler auf den
  üblichen Modulen stellt aber AVDD auf rund 4,3 V, und das Datenblatt verlangt
  eine Versorgung mindestens 100 mV darüber. An 3,3 V läuft das Modul damit
  außerhalb dieser Vorgabe; Berichte reichen von „läuft“ bis „erst an 5 V
  stabil“, eine Messung nennt 43 % mehr Rauschen bei 3,3 statt 5 V
  ([Umbau auf 3,3 V](https://jayakody2000lk.blogspot.com/2024/11/adapting-hx711-modules-for-33v-operation.html),
  [SparkFun-Forum](https://community.sparkfun.com/t/hx711-vcc-and-vdd-at-3-3v/36286)).
  Vermutet: Für die Mühle ist 5 V aus dem USB-Zweig die ruhigere Wahl — dann
  liegt DOUT aber auf 5-V-Pegel und gehört über einen Teiler an den ESP32, denn
  dessen Eingänge sind nicht 5-V-fest. Alternativ die Widerstände des Moduls
  ändern, wie im verlinkten Umbau, und bei 3,3 V bleiben. Entscheiden nach
  Messung am fertigen Aufbau, nicht vorher.
- Die Tech-Dregs-Projekte und openGBW nutzen alle denselben HX711; eine
  schnellere Alternative (ADS1232, NAU7802) hat keines davon nötig gehabt.

### Relais am Taster

Der bestehende Aufbau — Finder 34.51 mit 5-V-Spule, Transistor und 10 kΩ nach
Masse — ist aus gutem Grund so: Der Pulldown hält das Relais beim Booten
sicher aus, und 6 kV zwischen Spule und Kontakt trennen die Niederspannung
sauber ab.

Zu den „Low-Level-Trigger“-Modulen aus dem Issue, vermutet: Sie ziehen an, wenn
der Eingang **low** ist. Beim Reset sind GPIOs hochohmig, manche Pins werden
zudem als Strapping-Pins gelesen — ohne externen Pull-up am Moduleingang kann
das Relais beim Einschalten kurz anziehen und die Mühle anlaufen lassen. Wer so
ein Modul nimmt: Pull-up setzen und den Reset-Fall einmal am aufgebauten Gerät
prüfen (Relais hörbar, Mühle noch nicht angeschlossen).

Halbleiterrelais (SSR) statt Kontakt, vermutet: verlockend, weil lautlos und
verschleißfrei, aber am Taster unpassend. Ein Triac-SSR hat Reststrom, löscht
erst im Nulldurchgang und braucht bei einem Motor als Last Reserve und
Beschaltung. Beim mechanischen Kontakt an 100 W (unter 0,5 A) gibt es nichts zu
gewinnen.

### Mikrocontroller

Belegt: Der **Seeed Xiao ESP32-C3** ist ein RISC-V-Einkerner bis 160 MHz mit
400 KB SRAM, 4 MB Flash, WLAN b/g/n, BLE 5.0, 11 GPIO, 4 ADC, Ladeschaltung für
einen Lithium-Akku (380 mA / 40 mA Erhaltung), U.FL-Antenne, 21 × 17,8 mm
([Seeed-Wiki](https://wiki.seeedstudio.com/XIAO_ESP32C3_Getting_Started/)).
Das **Waveshare ESP32-C6-DEV-KIT-N8** trägt ein ESP32-C6-WROOM-1 (160 MHz
RISC-V, WLAN 6, Bluetooth 5 LE, 802.15.4 für Zigbee/Thread, 8 MB Flash) und hat
den Pinout des ESP32-C6-DevKitC-1
([Waveshare](https://waveshare.com/esp32-c6-dev-kit-n8.htm)).

Urteil: Die Firmware läuft heute auf einem ESP32 DevKitC (WROOM-32,
`huge_app`), und der Waagen- und MQTT-Code stammt aus der Duo-Bridge. Ein
Wechsel lohnt nur mit einem Grund: der Xiao, wenn die Waage klein und
batteriebetrieben werden soll (Ladeschaltung an Bord), der C6, wenn Thread oder
Zigbee dazukommen. Gegen einen vorschnellen Wechsel spricht, dass beide nur BLE
können (kein Bluetooth Classic — für die Waagen egal), weniger GPIO haben und
die Portierung Zeit kostet, bevor überhaupt Hardware läuft. Vermutet: erst die
Mühle zum Laufen bringen, dann über das Board reden.

### Display

Belegt: 1,3"-OLED-Module mit 128×64 tragen meist einen **SH1106** (oder SH1107
bei 64×128), nicht den SSD1306 der 0,96"-Module — auch wenn sie als „SSD1306“
verkauft werden. Mit dem falschen Treiber steht das Bild zwei Pixel verschoben
und rechts bleibt Müll stehen, weil der SH1106 132×64 Pixel RAM hat
([Fab-Academy-Notiz](https://fabacademy.org/2021/labs/kannai/instruction/tips/OLED_1.3in/),
[Waveshare 1,3" OLED (A)](https://www.waveshare.com/product/ai/1.3inch-oled-a.htm)).
`U8g2` hat getrennte Konstruktoren für beide; Adresse meist 0x3C. Vermutet:
Genau deshalb nutzt die spätere Tech-Dregs-Waage U8g2 und die ältere noch
`Adafruit_SSD1306`.

Fürs Erste bleibt das Display Zusatz: Die Mühle hat eine Weboberfläche, einen
Knopf und Home Assistant. Ein Display hilft beim Einstellen ohne Telefon, nicht
mehr.

## Was übernehmbar ist — und was nicht

| Konzept | Quelle | Urteil |
|---|---|---|
| Stoppgewicht aus gelerntem Nachlauf und Flussrate vorausberechnen | jaapp | **Ja** — im Kern schon umgesetzt; an der echten Mühle nachmessen und die Startwerte anpassen |
| In begrenzter Zahl nachstoßen | jaapp, Mignon_BLE | **Ja** — umgesetzt (höchstens 5 Stöße) |
| Offset nach jedem Mahlen nachführen | openGBW | **Ja** — umgesetzt (gleitend 70/30) |
| Gewicht von Dosierbecher/Siebträger als Einstellung | openGBW | **Ja, lohnt** — der Autostart hängt heute an einer festen 100-g-Schwelle; ein eingetragenes Gefäßgewicht wäre genauer |
| Zwei Zielgewichte als Vorwahl (einzel/doppelt) | Mignon_BLE | **Vielleicht** — klein, nützlich, passt in Weboberfläche und Home Assistant |
| Mahlkurve mitschreiben und ausgeben | BLE-Logging-Scale, jaapp | **Vielleicht** — die Kurve gibt es, ein CSV-Export wäre ein kleiner Zusatz |
| Waage und Schalter als zwei getrennte BLE-Geräte | Gravmietric-Espresso | **Nein** — die Mühle hat beides in einem Gerät; die Trennung bringt nur eine Funkstrecke mehr, die ausfallen kann |
| Eigener BLE-GATT-Server mit UUIDs für Masse/Ziel/Befehl | alle Tech-Dregs-Projekte | **Nein** — die Mühle spricht WLAN, MQTT und Weboberfläche; BLE ist dort nur Client zur Waage |
| Eigene Android-App (App Inventor) | Mignon_BLE, BLE-Logging-Scale | **Nein** — Home Assistant und die Weboberfläche decken das ab |
| Relais erst 30 s nach Start abschalten, wenn die Verbindung reißt | Gravmietric-Espresso | **Nein** — gefährlich; es bleibt beim Stopp nach 1 s ohne Waagenwerte |
| Fester Abstand zum Ziel statt gelerntem Nachlauf | Mignon_BLE | **Nein** — nur als Startwert beim allerersten Mahlen brauchbar |
| Tiefschlaf mit GPIO-Weckung, Akkumessung | Gravmietric-Espresso | **Später** — erst wenn die Waage auf Akku läuft |
| Drehgeber mit Menü am Gerät | openGBW | **Nein** — Knopf plus Weboberfläche reichen; ein Menü am Gerät ist zusätzliche Oberfläche zum Pflegen |

## Was offen bleibt

- **Ungeprüft:** die vier Videos, die Android-Apps (App-Inventor-Projekte, APK)
  und die 3D-Modelle von openGBW.
- **Zu messen, bevor etwas gekauft wird:** Mahlrate und Nachlauf der Macinino;
  was am Taster tatsächlich schaltet (stromlos öffnen, dann Spannung und Strom
  messen); ob das HX711-Modul auf 10 oder 80 Werte/s steht; Gewicht von
  Siebträger und Ablage für die Wahl der Wägezelle.
- **Nicht recherchiert:** Mahlwerk, Auswurfgeometrie und Statik (Klümpchen im
  Auswurf verfälschen jedes Wiegen), weil das erst an der laufenden Mühle
  auffällt.

Keine Verbindung zu Isomac, Eureka, Baratza oder Tech Dregs. Namen und Marken
gehören ihren Inhabern.
