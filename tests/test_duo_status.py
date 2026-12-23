"""Tests fuer den Maschinenzustand-Kern `components/duo_bridge/duo_status.h` (Issue #15).

Aussen am Kern: der reine Zustand, den Rahmen der Leitung gefuettert, meldt
was die Entities brauchten — Temperaturen/Druck aus dem Statusblock VP 0x0050,
Zustand/Alarm aus der Seite, Bezugs-Erkennung ueber Seite x06, Zaehler,
Bereit — und die Injektions-Rahmen (Maschine an/aus, Uhr stellen, Tastencode)
byte-genau. Grosse Zahlen kommen aus den Arduino-Decode-Pfaden
(bridge/duo_bridge: zusatz.h, shots.h, profile.h).

Der Host-Harness `tests/host/duo_status_harness.cpp` wird ueber das
gemeinsame Harness-Boilerplate (`tests/harness_build.py`) gebaut und
gefuettert. Lauf: `python3 -m unittest discover -s tests` (benoetigt g++).
"""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HARNESS_SRC = ROOT / "tests" / "host" / "duo_status_harness.cpp"

sys.path.insert(0, str(ROOT / "tests"))
from harness_build import HarnessTestBase  # noqa: E402


class ZustandTest(HarnessTestBase):
    HARNESS_SRC = HARNESS_SRC

    def test_harness(self):
        r = self._run()
        self.assertNotIn("FAIL", r.stdout)


if __name__ == "__main__":
    unittest.main()