#!/usr/bin/env python3
"""The AI of a Gamma Metroid and how it moves, ours (src/game/world/gamma_ai.h, gamma_movement.h) against the original's: its settings as they are made and after their file (0x3EB270, 0x3E7A10) with the
cameras of its death (0x3E8D84), which of them counts (0x5C2008), the action that turns it round (0x5C1DF4), what a hit comes to (0x3141A8 with 0x312728), whether it goes as fast as its action
moves and which ground is under it (0x5AE75C, 0x5AE7A8), how far under it that is looked for (0x313A94), what it plays when it meets something as it falls (0x2BD204), which contacts of its front count
(0x2BD4F0), that its lightning goes through the Screw Attack (0x396EC0),
when it cries in its lair (0x313A94) and which block's going lets it out of there (0x311068), when it wants to land (0x311AC4), to take off (0x313794) and, frozen, to flee or to thaw (0x3135B0), how a hit has it go faster for a time (0x313468), and by which hit it may be held (0x5AE7E4), how its ice goes on and ends (0x310578) and what freezing it does (0x3107FC). Hits, numbers, places and what its action says are drawn.

Stood in for: as in `alpha_ai`, and the inventory (0x186F58), the start of an action (0x1E1FF8) and what every creature's contacts and attacks do (0x2B705C, 0x326564), which `enemy_contacts` and `ai_attack` have, that
it is found (0x2E7488, which `boss_fight` has) and calling a script (0x18406C). Of its ice the end itself (0x30FCD0, only whether it flies off), that its movement goes over to walking (0x2BC838), and its effects (0x1C5C40, 0x17FF4C),
which aren't compared; it has no script of its own there and no model to color.
Not run, as ours leaves it out: that it dodges, staggers in the air or falls for a bomb: its action is never open to those here.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ai  # noqa: E402
from alpha_ai import BODY, BOSS, MOVES, attack_choice, bits, byte, found, guest, now, out, real, room, told, uc, word  # noqa: E402

GAMMA, ORDINARY, EVOLVED = 0x785828, 0x785590, 0x785640
NAMES = {0x72C6C0: b"Gamma Ignore Damage", 0x72C670: b"core", 0x72C674: b"mouth", 0x72C678: b"neck", 0x72C67C: b"chin", 0x72C680: b"back", 0x72C69C: b"Gamma FX Mouth", 0x72C66C: b"Gamma Ignore Super Missile Reaction",
         0x7083B4: b"Gamma Bomb Vulnerable", 0x72C664: b"Gamma In Lair", 0x708010: b"Climbing", 0x7082B8: b"Fall", 0x7082C0: b"Fall Init", 0x72CAA0: b"fallinitfront", 0x72CAA4: b"fallfront", 0x72CA98: b"fallinitdown",
         0x72CA9C: b"falldown", 0x708230: b"", 0x7086D0: b"ITEM_HIGH_JUMP_BOOTS", 0x708ED8: b"turn180", 0x72C8BC: b"electricdischarge", 0x72C8C0: b"electricdischargetargeted",
         0x72C6D0: b"unfreezefailini", 0x708F1C: b"unfreezefloor", 0x708F18: b"unfreeze", 0x708794: b"Landing", 0x72C6D4: b"Gamma Tweak Frozen Action", 0x7082D4: b"fallinit", 0x707D40: b"Action", 0x708824: b"Maintain Frame"}
TAGS = ("Flying", "Gamma Ignore Damage", "Gamma FX Mouth", "Fall", "Fall Init")
WORDS = (*range(0x1C4, 0x23C, 4), 0x26C, 0x270, 0x274, 0x278, 0x2B8, 0x2BC, 0x2C8, 0x2CC, 0x2D0, *range(0x2E0, 0x2F4, 4), 0x2F8, 0x30C, 0x310, 0x314, 0x318)
TEXTS = (0x2D4, 0x2D8, 0x2DC, 0x2F4, 0x2FC, 0x300, 0x304, 0x308)
now.update(boots=0, down=2000)
FLAGS = (0xCED, 0xCEE, 0xCEF, 0xCEC)
TIMES = (0xCF4, 0xCF8, 0xCFC, 0xD00, 0xCD0, 0xD10, 0xD28, 0xD2C, 0x34, 0xD94, 0xD98, 0xD9C)
WAITS = (*range(0x1CC, 0x1F0, 4), 0x20C, 0x2F0)


def start():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2)}")
    return now.get("starts", 1)


STANDS = {0x186F58: lambda: now["boots"], 0x1E1FF8: start, 0x2B705C: lambda: out.append("met") or now["stops"], 0x326564: lambda: out.append(f"kinds {word(guest.arg(2) + 0x64):x}") or 1,
          0x2E7488: lambda: 0, 0x18406C: lambda: out.append(f"calls {guest.text_at(guest.arg(0)).decode()}") or 1,
          **{each: lambda: 0 for each in (0x3E90C4, 0x311EC4, 0x312074, 0x311B98, 0x312E3C, 0x310578)}}
# Of its ice, for this test alone: those that borrow the others need them as they are.
ICE = {0x30FCD0: lambda: out.append(f"thaws {guest.arg(1)}") or 0, 0x2BC838: lambda: out.append(f"over to {guest.arg(1)}") or 0, 0x1C5C40: lambda: 0, 0x17FF4C: lambda: 0,
       0x5B33F8: lambda: now.get("tweak", 0) if guest.said(guest.arg(1)) == "Gamma Tweak Frozen Action" else 0, 0x5A9C58: lambda: now["grapples"]}
for each, its in {**STANDS, **(ICE if __name__ == "__main__" else {})}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(alpha_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        self.settings, self.gamma = room(0xC38), room(0x1124)
        guest.call(0x3EB270, self.settings)
        guest.call(0x31589C, self.gamma)
        for offset in (0x28, 0x814, 0xA80, 0xCC0, 0xCC4):
            guest.put(self.gamma + offset, self.settings)
        guest.put(self.gamma + 8, self.entity)
        guest.put(own := room(0x240), *guest.words(word(self.gamma), 0x90))
        guest.put(own + 0x10C, alpha_ai.PATH)
        guest.put(self.gamma, own)
        guest.put(own := room(0x140), *guest.words(word(self.its_moves), 0x50))
        guest.put(own + 0xF4, 0x2B705C)
        guest.put(self.its_moves, own)
        self.part = room(0x1EC)
        guest.put(self.part + 8, self.entity)
        now["is"] = {self.gamma: (BOSS, GAMMA), self.its_moves: (MOVES,)}
        guest.put(self.entity + 0x16C, self.gamma)
        for offset in (0x148, 0x158):
            guest.put(self.entity + offset, self.its_moves)
        self.its_life, self.its_model, self.her_moves = room(0x60), room(0x40), room(0x400)
        self.tweaks = [0]                            # what its action names for when it is frozen: none, no action, one, and one that goes on from the same frame or doesn't
        for name, keeps in ((None, 1), (b"frozenrelax", None), (b"frozenrelax", 1), (b"frozenrelax", 0)):
            self.tweaks.append(says := room(0x80))
            guest.call(0x57CA80, says, 0x3D)
            if name:
                guest.put(its_id := room(4), guest.hash_of(b"Action"))
                uc.mem_write(text := room(0x20), name + b"\0")
                guest.call(0x57C8E8, says, its_id, text)
            if keeps is not None:
                guest.put(its_id := room(4), guest.hash_of(b"Maintain Frame"))
                guest.call(0x6BC7DC, says, its_id, keeps)
        self.target = room(0x200)
        guest.put(self.target + 0x18C, 1)

    def place_of(self, handle):
        return now["handles"].index(handle) if handle else "none"

    def do(self, what, *given):
        a, its, entity, moves = self.gamma, self.settings, self.entity, self.its_moves
        if what == "settings":
            out.append("words " + " ".join(f"{word(its + each):x}" for each in WORDS) + f" {byte(its + 0x1C0)}")
            out.append("texts " + " ".join(f"'{guest.said(its + each)}'" for each in TEXTS))
            guest.put(its + 0x16C, *given)
            guest.call(0x3E7A10, its)
            guest.call(0x3E8D84, its)
            out.append(f"read {byte(its + 0x11C)} {byte(its + 0x54)} {word(its + 0x58):x} {byte(its + 0x99)} {word(its + 0x118):x}")
            for at in (its + 0x124, its + 0x288):
                rows = " ".join(f"{word(each):x} {byte(each + 4)} {word(each + 8):x} {word(each + 12):x} {guest.said(each + 16)}" for each in (at + 8, at + 0x1C))
                out.append(f"cameras {byte(at)} {byte(at + 1)} {byte(at + 2)} {word(at + 4):x} {rows}")
        elif what == "around":
            tags, frozen, in_air, boots, x, y = given
            now["tags"][0].clear()
            now["tags"][0].update({each for i, each in enumerate(TAGS) if tags >> i & 1} | {"Gamma Ignore Super Missile Reaction"})
            now.update(boots=boots, target=self.target)
            uc.mem_write(a + 0xCCC, bytes([frozen]))
            uc.mem_write(moves + 0x81, bytes([in_air]))
            for offset, value in ((0x70, x), (0x80, y), (0x90, 0)):
                guest.put(entity + offset, value)
            guest.call(0x5C1DF4, its, entity)
            out.append(f"turns '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x5C2008, its, entity)
            out.append(f"in the air {int(uc.reg_read(guest.R[0]) == its + 0x288)}")
            guest.call(0x5AE75C, a)
            out.append(f"flies {uc.reg_read(guest.R[0])}")
            guest.call(0x5AE7A8, a)
            out.append(f"own ground {int(uc.reg_read(guest.R[0]) == a + 0xDAC)}")
        elif what == "factors":
            guest.put(0x70EBF8, given[1])
            uc.mem_write(its + 0x1C0, bytes([given[0]]))
            for whole, first in ((ORDINARY, 2), (EVOLVED, 32)):
                guest.put(whole + 0x38, *given[first:first + 30])
        elif what == "hit":
            part, fights, protected, kinds, touched, damage, held = given
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held > 1:
                guest.put(holds + 0x38 + 4 * (held - 2), handle := room(0xC))
                guest.put(handle + 8, entity)
            guest.put(entity + 0x1A0, self.colliders if part != "-" else 0)
            guest.new_name(self.row + 4, part.encode())
            guest.put(self.row + 0x18, self.body if part != "other" else self.body + 4)
            for at, value in ((a + 0xA5C, fights), (a + 0xD84, protected), (entity + 0x1C5, 0), (a + 0x48, 0)):
                uc.mem_write(at, bytes([value]))
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.body if touched else 0)
            guest.put(hit + 0x64, kinds)
            guest.call(0x3141A8, a, hit)
            out.append(f"hit {uc.reg_read(guest.R[0])} {word(hit + 4):x} {byte(a + 0x48)}")
            guest.call(0x5AE7E4, a, 0, 0, hit)
            out.append(f"held {uc.reg_read(guest.R[0])}")
        elif what == "hurts":
            part, kinds, given_one = given
            guest.put(entity + 0x1A0, self.colliders)
            guest.new_name(self.row + 4, part.encode())
            guest.put(self.row + 0x18, self.body)
            hit = room(0x80)
            guest.put(hit + 0x54, self.body if given_one else 0)
            guest.put(hit + 0x64, kinds)
            guest.call(0x396EC0, self.part, self.target, hit, 0)
        elif what == "meets":
            speed, toward_x, toward_y, up, stops = given
            guest.put(moves + 0x90, speed)
            now["stops"] = stops
            guest.put(touch := room(0x40), 0)
            guest.put(touch + 0x14, toward_x, toward_y, 0, bits(math.sqrt(max(0, 1 - real(up) ** 2))), up, 0)
            guest.call(0x2BD204, moves, touch, 0, 0)
            guest.call(0x2BD4F0, moves, touch, 0, 0)
            out.append(f"front {uc.reg_read(guest.R[0])}")
        elif what == "floors":
            now["handles"], keeps = [], now["handles"]
            super().do(what, *given)
            guest.put(a + 0xDAC, 0)
        elif what == "falls":
            guest.put(entity + 0x12C, 0)
            uc.reg_write(attack_choice.S0, given[0])
            now["random"] = [0] * 4
            guest.call(0x313A94, a)
            if "path" not in out:
                out.append("no path")
            out.append(f"ground {self.place_of(word(a + 0xDAC))}")
        elif what == "cries":
            waits, since, delta, drawn, no_sparks = given
            guest.put(a + 0xE2C, no_sparks)
            now["random"] = [drawn, 0, 0, 0, 0]
            now["tags"][0].clear()
            now["tags"][0].update({"Gamma In Lair"} if waits else ())
            guest.put(a + 0xDF4, *since)
            uc.reg_write(attack_choice.S0, delta)
            guest.call(0x313A94, a)
            out[:] = [f"cry {word(a + 0xDF4):x} {word(a + 0xDF8):x} no sparks {word(a + 0xE2C):x}"]
        elif what == "uncovered":
            calls, *numbers = given
            guest.new_name(a + 0xE08, b"Lair.goes" if calls else b"")
            guest.put(a + 0xDFC, *numbers[:2], 0)
            guest.put(block := room(0x50), 0)
            guest.put(block + 0x2C, *numbers[2:])
            guest.call(0x311068, a, block)
        elif what == "ice":
            begins, frozen, touched, starts, valve, dead, reason, on_ground, grapples, left, thaws, delta, hangs, unreached, thaws_for, chance, random_one = given
            for at, value in ((0xCEC, begins), (0xCCC, frozen), (0xCD4, on_ground), (0xCF1, reason)):
                uc.mem_write(a + at, bytes([value]))
            for at, value in ((a + 0xCC8, left), (a + 0xCD0, thaws), (self.her_moves + 0x2D0, hangs), (its + 0x1C8, unreached), (its + 0x1FC, thaws_for), (its + 0x208, chance)):
                guest.put(at, value)
            guest.put(handle := room(0xC), 0, 1, entity)
            guest.put(a + 0xD34, handle if valve else 0)
            uc.mem_write(self.its_life + 0x51, bytes([2 if dead else 0]))
            guest.put(entity + 0x12C, self.its_life)
            guest.put(self.target + 0x150, self.her_moves if grapples else 0)
            now.update(starts=starts, grapples=int(grapples == 2), target=self.target, random=[random_one])
            uc.hook_del(guest.HOOKS.pop(0x310578))   # which its step only calls here
            uc.reg_write(attack_choice.S0, delta)
            guest.call(0x310578, a, touched)
            guest.HOOKS[0x310578] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x310578, end=0x310578)
            if not any(each.startswith("thaws") for each in out):
                out.append(f"ice {byte(a + 0xCEC)} {byte(a + 0xCCC)} {byte(a + 0xCD4)} {word(a + 0xCC8):x} {word(a + 0xCD0):x}")
            out.append(f"left {len(now['random'])}")
            guest.put(entity + 0x12C, 0)
            guest.put(self.target + 0x150, 0)
            guest.put(a + 0xD34, 0)
            now["starts"] = 1
            for at in (0xCEC, 0xCCC, 0xCD4, 0xCF1):
                uc.mem_write(a + at, bytes([0]))
            guest.put(a + 0xCC8, 0)
            guest.put(a + 0xCD0, 0)
        elif what == "freezes":
            frozen, state, landing, tweak, damage, stagger, left, frozen_for, turned = given
            uc.mem_write(a + 0xCCC, bytes([frozen]))
            for at, value in ((a + 0xD10, damage), (a + 0xE0C, stagger), (a + 0xCC8, left), (its + 0x1C4, frozen_for), (entity + 0xA4, 0), (entity + 0xA8, turned), (entity + 0xAC, 0), (entity + 0xBC, 3)):
                guest.put(at, value)
            guest.put(its_state := room(0xC), 0, 0, state)
            guest.put(moves + 0x228, its_state)
            uc.mem_write(entity + 0x108, bytes([0]))
            guest.put(entity + 0x160, self.its_model)
            before = set(now["tags"][0])
            now["tags"][0].clear()
            now["tags"][0].update({"Landing"} if landing else ())
            now["tweak"] = self.tweaks[tweak]
            guest.call(0x3107FC, a)
            if state == 2 and "over to 2" in out:    # it does already
                out.remove("over to 2")
            out.append(f"frozen {byte(a + 0xCCC)} {word(a + 0xCC8):x} {word(a + 0xD10):x} {word(a + 0xE0C):x} turned {word(entity + 0xA8):x} {byte(entity + 0x108)}")
            now["tweak"] = 0
            now["tags"][0].clear()
            now["tags"][0].update(before)
            uc.mem_write(a + 0xCCC, bytes([0]))
            guest.put(a + 0xCC8, 0)
            guest.put(a + 0xD10, 0)
        elif what == "waits":
            flies, frozen, *flags = given[:6]
            for at, value in zip((0xCCC, *FLAGS, 0xCD4), (frozen, *flags, 0)):
                uc.mem_write(a + at, bytes([value]))
            guest.put(a + 0xD08, given[6])
            guest.put(a + 0xD90, bits(1.0))
            for at, value in zip((*(a + each for each in TIMES), *(its + each for each in WAITS)), given[7:30]):
                guest.put(at, value)
            in_air, x, delta, *now["random"] = given[30:]
            guest.new_name(its + 0x2F4, b"2ais")
            guest.put(self.target + 0x148, hers := room(0x100))
            uc.mem_write(hers + 0x81, bytes([in_air]))
            now["target"] = self.target
            for whom, at in ((entity, 0), (self.target, x)):
                guest.put(whom + 0x70, at)
                guest.put(whom + 0x80, 0)
                guest.put(whom + 0x90, 0)
            for part in (0x313468, 0x311AC4 if flies else 0x3135B0 if frozen else 0x313794):
                uc.reg_write(attack_choice.S0, delta)
                guest.call(part, a)
            guest.put(self.target + 0x148, 0)
            out.append("wants " + " ".join(str(byte(a + each)) for each in (*FLAGS, 0xCD4)) + "".join(f" {word(a + each):x}" for each in (0xCF4, 0xCF8, 0xCFC, 0xD00, 0xCD0, 0xD90, 0xD94, 0xD98, 0xD9C)))
            out.append(f"left {len(now['random'])}")
            uc.mem_write(a + 0xCCC, bytes([0]))
            for at in (*FLAGS, 0xCD4):
                uc.mem_write(a + at, bytes([0]))
            for at, value in zip(TIMES, (-1, -1, -1, -1, 0, 0, 0, 0, 0, 1, 0, 0)):
                guest.put(a + at, bits(value))
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield "settings", a((0, 30, 0xFFFFFFFF)), bits(rng.uniform(0, 3)), bits(rng.uniform(0, 3))
    for _ in range(12):
        x, y = rng.uniform(-300, 300), rng.uniform(300, 900)
        flies = a((0, 1, 1))
        yield "around", flies | rng.randrange(16) << 1 & a((0, 0x1F, 0x1C)), a((0, 0, 1)), a((0, 1)), a((0, 1)), bits(x), bits(y)
        yield "factors", a((0, 1)), bits(a((1, 1, 0.5))), *(bits(rng.uniform(0, 3)) for _ in range(60))
        for _ in range(8):
            kinds = a((1 << rng.randrange(25), 1 << rng.randrange(9) | 1 << rng.randrange(9), 2, 0x402, 4, 8, 0x10, 0x1000001)) | a((0, 0, 0, 0x80, 0x8080, 0x4080, 0x2080))
            yield "hit", a(("core", "core", "core", "mouth", "neck", "chin", "back", "shell", "other", "-")), a((0, 1, 1)), a((0, 0, 1)), kinds, a((0, 1, 1, 1)), bits(rng.uniform(1, 200)), a((0, 1, 2, 3))
        yield "hurts", a(("electricdischarge", "electricdischargetargeted", "core")), a((0, 1, 1 << 20)), a((0, 1, 1))
        for _ in range(4):
            yield "meets", bits(a((0, rng.uniform(-900, 900)))), bits(a((0, rng.uniform(-1, 1)))), bits(a((0, rng.uniform(-1, 1), rng.uniform(-1, 0)))), bits(a((rng.uniform(-1, 1), rng.uniform(0.9, 1), 1))), a((0, 1))
        for _ in range(6):
            time = lambda: bits(a((-1, 0, rng.uniform(0, 0.03), rng.uniform(0, 9))))                 # noqa: E731
            pairs = [bits(each) for _ in range(4) for each in sorted((rng.uniform(1, 9), rng.uniform(1, 9)))]
            yield ("waits", a((0, 0, 1)), a((0, 1)), *(a((0, 0, 0, 1)) for _ in range(4)), a((0, 0, 1, 3)), *(time() for _ in range(4)), bits(a((0, 0, 2))), bits(a((0, 60))), bits(a((0, 1.9, 2.1))), bits(a((0, 1.9, 2.1))),
                   bits(a((0, 1.9, 2.1))), bits(a((1, 0.5, 1.8))), bits(a((0, 0.01, rng.uniform(0, 1)))), bits(a((0, 0.3, 1))), *pairs, bits(50), bits(0.5), bits(0.56), a((0, 1)), bits(rng.uniform(-900, 900)), bits(1 / 60),
                   rng.randrange(1 << 31), rng.randrange(1 << 31))
        for _ in range(8):
            little = lambda: bits(a((0, 0, rng.uniform(0, 0.05), rng.uniform(0, 20))))               # noqa: E731
            yield ("ice", a((0, 0, 0, 1)), a((0, 1, 1, 1)), a((0, 0, 1)), a((0, 1, 1)), a((0, 0, 0, 1)), a((0, 0, 0, 1)), a((0, 0, 1, 2)), a((0, 0, 1)), a((0, 1, 2, 2)), little(), little(), bits(a((0, 1 / 60, 1 / 30))),
                   bits(a((0, 4.9, 5, 5.1, 9))), bits(5), bits(a((3, 0.5))), bits(a((0.33, 0, 1))), rng.randrange(1 << 31))
        for _ in range(3):
            yield "freezes", a((0, 1)), a((1, 2, 2, 2, 3)), a((0, 0, 1)), rng.randrange(5), *(bits(rng.uniform(0, 99)) for _ in range(3)), bits(a((20, 10))), bits(a((0, 1.5707964, -1.5707964, 0.3, -0.3)))
        floors = [value for _ in range(a((0, 1, 2))) for value in (rng.uniform(-300, 300), rng.uniform(-2300, -300), rng.uniform(200, 500))]
        circles = [floors[i:i + 3] for i in range(0, len(floors), 3)]
        tops = [at[1] + math.sqrt(at[2] ** 2 - (x - at[0]) ** 2) for at in circles if abs(x - at[0]) < at[2]]
        if any(abs(abs(x - at[0]) - at[2]) < 0.5 or at[1] - at[2] < y - 2000 < at[1] + at[2] for at in circles) or any(each > y - 1 for each in tops) or len(tops) == 2 and abs(tops[0] - tops[1]) < 1:
            continue
        yield "floors", *map(bits, floors)
        yield "falls", bits(1 / 60)
        yield "falls", bits(1 / 60)
        for _ in range(4):
            yield "cries", a((0, 1, 1, 1)), (bits(a((-1, 0, rng.uniform(0, 8)))), bits(a((-1, 4, rng.uniform(0, 8))))), bits(a((0, 1 / 60, 1))), rng.randrange(1 << 31), bits(a((0, -0.01, 0.01, 0.3)))
            x, y = rng.uniform(-9000, 9000), rng.uniform(-9000, 9000)
            aside = lambda: a((0, 0, 0, 0.05, -0.09, 0.1, 0.11, -0.2, 100, float("nan") if rng.random() < 0.2 else 0))         # noqa: E731
            yield "uncovered", a((0, 1, 1, 1)), bits(x), bits(y), bits(x + aside()), bits(y + aside())


def flat(line):
    return [each for some in line for each in (some if isinstance(some, tuple) else (some,))]


def main():
    rng = random.Random("gamma_ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in flat(line)), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(100):
        theirs = Original()
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each[:5] if each[:3] == "hit" else each[:15] if each[:5] == "wants" else each for each in wanted if line[0] != "settings")
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("calls Lair.goes", "hit 0", "hit 1", "hit 7", "turns ''", "turns 'turn180'", "turns 'turn180back'", "turns 'frozenturn180'", "turns 'frozenturn180back'", "in the air 0", "in the air 1", "flies 0", "flies 1", "own ground 1",
                 "left 1", "left 2", "wants 1 0 0 0 0", "wants 0 1 0 0 0", "wants 0 0 1 0 0", "wants 0 0 0 1 1", "plays unfreezefailini 0", "plays unfreeze 0", "plays unfreezefloor 0", "thaws 0", "thaws 1", "plays fallinit 1", "plays frozenrelax 2", "plays frozenrelax 6", "over to 2",
                 "plays falldown 8", "plays fallfront 8", "plays fallinitdown 8", "plays fallinitfront 8", "front 0", "front 1", "path", "no path", "ground 0"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['hit 0']} hits that may hurt, {found['hit 7']} that can't, {found['path']} times other ground")


if __name__ == "__main__":
    main()
