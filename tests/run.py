"""Run focused library regressions with a native GCC compiler and Python 3."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory(prefix="max7219-tests-") as directory:
    exe = Path(directory) / ("test.exe" if os.name == "nt" else "test")
    subprocess.run([
        os.environ.get("CC", "gcc"), "-std=c11", "-O2", "-Wall", "-Wextra",
        "-Werror", "-Wconversion", "-Wshadow", "-Wpedantic",
        '-DMAX7219_HAL_HEADER="hal_stub.h"', "-Itests", "-ICore/Inc",
        "Core/Src/MAX7219.c", "tests/test_scroll_state.c", "-o", str(exe),
    ], cwd=root, check=True)
    subprocess.run([str(exe)], check=True)
