#!/usr/bin/env python3
"""Every tunable as our program has it after loading the player's own balance file, against what tools/tunables.py lists.

    MSR_DUMP=/path/to/dump.3ds MSR_CODE_BIN=/path/to/code.bin MSR_PROGRAM=build/shipped_values_probe \\
        python3 tests/tunables/shipped_values.py

Names what differs, never a value.
"""
import os
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import packs  # noqa: E402
import reflection  # noqa: E402
import tunables  # noqa: E402


def main():
    values = tunables.read_file(tunables.shipped_file(packs.RomFs(os.environ["MSR_DUMP"]))[0])
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.read()
    rows, refused = tunables.compare(reader, values)
    wanted, counts = {}, Counter()
    for row in rows:
        text, bits = row.get("shipped", row["default"]), row.get("shipped_bits", row["default_bits"])
        wanted[row["path"], row["field"]] = text if row["type"] == "s" else bits
    for path, *_ in values:
        counts[path] += 1
    for row in refused:
        counts[row["path"]] -= 1

    with tempfile.TemporaryDirectory() as folder:
        run = subprocess.run([os.environ["MSR_PROGRAM"], os.environ["MSR_DUMP"], folder + "/"], stdout=subprocess.PIPE)
    lines = [line.split("\t") for line in run.stdout.decode().splitlines()]
    if run.returncode:
        sys.exit(f"FAIL: our program ended with {run.returncode}: {run.stdout[-200:]}")
    ours = {(path, field): value for kind, path, field, *value in lines if kind == "field" for value in value}
    our_counts = {path: int(n) for kind, path, n, *_ in lines if kind == "count"}

    faults = [f"{' '.join(key)}: only in {'the original' if key in wanted else 'ours'}" for key in wanted.keys() ^ ours.keys()]
    faults += [f"{' '.join(key)}: another value" for key in wanted.keys() & ours.keys() if wanted[key] != ours[key]]
    faults += [f"{path}: {n} values taken, not {counts[path]}" for path, n in our_counts.items() if n != counts[path]]
    for text in sorted(faults):
        print("FAIL:", text)
    print(f"{len(ours)} fields of {len(our_counts)} tunables, {sum(our_counts.values())} values taken, {len(faults)} faults")
    return 1 if faults or len(ours) != len(rows) else 0


if __name__ == "__main__":
    sys.exit(main())
