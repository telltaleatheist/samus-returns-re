#!/usr/bin/env python3
"""Which conditions of the original's code the comparisons never take both ways (docs/testing.md, "Which branches are never taken").

    tools/branches_taken.py run folder test ...      runs each comparison with a count, and writes folder/<test>.json. It says nothing to the ledger.
                                                     What an earlier test of the folder took both ways isn't counted again. --all: it is, and however often.
    tools/branches_taken.py join folder              one line a ported function: its conditions that no test took both ways

Only ported functions count (docs/port-inventory.tsv), each from when a test first comes into it. MSR_CODE_BIN names your code.bin; build the tests' programs first."""
import atexit
import bisect
import collections
import csv
import json
import os
from pathlib import Path
import runpy
import signal
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tests/world")]
sys.dont_write_bytecode = True
ALWAYS = 14
ENOUGH = 20000                                       # times one way, then a test counts a condition no longer: join names those apart
MEMORY_GB, SECONDS = 6, 1500                         # of one test


def ported():
    """Each ported function's address, its end and its line in the inventory."""
    with open(ROOT / "docs/port-inventory.tsv", newline="") as file:
        rows = [row for row in csv.DictReader(file, delimiter="\t") if row["ported_where"] and row["subsystem"] != "sdk"]
    return sorted((int(row["address"], 16), int(row["address"], 16) + int(row["size"]), row) for row in rows)


def conditions(read, first, last):
    """Where a function has instructions with a condition, a switch's cases among them."""
    found, seen, waiting = [], set(), [first]
    while waiting:
        at = waiting.pop()
        while first <= at < last and at not in seen:
            seen.add(at)
            its = read(at)
            condition = its >> 28
            if condition == 15:                      # no condition: another kind of instruction
                at += 4
                continue
            if condition < ALWAYS:
                found.append(at)
            if its >> 24 & 0xF == 0xA:               # a branch
                waiting.append(at + 8 + ((its & 0xFFFFFF ^ 0x800000) - 0x800000) * 4)
            if its & 0x0FFFFFF0 == 0x079FF100:       # ldr pc, [pc, rN, lsl 2]: addresses follow
                case = at + 8
                while case < last and first <= read(case) < last:
                    waiting.append(read(case))
                    case += 4
            if its & 0x0FFFFFF0 == 0x008FF100:       # add pc, pc, rN, lsl 2: branches follow
                case = at + 8
                while case < last and read(case) >> 24 == 0xEA:
                    waiting.append(case)
                    case += 4
            ends = its >> 24 & 0xF == 0xA or its & 0x0FFFFFF0 == 0x012FFF10 or its & 0x0E108000 == 0x08108000 or its & 0x0C10F000 == 0x0410F000 or its & 0x0FFFFFF0 == 0x008FF100
            if ends and condition >= ALWAYS:
                break
            at += 4
    return sorted(found)


class Count:
    """Hooks a function's conditions once a test comes into it, and lets go of each that went both ways."""

    def __init__(self, folder=None):
        """folder: of the tests before, whose conditions needn't be counted again, nor one without end."""
        self.both, self.enough = taken_both_ways(folder) if folder else set(), ENOUGH if folder else float("inf")
        self.functions = ported()
        self.begins = [first for first, _, _ in self.functions]
        self.known, self.ways, self.ran = set(), {}, {}

    def listen(self, uc):
        from unicorn import UC_HOOK_CODE, UC_HOOK_EDGE_GENERATED, arm_const as arm
        from branches import HOLDS
        from harness.uncounted import without_count
        hook = uc.hook_add
        known, mine, done, new = set(), {}, [], []   # a test may have more than one Unicorn
        without_count(uc)
        begin = uc.emu_start
        read = lambda at: struct.unpack("<I", uc.mem_read(at, 4))[0]            # noqa: E731

        def reached(_uc, at, _size, holds):
            flags = uc.reg_read(arm.UC_ARM_REG_CPSR) >> 28
            ways = self.ways[at]
            ways[bool(holds(flags >> 3 & 1, flags >> 2 & 1, flags >> 1 & 1, flags & 1))] += 1
            if (ways[0] and ways[1] or ways[0] + ways[1] >= self.enough) and at in mine:
                done.append(mine.pop(at))

        def goes_on(_uc, at, _size, first):          # past its first instruction: nothing stands in for it
            if not self.ran[first]:
                self.ran[first] = 1
            if first in mine:
                done.append(mine.pop(first))

        def comes(at):
            i = bisect.bisect_right(self.begins, at) - 1
            if i < 0 or at >= self.functions[i][1] or i in known:
                return
            known.add(i)
            first, last, _ = self.functions[i]
            self.ran.setdefault(first, 0)
            if last - first > 4 and not self.ran[first]:
                mine[first] = hook(UC_HOOK_CODE, goes_on, first, first + 4, first + 4)
            for each in conditions(read, first, last):
                ways = self.ways.setdefault(each, [0, 0])
                if not (ways[0] and ways[1]) and ways[0] + ways[1] < self.enough and each != first and each not in self.both:
                    mine[each] = hook(UC_HOOK_CODE, reached, HOLDS[read(each) >> 28], each, each)
            new.append((first, last))

        def start(first, last, *_, **__):
            comes(first & ~1)
            drop()
            try:
                return begin(first, last)
            finally:
                drop()

        def drop():
            for each in done:
                uc.hook_del(each)
            for first, last in new:
                uc.ctl_remove_cache(first, last)
            done.clear(), new.clear()
        hook(UC_HOOK_EDGE_GENERATED, lambda _uc, now, _before, _data: comes(now.pc))
        uc.emu_start = start

    def write(self, path):
        part = Path(f"{path}.part")                  # another lane may be reading
        part.write_text(json.dumps({"ran": {f"{at:X}": its for at, its in self.ran.items()}, "ways": {f"{at:X}": its for at, its in self.ways.items()}}))
        part.replace(path)


def taken_both_ways(folder):
    joined = collections.defaultdict(lambda: [0, 0])
    for file in Path(folder).glob("*.json"):
        for at, ways in json.loads(file.read_text())["ways"].items():
            joined[int(at, 16)][0] += ways[0]
            joined[int(at, 16)][1] += ways[1]
    return {at for at, ways in joined.items() if all(ways)}


def counted(all_again, out, script, *arguments):
    """In a process of its own: the script, as if it were started by itself."""
    from harness import original
    count, begins = Count(None if all_again == "1" else Path(out).parent), original.Original._start

    def start(self):
        begins(self)
        count.listen(self._uc)
    original.Original._start = start
    atexit.register(count.write, out)
    sys.argv = [script, *arguments]
    sys.path.insert(0, str(Path(script).parent))
    runpy.run_path(script, run_name="__main__")


def run(folder, names, all_again):
    from harness import registry
    from harness.capped import Capped
    from harness.program import BUILD, Program
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    tests = registry.tests() if hasattr(registry, "tests") else registry.load()
    failed = 0
    for name in names:
        its = tests[name]
        if not isinstance(its, Program) or not its.script:
            sys.exit(f"branches_taken: {name} is no script that runs the original")
        env = dict(os.environ, MSR_PROGRAM=str(BUILD / (its.target or "")), PYTHONDONTWRITEBYTECODE="1", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MSR_NO_USER_FOLDERS="1")
        done = Capped([sys.executable, __file__, "counted", str(int(all_again)), folder / f"{name}.json", ROOT / its.script, *its.arguments], MEMORY_GB, SECONDS, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            said = done.process.stdout.read()
            code = done.wait()
        finally:
            done.kill()
        failed += code != 0
        print(f"{name}: {'ok' if code == 0 else f'exit code {code}'} {(said.strip().splitlines() or [''])[-1][:150]}", flush=True)
    return failed


def join(folder):
    """A line a function: how many conditions it has, how many went both ways, and those that didn't, each with how often it held and didn't; "?" after one of which a test had enough."""
    from branches import CONDITIONS
    from harness.original import TEXT, code_bin
    image = code_bin.bytes()
    read = lambda at: struct.unpack_from("<I", image, at - TEXT)[0]             # noqa: E731
    ways, ran, often = collections.defaultdict(lambda: [0, 0]), {}, set()
    for file in sorted(Path(folder).glob("*.json")):
        its = json.loads(file.read_text())
        for at, each in its["ways"].items():
            ways[int(at, 16)] = [a + b for a, b in zip(ways[int(at, 16)], each)]
            if sum(each) >= ENOUGH:
                often.add(int(at, 16))
        for at, each in its["ran"].items():
            ran[int(at, 16)] = ran.get(int(at, 16), 0) or each
    print("address\tsize\tsubsystem\tported_where\tstate\tconditions\tboth\tone_way")
    for first, last, row in ported():
        if first not in ran:
            continue
        all_of = conditions(read, first, last)
        rare = [at for at in all_of if not all(ways[at])]
        alone = last - first > 4 and not ran[first]
        print(f"{first:X}", last - first, row["subsystem"], row["ported_where"], "stood in for" if alone else "ran", len(all_of), len(all_of) - len(rare),
              " ".join(f"{at:X}{CONDITIONS[read(at) >> 28]}:{ways[at][1]}/{ways[at][0]}{'?' if at in often else ''}" for at in rare), sep="\t")


if __name__ == "__main__":
    what, *given = sys.argv[1:] or [""]
    if what == "counted":
        counted(*given)
    elif what == "run" and len(given) > 1:
        names = [each for each in given[1:] if each != "--all"]
        sys.exit(run(given[0], names, "--all" in given) and 1)
    elif what == "join" and len(given) == 1:
        join(given[0])
    else:
        sys.exit(__doc__)
