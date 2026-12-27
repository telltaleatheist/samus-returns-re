#!/usr/bin/env python3
"""The statue that gives an ability (src/game/world/return_area.h) and the part of a thing that is there only once (persistence_component.h), ours against the original's (0x431080, vtable 0x6DED48;
0x39B4F4, vtable 0x6D6264). The statue: play begins (0x431400), it steps (0x4312AC), is used (0x430FD0), its two materials glow (0x431118, with 0x586048, 0x5E0D98, 0x586214, 0x1E9328), the ride begins
(0x431254), the player uses it (0x431388), and whether it is in use (0x430F48). The other: what is kept says that its entity is off (0x39BD14, 0x39B560), and event 156 writes whether it is there
(0x39B538, 0x39B7E8), with values of each kind, and a count or a number of the wrong one, in the level's section or one of its own, and while nothing may be kept.

Stood in for: who plays, her actions (0x19E888), her part for holds (0x2BDBEC), the usable part, where a material is by its name (0x19E400), the scripts (0x18406C), an entity going off (0x1B9B64) and where
the blackboard has a section (0x1C5428). The statue has a part for its model each time, with a model or without: the original reads through null without the part. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import S0, bits, byte, guest, room, say, uc, word  # noqa: E402

NAMES = {0x708F3C: b"USABLE", 0x708E50: b"systemmechbackin", 0x708E54: b"systemmechbackout", 0x708930: b"MP_FlowAdditiveAlphaClipMtl00_00", 0x708934: b"MP_FlowAdditiveAlphaClipMtl00_01"}
VALUES, OWN_SECTION = (b"a truth", b"a count", b"a number"), b"a section"
USES = guest.RETURN + 0x940
now, found = {}, collections.Counter()


def real(value):
    return base.struct.unpack("<f", base.struct.pack("<I", value))[0]


def finds():
    name = guest.said(guest.arg(1))
    if not name.startswith("MP_Flow"):
        return 0
    guest.put(guest.arg(2), int(name[-1]))
    return 1


def holds():
    hold = guest.arg(1)
    return say(f"holds '{guest.said(hold + 8)}' {word(hold + 0x10):x} {byte(hold + 0x17)} {int(guest.arg(2) == now['thing'])}")


def goes_off():
    uc.mem_write(guest.arg(0) + 0x1C4, bytes([guest.arg(1)]))
    return 0


for at, its in {0x19E888: lambda: int(guest.said(guest.arg(1)) in now["plays"]), 0x1A5654: lambda: now["player"], 0x2BDBEC: holds, 0x19E400: finds, 0x18406C: lambda: say("script " + guest.text_at(guest.arg(0)).decode(), 1),
                0x1B9B64: goes_off, 0x1C5428: lambda: now["sections"][word(guest.arg(1))], 0x1ED424: lambda: guest.SECTION_ID, 0x20A154: lambda: 1, 0x1E9878: lambda: now["usable"], 0x1EB828: lambda: 1,
                USES: lambda: say("the player uses it")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(0x74DEAC, guest.hash_of(b""))
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, scenario := room(0x54C))
        guest.new_name(scenario + 0xC, b"b")
        guest.call(0x431080, 0)
        self.statue = uc.reg_read(guest.R[0])
        guest.call(0x39B4F4, 0)
        self.once = uc.reg_read(guest.R[0])
        self.thing, self.player, self.other, self.usable, self.updater, self.its = (room(size) for size in (0x1C8, 0x1C8, 0x1C8, 0x204, 0x40, 0x40))
        uc.mem_write(self.thing + 0x1C4, b"\1")
        self.handle, self.animation, self.grab = room(0xC), room(0x140), room(0xFC)
        guest.put(self.handle, 0x6E6DEC, 100, self.other)
        guest.put(self.animation + 0x30, room(0x150))
        guest.put(self.usable, table := room(0xD8))
        guest.put(table + 0xD0, USES)
        for part in self.statue, self.once:
            guest.put(part + 8, self.thing)
        guest.put(self.once + 0x30, self.its)
        guest.put(self.thing + 0x160, self.updater)
        self.held = held = room(0x100)
        guest.put(held + 0xF0, drawn := room(0x2C8))
        guest.put(drawn + 0x44, model := room(0x540))
        guest.put(model + 0x34, materials := room(12))
        guest.put(drawn + 0x290, *(drawn + 0xE0 + 0x30 * i for i in range(9)))
        self.drawn, self.model, self.materials = drawn, model, [room(0x100) for _ in range(3)]
        for i, material in enumerate(self.materials):
            guest.put(materials + 4 * i, material)
            guest.put(material, file := room(0x100))
            guest.put(material + 0x24, *(file + 0x58 + 0x10 * which for which in range(3)))
        now.update(player=0, plays=set(), thing=self.thing, usable=self.usable, sections={})
        for its_id in guest.SECTION_ID, guest.hash_of(OWN_SECTION):
            now["sections"][its_id] = section = room(0x5C)
            for at, size in ((4, 0xC), (0x1C, 4)):
                guest.put(section + at, room(12 * size), 0, 12, 10, 0x0F01, guest.ALLOCATOR)
            guest.call(0x1D13D4, section + 0x34)

    def slot(self, part, offset, *arguments):
        guest.call(word(word(part) + offset), part, *arguments)
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        base.out.clear()
        statue, once = self.statue, self.once
        named = lambda text, before=b"": guest.new_name(room(4), before + text.encode() if text != "-" else b"")   # noqa: E731
        if what == "around":
            how, action, seconds = given
            now["player"] = self.player if how & 1 else 0
            guest.put(self.player + 0x184, self.grab if how & 2 else 0)
            guest.put(self.player + 0x15C, self.animation if how & 4 else 0)
            guest.put(statue + 0x94, self.handle if how & 8 else 0)
            guest.put(self.updater + 0x30, self.held if how & 0x10 else 0)
            now["plays"] = {name for bit, name in ((0x20, "systemmechbackin"), (0x40, "systemmechbackout")) if how & bit}
            guest.put(statue + 0x74, word(named(action)))
            guest.put(statue + 0x30, seconds)
        elif what == "color":
            guest.put(at := self.model + 0x11C + 0x30 * given[0] + 0x10 * given[1], *given[2:])   # the model's own, not its file's
            guest.put(self.materials[given[0]] + 0x24 + 4 * given[1], at)
        elif what == "begin":
            self.slot(statue, 0x30)
        elif what == "step":
            uc.reg_write(S0, given[0])
            self.slot(statue, 0x54)
        elif what == "fade":
            uc.reg_write(S0, given[0])
            guest.call(0x1E9328, self.drawn)
        elif what == "use":
            self.slot(statue, 0x80, named(given[0]))
        elif what == "uses":
            self.slot(statue, 0x9C)
        elif what == "ride":
            self.slot(statue, 0x8C)
        elif what == "in_use":
            say(f"in use {self.slot(statue, 0x90, 1)}")
        elif what == "once":
            guest.put(self.its + 0x30, *(word(named(each, b"a ")) for each in given))
        elif what == "value":
            self.keep(*given)
        elif what == "there":
            uc.mem_write(self.thing + 0x1C4, bytes([given[0]]))
            uc.mem_write(self.thing + 0x120, bytes([given[1]]))
            guest.put(self.thing + 0x60, given[2])
            uc.mem_write(guest.GAME + 0x524, bytes([given[3]]))
        elif what == "play":
            self.slot(once, 0x30)
        elif what == "reset":
            self.slot(once, 0x4C, guest.GAME + 0x4A8)
        elif what == "event":
            self.slot(once, 0x74, given[0], 0)
        count = word(self.drawn + 0x2B4)
        changes = [guest.words(word(self.drawn + 0x290 + 4 * i) + 0x20, 4) for i in range(count)]
        colors = [word(word(material + 0x24 + 4 * which) + 4 * i) for material in self.materials for which in range(2) for i in range(4)]
        return base.out + [f"on {byte(self.thing + 0x1C4)} colors" + "".join(f" {each:x}" for each in colors) + " changes" + "".join(f" {m}.{w}:{left:x}/{all_:x}" for left, all_, m, w in changes)
                           + " kept" + "".join(" " + self.kept(section, name) for section in now["sections"].values() for name in VALUES)]

    def entry(self, section, name):
        at, count = guest.words(section + 4, 2)
        return next((at + 0xC * i for i in range(count) if word(at + 0xC * i) == guest.hash_of(name)), 0)

    def keep(self, own, which, kind, value):
        """As 0x1C5428's callers do, but by hand; nothing while the board is locked."""
        if byte(guest.GAME + 0x524):
            return
        section = now["sections"][guest.hash_of(OWN_SECTION) if own else guest.SECTION_ID]
        place, size = word(section + 0x4C), 1 if kind == 0 else 4
        entry = self.entry(section, VALUES[which])
        if entry:                                    # it stays of the kind that it was
            place = word(entry + 4)
            if kind == 2 and byte(entry + 8) == ord("f") and abs(real(value) - real(int(self.kept(section, VALUES[which])[1:], 16))) <= 2 ** -23:
                return                               # as good as the same: 0x0022ACE4
        else:
            guest.put(word(section + 4) + 0xC * word(section + 8), guest.hash_of(VALUES[which]), place, ord("bif"[kind]))
            guest.put(section + 8, word(section + 8) + 1)
        guest.put(at := room(4), int(value != 0) if kind == 0 else value)
        guest.call(0x1D1240, section + 0x34, place, 0)
        guest.call(0x1D1378, section + 0x34, at, size, 1)

    def kept(self, section, name):
        entry = self.entry(section, name)
        if not entry:
            return "-"
        kind = chr(byte(entry + 8))
        guest.put(value := room(4), 0)
        guest.call(0x1D1240, section + 0x34, word(entry + 4), 0)
        guest.call(0x1D1230, section + 0x34, value, 1 if kind == "b" else 4)
        return f"{kind}{word(value):x}"


def of_the_statue(rng):
    a = rng.choice
    around = lambda: ("around", sum(bit for bit in (1, 2, 4, 8, 0x10) if rng.random() < 0.9) | (0x20 if rng.random() < 0.2 else 0) | (0x40 if rng.random() < 0.2 else 0), a(("start", "start", "-")), bits(a((1, 0.5, 0))))   # noqa: E731
    yield around()
    for material in range(3):
        for which in range(2):
            yield ("color", material, which, *(bits(rng.randrange(256) / 255) for _ in range(4)))
    yield ("begin",)
    for _ in range(25):
        what = a(("around", "step", "step", "step", "fade", "fade", "fade", "use", "use", "uses", "ride", "in_use", "color", "begin"))
        if what == "around":
            yield around()
        elif what == "step":
            yield what, bits(1 / 30)
        elif what == "fade":
            yield what, bits(a((1 / 30, 0.1, 0.25, 0.3, 0.75, 1, 2.5)))
        elif what == "use":
            yield what, a(("-", "other"))
        elif what == "color":
            yield (what, 0, 0, bits(0.5), bits(0.25), bits(1), bits(a((1, 254 / 255, 0))))
        elif what != "begin" or rng.random() < 0.3:
            yield (what,)


def of_what_is_once(rng):
    a = rng.choice
    own = a((0, 1))
    each = lambda name: a((name, "-", "-"))   # noqa: E731
    yield "once", each("truth"), each("count"), each("number"), "section" if own else "-"
    for _ in range(12):
        what = a(("value", "value", "there", "there", "play", "reset", "event", "event"))
        if what == "value":
            which = rng.randrange(3)
            kind = 0 if which == 0 else which if rng.random() < 0.8 else rng.choice((1, 2))   # a wider one in the place of a truth value would run into the next
            yield what, own if rng.random() < 0.8 else 1 - own, which, kind, a(((0, 1), (0, 1, 2, 0xFFFFFFFF), (0, bits(1), bits(1), bits(-1), bits(1 + 1e-7), bits(0.5), 0x7FC00000))[kind])
        elif what == "there":
            yield what, a((1, 1, 0)), a((0, 0, 1)), a((0, 1)), a((0, 0, 0, 1))
        elif what == "event":
            yield what, a((156, 156, 155))
        else:
            yield (what,)


def main():
    rng = random.Random("statues")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for turn in range(450):
        theirs, asked = Original(), []
        wanted, got = theirs.do("nothing"), send("new")
        for line in (of_what_is_once if turn % 3 else of_the_statue)(rng):
            if wanted != got:
                break
            asked.append(line)
            before = wanted
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each.split(" ")[0] + " " + each.split(" ")[1] for each in wanted[:-1])
            if line[0] in ("step", "uses", "use", "begin") and before[-1] != wanted[-1]:
                found[line[0] + " shows"] += 1
            if line[0] in ("play", "reset") and before[-1][:4] != wanted[-1][:4]:
                found["goes off"] += 1
            if line[0] == "event" and before[-1] != wanted[-1]:
                found["is kept"] += 1
        if wanted != got:
            raise SystemExit(f"request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in ("step shows", "uses shows", "use shows", "begin shows", "holds ''", "holds 'start'", "script b.OnReturnAreaUse", "in use", "the player", "goes off", "is kept"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
