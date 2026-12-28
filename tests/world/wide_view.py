#!/usr/bin/env python3
"""The wider view of ours (src/game/graphics/beside_view.h) changes what is drawn and nothing else: the game itself with the same keys, once with the 3DS's view and once with the wider one, in three levels. After each step
the state has to be the same: every actor with its place, energy, action, sleep and steps, what the camera is said to see, the camera, and the next number of the game's one random row. And the wider one has to have drawn
something that only it sees, or the test says nothing. What both draw is drawn as many points from the middle in either (compare_drawing in the program), and a fade covers all of the view.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import re
import subprocess
import sys

LEVELS, STEPS, BESIDE = ("s000_surface", "s010_area1", "s025_area2b"), 3000, 13


def run(level, points):
    done = subprocess.run([os.environ["MSR_PROGRAM"], level, str(points)], capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"{level} with {points}: {done.returncode} {done.stderr[-2000:]}")
    lines = done.stdout.splitlines()
    return [line for line in lines if " things " in line], [int(n) for n in re.findall(r"\d+", next(line for line in lines if line.startswith("drawn: ")))]


total = 0
for level in LEVELS:
    (narrow, drawn), (wide, drawn_wide) = run(level, 0), run(level, BESIDE)
    if len(narrow) < STEPS - 50 or len(narrow) != len(wide):
        sys.exit(f"{level}: {len(narrow)} and {len(wide)} steps")
    for a, b in zip(narrow, wide):
        if a != b:
            sys.exit(f"{level}: another state\n  as on the 3DS: {a}\n  wider:         {b}")
    if drawn[1] or not drawn_wide[1] or drawn_wide[0] <= drawn[0] or drawn[2] < 30 or drawn_wide[2] != drawn[2] or drawn[3] or drawn_wide[3]:
        sys.exit(f"{level}: nothing to tell: drawn {drawn} and {drawn_wide}")
    print(f"{level}: {len(narrow)} steps alike; {drawn[0]} draws, {drawn_wide[0]} in the wider view, with {drawn_wide[1]} times a model only at the sides")
    total += len(narrow)
print(f"{total} steps alike with either view")
