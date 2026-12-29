"""Build the portable code with the host compiler. No ESP-IDF or board required."""
import os
import shutil
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MODULES = ["rf_protocols", "rf_analyzer", "profile_manager", "cc1101", "cli"]
SOURCES = ["rf_protocols/rf_protocols.c", "rf_analyzer/rf_analyzer.c",
           "profile_manager/profiles.c", "profile_manager/storage.c", "cc1101/modem.c",
           "cc1101/cc1101.c", "cli/line.c"]

compiler = shutil.which(os.environ.get("CC", "gcc"))
if not compiler:
    raise SystemExit("Install gcc or set CC to a C11 compiler.")
if os.name == "nt":
    # Prefer the compiler's own DLLs over other tools' versions of libwinpthread etc.
    os.environ["PATH"] = str(Path(compiler).parent) + os.pathsep + os.environ["PATH"]

with tempfile.TemporaryDirectory(dir=ROOT) as folder:
    binary = Path(folder) / ("tests.exe" if os.name == "nt" else "tests")
    subprocess.run([compiler, "-std=c11", "-O2", "-Wall",
                    "-Wextra", "-Werror", "-pedantic", "-Itests/fakes",
                    *[f"-Icomponents/{m}/include" for m in MODULES],
                    *[f"components/{s}" for s in SOURCES],
                    "tests/test_core.c", "tests/test_spi.c", "-o", str(binary)], check=True, cwd=ROOT)
    subprocess.run([str(binary)], check=True, cwd=ROOT)
