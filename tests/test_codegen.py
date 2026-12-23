"""Codegen-Regression (Issue-CI-Lauf 51352384745): `esphome compile
--only-generate` auf einem Referenz-YAML, dann prueft die erzeugte main.cpp:

- state_class wird als Enum (``sensor::STATE_CLASS_*``) und nicht als
  Rohstring an ``set_state_class`` übergeben — Rohstrings waren der
  Compile-Fehler ``cannot convert 'const char [N]' to 'StateClass'``.
- Der Uhr-Button bekommt die Bridge im Konstruktor
  (``DuoClockButton(duo_bridge_duobridge_id)``) — ohne passenden Konstruktor
  war codegen zwar ok, aber der C++-Compile rot (``no matching function``).

Übersprungen ohne ESPHome-Binäry ($ESPHOME_BIN oder `esphome` im PATH), wie
test_yamls.py.
"""

import os
import shutil
import subprocess
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
YAML = REPO / "components" / "duo_bridge" / "atom-s3-lite.yaml"
MAIN_CPP = REPO / "components" / "duo_bridge" / ".esphome" / "build" / "duo-bridge" / "src" / "main.cpp"


def _esphome_bin() -> str | None:
    candidate = os.environ.get("ESPHOME_BIN")
    if candidate and (Path(candidate).exists() or shutil.which(candidate)):
        return candidate
    return shutil.which("esphome")


@unittest.skipIf(not YAML.exists(), f"{YAML.name} fehlt")
class TestGeneratedMainCpp(unittest.TestCase):
    def test_state_class_and_clock_button_codegen(self):
        esphome = _esphome_bin()
        if esphome is None:
            self.skipTest("esphome nicht gefunden (ESPHOME_BIN oder PATH)")
        result = subprocess.run(
            [esphome, "compile", "--only-generate", str(YAML)],
            cwd=REPO,
            capture_output=True,
            text=True,
            timeout=600,
        )
        self.assertEqual(
            result.returncode, 0,
            msg=f"esphome compile --only-generate fehlgeschlagen:\n{result.stdout}\n{result.stderr}",
        )
        self.assertTrue(MAIN_CPP.exists(), f"{MAIN_CPP} nicht erzeugt")
        cpp = MAIN_CPP.read_text()
        # state_class als Enum, nie als Rohstring.
        self.assertIn("set_state_class(sensor::STATE_CLASS_MEASUREMENT)", cpp)
        self.assertIn("set_state_class(sensor::STATE_CLASS_TOTAL_INCREASING)", cpp)
        self.assertNotIn('set_state_class("', cpp)
        # Uhr-Button mit Bridge im Konstruktor.
        self.assertIn("DuoClockButton(duo_bridge_duobridge_id)", cpp)


if __name__ == "__main__":
    unittest.main()