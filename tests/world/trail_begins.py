#!/usr/bin/env python3
"""A trail that a creature leaves behind it, from its beginning until it is put away, ours (src/game/world/trail_attack.h, trail_collision.h) against the original's: how the attack begins and whose steps it then
hears of (0x275540), that the trail begins at the action's moment (0x27527C), how it is made (0x274CB4, and a tsumuri's, 0x3BC4F8): the actor, where, whose group it belongs to, what its collision is told, its
effect and where that comes out; its line, its collider and its sound with what the actor's script says of it (0x2E09AC); how it goes along (0x275114), how the attack ends (0x2752C8, 0x2750DC), and what is left once
the trail is put away (0x2E0924, 0x3FBF7C, 0x3BC46C). That it grows and gets shorter is in `tsumuri_trail`.

Stood in for: how an actor is made (0x1C8540) and a collider (0x35E4B4, 0x35F6B4, 0x35EB6C), the shape of that (0x1E5338, 0x1E5358, 0x1ED028), who hears of a creature's steps (0x2B90FC, 0x2BA5B8), its effects
(0x26A488, 0x1C5C40, 0x17FF4C), the place of a joint (0x19E630), the script's function (0x21AC94), actions, and what every part does before (0x35F2C8).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from arachnus import S0, bits, byte, guest, out, real, room, row, say, stand_in, uc, word  # noqa: E402
import sounds_noted  # noqa: E402
from branches import Branches  # noqa: E402

BEGINS, EVENT, MAKE, ITS_MAKE, LINE, EXTEND, ENDS, AWAY = 0x275540, 0x27527C, 0x274CB4, 0x3BC4F8, 0x2E09AC, 0x275114, 0x2752C8, 0x2E0924
LENGTHS = {BEGINS: 436, EVENT: 72, MAKE: 1000, ITS_MAKE: 320, LINE: 1624, EXTEND: 352, ENDS: 112, AWAY: 132}
COUNTS = "a handle's count, and that it is made when there is none"
NEVER = {0x2755B8: COUNTS, (0x2755D8, 0x2756B4): COUNTS, 0x2756D8: COUNTS, 0x274D28: "the list of actors is there", 0x274D3C: "the same", (0x274DB8, 0x274E80): COUNTS, 0x274E94: "its handle is there by then",
         0x274E98: "the same", 0x274EA8: "the same", 0x274EAC: "the same", 0x274F4C: "the same", 0x274F50: "the same", (0x3BC56C, 0x3BC634): COUNTS, 0x2E0A68: "the shape is the one that it asked for",
         0x2E0A9C: "a node of a list", 0x2E0AE4: "there is room", (0x2E0AFC, 0x2E0B08): "the list was emptied just before", 0x2E0B4C: "a sound that is none", 0x2E0B50: "the same", 0x2E0B54: "the same",
         (0x2E0E9C, 0x2E0EDC): "a sound begins each time", (0x2E0F1C, 0x2E0FD8): "how a list of names gives its room back", 0x275320: COUNTS, 0x2E0954: "a trail has a line from its beginning", 0x2E0960: "a node of a list"}
PLAIN, TSUMURIS = 0x6CC74C, 0x6D8B78
TRAIL, ITS_TRAIL, AI, SOME, LAST = (guest.RETURN + at for at in (0x9A0, 0x9B0, 0x9C0, 0x9D0, 0x9E0))
SOUND = ("fRelativeGain", "fRadiusMinAtt", "fRadiusMaxAtt", "fPitch", "fFadeInTime", "fFadeOutTime")
state = {}


def made():
    name = guest.text_at(word(guest.arg(1))).decode()
    if byte(guest.arg(3)) != 0x6E:
        raise SystemExit(f"a trail is made otherwise: {byte(guest.arg(3)):x}")
    if guest.said(guest.arg(2)) != "slime":
        return 0
    state["made"] = state["trail"]
    return say(f"made '{name}' waits 1 at", state["trail"])


def put_at():
    out[-1] += " " + row(guest.words(guest.arg(1), 3))
    return 0


def tells(on):
    def its():
        if guest.arg(0):
            (state["told"].add if on else state["told"].discard)(guest.arg(0))
        return 0
    return its


def collider():
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    shape, layers, along = guest.words(sp, 3)
    state["colliders"].append((f"collider '{guest.said(guest.arg(1))}' '{guest.said(guest.arg(2))}' {layers:x}", guest.said(shape), along & 1, its := room(0x90)))
    guest.put(its + 0x74, held := room(0x20))
    guest.put(held, table := room(0x10))
    guest.put(table + 8, LAST)
    return its


def joint():
    if state["joint"] != 3 or guest.said(guest.arg(1)) != "DC_FX":
        return 0
    guest.put(guest.arg(2), *state["matrix"])
    return 1


def shown(what):
    def its():
        if guest.said(guest.arg(1)) != state["effect name"]:
            return 0
        on, more = guest.arg(2) & 0xFF, guest.arg(3) & 0xFF
        if what == "enable":
            state["on"], state["again"] = on, state["again"] + more
        else:
            state["on"], state["born"] = on or state["on"], on
        return 0
    return its


def properties():
    """What the script's function answers: names with their kinds, and the values beside them."""
    if state["script"] != 2:
        return 0
    if guest.text_at(guest.arg(3)) != b"GetSoundProperties" and not guest.text_at(guest.arg(2)).endswith(b".GetSoundProperties"):
        raise SystemExit("another of its functions is asked")
    at, values = guest.arg(1), state["values"]
    rows = [(guest.hash_of(name.encode()), i, ord("f")) for i, name in enumerate(SOUND) if state["has"] >> i & 1]
    text = room(0x20)
    uc.mem_write(text + 7, b"another.wav\0")
    rows += [(guest.hash_of(b"sSoundId"), 7, ord("s" if state["has"] & 64 else "f"))] * bool(state["has"] & 192)
    guest.put(first := room(12 * len(rows) + 4), *(each for its in rows for each in its))
    guest.put(at, first, len(rows))
    guest.put(at + 0x44, text)
    state["numbers"] = values
    return 0


def number():
    guest.put(guest.arg(1), state["numbers"][state["seek"]])
    return 4


def seeks():
    state["seek"] = guest.arg(1)
    return 0


class Original:
    def __init__(self):
        guest.begin()
        for at, text in {0x708218: b"electrify", 0x708230: b"", 0x708C98: b"POLYCOLLECTION2D", 0x708140: b"DC_FX", 0x708F88: b"walk", 0x708354: b"FullBody", 0x708170: b"DEFAULT"}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x6e")
        guest.put(0x76F260, room(0x70))
        self.entity, self.attack, self.its, self.model, self.animation, self.life, self.point, self.ai, self.fx, self.script = (
            room(each) for each in (0x1C8, 0x64, 0xA0, 0x40, 0x40, 0x40, 0x1C8, 0x930, 0x40, 0x70))
        self.moves = [room(0x10) for _ in range(2)]
        for thing in (*self.moves, self.ai):
            self.held(thing + 4, thing)
        guest.new_name(self.its + 0x88, b"acid")
        guest.new_name(self.script + 0x5C, b"TrailScript")
        uc.mem_write(text := room(0x10), b"TrailScript\0")
        guest.put(self.script + 0x5C, text, 11)
        guest.put(self.entity + 0xBC, 7)
        guest.put(self.entity + 0x12C, self.life)
        self.model_held = room(0x100)
        self.effect = room(0x10)
        guest.put(self.effect, table := room(0x60))
        for at, its in ((8, TRAIL), (0xC, ITS_TRAIL), (0x44, SOME)):
            guest.put(table + at, its)
        state.update(told=set(), trail=0, made=0, group=room(0x90), colliders=[], on=0, again=0, born=0, unseen=1, place=[0] * 3, angles=[0] * 3, script=0, joint=0, seek=0)
        is_a = lambda: int(bool(guest.arg(0)) and (guest.arg(0), guest.arg(1)) in state["is"])                        # noqa: E731
        for at, its in {
            0x2B90FC: tells(True), 0x2BA5B8: tells(False), 0x1C8540: made, 0x2C1148: lambda: 0, 0x217048: lambda: state["group"] if state["has group"] else 0,
            0x386B64: lambda: state.update(belongs=int(guest.arg(1) == state["trail"])) or 0, 0x1D73E0: put_at, 0x11F1A4: lambda: TRAIL, 0x125DF8: lambda: ITS_TRAIL, 0x121188: lambda: AI, 0x1EB828: is_a,
            0x35F6B4: self.removes, 0x35EB6C: self.removes_it, 0x35E4B4: collider, 0x1E5338: lambda: 0, 0x1E5358: lambda: 0, 0x1ED028: lambda: 0, 0x26A488: lambda: self.effect if guest.said(guest.arg(1)) == state["effect name"] else 0,
            0x1C5C40: shown("enable"), 0x17FF4C: shown("activate"), 0x19E630: joint, 0x21AC94: properties, 0x1D1240: seeks, 0x1D1230: number, 0x1D13D4: lambda: 0, 0x1D12C0: lambda: guest.arg(0),
            0x1D1414: lambda: guest.arg(0), 0x1B3278: lambda: self.joined(), 0x1B28E8: lambda: 0, 0x35F2C8: lambda: 0,
            TRAIL: lambda: state.update(place=guest.words(guest.arg(1), 3)) or 0, ITS_TRAIL: lambda: state.update(angles=guest.words(guest.arg(1), 3)) or 0,
            SOME: lambda: state.update(unseen=guest.arg(1) & 0xFF) or 0, LAST: lambda: 0x10, 0x1E1FF8: lambda: say(f"plays '{guest.said(guest.arg(1))}' {guest.arg(2)}", 1)}.items():
            stand_in(at, its)
        sounds_noted.listen()

    def joined(self):
        uc.mem_write(at := room(0x40), guest.text_at(word(guest.arg(1))) + guest.text_at(guest.arg(2)) + b"\0")
        guest.put(guest.arg(0), at)
        return guest.arg(0)

    def held(self, at, thing):
        guest.put(at, handle := room(0xC))
        guest.put(handle, 0, 1000, thing)

    def removes(self):
        state["colliders"] = [each for each in state["colliders"] if f"'{guest.said(guest.arg(1))}' " not in each[0]]
        return 0

    def removes_it(self):
        state["colliders"] = [each for each in state["colliders"] if each[3] != guest.arg(1)]
        return 0

    def make_trail(self, kind, effect, script):
        """Its actor, with the parts that it is to have."""
        state.update(trail=room(0x1C8), colliders=[], on=0, again=0, born=0, unseen=1, place=[0] * 3, angles=[0] * 3, belongs=0, made=0)
        state["effect name"] = "acid" if effect == 2 else "another"
        trail = state["trail"]
        self.held(trail + 0x124, trail)
        self.line = line = room(0x114)
        guest.put(line + 8, trail)
        guest.put(line + 0xA4, 0x10, guest.ALLOCATOR)
        guest.put(line + 0xB0, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)
        guest.put(line + 0x10C, guest.name(b""))
        guest.put(trail + 0x1A0, line if kind else 0)
        guest.put(trail + 0x194, self.fx if effect else 0)
        guest.put(trail + 0x140, self.script if script else 0)
        state["is"] = {(line, TRAIL)} if kind > 1 else set()
        if kind == 3:
            state["is"].add((line, ITS_TRAIL))

    def told(self):
        out.append("told by " + " ".join(str(int(each in state["told"])) for each in self.moves))

    def all(self):
        attack, line = self.attack, self.line
        handle = word(attack + 0x38)
        out.append(f"leaves {byte(attack + 0x3D)} {row(guest.words(attack + 0x14, 6))} {word(attack + 0x34):x} trail {int(bool(handle and word(handle + 8)))}")
        if not state["made"]:
            return
        if (line, TRAIL) in state["is"]:
            speeds, node = [], word(line + 0x9C)
            while node:
                speeds.append(word(node))
                node = word(node + 4)
            corners = [each for i in range(word(line + 0xB4)) for each in guest.words(word(line + 0xB0) + 12 * i, 2)]
            out.append(" ".join(["line", *(f"{each:x}" for each in corners), "closed", str(byte(line + 0xCC)), "speeds", *(f"{each:x}" for each in speeds)]))
            out.append(f"lasts {word(line + 0xE4):x} goes at {word(line + 0xE8):x} from {row(guest.words(line + 0xEC, 3))} fades {word(line + 0x100):x} for '{guest.said(line + 0x10C)}' "
                       f"attack {int(word(line + 0x104) == attack)}")
            for text, shape, along, its in state["colliders"]:
                out.append(f"{text} goes along {along} its line {int(its == word(line + 0xAC))} {int(shape == 'POLYCOLLECTION2D')}")
        if word(state["trail"] + 0x194):
            out.append(f"effect {state['on']} again {state['again']} born {state['born']} unseen {state['unseen']} at {row(state['place'])} {row(state['angles'])}")

    def do(self, what, *given):
        entity, attack, its = self.entity, self.attack, self.its
        if what == "begins":
            own, moves, heard, whose, before = given
            guest.put(attack, TSUMURIS if own else PLAIN, 0, entity if whose else 0, its, its, 0, 0, 0, 0, 0, 0)
            guest.put(attack + 0x34, bits(1), 0)
            guest.put(attack + 0x40, bits(1), bits(2), bits(3))
            uc.mem_write(attack + 0x3C, b"\1\1")
            state["told"] = {self.moves[heard - 1]} if heard else set()
            guest.put(attack + 0x58, word(self.moves[heard - 1] + 4) if heard else 0)
            guest.put(entity + 0x158, self.moves[moves - 1] if moves else 0)
            self.make_trail(0, 0, 0)
            guest.put(attack + 0x38, word(state["trail"] + 0x124) if before else 0)
            guest.call(BEGINS, attack)
            out.append(f"stopped {byte(attack + 0x3C)} turned {row(guest.words(attack + 0x40, 3))} told by " + " ".join(str(int(each in state["told"])) for each in self.moves) + f" trail {word(attack + 0x38):x}")
            guest.put(attack + 8, entity)
        elif what == "makes":
            way, ai, animation, point, group, actor, kind, effect, script, state["has"] = given[:10]
            state["values"], state["joint"], state["matrix"] = given[10:16], given[16], given[17:33]
            lasts, goes_at, x, y, z, asks, its_lasts, its_goes_at = given[33:]
            state["script"], state["has group"] = script, group
            self.make_trail(kind, effect, script)
            guest.put(entity + 0x16C, self.ai if ai else 0)
            if ai == 2:
                state["is"].add((self.ai, AI))
            guest.put(entity + 0x15C, self.animation if animation else 0)
            guest.put(self.life + 0x30, handle := room(0xC))
            guest.put(handle, 0, 1000, self.point if point == 1 else 0)
            guest.put(self.life + 0x30, handle if point < 2 else 0)
            guest.put(entity + 0x12C, self.life if point < 3 else 0)
            guest.new_name(its + 0x84, b"slime" if actor else b"none")
            guest.put(entity + 0x160, self.model if state["joint"] else 0)
            guest.put(self.model + 0x30, self.model_held if state["joint"] != 1 else 0)
            guest.put(its + 0x90, lasts, goes_at)
            for i, each in enumerate((x, y, z)):
                guest.put(entity + 0x70 + 0x10 * i, each)
            uc.mem_write(self.ai + 0x8E8, b"\1")
            if way:
                guest.put(at := room(0x20), x, y, z, its_lasts, its_goes_at)
                guest.call(word(word(attack) + 0x48), attack, at, at + 0xC if asks & 1 else 0, at + 0x10 if asks & 2 else 0)
            else:
                guest.call(EVENT, attack)
            if state["made"]:
                out.append(f"the group has it {state['belongs']}")
            self.all()
        elif what == "again":
            if (self.line, TRAIL) in state["is"] and state["made"]:
                if given[1]:                         # its sound is over by then
                    guest.put(word(self.line + 0xF8), 0, 0)
                name = guest.name(b"electrify")
                guest.put(guest.STACK_TOP - 64, 0x708C98, given[0])
                guest.put(at := room(4), name)
                guest.call(LINE, self.line, at, at, 0x708230)
            self.all()
        elif what == "extends":
            guest.put(at := room(12), *given[:3])
            state["matrix"] = given[4:]
            guest.call(EXTEND, attack, at, given[3], entity)
            self.all()
        elif what == "ends":
            guest.call(ENDS, attack)
            self.told()
            self.all()
        elif what == "away":
            if (self.line, TRAIL) in state["is"] and state["made"]:
                if not given[0]:
                    guest.put(self.line + 0x104, 0)
                guest.call(0x3FBF7C if (self.line, ITS_TRAIL) in state["is"] else AWAY, self.line)
                out.append(f"has one {byte(self.ai + 0x8E8)}, its line {int(bool(state['colliders']))}")
            self.all()
        done = [each for line in out + sounds_noted.said() for each in line.split("\n")]
        out.clear()
        return done


def main():
    rng = random.Random("trail_begins")
    a = rng.choice
    often = lambda chance: int(rng.random() < chance)                      # noqa: E731
    far = lambda: bits(rng.uniform(-3000, 3000))                           # noqa: E731
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def matrix():
        """Turned about all three axes, somewhere."""
        (cx, sx), (cy, sy), (cz, sz) = ((math.cos(each), math.sin(each)) for each in (a((-1, 1)) * rng.uniform(0.2, 1.3) for _ in range(3)))
        turned = ((cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz), (cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz), (-sy, sx * cy, cx * cy))
        return [*(each for line in turned for each in (*map(bits, line), far())), 0, 0, 0, bits(1)]

    def requests():
        for _ in range(3000):
            own = a((0, 1))
            # a tsumuri's trail is made by its own attack alone
            yield "begins", own, a((0, 1, 1, 2)), a((0, 1, 2)), often(0.95), often(0.5)
            yield ("makes", often(0.6), a((0, 1, 2, 2, 2, 2)), often(0.9), a((0, 1, 1, 1, 1, 2, 3)), often(0.8), often(0.95), a((0, 1, 2, 2, 3, 3, 3) if own else (0, 1, 2, 2, 2)), a((0, 1, 2, 2, 2, 2)), a((0, 1, 2, 2, 2)), rng.randrange(256),
                   *(bits(rng.randrange(8000) / 4) for _ in range(6)), a((0, 1, 2, 3, 3, 3, 3)), *matrix(), bits(a((3.0, 0.5))), bits(a((100.0, 250.0, 0.0))), far(), far(), far(), rng.randrange(4),
                   bits(a((1.0, 0.0))), bits(a((60.0, -1.0))))
            for _ in range(rng.randrange(3)):
                yield "extends", far(), far(), 0, often(0.5), *matrix()
            if often(0.4):
                yield "again", a((1, 0x100)), often(0.3)
            if often(0.8):
                yield "ends",
            if often(0.8):
                yield "away", often(0.8)

    ways = Branches(uc, *((at, at + length) for at, length in LENGTHS.items()))
    count, theirs = 0, None
    for i, line in enumerate(requests()):
        if line[0] == "begins" and i % 50 == 0 or theirs is None:
            theirs = Original()
        wanted, got = theirs.do(*line), send(*line)
        count += 1
        if wanted != got:
            raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    conditions = ways.check(20, NEVER)
    print(f"{count} requests alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
