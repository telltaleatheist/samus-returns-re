#!/usr/bin/env python3
"""The test ledger: runs the tests, and never runs one again whose outcome can't have changed.

    tools/test_ledger.py status [test ...]
    tools/test_ledger.py run test ...
    tools/test_ledger.py run --all --reason "why"
    tools/test_ledger.py builds [--since commit]

Names may be patterns ('strlen_*'). MSR_TEST_LEDGER names the ledger, a file outside git that every checkout on the
machine shares; MSR_CODE_BIN names your code.bin. docs/testing.md says what makes a test due, and how to add one.

Grown out of the MechCommander rebuild's ledger (MIT, the same author)."""
import argparse
import datetime
import fcntl
import fnmatch
import json
import os
import platform
from pathlib import Path
import signal
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
sys.dont_write_bytecode = True
from harness import x86_64  # noqa: E402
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

    def of(self, test, half=None):
        """half: x86_64.HALF for the test's other half; a line without one is of this machine's own processor."""
        return [row for row in self.rows if row["test"] == test and row.get("half") == half]

    def passed_keys(self, test, half=None):
        """The keys whose last result is a pass."""
        last = {json.dumps(row["key"], sort_keys=True): row for row in self.of(test, half) if row.get("key")}
        return [row["key"] for row in last.values() if row["result"] == "ok"]

    def why_due(self, test, key, half=None):
        passed = [row["key"] for row in self.of(test, half) if row["result"] == "ok"]
        if not passed:
            return "it failed" if self.of(test, half) else "it never ran"
        changed = [part for part in key if key[part] != passed[-1].get(part)]
        return "changed since it passed: " + ", ".join(changed) if changed else "it failed since it passed"


def reports(do, tests, ledger, args, python=None):
    """Each test's report, and after it that of its x86-64 half when there is a `python` to run that. A worker that dies fails the test it was at, and another goes on with the rest."""
    left = list(tests)
    while left or do == "list":
        worker = Capped([sys.executable, ROOT / "tests/harness/worker.py"], args.mem_gb, args.secs,
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=ROOT)
        at = None
        try:
            with worker.process.stdin as asked:
                json.dump({"do": do, "tests": left, "passed": {t: ledger.passed_keys(t) for t in left} if ledger else {},
                           "passed_x86_64": {t: ledger.passed_keys(t, x86_64.HALF) for t in left} if python else {},
                           "force": args.force, "x86_64": python}, asked)
            for line in worker.process.stdout:
                worker.still_going()
                report = json.loads(line)
                if do == "list":
                    yield report
                elif report["state"] == "waits":
                    continue
                elif report["state"] == "started":
                    at = report
                else:
                    at = None
                    if not report.get("half"):
                        left.remove(report["test"])
                    yield report
            code = worker.wait()
        finally:
            worker.kill()
        if at:
            if not at.get("half"):
                left.remove(at["test"])
            how = worker.why or (f"it crashed ({signal.Signals(code).name})" if code in signal.valid_signals() and code > 1 else f"it ended the worker, exit code {code}")
            yield {**at, "state": "failed", "note": how}
        elif left or code:
            die(f"the worker ended early: {worker.why or f'exit code {code}'}")
        if do == "list":
            return


def called(report):
    return report["test"] + (f" as {report['half']}" if report.get("half") else "")


def git(*command):
    return subprocess.run(["git", "-C", ROOT, *command], capture_output=True, text=True).stdout.strip()


# What reaches every test: a change to one of these is named and not followed.
REACHES_ALL = ("CMakeLists.txt", "shared/game_flags.txt", "tests/harness/")


def builds(args):
    """Builds the tests that a change reaches and runs none. The ledger's file isn't read or written."""
    since = git("rev-parse", "--verify", "-q", args.since + "^{commit}")
    if not since:
        die(f"there is no commit {args.since}: name one with --since")
    since = git("merge-base", since, "HEAD") or since
    changed = {f for listed in (git("diff", "--name-only", "--no-renames", "-z", since), git("ls-files", "-o", "--exclude-standard", "-z")) for f in listed.split("\0") if f}
    every = sorted(f for f in changed if f.startswith(REACHES_ALL))
    print(f"{len(changed)} files changed since {since[:7]}")
    if every:
        print(f"not followed, as they reach every test: {', '.join(every)}")
    worker = Capped([sys.executable, ROOT / "tests/harness/worker.py"], args.mem_gb, args.limit + args.secs,
                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=ROOT)
    names, went = None, {}
    try:
        with worker.process.stdin as asked:
            json.dump({"do": "builds", "changed": sorted(changed.difference(every)), "secs": args.limit}, asked)
        for line in worker.process.stdout:
            report = json.loads(line)
            if names is None:
                names = report["reached"]
                print(f"{len(names)} of {report['of']} tests reached", flush=True)
                continue
            went[report["test"]] = report["state"]
            if report["state"] in ("failed", "can't build"):
                print(f"{'DOES NOT BUILD' if report['state'] == 'failed' else 'CANNOT BUILD'}  {report['test']}: {shortened(report['note'])}", flush=True)
        code = worker.wait()
    finally:
        worker.kill()
    if names is None or code or worker.why:
        print(f"the worker ended early: {worker.why or f'exit code {code}'}")
    left = [name for name in names or [] if went.get(name, "not built") == "not built"]
    if left:
        print(f"not built, out of time (--limit {args.limit:g}): {', '.join(left)}")
    states = list(went.values())
    counts = [(states.count("builds"), "build"), (states.count("failed"), "don't"), (states.count("can't build"), "can't here"), (len(left), "not tried")]
    print(", ".join(f"{n} {what}" for i, (n, what) in enumerate(counts) if n or i < 2))
    return names is None or bool(code or worker.why or left) or any(state != "builds" for state in states)


def shortened(note):
    """What failed, and its first error: for a link, also the first name that is missing."""
    lines = [line.strip() for line in note.splitlines() if line.strip()]
    return " ".join(lines[:3 if len(lines) > 1 and lines[1].startswith(("Undefined", "duplicate")) else 2])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("do", choices=["status", "run", "builds"])
    parser.add_argument("tests", nargs="*")
    parser.add_argument("--all", action="store_true", help="every test that is due; needs --reason")
    parser.add_argument("--force", action="store_true", help="run them even if they passed on this code; needs --reason")
    parser.add_argument("--reason", help="written on the ledger's lines")
    parser.add_argument("--mem-gb", type=float, default=2, help="for a worker and all it starts (default 2)")
    parser.add_argument("--secs", type=float, default=300, help="for one test (default 300)")
    parser.add_argument("--since", default="origin/main", help="builds: what changed since this commit, or since the branch left it (default origin/main)")
    parser.add_argument("--limit", type=float, default=300, help="builds: begin none after so many seconds (default 300)")
    args = parser.parse_args()
    if args.do == "builds":
        if args.tests or args.all or args.force:
            die("builds takes no tests: what changed says which")
        return builds(args)

    ledger = Ledger()
    print(f"ledger: {ledger.path}")
    there = next(reports("list", [], None, args))["tests"]
    wanted = [t for t in there if not args.tests or any(fnmatch.fnmatchcase(t, p) for p in args.tests)]
    unknown = [p for p in args.tests if not fnmatch.filter(there, p)]
    if unknown:
        die(f"no test is called {', '.join(unknown)}. There are: {', '.join(there)}")

    python, why_not = x86_64.find()
    left_out = f"{x86_64.HALF} left out: {why_not}" if why_not else None

    if args.do == "status":
        due, all_of, out = {None: 0, x86_64.HALF: 0}, {None: 0, x86_64.HALF: 0}, 0
        for report in reports("status", wanted, ledger, args, python):
            half = report.get("half")
            if report["state"] == "left out":
                out += 1
                print(f"LEFT OUT {called(report)}: {report['note']}")
                continue
            all_of[half] += 1
            if report["state"] != "passed before":
                due[half] += 1
                why = report.get("note") or ledger.why_due(report["test"], report["key"], half)
                print(f"NOT RUN  {called(report)}: {why}")
        print(f"{all_of[None]} tests: {all_of[None] - due[None]} passed on this code, {due[None]} not run")
        print(left_out or f"as {x86_64.HALF}: {all_of[x86_64.HALF]} tests: {all_of[x86_64.HALF] - due[x86_64.HALF]} passed on this code, {due[x86_64.HALF]} not run" + (f", {out} more left out" if out else ""))
        return any(due.values())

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
    counts = {half: {"ok": 0, "failed": 0, "passed before": 0, "can't run": 0, "left out": 0} for half in (None, x86_64.HALF)}
    for report in reports("run", wanted, ledger, args, python):
        state, note, half = report["state"], report.get("note", ""), report.get("half")
        counts[half][state] += 1
        print(f"{state:13}  {called(report)}" + (f": {note}" if note else ""), flush=True)
        if state in ("ok", "failed"):
            ledger.add({"test": report["test"], **({"half": half} if half else {}), "machine": platform.machine(), "result": state, "key": report.get("key"), "secs": report.get("secs"), "note": note[-400:],
                        "commit": commit, "dirty": dirty, "when": datetime.datetime.now().isoformat(timespec="seconds"),
                        "reason": args.reason, "forced": args.force})
    print(", ".join(f"{n} {state}" for state, n in counts[None].items() if state != "left out"))
    print(left_out or f"as {x86_64.HALF}: " + ", ".join(f"{n} {state}" for state, n in counts[x86_64.HALF].items() if n or state != "left out"))
    return any(c["failed"] + c["can't run"] for c in counts.values())


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))   # so that the worker is ended too
    sys.exit(main())
