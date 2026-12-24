"""Seam-2-Test (Spec #11, Issue #17): die Referenz-YAMLs pro Board bestehen
`esphome config` - Schema-, id- und Entity-Regressions fallen so im Build
durch. Der Test ruft `tests/validate-yamls.sh` auf und wird uebersprungen,
wenn kein ESPHome-Binaer verfuegbar ist ($ESPHOME_BIN oder `esphome` im PATH),
damit `python3 -m unittest discover -s tests` auch ohne ESPHome-Umgebung
gruen bleibt.

`esphome compile` ist hier nicht Teil des lokalen Gates (ESP-IDF-Toolchain-
Download noetig, lokal nicht installiert) - dokumentierte Luecke. Compile
liefert der CI-Job `compile` in .github/workflows/yamls.yml (alle beiden
Referenz-YAMLs, gepinnt auf ESPHome 2026.12.2).
"""

import os
import shutil
import subprocess
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
SCRIPT = REPO / "tests" / "validate-yamls.sh"


def _esphome_bin() -> str | None:
    candidate = os.environ.get("ESPHOME_BIN")
    if candidate and (Path(candidate).exists() or shutil.which(candidate)):
        return candidate
    return shutil.which("esphome")


@unittest.skipIf(
    not SCRIPT.exists(), "tests/validate-yamls.sh fehlt"
)
class TestReferenceYamls(unittest.TestCase):
    def test_all_reference_yamls_config_valid(self):
        esphome = _esphome_bin()
        if esphome is None:
            self.skipTest("esphome nicht gefunden (ESPHOME_BIN oder PATH)")
        env = dict(os.environ, ESPHOME_BIN=esphome)
        result = subprocess.run(
            ["bash", str(SCRIPT)],
            cwd=REPO,
            env=env,
            capture_output=True,
            text=True,
            timeout=600,
        )
        self.assertEqual(
            result.returncode,
            0,
            msg=f"validate-yamls.sh fehlgeschlagen:\n{result.stdout}\n{result.stderr}",
        )


if __name__ == "__main__":
    unittest.main()
