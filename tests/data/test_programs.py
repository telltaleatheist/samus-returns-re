"""The readers of the game's data files, whose tests are programs of their own."""
from harness.program import program

program("packs", script="tests/data/test_packs.py", needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["src/game/base/string_id.cpp", "src/game/data/pack_files.cpp", "tests/data/packs_probe.cpp", "tools/packs.py"])
