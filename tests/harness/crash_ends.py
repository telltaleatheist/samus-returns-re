"""macOS: a crash ends every program that capped.py starts, and what those start, at once and with the signal's name.

macOS holds a crashed program for its crash report, sometimes for good. The test programs have quiet_crash.cpp built in; this
puts crash_ends.cpp into all of them as a library, by the environment, so that no program changes and no pass is lost. The
system's own programs ignore it. It leaves alone whoever handles a signal before it, and a program's own handlers replace it."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
FOLDER = HERE.parents[1] / "build" / "crash_ends"
INSERTS = "DYLD_INSERT_LIBRARIES"


def library():
    """The library for both processors, built when its source changed."""
    sources = [HERE / "crash_ends.cpp", HERE / "quiet_crash.cpp"]
    out = FOLDER / f"crash_ends-{hashlib.sha256(b''.join(s.read_bytes() for s in sources)).hexdigest()[:12]}.dylib"
    if not out.exists():
        FOLDER.mkdir(parents=True, exist_ok=True)
        apart = out.with_suffix(f".{os.getpid()}")   # another process may be building it too
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-dynamiclib", "-arch", "arm64", "-arch", "x86_64", sources[0], "-o", apart],
                       check=True, capture_output=True)
        apart.replace(out)
    return out


def environment(env=None):
    """env, or this process's own, with the library in it."""
    env = dict(os.environ if env is None else env)
    if sys.platform != "darwin" or "crash_ends-" in env.get(INSERTS, ""):
        return env
    try:
        env[INSERTS] = ":".join(filter(None, [str(library()), env.get(INSERTS)]))
    except (OSError, subprocess.CalledProcessError) as why:
        print(f"a crash may leave a program behind: crash_ends.cpp doesn't build ({why})", file=sys.stderr)
    return env
