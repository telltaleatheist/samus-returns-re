"""Tests that are programs of their own: built by CMake or a script run on what CMake builds. Exit code 0 is a pass."""
import ast
import contextlib
import fcntl
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import time

from harness import registry
from harness.native import ROOT, compiler, from_first_error

BUILD = Path(os.environ.get("MSR_BUILD", ROOT / "build"))
WAITS = 0.5   # seconds between two looks whether the other builder is done


def rest():
    """While another builds in BUILD; the worker puts its own here."""
    time.sleep(WAITS)


@contextlib.contextmanager
def one_builder(build, waits):
    """The others wait, then find it done; waits(), which sleeps, is called again and again meanwhile. The builder's programs hold the lock too, so that it lasts as long as they do if this process is stopped."""
    build.parent.mkdir(parents=True, exist_ok=True)
    with open(f"{build}.lock", "w") as lock:
        while True:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except BlockingIOError:
                waits()
        yield {"capture_output": True, "text": True, "pass_fds": [lock.fileno()]}


def _python_files(script):
    """The script and the files beside it that it imports."""
    found, todo = [], [Path(script)]
    while todo:
        file = todo.pop()
        if file in found:
            continue
        found.append(file)
        for node in ast.walk(ast.parse((ROOT / file).read_bytes())):
            names = [a.name for a in node.names] if isinstance(node, ast.Import) else [node.module or ""] if isinstance(node, ast.ImportFrom) else []
            todo += [p for p in (file.parent / (n.split(".")[0] + ".py") for n in names) if (ROOT / p).exists()]
    return sorted(found)


def _content(file):
    """What counts of a file a test reads: a Python file's code; a C++ file as its preprocessor leaves it, so with every
    header it reaches and no comments; anything else whole."""
    if file.endswith(".py"):
        return registry.python_text(ROOT / file).encode()
    if file.endswith(".cpp"):
        done = subprocess.run([*compiler(), "-E", "-P", file], cwd=ROOT, capture_output=True)
        if done.returncode:
            raise RuntimeError(f"{file} can't be preprocessed:\n{done.stderr.decode()[-3000:]}")
        return done.stdout
    return (ROOT / file).read_bytes()


class Program:
    def __init__(self, name, target, script, arguments, files, needs, x86_64):
        self.name, self.target, self.script, self.arguments, self.files, self.needs = name, target, script, arguments, files, needs
        self.x86_64 = x86_64

    def build(self):
        """The program, made by the build folder."""
        if not (BUILD / "build.ninja").exists():
            raise RuntimeError(f"{BUILD} isn't a build folder: run cmake first (docs/build.md), or name one with MSR_BUILD")
        with one_builder(BUILD / "ninja", rest) as how:
            done = subprocess.run(["ninja", "-C", BUILD, "-j2", self.target], **how)
        if done.returncode:
            raise RuntimeError(f"{self.target} doesn't build:\n{from_first_error(done.stdout)}")

    def key(self):
        """What a pass stands for: the program itself, which no comment or unused code reaches, and the test's script
        and files."""
        parts = {}
        if self.target:
            self.build()
            parts["program"] = registry.digest((BUILD / self.target).read_bytes())
        if self.script:
            text = "\n".join(registry.python_text(ROOT / f) for f in _python_files(self.script))
            parts["script"] = registry.digest(repr((self.arguments, text)).encode())
        for file in self.files:
            parts[file] = registry.digest(_content(file))
        return parts

    def run(self):
        missing = [name for name in self.needs if not os.environ.get(name)]
        if missing:
            raise registry.CannotRun(f"{', '.join(missing)} isn't set")
        command = [sys.executable, ROOT / self.script] if self.script else [BUILD / self.target]
        env = dict(os.environ, MSR_PROGRAM=str(BUILD / (self.target or "")), PYTHONDONTWRITEBYTECODE="1",
                   SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MSR_NO_USER_FOLDERS="1")
        done = subprocess.run([*command, *self.arguments], cwd=ROOT, env=env, capture_output=True, text=True)
        said = (done.stdout + done.stderr).strip()
        return (None, said.splitlines()[-1] if said else "") if done.returncode == 0 else (f"exit code {done.returncode}\n{said[-3000:]}", "")


def program(name, *, target=None, script=None, arguments=(), files=(), needs=(), x86_64=None):
    """target: the CMake program to build, run by itself or by `script` (which finds it in MSR_PROGRAM). files: what else
    the test reads or builds; a C++ file brings its headers. needs: environment variables it can't run without.
    x86_64: for a program that does the game's arithmetic, so that it is also run as x86-64 and must say the same. True when
    `script` gives it all its input before it does anything else; else a script that does so, and that compares what both
    said when MSR_OUTPUTS names the two files (docs/testing.md, "Both processors")."""
    registry.add(Program(name, target, script, list(arguments), list(files), list(needs), x86_64))
