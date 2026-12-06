#!/usr/bin/env python3
"""Compile and exercise the IT8951 4bpp image packing and grayscale host checks."""
from pathlib import Path
import os
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
LIB = HERE.parents[1]
with tempfile.TemporaryDirectory(prefix="freeink-it8951-test-") as directory:
    exe = Path(directory) / "test_it8951"
    command = [
        os.environ.get("CXX", "c++"),
        "-std=c++17",
        "-Wall",
        "-Wextra",
        "-Wno-unused-parameter",
        "-DARDUINO=1",
        "-DFREEINK_DRIVER_IT8951=1",
        "-I" + str(HERE / "it8951_stubs"),
        "-I" + str(LIB / "src"),
        "-I" + str(LIB / "include"),
        str(HERE / "test_it8951.cpp"),
        str(LIB / "src/driver/It8951Driver.cpp"),
        "-o",
        str(exe),
    ]
    subprocess.run(command, check=True)
    subprocess.run([str(exe)], check=True)
    print("IT8951 4bpp packing, strip grayscale, and B/W fallback checks passed")
