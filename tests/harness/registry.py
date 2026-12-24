"""The tests there are, and what the ledger counts of a file."""
import ast
import hashlib
import importlib.util
from pathlib import Path
import sys

TESTS = Path(__file__).resolve().parents[1]
_tests = {}


class CannotRun(Exception):
    """The test needs something this machine hasn't given it: neither a pass nor a failure."""


def add(test):
    if test.name in _tests:
        raise RuntimeError(f"two tests are called {test.name}")
    _tests[test.name] = test


def tests():
    """{name: test}, from every tests/*/test_*.py. Importing one must do nothing but register its tests."""
    if not _tests:
        for file in sorted(TESTS.glob("*/test_*.py")):
            spec = importlib.util.spec_from_file_location(f"{file.parent.name}_{file.stem}", file)
            module = importlib.util.module_from_spec(spec)
            sys.modules[spec.name] = module
            spec.loader.exec_module(module)
    return _tests


def digest(data):
    return hashlib.sha256(data).hexdigest()[:20]


def python_text(file):
    """A Python file's code without its comments, docstrings and layout."""
    tree = ast.parse(Path(file).read_bytes())
    for node in ast.walk(tree):
        body = getattr(node, "body", None)
        if isinstance(body, list):
            node.body = [n for n in body if not (isinstance(n, ast.Expr) and isinstance(n.value, ast.Constant))] or [ast.Pass()]
    return ast.unparse(tree)
