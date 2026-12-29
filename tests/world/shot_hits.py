#!/usr/bin/env python3
"""What is seen where the shots of the beams hit, ours (src/game/combat/shot_hits.h) against the original's: how the hits of all five beams look (0x11B3CC, 0x133A38), the
chance that each of the thirty draws (0x1147C0), a hit that begins (0x547920, 0x548ABC, 0x54800C, 0x274374, 0x5A8624), and in the step of all shots (0x273E94) the pictures
that it is at that time (0x2A77BC, 0x2A7618, 0x24A038, whether an animation moves the camera: 0x2EA4DC), what each list is handed, and the effect that others are
instead, by the arguments of 0x1A058C. All bit by bit.

First hits with drawn places and angles, more of them than there is room for; then what Samus's shots do to walls, creatures and things, as in shots.py. Stood in for: what
shots.py and shot_pictures.py name, the game's camera (0x1802CC) and the effects themselves. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess

import effects_noted
import shot_pictures
import shots
from shots import bits, byte, floats, guest, space, uc, word, words

BEAMS, LOOKS, MOST, HIT, LOOK = 5, 4, 30, 0x2C, 0x68
TABLES = (0x14224, 0x25C04), (0x1CF14, 0x26424)                # what is shown, how it looks: the burst and its glow
COUNTER = shots.found
name_now, camera = b"", 0


def takes_name():
    global name_now
    name_now = guest.text_at(guest.arg(1))
    return guest.arg(0)


def gives_name():
    guest.new_name(guest.arg(0), name_now)
    return guest.arg(0)


def instead(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    if its:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


shots.with_life()
effects_noted.listen()
instead(0x547920, None)
instead(0x1802CC, lambda: camera)


class Original(shot_pictures.Original):
    def __init__(self, walls, cameras):
        for at in (0x11B3CC, 0x1147C0):                        # which making the shots calls: here they are a step
            instead(at, lambda: 0)
        super().__init__(walls, cameras)
        guest.put(0x76F31C, self.shots)

    def tables(self):
        for shown, looks in TABLES:
            for i in range(BEAMS * LOOKS):
                yield word(self.shots + shown + 4 * i), self.shots + looks + LOOK * i

    def do(self, what, which, a, b, more):
        global camera
        if what == "X":
            for at in (0x11B3CC, 0x1147C0):
                instead(at, None)
            named = guest.CALLED.get(0x1B2D94), guest.CALLED.get(0x1D0DD4)
            instead(0x1B2D94, takes_name), instead(0x1D0DD4, gives_name)
            for _ in range(2 * BEAMS * LOOKS):
                held = self.room(0xF0)
                guest.call(0x1733DC, held, 0)
                guest.call(0x174B44, word(held + 0xE8))
                guest.put(word(held + 0xEC) + 0x24C, 0x3F800000, 0x3F800000)   # which it leaves as the memory was, for the one that never has a picture
                shot_pictures.ready.append(held)
            guest.call(0x101000 | 1, 1)
            hits = word(self.shots + 0x18)
            for i in range(MOST):
                guest.call(0x1147C0, hits + HIT * i)
            guest.call(0x11B3CC, self.shots)
            shot_pictures.ready.clear()
            instead(0x1B2D94, named[0]), instead(0x1D0DD4, named[1])
            self.hits, lines = hits, []
            for held, look in self.tables():
                lines.append("look" + bits(*words(look, 5), byte(look + 0x14)) + " " + guest.text_at(word(word(look + 0x1C))).decode() + bits(*words(look + 0x20, 18), int(held != 0)))
                lines += self.item_lines(held) if held else []
            return lines + ["chance" + bits(*words(hits + HIT * i + 0x1C, 2)) for i in range(MOST)]
        if what == "Y":
            for i, each in enumerate(struct.unpack("<6I", more)):
                uc.reg_write(guest.arm.UC_ARM_REG_S0 + i, each)
            guest.call(0x274374, self.shots, a, 0, b)
            return None
        if what == "Z":
            camera = self.room(0x50) if a else 0
            if a in (1, 2):
                guest.put(camera + 0x44, node := self.room(8))
                guest.put(node, controller := self.room(0x20))
                guest.put(controller + 0x10, text := self.room(0x10))
                uc.mem_write(text, b"ANIMATED" if a == 2 else b"PLAYER")
                guest.new_name(0x707E2C, b"ANIMATED")
            return None
        lines = super().do(what, which, a, b, more)
        if what == "T" and hasattr(self, "hits"):
            for line in (fired := effects_noted.said()):
                COUNTER["effect", line.split()[1].split("/")[-1]] += 1
            lines += fired
            for at in range(self.hits, self.hits + HIT * MOST, HIT):
                if byte(at + 0x18):
                    COUNTER["seen", ("plain", "charged", "of the Beam Burst", "no harm")[byte(at + 0x29)]] += 1
                    lines.append("hit" + bits(*words(at, 6), byte(at + 0x19), *words(at + 0x1C, 3), byte(at + 0x28), byte(at + 0x29)))
            for held, _ in self.tables():
                if held:
                    item = word(held + 0xEC)
                    lines.append("given" + bits(byte(held + 0xE1), word(item + 0x218)))
                    lines += ["picture" + self.picture(word(item + 0x214) + 0x24 * i) for i in range(word(item + 0x218))]
        return lines


space.Original = Original


def drawn(rng):
    both = shots.walls(rng, (9000, 0, 1, 1))
    both.do("X")
    for i in range(700):
        if i % 50 == 0:
            both.do("Z", a=i // 50 % 4)
        for _ in range(rng.choice((0, 0, 1, 1, 2)) if i % 100 < 80 else 9):
            both.do("Y", a=rng.randrange(BEAMS), b=rng.randrange(LOOKS), more=floats(*(rng.uniform(-9000, 9000) for _ in range(2)), rng.choice((0, 5)),
                                                                                 *(rng.choice((0, rng.uniform(-3, 3))) for _ in range(2)), rng.choice((0, 1.5707964, 3.1415927, -3, 6.2831855, rng.uniform(-7, 7)))))
        both.do("T", more=floats(rng.choice((1 / 60, 1 / 30, 0.002, 0.07))))


def shot(rng):
    for turn in range(12):
        both = shots.walls(rng, *((150 + 120 * i, 0, 40, 200) for i in range(5)))
        space.now = both.original
        for at, text in {0x758358: b"None", 0x7083AC: b"gamma", 0x708FC4: b"zeta", 0x7089BC: b"omega", 0x708B40: b"queen", 0x7088BC: b"metroid", 0x707DAC: b"alpha", 0x707DB0: b"alphaevolved",
                         0x707DB4: b"alphanewborn", 0x7083B0: b"gammaevolved", 0x708FC8: b"zetaevolved", 0x7089C0: b"omegaevolved"}.items():
            guest.new_name(at, text)
        both.do("X")
        for i in range(3):
            both.do("l", i, 0x81)
        shots.shooter(both, (0, 0, 0))
        for _ in range(12):
            for i in range(3):
                how = rng.choice((shots.CHARACTER, shots.CHARACTER, shots.THING, 0)) | rng.choice((0, 0, 0, shots.DEAD, shots.DEAD | shots.HAS_AI, shots.HAS_AI, shots.GOING))
                both.do("W", i, shots.ENTITYS)
                both.do("L", i, how, 1 if how & 3 else 6, struct.pack("<2I", 0xFFFFFFFF, rng.choice((1, 2, 7, 8, 9, 12, 0))))
            for _ in range(2):
                both.do("F", 0, beam := rng.randrange(BEAMS), rng.choice((0, shots.THREE, shots.CHARGED)), floats(0, rng.uniform(-90, 90), 0, *rng.choice(((1, 0, 0), (0.8, 0.1, 0), (0.8, -0.2, 0))), 0, 0, 0))
                for i in both.original.flying()[-1:]:
                    both.do("Q", i, (1, 2, 0x2000, 0x8000, 0x4000)[beam], more=floats(3, 1, 10, 4, 5))
            for _ in range(30):
                both.do("T", more=floats(1 / 60))


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    rng = random.Random("shot hits")
    drawn(rng)
    shot(rng)
    kinds = [COUNTER["seen", each] for each in ("plain", "charged", "of the Beam Burst", "no harm")] + [COUNTER["hurt", f"answers {each}"] for each in (0, 1, 2, 7, 8, 9, 12)]
    if min(kinds) < 10:
        raise SystemExit(f"hardly any of a kind: {COUNTER}")
    print("; ".join(f"{a} {b}: {n}" for (a, b), n in sorted(COUNTER.items())))
