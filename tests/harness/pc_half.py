"""What a PC does for tools/pc_tests.py: it builds our side of the tests that it is sent, and answers them. docs/testing.md, "Both
processors".

    python3 pc_half.py batch FOLDER MEM_GB SECS

It says a line of JSON, that it is ready, or busy with another batch in that folder. Then it takes a tar with the sources and what the
tests give our side, builds, says a line for each test with its answer in it, and takes away again what the tests gave.

The answers go back, and tools/pc_tests.py says whether they are right. What is wrong here fails the PC's half, so this file
counts for no test by itself."""
import base64
import contextlib
import fcntl
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import zlib

BATCH = "batch"     # in FOLDER, beside "tree", our sources, and "build", the programs


@contextlib.contextmanager
def alone(folder):
    """The file that holds the folder's lock, None when another batch has it. The lock goes with the last program of the batch, however that ends."""
    name = hashlib.sha256(str(folder).encode()).hexdigest()[:20]
    with open(Path(tempfile.gettempdir()) / f"msr-batch-{name}.lock", "a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            lock = None
        yield lock


def batch(folder, mem_gb, secs):
    with alone(folder) as lock:
        print(json.dumps({"busy": True} if lock is None else {"ready": True}), flush=True)
        if lock is None:
            return 75
        harness, at_work = folder / "tree/tests/harness", None
        try:
            take(folder, sys.stdin.buffer)
            at_work = subprocess.Popen([sys.executable, harness / "capped.py", "--mem-gb", mem_gb, "--secs", secs, "--", sys.executable, harness / "pc_half.py", "answer", folder],
                                       stdin=subprocess.DEVNULL, pass_fds=[lock.fileno()])
            return at_work.wait()
        finally:
            if at_work and at_work.poll() is None:
                at_work.terminate()                  # which ends all that it started
                at_work.wait()
            shutil.rmtree(folder / BATCH, ignore_errors=True)


def take(folder, stream):
    """Files that are the same as last time stay untouched, so that only what changed is built again, and a slow disk is hardly read."""
    shutil.rmtree(folder / BATCH, ignore_errors=True)
    listed = folder / "sent.json"
    was = json.loads(listed.read_text()) if listed.exists() else {}
    listed.unlink(missing_ok=True)                   # stopped halfway, the next one writes them all
    now = {}
    with tarfile.open(fileobj=stream, mode="r|gz") as tar:
        for member in tar:
            path = Path(os.path.normpath(folder / member.name))
            if not member.isfile() or not path.is_relative_to(folder):
                raise RuntimeError(f"{member.name} is no file for {folder}")
            data = tar.extractfile(member).read()
            now[member.name] = hashlib.sha256(data).hexdigest()
            if was.get(member.name) != now[member.name]:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
    for name in was.keys() - now.keys():
        (folder / name).unlink(missing_ok=True)
    listed.write_text(json.dumps({name: digest for name, digest in now.items() if not name.startswith(BATCH)}))


def made_by():
    said = subprocess.run([os.environ.get("CXX", "c++"), "--version"], capture_output=True, text=True).stdout.splitlines()
    return f"{platform.machine()} {platform.system()}, {said[0] if said else 'no compiler'}"


class Programs:
    def __init__(self, folder, targets, jobs):
        self.build, self.tree, self.jobs, self.wrong = folder / "build", folder / "tree", jobs, None
        if not targets:
            return
        if not (self.build / "build.ninja").exists():
            done = self._run("cmake", "-S", self.tree, "-B", self.build, "-G", "Ninja")
            if done.returncode:
                self.wrong = f"the build folder can't be made:\n{done.stderr[-3000:]}"
                return
        self._run("ninja", "-C", self.build, f"-j{jobs}", "-k", "0", *targets)

    @staticmethod
    def _run(*command):
        return subprocess.run(command, capture_output=True, text=True, errors="replace")

    def answer(self, target, arguments, given, secs):
        if self.wrong:
            return {"wrong": self.wrong}
        done = self._run("ninja", "-C", self.build, f"-j{self.jobs}", target)
        if done.returncode:
            lines = done.stdout.splitlines()
            first = next((i for i, line in enumerate(lines) if "error:" in line or "undefined reference" in line), 0)
            return {"wrong": f"{target} doesn't build:\n" + "\n".join(lines[first:])[:3000]}
        env = dict(os.environ, MSR_NO_USER_FOLDERS="1", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
        try:
            with open(given, "rb") as file:
                said = subprocess.run([self.build / target, *arguments], stdin=file, stdout=subprocess.PIPE, cwd=self.tree, env=env, timeout=secs)
        except subprocess.TimeoutExpired:
            return {"wrong": f"it wasn't done after {secs:g} s"}
        if said.returncode < 0:
            return {"wrong": f"it crashed ({signal.Signals(-said.returncode).name})"}
        return {"code": said.returncode, "output": base64.b64encode(zlib.compress(said.stdout)).decode()}


def answer(folder):
    asked = json.loads((folder / BATCH / "asked.json").read_text())
    sys.path.insert(0, str(folder / "tree/tests"))
    sys.dont_write_bytecode = True
    from harness import x86_64
    out = os.fdopen(os.dup(1), "w")
    os.dup2(2, 1)

    def say(**what):
        print(json.dumps(what), file=out, flush=True)

    say(made_by=made_by())
    functions = x86_64.Half([sys.executable])
    programs = Programs(folder, sorted({row["target"] for row in asked["tests"] if "target" in row}), asked["jobs"])
    for row in asked["tests"]:
        name = row["test"]
        if "target" in row:
            say(test=name, **programs.answer(row["target"], row["arguments"], folder / BATCH / f"{name}.input", asked["secs"]))
            continue
        try:
            said = functions._ask(test=name)
            if said["answers"] != row["answers"] and said["inputs"] == row["inputs"]:   # then all of them, to say which one is another
                said["cases"] = [functions._ask(test=name, case=i)["answer"] for i in range(len(functions._ask(test=name, cases=True)["cases"]))]
            say(test=name, **said)
        except x86_64.LeftOut as why:
            say(test=name, left_out=str(why))
        except RuntimeError as why:
            say(test=name, wrong=str(why))


if __name__ == "__main__":
    does, where = sys.argv[1], Path(sys.argv[2])
    where.mkdir(parents=True, exist_ok=True)
    where = where.resolve()
    if does == "answer":
        answer(where)
    else:
        signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
        sys.exit(batch(where, *sys.argv[3:5]))
