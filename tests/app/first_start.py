#!/usr/bin/env python3
"""The page that asks for the player's copy, shown one made-up file after another: each refusal has a sentence of its own.

Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM. MSR_PICTURES names a folder for pictures of the page, to look at."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import made_up_dump

TITLE, CODE_SIZE = 0x00040000001BB200, 6754304
OTHER_TITLE = 0x0004000000FF1200


def main():
    with tempfile.TemporaryDirectory() as scratch:
        folder = Path(scratch)
        right = made_up_dump.make(b"not the code", TITLE, b"CTR-P-A9AE")
        files = {   # its bytes, and what the page must say
            "gone.3ds": (None, "can't be read: " + str(folder / "gone.3ds")),
            "notes.3ds": (b"hello " * 200, "isn't a 3DS game: notes.3ds"),
            "empty.3ds": (b"", "isn't a 3DS game: empty.3ds"),
            "other ü.3ds": (made_up_dump.make(b"x", OTHER_TITLE, b"CTR-P-TESE"), "a different game: other ü.3ds (CTR-P-TESE, USA)"),
            "europe.3ds": (made_up_dump.make(b"x", OTHER_TITLE, b"CTR-P-A9AP"), "another region's release: europe.3ds (Europe, CTR-P-A9AP)"),
            "locked.3ds": (made_up_dump.make(b"x", TITLE, b"CTR-P-A9AE", encrypted=True), "still encrypted, or damaged: locked.3ds"),
            "updated.3ds": (right, "isn't the original version 0: updated.3ds"),
            "changed.3ds": (made_up_dump.make(bytes(CODE_SIZE), TITLE, b"CTR-P-A9AE"), "isn't the original version 0: changed.3ds"),
            "short.3ds": (right[:-0x200], "damaged or cut short: short.3ds"),
            "no code.3ds": (made_up_dump.make(None, TITLE, b"CTR-P-A9AE"), "code can't be read from this dump, so it is damaged or incomplete: no code.3ds"),
        }
        for name, (data, _) in files.items():
            if data is not None:
                (folder / name).write_bytes(data)
        before = {path: path.read_bytes() for path in folder.iterdir()}
        done = subprocess.run([os.environ["MSR_PROGRAM"], "shared/strings.csv", os.environ.get("MSR_PICTURES", ""), *(str(folder / name) for name in files)], capture_output=True, timeout=60)
        said = done.stdout.decode("utf-8").splitlines()
        wrong = [] if done.returncode == 0 and len(said) == len(files) + 1 else [f"exit code {done.returncode}", *said, done.stderr.decode("utf-8")]
        for (name, (_, words)), line in zip(files.items(), said):
            if words not in line or (str(folder) in line) != (name == "gone.3ds"):
                wrong.append(f"{name}: {line}")
        if before != {path: path.read_bytes() for path in folder.iterdir()}:
            wrong.append("a file was changed")
    print("\n".join(wrong) or f"{len(files)} files refused, each in its own words")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
