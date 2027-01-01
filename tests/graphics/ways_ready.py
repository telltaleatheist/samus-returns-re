#!/usr/bin/env python3
"""Every material in the player's copy, of models and of effects: whether the ways it is drawn in are among those made before the first picture (ways_ready_probe.cpp).

    MSR_DUMP=/path/to/dump.3ds MSR_PROGRAM=build/ways_ready_probe python3 tests/graphics/ways_ready.py"""
import os
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import packs  # noqa: E402

KINDS = {b"MMDL": b"m", b"MPSY": b"p"}


def files():
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in packs.packs_of(rom):
        pack = rom.read(path)
        for name, start, end in packs.read_pack(pack):
            kind = KINDS.get(pack[start:start + 4])
            if kind and name not in seen:
                seen.add(name)
                yield kind + struct.pack("<I", end - start) + pack[start:end]


asked = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(files()), stdout=subprocess.PIPE)
print(asked.stdout.decode(), end="")
sys.exit(asked.returncode)
