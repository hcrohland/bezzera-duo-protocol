# Bezzera Duo Protocol

Reverse-Engineering des seriellen Protokolls zwischen Mainboard und Touchdisplay
einer Bezzera Duo / Matrix, plus ESP32-Bridge und Werkzeuge, die die Leitung
lesen, mitschneiden und steuern.

## Maschine und Hardware

**Bezzera Duo**: Die zweikesslige Espressomaschine dieses Repos; DE steht für
elektronische Steuerung (mit Tastenfeld), MN für manuelle Steuerung; die
baugleiche Matrix ist dieselbe Maschine. Referenzmaschine: Duo DE, Baujahr 2018.

**Mainboard**: Steuerplatine von PRO.EL.IND (7661047.xx); trägt die gesamte
Maschinenlogik — PID, Sollwerte, Passwörter, Chrono — und ist der Master der
Leitung.
_Avoid_: Gicar-Steuerung (Händler-Mythos, widerlegt).

**Display**: DWIN-Touchpanel (DMT32240M035_07WTZ4, Projekt „TFT 2.0"); zeigt
Variablen an und meldet Berührungen — hat keine Maschinenlogik.

**Tastenfeld**: Fünf-Tasten-Feld der DE (Portionen + Dauerausgabe), hängt am
KEYBOARD-Stecker des Mainboards, nicht an der Displayleitung.

**CN6**: 4-adriger DISPLAY-Stecker am Mainboard; die Leitung, in der die Bridge
sitzt.

## Protokoll

**Mini DGUS**: Das serielle HMI-Protokoll der DWIN M-Serie; hier mit Rahmenkopf
`C6 A5` (DWIN-Standard wäre `5A A5`), 115200 Baud, ohne CRC.

**Register**: Der Steuer- und Statusbereich des Displays (Befehle `0x80`/`0x81`):
Firmware, aktuelle Seite, Touch, LibOP.

**VP** (Variable Pointer): Der word-addressierte Datenspeicher des Displays
(Befehle `0x82`/`0x83`); trägt Statusblock, Tastencodes, Uhr.

**Wort**: Die Big-Endian-16-Bit-Einheit des Protokolls; der Statusblock
`0x0050` ist z. B. neun Worte.

**Tastencode**: Der Wert, den das Display bei einer Berührung auf VP `0x0000`
schreibt; das Mainboard fragt alle 100 ms ab — das Display spricht nie von sich
aus.

**LibOP**: Der Registerblock `0x40`–`0x48` zum Lesen des Display-Flashs; hier
nur lesend genutzt.

**Verbindungstest**: Beim Start schreibt das Mainboard VP `0x0063`
(Firmware × 10) und liest es zurück, um zu prüfen ob das Display antwortet.

## Seiten und Tasten

**Seite**: Einer der 300 Displayschirme; Blöcke 0–95 Englisch, 100–195 Deutsch,
200–295 Italienisch, dieselbe Seite in anderer Sprache bei +100/+200.

**Tastenfläche**: Eine Touch-Fläche der Touch-Konfiguration (`13.bin`) im
Display-Flash: Fläche, Folgeseite, Funktion, Wert.

**Ausgabezähler**: Die Bezugsanzeige während des Bezugs (Dauer bzw. Gewicht;
Seite 6, VP `0x0059`).

## Betrieb

**Kaffeekessel**: Der Brühkessel; Temperatur als Wort 3 des Statusblocks.

**Servicekessel**: Der Dampfkessel; Temperatur als Wort 4, Druck als Wort 6.

**Bezug**: Ein vollständiger Brühdurchlauf; die Einheit von Shot-Log,
Bezugszähler und Profil.
_Avoid_: Shot (umschreibt dasselbe, bleibt Englisch für die Weboberfläche).

**Brühprofil**: Die je Kaffeesorte in der Bridge gespeicherten Einstellungen:
Temperatur, Vorbrühen, Dampfkessel, Priorität, Ziel.

**Vorbrühen**: Die Benetzung vor dem Bezug („Wetting" im englischen UI).

**Brew by Weight**: Der Bezug, gestoppt per Waagengewicht; der **Vorlauf** ist
die vom Bridge gelernte Nachlauf-Kompensation (was nach dem Stopp nachtropft).

**Volumetrik**: Die Dosierung per Durchflussmesser über die Portionstasten.

**Dauerausgabe-Taste**: Start- und Stopp-Taste des Dauerbezugs am Tastenfeld.

**Shot-Log**: Das Bezugsprotokoll der Bridge: Dauer, max. Druck, Temperatur,
Gewicht, Profil, Bewertung, Notiz.

## Bridge und Werkzeuge

**Bridge**: Die ESP32-S3-ETH-Firmware in der Leitung zwischen Mainboard und
Display; reicht Rahmen durch, schneidet mit, schleust Tastendrücke ein,
emuliert das Display.

**Modi**: Die drei Betriebszustände der Bridge — 0 Durchreichen (Display
antwortet), 1 Emulation (Bridge antwortet), 2 Hybrid (beides).

**Sniffer**: Der nur lesende ESP32-Abgriff (`sniffer/`); zeichnet die Leitung
auf, ohne sie zu beeinflussen.

**Weboberfläche**: Die Web-UI der Bridge (Reiter Espresso, Profile, Verlauf,
Maschine, Einstellungen, Diagnose), mit **Display-Nachbau** — dem Nachbau des
Original-Displays, Klick = Berührung.

**duo-bridge**: Das eigene WLAN der Bridge (SSID `duo-bridge`); Anmeldeportal
und Improv-Einrichtung ohne Rechner.

**Flash-Seite**: Die Browser-Flashseite für die Bridge-Firmware (GitHub Pages);
erkennt das Board selbst.

## Stand

**Stufen**: Die drei Belegstufen jeder Aussage im Repo — ✅ getestet, 🧪 gebaut,
ungetestet, 💡 Idee/Vermutung (Detail: `docs/stand.md`).

**Mitschnitt**: Eine Logic-Analyzer-Aufnahme in `captures/`; alle stammen von
der kalten Maschine mit leerem Tank — ein Bezug war nie auf der Leitung.