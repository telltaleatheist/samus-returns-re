#!/usr/bin/env python3
"""Makes a WAV file of one sound of your own dump of the game, by our mixer (docs/audio.md). Nothing is played.

    sound_to_wav.py DUMP NAME OUT.wav [--music] [--seconds N]

NAME is the file's path in the RomFS, loose or in a pack, as `packs.py DUMP find NAME` takes it. OUT is the game's own sound: it
must lie outside the repository. Needs the test program: ninja -C build sound_to_wav."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

import packs

ROOT = Path(__file__).resolve().parents[1]


def find(rom, name):
    if name in rom.files:
        return rom.read(name)
    for path in rom.files:
        if path.endswith(".pkg"):
            data = rom.read(path)
            for which, start, end in packs.read_pack(data):
                if which == packs.name_hash(name):
                    return data[start:end]
    raise packs.BadFile("the dump has no " + name)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("dump")
    parser.add_argument("name")
    parser.add_argument("out", type=Path)
    parser.add_argument("--music", action="store_true", help="stereo and repeated, as the game plays its music")
    parser.add_argument("--seconds", type=float, default=5)
    given = parser.parse_args()
    out = given.out.resolve()
    if ROOT in out.parents:
        sys.exit("the game's sounds don't belong in the repository: name a place outside it")
    dump = os.environ["MSR_DUMP"] if given.dump == "-" else given.dump
    program = Path(os.environ.get("MSR_BUILD", ROOT / "build")) / "sound_to_wav"
    data = find(packs.RomFs(dump), given.name)
    sys.exit(subprocess.run([program, "music" if given.music else "effect", str(given.seconds), out], input=data).returncode)


if __name__ == "__main__":
    try:
        main()
    except packs.BadFile as error:
        sys.exit(str(error))
