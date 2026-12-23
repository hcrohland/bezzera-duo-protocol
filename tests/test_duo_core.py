"""Tests fuer den reinen Protokoll-Kern `components/duo_bridge/duo_core.h` (Issue #13).

Der Kern haengt frei von ESPHome-APIs: Rahmen-Parser (Port von
`DuoFrameSync` auf `probe/duo-probe`) plus transparenter Relay mit
Override-Injektion (Modus 0). Getestet wird aussen am Kern: was auf die
ferne Seite ausgegeben wird und welche Rahmen dekodiert werden — nie
innerer Zustand.

Der Host-Harness `tests/host/duo_core_harness.cpp` (Vorlage: `replay.cpp`
auf `probe/duo-probe`) wird hier mit g++ gebaut und gefuettert:

  - Ohne Argument: synthetische Byte-Fluss-Tests (Rahmendekodierung,
    Kopfkandidaten/Stoerungsreparatur, Relay-Transparenz, Override,
    eigene Anfragen, Kopfreparatur mainboardseitig auf dem Draht,
    Stall-Flush).
  - `replay --display A|M Mitschnitt.log`: echte Mitschnitte
    (`tools/sr2log.py` ueber `captures/*.sr`), Kennzahlen + dekodierte
    Rahmen als Text; Transparenz ist Teil des Harness-Exit-Codes.

Die Dekodierung wird gegen den unabhaengigen, bereits getesteten Decoder
`tools/duo_sniff.py` gegengeprueft. Lauf:
`python3 -m unittest discover -s tests` (benoetigt g++).
"""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HARNESS_SRC = ROOT / "tests" / "host" / "duo_core_harness.cpp"
CORE_DIR = ROOT / "components" / "duo_bridge"
CAPTURES = ROOT / "captures"

sys.path.insert(0, str(ROOT / "tools"))
import duo_sniff as ds  # noqa: E402


def build_harness(ziel: Path) -> Path:
    exe = ziel / "duo_core_harness"
    subprocess.run(
        ["g++", "-std=c++17", "-O1", str(HARNESS_SRC), f"-I{CORE_DIR}", "-o", str(exe)],
        check=True,
    )
    return exe


def sr_log(sr_datei: Path, *argv: str) -> list[str]:
    """tools/sr2log.py-Ausgabe einer .sr-Datei als Zeilenliste."""
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "sr2log.py"), *argv, str(sr_datei)],
                       capture_output=True, text=True, check=True)
    return r.stdout.splitlines()


class KernTestBase(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._tmp = tempfile.TemporaryDirectory(prefix="duo-core-")
        cls.exe = build_harness(Path(cls._tmp.name))

    @classmethod
    def tearDownClass(cls):
        cls._tmp.cleanup()

    def _run(self, *argv: str) -> subprocess.CompletedProcess:
        r = subprocess.run([str(self.exe), *argv], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, f"harness fehlgeschlagen:\n{r.stdout}\n{r.stderr}")
        return r

    def _replay(self, zeilen: list[str], display: str) -> dict:
        """Harness-Replay ueber eine sr2log-Ausgabe; Metriken als dict."""
        log = Path(self._tmp.name) / "capture.log"
        log.write_text("\n".join(zeilen) + "\n")
        r = self._run("replay", "--display", display, str(log))
        m: dict = {"frames": {}, "cmds": {}, "repaired": {}, "input": {}, "rahmen": {}}
        m["rahmen"] = {"display": [], "mainboard": []}
        for z in r.stdout.splitlines():
            teile = z.split()
            if teile[0] == "frame":
                m["rahmen"][teile[1]].append((int(teile[2], 16), bytes.fromhex("".join(teile[3:]))))
            elif teile[0] == "cmds":
                m["cmds"][teile[1]] = {int(k.split(":")[0], 16): int(v)
                                       for k, v in (t.split(":") for t in teile[2:])}
            elif teile[0] in ("frames", "repaired", "input"):
                m[teile[0]][teile[1]] = int(teile[2])
            elif teile[0] == "echo":
                self.assertEqual(teile[2], "ok",
                                 f"Relay nicht transparent zur Seite {teile[1]}")
        return m


class SynthetischeKernTests(KernTestBase):
    def test_synthetische_kern_tests(self):
        self._run()


def duo_sniff_nutzdaten(zeilen: list[str], kanal: str) -> list[bytes]:
    """Rahmen-Nutzdaten (cmd + Daten) je Richtung aus tools/duo_sniff.py."""
    frames = [e for e in ds.lese_log(zeilen)
              if isinstance(e, ds.Frame) and e.richtung == kanal]
    parser = ds.DgusParser(ds.dgus_kopf_erkennen(frames))
    return [bytes([r.cmd]) + r.nutz for fr in frames for r in parser.feed(fr)]


class MitschnittTests(KernTestBase):
    """Assertion 1+3 auf echten Captures: Dekodierung und Transparenz.

    Die Kommandomix-Zahlen stammen aus dem Vorgaenger-Replay auf
    `probe/duo-probe` (Probe ueber alle Kanaele); zusaetzlich wird Rahmen
    fuer Rahmen gegen duo_sniff gegengeprueft.
    """

    def test_boot(self):
        zeilen = sr_log(CAPTURES / "boot.sr", "--baud", "115200")
        m = self._replay(zeilen, display="A")
        self.assertEqual(m["cmds"]["display"], {0x81: 2, 0x83: 1336})
        self.assertEqual(m["cmds"]["mainboard"], {0x80: 5, 0x81: 2, 0x82: 342, 0x83: 1336})
        self.assertEqual(m["repaired"], {"display": 0, "mainboard": 0})
        self.vergleiche(zeilen, m, {"display": "A", "mainboard": "B"})

    def test_tank(self):
        zeilen = sr_log(CAPTURES / "tank.sr", "--baud", "115200")
        m = self._replay(zeilen, display="A")
        self.assertEqual(m["cmds"]["mainboard"], {0x82: 30, 0x83: 121})
        self.vergleiche(zeilen, m, {"display": "A", "mainboard": "B"})

    def test_adern(self):
        # Mainboard-Verbindungstest: VP 0x0063 schreiben (Wert 0x15) und lesen.
        zeilen = sr_log(CAPTURES / "adern.sr", "--baud", "115200")
        m = self._replay(zeilen, display="A")
        self.assertEqual(m["cmds"]["display"], {0x82: 24, 0x83: 24})
        self.assertEqual(m["rahmen"]["display"][0][1], bytes.fromhex("82 00 63 00 15"))
        self.vergleiche(zeilen, m, {"display": "A", "mainboard": "B"})

    def test_home(self):
        # Capture lief mit 1 MHz, ist aber als 2 MHz beschriftet: 230400 dekodieren.
        zeilen = sr_log(CAPTURES / "home.sr", "--baud", "230400")
        m = self._replay(zeilen, display="B")
        self.assertEqual(m["cmds"]["display"], {0x82: 60, 0x83: 240})
        self.assertEqual(m["cmds"]["mainboard"], {0x83: 239})
        self.vergleiche(zeilen, m, {"display": "B", "mainboard": "A"})

    def test_neukabel(self):
        # D1 = Mainboard-TX, D2 = Display-TX -> Display ist Kanal B.
        zeilen = sr_log(CAPTURES / "neukabel.sr", "--baud", "115200", "--a", "1", "--b", "2")
        m = self._replay(zeilen, display="B")
        self.assertEqual(m["cmds"]["mainboard"], {0x82: 40, 0x83: 160})
        self.vergleiche(zeilen, m, {"display": "B", "mainboard": "A"})

    def vergleiche(self, zeilen: list[str], m: dict, kanaele: dict):
        for seite, kanal in kanaele.items():
            self.assertEqual(
                [nutz for _, nutz in m["rahmen"][seite]],
                duo_sniff_nutzdaten(zeilen, kanal),
                f"Rahmen {seite} != duo_sniff-Dekodierung",
            )


def stoere_erste_kopfbytes(zeilen: list[str], kanal: str) -> tuple[list[str], int]:
    """Ersetzt das Erste Byte (C6) echter Rahmen alternierend durch E2/E6.

    Rahmenanfaenge erkennt eine unabhaengige Heuristik (C6 A5, plausible
    Laenge, DGUS-Befehl 80..84 — analog ds.dgus_kopf_erkennen).
    """
    aus, anzahl = [], 0
    for z in zeilen:
        teile = z.split(maxsplit=2)
        if len(teile) < 3 or teile[1] != kanal or z.startswith("#"):
            aus.append(z)
            continue
        daten = [int(t, 16) for t in teile[2].split()]
        i = 0
        while i + 3 < len(daten):
            if (daten[i] == 0xC6 and daten[i + 1] == 0xA5
                    and 2 <= daten[i + 2] <= 0xF0 and 0x80 <= daten[i + 3] <= 0x84):
                daten[i] = 0xE2 if anzahl % 2 == 0 else 0xE6
                anzahl += 1
                i += 3 + daten[i + 2]
            else:
                i += 1
        aus.append(f"{teile[0]} {teile[1]} " + " ".join(f"{b:02x}" for b in daten))
    return aus, anzahl


class StoerungsReparaturTests(KernTestBase):
    """Assertion 2: gestoertes Erstes Byte wird per Lookahead repariert."""

    def test_boot_mit_gestoerten_kopfbytes(self):
        zeilen = sr_log(CAPTURES / "boot.sr", "--baud", "115200")
        sauber = self._replay(zeilen, display="A")
        gestoert, anzahl = stoere_erste_kopfbytes(zeilen, kanal="A")
        m = self._replay(gestoert, display="A")
        self.assertGreater(anzahl, 20, "zu wenige Rahmen gestoert")
        for seite in ("display", "mainboard"):
            self.assertEqual(m["frames"][seite], sauber["frames"][seite],
                             f"Rahmenzahl {seite} durch Stoerung geaendert")
            self.assertEqual(m["cmds"][seite], sauber["cmds"][seite])
        self.assertEqual(m["repaired"]["display"], anzahl,
                         "Reparaturzahl != Anzahl gestoerter Kopfbytes")
        # Dekodierte Nutzdaten identisch zum sauberen Lauf (Kopf C6 zuruecgerepariert)
        self.assertEqual([n for _, n in m["rahmen"]["display"]],
                         [n for _, n in sauber["rahmen"]["display"]])


if __name__ == "__main__":
    unittest.main()