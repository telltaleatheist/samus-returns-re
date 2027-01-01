#!/usr/bin/env python3
"""The part of a creature that hurts who touches it, ours (src/game/world/attack_component.h) against the original's (0x2E6900): what hit it makes of a touch (0x2E63F8, with
what its action says of it, 0x2E4D80, and the names of its colliders, 0x5B4BCC), that it hurts someone (0x2E58C4), what it plays after that and how it turns (0x2E46A0), the
begin of an attack (0x2E674C, 0x2E45CC) and its end (0x2E6820), its renewal (0x2E4D50) and what a script asks of it (0x2E6898). Places, looks and numbers are NaN at times.

Stood in for: the action's tags (0x1ED38C, 0x5B33F8), the start of an action (0x1E1FF8) and whether it may (0x3512D0), the target (0x19E80C), a tunable number by its name
(0x5A4CDC), the life part's hit, whether its AI lets it hurt anyone (0x5A3050), and the motion that is forgotten (0x163DE0). Not run here: Samus's melee
counter in 0x2E58C4 (she has no gun here), who is told how much life it took (nobody here; queen_balls.py has one), and the turns to attack (0x15D4F0, attack_turns.py).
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
from life import NAN, bits, byte, guest, out, room, uc, word  # noqa: E402
import seen_near  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
SP = guest.arm.UC_ARM_REG_SP
NAMES = {0x7080D4: b"Crazy", 0x75D52C: b"Allow Crazy End", 0x707D40: b"Action", 0x75D538: b"Modify Bumped Action", 0x7089E8: b"On Success Up", 0x7089DC: b"On Success Down",
         0x7089E4: b"On Success Front (left)", 0x7089D8: b"On Success Back (right)", 0x708ECC: b"Turn", 0x707E58: b"Attack", 0x75D530: b"Modify Damage", 0x75D534: b"Damage ID",
         0x708024: b"Colliders", 0x708134: b"DamageStrength", 0x75D53C: b"Ignore Melee Hit Reaction Damage", 0x75D540: b"Melee Hit Reaction", 0x708518: b"Ignore Add Attack",
         0x707E48: b"AnyEntityHittedOnCurrentCombo", 0x7049F8: b"", 0x708230: b""}
NUMBERS = {"fDamageAutoadDefault": bits(10), "fDamageAutoadShockwave": bits(50), "fDamageArachnusDefault": bits(-5), "fDamageAlphaDefault": NAN}
HIT = guest.RETURN + 0x910
found, now = collections.Counter(), {"tags": ({}, {}), "may": "", "target": 0, "comes": 0, "lets": 0, "after": True}
signed = lambda value: struct.unpack("<i", struct.pack("<I", value))[0]   # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]   # noqa: E731


def tag():
    return now["tags"][guest.arg(0) == Original.trees[1]].get(guest.said(guest.arg(1)), 0)


def starts():
    name, now["frame"] = guest.said(guest.arg(1)), signed(guest.arg(3))
    out.append(f"starts '{name}' {uc.reg_read(S0):x} {guest.arg(2):x}" + (f" {signed(guest.arg(3))}" if now["after"] else ""))   # of a start its frame is in the answer
    return int(name == now["may"])


def number():
    if guest.said_text(guest.arg(1)) in NUMBERS:
        guest.put(guest.arg(2), NUMBERS[guest.said_text(guest.arg(1))])
    return 1


def hit():
    at, its = guest.arg(1), Original.now
    w = lambda *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
    by = word(at + 0x54)
    out.append(f"hit {w(4)} {int(word(at + 8) == its.entity)} {''.join(str(byte(at + each)) for each in range(0xC, 0x11))} {int(word(at + 0x20) == its.theirs)} {w(*range(0x24, 0x54, 4))} "
               f"{its.own.index(by) + 1 if by else 0} {word(at + 0x60)} {w(0x64)} '{guest.said(at + 0x68)}' {signed(word(at + 0x74))}")
    return now["comes"]


guest.said_text = lambda at: guest.text_at(at).decode()
STANDS = {0x1ED38C: lambda: int(tag() != 0), 0x5B33F8: tag, 0x1E1FF8: starts, 0x3512D0: lambda: int(guest.said(guest.arg(1)) == now["may"] != ""), 0x19E80C: lambda: now["target"],
          0x5A4CDC: number, HIT: hit, 0x5A3050: lambda: now["lets"], 0x163DE0: lambda: 0, 0x2E4D4C: lambda: base.say("begins"), 0x15D4F0: lambda: 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
base.player = 0
base.hears(0x1D7200, lambda: "faces " + " ".join(f"{each:x}" for each in guest.words(guest.arg(1), 3)))


class Original:
    trees, now = [0, 0], None

    def __init__(self):
        guest.begin()
        for at, text in (base.NAMES | NAMES).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        Original.now = self
        self.part, self.entity, self.hers, self.settings, self.life, self.moves, self.ai, self.ai_settings, self.body = (
            room(size) for size in (0xA0, 0x1C8, 0x1C8, 0xB8, 0xC0, 0x200, 0x900, 0xE0, 0x94))
        self.animations = room(0x34), room(0x34)
        Original.trees = [room(4), room(4)]
        for animation, tree in zip(self.animations, self.trees):
            guest.put(animation + 0x30, tree)
        self.theirs, self.own = room(0x40), (room(0x40), room(0x40))
        guest.call(0x2E6900, self.part)
        guest.call(0x3D22BC, self.settings)
        guest.call(0x2E6808, self.part, self.settings, 0)
        guest.put(self.part + 8, self.entity)
        for thing, offset, does in ((self.life, 0x8C, HIT), (self.ai, 0x144, 0x5A3050)):
            guest.put(thing, room(0x200))
            guest.put(word(thing) + offset, does)
        self.row = room(0x1C)
        guest.put(self.body + 0x30, self.row, 1)
        guest.put(self.row + 0x18, self.own[0])

    def text(self, at, its):
        guest.call(0x16E660, at, self.letters(its))

    def letters(self, its):
        at = room(len(its) + 1)
        uc.mem_write(at, ("" if its == "-" else its.replace("~", " ")).encode() + b"\0")
        return at

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def values(self, said):
        at, rows, data = room(0x54), room(0xC * len(said) // 3 + 0xC), b""
        for i in range(0, len(said), 3):
            name, kind, each = said[i:i + 3]
            guest.put(rows + 4 * i, guest.hash_of(name.replace("~", " ").encode()), len(data), ord(kind))
            data += struct.pack("<I", each) if kind == "i" else each.replace("-", "").replace("~", " ").encode() + b"\0"
        guest.put(at, rows, len(said) // 3)
        uc.mem_write(at + 0x30, bytes(uc.mem_read(base.Original.stream(None, data), 0x24)))
        return at

    def do(self, what, *given):
        part, entity, hers = self.part, self.entity, self.hers
        if what == "settings":
            its = self.settings
            self.text(its + 0x30, given[0])
            guest.put(its + 0x58, 0)
            guest.call(0x3CF364, its, self.letters(given[1]))
            for offset, value in zip((0x5C, 0x5D, 0x64, 0x65), given[2:6]):
                uc.mem_write(its + offset, bytes([value]))
            guest.put(its + 0x60, given[6])
            for offset, text in zip((0x68, 0x7C, 0x90, 0xA4), given[7:]):
                self.text(its + offset, text)
        elif what == "around":
            how, state, crazy, kind, reach, x, y, z, *rest = given
            angles, place, (look, comes, may, attacks, has, keeps, turns, most, least, time) = rest[:3], rest[3:6], rest[6:]
            for bit, whose, offset, thing in ((1, entity, 0x15C, self.animations[0]), (2, hers, 0x15C, self.animations[1]), (4, hers, 0x12C, self.life), (8, entity, 0x148, self.moves),
                                              (16, entity, 0x16C, self.ai), (32, entity, 0x1A0, self.body), (256, self.ai, 0x814, self.ai_settings)):
                guest.put(whose + offset, thing if how & bit else 0)
            now.update(lets=how >> 6 & 1, target=hers if how & 128 else 0, comes=comes, may=may.strip("-"), tags=({}, {}))
            uc.mem_write(self.ai_settings + 0x8C, bytes([how >> 9 & 1]))
            uc.mem_write(self.life + 0x51, bytes([state]))
            guest.new_name(self.ai_settings + 0xC8, crazy.strip("-").encode())
            guest.new_name(self.row + 4, kind.strip("-").encode())
            guest.put(entity + 0xC0, reach)
            for whose, at in ((entity, (x, y, z)), (hers, place)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(entity + 0xA4, *angles)
            seen_near.put(entity)
            seen_near.put(hers)
            guest.put(self.moves + 0x48, look)
            uc.mem_write(entity + 0x108, b"\0")
            for offset, value in zip((0x2D, 0x2E, 0x2F, 0x34), (attacks, has, keeps, turns)):
                uc.mem_write(part + offset, bytes([value]))
            guest.put(part + 0x38, most, least)
            guest.put(guest.GAME + 0x1860, time)
        elif what == "tag":
            now["tags"][given[0]][given[1].replace("~", " ")] = self.values(given[2:-1])
        elif what == "touched":
            which, *touch, whatever = given
            at, handle = room(0x38), room(0xC)
            guest.put(handle + 8, self.own[which - 1])
            guest.put(at, handle if which else 0, *touch)
            guest.put(guest.STACK_TOP - 64, whatever)
            out.append(f"answers {self.slot(0x98, hers, at, self.theirs)}")
        elif what == "has_hurt":
            out.append(f"answers {self.slot(0x9C)}")
        elif what == "start":
            seconds, name, flags, keeps, frame = given
            at = guest.new_name(room(4), name.strip("-").encode())
            may = self.slot(0x84, at, flags) if word(entity + 0x15C) else 0
            uc.reg_write(S0, seconds)
            now["after"] = False
            guest.put(guest.STACK_TOP - 64, frame)
            starts = self.slot(0x80, at, flags, keeps)
            now["after"] = True
            out.append(f"answers {may} {starts} {now['frame'] if starts else 0}")
        elif what in ("end", "renew"):
            self.slot({"end": 0x88, "renew": 0x34}[what])
        elif what == "call":
            call = room(0x34)
            guest.new_name(call + 4, b"AnyEntityHittedOnCurrentCombo")
            uc.mem_write(call + 8, bytes(uc.mem_read(base.Original.stream(None, b""), 0x24)))
            answer = self.slot(0x6C, call)
            out.append(f"answers {answer} {byte(word(call + 8 + 0x14))}")
        out.append(f"part {byte(part + 0x2D)} {byte(part + 0x2E)} {byte(part + 0x2F)} {word(part + 0x30):x} turned {byte(entity + 0x108)} "
                   f"{word(entity + 0xA4):x} {word(entity + 0xA8):x} {word(entity + 0xAC):x} look {word(self.moves + 0x48):x}")
        done = out[:]
        out.clear()
        return done


ACTIONS = ("down", "up", "front", "back", "tagged", "crazy", "other")
KINDS = ("head", "arm", "-")


def requests(rng):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    where = lambda *near: a((*(bits(each) for each in near * 4), NAN))   # noqa: E731
    yield ("settings", a((*NUMBERS, "fNoSuch", "-")), a(base.WEAPONS), *(rng.randrange(2) for _ in range(4)), rng.randrange(6), *(a((each, each, each, "-")) for each in ACTIONS[:4]))
    how = sum(bit for bit, share in ((1, .95), (2, .8), (4, .95), (8, .6), (16, .8), (32, .8), (64, .9), (128, .92), (256, .8), (512, .4)) if rng.random() < share)
    for_play = rng.random() < 0.6
    yield ("around", how, a((1, 1, 1, 1, 2, 3)), a(("crazy", "-")), a(KINDS), where(0, 50, 100), where(0, 100, -100), where(0, 80), where(0, 5), f(0, 0.3), f(1.5, -1.5, 0, 0.7), f(0, 0.2),
           where(0, 50, 101, -120), where(0, 80, 200, -90), where(0, 40), a((bits(1), bits(-1), bits(1), bits(-1), 0, 0x80000000, NAN)), a((1, 1, 0, 2, 7)),
           a(ACTIONS) if rng.random() < 0.3 else a(ACTIONS[:4]), rng.randrange(2), rng.randrange(2), a((0, 0, 1)), rng.randrange(2), a((bits(0.61), bits(0.61), bits(0.1), NAN)),
           a((bits(-0.61), bits(-0.61), bits(-0.1), NAN)), f(12.5, 30))
    for name, share in (("Attack", .85), ("Turn", .6), ("Crazy", .25), ("Ignore~Add~Attack", .2), ("Melee~Hit~Reaction", .2)):
        if rng.random() < share:
            yield "tag", 0, name, "-"
    if rng.random() < 0.4:
        yield "tag", 1, "Ignore~Melee~Hit~Reaction~Damage", "-"
    if rng.random() < 0.4:
        yield "tag", 0, "Allow~Crazy~End", *(("Action", "s", a(("other", "-"))) if rng.random() < 0.8 else ()), "-"
    if rng.random() < 0.4:
        yield ("tag", 0, "Modify~Bumped~Action", *(each for name in ("On~Success~Up", "On~Success~Down", "On~Success~Front~(left)", "On~Success~Back~(right)") if rng.random() < 0.6
                                                   for each in (name, "s", a(("tagged", "tagged", "-")))), "-")
    if rng.random() < 0.6:
        said = [("Colliders", "s", a(("head", "arm", "arm,head", "head,", "arm,", ",arm", "arm,,leg", "headarm", "-")))] * (rng.random() < 0.6)
        said += [("Damage~ID", "s", a((*NUMBERS, "fNoSuch", "-")))] * (rng.random() < 0.6) + [("DamageStrength", "i", a((0, 1, 2, 3, 4, 5, 0xFFFFFFFF)))] * (rng.random() < 0.7)
        yield ("tag", 0, "Modify~Damage", *(each for one in said for each in one), "-")
    for _ in range(4):
        what = a(("touched", "touched", "touched", "has_hurt", "has_hurt", "has_hurt", "start", "end", "renew", "call") if for_play else ("touched", "has_hurt"))
        if what == "touched":
            yield (what, a((1, 1, 1, 0, 2)), a((3, 0xFFFFFFFF)), *(where(1, -20, 300) for _ in range(9)), f(0, 0.5), a((0x38, 0x38, 0x18, 0x8, 0, 0x20)), rng.randrange(2))
        elif what == "start":
            yield what, f(0, 0.25, 1), a((*ACTIONS, "-")), a((0, 1)), rng.randrange(2), a((0, 0, 7))
        else:
            yield (what,)


def main():
    rng = random.Random("attack")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, turned = 0, 0
    for _ in range(300):
        theirs = Original()
        send("new")
        for line in (each for _ in range(8) for each in requests(rng)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [" ".join(each.split(" ")[:2]) for each in wanted if each[:6] in ("starts", "answer")] + [each.split(" ")[0] for each in wanted if each[:4] in ("hit ", "begi")])
            turned += line[0] == "has_hurt" and " turned 1 " in wanted[-1]
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("hit", "begins", "answers 0", "answers 1", "answers 7", *(f"starts '{name}'" for name in ACTIONS)):
        if found[each] < 25:
            raise SystemExit(f"hardly any case of {each}: {found}")
    if turned < 100:
        raise SystemExit(f"it hardly turned: {turned}")
    print(f"{count} requests alike, {found['hit']} hits, {found['has_hurt']} times after one, {turned} with a turn")


if __name__ == "__main__":
    main()
