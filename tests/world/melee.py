#!/usr/bin/env python3
"""How Samus's melee starts, ours (src/game/world/ability_component.h) against the original's whole step (0x309840) from its constructor (0x309C48): what the buttons ask
(0x301174), whether she may strike (0x3017F0), the blow with its action (0x3009F0, 0x305A7C, 0x3060D0), and how it goes on and ends (0x300E40), also as an electric one with the Lightning Armor on, and
its trail as the action switches it (0x3061EC). After each step all that the part keeps of it, her angles, her Aeion, which trails are on and which actions and scripts were
asked for are compared. By the game's own number a blow costs no Aeion by itself; here it has one, so that it shows.

Stood in for: the action's tags (0x1ED38C), whether an action plays (0x19E888, 0x1BECA4) and its start (0x1E1FF8), who plays and that Samus takes the ball's place (0x1A52D8), room
for her (0x1EB4AC), what a class is (0x1EB828), and that her colliders are as in their file (0x35FFF0). Not compared here, though ours has it: whom the blow hits (0x304934), all of the
abilities, the gun's charge (0x2A7CE4), the Grapple Beam (0x2C8394), and the aim (0x2A181C, 0x29EB7C). That a trail starts anew when it is switched (0x1C5C40) is only seen in the original.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

TAGS = ("Ignore Melee", "Turn", "Hang", "Force Melee Action", "Melee", "Ignore Priority Of Fall On Change Dir")
BALL, ROOM, BECOMES, STARTS, PLAYS_IT, FROM_BALL, NO_ANIMATION, NO_BALL, HOLDS, SLIDES, HAS_ARMOR, ARMOR_ON, ARMOR_WAS_ON = (1 << i for i in range(13))
ARMOR, TRAILS = 0x7944F0, ("meleetrail", "meleetrailend", "meleetrailelectric", "meleetrailendelectric")   # ARMOR: what it is, as a number that nothing else has
NAMES = {0x70E1C8: b"OnElectricMeleeStart", 0x708588: b"Ignore Melee", 0x708ECC: b"Turn", 0x708494: b"Hang", 0x708584: b"Force Melee Action", 0x708894: b"Melee", 0x708B78: b"relax", 0x7088B0: b"meleemb",
         0x7088A8: b"meleehang", 0x7088A4: b"meleefall", 0x708890: b"melee", 0x7082BC: b"fall", 0x7049F8: b"", 0x70E19C: b"EnabledFX", **{at: each.encode() for at, each in zip((0x70E1A0, 0x70E1A4, 0x70E1A8, 0x70E1AC), TRAILS)}}
found, now = collections.Counter(), {"scene": 0, "tags": 0, "samus": True, "hers": 0, "armor": 0, "lit": set(), "value": 0}


def becomes():
    say = " ".join(str(guest.arg(i)) for i in (1, 2, 3))
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    if now["scene"] & BECOMES:
        guest.put(now["entity"] + 0x14C, now["hers"])
    return base.say(f"asks for Samus {say} '{guest.said(word(sp))}' {word(sp + 4)}")


def starts():
    assert uc.reg_read(base.S0) == bits(-1) and not word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    return base.say(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {guest.arg(3)}", int(bool(now["scene"] & STARTS)))


def has_tag():
    tag = guest.said(guest.arg(1))
    return now["tags"] >> TAGS.index(tag) & 1


def trail():
    assert guest.arg(0) == now["effects"] and guest.arg(3) == 1
    (now["lit"].add if guest.arg(2) else now["lit"].discard)(guest.said(guest.arg(1)))
    return 0


NOTHING = (0x305E14, 0x3080C0, 0x308514, 0x307A68, 0x3092A0, 0x307364, 0x2A7CE4, 0x2C8394, 0x2A181C, 0x29EB7C, 0x304934, 0x1C68AC)
STANDS = {each: lambda: 0 for each in NOTHING} | {
    0x1ED38C: has_tag, 0x1E1FF8: starts, 0x1A52D8: becomes, 0x1A5654: lambda: now["entity"],
    0x1C5C40: trail, 0x1C84BC: lambda: now["armor"] if now["scene"] & HAS_ARMOR else 0, 0x1211A0: lambda: ARMOR,
    0x20F0F0: lambda: base.say(f"script {guest.text_at(guest.arg(1)).decode()}"), 0x1D1240: lambda: 0, 0x1D1230: lambda: guest.put(guest.arg(1), now["value"]) or 4,
    0x1EB828: lambda: int((guest.arg(0), guest.arg(1)) == (now["armor"], ARMOR) or guest.arg(0) == now["hers"]),
    0x1BECA4: lambda: int(bool(now["scene"] & FROM_BALL)),
    0x19E888: lambda: base.say(f"asks {guest.said(guest.arg(1))}", int(bool(now["scene"] & PLAYS_IT))),
    0x1EB4AC: lambda: base.say(f"looks for room {word(uc.reg_read(guest.arm.UC_ARM_REG_SP))}", int(bool(now["scene"] & ROOM))),
    0x35FFF0: lambda: base.say("colliders as in their file")}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
base.player = 0


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(0x77A678 + 0x4C, bits(0.83))
        guest.put(0x77A678 + 0x40, bits(7.5))
        guest.put(0x76F320, room(0xC70))
        self.entity, self.hers, self.balls, self.animation, self.input = (room(size) for size in (0x1C8, 0xC00, 0x600, 0x40, 0xCC0))
        now["entity"], now["hers"] = self.entity, self.hers
        self.part = room(0xD4)
        guest.call(0x309C48, self.part)
        guest.put(self.part + 8, self.entity)
        guest.put(self.hers + 8, self.entity)
        guest.put(self.animation + 0x30, room(0x100))
        guest.put(self.entity + 0x148, self.hers)
        guest.put(self.entity + 0x150, self.hers)
        guest.put(self.entity + 0x13C, self.input)
        guest.put(self.entity + 0x1A0, room(0x90))
        guest.put(self.part + 0x74, room(24 * 20))
        now["armor"], now["effects"], self.aeion, held, self.with_ = (room(size) for size in (0x208, 0x100, 0x40, 0x10, 0x80))
        now["lit"].clear()
        guest.put(now["armor"] + 0x10, room(12))
        guest.put(self.entity + 0x194, now["effects"])
        guest.put(self.aeion + 8, self.entity)
        guest.put(self.aeion + 0x30, bits(1000), bits(100))
        guest.put(held + 8, self.aeion)
        guest.put(self.part + 0xA0, held)

    def do(self, what, *given):
        part, entity = self.part, self.entity
        if what == "poke":
            for offset, value in zip((0x18, 0x85, 0x87, 0x88, 0x8C, 0x90, 0x94, 0x98), given):
                uc.mem_write(part + offset, bytes([value]) if offset in (0x18, 0x85, 0x87, 0x98) else struct.pack("<I", value))
        elif what == "step":
            scene, now["tags"], is_, time, angle, look, delta, count, *messages = given
            now["scene"] = scene
            guest.put(word(now["armor"] + 0x10) + 8, 6 if scene & ARMOR_ON else 4)
            guest.put(now["armor"] + 0x3C, 7 if scene & ARMOR_WAS_ON else 6 if scene & ARMOR_ON else 4)
            uc.mem_write(entity + 0x1C4, bytes([is_ & 1]))
            uc.mem_write(self.input + 0xC33, bytes([is_ >> 1 & 1]))
            uc.mem_write(guest.GAME + 0x13CC, bytes([is_ >> 2 & 1]))
            uc.mem_write(self.hers + 0x81, bytes([is_ >> 3 & 1]))
            guest.put(entity + 0x15C, 0 if scene & NO_ANIMATION else self.animation)
            uc.mem_write(self.balls + 0x284, bytes([3 if scene & HOLDS and scene & SLIDES else 2 if scene & HOLDS else 4 if scene & SLIDES else 1]))
            guest.put(entity + 0x154, 0 if scene & NO_BALL else self.balls)
            guest.put(entity + 0x14C, self.balls if scene & BALL else self.hers)
            guest.put(guest.GAME + 0x1860, time)
            guest.put(entity + 0xA4, 0, angle, 0)
            guest.put(entity + 0xBC, 1)
            guest.put(self.hers + 0x48, look)
            guest.put(part + 0x70, count)
            for i in range(count):
                at = word(part + 0x74) + 24 * i
                uc.mem_write(at, struct.pack("<HB21x", *messages[2 * i:2 * i + 2]))
            uc.reg_write(base.S0, delta)
            guest.call(0x309840, part)
        elif what == "happens":
            kind, now["value"], has = given
            row = room(12)
            guest.put(row, word(guest.name(b"EnabledFX") + 0x10), 0, 0x69 if has == 1 else 0x66)
            guest.put(self.with_, row, int(has > 0))
            guest.call(0x3061EC, part, kind, self.with_)
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        out.append(f"part {byte(part + 0x85)} {byte(part + 0x87)} {w(0x88)} {w(0x8C)} {w(0x90)} {w(0x94)} {byte(part + 0x98)} {w(0x70)} {word(entity + 0xA8):x} {word(self.aeion + 0x34):x} {''.join(str(int(each in now['lit'])) for each in TRAILS)}")
        done = out[:]
        out.clear()
        return done


SIDE, NAN, AT_ONCE = 0x3FC90FDB, 0x7FC00000, 0xFF7FFFFF


def requests(rng):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    some = lambda count, chance: sum(1 << i for i in range(count) if rng.random() < chance)   # noqa: E731
    if rng.random() < 0.7:
        yield ("poke", a((1, 1, 1, 1, 1, 0)), a((1, 1, 1, 0)), a((0, 1)), f(0, 0.25), a((0, 1, 1, 2)), a((bits(9.5), bits(9.17), bits(9.171), bits(4), bits(-1), AT_ONCE, NAN)),
               a((SIDE, SIDE | 1 << 31, 0, NAN)), a((0, 0, 1)))
    for _ in range(4):
        scene = a((0, 0, BALL)) | a((ROOM, ROOM, 0)) | a((BECOMES, 0)) | a((STARTS, STARTS, 0)) | a((0, PLAYS_IT)) | a((0, 0, FROM_BALL)) | a((0,) * 9 + (NO_ANIMATION,)) | a((0,) * 9 + (NO_BALL,)) | a((0, 0, 0, HOLDS, SLIDES, HOLDS | SLIDES)) | a((HAS_ARMOR, HAS_ARMOR, 0)) | a((0, ARMOR_ON)) | a((0, 0, ARMOR_WAS_ON))
        messages = [each for _ in range(rng.randrange(4)) for each in (a((0x80, 0x80, 0x80, 0x10, 0x40, 0x100, 0x200)), a((1, 1, 2, 3)))]
        yield ("step", scene, some(6, 0.3), a((1,) * 9 + (0,)) | a((0,) * 9 + (2,)) | a((4,) * 9 + (0,)) | a((0, 8)), f(10, 10, 10.5, 12), a((SIDE, SIDE | 1 << 31, 0, NAN)),
               a((bits(1), bits(-1), bits(0.3), 0, NAN)), f(1 / 30, 1 / 60), len(messages) // 2, *messages)
        if rng.random() < 0.6:
            yield "happens", a((28, 28, 28, 28, 38, 27)), a((0, 1, 1, 2, 2, 3, 0x101, 0xFFFFFFFF)), a((1, 1, 1, 1, 1, 0, 2))


def main():
    rng = random.Random("melee")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1200):
        theirs = Original()
        send("new")
        for line in (each for _ in range(3) for each in requests(rng)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(" ".join(each.split(" ")[:2]) for each in wanted if each[:4] != "part")
            found[f"trails {wanted[-1].split()[-1]}"] += line[0] == "happens"
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("plays melee", "plays meleemb", "plays meleehang", "plays meleefall", "plays relax", "plays fall", "asks for", "looks for", "colliders as", "script OnElectricMeleeStart", "trails 1000", "trails 0100", "trails 0010", "trails 0001"):
        if found[each] < 30:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {sum(value for each, value in found.items() if each.startswith('plays melee'))} blows, {found['plays fall']} ended by turning in the air")


if __name__ == "__main__":
    main()
