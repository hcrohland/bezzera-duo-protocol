# Steckergehäuse im Displaykabel: Spezifikation

Recherchestand 23.12.2026. Nur Deutsch, wie die anderen Bauteil-Notizen
([`bauteile.md`](bauteile.md), [`mainboard.md`](mainboard.md)) — die haben
ebenso keine `.en.md`-Variante. **Belegt** heißt: durch Hersteller-,
Händler- oder Foto-Quellen gestützt (URL dabei). **Vermutet** heißt: eigene
Einschätzung, mit dem Messschieber am Teil zu prüfen (Abschnitt unten).
Ausgangslage und Teilenummer-Tabelle: [`bauteile.md`](bauteile.md).

## Belegt

**Bezzera verkauft das Kabel als komplette Einheit.** Der offizielle
Ersatzteilkatalog Duo (COD. 9942067, bezzera.it) führt unter Position 18
nur **7663518 „3.5" DISPLAY CONNECTING CABLE"** — kein Einzelstecker,
keine Kontakte. Daneben (Pos. 17) das getrennte Flachkabel 7663519.
([Katalog-PDF](https://www.bezzera.it/uploads/prod_images/Duo/9942067-tab.ricambi-duo-mnde-rev05-ed.1124.pdf),
[Render von manuals.plus](https://manuals.plus/m/5a3f3f01bc515a1caf1aae863e5be8d3f688d7b29b863aa1a34))

**Bezzera/PRO.EL.IND veröffentlichen keine Steckergehäuse-Typen.** Weder der
Katalog noch die Explosionszeichnungen führen Steckverbinder einzeln; die
Mainboard-Positionen (z. B. 7661047.xx „CONTROL UNIT EL.DUO/MATRIX") sind
nur als Gesamtbaugruppen gelistet. Ein Service-Manual oder Schaltplan mit
Steckerspezifikation wurde nicht gefunden. (Weitere Katalogquellen:
[duo-9942067 rev. 04, 06/18](https://cdn.shopify.com/s/files/1/0883/1926/files/DUO_9942067_GB_ed06.18_rev04.pdf),
[Matrix 9942068](https://www.bezzera.it/uploads/prod_images/Matrix/9942068-tab.ricambi-matrix-mnde-rev05-ed.-11_24.pdf))

**Foto des Ersatzkabels 7663518 (1st-line).** Produktfotos des 1st-line
Kabels (1st-line-Wasserzeichen, bei ExpressoPartsDepot gehostet) zeigen
beide Enden:

- **Mainboard-Ende:** schwarzes, einreihiges 4-poliges Gehäuse mit
  Rastnasen-Fenster — die bisher vollständig unbekannte CN6-Seite ist also
  ein **schwarzer, rastgesicherter einreihiger Stecker**, keine offene Leiste.
- **Display-Ende:** das Natur-/durchscheinende einreihige 4-polige
  Gehäuse aus [`bauteile.md`](bauteile.md) (Rastnasen oben, Kodierung zwei
  eckige + zwei abgeschrägte Kammern).
- Adern beide Enden: grün/weiß/gelb/braun (= Display-Farben, nicht die
  rot/pink/grün/schwarz der Original-Adern im [README](../README.en.md)).
  ([Foto 1](https://espressopartsdepot.com/wp-content/uploads/images/control-boards-bezzera-7663518-1.webp),
  [Foto 2](https://espressopartsdepot.com/wp-content/uploads/images/control-boards-bezzera-7663518-2.webp))

**Auffälligkeit:** Das Ersatzkabel hat am Display-Ende einen Stecker, das
Kabel der Duo im Repo ist dort direkt an die Lotpads gelötet. Vermutet:
andere Kabel-Revision bzw. Variante (das gleiche Kabel 7663518 fährt auch
den Arcadia: [Arcadia-Katalog](https://www.bezzera.it/uploads/Catalogo-ricambi-macchine/arcadia-pid-9942069-rev01-ed.07_26.pdf)).
Am eigenen Kabel prüfen, welcher Fall vorliegt.

**Messung am schwarzen Mainboard-Ende (24.12.2026, Eigentümer, Messschieber
Mitutoyo, Fotos im Repo-Chat).** Drei Teilungen (Pin-Mitte zu Pin-Mitte) =
**7,7 mm** → Raster **2,5 mm (XH) bzw. 2,54 mm (KK 254)**; Gehäusebreite
über 4 Kammern **10,8 mm**. Damit ist das schwarze Ende **weder Mini-Fit Jr.
(4,2 mm) noch Micro-Fit 3.0 (3,0 mm)**. Sichtbefund des Eigentümers: XH. Die Passform
10,8 mm ↔ 3 × 2,54 = 7,62 mm plus Stirnwand ist konsistent.

**Familie des schwarzen Endes: JST XH (2,5 mm), Sichtbefund Eigentümer
24.12.2026.** Das schwarze Gehäuse mit **drei Rippen auf der geschlossenen
Seite** (Trennrippen zwischen den vier Kammern) entspricht der 4-fach-XH-Form;
echte JST-XH-Gehäuse sind natur/elfenbeinfarb ([JST-XH-Datenblatt](https://www.jst.com/wp-content/uploads/2021/01/eXH.pdf))
→ vermutlich kompatibles/Clone-Gehäuse mit XH-Footprint, Mounting unverändert.
Messung trägt: 3 × 2,5 = 7,5 mm vs. 7,7 mm gemessen (Schieblehre über
gerundete Rippen), Gehäuse 10,8 mm ≈ XH-4-fach. Molex KK 254 (2,54 mm) bleibt
die aus der Messung allein nächste Alternative.

**KK-254-Hypothese (aus der reinen Messung):** Belegt für die
Familie: KK-254-4-fach-Gehäuse existieren in Schwarz (Engineering-No.
2695-04RP-BK, Reibungs-Rampe mit Polarizing Ribs, Kontakte Serie 2759,
30–22 AWG; [Molex KK-Produktseite](https://www.molex.com/en-us/products/connectors/wire-to-board-connectors/kk-connectors),
[KK-254-Spezifikation PS-10-07-001](https://www.molex.com/content/dam/molex/molex-dot-com/products/automated/en-us/productspecificationpdf/100/1007/PS-10-07-001.pdf));
die elfenbeinfarbene Schwester 47054-1000 ist mit 10,8 mm Baulänge
spezifiziert ([RS-Datenblatt](https://docs.rs-online.com/442d/0900766b80f75281.pdf),
[Molex](https://www.molex.com/en-us/products/part-detail/470541000)) —
passt auf die gemessenen 10,8 mm. Vermutet: das Teil auf dem Foto ist
genau dieses schwarze 4-fach-Gehäuse; Ausschluss Kandidate
JST XH (nur Naturfarbe, 2,5 mm) und Molex SL 70107-0003 (schwarz, 4-fach,
2,54 mm) durch Eingeprägtes auf dem Gehäuse oder Probestecken.

**Korrektur zu unten:** Die Annahme „beide Enden desselben Kabels, gleiches
Raster" ist damit **widerlegt** — das schwarze Mainboard-Ende ist XH
(2,5 mm; Alternativ lesung KK 254, 2,54 mm), der weiße Zwischenstecker
bleibt die offene Mini-Fit/Micro-Fit-Frage. CN6 auf der Platine ist damit
das Gegenstück einer XH-/KK-Stiftleiste, nicht einer Mini-Fit-Leiste.

## Vermutet

**Kodierung und Raster der Zwischen-Stecker.** Die Kammern (zwei eckig,
zwei abgeschrägt) kommen nur von Mini-Fit Jr. (4,2 mm) und Micro-Fit 3.0
(3,0 mm) und deren Nachbauten — steht so schon in
[`bauteile.md`](bauteile.md). Neu: die **Proportionen im Foto** sprechen
gegen Micro-Fit. Kammer-Abstand ≈ 2,9 × Ader-Ø (aus Foto 1 gemessen); bei
üblichem 22–24-AWG-Kabelmaterial (Isolation ≈ 1,3–1,6 mm) ergäbe das ≈
3,8–4,6 mm Raster → passt zu Mini-Fit Jr., würde bei Micro-Fit 3.0 nur
Ader-Ø ≤ 1,0 mm (ab 26 AWG) zulassen — für eine +5-V-Leitung
unwahrscheinlich dünn. **Mini-Fit Jr. bleibt die Arbeitshypothese**,
jetzt mit Stützwinkel statt nur „Micro-Fit ist schwarz".

**CN6 = Gegenstück zum schwarzen Gehäuseteil, 2,54-mm-Familie.** Das
schwarze Gehäuseteil rastet nur in einen passenden Stiftleisten-Stecker;
auf dem Board-Foto ([`bilder/mainboard/ersatz_6731.jpg`](bilder/mainboard/ersatz_6731.jpg),
CN6 zwischen CN13 und CN7) sitzt ein schwarzer, 4-poliger, verschlossener
Stecker mit Rastnasen — konsistent mit einem KK-254-Header (2,54 mm),
nicht mit offener Leiste. Das Steckersymbol auf dem Deckel-Aufkleber ist
generisch und sagt nichts.

**Kaffee-Netz leads (schwach).** *gnidnu* schreibt in
[„Bezzera Matrix DE nach 3 Jahren defekt"](https://kaffee-netz.de/threads/bezzera-matrix-de-nach-3-jahren-defekt.146541/)
von „Molex Mini-Fit o. ä." — aber für die Außenkontakt-auf-FFC-Übersetzung
einer andern Maschine, nicht für dieses Kabel. Nur als Lead notiert.

## Entscheidung des Eigentümers (24.12.2026): Abgriff nur am CN6-Ende

Das Display ist schwer zugänglich; am weißen Zwischenstecker wird nicht
hantiert. Der Bridge-Abgriff sitzt ausschließlich zwischen Mainboard (CN6)
und diesem schwarzen XH-Kabelende. Die offene Mini-Fit/Micro-Fit-Frage des
Zwischensteckers ist damit **bewusst irrelevant** für dieses Projekt und
bleibt unbeantwortet (die Messschieber-Punkte unten gelten nur noch für
wer später dort abgreift).

**Pegel-Teiler am Abgriff (Bestand des Eigentümers, 24.12.2026):** 22 kΩ
series + 47 kΩ nach GND (Verhältnis 0,681 → 3,27 V bei 4,8 V; Thévenin
15 kΩ → Anstiegsflanke ~1 µs ≈ 13 % der 8,68-µs-Bitzeit bei 115200).
Gleiche Topologie wie der hauseigene Teiler 10 k/20 k (README-Messsection,
Bridge-GPIO17), nur andere Widerstandswerte. Nur die Richtung
Mainboard→ESP; Display→ESP (3,2 V) und ESP→Mainboard (3,3 V) laufen direkt.

## Wie mit dem Messschieber prüfen

1. **Raster Zwischenstecker:** über die vier Kammern außen messen:
   **12,6 mm = Mini-Fit Jr.**, **9,0 mm = Micro-Fit 3.0** (steht schon in
   [`bauteile.md`](bauteile.md)). Alternativ Pin-zu-Pin-Mitte: 4,2 vs. 3,0 mm.
2. **CN6 auf der Platine:** erledigt durch die Messung vom 24.12.2026 —
   2,54 mm Raster; KK-254-Headererwartung. Nur noch sicherheitshalber
   gegenprüfen: schwarzes Kabelgehäuse muss auf den CN6-Stiftleisten rasten.
3. **Kontaktbreite** (nur noch für den weißen Zwischenstecker):
   Mini-Fit-Jr.-Kontakten ≈ 1,1–1,2 mm (für 18–24 AWG),
   Micro-Fit ≈ 0,6 mm (20–26 AWG). Bei abgezogenem Stecker mit Schieblehre
   am Kontakt messen.
4. **Passprobe** (nur noch für den weißen Zwischenstecker): ein
   Mini-Fit-Jr.-Buchsengehäuse 1×4 (39-01-4040) und ein
   Micro-Fit-3.0-Gegenstück (43645-0400) probar; Teilenummern aus der
   Tabelle in [`bauteile.md`](bauteile.md). Für das schwarze Ende:
   XH-4-fach-Header (B4B-XH-A) oder einfache 2,54-mm-Leiste auf CN6
   stecken — rastet/sitzt er, ist die Familie bestätigt.
5. **Adern-Ø** mit dem Messschieber gegen die 1,3–1,6-mm-Erwartung
   (22–24 AWG) prüfen — stützt Punkt 2 oben.