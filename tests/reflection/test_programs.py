"""The registration system's tests that are programs of their own."""
import re

from harness.native import ROOT
from harness.program import program

program("registration", target="registration_test")

# The offsets and addresses are read from comments, so every header that has a class counts whole.
HEADERS = sorted(str(f.relative_to(ROOT)) for f in (ROOT / "src").rglob("*.h")
                 if re.search(r"s_class|\+0x", f.read_text()))
program("registrations", target="registrations_probe", script="tests/reflection/registrations.py", needs=["MSR_CODE_BIN"],
        files=["src/game/reflection/classes.cpp", "tests/harness/layout.py", "tests/harness/native.py",
               "tools/reflection.py", *HEADERS])
