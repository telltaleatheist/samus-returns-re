"""The script host's tests that are programs of their own."""
from harness.program import program

program("script_calls", target="script_calls_probe", script="tests/script/script_calls.py",
        files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"], x86_64=True)
