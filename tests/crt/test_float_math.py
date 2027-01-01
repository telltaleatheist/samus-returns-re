"""The C library's float functions, bit for bit: every edge, special and denormal, then a million draws each. And their
tables against the game's own."""
from harness.program import program

FILES = ["tests/harness/original.py", "tests/harness/floats.py"]


def _function(name, address):
    program(f"{name}f_{address:08X}", target="float_math_probe", script="tests/crt/compare_float_math.py", arguments=[name],
            files=FILES, needs=["MSR_CODE_BIN"], x86_64=True)


_function("sin", 0x001ED860)
_function("cos", 0x001FE540)
_function("tan", 0x001DA0D4)
_function("asin", 0x001FE194)
_function("acos", 0x005E8BB4)
_function("atan", 0x001D9F64)
_function("atan2", 0x001FE2CC)
_function("exp", 0x005E8DD8)
_function("log", 0x0017AE00)
_function("log10", 0x005E9140)
_function("pow", 0x0020B850)
_function("sinh", 0x005E9420)
_function("cosh", 0x005E8D28)
_function("tanh", 0x005E9574)
program("math_tables", target="float_math_probe", script="tools/math_tables.py", arguments=["--check"],
        files=["src/crt/float_math_tables.h"], needs=["MSR_CODE_BIN"])
program("arithmetic", target="arithmetic_probe", arguments=["tests/crt/arithmetic.txt"], files=["tests/crt/arithmetic.txt"])
