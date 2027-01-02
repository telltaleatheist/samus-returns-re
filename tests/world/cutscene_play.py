#!/usr/bin/env python3
"""How a cutscene goes from take to take, ours (src/game/world/cutscene.cpp) against the original's: it is launched (0x162A1C, 0x182740, with who is in flight: 0x1BB220, 0x1BB5A0), steps (0x2EDC8C, 0x2ECE90), another
take is asked for (0x2ECE3C, 0x59CAA0), the player asks to skip it (0x2ED658), it is skipped in the dark (0x2ECAD4), and is over (0x2ED96C). Takes that follow one another or not, can be skipped or not, were seen or
not, in a game that was finished or not; scripts at their ends, some of which launch another; a player who is dead or not there. After each request all that was called is compared in its order, with what the manager
keeps: when the player gets the game back, and what a skip leaves.

Stood in for on both sides, and noted: the scene of a take (cutscene_play's own: take_scene has it), the fades, the sounds and the music, the scripts, the settling of the entities, their steps, and what the parts of the
player hear as a cutscene begins (0x1B9C24) and is over (0x592EBC). The blackboards' sections are made up (0x1C5428, 0x6A4F40), and so is whether the game was finished (0x26E080).
Left out by ours: the voice, the rumble, loading meanwhile, and the frame at which a take can begin. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from branches import Branches  # noqa: E402
from cutscene_waits import call_inside, room, string  # noqa: E402
from sub_areas import arg, put, uc, word  # noqa: E402

arm = guest.arm
CODE = {0x162A1C: 400, 0x182740: 700, 0x1BB220: 60, 0x1BB5A0: 64, 0x2ECAD4: 872, 0x2ECE3C: 84, 0x2ED658: 748, 0x2ED96C: 356, 0x2EDC8C: 300}
NAMES = [f"cutscenes/introalpha/takes/0{i}" for i in range(1, 5)]
STREAM = 0x6E6E84                                        # the table of a stream over memory
found = collections.Counter()
now = None
byte = lambda at: uc.mem_read(at, 1)[0]                                          # noqa: E731
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]            # noqa: E731
s = lambda i: uc.reg_read(getattr(arm, f"UC_ARM_REG_S{i}"))                      # noqa: E731
text = lambda at: guest.text_at(word(at)).decode() if word(at) else ""           # noqa: E731


def say(line):
    now.said.append(line)
    return 0


def over(take):
    """As its step does at its end: what comes next is told to the manager."""
    uc.mem_write(take + 0xF4, b"\0\1")
    put(now.manager + 4, *guest.words(take + 0x68, 5))


def begins():
    take = arg(0)
    now.left[take] = now.files[text(take + 0x190)]["steps"]
    uc.mem_write(take + 0xF4, b"\1\0")
    return say(f"begins {text(take + 0x190)}")


def plays():
    take = arg(0)
    say(f"plays {text(take + 0x190)} {s(0):x}")
    if byte(take + 0xF4) and s(0):
        now.left[take] -= 1
        if not now.left[take]:
            over(take)
    return 0


def skips():
    take = arg(0)
    say(f"skips {text(take + 0x190)}")
    if byte(take + 0xF4) and not now.files[text(take + 0x190)]["stays"]:
        over(take)
    return 1


def script():
    name, kinds = guest.text_at(arg(0)).decode(), guest.text_at(arg(1)).decode() if arg(1) else ""
    values = [guest.text_at(arg(2)).decode(), str(arg(3) & 0xFF)] if kinds == "sb" else [str(arg(2) & 0xFF)] if kinds == "b" else []
    say(" ".join(("script", name, *values)))
    if name in now.launches:
        found["a script launches one"] += 1
        what = now.launches.pop(name)
        put(at := uc.reg_read(arm.UC_ARM_REG_SP) - 0x100 & ~7, 2)
        call_inside(0x162A1C, now.manager, string(what), 0, 0)
        assert at
    return 0


def section():
    """A section of the board with a row for each name that it has."""
    values = now.played[arg(0)]
    at, kept = room(0x5C), room(len(values) + 1)
    put(at + 4, room(12 * len(values) + 4), len(values))
    for i, (name, value) in enumerate(values.items()):
        put(word(at + 4) + 12 * i, guest.hash_of(name.encode()), i, ord("b"))
        uc.mem_write(kept + i, bytes([value]))
    put(at + 0x34, STREAM)
    put(at + 0x34 + 0x14, kept, len(values))
    now.sections[at] = values
    return at


def marks():
    now.sections[arg(0)][guest.text_at(word(word(arg(1)))).decode()] = arg(2)
    return 0


def goes():
    uc.mem_write(arg(0) + 0x40, b"\1")
    return 0


in_skip = lambda: byte(now.manager + 0xC44)                                      # noqa: E731
STANDS = {
    0x19E928: lambda: room(arg(0)), 0x30490C: lambda: 0, 0x1A5654: lambda: now.player, 0x1B972C: lambda: 0, 0x1809DC: lambda: say(f"speed {s(0):x} {s(1):x}"), 0x163250: lambda: now.takes.get(text(arg(1)), 0),
    0x19B330: lambda: setattr(now, "about", arg(1)) or 0, 0x1C5B80: lambda: 0, 0x17F934: lambda: 0, 0x1BA3F4: begins, 0x1BAB74: plays, 0x13FFB4: lambda: say(f"ends {text(arg(0) + 0x190)}"), 0x59CAC0: skips,
    0x1B9C24: lambda: say("the player's parts hear that it begins"), 0x592EBC: lambda: say("the player's parts hear that it is over"), 0x1A5664: lambda: say("shots end"), 0x1BB198: lambda: 0, 0x18406C: script,
    0x1C5428: section, 0x6A4F40: marks, 0x26E080: lambda: now.finished, 0x148E4C: lambda: 0, 0x148F54: lambda: 0, 0x37F778: lambda: 0, 0x37FEE8: lambda: 0, 0x523120: lambda: 0,
    0x1511E0: lambda: say(f"sounds end {arg(1)} {arg(2)}"), 0x172CA4: lambda: say(f"music ends {s(0):x}"), 0x1A4D30: lambda: now.menu, 0x1D71EC: goes, 0x116338: lambda: say("settles"),
    0x14369C: lambda: say(f"fades out {s(0):x} {s(1):x} {arg(2)} in a skip {in_skip()}"), 0x15C8F8: lambda: say(f"fades in {s(0):x} {s(1):x} {s(2):x} in a skip {in_skip()}"), 0x251F98: lambda: say("drops the fade in"),
    0x19B850: lambda: 0 if byte(arg(0) + 0x40) else say(f"steps {now.entities.index(arg(0))} {s(0):x}"),
}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self):
        guest.begin()
        self.said, self.files, self.takes, self.left, self.launches, self.sections = [], {}, {}, {}, {}, {}
        self.player, self.finished, self.about = 0, 0, 0
        self.played = {guest.GAME + 0x4A8: {}, guest.GAME + 0x528: {}}
        put(0x7050E4, 1)
        guest.new_name(0x706EB0, b"PlayedCutscenes")
        self.manager, self.menu, self.fade, self.scenario = room(0xC68), room(0x2600), guest.GAME + 0x75C, room(0x560)
        self.entities = [room(0x1D0) for _ in range(4)]
        for at in (0x76F360, 0x76F260, 0x76F340, 0x76F290, 0x76F2C8, 0x76F31C, 0x76F298):
            put(at, room(0x20))
        uc.mem_write(0x76FFB8, b"\1")                     # the sounds' masks are made
        uc.mem_write(0x76FFC0, b"\1")
        put(0x76F220, room(0x40))
        put(0x76F320, self.manager)
        put(0x76F300, room(0x20))
        put(guest.GAME + 0x318, self.scenario)
        put(self.fade, rectangle := room(0x118))
        self.rectangle = rectangle
        uc.mem_write(self.fade + 0x24, b"\0")
        uc.mem_write(guest.GAME + 0x1379, b"\0")
        guest.call(0x11F27C, self.manager)

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new()
        self.said.clear()
        its = self.manager
        if what == "file":
            name, follows, end, last, skippable, about, music, back, factor, steps, stays = given
            take = self.takes[name] = room(0x20C)
            for at in (0x7C, 0x90, 0xA4, 0xCC):
                put(take + at, 0, 0, 0, 0, 0xFFFFFFFF)
            for at, value in (0x190, name), (0x68, follows), (0xB8, end), (0xE0, last):
                put(take + at, *guest.words(string(value), 5))
            uc.mem_write(take + 0x109, bytes([skippable]))
            uc.mem_write(take + 0x208, bytes([about]))
            uc.mem_write(take + 0x1A5, bytes([music, 0, back]))
            put(take + 0x138, factor)
            self.files[name] = {"steps": steps, "stays": stays}
        elif what == "player":
            self.player = room(0x1D0) if given[0] else 0
            if given[0] == 2:
                put(self.player + 0x12C, life := room(0x80))
                put(life + 0x38, given[1])
        elif what == "finished":
            self.finished = given[0]
        elif what == "played":
            self.played[guest.GAME + 0x4A8][given[0]] = given[1]
        elif what == "fade":
            uc.mem_write(self.fade + 0x24, bytes([given[0]]))
            uc.mem_write(self.rectangle + 0xE4, bytes([given[1]]))
        elif what == "flies":
            shot, last = room(0x2B0), self.scenario + 0x544
            put(shot + 8, self.entities[given[0]])
            while word(last):
                last = word(last) + 0x2A4
            put(last, shot)
        elif what == "adds":
            guest.call(0x183958, its, self.entities[given[0]])
        elif what == "script":
            self.launches[given[0]] = given[1]
        elif what == "launch":
            put(guest.STACK_TOP - 64, 2)
            guest.call(0x162A1C, its, string(given[0]), 0, 0)
        elif what == "change":
            guest.call(0x2ECE3C, its, string(given[0]))
        elif what == "ask":
            guest.call(0x2ED658, its)
        elif what == "step":
            uc.reg_write(arm.UC_ARM_REG_S0, given[0])
            guest.call(0x2EDC8C, its)
        plays = word(its)
        asks = word(its + 0xC40)
        asks = 0 if asks >> 31 else asks                 # once the time is over the original keeps what is left of it, below 0
        kept = ["".join(("played", *(f" {name} {values[name]}" for name in sorted(self.files) if name in values))) for values in self.played.values()]
        return [*self.said, f"take '{text(plays + 0x190) if plays else ''}' skips {byte(its + 0xC38)} dark {word(its + 0xC3C):x} asks {asks:x} told {byte(self.menu + 0x2594)} {byte(its + 0x7C)} about {self.about} "
                f"steps too{self.listed(its + 0x38)} soon{self.listed(its + 0x50)} going" + "".join(f" {byte(each + 0x40)}" for each in self.entities), *kept]

    def listed(self, at):
        row, its = word(at), ""
        while row:
            its += f" {self.entities.index(word(word(row) + 8))}"
            row = word(row + 4)
        return its


def requests(rng):
    a = rng.choice
    some = lambda often: int(rng.random() < often)                               # noqa: E731
    yield ("new",)
    skippable, back = some(0.8), some(0.7)
    for i, name in enumerate(NAMES):
        yield ("file", name, a(("", "", *NAMES[i + 1:], *NAMES[i + 1:])), a(("", "Scenario.one", "Scenario.two")), a(("", "Scenario.last")), skippable if some(0.8) else 1 - skippable, some(0.3), some(0.3),
               back if some(0.8) else 1 - back, bits(a((-1.0, -1.0, 0.0, 0.5))), rng.randrange(1, 9), some(0.05))
        if some(0.6):
            yield "played", name, some(0.9)
    yield "finished", some(0.4)
    yield "player", a((0, 1, 2, 2, 2, 2)), bits(99.0)
    yield "fade", some(0.4), some(0.3)
    for which in rng.sample(range(4), rng.randrange(3)):
        yield "flies", which
    if some(0.3):
        yield "script", a(("Scenario.one", "Scenario.two", "Scenario.last")), a(NAMES)
    yield "launch", a((NAMES[0], NAMES[0], NAMES[0], NAMES[1], "cutscenes/nothing"))
    hurries = some(0.5)                                 # the player asks often
    for _ in range(rng.randrange(8, 40)):
        what = a(("step",) * 14 + ("adds", "change", "player", "launch", "fade", "waits", "changes its mind") + ("ask", "ask") * (1 + 3 * hurries))
        if what == "step":
            yield what, bits(a((1 / 30, 1 / 30, 1 / 30, 0.25, 0.7, 0.0)))
        elif what == "adds":
            yield what, rng.randrange(4)
        elif what == "waits":                           # until the text goes again
            yield ("ask",)
            for _ in range(3):
                yield "step", bits(0.7)
        elif what == "changes its mind":                # a take that can't be skipped comes as the picture goes dark
            yield from (("ask",), ("ask",), ("step", bits(1 / 30)), (a(("change", "launch")), a(NAMES)), ("step", bits(0.7)))
        elif what == "fade":
            yield what, some(0.4), some(0.3)
        elif what in ("change", "launch"):
            if some(0.4):
                yield what, a(NAMES)
        elif what == "player":
            yield what, a((0, 2, 2)), a((bits(99.0), bits(99.0), 0, bits(-1.0)))
        else:
            yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each or "-" if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("play"), Original(), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0, []
    for _ in range(3000):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else []
            wanted, got = original.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            for each in wanted[:-3]:
                found[" ".join(each.split()[:2]) if each.startswith(("fades", "script")) else each.split()[0]] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line} after {last}\n  original {wanted}\n  ours     {got}")
    print(dict(sorted(found.items())))
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


NEVER = {at: why for why, those in {
    "what is made once is there": (0x162AA8, 0x162AC0, 0x162B20, 0x162B38, 0x162B50, 0x162B68, 0x182870, 0x182924, 0x18293C, 0x2ECBF8, 0x2ECC10, 0x2ECC2C, 0x2ECC44, 0x2ECC5C, 0x2ECC88, 0x2ECD34, 0x2ECD4C, 0x2ED9AC, 0x2ED9C0,
                                   0x2EDA0C, 0x2EDA24, 0x2EDCF4, 0x2EDD0C),
    "a take has a name, and there is a level": (0x162AFC, 0x182964, 0x1827C0),
    "0x162A1C and 0x2EDC8C see first that there is a take": (0x182780, 0x2ECAF8),
    "left out: a start script that is given here, and the music's end with it": (0x182848, 0x18284C, 0x182860),
    "left out: scripts may let the player skip what wasn't seen, and START while a test of the intro runs": (0x2ED6A0, 0x2ED82C, 0x2ED830, 0x2ED840, 0x2ED850, 0x2ED8A4, 0x2ED8BC),
    "the board has its sections, and a name keeps its kind": (0x2ED6DC, 0x2ED6F0, 0x2ED768),
    "no wait for a button: cutscene_waits has them": (0x2ED99C,),
    "left out: a take's files are there at once": (0x2EDCE4, 0x2EDD24, 0x2EDD80),
}.items() for at in those}

if __name__ == "__main__":
    main()
