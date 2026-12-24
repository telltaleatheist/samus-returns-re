#!/usr/bin/env python3
"""Our main loop as x86-64 (MSR_PROGRAM_X86_64) against ours as ARM64 (MSR_PROGRAM), on loop_order.py's cases."""
import os
import subprocess
import sys

import loop_order

lines = "".join(" ".join([kind, *(f"{k}={v}" for k, v in given.items())]) + "\n" for kind, given in loop_order.cases())
one, other = (subprocess.run([os.environ[name]], input=lines, capture_output=True, text=True, check=True).stdout.splitlines()
              for name in ("MSR_PROGRAM", "MSR_PROGRAM_X86_64"))
if one != other:
    at = next((i for i, (a, b) in enumerate(zip(one, other)) if a != b), min(len(one), len(other)))
    sys.exit(f"line {at} of {len(one)}: ARM64, and the original, {one[at:at + 1]}; x86-64 {other[at:at + 1]}")
print(f"the same {len(one)} lines")
