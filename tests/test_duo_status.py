"""Tests fuer den Maschinenzustand-Kern `components/duo_bridge/duo_status.h` (Issue #15).

Aussen am Kern: der reine Zustand, den Rahmen der Leitung gefuettert, meldt
was die Entities brauchten — Temperaturen/Druck aus dem Statusblock VP 0x0050,
Zustand/Alarm aus der Seite, Bezugs-Erkennung ueber Seite x06, Zaehler,
Bereit — und die Injektions-Rahmen (Maschine an/aus, Uhr stellen, Tastencode)
byte-genau. Grosse Zahlen kommen aus den Arduino-Decode-Pfaden
(bridge/duo_bridge: zusatz.h, shots.h, profile.h).

Der Host-Harness `tests/host/duo_status_harness.cpp` wird mit g++ gebaut und
gefueltert. Lauf: `python3 -m unittest discover -s tests` (benoetigt g++).
"""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HARNESS_SRC = ROOT / "tests" / "host" / "duo_status_harness.cpp"
CORE_DIR = ROOT / "components" / "duo_bridge"


class ZustandTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._tmp = tempfile.TemporaryDirectory(prefix="duo-status-")
        exe = Path(cls._tmp.name) / "duo_status_harness"
        subprocess.run(
            ["g++", "-std=c++17", "-O1", str(HARNESS_SRC), f"-I{CORE_DIR}", "-o", str(exe)],
            check=True,
            capture_output=True,
        )
        cls.exe = exe

    @classmethod
    def tearDownClass(cls):
        cls._tmp.cleanup()

    def test_harness(self):
        r = subprocess.run([str(self.exe)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, f"harness fehlgeschlagen:\n{r.stdout}\n{r.stderr}")
        self.assertNotIn("FAIL", r.stdout)


if __name__ == "__main__":
    unittest.main()