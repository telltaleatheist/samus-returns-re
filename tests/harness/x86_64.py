"""The other processor: our side of a test once more, built as x86-64 and called by an x86-64 Python, on a PC
(tools/pc_tests.py) or, when one is named, through Rosetta on an ARM Mac. docs/testing.md, "Both processors".

The original isn't run for it. A test's ARM64 half has passed, so its answers are the original's, and the x86-64 half passes
when it gives the same ones to the same inputs. What is wrong here fails that half, so this file counts for no test by itself.

Run as a program, this is the x86-64 Python's end: a line of JSON in for each question, one out."""
import hashlib
import json
import os
from pathlib import Path
import pickle
import platform
import signal
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness import native, program, registry  # noqa: E402
from harness.differential import Differential  # noqa: E402
from harness.instructions import Instructions  # noqa: E402
from harness import instructions  # noqa: E402

HALF = "x86-64"
OLDEST = (3, 9)
PART = 1 << 20             # of an output, read at once


def find():
    """(the command of an x86-64 Python this machine can run, None), or (None, why there is none)."""
    named = os.environ.get("MSR_X86_64_PYTHON")
    if not named or named == "none":
        return None, "tools/pc_tests.py has a PC run it"
    if platform.machine() in ("x86_64", "AMD64"):
        return None, "this machine is x86-64 itself"
    if platform.machine() != "arm64" or sys.platform != "darwin":
        return None, "it needs an ARM Mac"
    asks = "import json, platform, sys; print(json.dumps([platform.machine(), sys.version_info[:2]]))"
    command = ["arch", "-x86_64", named]
    try:
        said = subprocess.run([*command, "-c", asks], capture_output=True, text=True, timeout=60)
        machine, version = json.loads(said.stdout)
        if machine == "x86_64" and tuple(version) >= OLDEST:
            return command, None
    except (OSError, ValueError, subprocess.TimeoutExpired):
        pass
    return None, f"{named} is no Python 3.9 or later that runs as x86-64 (it needs Rosetta)"


class LeftOut(Exception):
    """This test can't run in the x86-64 Python: neither a pass nor a failure."""


class Half:
    """The x86-64 half of the tests, for the worker."""

    def __init__(self, command, waits=lambda: None):
        """waits() is called again and again while another builds; `waited` is for how long, in seconds, since it was last set to 0."""
        self._command, self._process, self._waits, self.waited = command, None, waits, 0

    def _wait(self):
        time.sleep(program.WAITS)
        self.waited += program.WAITS
        self._waits()

    def _ask(self, **question):
        if self._process is None:
            self._process = subprocess.Popen([*self._command, __file__], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=native.ROOT)
        try:
            self._process.stdin.write(json.dumps(question) + "\n")
            self._process.stdin.flush()
            line = self._process.stdout.readline()
        except BrokenPipeError:
            line = ""
        if not line:
            code, self._process = self._process.wait(), None
            raise RuntimeError(f"it crashed ({signal.Signals(code).name})" if code in signal.valid_signals() and code > 1 else f"its Python ended, exit code {code}")
        said = json.loads(line)
        if "left out" in said:
            raise LeftOut(said["left out"])
        if "error" in said:
            raise RuntimeError(said["error"])
        return said

    @staticmethod
    def of(test):
        """Whether the test has such a half: each on a function or an instruction, and the programs that ask for one."""
        return not isinstance(test, program.Program) or bool(test.x86_64)

    def key(self, test, key):
        """What a pass stands for. key: the ARM64 half's, whose answers the original has given."""
        if isinstance(test, program.Program):
            self._programs = _programs(test, self._wait)
            parts = {"program": registry.digest(self._programs[1].read_bytes()), "arm64": registry.digest(json.dumps(key, sort_keys=True).encode())}
            return {**parts, **script_of(test)}
        return {"original": key["original"], **self._ask(test=test.name)}

    def judge(self, test, key, mine):
        """What is wrong, None when nothing is, and a note. mine: what key() gave."""
        if isinstance(test, program.Program):
            return _judge_program(test, *self._programs)
        if mine["inputs"] != key["inputs"]:
            return "the x86-64 Python made other inputs from the same test: the two halves can't be compared", ""
        if mine["answers"] == key["answers"]:
            return None, "the same answers"
        cases, theirs = answers_of(test), self._ask(test=test.name, cases=True)["cases"]
        for i, (answer, digest) in enumerate(zip(cases, theirs)):
            if _digest(answer) != digest:
                other = pickle.loads(bytes.fromhex(self._ask(test=test.name, case=i)["answer"]))
                return f"case {i} of {len(cases)}{told(test, i, answer, other)}. Ours as ARM64 gives what the original does", ""
        return None, "the same answers"              # an addition's key() holds Python code as text, which another Python writes in another way


def answers_of(test):
    return [run[2] for run in test._runs] if isinstance(test, Differential) else test._answers


def _digest(answer):
    return hashlib.sha256(repr(answer).encode()).hexdigest()[:20]


def told(test, i, answer, other):
    if isinstance(test, Differential):
        shown = ", ".join(f"0x{a:08X}" for a in test._runs[i][0])
        return f", arguments {shown}: {test._difference(test._cases[i], answer, other)}"
    given = ", ".join(f"{name} = 0x{value:08X}" for name, value in zip(test.takes, test._cases[i]))
    return f", {test.text} with {given}: the original gives 0x{answer:08X}, ours 0x{other:08X}"


# --- tests that are programs ---
RECORDER = """#!/bin/sh
printf '%s\\n' "$@" > "$0.arguments"
cat > "$0.input"
exit 1
"""


def _programs(test, waits=program.rest):
    """The test's program as both processors run it: (ARM64, x86-64)."""
    build = program.BUILD / "x86_64"
    with program.one_builder(build, waits) as how:
        if not (build / "build.ninja").exists():
            done = subprocess.run(["cmake", "-S", native.ROOT, "-B", build, "-G", "Ninja", "-DCMAKE_OSX_ARCHITECTURES=x86_64"], **how)
            if done.returncode:
                raise RuntimeError(f"the x86-64 build folder can't be made:\n{done.stderr[-3000:]}")
        done = subprocess.run(["ninja", "-C", build, "-j2", test.target], **how)
    if done.returncode:
        raise RuntimeError(f"{test.target} doesn't build as x86-64:\n{done.stdout[-3000:]}")
    return program.BUILD / test.target, build / test.target


def _judge_program(test, arm64, x86_64):
    env = dict(os.environ, MSR_NO_USER_FOLDERS="1", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    arguments, given = recorded(test)
    files = [given.with_name(name) for name in ("output-arm64", "output-x86_64")]
    try:
        codes = [run_into(out, [file, *arguments], given, env) for file, out in zip((arm64, x86_64), files)]
        if any(codes):
            return f"exit code {codes[0]} as ARM64, {codes[1]} as x86-64", ""
        return compared(test, *files)
    finally:
        for file in (given, *files):
            file.unlink(missing_ok=True)


def run_into(out, command, given, env):
    """Runs a program with the file `given` as its input and `out` for what it says. Its exit code."""
    with open(given, "rb") as read, open(out, "wb") as write:
        return subprocess.run(command, stdin=read, stdout=write, cwd=native.ROOT, env=env).returncode


def script_of(test):
    """A script of its own for this half counts in its key."""
    return {} if test.x86_64 is True else {"script": registry.digest(registry.python_text(native.ROOT / test.x86_64).encode())}


def recorded(test):
    """What the script gives our program, taken by one that ends with an error, so that the script goes no further: its arguments, and the file of its input."""
    folder = native.BUILD / test.name
    folder.mkdir(parents=True, exist_ok=True)
    recorder = folder / "recorder"
    arguments, given = Path(f"{recorder}.arguments"), Path(f"{recorder}.input")
    for file in (arguments, given):
        file.unlink(missing_ok=True)
    recorder.write_text(RECORDER)
    recorder.chmod(0o755)
    script = test.script if test.x86_64 is True else test.x86_64
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", MSR_NO_USER_FOLDERS="1", MSR_PROGRAM=str(recorder))
    env.pop("MSR_OUTPUTS", None)
    done = subprocess.run([sys.executable, native.ROOT / script, *test.arguments], cwd=native.ROOT, env=env, capture_output=True)
    if done.returncode == 0 or not given.exists():
        raise RuntimeError(f"{script} doesn't give our program all its input before anything else: the x86-64 half needs that")
    return arguments.read_text().splitlines(), given


def compared(test, a, b):
    """What is wrong with the x86-64 program's output, the file b, None when nothing is, and a note. a: the ARM64 program's. Some
    have hundreds of megabytes, so they are never held whole."""
    if test.x86_64 is not True:
        return _compared_by_script(test, a, b)
    with open(a, "rb") as one, open(b, "rb") as other:
        at = 0
        while (x := one.read(PART)) == (y := other.read(PART)):
            if not x:
                return None, f"the same {at} bytes"
            at += len(x)
        at += next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
        shown = []
        for file in (one, other):
            file.seek(at & ~3)
            shown.append(_shown(file.read(16)))
    return f"the output differs from byte {at} of {a.stat().st_size}: ARM64, and the original, {shown[0]}; x86-64 {shown[1]}", ""


def _compared_by_script(test, *files):
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", MSR_PROGRAM="", MSR_OUTPUTS=os.pathsep.join(map(str, files)))
    done = subprocess.run([sys.executable, native.ROOT / test.x86_64, *test.arguments], cwd=native.ROOT, env=env, capture_output=True, text=True)
    said = (done.stdout + done.stderr).strip()
    return (None, said.splitlines()[-1] if said else "") if done.returncode == 0 else (f"exit code {done.returncode}\n{said[-3000:]}", "")


def _shown(data):
    return repr(data.decode()) if data.isascii() and data.decode().isprintable() else data.hex(" ", 4)


# --- the x86-64 Python's end ---
def _serve():
    from harness.worker import end_quietly_on_a_crash, end_with_the_ledger
    end_with_the_ledger()
    end_quietly_on_a_crash()
    answers = os.fdopen(os.dup(1), "w")
    os.dup2(2, 1)
    plain, native.BUILD = native.compiler, native.ROOT / "build/tests-x86_64"
    if sys.platform == "darwin" and platform.machine() == "x86_64":
        native.compiler = lambda: [*plain(), "-arch", "x86_64"]
    tests, at = registry.tests(may_lack=("unicorn",)), None
    for line in sys.stdin:
        question = json.loads(line)
        try:
            if question["test"] not in tests:
                raise ModuleNotFoundError("its file wants a module this Python lacks: " + ", ".join(f"{file} wants {module}" for file, module in registry.lacking.items()))
            test = tests[question["test"]]
            if "cases" in question:
                said = {"cases": [_digest(a) for a in answers_of(test)]}
            elif "case" in question:
                said = {"answer": pickle.dumps(answers_of(test)[question["case"]], protocol=4).hex()}
            else:
                if at:
                    registry.let_go(at)
                at, said = test, _instruction_answers(test) if isinstance(test, Instructions) else test.answers()
        except (ModuleNotFoundError, registry.CannotRun) as missing:
            said = {"left out": str(missing)}
        except Exception as error:  # noqa: BLE001
            said = {"error": str(error) if isinstance(error, RuntimeError) else f"{type(error).__name__}: {error}"}
        print(json.dumps(said), file=answers, flush=True)


def _instruction_answers(test):
    """As Instructions.key(), whose file counts in the original's part of the key and so is left as it is."""
    test._cases = [tuple(instructions.floats.of(v, instructions.SIZES[kind]) if kind[0] == "f" else v & 0xFFFFFFFF for v, kind in zip(case, test.takes.values()))
                   for case in test.cases(instructions.random.Random(test.name))]
    ours = native.Function(native.library(test.name, test.sources, test.glue), list(test.takes.values()), "u32" if test.result == "cpsr" else test.kind)
    test._answers = [ours(*case) for case in test._cases]
    return {"inputs": instructions._hash(test.address, test.count, test.takes, test.result, test.kind, test._cases), "answers": instructions._hash(test._answers)}


if __name__ == "__main__":
    _serve()
