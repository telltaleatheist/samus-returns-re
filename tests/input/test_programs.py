"""The input's tests that are programs of their own."""
from harness.program import program

program("input_steps", target="input_steps_probe", script="tests/input/input_steps.py", files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"],
        x86_64=True)
program("pc_input", target="pc_input_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
