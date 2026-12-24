"""The shared base types, whose tests are programs of their own."""
from harness.program import program

program("string_ids", script="tests/base/test_string_ids.py", needs=["MSR_CODE_BIN"],
        files=["src/game/base/string_id.cpp", "src/game/base/string_id.h", "tests/base/string_id_probe.cpp"])
program("lists", target="list_test")
