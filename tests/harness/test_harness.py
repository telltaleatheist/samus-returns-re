"""The harness and the ledger, tested on made-up tests in a scratch checkout."""
from pathlib import Path

from harness.program import program

HERE = Path(__file__).resolve().parent
FILES = ["tools/test_ledger.py", "tools/pc_tests.py", *(f"tests/harness/{f.name}" for f in sorted(HERE.iterdir()) if f.suffix in (".py", ".cpp") and f.name != "selftest.py")]
for name, parts in {"harness": ["WhatMakesATestDue", "WhatStillBuilds", "WhatATestCatches", "GivenByName"], "harness_objects": ["ObjectsAndGlobals"], "harness_heap": ["Allocations"],
                    "harness_names": ["NamesOfThings"], "harness_x86_64": ["BothProcessors"], "harness_pc": ["OnAPC"],
                    "harness_build": ["OneBuilderAtATime", "WaitingForTheBuilder"],
                    "harness_cap": ["TheCap", "ACrash"]}.items():
    program(name, script="tests/harness/selftest.py", arguments=parts, needs=["MSR_CODE_BIN"],
            files=FILES + (["src/game/base/string_id.cpp", "src/game/base/string_id.h"] if name in ("harness_names", "harness_x86_64") else []))
