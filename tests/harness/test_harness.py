"""The harness and the ledger, tested on made-up tests in a scratch checkout."""
from pathlib import Path

from harness.program import program

HERE = Path(__file__).resolve().parent
FILES = ["tools/test_ledger.py", *(f"tests/harness/{f.name}" for f in sorted(HERE.glob("*.py")) if f.name != "selftest.py")]
for name, parts in {"harness": ["WhatMakesATestDue", "WhatATestCatches"], "harness_objects": ["ObjectsAndGlobals"], "harness_heap": ["Allocations"],
                    "harness_names": ["NamesOfThings"]}.items():
    program(name, script="tests/harness/selftest.py", arguments=parts, needs=["MSR_CODE_BIN"],
            files=FILES + (["src/game/base/string_id.cpp", "src/game/base/string_id.h"] if name == "harness_names" else []))
