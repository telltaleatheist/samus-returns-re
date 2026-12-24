"""Our side of a differential test: its sources built for this machine as a library and called through ctypes.

What is wrong here shows in our answers, so this file counts for no test by itself."""
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build" / "tests"


def compiler():
    """The command that compiles a source as the game is compiled, run from ROOT."""
    flags = [f for f in (ROOT / "shared/game_flags.txt").read_text().splitlines() if f.startswith("-")]
    standard = re.search(r"CMAKE_CXX_STANDARD (\d+)", (ROOT / "CMakeLists.txt").read_text()).group(1)
    return [os.environ.get("CXX", "c++"), f"-std=c++{standard}", "-O2", *flags, "-fPIC", "-I", "src"]


def _stamp(command, files):
    version = subprocess.run([command[0], "--version"], capture_output=True).stdout
    h = hashlib.sha256(repr(command).encode() + version)
    for f in files:
        h.update(hashlib.sha256((ROOT / f).read_bytes()).digest())
    return h.hexdigest()


def library(name, sources, glue):
    """The path of the library holding `sources` and `glue`, C++ text that defines the test's extern "C" function. Built
    only when a file it was made from, a flag or the compiler has changed."""
    folder = BUILD / name
    folder.mkdir(parents=True, exist_ok=True)
    glue_file, out, record = folder / "glue.cpp", folder / "ours.so", folder / "built_from.json"
    if not glue_file.exists() or glue_file.read_text() != glue:
        glue_file.write_text(glue)
    command, parts = compiler(), [str(glue_file.relative_to(ROOT)), *sources]
    try:
        was = json.loads(record.read_text())
        if out.exists() and was["parts"] == parts and was["stamp"] == _stamp(command, was["files"]):
            return out
    except (OSError, ValueError, KeyError):
        pass
    record.unlink(missing_ok=True)
    started, files, objects = time.time(), set(), []
    for i, source in enumerate(parts):
        made, found = folder / f"{i}.o", folder / f"{i}.d"
        done = subprocess.run([*command, "-c", source, "-o", made, "-MMD", "-MF", found], cwd=ROOT, capture_output=True, text=True)
        if done.returncode:
            raise RuntimeError(f"{source} doesn't compile:\n{done.stderr[-3000:]}")
        files.update(found.read_text().replace("\\\n", " ").split(": ", 1)[1].split())
        objects.append(made)
    done = subprocess.run([*command, "-shared", *objects, "-o", out], cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        raise RuntimeError(f"{name} doesn't link:\n{done.stderr[-3000:]}")
    if all((ROOT / f).stat().st_mtime < started - 1 for f in files):   # else a file may have changed under the build
        record.write_text(json.dumps({"parts": parts, "stamp": _stamp(command, sorted(files)), "files": sorted(files)}))
    return out


class Ours:
    """The test's function, called on memory laid out as the original's is."""

    def __init__(self, path, takes):
        self._function = ctypes.CDLL(str(path)).ours
        self._function.restype = ctypes.c_uint64
        self._function.argtypes = [ctypes.c_void_p if kind == "pointer" else ctypes.c_uint32 for kind in takes]

    def call(self, arguments, memory):
        """`arguments` are integers, or offsets into `memory` where the function takes a pointer (None: a null one).
        Returns what the function returned, a pointer as its offset, and the memory afterwards."""
        room = ctypes.create_string_buffer(len(memory) + 64)
        base = -(-ctypes.addressof(room) // 64) * 64   # aligned at least as the original's memory is
        ctypes.memmove(base, bytes(memory), len(memory))
        pointers = [a if kind is ctypes.c_uint32 else None if a is None else base + a
                    for a, kind in zip(arguments, self._function.argtypes)]
        value = self._function(*pointers)
        return value, base, ctypes.string_at(base, len(memory))
