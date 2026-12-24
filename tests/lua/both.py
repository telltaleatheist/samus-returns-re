#!/usr/bin/env python3
"""Our Lua as x86-64 against ours as ARM64, on what compare.py runs, by its rule for what may differ. It takes compare.py's
arguments; the programs are MSR_PROGRAM and MSR_PROGRAM_X86_64."""
import os
import subprocess
import sys

import compare
import lua_diff


def both(paths, probe, _code):
    failed = 0
    for path in paths:
        for mode in ('dump', 'run'):
            one, other = (subprocess.run([p, mode, str(path)], capture_output=True, timeout=lua_diff.TIMEOUT) for p in (probe, os.environ['MSR_PROGRAM_X86_64']))
            a, b = [one.stdout], [other.stdout]
            if mode == 'run':
                a, b = (lua_diff.plain(side[0]).split(b'\n') for side in (a, b))
            wrong = [(i, x, y) for i, (x, y) in enumerate(zip(a, b), 1) if x != y and not (mode == 'run' and compare.allowed(x, y))]
            if one.returncode != other.returncode or len(a) != len(b):
                wrong.append((0, b'exit code %d, %d lines' % (one.returncode, len(a)), b'exit code %d, %d lines' % (other.returncode, len(b))))
            for i, x, y in wrong[:12]:
                print('FAIL: %s, %s, line %d\n    ARM64, and the game %.200s\n    x86-64 %.200s' % (path.name, mode, i, x.decode('latin1'), y.decode('latin1')))
            failed += bool(wrong)
    print('%d scripts, %d outputs different' % (len(paths), failed))
    return failed


if __name__ == '__main__':
    compare.compare = both
    sys.exit(compare.main())
