"""The harness and the ledger on made-up tests, in a scratch copy of what they need: what makes a test due, what doesn't,
and what a test that goes wrong does to the rest. Run by the ledger as the test `harness`."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[2]

# Three small functions of the original: strlen; the C library's clear (memory, bytes); and a Thumb one that copies 8
# bytes from its first argument to its second and returns 1.
OURS = """#include <cstdint>
#include <cstring>
uint32_t length(const char* s) { return static_cast<uint32_t>(std::strlen(s)); }
void clear(void* p, uint32_t n) { std::memset(p, 0, n); }
uint32_t copy_pair(const void* from, void* to) { std::memcpy(to, from, 8); return 1; }
"""
TESTS = '''"""Made-up tests."""
from harness.differential import Block, Case, differential
GLUE = """#include <cstdint>
uint32_t length(const char*); void clear(void*, uint32_t); uint32_t copy_pair(const void*, void*);
"""

@differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" uint32_t ours(const char* s) { return length(s); }')
def length(rng):
    yield Case(Block(b"twelve bytes\\0"))

@differential(0x0015BCC4, takes=["pointer", "u32"], returns="void", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" void ours(void* p, uint32_t n) { clear(p, n); }')
def clear(rng):
    for n in (0, 3, 16, 41):
        yield Case(Block(rng.randbytes(48), at=1), n)

@differential(0x001081D1, takes=["pointer", "pointer"], returns="u32", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" uint32_t ours(const void* a, void* b) { return copy_pair(a, b); }')
def thumb_copy(rng):
    yield Case(Block(rng.randbytes(8)), Block(bytes(8)))
'''


class Scratch(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.scratch.cleanup)
        cls.root = Path(cls.scratch.name).resolve()
        for file in ["tools/test_ledger.py", "shared/game_flags.txt", "CMakeLists.txt", "src/crt/arm_float.h",
                     *(f"tests/harness/{f.name}" for f in (ROOT / "tests/harness").glob("*.py") if f.name != "test_harness.py")]:
            (cls.root / file).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / file, cls.root / file)
        subprocess.run(["git", "init", "-q", cls.root], check=True)

    def setUp(self):
        shutil.rmtree(self.root / "tests/toy", ignore_errors=True)
        shutil.copy(ROOT / "tests/harness/original.py", self.root / "tests/harness/original.py")
        (self.root / "ledger.jsonl").unlink(missing_ok=True)
        self.write("src/ours.cpp", OURS)
        self.write("tests/toy/test_toy.py", TESTS)

    def write(self, file, text):
        (self.root / file).parent.mkdir(parents=True, exist_ok=True)
        (self.root / file).write_text(text)

    def edit(self, file, old, new):
        text = (self.root / file).read_text()
        self.assertEqual(text.count(old), 1, old)
        self.write(file, text.replace(old, new))

    def ledger(self, *args):
        env = dict(os.environ, MSR_TEST_LEDGER=str(self.root / "ledger.jsonl"))
        done = subprocess.run([sys.executable, self.root / "tools/test_ledger.py", *args], env=env, capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr

    def run_all(self, *args):
        return self.ledger("run", "--all", "--reason", "self-test", *args)

    def due(self):
        """{test: why} of what status says isn't run."""
        _, said = self.ledger("status")
        return dict(line.split(None, 2)[2].split(": ", 1) for line in said.splitlines() if line.startswith("NOT RUN"))


class WhatMakesATestDue(Scratch):
    def setUp(self):
        super().setUp()
        self.assertEqual(set(self.due()), {"length", "clear", "thumb_copy"})
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertEqual(self.due(), {})

    def test_a_pass_is_not_run_again(self):
        code, said = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn("0 ok, 0 failed, 3 passed before", said)
        self.assertEqual(len((self.root / "ledger.jsonl").read_text().splitlines()), 3)
        self.assertIn("1 ok, 0 failed, 0 passed before", self.ledger("run", "length", "--force", "--reason", "x")[1])

    def test_edits_that_change_no_outcome(self):
        self.edit("src/ours.cpp", "uint32_t length", "// a comment\nint nobody_calls_this() { return 3; }\nuint32_t length")
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "for (uint32_t i = 0; i < n; ++i) static_cast<char*>(p)[i] = 0;")
        self.edit("tests/toy/test_toy.py", "Made-up tests.", "Other words.")
        self.edit("tests/toy/test_toy.py", "def length(rng):", "def length(rng):   # a comment")
        self.edit("tests/harness/original.py", "One call into the original", "Some other words")
        self.edit("tests/harness/worker.py", "def main():", "def nobody_calls_this():\n    pass\n\n\ndef main():")
        self.assertEqual(self.due(), {})

    def test_a_change_in_our_answers_reaches_only_its_test(self):
        self.edit("src/ours.cpp", "std::strlen(s)", "std::strlen(s) + 1")
        self.assertEqual(self.due(), {"length": "changed since it passed: answers"})
        code, said = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn("the original returned 12, ours 13", said)
        self.assertIn("1 failed, 2 passed before", said)
        self.assertEqual(self.due(), {"length": "changed since it passed: answers"})   # a failure doesn't count as run
        self.write("src/ours.cpp", OURS)
        self.assertEqual(self.due(), {})

    def test_a_change_in_the_inputs_reaches_only_its_test(self):
        self.edit("tests/toy/test_toy.py", "twelve bytes", "12 bytes")
        self.assertEqual(self.due(), {"length": "changed since it passed: inputs, answers"})

    def test_a_change_in_the_originals_side_reaches_them_all(self):
        self.edit("tests/harness/original.py", "STACK_FILL = 0xCD", "STACK_FILL = 0xCE")
        self.assertEqual(self.due(), dict.fromkeys(("length", "clear", "thumb_copy"), "changed since it passed: original"))


class WhatATestCatches(Scratch):
    def failed(self, words, *args):
        code, said = self.run_all(*args)
        self.assertEqual(code, 1, said)
        for word in words:
            self.assertIn(word, said)

    def test_a_write_past_the_end(self):
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "std::memset(p, 0, n + 1);")
        self.failed(["failed         clear: case 0 of 4", "1 bytes of memory differ", "2 ok, 1 failed"])

    def test_a_write_that_is_missing(self):
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "std::memcpy(to, from, 7);")
        self.failed(["failed         thumb_copy", "1 bytes of memory differ", "2 ok, 1 failed"])

    def test_code_that_does_not_compile(self):
        self.edit("src/ours.cpp", "return 1; }", "return 1 }")
        self.failed(["src/ours.cpp doesn't compile", "error:", "0 ok, 3 failed"])

    def test_a_crash_fails_one_test(self):
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "*reinterpret_cast<volatile int*>(8) = 1;")
        self.failed(["it crashed (SIGSEGV)", "2 ok, 1 failed"])

    def test_an_endless_loop_is_stopped(self):
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "volatile bool on = true; while (on) {}")
        self.failed(["failed         clear: killed: over the 4 s limit", "2 ok, 1 failed"], "--secs", "4")

    def test_the_memory_cap_covers_what_a_test_starts(self):
        self.edit("tests/toy/test_toy.py", "def clear(rng):", '''def clear(rng):
    import subprocess, sys
    hog = "import os, time; open('hog', 'w').write(str(os.getpid())); x = b'x' * 700_000_000; time.sleep(60)"
    subprocess.Popen([sys.executable, "-c", hog], start_new_session=True).wait()''')
        self.failed(["failed         clear: killed: ", "over the 0.5 GB cap", "2 ok, 1 failed"], "--mem-gb", "0.5")
        time.sleep(0.2)
        with self.assertRaises(ProcessLookupError):
            os.kill(int((self.root / "hog").read_text()), 0)

    def test_the_original_reaching_memory_that_is_not_there(self):
        self.edit("tests/toy/test_toy.py", "Block(bytes(8)))", "None)")
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "")
        self.failed(["the original stopped at 0x001081D2", "2 ok, 1 failed"])

    def test_the_original_writing_the_games_own_data(self):
        self.edit("tests/toy/test_toy.py", '"pointer", "pointer"', '"pointer", "u32"')
        self.edit("tests/toy/test_toy.py", "Block(bytes(8)))", "0x00771000)")
        self.edit("tests/toy/test_toy.py", "ours(const void* a, void* b) { return copy_pair(a, b); }", "ours(const void*, uint32_t) { return 1; }")
        self.failed(["of the game's own data at 0x00771000", "2 ok, 1 failed"])

    def test_refusals(self):
        for args, words in ((["run"], "name the tests to run"), (["run", "--all"], "need a --reason"), (["status", "lenght"], "no test is called lenght")):
            code, said = self.ledger(*args)
            self.assertNotEqual(code, 0)
            self.assertIn(words, said)
        self.assertFalse((self.root / "ledger.jsonl").exists())
        self.write("ledger.jsonl", json.dumps({"test": "clear", "result": "ok", "key": {}, "secs": 1800}) + "\n")
        self.assertIn("a run that long needs a --reason", self.ledger("run", "clear")[1])


if __name__ == "__main__":
    unittest.main()
