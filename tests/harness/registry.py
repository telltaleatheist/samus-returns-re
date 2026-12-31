"""The tests there are, and what the ledger counts of a file."""
import ast
import gc
import hashlib
import importlib.util
from pathlib import Path
import sys

TESTS = Path(__file__).resolve().parents[1]
_tests = {}
lacking = {}   # {a test file left out: the module it wants}


class CannotRun(Exception):
    """The test needs something this machine hasn't given it: neither a pass nor a failure."""


def add(test):
    if test.name in _tests:
        raise RuntimeError(f"two tests are called {test.name}")
    _tests[test.name] = test


def tests(may_lack=()):
    """{name: test}, from every tests/*/test_*.py. Importing one must do nothing but register its tests. may_lack: modules
    this Python needn't have; a file that wants one of them is left out."""
    if not _tests:
        for file in sorted(TESTS.glob("*/test_*.py")):
            spec = importlib.util.spec_from_file_location(f"{file.parent.name}_{file.stem}", file)
            module = importlib.util.module_from_spec(spec)
            sys.modules[spec.name] = module
            try:
                spec.loader.exec_module(module)
            except ModuleNotFoundError as missing:
                if missing.name not in may_lack:
                    raise
                lacking[file.name] = missing.name
    return _tests


def digest(data):
    return hashlib.sha256(data).hexdigest()[:20]


def let_go(test):
    """Forgets a test's cases and answers when it is done: hundreds of tests' don't fit under the cap together."""
    for held in ("_cases", "_runs", "_answers", "_layouts"):
        vars(test).pop(held, None)
    gc.collect()


def python_text(file):
    """A Python file's code without its comments, docstrings and layout."""
    tree = ast.parse(Path(file).read_bytes())
    for node in ast.walk(tree):
        body = getattr(node, "body", None)
        if isinstance(body, list):
            node.body = [n for n in body if not (isinstance(n, ast.Expr) and isinstance(n.value, ast.Constant))] or [ast.Pass()]
    return ast.unparse(tree)
