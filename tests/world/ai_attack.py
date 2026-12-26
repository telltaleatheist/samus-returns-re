#!/usr/bin/env python3
"""The attack part of a creature with an AI, ours (src/game/world/ai_attack_component.h) against the original's (0x3267E4): an attack's begin (0x325124, 0x3252CC, 0x325378) and end
(0x326660, 0x325340, 0x32553C), its step (0x326470) with the action after it ran into something (0x325DD8), what its action and its movement tell it (0x325C88, 0x325CE4, 0x3252B0), that it
touches and hurts someone (0x3265F4, 0x326564) and what a script gives it (0x3266E8). Seconds are NaN at times.

Stood in for: the attack itself, whose calls are compared; whether an action may start and its start (0x2E45CC, 0x2E674C: the test attack has them), the life part's hit, the action's tags
(0x1ED38C, 0x1ED304), the start of an action (0x1E1FF8), the target (0x19E80C), what its AI keeps when it hurt someone (0x256BA8), and the ten last attacks (0x25794C: attack_choice has them). Not run, as ours leaves it out: the turns to attack
(0x255EA8, 0x15D4F0), and in 0x325DD8 the parts for +0x188 and +0x18B, which nothing found sets.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import attack  # noqa: E402
from attack import NAN, S0, base, bits, byte, guest, out, room, signed, uc, word  # noqa: E402

NAMES = {0x708130: b"Damage On Bump", 0x7089E0: b"On Success Frame", 0x7089D0: b"On Success", 0x7089D4: b"On Success (Wall Override)", 0x707E58: b"Attack",
         0x708C94: b"SetAttackFailParams"}
AT = guest.RETURN + 0x920                            # the attack's functions, a word apart
found, now = collections.Counter(), {"tags": {}, "may": 0, "plays": 0, "comes": 0, "pause": 0, "own": 0, "told": 0}


def say(line, answer=0):
    out.append(line)
    return answer


def tag():
    return now["tags"].get(guest.said(guest.arg(1)), 0)


def give_tag():
    if tag():
        guest.put(guest.arg(2), tag())
    return int(tag() != 0)


def pause():
    uc.reg_write(S0, now["pause"])
    return say(f"attack pause {signed(guest.arg(2))}")


def start():
    frame = signed(word(uc.reg_read(attack.SP)))
    return say(f"start '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2):x} {guest.arg(3)} {frame}", now["plays"])


def told():
    now["told"] = 1
    return 0


ATTACK = {0x18: lambda: say("attack begins"), 0x1C: lambda: say(f"attack steps {uc.reg_read(S0):x}"), 0x20: lambda: say("attack ends"), 0x28: lambda: say("attack 148"),
          0x2C: lambda: say("attack 142"), 0x30: lambda: say("attack hurt"), 0x34: lambda: say("attack met"), 0x38: pause, 0x3C: lambda: now["own"]}
STANDS = {0x1ED38C: lambda: int(tag() != 0), 0x1ED304: give_tag, 0x2E45CC: lambda: say(f"may '{guest.said(guest.arg(1))}' {guest.arg(2):x}", now["may"]), 0x2E674C: start,
          0x1E1FF8: lambda: say(f"plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2):x} {signed(guest.arg(3))}", 1), 0x256BA8: told, 0x255EA8: lambda: 0,
          0x25794C: lambda: 0, attack.HIT: lambda: now["comes"], 0x2E46A0: lambda: 0, 0x15D4F0: lambda: 0, 0x19E80C: lambda: Original.now.hers}
STANDS |= {AT + offset: does for offset, does in ATTACK.items()}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
uc.hook_del(guest.HOOKS.pop(0x2E4D4C))               # the base's, which does nothing
guest.CALLED.pop(0x2E4D4C)


class Original(attack.Original):
    def __init__(self):
        super().__init__()
        Original.now = self
        for at, text in NAMES.items():
            guest.new_name(at, text)
        now["tags"] = {}
        self.part, self.attack, self.faction, self.enemy, self.enemy_settings, self.other = (room(size) for size in (0x1EC, 0x10, 0x48, 0x400, 0x100, 0x1C8))
        guest.call(0x3267E4, self.part)
        guest.call(0x2E6808, self.part, self.settings, 0)
        guest.put(self.part + 8, self.entity)
        guest.put(self.attack, room(0x48))
        for offset in ATTACK:
            guest.put(word(self.attack) + offset, AT + offset)
        for offset, does in ((0xAC, 0x255EA8), (0xB0, 0x255AB8), (0xC4, 0x256BA8)):
            guest.put(word(self.ai) + offset, does)
        guest.put(self.enemy + 0x3E0, self.enemy_settings)

    def do(self, what, *given):
        part, entity = self.part, self.entity
        if what == "around":
            how, name, now["pause"], preset, now["comes"], time, d8, dc = given
            for bit, offset, thing in ((1, 0x15C, self.animations[0]), (2, 0x188, self.faction), (4, 0x16C, self.ai), (8, 0x158, self.enemy)):
                guest.put(entity + offset, thing if how & bit else 0)
            for whose in (self.hers, self.other):
                guest.put(whose + 0x12C, self.life)
            uc.mem_write(self.life + 0x51, b"\1")
            uc.mem_write(self.enemy + 0x81, bytes([how >> 4 & 1]))
            uc.mem_write(self.enemy_settings + 0xDB, bytes([how >> 5 & 1]))
            now.update(may=how >> 6 & 1, plays=how >> 7 & 1, told=0, own=guest.new_name(room(4), name.strip("-").encode()))
            attack.now["lets"] = 1
            uc.mem_write(part + 0x2F, bytes([how >> 8 & 1]))
            guest.put(self.ai + 0x1C0, preset)
            guest.put(self.ai + 0x810, 5)
            guest.put(self.ai + 0x1A4, 0)
            uc.mem_write(self.ai + 0x8C0, b"\0")
            guest.put(guest.GAME + 0x1860, time)
            guest.put(part + 0xD8, d8, dc)
        elif what == "tag":
            now["tags"][given[0].replace("~", " ")] = at = room(0xC)
            guest.put(at + 8, self.values(given[1:-1]))
        elif what == "no_tag":
            now["tags"].pop(given[0].replace("~", " "), None)
        elif what == "begin":
            seconds, its, flags, name, frame = given
            name = guest.new_name(room(4), name.strip("-").encode())
            uc.reg_write(S0, seconds)
            guest.put(guest.STACK_TOP - 64, frame)
            guest.call(0x325124, part, self.attack if its else 0, flags, name)
            out.append(f"answers {uc.reg_read(guest.R[0])}")
        elif what == "may":
            guest.call(0x3252CC, part, self.attack, given[0])
            out.append(f"answers {uc.reg_read(guest.R[0])}")
        elif what in ("end", "away", "renew"):
            self.slot({"end": 0x88, "away": 0x38, "renew": 0xA0}[what])
        elif what == "step":
            uc.reg_write(S0, given[0])
            self.slot(0x54)
        elif what == "event":
            self.slot(0x74, given[0], 0)
        elif what in ("met", "wall"):
            touch, handle = room(0x38), room(0xC)
            guest.put(handle + 8, self.theirs)
            guest.put(touch, handle if given[0] else 0)
            guest.call({"met": 0x325CE4, "wall": 0x3252B0}[what], part, touch)
        elif what == "hurt":
            hit = room(0x80)
            uc.mem_write(hit + 0xE, bytes([given[0]]))
            guest.put(guest.STACK_TOP - 64, 0)
            out.append(f"answers {self.slot(0x94, self.hers, hit, 0)}")
        elif what == "touched":
            uc.mem_write(self.life + 0x51, b"\2")    # dead: the base makes no hit of it
            guest.put(guest.STACK_TOP - 64, 0)
            out.append(f"answers {self.slot(0x98, self.hers if given[0] else self.other, room(0x38), 0)}")
            uc.mem_write(self.life + 0x51, b"\1")
        elif what == "call":
            call = room(0x34)
            guest.new_name(call + 4, b"SetAttackFailParams")
            data = b"".join(struct.pack("<I", each) if isinstance(each, int) else each.strip("-").encode() + b"\0" for each in given[1:])
            stream = base.Original.stream(None, data)
            guest.call(0x1D1240, stream, 0, 0)
            uc.mem_write(call + 8, bytes(uc.mem_read(stream, 0x24)))
            out.append(f"answers {self.slot(0x6C, call)}")
        flags = lambda *offsets: "".join(str(byte(part + offset)) for offset in offsets)   # noqa: E731
        text = lambda offset: guest.said_text(word(part + offset)) if word(part + offset) else ""   # noqa: E731
        out.append(f"part {flags(0x2D, 0x2E, 0x2F)}{int(word(part + 0xD0) != 0)} {word(part + 0x30):x} {flags(0xD4)}{int(word(part + 0xE0) != 0)} {word(part + 0xD8):x} {word(part + 0xDC):x} "
                   f"{flags(0x189, 0x18A, 0x1C0)} '{text(0x1C8)}' '{text(0xA0)}' '{text(0xB4)}' {word(part + 0xC8):x} ai {word(self.ai + 0x1A4):x} {word(self.ai + 0x810)} {byte(self.ai + 0x8C0)} "
                   f"{now['told']}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    how = sum(bit for bit, share in ((1, .9), (2, .85), (4, .85), (8, .8), (16, .35), (32, .35), (64, .85), (128, .85), (256, .15)) if rng.random() < share)
    seconds = lambda: a((bits(-1), bits(0), bits(0.02), bits(3), 0x00000001, 0x80000000, NAN))   # noqa: E731
    yield "around", how, a(("dive", "dive", "-")), a((bits(1.5), 0, NAN)), a((0, 1, 2)), a((1, 1, 5, 5, 0, 7)), f(12.5, 30), seconds(), seconds()
    yield ("tag", "Attack", "-") if rng.random() < 0.8 else ("no_tag", "Attack")
    if rng.random() < 0.7:
        yield ("tag", "Damage~On~Bump", *(each for name, kind, values in (("On~Success", "s", ("bump", "bump", "-")), ("On~Success~(Wall~Override)", "s", ("wall", "-")),
                                                                          ("On~Success~Frame", "i", (0, 7, 0xFFFFFFFF))) if rng.random() < 0.7 for each in (name, kind, a(values))), "-")
    elif rng.random() < 0.5:
        yield "no_tag", "Damage~On~Bump"
    for _ in range(10):
        what = a(("begin", "begin", "may", "end", "away", "renew", "step", "step", "step", "event", "met", "wall", "wall", "hurt", "hurt", "touched", "call"))
        if what == "begin":
            yield what, f(0, 0.25), int(rng.random() < 0.9), a((0, 1)), a(("-", "-", "other")), a((0, 7))
        elif what == "may":
            yield what, a((0, 1))
        elif what == "step":
            yield what, a((bits(1 / 60), bits(1 / 30), NAN))
        elif what == "event":
            yield what, a((142, 148, 35, 0xFFFF))
        elif what in ("met", "wall", "hurt", "touched"):
            yield what, rng.randrange(2)
        elif what == "call":
            count = rng.randrange(4)
            yield (what, count, *(a(("one", "-")), a(("two", "-")), a((bits(2.5), NAN)))[:count])
        else:
            yield (what,)


def main():
    rng = random.Random("ai_attack")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(150):
        theirs = Original()
        send("new")
        for line in (each for _ in range(12) for each in requests(rng)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [" ".join(each.split(" ")[:2]) for each in wanted if each[:4] != "part"])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("attack begins", "attack steps", "attack ends", "attack 148", "attack 142", "attack hurt", "attack met", "attack pause", "plays 'wall'", "plays 'bump'", "start 'dive'", "start 'other'",
                 "answers 0", "answers 1", "answers 5"):
        if found[each] < 25:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['attack begins']} attacks begun, {found['attack hurt']} hurt someone")


if __name__ == "__main__":
    main()
