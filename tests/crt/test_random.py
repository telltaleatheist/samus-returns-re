"""The C library's random numbers: 0x00103580 and 0x00101000."""
from harness.program import program

program("random_00103580", target="lua_probe", script="tests/crt/compare_random.py", files=["tools/lua_diff.py"], needs=["MSR_CODE_BIN"])
