#!/usr/bin/env python3
"""Our rand and srand (src/crt/random.cpp) against the original's: 0x00103580 and 0x00101000, both Thumb.

The original's keep their state in the game's own data. It is checked by the numbers: 400 after each seed, seven times
around the 55 words. The first 400 come before any seed, so after what the C library does at the start (0x0010102C).
"""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import lua_diff  # noqa: E402

COUNT = 400


def main():
    rng = random.Random(37)
    # Edges, then seeds of every size. The engine's own seeds: not checked.
    seeds = [0, 1, 2, 42, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF] + [rng.getrandbits(32) >> rng.randrange(32) for _ in range(40)]
    done = subprocess.run([os.environ['MSR_PROGRAM'], 'random', str(COUNT), *map(str, seeds)], capture_output=True, check=True)
    ours = list(map(int, done.stdout.split()))
    game = lua_diff.Game(Path(os.environ['MSR_CODE_BIN']).read_bytes(), {})
    theirs = [game.call(lua_diff.RANDOM) for _ in range(COUNT)]
    for seed in seeds:
        game.call(lua_diff.SEED, seed)
        theirs += [game.call(lua_diff.RANDOM) for _ in range(COUNT)]
    wrong = [i for i, (a, b) in enumerate(zip(ours, theirs)) if a != b]
    if wrong or len(ours) != len(theirs):
        part, at = divmod(wrong[0] if wrong else 0, COUNT)
        print('FAIL: %d of %d numbers differ (ours gave %d); the first is number %d after %s: ours %d, the game %d' % (
            len(wrong), len(theirs), len(ours), at, 'seed 0x%X' % seeds[part - 1] if part else 'the start',
            ours[wrong[0]] if wrong else 0, theirs[wrong[0]] if wrong else 0))
        return 1
    print('%d numbers from the start and %d seeds' % (len(theirs), len(seeds)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
