"""Runs tests for tools/test_ledger.py, one after another in this process, and reports each as a line of JSON.

It is told on standard input which tests to look at and which keys have passed. A test that takes this process down fails
alone: the ledger starts another worker for the rest."""
import ctypes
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
from harness import registry  # noqa: E402


def end_quietly_on_a_crash():
    """A crash in our C++ ends this process with the signal's number as its exit code, and no crash window opens."""
    libc = ctypes.CDLL(None)
    libc.signal.argtypes = [ctypes.c_int, ctypes.c_void_p]
    libc.signal.restype = ctypes.c_void_p
    for number in (signal.SIGSEGV, signal.SIGBUS, signal.SIGILL, signal.SIGFPE, signal.SIGABRT):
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
    for name in asked["tests"]:
        say(test=name, state="started")
        started = time.time()
        row = {"test": name}
        try:
            row["key"] = tests[name].key()
            if row["key"] in asked["passed"].get(name, []) and not asked["force"]:
                say(**row, state="passed before")
                continue
            if asked["do"] == "status":
                say(**row, state="due")
                continue
            wrong, note = tests[name].run()
        except registry.CannotRun as why:
            say(**row, state="can't run", note=str(why))
            continue
        except Exception as error:
            wrong = str(error) if isinstance(error, RuntimeError) else traceback.format_exc()
            note = ""
        say(**row, state="failed" if wrong else "ok", note=wrong or note, secs=round(time.time() - started, 2))


if __name__ == "__main__":
    main()
