"""The harness and the ledger, tested on made-up tests in a scratch checkout."""
from pathlib import Path

from harness.program import program

HERE = Path(__file__).resolve().parent
program("harness", script="tests/harness/selftest.py", needs=["MSR_CODE_BIN"],
        files=["tools/test_ledger.py", *(f"tests/harness/{f.name}" for f in sorted(HERE.glob("*.py")) if f.name != "selftest.py")])
