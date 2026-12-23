"""Gemeinsames Harness-Boilerplate fuer die Host-Tests der reinen Kerne (Review #8).

`test_duo_core.py` und `test_duo_status.py` bauen jeweils einen C++-Harness
mit g++ und fuettet ihn; Bauen, Tempdir und Lauf-Assertion leben hier einmal.
Nicht test-discovery-konform (kein `test_`-Prefix), daher keine eigenen Tests.
"""

import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE_DIR = ROOT / "components" / "duo_bridge"


def build_harness(src: Path, ziel_dir: Path, name: str) -> Path:
    """Baut einen C++-Harness mit g++ gegen die Komponenten-Kerne; gibt den Pfad zur Executable zurueck."""
    exe = ziel_dir / name
    subprocess.run(
        ["g++", "-std=c++17", "-O1", str(src), f"-I{CORE_DIR}", "-o", str(exe)],
        check=True,
        capture_output=True,
    )
    return exe


class HarnessTestBase(unittest.TestCase):
    """Baut `HARNESS_SRC` einmal pro Klasse in eine Tempdir; `_run` erzwingt rc == 0."""

    HARNESS_SRC: Path

    @classmethod
    def setUpClass(cls):
        cls._tmp = tempfile.TemporaryDirectory(prefix="duo-host-")
        cls.exe = build_harness(cls.HARNESS_SRC, Path(cls._tmp.name), cls.HARNESS_SRC.stem)

    @classmethod
    def tearDownClass(cls):
        cls._tmp.cleanup()

    def _run(self, *argv: str) -> subprocess.CompletedProcess:
        r = subprocess.run([str(self.exe), *argv], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, f"harness fehlgeschlagen:\n{r.stdout}\n{r.stderr}")
        return r