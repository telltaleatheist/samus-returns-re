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


# Every library can put its thread in the game's float mode and back. Python calls these around the test's function, so no
# compiler can move arithmetic across the switch.
MODE = """
#include <cfenv>
#include "crt/arm_float.h"
static std::fenv_t harness_mode;
extern "C" void harness_enter() { std::fegetenv(&harness_mode); msr::crt::set_game_float_mode(); }
extern "C" void harness_leave() { std::fesetenv(&harness_mode); }
"""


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
    glue += MODE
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


# Subclasses, because ctypes would turn a plain c_float into a Python number and lose a NaN's bits.
class _F32(ctypes.c_float):
    pass


class _F64(ctypes.c_double):
    pass


class _F32x2(ctypes.Structure):
    _fields_ = [("v", ctypes.c_float * 2)]


class _F32x3(ctypes.Structure):
    _fields_ = [("v", ctypes.c_float * 3)]


class _F32x4(ctypes.Structure):
    _fields_ = [("v", ctypes.c_float * 4)]


TYPES = {"u32": ctypes.c_uint32, "u64": ctypes.c_uint64, "pointer": ctypes.c_void_p, "f32": _F32, "f64": _F64,
         "f32x2": _F32x2, "f32x3": _F32x3, "f32x4": _F32x4}


class Function:
    """The library's function `ours`, called in the game's float mode. Values go in and come out as integers: a float as
    its bits, two to four floats as one long integer, the first lowest."""

    def __init__(self, path, takes, returns="u64"):
        library = ctypes.CDLL(str(path))
        self._enter, self._leave, self._function = library.harness_enter, library.harness_leave, library.ours
        self._takes = [TYPES[kind] for kind in takes]
        self._function.argtypes, self._function.restype = self._takes, TYPES[returns]

    def __call__(self, *values):
        given = [kind.from_buffer_copy(value.to_bytes(ctypes.sizeof(kind), "little")) for kind, value in zip(self._takes, values)]
        self._enter()
        result = self._function(*given)
        self._leave()
        return result if isinstance(result, int) else int.from_bytes(bytes(result), "little")


class Ours:
    """The test's function, called on memory laid out as the original's is."""

    def __init__(self, path, takes):
        self._takes, self._function = takes, Function(path, takes)

    def call(self, arguments, memory):
        """`arguments` are integers, or offsets into `memory` where the function takes a pointer (None: a null one).
        Returns what the function returned, a pointer as its offset, and the memory afterwards."""
        room = ctypes.create_string_buffer(len(memory) + 64)
        base = -(-ctypes.addressof(room) // 64) * 64   # aligned at least as the original's memory is
        ctypes.memmove(base, bytes(memory), len(memory))
        value = self._function(*[a if kind == "u32" else 0 if a is None else base + a for a, kind in zip(arguments, self._takes)])
        return value, base, ctypes.string_at(base, len(memory))
