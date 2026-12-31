"""Our side of a differential test: its sources built for this machine as a library and called through ctypes.

What is wrong here shows in our answers, so this file counts for no test by itself."""
import collections
import ctypes
import functools
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build" / "tests"


@functools.cache
def _version(command):
    return subprocess.run([command, "--version"], capture_output=True).stdout


def compiler():
    """The command that compiles a source as the game is compiled, run from ROOT."""
    command, lines = os.environ.get("CXX", "c++"), (ROOT / "shared/game_flags.txt").read_text().splitlines()
    flags = [f for f in lines if f.startswith("-")] + [f.removeprefix("clang: ") for f in lines if f.startswith("clang: ") and b"clang" in _version(command)]
    if b"Free Software Foundation" in _version(command):   # GCC. Else a static object in a template or an inline function is the same one in all libraries of a process, another test's too
        flags.append("-fno-gnu-unique")
    standard = re.search(r"CMAKE_CXX_STANDARD (\d+)", (ROOT / "CMakeLists.txt").read_text()).group(1)
    return [command, f"-std=c++{standard}", "-O2", *flags, "-fPIC", "-I", "src"]


# Every library can put its thread in the game's float mode and back. Python calls these around the test's function, so no
# compiler can move arithmetic across the switch.
MODE = """
#include <cfenv>
#include "crt/arm_float.h"
static std::fenv_t harness_mode;
extern "C" void harness_enter() { std::fegetenv(&harness_mode); msr::crt::set_game_float_mode(); }
extern "C" void harness_leave() { std::fesetenv(&harness_mode); }
"""


def stamp(command, files):
    h = hashlib.sha256(repr(command).encode() + _version(command[0]))
    for f in files:
        h.update(hashlib.sha256((ROOT / f).read_bytes()).digest())
    return h.hexdigest()


def from_first_error(said):
    """What a compiler or linker said, from its first error on."""
    lines = said.splitlines()
    first = next((i for i, line in enumerate(lines) if "error:" in line or line.startswith(("Undefined symbols", "duplicate symbol"))), 0)
    return "\n".join(lines[first:])[:3000]


_locks = collections.defaultdict(threading.Lock)


def _object(command, source, folder, name):
    """Compiles a source to folder/name.o unless that is there and all it was made from is unchanged. The object, and those files."""
    made, found, record = (folder / f"{name}.{end}" for end in ("o", "d", "json"))
    with _locks[made]:
        try:
            was = json.loads(record.read_text())
            if made.exists() and was["stamp"] == stamp([*command, source], was["files"]):
                return made, was["files"]
        except (OSError, ValueError, KeyError):
            pass
        made.parent.mkdir(parents=True, exist_ok=True)
        record.unlink(missing_ok=True)
        started, apart = time.time(), folder / f"{name}.{os.getpid()}.o"   # another process may be reading the old one
        done = subprocess.run([*command, "-c", source, "-o", apart, "-MMD", "-MF", found], cwd=ROOT, capture_output=True, text=True)
        if done.returncode:
            apart.unlink(missing_ok=True)
            raise RuntimeError(f"{source} doesn't compile:\n{from_first_error(done.stderr)}")
        files = sorted(set(found.read_text().replace("\\\n", " ").split(": ", 1)[1].split()))
        apart.replace(made)
        if all((ROOT / f).stat().st_mtime < started - 1 for f in files):   # else a file may have changed under the build
            record.write_text(json.dumps({"stamp": stamp([*command, source], files), "files": files}))
        return made, files


def library(name, sources, glue, table=""):
    """The path of the library holding `sources` and `glue`, C++ text that defines the test's extern "C" function. table:
    layout.py's, which reads private members too. Built only when a file it was made from, a flag or the compiler has
    changed. The sources' objects are the same for every test, and shared."""
    folder = BUILD / name
    folder.mkdir(parents=True, exist_ok=True)
    glue_file, out, record = folder / "glue.cpp", folder / "ours.so", folder / "built_from.json"
    glue += MODE + table
    if not glue_file.exists() or glue_file.read_text() != glue:
        glue_file.write_text(glue)
    command, parts = compiler(), [str(glue_file.relative_to(ROOT)), *sources]
    try:
        was = json.loads(record.read_text())
        if out.exists() and was["parts"] == parts and (folder / "code").exists() and was["stamp"] == stamp(command, was["files"]):
            return out
    except (OSError, ValueError, KeyError):
        pass
    record.unlink(missing_ok=True)
    started, files, objects = time.time(), set(), []
    for i, source in enumerate(parts):
        more = ["-fno-access-control", "-Wno-invalid-offsetof"] if table and i == 0 else []
        more += ["-I", "extern/lua-5.1.4/src"] if source.startswith("src/game/script/") else []
        made, of = _object([*command, *more], source, *((BUILD.parent / f"{BUILD.name}-objects", source) if i else (folder, "0")))
        files.update(of)
        objects.append(made)
    done = subprocess.run([*command, "-shared", *objects, "-o", out], cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        raise RuntimeError(f"{name} doesn't link:\n{from_first_error(done.stderr)}")
    if all((ROOT / f).stat().st_mtime < started - 1 for f in files):   # else a file may have changed under the build
        record.write_text(json.dumps({"parts": parts, "stamp": stamp(command, sorted(files)), "files": sorted(files)}))
    (folder / "code").write_text(hashlib.sha256(b"".join(hashlib.sha256(made.read_bytes()).digest() for made in objects)).hexdigest()[:20])
    return out


def code_of(name):
    """A digest of the machine code in the test's library, the same in every checkout."""
    return (BUILD / name / "code").read_text()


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
        self.library = library = ctypes.CDLL(str(path))
        self._enter, self._leave, self._function = library.harness_enter, library.harness_leave, library.ours
        self._takes = [TYPES[kind] for kind in takes]
        self._function.argtypes, self._function.restype = self._takes, TYPES[returns]

    def __call__(self, *values):
        given = [kind.from_buffer_copy(value.to_bytes(ctypes.sizeof(kind), "little")) for kind, value in zip(self._takes, values)]
        self._enter()
        result = self._function(*given)
        self._leave()
        return result if isinstance(result, int) else int.from_bytes(bytes(result), "little")
