#!/usr/bin/env python3
"""What the Scan Pulse shows, ours (src/game/world/scanning_pulse.cpp) against the original's: which blocks it finds (0x5B959C) by how near they are (0x1D8564), their pictures as it begins to show them (0x38E15C), as a group of blocks is turned
on or off meanwhile (0x1AACA0, 0x1C8984) and as the level turns her off (0x38E5A4, 0x3A80B0), the effects that a script names (0x38F824), and how those go along with her and with the ball (0x38DDE0, 0x38E0DC, 0x38ECC4).
Requests come in any order over blocks, hidden items and sub-areas that are drawn, with places at the very edge of how far it shows, and at times NaN. After each all 40 pictures are compared, and each instruction of these functions with a
condition has to go either way often enough (branches.py).

Stood in for: the effects themselves (0x6A3ED0, 0x1B6054), that one goes along with a joint (0x24AB4C, 0x2648FC: `fx_component` has it), the arguments out of their stream (0x1D1054), the sub-area's setup (0x181EB4), the lists of groups by name (0x19DF54, 0x1C8ED8, 0x1D85EC) and
the action's tag (0x1ED38C). The rest of the ability is in `abilities`. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import sounds_noted  # noqa: E402
from branches import Branches  # noqa: E402
from unicorn import UcError as guest_error  # noqa: E402
from life import bits, byte, guest, room, uc, word  # noqa: E402

CODE = {0x1AACA0: 1340, 0x38E15C: 1096, 0x38F824: 448, 0x38ECC4: 376, 0x38E5A4: 276, 0x1D8564: 136, 0x38DDE0: 116, 0x38E0DC: 112, 0x5B959C: 452, 0x1C8984: 256, 0x3A80B0: 88, 0x5AB440: 68, 0x19DBEC: 72}
REAL = {*CODE, 0x1D9E7C, 0x1D8540, 0x1D83A0, 0x1C6960, 0x1C6904, 0x1C68C4, 0x19DBB0, 0x19DBC0, 0x2DB66C, 0x41686C, 0x19921C, 0x1B87C8, 0x1D503C, 0x103578, 0x103580, 0x1FAA48, 0x1D0DD4}
NAMES = {0x708150: "DC_Root", 0x707F5C: "C01_Master_SKN", 0x708D98: "Spin Jump", 0x708168: "Default", 0x70E9FC: "scanningpulse", 0x70EA00: "detected", 0x708170: "DEFAULT", 0x70E9E8: "generic/scanpulse_ok.wav"}
TUNABLES, PICTURE, BLOCK = 0x77B1B8, 0xE4, 0x50
NONE = 0xFFFF
now, effects, out, found = {}, [], [], collections.Counter()
s = lambda i: uc.reg_read(base.S0 + i)                                           # noqa: E731
sp = lambda i: word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)                # noqa: E731
f32 = lambda value: base.struct.unpack("<f", base.struct.pack("<f", value))[0]   # noqa: E731


def number_of(at):
    return next((i for i, each in enumerate(effects) if each["at"] == at), -1)


def takes():
    if guest.arg(2) or guest.arg(3):
        raise SystemExit("an effect of another kind")
    out.append(f"takes {guest.said(guest.arg(1))}")
    if not now["has effects"]:
        return 0
    effects.append({"at": (at := room(0x1D8)), "goes": None})
    uc.mem_write(at + 0x10F, b"\1")
    return at


def goes():
    effect = effects[number_of(guest.arg(1))]
    if guest.arg(2) or guest.arg(3) != 8 or s(3) | s(4) | s(5) or guest.said(sp(0)):
        raise SystemExit("it goes along in another way")
    effect["goes"] = int(guest.arg(0) == word(now["whom"][1] + 0x194)), guest.text_at(sp(1)).decode(), s(0), s(1), s(2)
    return 1


def goes_no_longer():
    effects[number_of(guest.arg(1))]["goes"] = None
    return 1


def reads():
    if guest.text_at(guest.arg(1)) != b"fssf":
        raise SystemExit("other arguments")
    guest.put(guest.arg(2), now["given"][0]), guest.put(sp(1), now["given"][1])
    uc.mem_write(guest.arg(3), now["given"][2].encode() + b"\0"), uc.mem_write(sp(0), now["given"][3].encode() + b"\0")
    return 1


def sets(offset):
    def one():
        uc.mem_write(guest.arg(0) + offset, bytes([guest.arg(1)]))
        return 0
    return one


STANDS = {0x1C8ED8: lambda: now["pictures"] if guest.arg(1) == 7 else 0, 0x1D85EC: lambda: now["strip"], 0x19DF54: lambda: now["named"].get(guest.said(guest.arg(1)), 0), 0x181EB4: lambda: now["setup"] if guest.said(guest.arg(1)) == "Default" else 0,
          0x6A3ED0: takes, 0x1B6054: sets(0xE5), 0x1553E8: sets(0xD1), 0x2648FC: goes, 0x24AB4C: goes_no_longer, 0x1D1054: reads, 0x1ED38C: lambda: now["spins"][guest.arg(0) == now["trees"][1]]}
for each in REAL & set(guest.HOOKS):
    uc.hook_del(guest.HOOKS.pop(each)), guest.CALLED.pop(each, None)
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
sounds_noted.listen()


class Original:
    def new(self, hers, balls, strip, has_effects, has_ball):
        guest.begin(), effects.clear(), now.clear(), sounds_noted.asked.clear()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        guest.new_name(0x7049F8, b"")
        guest.put(0x7049F8, word(0x7049EC) + 4)
        guest.put(0x70E9DC, 1), guest.put(0x70E9E4, 1)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(0x76F218, room(0x200)), guest.put(0x76F2A4, room(0x94)), guest.put(0x76F340, room(0x100))
        now.update({"has effects": 1, "whom": [room(0x1C8), room(0x1C8)], "trees": [room(8), room(8)], "spins": [0, 0], "named": {}, "setup": 0, "groups": []})
        for i, (whom, has) in enumerate(zip(now["whom"], (hers, balls))):
            guest.put(whom + 0x194, room(0x108) if has else 0)
            guest.put(whom + 0x150, gun := room(0x20))
            guest.put(whom + 0x15C, its := room(0x40))
            guest.put(gun + 8, whom), guest.put(its + 0x30, now["trees"][i])
            guest.put(holds := room(12), 0, 1, whom)
            guest.put(guest.GAME + 0xF0 + 4 * i, holds if has_ball or not i else 0)
        guest.put(0x76F320, scenes := room(0xC70)), guest.put(scenes, room(0x100))
        guest.put(guest.GAME + 0x75C, rectangle := room(0x120))
        guest.put(part := room(0xD4) + 8, now["whom"][0])
        self.pulse = pulse = room(0x260)
        guest.put(pulse + 0x44, part - 8)
        guest.put(pulse + 0x10, room(0x10))
        guest.put(pulse + 0x3C, 7)
        for where in (0x158, 0x234, 0x248):
            guest.put(pulse + where, word(0x7049EC) + 4)
        guest.put(pulse + 0x140, *[bits(1)] * 3)
        guest.put(pulse + 0x16C, bits(f32(1.3)))
        guest.put(pulse + 0x174, 7)
        now["scenes"], now["rectangle"] = scenes, rectangle
        out.clear()
        guest.put(pulse + 0x13C, self.made_effect())
        now["has effects"] = has_effects
        now["strip"] = room(0x20) if strip else 0
        if strip:
            guest.put(now["strip"], guest.name(b"detected"), 16)
        now["held"], now["pictures"] = room(0x120), room(0x28)
        guest.put(now["pictures"], 7, 40, room(40 * PICTURE), now["held"])
        for i in range(40):
            at = word(now["pictures"] + 8) + i * PICTURE
            guest.put(at + 0x10, NONE), guest.put(at + 0x98, *[bits(1)] * 8)
        guest.call(0x101001, 526)

    def made_effect(self):
        effects.append({"at": (at := room(0x1D8)), "goes": None})
        return at

    def group(self, name, blocks):
        its = room(0xA8)
        guest.put(its + 0x38, len(blocks), all_of := room(BLOCK * len(blocks) + 4))
        for i, (state, kind, x, y) in enumerate(blocks):
            at = all_of + BLOCK * i
            guest.put(at, i, kind << 5 | 1)
            guest.put(at + 0x2C, bits(x), bits(y))
            uc.mem_write(at + 0x38, bytes([state]))
        now["groups"].append(its)
        if name:
            if name not in now["named"]:
                guest.put(listed := room(8), room(40))
                now["named"][name] = listed
            listed = now["named"][name]
            guest.put(word(listed) + 4 * word(listed + 4), its)
            guest.put(listed + 4, word(listed + 4) + 1)

    def block(self, at):
        return 0 if at == NONE else word(now["groups"][at // 100] + 0x3C) + BLOCK * (at % 100)

    def do(self, what, *given):
        pulse, out[:], answer = self.pulse, [], -1
        if what == "group":
            self.group(given[0], given[1])
        elif what == "state":
            uc.mem_write(self.block(given[0]) + 0x38, bytes([given[1]]))
        elif what == "items":
            guest.put(guest.GAME + 0x318, level := room(0x400) if given[0] else 0)
            last = level + 0x2A8
            for at in given[1]:
                guest.put(item := room(0xDC), 0), guest.put(item + 0xC0, self.block(at))
                guest.put(link := room(8), item)
                if level:
                    guest.put(last, link)
                last = link + 4
        elif what == "area":
            there, entered, has_setup, of_setup, of_area, on = given
            guest.put(0x76F240, areas := room(0x1C8))      # without them the original makes some, which are in none
            named = lambda text: guest.name(text.encode()) if text else word(0x7049EC) + 4       # noqa: E731
            guest.put(area := room(0x40), named("area"))
            guest.put(area + 0x20, named(of_area))
            guest.put(state := room(0x2C), area, named(""))
            guest.put(state + 0x10, named(on))
            guest.put(areas + 0x138, state if there and entered else 0)
            now["setup"] = setup = room(0x80) if has_setup else 0
            if setup:
                guest.put(setup + 0x28, named(of_setup))
        elif what == "around":
            far, her, shows, place, (waits, fading, is_out, scene, heard, has_pictures), spins, state, *colors = given
            guest.put(TUNABLES + 0x40, bits(far))
            guest.put(pulse + 0x22C, *map(bits, her)), guest.put(pulse + 0x178, bits(shows))
            for i in range(3):
                guest.put(now["whom"][0] + 0x70 + 16 * i, bits(place[i]))
            uc.mem_write(guest.GAME + 0x75C + 5, bytes([waits])), uc.mem_write(now["rectangle"] + 0xE4, bytes([fading])), uc.mem_write(guest.GAME + 0x75C + 0x24, bytes([is_out]))
            guest.put(now["scenes"] + 4, room(4))
            uc.mem_write(word(now["scenes"]) + 0xF4, bytes([scene]))
            if not heard:
                guest.put(pulse + 0x224, 0, 0)
            guest.put(pulse + 0x174, 7 if has_pictures else 0xFFFFFFFF)
            now["spins"] = spins
            guest.put(pulse + 0x3C, 7), guest.put(word(pulse + 0x10) + 8, state)
            for where, color in zip((0x44, 0x54, 0x64), colors):
                guest.put(TUNABLES + where, *map(bits, color))
        elif what == "has":
            guest.put(pulse + 0x17C, len(given[0]), *map(self.block, given[0]), *[0] * (40 - len(given[0])))
            uc.mem_write(pulse + 0x220, b"\0")
        elif what == "turned":
            guest.call(0x1AACA0, pulse, now["groups"][given[0]], given[1])
        elif what == "show":
            guest.call(0x38E15C, pulse)
        elif what == "left":
            guest.call(0x38E5A4, pulse)
        elif what == "near":
            guest.put(at := room(BLOCK) + 0x2C, bits(given[0]), bits(given[1]))
            guest.call(0x1D8564, pulse, at - 0x2C)
            answer = uc.reg_read(guest.R[0])
        elif what == "arguments":
            guest.put(call := room(0x34), 0)
            if given[0]:
                now["given"] = bits(given[1]), bits(given[2]), given[3], given[4]
                guest.put(call + 0x20, 20)
            guest.call(0x38F824, pulse, call)
            answer = uc.reg_read(guest.R[0])
        elif what == "on":
            if given[0] < len(effects):
                uc.mem_write(effects[given[0]]["at"] + 0xE5, bytes([given[1]]))
        elif what == "plays":
            guest.call(0x38DDE0, pulse)
        elif what == "stops":
            guest.call(0x38E0DC, pulse, now["whom"][given[0]])
        elif what == "lay":
            guest.call(0x38ECC4, pulse, effects[given[0]]["at"] if given[0] < len(effects) else 0, now["whom"][given[1]])
        return self.said(answer)

    def said(self, answer):
        pulse, pictures = self.pulse, now["pictures"]
        places = {0: -1} | {word(each + 0x3C) + BLOCK * i: 100 * group + i for group, each in enumerate(now["groups"]) for i in range(word(each + 0x38))}
        shown = [places[each] for each in guest.words(pulse + 0x180, word(pulse + 0x17C))] if word(pulse + 0x17C) else []
        sound = word(pulse + 0x224)
        lines = [f"shows {word(pulse + 0x178):x} lasts {word(pulse + 0x16C):x} size {word(pulse + 0x140):x} sound {int(sound != 0 and word(sound) != 0)} answer {answer}", "blocks" + "".join(f" {each}" for each in shown),
                 f"pictures {byte(pictures + 0x14)} {byte(now['held'] + 0x10 + 0xD1)}"]
        kept = bytes(uc.mem_read(word(pictures + 8), 40 * PICTURE))
        for i in range(40):
            at = i * PICTURE
            w = lambda where, count: base.struct.unpack_from(f"<{count}I", kept, at + where)      # noqa: E731
            lines.append(f"{kept[at + 0x14]}{kept[at + 0x7C]}{kept[at + 0xE0]} {int(w(0x2C, 1)[0] != 0)} {w(0x30, 1)[0]:x}" + "".join(f" {each:x}" for each in (*w(0x18, 3), *w(0xBC, 1), *w(0xA8, 4), *w(0xD0, 4), *w(0xC0, 4))))
        lines += [f"effect {byte(each['at'] + 0xE5)} {byte(each['at'] + 0x10F)}" for each in effects]
        gone = [(i, each["goes"]) for i, each in enumerate(effects) if each["goes"]]
        lines += [f"goes {i} with {which} {joint} {x:x} {y:x} {z:x}" for ball in (0, 1) for i, (which, joint, x, y, z) in gone if which == ball]
        lines += out + sounds_noted.said()
        guest.call(0x103581)
        lines.append(f"next {uc.reg_read(guest.R[0]):x}")
        return lines


def hexed(value):
    return f"{bits(value):x}" if isinstance(value, float) else value or "-" if isinstance(value, str) else f"{value & 0xFFFFFFFF:x}"


def flat(given):
    return [each for one in given for each in ([len(one), *flat(one)] if isinstance(one, list) else flat(one) if isinstance(one, tuple) else [one])]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    rng, original, ways, requests, last = random.Random(526), Original(), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0, []
    some = lambda chance: int(rng.random() < chance)                             # noqa: E731

    def ask(what, *given):
        nonlocal requests
        requests += 1
        line = " ".join([what, *map(hexed, flat(given))])
        last.append(line)
        print(line, file=ours.stdin, flush=True)
        try:
            wanted = original.new(*given) or original.said(-1) if what == "new" else original.do(what, *given)
        except guest_error as error:
            raise SystemExit(f"the original ends at {uc.reg_read(guest.arm.UC_ARM_REG_PC):#x} from {uc.reg_read(guest.arm.UC_ARM_REG_LR):#x}: {error}, after " + "\n  ".join(last[-12:]))
        got = []
        while (said := ours.stdout.readline()) != ".\n":
            if not said:
                raise SystemExit("ours ends after " + "\n  ".join(last[-12:]))
            got.append(said.rstrip("\n"))
        places = [i for i, each in enumerate(got) if each.startswith("goes ")]      # in the order that they began, which tells nothing
        for i, each in zip(places, sorted((got[i] for i in places), key=lambda its: (its.split()[3], its))):
            got[i] = each
        if wanted != got:
            different = [(i, w, g) for i, (w, g) in enumerate(zip(wanted + ["-"] * len(got), got + ["-"] * len(wanted))) if w != g][:8]
            raise SystemExit(f"request {requests} differs, the original's first:\n" + "\n".join(f"  {i}: {w}\n     {g}" for i, w, g in different) + "\nafter " + "\n  ".join(last[-12:]))
        found[what] += 1
        found["full"] += wanted[1].count(" ") == 40

    for _ in range(ROUNDS):
        last.clear()
        ask("new", some(0.9), some(0.9), some(0.9), some(0.9), some(0.9))
        her = f32(rng.uniform(-3000, 3000)), f32(rng.uniform(-3000, 3000))
        far = rng.choice((1500.0, 500.0, 200.0))

        def place(of):
            """About her, at the very edge at times."""
            edge = rng.choice((far, -far - 100))
            return f32(rng.choice((of + rng.uniform(-far, far), of + rng.uniform(-far, far), of + rng.uniform(-2 * far, 2 * far), of + edge, of + edge + 50, of + edge + rng.choice((-1, 1)), of - 50, math.nan if some(0.1) else of)))

        sizes = []
        for name in ("SG_here", "SG_here", "SG_there", "SG_many", ""):
            count = rng.choice((0, 1, 3, 8)) if name != "SG_many" else rng.choice((38, 40, 40))
            sizes.append(count)
            many = name == "SG_many"
            ask("group", name, [(0 if many else rng.choice((0, 0, 0, 1, 2)), 2 if many else rng.choice((2, 3, 7, 8)), f32(her[0] + i) if many else place(her[0]), f32(her[1] - i) if many else place(her[1])) for i in range(count)])
        any_block = lambda: rng.choice([100 * group + i for group, count in enumerate(sizes) for i in range(count)])     # noqa: E731

        def area():
            ask("area", some(0.95), some(0.95), some(0.9), rng.choice(("SG_here", "SG_there", "SG_many", "", "SG_none")), rng.choice(("SG_here", "SG_there", "")), rng.choice(("", "", "SG_here", "SG_there")))

        def items():
            ask("items", some(0.9), [NONE if some(0.2) else any_block() for _ in range(rng.choice((0, 0, 1, 3)))])

        def around():
            shows = rng.choice((6.0, 3.0, f32(0.3), f32(0.301), f32(0.299), 0.1, 0.0, -1.0, math.nan if some(0.3) else 1.0))
            color = lambda: tuple(f32(rng.choice((0.0, 1.0, rng.random()))) for _ in range(4))    # noqa: E731
            ask("around", far, her if some(0.9) else (math.nan, her[1]), f32(shows), (her[0], her[1], f32(rng.uniform(-50, 50))), (some(0.1), some(0.1), some(0.1), some(0.1), some(0.5), some(0.9)), (some(0.5), some(0.5)),
                rng.choice((4, 5, 5, 6)), color(), color(), color())

        area(), items(), around()
        if some(0.6):
            ask("arguments", 1, 1.0, 0.0, "another", "hers")
        for _ in range(rng.randrange(15, 30)):
            way = rng.random()
            if way < 0.15:
                ask("show")
            elif way < 0.4:
                ask("turned", rng.randrange(5), rng.choice((1, 1, 0)))
            elif way < 0.45:
                ask("left")
            elif way < 0.5:
                ask("near", place(her[0]), place(her[1]))
            elif way < 0.55:
                ask("has", [NONE if some(0.2) else any_block() for _ in range(rng.choice((0, 2, 5, 36, 39, 40, 40)))])
            elif way < 0.6:
                ask("state", any_block(), rng.randrange(3))
            elif way < 0.66:
                ask("arguments", some(0.9), 1.5, 0.5, rng.choice(("a_wave", "another", "")), "hers")
            elif way < 0.71:
                ask("on", rng.choice((0, 1, 2, 2)), some(0.7))
            elif way < 0.74:
                ask("plays")
            elif way < 0.78:
                ask("stops", rng.randrange(2))
            elif way < 0.83:
                ask("lay", rng.randrange(4), rng.randrange(2))
            elif way < 0.88:
                area()
            elif way < 0.92:
                items()
            else:
                around()
    ours.stdin.close()
    print(dict(sorted(found.items())))
    print(f"{requests} requests, {ways.check(LEAST, NEVER)} conditions either way")


ROUNDS, LEAST = 600, 20
POOL, LONGER = "the pool, the sub-areas or the shared effects are made when first needed, and are there", "an index past the list makes it longer, and none asked for is"
THERE, HEARD = "never null", "a handle's other ways to be over: all end as no sound"
STATE, STRIP = "another state is asked for only within a step: abilities has it", "its only strip has 16 pictures, and those of a pool are some"
NEVER = {**{(first, last): why for why, all_of in {
    POOL: ((0x1AACD8, 0x1AACF0), (0x1AAF10, 0x1AAF2C), (0x38E358, 0x38E374), (0x38E4BC, 0x38E4D8), (0x38E5FC, 0x38E618), (0x38E66C, 0x38E688), (0x38F8F4, 0x38F90C), (0x38F960, 0x38F97C), (0x38ECF0, 0x38ED0C), (0x5B95B0, 0x5B95C8)),
    LONGER: ((0x1AADC0, 0x1AADE4), (0x1AAF9C, 0x1AB004), (0x1AB0E0, 0x1AB12C), (0x1AB148, 0x1AB194), (0x38E3E8, 0x38E434), (0x1C89AC, 0x1C89F8)),
    HEARD: ((0x38E260, 0x38E274), (0x38E2F8, 0x38E338)),
    "a cutscene that waits: ours has one mark for that and for one that plays": ((0x38E1E4, 0x38E1E8), (0x38E1FC, 0x38E208)),
    "a store at an address that is never null": ((0x1AB058, 0x1AB05C), (0x5B969C, 0x5B96A0), (0x5B9730, 0x5B9734), (0x1C8A4C, 0x1C8A50)),
    THERE: ((0x1AAD68, 0x1AAD6C), (0x38E398, 0x38E39C), (0x1D8568, 0x1D856C), (0x5B962C, 0x5B9630), (0x5B9658, 0x5B965C), (0x5B96F4, 0x5B96FC), (0x3A80C0, 0x3A80C4), (0x19DBFC, 0x19DC00), (0x19DC10, 0x19DC14)),
    STATE: ((0x38DDF0, 0x38DDF4), (0x38DE08, 0x38DE10), (0x38E0F0, 0x38E0F4), (0x38E108, 0x38E110)),
    STRIP: ((0x1AAF5C, 0x1AAF60), (0x38E4FC, 0x38E500), (0x3A80DC, 0x3A80E0), (0x38E3B8, 0x38E3BC), (0x38E1C8, 0x38E1CC)),
    "the name of its sound is made once": ((0x38E280, 0x38E284),)}.items() for first, last in all_of}}
if __name__ == "__main__":
    main()
