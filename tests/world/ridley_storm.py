#!/usr/bin/env python3
"""The storm over the surface, ours (src/game/world/ridley_storm.h) against the original's: what a script tells it (0x39E280, 0x39F1E4, 0x39E378, 0x39E5B0, 0x39E598), its steps (0x39EAB8: how strong the lightning
is, when it thunders and with which file, how strong its lights are, or how bright the level without any), and that it is turned on and off (0x39F430, 0x39DF48).

Stood in for: the colors of the scenery (0x591788: drawn), the lights (0x156AE4, 0x1B7A8C), the level's look (0x164658, 0x1A9718: drawn), what the drawer is told (0x13FAC8, 0x13FF60), the
finding of an entity (0x1C5E0C: drawn) and the sounds themselves (0x1B1CA8, 0x1B237C).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests" / "script"))
import script_calls as host  # noqa: E402
from script_calls import call, put, text_at, text_in, uc, word  # noqa: E402

STORM, SCENE, SOUNDS, DRAWER, SURROUNDINGS, DEPTH = 0x6D65CC, 0x76F360, 0x76F340, 0x76F348, 0x76F28C, 0x8B88
MODELS, MATERIALS, LIGHTS, THUNDERS = ("clouds", "far"), ("bolt1", "bolt2", "bolt3"), ("ray01", "ray02", "ray03"), ("Thunder0", "Thunder1", "Thunder2")
FILES = "a.wav", "b.wav", "c.wav", "d.wav"
colors, there, look, found = {}, {}, {}, collections.Counter()
heard = []                                           # what is asked of the sounds, which is compared after all else
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]                     # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                                   # noqa: E731
name_at = lambda at: text_at(word(word(at)))                                              # noqa: E731
floats = lambda *which: "".join(f" {uc.reg_read(host.S0 + i):x}" for i in which)          # noqa: E731
words = lambda at, count: "".join(f" {word(at + 4 * i):x}" for i in range(count))         # noqa: E731


def noted(line, to=None):
    (host.out if to is None else to).append(line + "\n")
    found[line.split()[0]] += 1
    return 0


def color():
    strength = colors.get((name_at(host.arg(1)), name_at(host.arg(2)), host.arg(3)))
    if strength is None:
        found["no color"] += 1
        return 0
    put(host.arg(4), bits(0.5), bits(0.5), bits(0.5), strength)
    return 1


def begins():
    name, at = text_at(word(word(host.arg(3)))), host.arg(4)
    put(host.arg(0), 0, 0)
    if name:
        near, far = (struct.unpack("<f", struct.pack("<I", uc.reg_read(host.S0 + i)))[0] for i in (1, 2))
        everywhere = near > far                      # then 0x1B1CA8 goes on with 0x16C948, which is given neither the place nor the two distances
        noted(f"begins {name}" + (f" 0 0 0{floats(0)} 0 0{floats(3, 4)}" if everywhere else f"{words(at, 3)}{floats(0, 1, 2, 3, 4)}") + f" {host.arg(5) & 0xFF}", heard)
        found["everywhere" if everywhere else "at its place"] += 1
        its = host.allocate(12)
        put(its, its, 1, text_in(host.allocate(16), name.encode()))
        put(host.arg(0), its, 1)
    return 0


def tells_depth():
    noted("depth" + words(host.arg(1), 4))
    uc.mem_write(word(DRAWER) + DEPTH, bytes(uc.mem_read(host.arg(1), 16)))
    return 0


call(0x652880)                                       # the class, and what the lightning brightens the level to
call(0x13CACC, 0x791C40)
for at, does in {0x591788: color, 0x156AE4: lambda: noted(f"light {host.arg(1):x}{floats(0)}"), 0x1B7A8C: lambda: noted(f"turns {host.arg(1):x} {host.arg(2) & 0xFF}"),
                 0x164658: lambda: noted(f"look {name_at(host.arg(1))} {host.arg(2) & 0xFF} {host.arg(3) & 0xFF}"), 0x1A9718: lambda: look["at"] if look["there"] else 0,
                 0x13FAC8: tells_depth, 0x13FF60: lambda: noted("sky" + words(host.arg(1), 3)), 0x1C5E0C: lambda: there.get(name_at(host.arg(1)), 0), 0x1B1CA8: begins,
                 0x1B237C: lambda: noted(f"ends {text_at(word(host.arg(1) + 8))}", heard) if host.arg(1) else 0}.items():
    host.CALLED[at] = does
    uc.hook_add(host.UC_HOOK_CODE, host.at_call, begin=at, end=at)
for at in (0x7049EC, 0x7049F8):
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, b""))
host.START = host.keep()


def room(size):
    uc.mem_write(at := host.allocate(size), bytes(size))
    return at


class Original:
    def __init__(self):
        self.part = call(0x39E4F0) or 0
        if word(self.part) != STORM:
            raise SystemExit(f"0x39E4F0 makes something with the table {word(self.part):x}")
        for at in (SCENE, SOUNDS, SURROUNDINGS, word(0x3DFC34)):   # the last: a text without letters, for a place without a file
            put(at, room(0x400))
        put(DRAWER, room(0x9400))
        look.update(at=room(0x17C), there=1)
        call(0x1B2D94, word(SURROUNDINGS) + 4, text_in(host.SCRATCH, b"storm"))

    def told(self, address, data):
        stream = room(0x40)
        call(0x1D13D4, stream)
        uc.mem_write(given := room(len(data) + 4), data)
        call(0x1D1378, stream, given, len(data), 1)
        call(0x1D1240, stream, 0, 0)
        call(address, self.part, stream)

    def do(self, what, *given):
        host.out.clear()
        part = self.part
        if what == "constant":
            model, material, which, thunder = given
            self.told(0x39E280, f"{model}\0{material}\0".encode() + which.to_bytes(4, "little") + thunder.strip("-").encode() + b"\0")
        elif what in ("light", "unlight"):
            self.told(0x39F1E4 if what == "light" else 0x39E378, given[0].encode() + b"\0")
        elif what == "thunders":
            self.told(0x39E5B0, bytes(given))
        elif what == "reset":
            call(0x39E598, part)
        elif what in ("on", "off"):
            call(0x39F430 if what == "on" else 0x39DF48, part)
        elif what == "above":
            put(part + 0x68, given[0])
        elif what == "color":
            colors[given[:3]] = given[4] if given[3] else None
        elif what == "looks":
            look["there"], *numbers, alpha = given
            put(look["at"] + 0x64, *numbers[:3]), put(look["at"] + 0x11C, *numbers[3:])
            put(word(DRAWER) + DEPTH + 12, alpha)
        elif what == "gone":
            if its := there.pop(given[0], 0):
                if handle := word(its + 0x124):
                    put(handle + 8, 0)
        elif what == "sound":
            name, has, *numbers = given
            its = there[name] = room(0x200)
            for at, number in zip((0x70, 0x80, 0x90), numbers):
                put(its + at, number)
            if has:
                put(its + 0x178, sounds := room(0xC8))
                put(sounds + 8, its)
                put(sounds + 0x80, *numbers[3:5])
                put(sounds + 0x8C, *numbers[5:7])
                for i, count in enumerate(numbers[7:]):
                    if count:
                        call(0x16E660, sounds + 0x30 + 0x14 * i, text_in(host.SCRATCH, FILES[i].encode()))
        elif what == "seed":
            call(0x101001, given[0])
        elif what == "step":
            call(0x39EAB8, part, floats=(given[0],))
        host.out.extend(heard), heard.clear()
        for i in range(word(part + 0x34)):
            its = word(part + 0x30) + 0x34 * i
            handle = word(its + 0x24)
            host.out.append(f"lightning {name_at(its)} {name_at(its + 4)} {word(its + 8)} '{text_at(word(its + 0x10))}' {int(handle != 0 and word(handle + 8) != 0)} {word(its + 0x30):x}\n")
        lights = "".join(" " + name_at(word(part + 0x48) + 4 * i) for i in range(word(part + 0x4C)))
        host.out.append(f"storm{lights} {byte(part + 0x60)} {word(part + 0x64):x} {word(part + 0x68):x}\n")
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    some = lambda: bits(a((0, 1, 0.95, 0.96, 1.2, -0.1, u(0, 1), u(0.9, 1))))               # noqa: E731
    yield ("on",)                                    # its constructor leaves the strength as the memory was
    yield "seed", 1
    for _ in range(220):
        yield ("reset",)
        yield "above", bits(a((0.95, 0.95, 0.5, 0)))
        yield "thunders", 1
        for name in THUNDERS:
            yield "gone", name
            if rng.random() < 0.85:
                yield ("sound", name, int(rng.random() < 0.9), *(bits(u(-9000, 9000)) for _ in range(3)), bits(u(0, 3000)), bits(u(0, 9000)), bits(u(0, 1)), bits(u(0.5, 1.5)),
                       *(rng.randrange(2) for _ in FILES))
        for _ in range(rng.randrange(4)):
            yield "constant", a(MODELS), a(MATERIALS), a((0, 0, 0, 1, 2)), a((*THUNDERS, *THUNDERS, "-", "Nowhere"))
        for _ in range(rng.randrange(30)):
            kind = rng.random()
            if kind < 0.1:
                yield a(("light", "unlight")), a(LIGHTS)
            elif kind < 0.14:
                yield "thunders", rng.randrange(2)
            elif kind < 0.18:
                yield (a(("on", "off", "off")),)
            elif kind < 0.22:
                yield "gone", a(THUNDERS)
            elif kind < 0.3:
                yield ("looks", int(rng.random() < 0.9), *(bits(u(0, 1)) for _ in range(7)))
            for _ in range(rng.randrange(3)):
                yield "color", a(MODELS), a(MATERIALS), a((0, 0, 1, 2)), int(rng.random() < 0.9), some()
            yield "step", bits(a((1 / 30, 1 / 30, 0.3, 0.5, 1.5, 0)))


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("ridley_storm")):
        line = " ".join([what, *(each if isinstance(each, str) else f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-5:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("begins", "ends", "light", "turns", "look", "depth", "sky", "no color", "everywhere", "at its place") if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {found}")
    print(", ".join(f"{n} {what}" for what, n in (*asked.items(), *found.items())))


if __name__ == "__main__":
    main()
