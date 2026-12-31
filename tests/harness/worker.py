"""Runs tests for tools/test_ledger.py, one after another in this process, and reports each as a line of JSON.

It is told on standard input which tests to look at and which keys have passed. A test that takes this process down fails
alone: the ledger starts another worker for the rest."""
import ctypes
import gc
import json
import os
from pathlib import Path
import signal
import sys
import threading
import time
import traceback

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.dont_write_bytecode = True
from harness import program, reach, registry, x86_64  # noqa: E402


def end_quietly_on_a_crash():
    """A crash in our C++ ends this process with the signal's number as its exit code, and no crash window opens."""
    libc = ctypes.CDLL(None)
    libc.signal.argtypes = [ctypes.c_int, ctypes.c_void_p]
    libc.signal.restype = ctypes.c_void_p
    for number in (signal.SIGSEGV, signal.SIGBUS, signal.SIGILL, signal.SIGFPE, signal.SIGTRAP, signal.SIGABRT):
        libc.signal(number, ctypes.cast(libc._exit, ctypes.c_void_p))


def end_with_the_ledger():
    parent = os.getppid()

    def watch():
        while os.getppid() == parent:
            time.sleep(1)
        os._exit(130)
    threading.Thread(target=watch, daemon=True).start()


def main():
    end_with_the_ledger()
    end_quietly_on_a_crash()
    report = os.fdopen(os.dup(1), "w")
    os.dup2(2, 1)   # what a test prints isn't a report

    def say(**what):
        print(json.dumps(what), file=report, flush=True)

    asked = json.load(sys.stdin)
    tests = registry.tests()
    if asked["do"] == "list":
        say(tests=sorted(tests))
        return
    if asked["do"] == "builds":
        reach.build(tests, asked["changed"], asked["secs"], say)
        return
    # While another test builds, this one's time stands still.
    waited = 0

    def rest():
        nonlocal waited
        time.sleep(program.WAITS)
        waited += program.WAITS
        say(state="waits")
    program.rest = rest
    other = x86_64.Half(asked["x86_64"], lambda: say(state="waits")) if asked.get("x86_64") else None

    def x86_64_half(name, key, state):
        """After the ARM64 half: only a pass there makes this one mean anything."""
        row = {"test": name, "half": x86_64.HALF}
        if state not in ("ok", "passed before"):
            if asked["do"] == "status":
                say(**row, state="due", note="after its ARM64 half")
            return
        say(**row, state="started")
        started = time.time()
        other.waited = 0
        try:
            row["key"] = other.key(tests[name], key)
            if row["key"] in asked["passed_x86_64"].get(name, []) and not asked["force"]:
                return say(**row, state="passed before")
            if asked["do"] == "status":
                return say(**row, state="due")
            wrong, note = other.judge(tests[name], key, row["key"])
        except x86_64.LeftOut as why:
            return say(**row, state="left out", note=str(why))
        except Exception as error:
            wrong, note = str(error) if isinstance(error, RuntimeError) else traceback.format_exc(), ""
        say(**row, state="failed" if wrong else "ok", note=wrong or note, secs=round(time.time() - started - other.waited, 2))

    def finish(row, **more):
        say(**row, **more)
        if other and other.of(tests[row["test"]]):
            x86_64_half(row["test"], row.get("key"), more["state"])

    held = None
    for name in asked["tests"]:
        if held:                           # what hundreds of tests hold does not fit under the cap
            for of in ("_cases", "_runs", "_answers", "_layouts"):
                vars(tests[held]).pop(of, None)
            gc.collect()
        held = name
        say(test=name, state="started")
        started, waited = time.time(), 0
        row = {"test": name}
        try:
            row["key"] = tests[name].key()
            if row["key"] in asked["passed"].get(name, []) and not asked["force"]:
                finish(row, state="passed before")
                continue
            if asked["do"] == "status":
                finish(row, state="due")
                continue
            wrong, note = tests[name].run()
        except registry.CannotRun as why:
            say(**row, state="can't run", note=str(why))
            continue
        except Exception as error:
            wrong = str(error) if isinstance(error, RuntimeError) else traceback.format_exc()
            note = ""
        finish(row, state="failed" if wrong else "ok", note=wrong or note, secs=round(time.time() - started - waited, 2))


if __name__ == "__main__":
    main()
