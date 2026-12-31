#!/usr/bin/env python3
"""Our Lua as x86-64 against ours as ARM64, on what compare.py runs, by its rule for what may differ. It takes compare.py's
arguments, and gives MSR_PROGRAM all the scripts at once. With MSR_OUTPUTS, the files with what the ARM64 and the x86-64
program said to that, it compares them (docs/testing.md, "Both processors")."""
import os
from pathlib import Path
import struct
import subprocess
import sys

import compare
import lua_diff


def sized(data):
    return struct.pack('<I', len(data)) + data


def parts(output):
    found, at = [], 0
    while at + 4 <= len(output):
        size, = struct.unpack_from('<I', output, at)
        found.append(output[at + 4:at + 4 + size])
        at += 4 + size
    return found


def give(paths, probe, _code):
    subprocess.run([probe, 'all'], input=b''.join(sized(p.name.encode()) + sized(p.read_bytes()) for p in paths), check=True)
    return 0


def both(paths, _probe, _code):
    sides = [parts(Path(file).read_bytes()) for file in os.environ['MSR_OUTPUTS'].split(os.pathsep)]
    if any(len(side) != 2 * len(paths) for side in sides):
        print('FAIL: %d scripts, but %d answers as ARM64 and %d as x86-64' % (len(paths), len(sides[0]), len(sides[1])))
        return 1
    failed = lines = 0
    for i, (one, other) in enumerate(zip(*sides)):
        path, mode = paths[i // 2], ('dump', 'run')[i % 2]
        a, b = [one], [other]
        if mode == 'run':
            a, b = (lua_diff.plain(side).split(b'\n') for side in (one, other))
            lines += len(a)
        wrong = [(n, x, y) for n, (x, y) in enumerate(zip(a, b), 1) if x != y and not (mode == 'run' and compare.allowed(x, y))]
        if len(a) != len(b):
            wrong.append((0, b'%d lines' % len(a), b'%d lines' % len(b)))
        for n, x, y in wrong[:12]:
            print('FAIL: %s, %s, line %d\n    ARM64, and the game %.200s\n    x86-64 %.200s' % (path.name, mode, n, x.decode('latin1'), y.decode('latin1')))
        failed += bool(wrong)
    print('%d scripts, %d lines, %d outputs different' % (len(paths), lines, failed))
    return failed


if __name__ == '__main__':
    compare.compare = both if 'MSR_OUTPUTS' in os.environ else give
    sys.exit(compare.main())
