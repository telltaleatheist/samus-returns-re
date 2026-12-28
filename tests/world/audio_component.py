#!/usr/bin/env python3
"""An entity's audio part (src/game/world/audio_component.h) against the original's: drawn sounds are asked for at the entity, at a joint and where they stay,
they end in each way there is, the entity and the ear move, and steps are taken. After each call the answer, all that the part keeps and all that the
player of sounds does are compared.

The original runs whole: 0x2D12FC, 0x593220 with 0x2D184C, 0x2D208C, 0x20EEC4, 0x2D21E0, 0x181B78, 0x2D0EE4, 0x2D2150 and what they call, on the player of
tests/audio/sound_player.py. Stood in for: what that names, where a joint is (0x1BD000), the names of the model's joints (0x5BC3F0, 0x5BC3D0), who the player is
(0x1A5654), the screen that is dark on the way to another area (0x19DBB0) and the player's end (0x5A4244). Run by the test ledger (docs/testing.md)."""
import os
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from audio import sound_player as player  # noqa: E402
from audio.sound_player import CLOCK, FILES, GAME, SCRATCH, allocate, bits, call, get, name_at, put, stand_in, text  # noqa: E402

LOOPS, FOLLOWS = 1, 2
OUT, AT = SCRATCH + 0x300, SCRATCH + 0x340
ENTITY, KIND, MODEL, ROOM = allocate(0x200), allocate(0x120), allocate(0x40), allocate(8)
JOINTS = ("DC_Root", "head", "tail")
now = {"player": 0, "dark": 0, "ends": 0, "joints": {}}

put("I", 0x76F314, allocate(0x800))
for at, name in ((0x708230, ""), (0x708150, "DC_Root"), (0x708D64, " "), (0x707D10, "[empty]")):
    put("I", at, get("I", name_at(name)))
put("I", ENTITY + 0x5C, KIND), put("I", ENTITY + 0x160, MODEL)
PART = allocate(0x80)
stand_in(0x19E928, lambda *_: PART)
stand_in(0x249ED8, lambda at, *_: at)
assert call(0x2D0E40, 0) == PART
put("I", PART + 8, ENTITY), put("B", PART + 0x18, 1), put("I", ENTITY + 0x1AC, PART)


def joint(_model, name, out, *_):
    at = now["joints"].get(text(get("I", get("I", name))))
    if at:
        put("3I", out, *at)
    return int(at is not None)


stand_in(0x1BD000, joint)
stand_in(0x5BC3F0, lambda *_: len(now["joints"]))
stand_in(0x5BC3D0, lambda _model, which, *_: name_at(list(now["joints"])[which]))
stand_in(0x1A5654, lambda *_: ENTITY if now["player"] else 0)
stand_in(0x19DBB0, lambda *_: now["dark"])
stand_in(0x5A4244, lambda *_: now["ends"])


def given_back():
    where, number = get("II", OUT)
    if where:
        player.handles[number] = where - 8
    return number if where else 0


def original(words):
    what, given = words[0], words[1:]
    number = lambda i: int(given[i], 16)  # noqa: E731
    if what == "entity":
        on, waits, group, enabled, most, now["player"], now["dark"], now["ends"] = (int(each, 16) for each in given)
        put("B", ENTITY + 0x1C4, on), put("B", ENTITY + 0x120, waits), put("I", ENTITY + 0x60, ROOM if group else 0), put("B", PART + 0x18, enabled), put("I", KIND + 0x110, most)
    elif what == "at":
        for i in range(3):
            put("I", ENTITY + 0x70 + 0x10 * i, number(i))
    elif what == "joints":
        now["joints"] = {given[i]: tuple(int(each, 16) for each in given[i + 1:i + 4]) for i in range(0, len(given), 4)}
    elif what == "now":
        put("I", CLOCK + 0x24, number(0))
    elif what == "play":
        name, limit = name_at(given[1]), name_at(given[3])
        at = name_at({"-": "", "_": " "}.get(given[2], given[2]))
        floats = [number(i) for i in range(4, 10)]
        loops, action, its_own, follows, far_off = (number(i) for i in range(10, 15))
        if follows:
            call(0x2D12FC, OUT, PART, number(0), name, at, limit, loops, action, its_own, far_off, floats=floats)
        else:
            call(0x593220, OUT, ENTITY, number(0), name, at, limit, loops, action, 0, its_own, far_off, floats=floats[:5])
        return given_back()
    elif what == "part":
        call(0x2D208C, PART, floats=(number(0),))
    elif what == "ends":
        call(0x20EEC4, PART, name_at(given[0]), floats=(number(1), number(2)))
    elif what == "later":
        handle = player.handle_of(number(0))
        put("II", OUT, handle + 8 if handle else 0, number(0) if handle else 0)
        call(0x2D21E0, PART, OUT, floats=(number(1), number(2)))
    elif what == "those":
        call(0x181B78, PART, number(0), number(1), 1, 1)
    elif what == "all":
        call(0x2D0EE4, PART, 1)
    elif what == "heard":
        call(0x2D2150, OUT, ENTITY, name_at(given[0]))
        return given_back()
    else:
        return player.original(words)
    return 0


def show():
    out = []
    for i in range(get("I", PART + 0x38)):
        at = get("I", PART + 0x30) + 0x4C * i
        where, which = get("II", at + 0x14)
        if where:
            player.handles[which] = where - 8
        flags = get("I", at + 0x48)
        name = lambda at: text(get("I", get("I", at)))  # noqa: E731
        numbers = get("3I", at + 8) + get("2I", at + 0x1C) + get("2I", at + 0x28) + get("2I", at + 0x34)
        out.append(f"has {name(get('I', PART + 0x34) + 4 * i)} {name(at) if flags & FOLLOWS else ''} {name(at + 4)} {which if where and get('I', where + 4) == which and get('I', where) else 0:x}"
                   + "".join(f" {each:x}" for each in numbers) + f" {get('B', at + 0x44)} {flags:x}")
    return out


class Draw(player.Draw):
    def place(self):
        return " ".join(self.real(-2500, 0, 2500) if self.rng.random() < 0.15 else self.real(-300, 0, 300) for _ in range(3))

    def asked(self):
        rng = self.rng
        follows = rng.random() < 0.7
        near = rng.choice((300, 600, 0, 500, 2))
        far = near + rng.choice((400, 1200, 1200, 0, -1))
        file = "[empty]" if rng.random() < 0.01 else rng.choice(FILES[:6]) if rng.random() < 0.95 else rng.choice(FILES)
        numbers = f"{self.real(0.3, 1) if rng.random() < 0.95 else '0'} {bits(near):x} {bits(far):x} {self.real(0.5, 1, 1.3)} {self.real(0, 0, 0.1)} {self.real(0, 0, 0.1, 0.3) if follows else '0'}"
        return (f"{rng.choice((0, 0, 0, 4)):x} {file} {rng.choice(('-', '_', *JOINTS, 'none'))} {rng.choice(('DEFAULT', 'DEFAULT', 'DEFAULT', 'TWO', 'NEVER'))} {numbers} "
                f"{int(rng.random() < 0.5)} {int(rng.random() < 0.4)} {int(rng.random() < 0.4)} {int(follows)} {int(rng.random() < 0.8)}")

    def call(self):
        if self.next:
            return self.next.pop()
        rng, kind = self.rng, self.rng.random()
        if kind < 0.2:
            return "play " + self.asked()
        if kind < 0.62:
            delta = 1 / 30
            self.now += delta
            self.next = [f"step {bits(delta):x}", f"part {bits(delta):x}", f"mix {rng.choice((1, 4, 7, 7)):x}"]
            return f"now {bits(self.now):x}"
        if kind < 0.72:
            return f"at {self.place()}"
        if kind < 0.77:
            return "joints " + " ".join(f"{name} {self.place() if rng.random() < 0.8 else '0 0 0'}" for name in rng.sample(JOINTS, rng.randrange(4)))
        if kind < 0.8:
            return f"ends {rng.choice(FILES[:6])} {self.real(-1, 0, 0.1, 0.1, 0.3)} {self.real(-1, -1, 0, 0.4)}"
        if kind < 0.84:
            return f"later {self.which()} {self.real(-1, 0, 0.1, 0.3)} {self.real(0, 0.1, 0.4)}"
        if kind < 0.86:
            return f"those {rng.randrange(2)} {rng.randrange(2)}"
        if kind < 0.865:
            return "all"
        if kind < 0.89:
            return f"heard {rng.choice(FILES[:6])}"
        if kind < 0.93:
            return f"{rng.choice(('volume', 'pitch'))} {self.which()} {self.real(0.3, 1, 1.4)}"
        if kind < 0.97:
            return f"ear {self.place()} {self.place()} {bits(0):x} {bits(1):x} {bits(0):x}"
        plain = f"entity 1 {rng.randrange(2)} 1 1 {rng.choice((-1, -1, 1, 3)) & 0xFFFFFFFF:x} {rng.randrange(2)} 0 0"
        if rng.random() < 0.4:
            self.next = [plain, "play " + self.asked(), "play " + self.asked()]
            return f"entity {rng.randrange(2)} {rng.randrange(2)} {rng.randrange(2)} {rng.randrange(2)} ffffffff {rng.randrange(2)} {rng.randrange(2)} {rng.randrange(2)}"
        return plain


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def tell(line):
        ours.stdin.write(line + "\n")
        ours.stdin.flush()
        out = []
        while (said := ours.stdout.readline()) != ".\n":
            if not said:
                sys.exit(f"our program ended at: {line}")
            out.append(said.rstrip("\n"))
        return out

    draw = Draw(2920)
    limits = b"CLSN" + struct.pack("<III", 0xB0001, 18, len(player.LIMITS)) + b"".join(name.encode() + b"\0" + struct.pack("<I", most) for name, most in player.LIMITS)
    player.begin_player(limits)
    tell("limits " + limits.hex())
    lines = [f"file sounds/drawn/{name}.bcwav {player.drawn(draw.rng, i % 3).hex()}" for i, name in enumerate(("one", "two", "three", "four", "five", "six", "seven"))]
    lines += ["load " + name for name in FILES] + ["entity 1 0 0 1 ffffffff 0 0 0"]
    seen = {"begun": 0, "refused": 0, "again": 0, "kept": 0}
    before = set()
    for count in range(10000):
        line = lines[count] if count < len(lines) else draw.call()
        said = tell(line)
        if line.startswith("mix"):
            player.played(said.pop(0))
        theirs = [f"answer {original(line.split()):x}"] + show() + player.show()
        if theirs != said:
            wrong = next(((a, b) for a, b in zip(theirs, said) if a != b), ("", ""))
            sys.exit(f"call {count}, {line[:200]}: the original\n  {wrong[0]}\nours\n  {wrong[1]}")
        answer = int(said[0].split()[1], 16)
        has = [each.split() for each in said if each.startswith("has ")]
        heard = {each[-12] for each in has} - {"0"}
        if line.startswith("play"):
            seen["begun" if answer else "refused"] += 1
        if line.startswith("part"):
            seen["again"] += len(heard - before)
        draw.begun += [int(each, 16) for each in sorted(heard - before)]
        before = heard
        seen["kept"] = max(seen["kept"], len(has))
    ours.stdin.close()
    if ours.wait():
        sys.exit("our program didn't end well")
    print(f"10000 calls: {seen['begun']} begun, {seen['refused']} refused, {seen['again']} begun again in a step, {seen['kept']} kept at once at the most")
    if seen["begun"] < 200 or seen["refused"] < 50 or seen["again"] < 30:
        sys.exit("too little happened")


main()
