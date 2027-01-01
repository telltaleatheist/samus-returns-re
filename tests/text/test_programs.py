"""The game's texts."""
from harness.program import program

FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tools/packs.py"]
program("texts", target="texts_test")
program("player_texts", target="player_texts_test")
program("text_requests", target="text_requests_probe", script="tests/text/text_requests.py", arguments=["made_up"], files=FILES, needs=["MSR_CODE_BIN"])
program("text_requests_real", target="text_requests_probe", script="tests/text/text_requests.py", arguments=["real"], files=FILES,
        needs=["MSR_CODE_BIN", "MSR_DUMP"])

FONT_FILES = [*FILES, "tests/resource/resource_requests.py", "tests/resource/graphics_requests.py"]
program("font_requests", target="device_requests_probe", script="tests/text/font_requests.py", arguments=["made_up"], files=FONT_FILES, needs=["MSR_CODE_BIN"])
program("font_requests_real", target="device_requests_probe", script="tests/text/font_requests.py", arguments=["real"], files=FONT_FILES,
        needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("label_requests", target="label_requests_probe", script="tests/text/label_requests.py", arguments=["made_up"], files=FONT_FILES, needs=["MSR_CODE_BIN"],
        x86_64=True)
program("label_requests_real", target="label_requests_probe", script="tests/text/label_requests.py", arguments=["real"], files=FONT_FILES,
        needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
