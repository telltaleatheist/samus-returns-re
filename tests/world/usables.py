#!/usr/bin/env python3
"""The part of a thing that the player uses, ours (src/game/world/usable_component.h) against the original's (0x2FB60C, vtable 0x6CFC44): its settings are drawn, it is given its states (0x2F941C) and
is found, prepared, used, asked, left and stopped (0x2FB17C, 0x2F95F4, 0x2FB350, 0x2F9BF0, 0x2F9F7C, 0x2F9F94, 0x2FAA6C, 0x2FB0EC, 0x2FAF00, 0x2FAFB0, 0x2FB560), turned on and off (0x2FB090), told what
is kept of the game (0x2FAB98), made anew (0x2F9E20) and stepped (0x2FB07C, 0x6A65F8, 0x6A6504, 0x6A676C, with the states' own functions), while the player is there or not, can do some of the actions,
and actions play or are over. Compared after each: which actions are started for whom, which scripts are called, what each function answers, all that the part keeps, where the player is and what is kept.

Stood in for: the actions (0x1E1FF8, 0x203F64, 0x19E888), scripts (0x20F0F0, 0x18406C), the smart object it belongs to, and the
blackboard's section (0x1C5428). That the gun's charge ends (0x2A7CE4), the camera's file stops (0x1344BC) and what the lower screen is told (0x480BD8) isn't compared. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import NAN, S0, bits, byte, guest, room, say, uc, word  # noqa: E402

NAMES = {0x708D48: b"SMARTOBJECT", 0x708F3C: b"USABLE", 0x708F48: b"useend", 0x708414: b"Grabber Track", 0x708230: b""}
KINDS = {"usable": (0x2FB60C, 0x210)}
TEXTS, ACTIONS = (0x30, 0x44, 0x58), tuple(range(0x6C, 0x98, 4))
KNOWN = ("", "a", "b", "c", "d", "e", "leftuseinit", "rightuseinit", "waiting", "useend", "relax")
FOUND = guest.RETURN + 0x940
CALLS = {"accepted": 0xDC, "declined": 0xE0, "refused": 0xE4, "told": 0xE8, "find": 0x94, "may": 0x8C, "can": 0x90}
now, found = {}, collections.Counter()


def who():
    return {now["animation"]: "player", now["its_animation"]: "thing"}[guest.arg(0)]


def starts():
    assert uc.reg_read(S0) == 0xBF800000 and word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) == 0 and guest.arg(3) == 0
    return say(f"play {who()} '{guest.said(guest.arg(1))}' {guest.arg(2)}", now["may"])


def plays():
    assert guest.arg(2) == 1
    return int(guest.said(guest.arg(1)) in now["plays"][{now["tree"]: 0, now["its_tree"]: 1}[guest.arg(0)]])


def calls_script():
    assert guest.arg(0) == now["script"]
    return say(f"script {guest.text_at(guest.arg(1)).decode()} {guest.text_at(guest.arg(3)).decode()}", 1)


for at, its in {0x1E1FF8: starts, 0x203F64: lambda: int(guest.said(guest.arg(1)) in now["can"]), 0x19E888: plays, 0x20F0F0: calls_script,
                0x18406C: lambda: say(f"script {guest.text_at(guest.arg(0)).decode()} {guest.text_at(guest.arg(2)).decode()}", 1), 0x2A7CE4: lambda: 0,
                0x1802CC: lambda: now["camera"], 0x1344BC: lambda: 0, 0x1C5428: lambda: now["section"], 0x480BD8: lambda: 0, 0x1A5654: lambda: now["there"],
                0x1E9878: lambda: now["smart"] if guest.said(guest.arg(1)) == "SMARTOBJECT" else 0, 0x1EB828: lambda: 1, FOUND: lambda: say("the thing is told")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def string(at, text):
    kept = room(len(text) + 1)
    uc.mem_write(kept, text.encode() + b"\0")
    guest.put(at, kept if text else 0, len(text), 0, 0, guest.hash_of(text.encode()))


def one_matrix(at):
    for i in range(4):
        guest.put(at + 0x14 * i, 0x3F800000)


class Original:
    def __init__(self, kind, settings):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        create, size = KINDS[kind]
        self.part, self.thing, self.player, its = room(size), room(0x1C8), room(0x1C8), room(0xD0)
        guest.call(create, self.part)
        self.movement, self.aim, self.aims, self.animation, gun, smart, own = room(0x60), room(0x40), room(0xC), room(0x140), room(8), room(8), room(0x100)
        now.update(animation=self.animation, tree=room(0x150), its_animation=room(0x140), its_tree=room(0x150), script=room(8), smart=smart, camera=room(8), section=room(0x5C), can=set(), plays=(set(), set()), may=1,
                   there=0)
        for entity, animation, tree in ((self.player, self.animation, now["tree"]), (self.thing, now["its_animation"], now["its_tree"])):
            guest.put(entity + 0x15C, animation)
            guest.put(animation + 8, entity)
            guest.put(animation + 0x30, tree)
            guest.new_name(animation + 0x34, b"relax")
            for each in (entity + 0x64, animation + 0x48):
                one_matrix(each)
                guest.put(each + 0x58, 7)
        guest.put(self.player + 0x148, self.movement)
        guest.put(self.movement + 8, self.player)
        guest.put(self.player + 0x1A4, gun)
        guest.put(own + 0xAC, FOUND)
        guest.put(smart, own)
        self.its, self.handle, self.players = its, room(0xC), room(0xC)
        guest.put(self.handle, 0x6E6DEC, 100, self.thing)
        guest.put(self.players, 0x6E6DEC, 100, self.player)
        guest.put(self.player + 0x124, self.players)
        guest.put(self.aim + 0x38, self.aims)
        name, texts, actions, seconds = settings
        guest.new_name(self.thing + 0x3C, name.encode())
        for at, text in zip((*TEXTS, 0xA0, 0xB4), texts):
            string(its + at, text)
        for at, action in zip(ACTIONS, actions):
            guest.new_name(its + at, action.encode())
        guest.put(its + 0x9C, seconds)
        self.slot(0x14, its, 0)
        guest.put(self.part + 8, self.thing)
        section = now["section"]
        for at, size in ((4, 0xC), (0x1C, 4)):
            guest.put(section + at, room(8 * size), 0, 8, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, section + 0x34)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def around(self, there, script, belongs, may, can, plays, its_plays, free, angle, look, turn, x, z):
        now.update(there=self.player if there & 1 else 0, may=may, can={each for i, each in enumerate(KNOWN) if can >> i & 1},
                   plays=tuple({each for i, each in enumerate(KNOWN) if bits_ >> i & 1} for bits_ in (plays, its_plays)))
        guest.put(guest.GAME + 0xF0, self.players if there & 2 else 0)
        guest.put(self.thing + 0x140, now["script"] if script else 0)
        guest.put(self.part + 0xB4, self.handle if belongs else 0)
        guest.put(self.player + 0x1A8, self.aim if free else 0)
        guest.put(self.aims + 8, free)
        guest.put(self.player + 0xA8, angle)
        guest.put(self.movement + 0x48, look, 0, 0)
        guest.put(self.animation + 0x48, turn)
        guest.put(self.thing + 0x70, x)
        guest.put(self.thing + 0x80, bits(7))
        guest.put(self.thing + 0x90, z)

    def do(self, what, *given):
        base.out.clear()
        answers = None
        if what == "around":
            self.around(*given)
        elif what == "begin":
            self.slot(0x2C)
        elif what == "renew":
            self.slot(0x34)
        elif what == "reset":
            self.keep(given[0])
            self.slot(0x4C, guest.GAME + 0x4A8)
        elif what == "step":
            base.real(given[0])
            self.slot(0x54)
        elif what == "prepare":
            guest.put(self.player + 0x70, given[0])
            guest.put(self.player + 0x80, bits(3))
            guest.put(self.player + 0x90, given[1])
            self.slot(0x80, self.player)
        elif what == "use":
            answers = self.slot(0x84, self.player if given[0] else 0)
        elif what == "leave":
            string(text := room(0x14), given[1])
            answers = self.slot(0x88, self.player if given[0] else 0, text)
        elif what == "activate":
            stream = room(0x24)
            guest.call(0x1D13D4, stream)
            if given[0] < 2:
                uc.mem_write(value := room(4), bytes([given[0]]))
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, stream, value, 1, 1)
            guest.call(0x2FB090, self.part, stream)
        elif what in CALLS:
            answers = self.slot(CALLS[what])
        lines = list(base.out)
        if what in ("use", "leave", "may", "can"):
            lines.append(f"answer {answers}")
        part = self.part
        lines.append(f"state {word(word(part + 0xD0) + 8) if word(part + 0xD0) else 8} moves {byte(part + 0x9C)} {word(part + 0xA0):x} {word(part + 0xA4):x} " + " ".join(f"{word(part + at):x}" for at in (0xA8, 0xAC, 0xB0))
                     + f" player {int(word(part + 0xB8) != 0)} timed {byte(part + 0xBC)} {word(part + 0xC0):x} found {byte(part + 0xC4)} active {byte(part + 0xC5)}" + self.more())
        lines.append("at " + " ".join(f"{word(self.player + at):x}" for at in (0x70, 0x80, 0x90)) + f" kept {self.kept()}")
        assert word(part + 0xFC) == 8
        return lines

    def more(self):
        return ""

    def keep(self, value):
        section = now["section"]
        guest.put(section + 8, 0)
        guest.call(0x1D13D4, section + 0x34)
        if value < 2:
            uc.mem_write(at := room(4), bytes([value]))
            guest.put(word(section + 4), guest.hash_of(b""), word(section + 0x4C), ord("b"))
            guest.put(section + 8, 1)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, section + 0x34, at, 1, 1)

    def kept(self):
        at, count = guest.words(now["section"] + 4, 2)
        if not count:
            return "-"
        assert count == 1 and word(at) == guest.hash_of(b"") and word(at + 8) & 0xFF == ord("b")
        guest.call(0x1D1240, now["section"] + 0x34, word(at + 4), 0)
        guest.call(0x1D1230, now["section"] + 0x34, value := room(4), 1)
        return byte(value)


SECONDS = (bits(1 / 30), bits(1 / 30), bits(0.25), bits(0.5), bits(1), bits(3), 0, NAN)


def settings(rng):
    text = lambda: rng.choice(("", "", "x", "yes"))                                                         # noqa: E731
    actions = [rng.choice((each, each, *KNOWN[:6])) for each in ("leftuseinit", "rightuseinit", "a", "", "b", "c", "d", "", "e", "", "waiting")]
    return rng.choice(("LE_SamusShip", "door")), [text() for _ in range(5)], actions, rng.choice((0, 0, bits(0.5), bits(2), bits(0.001), bits(0.0011), bits(-0.0005), bits(-1), NAN))


def an_around(rng):
    a = rng.choice
    some = lambda: a((0, 0, 0, 0x7FF, rng.randrange(0x800)))                                                 # noqa: E731
    return ("around", a((3, 3, 3, 3, 1, 2, 0)), a((1, 1, 0)), a((1, 0)), a((1, 1, 1, 0)), a((0x7FF, 0x7FF, rng.randrange(0x800))), some(), some(), a((0, 0, 1, 2, 2)),
            a((bits(1.5), bits(-1.5), 0, 0x80000000, NAN)), a((bits(1), bits(-1), 0, NAN)), a((bits(1), bits(-1), bits(0.5))), a((bits(100), bits(-20.3))), a((0, bits(2.5))))


def requests(rng):
    a = rng.choice
    yield an_around(rng)
    yield ("begin",)
    for _ in range(rng.randrange(12, 30)):
        what = a(("around", "around", "step", "step", "step", "step", "step", "step", "prepare", "use", "use", "leave", "accepted", "declined", "refused", "told", "find", "reset", "activate", "renew", "may", "can"))
        if what == "around":
            yield an_around(rng)
        elif what == "step":
            yield what, a(SECONDS)
        elif what == "prepare":
            yield what, a((bits(90), bits(-33.3))), a((0, bits(1.1)))
            for _ in range(rng.randrange(4)):
                yield "step", a(SECONDS)
        elif what == "use":
            yield what, int(rng.random() < 0.9)
        elif what == "leave":
            yield what, int(rng.random() < 0.9), a(("", "s020"))
        elif what in ("reset", "activate"):
            yield what, a((0, 1, 2))
            if a((0, 1)):
                yield ("find",)
        else:
            yield (what,)


def main(kind="usable", also=()):
    rng = random.Random("usables " + kind)
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1500):
        drawn = settings(rng)
        theirs, asked = Original(kind, drawn), []
        name, texts, actions, seconds = drawn
        wanted, got = theirs.do("nothing"), send("new", kind, name, *(f"'{each}" for each in (*texts, *actions)), seconds)
        for line in requests(rng):
            if wanted != got:
                break
            asked.append(line)
            before = wanted
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            state = wanted[-2].split()[1]
            if before[-2].split()[1] != state:
                found[f"state {state}"] += 1
            found.update(" ".join(each.split()[:2]) for each in wanted[:-2])
        if wanted != got:
            raise SystemExit(f"{drawn}, request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in (*(f"state {i}" for i in range(1, 8)), "script ShowDialogCanNotUse", "script ShowDialogChoice", "script ShowDialogUseSuccess", "script Scenario.OnLevelChangeUse", "the thing", "play player",
                 "play thing", "answer 1", "answer 0", *also):
        if found[each] < 20 and not (kind == "usable" and each == "script ShowDialogCanNotUse"):
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main(*sys.argv[1:2])
