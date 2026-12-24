"""The balance file's tests that are programs of their own."""
from harness.program import program

program("balance_file", target="balance_file_test")
program("shipped_values", target="shipped_values_probe", script="tests/tunables/shipped_values.py",
        needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tools/packs.py", "tools/reflection.py", "tools/tunables.py"])
