#!/usr/bin/env python3
"""The x86-64 half of the tests, on a PC (docs/testing.md, "Both processors").

    tools/pc_tests.py status test ...
    tools/pc_tests.py run test ... [--force --reason "why"]

A test's answers have to be the original's here first: its ARM64 half passed on this code (tools/test_ledger.py). Then the PC
gets our sources and what the test gives our side, builds that, and sends its answers back, which are judged here and go
into the ledger. The original stays here, and so does whatever was read from the player's copy but for what a test gives our side.

MSR_PC is the command that runs another there, `ssh pc` or `ssh pc wsl.exe --`, and MSR_PC_FOLDER a folder of its own there. It needs
Python 3.9 or later, CMake, Ninja, SDL3 and a C++ compiler; without clang++, the tests on the game's objects are left out."""
import argparse
import base64
import datetime
import fnmatch
import io
import json
import os
from pathlib import Path
import pickle
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zlib

import test_ledger
from test_ledger import ROOT, Ledger, die, git
from harness import native, program, registry, x86_64

HALF = x86_64.HALF


def key_of(test, key):
    """What a pass on a PC stands for. key: the ARM64 half's. Our own code is in it as ARM64 has it, since a change may show in the other's answers alone."""
    of = {"arm64": registry.digest(json.dumps(key, sort_keys=True).encode())}
    return {**of, **x86_64.script_of(test)} if isinstance(test, program.Program) else {**of, "code": native.code_of(test.name)}


class Sent:
    """What the PC gets: our sources, and what each test gives our side. In a file, as that can be hundreds of megabytes."""

    def __init__(self, file):
        self._file = file
        self._tar = tarfile.open(fileobj=self._file, mode="w:gz", compresslevel=3)
        for name in filter(None, git("ls-files", "-z", "--recurse-submodules").split("\0")):
            if (ROOT / name).is_file():
                self.add(f"tree/{name}", (ROOT / name).read_bytes())

    def add(self, name, data):
        info = tarfile.TarInfo(name)
        info.size = len(data)
        self._tar.addfile(info, io.BytesIO(data))

    def add_file(self, name, path):
        info = tarfile.TarInfo(name)
        info.size = path.stat().st_size
        with open(path, "rb") as file:
            self._tar.addfile(info, file)

    def give(self, to):
        self._tar.close()
        self._file.seek(0)
        shutil.copyfileobj(self._file, to)


def start(there, folder, args):
    """The PC's side, ready to take a batch. pc_half.py stands in the folder by itself, since it is what takes the rest."""
    for command, given in (["mkdir", "-p", folder], b""), (["tee", f"{folder}/pc_half.py"], (ROOT / "tests/harness/pc_half.py").read_bytes()):
        done = subprocess.run([*there, *command], input=given, capture_output=True)
        if done.returncode:
            die(f"the PC can't be used, exit code {done.returncode}: {done.stderr.decode(errors='replace')[-2000:]}")
    pc = subprocess.Popen([*there, "nice", "python3", f"{folder}/pc_half.py", "batch", folder, f"{args.mem_gb:g}", f"{args.limit:g}"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    said = pc.stdout.readline()
    if not said or "ready" not in json.loads(said):
        pc.stdin.close()
        pc.wait()
        die("another batch is running in that folder on the PC: try again when it is done" if said else "the PC's side doesn't start")
    return pc


def ours(test, sent, out):
    """Puts what the test gives our program into the batch, and what the ARM64 one says to it into the file `out`. The program's arguments."""
    arguments, given = x86_64.recorded(test)
    env = dict(os.environ, MSR_NO_USER_FOLDERS="1", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    code = x86_64.run_into(out, [program.BUILD / test.target, *arguments], given, env)
    sent.add_file(f"batch/{test.name}.input", given)
    given.unlink()
    if code:
        raise RuntimeError(f"{test.target} ends with exit code {code} here")
    return arguments


def unpacked(text, file):
    """The PC's output for a program, out of its line into a file."""
    parts = zlib.decompressobj()
    with open(file, "wb") as out:
        for at in range(0, len(text), x86_64.PART):         # a multiple of 4, as base64 needs
            packed = base64.b64decode(text[at:at + x86_64.PART])
            while packed:
                out.write(parts.decompress(packed, x86_64.PART))
                packed = parts.unconsumed_tail
        out.write(parts.flush())
    return file


def judged(test, key, said, output):
    """(result, note) for what the PC said of a test. output: the file with what the ARM64 program said."""
    if "left_out" in said:
        return "left out", said["left_out"]
    if "wrong" in said:
        return "failed", said["wrong"]
    if isinstance(test, program.Program):
        if said["code"]:
            return "failed", f"exit code {said['code']} there, 0 here"
        wrong, note = x86_64.compared(test, output, unpacked(said.pop("output"), output.with_suffix(".pc")))
        return ("failed", wrong) if wrong else ("ok", note)
    if said["inputs"] != key["inputs"]:
        return "failed", "the PC's Python made other inputs from the same test: the two halves can't be compared"
    if said["answers"] == key["answers"]:
        return "ok", "the same answers"
    test.key()                                       # our own answers once more, to say which one is another
    if len(x86_64.answers_of(test)) != len(said["cases"]):
        return "failed", f"{len(said['cases'])} cases there, {len(x86_64.answers_of(test))} here"
    for i, (mine, other) in enumerate(zip(x86_64.answers_of(test), said["cases"])):
        other = pickle.loads(bytes.fromhex(other))
        if mine != other:
            return "failed", f"case {i} of {len(said['cases'])}{x86_64.told(test, i, mine, other)}. Ours as ARM64 gives what the original does"
    return "ok", "the same answers"                  # an addition's key() holds Python code as text, which another Python writes in another way


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("do", choices=["status", "run"])
    parser.add_argument("tests", nargs="+", help="names or patterns")
    parser.add_argument("--force", action="store_true", help="those that passed on this code too; needs --reason")
    parser.add_argument("--reason", help="written on the ledger's lines")
    parser.add_argument("--jobs", type=int, default=4, help="how many files the PC compiles at once (default 4)")
    parser.add_argument("--mem-gb", type=float, default=6, help="for everything on the PC together (default 6)")
    parser.add_argument("--secs", type=float, default=300, help="for one program there (default 300)")
    parser.add_argument("--limit", type=float, default=3600, help="for all of it there, the building too (default 3600)")
    args = parser.parse_args()
    if args.force and not args.reason:
        die("--force needs a --reason")
    ledger, tests = Ledger(), registry.tests()
    unknown = [p for p in args.tests if not fnmatch.filter(tests, p)]
    if unknown:
        die(f"no test is called {', '.join(unknown)}")
    wanted = [name for name in sorted(tests) if any(fnmatch.fnmatchcase(name, p) for p in args.tests)]

    due, passed, out = {}, 0, 0
    asks = argparse.Namespace(force=False, mem_gb=2, secs=300)
    for row in test_ledger.reports("status", [name for name in wanted if x86_64.Half.of(tests[name])], ledger, asks):
        name = row["test"]
        test = tests[name]
        if row["state"] != "passed before":
            out += 1
            print(f"left out       {name}: its ARM64 half hasn't passed on this code" + (f" ({row['note'][:200]})" if row["state"] == "failed" else ""))
        elif (key := key_of(test, row["key"])) in ledger.passed_keys(name, HALF) and not args.force:
            passed += 1
        else:
            due[name] = (row["key"], key)
            if args.do == "status":
                print(f"NOT RUN        {name}: {ledger.why_due(name, key, HALF)}")
    without = len(wanted) - len(due) - passed - out
    if args.do == "status" or not due:
        print(f"on a PC: {passed} passed on this code, {len(due)} not run, {out} left out, {without} have no such half")
        return bool(due)
    for name in ("MSR_PC", "MSR_PC_FOLDER"):
        if not os.environ.get(name):
            die(f"{name} isn't set (docs/testing.md, \"Both processors\")")

    with tempfile.TemporaryDirectory() as folder:
        return batch(args, ledger, tests, due, Path(folder), passed, out)


def batch(args, ledger, tests, due, folder, passed, out):
    pc = start(shlex.split(os.environ["MSR_PC"]), os.environ["MSR_PC_FOLDER"], args)
    file = tempfile.TemporaryFile(dir=folder)
    sent, asked, counts = Sent(file), [], {"ok": 0, "failed": 0, "left out": out}
    commit, dirty = git("rev-parse", "HEAD"), bool(git("status", "--porcelain"))
    machine = None

    def note(name, state, says):
        counts[state] += 1
        print(f"{state:13}  {name} on a PC" + (f": {says}" if says else ""), flush=True)
        if state != "left out":
            ledger.add({"test": name, "half": HALF, "machine": machine, "result": state, "key": due[name][1], "note": says[-400:], "commit": commit, "dirty": dirty,
                        "when": datetime.datetime.now().isoformat(timespec="seconds"), "reason": args.reason, "forced": args.force})
    for name, (key, _) in due.items():
        if isinstance(tests[name], program.Program):
            arguments = ours(tests[name], sent, folder / name)
            asked.append({"test": name, "target": tests[name].target, "arguments": arguments})
        else:
            asked.append({"test": name, "inputs": key["inputs"], "answers": key["answers"]})
    sent.add("batch/asked.json", json.dumps({"tests": asked, "jobs": args.jobs, "secs": args.secs}).encode())
    left = set(due)
    with file:                                       # and then it is gone
        sent.give(pc.stdin)
    pc.stdin.close()
    for line in pc.stdout:
        said = json.loads(line)
        if "made_by" in said:
            machine = said["made_by"]
            print(f"the PC: {machine}", flush=True)
            continue
        name = said["test"]
        left.discard(name)
        note(name, *judged(tests[name], due[name][0], said, folder / name))
        registry.let_go(tests[name])
        for made in (folder / name, folder / f"{name}.pc"):
            made.unlink(missing_ok=True)
    code = pc.wait()
    if left:
        print(f"no answer      {', '.join(sorted(left))}: the PC's side ended, exit code {code}")
    print(f"on a PC: {counts['ok']} ok, {counts['failed']} failed, {passed} passed before, {counts['left out']} left out" + (f", {len(left)} without an answer" if left else ""))
    return bool(counts["failed"] or left)


if __name__ == "__main__":
    if os.environ.pop("MSR_PC_TESTS_CAPPED", None):
        sys.exit(main())
    capped = [sys.executable, str(ROOT / "tests/harness/capped.py"), "--mem-gb", "2", "--secs", "7200", "--", sys.executable, *sys.argv]
    os.execve(sys.executable, capped, dict(os.environ, MSR_PC_TESTS_CAPPED="1"))
