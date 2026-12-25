"""Which tests a change reaches, and building them without running them: `tools/test_ledger.py builds`.

A test is reached when a changed file is one that its library or program is made from: its Python file and those that one
imports, its sources, and every header that these and its glue include. The includes are read as text, so no compiler runs and
a test that was never built here is found too. docs/testing.md, "Do the others still build?", says what that misses."""
import ast
from concurrent.futures import ThreadPoolExecutor
import functools
from pathlib import Path
import re
import sys
import threading
import time

from harness import registry
from harness.native import ROOT
from harness.program import Program

INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
AT_ONCE = 4
_one_ninja = threading.Lock()


def _name(path):
    """A file as git names it."""
    return str(Path(path).resolve().relative_to(ROOT))


class Reach:
    def __init__(self, changed):
        self.changed = set(changed)
        text = (ROOT / "CMakeLists.txt").read_text()
        self._programs = {name: files.split() for name, files in re.findall(r"add_executable\((\w+)\s+EXCLUDE_FROM_ALL\s+([^)]*)\)", text)}
        self._leads_to = functools.cache(self._leads_to)

    def _there(self, folders, name):
        """The file of that name in the first folder that has it, or had it before the change."""
        for folder in folders:
            try:
                file = _name(ROOT / folder / name)
            except ValueError:   # outside the checkout
                continue
            if file in self.changed or (ROOT / file).is_file():
                return file

    def _included(self, text, folder):
        folders = [folder, "src", *(p.relative_to(ROOT) for p in sorted((ROOT / "tests").glob("*/")))]
        return [file for name in INCLUDE.findall(text) if (file := self._there(folders, name))]

    def _leads_to(self, file):
        """What a file includes or imports. The harness's own files are left out: they reach every test."""
        path = ROOT / file
        if not path.is_file():
            return []
        if path.suffix != ".py":
            return self._included(path.read_text(errors="replace"), path.parent)
        names = []
        for node in ast.walk(ast.parse(path.read_bytes())):
            if isinstance(node, ast.Import):
                names += [a.name for a in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module:
                names += [node.module, *(f"{node.module}.{a.name}" for a in node.names)]
        found = [self._there([path.parent, "tests", "tools"], n.replace(".", "/") + ".py") for n in names]
        return [f for f in found if f and not f.startswith("tests/harness/")]

    def _starts(self, test):
        """The files a test names, and those that its glue includes."""
        if isinstance(test, Program):
            return [*self._programs.get(test.target, []), *([test.script] if test.script else []), *test.files], []
        additions = getattr(test, "additions", [])
        python = [_name(sys.modules[owner].__file__) for owner in (test.cases.__module__, *(type(a).__module__ for a in additions))]
        sources = [*test.sources, *(s for a in additions for s in a.sources)]
        glue = "\n".join([test.glue, *(a.glue for a in additions)])
        return [f for f in (*python, *sources) if not f.startswith("tests/harness/")], self._included(glue, "src")

    def steps(self, test):
        """How many files lie between the test and the nearest change, None when no change reaches it."""
        level, next_level = self._starts(test)
        seen, at = set(), 0
        while level or next_level:
            if self.changed.intersection(level):
                return at
            seen.update(level)
            level, next_level, at = [f for f in {*next_level, *(g for f in level for g in self._leads_to(f))} if f not in seen], [], at + 1
        return None


def _build(test):
    if isinstance(test, Program):
        if test.target:
            with _one_ninja:
                test.build()
    else:
        test.build()


def build(tests, changed, secs, say):
    """Builds what the changed files reach, the nearest first, and says how each went. Begins none after `secs`."""
    end, reach = time.monotonic() + secs, Reach(changed)
    steps = {name: reach.steps(test) for name, test in tests.items()}
    names = sorted((name for name, n in steps.items() if n is not None), key=lambda name: (steps[name], name))
    say(reached=names, of=len(tests))

    def one(name):
        if time.monotonic() > end:
            return say(test=name, state="not built")
        try:
            _build(tests[name])
        except registry.CannotRun as why:
            return say(test=name, state="can't build", note=str(why))
        except Exception as error:
            return say(test=name, state="failed", note=str(error) if isinstance(error, RuntimeError) else f"{type(error).__name__}: {error}")
        say(test=name, state="builds")

    with ThreadPoolExecutor(AT_ONCE) as pool:
        list(pool.map(one, names))
