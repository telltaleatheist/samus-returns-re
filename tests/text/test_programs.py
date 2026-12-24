"""The game's texts."""
from harness.program import program

FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tools/packs.py"]
program("texts", target="texts_test")
program("text_requests", target="text_requests_probe", script="tests/text/text_requests.py", arguments=["made_up"], files=FILES, needs=["MSR_CODE_BIN"])
program("text_requests_real", target="text_requests_probe", script="tests/text/text_requests.py", arguments=["real"], files=FILES,
        needs=["MSR_CODE_BIN", "MSR_DUMP"])
