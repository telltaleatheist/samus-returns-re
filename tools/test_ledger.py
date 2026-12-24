#!/usr/bin/env python3
"""The test ledger: runs the tests, and never runs one again whose outcome can't have changed.

    tools/test_ledger.py status [test ...]
    tools/test_ledger.py run test ...
    tools/test_ledger.py run --all --reason "why"

Names may be patterns ('strlen_*'). MSR_TEST_LEDGER names the ledger, a file outside git that every checkout on the
machine shares; MSR_CODE_BIN names your code.bin. docs/testing.md says what makes a test due, and how to add one.

Grown out of the MechCommander rebuild's ledger (MIT, the same author)."""
import argparse
import datetime
import fcntl
import fnmatch
import json
import os
from pathlib import Path
import signal
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
sys.dont_write_bytecode = True
from harness.capped import Capped  # noqa: E402

LONG_RUN = 30 * 60


def die(why):
    sys.exit(f"test_ledger: {why}")


class Ledger:
    """One line of JSON a result, added the moment its test ends."""

    def __init__(self):
        name = os.environ.get("MSR_TEST_LEDGER")
        if not name:
            die("MSR_TEST_LEDGER isn't set: it names the machine's one ledger file (docs/testing.md)")
        self.path = Path(name)
        lines = self.path.read_text().splitlines() if self.path.exists() else []
        self.rows = [json.loads(line) for line in lines]

    def add(self, row):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        with open(self.path, "a") as file:
            fcntl.flock(file, fcntl.LOCK_EX)
            file.write(json.dumps(row) + "\n")
        self.rows.append(row)

    def of(self, test):
        return [row for row in self.rows if row["test"] == test]

    def passed_keys(self, test):
        """The keys whose last result is a pass."""
        last = {json.dumps(row["key"], sort_keys=True): row for row in self.of(test) if row.get("key")}
        return [row["key"] for row in last.values() if row["result"] == "ok"]

    def why_due(self, test, key):
        passed = [row["key"] for row in self.of(test) if row["result"] == "ok"]
        if not passed:
            return "it failed" if self.of(test) else "it never ran"
        changed = [part for part in key if key[part] != passed[-1].get(part)]
        return "changed since it passed: " + ", ".join(changed) if changed else "it failed since it passed"


def reports(do, tests, ledger, args):
    """Each test's report. A worker that dies fails the test it was at, and another goes on with the rest."""
    left = list(tests)
    while left or do == "list":
        worker = Capped([sys.executable, ROOT / "tests/harness/worker.py"], args.mem_gb, args.secs,
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=ROOT)
        at = None
        try:
            with worker.process.stdin as asked:
                json.dump({"do": do, "tests": left, "passed": {t: ledger.passed_keys(t) for t in left} if ledger else {},
                           "force": args.force}, asked)
            for line in worker.process.stdout:
                worker.still_going()
                report = json.loads(line)
                if do == "list":
                    yield report
                elif report["state"] == "started":
                    at = report["test"]
                else:
                    at = None
                    left.remove(report["test"])
                    yield report
            code = worker.wait()
        finally:
            worker.kill()
        if at:
            left.remove(at)
            how = worker.why or (f"it crashed ({signal.Signals(code).name})" if code in signal.valid_signals() and code > 1 else f"it ended the worker, exit code {code}")
            yield {"test": at, "state": "failed", "note": how}
        elif left or code:
            die(f"the worker ended early: {worker.why or f'exit code {code}'}")
        if do == "list":
            return


def git(*command):
    return subprocess.run(["git", "-C", ROOT, *command], capture_output=True, text=True).stdout.strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("do", choices=["status", "run"])
    parser.add_argument("tests", nargs="*")
    parser.add_argument("--all", action="store_true", help="every test that is due; needs --reason")
    parser.add_argument("--force", action="store_true", help="run them even if they passed on this code; needs --reason")
    parser.add_argument("--reason", help="written on the ledger's lines")
    parser.add_argument("--mem-gb", type=float, default=2, help="for a worker and all it starts (default 2)")
    parser.add_argument("--secs", type=float, default=300, help="for one test (default 300)")
    args = parser.parse_args()

    ledger = Ledger()
    print(f"ledger: {ledger.path}")
    there = next(reports("list", [], None, args))["tests"]
    wanted = [t for t in there if not args.tests or any(fnmatch.fnmatchcase(t, p) for p in args.tests)]
    unknown = [p for p in args.tests if not fnmatch.filter(there, p)]
    if unknown:
        die(f"no test is called {', '.join(unknown)}. There are: {', '.join(there)}")

    if args.do == "status":
        due = 0
        for report in reports("status", wanted, ledger, args):
            if report["state"] != "passed before":
                due += 1
                why = report["note"] if report["state"] == "failed" else ledger.why_due(report["test"], report["key"])
                print(f"NOT RUN  {report['test']}: {why}")
        print(f"{len(wanted)} tests: {len(wanted) - due} passed on this code, {due} not run")
        return due != 0

    if not args.tests and not args.all:
        die("name the tests to run: your own, and those of the functions you changed")
    if (args.all or args.force) and not args.reason:
        die("--all and --force need a --reason")
    if not args.reason:
        secs = sum(next((row["secs"] for row in reversed(ledger.of(t)) if row.get("secs")), 0) for t in wanted)
        if secs >= LONG_RUN:
            die(f"these tests took {secs / 60:.0f} minutes last time: a run that long needs a --reason")

    commit, dirty = git("rev-parse", "HEAD"), bool(git("status", "--porcelain"))
    if dirty:
        print("this checkout has changes that aren't committed; the results are marked so")
    counts = {"ok": 0, "failed": 0, "passed before": 0, "can't run": 0}
    for report in reports("run", wanted, ledger, args):
        state, note = report["state"], report.get("note", "")
        counts[state] += 1
        print(f"{state:13}  {report['test']}" + (f": {note}" if note else ""), flush=True)
        if state in ("ok", "failed"):
            ledger.add({"test": report["test"], "result": state, "key": report.get("key"), "secs": report.get("secs"), "note": note[-400:],
                        "commit": commit, "dirty": dirty, "when": datetime.datetime.now().isoformat(timespec="seconds"),
                        "reason": args.reason, "forced": args.force})
    print(", ".join(f"{n} {state}" for state, n in counts.items()))
    return counts["failed"] + counts["can't run"] != 0


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))   # so that the worker is ended too
    sys.exit(main())
