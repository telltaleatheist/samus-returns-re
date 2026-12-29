#!/usr/bin/env python3
"""The autracks, ours (src/game/world/autrack_ai.h) against the original's: the settings (0x40FFE4, 0x40F8F0) and that the AI has its shot (0x355F54), whether the shot may begin (0x5BEF80 with
0x5BF00C), its begin, steps and end (0x3C5050, 0x3C4868, 0x3C4818) with all that these call of the attack's own (0x3C4234, 0x3C42CC, 0x3C41A8, 0x3C43F8, 0x3C3DA0, 0x3C45D0), whether its
box is on the screen (0x1BE718 with 0 to 3), what comes of striking it for its shot (0x5C4C70, 0x5C4C9C, 0x5C95DC), a hit on the black one (0x3C3D7C) and whether it goes by its own speed (0x5B4320). Numbers are drawn; NaN are among
them where no wall is looked for.

Stood in for: what `attack_choice` and `gullugg_dive` name, sounds (0x593378, 0x5933E0, 0x20EEBC, 0x19BC68), effects (effects_noted.py) and those that it carries (0x26A488, 0x1C5C40), a line
through the level's walls (0x20B438: one round wall, by the test's own reckoning, so the length of the line that ends at it is compared to a twentieth), the script (0x20F0F0: that it is told, which
ours isn't asked for here), where a point is on the screen (0x1D9BD0), the muzzle's joint (0x19DFBC), the animation (0x1E1F48, 0x351C10, 0x1E1FF8, 0x5B353C, 0x5B2808), the shot's damage
(0x3D2264) and her life. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import gullugg_dive  # noqa: E402
from gullugg_dive import NAN, PRESET, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

arm = guest.arm
SPACE, SHOT_SETTINGS, SHOT, AI, SETTINGS = 0x7000, 0x782D1C, 0x782C90, 0x782DA8, 0x782E34
NAMES = {0x707DE4: b"analogrelax", 0x707DE8: b"analogshot", 0x708014: b"close", 0x708354: b"FullBody", 0x70815C: b"DC_Shot", 0x724930: b"fDamageAutrackShot", 0x724E94: b"fDamageAutrackShot", 0x724748: b"fDamageAutrackShot", 0x724934: b"actors/characters/autrack/fx/explosion.bcptl",
         0x724938: b"actors/autrack/autrack_loop.wav"}
EFFECTS = ("lasertarget", "charge", "maxcharge", "laser")
SCALES, UNSEEN, FADES = 0x5A3050, 0x5A3054, 0x5A3058   # places that nothing here runs: what a carried effect is told
DAMAGE = bits(50)
found = collections.Counter()
floats = lambda count: [uc.reg_read(arm.UC_ARM_REG_S0 + i) for i in range(count)]   # noqa: E731
said = lambda i: guest.said(guest.arg(i))                                          # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def gives(value):
    uc.reg_write(arm.UC_ARM_REG_S0, value)
    return 0


def sounds():
    file, stack = said(3), guest.words(uc.reg_read(arm.UC_ARM_REG_SP), 6)
    say(f"sound {file} " + " ".join(f"{each:x}" for each in floats(5)) + f" {stack[1]} {stack[2]}")
    guest.put(its := room(8), 1, 77)
    guest.put(guest.arg(0), its, 77)
    return guest.arg(0)


def stops():
    handle = guest.arg(1)
    say(f"stops 8 " + " ".join(f"{each:x}" for each in floats(2)))
    guest.put(word(handle), 0, 0)
    return 0


def pitch():
    now["pitch"] = floats(1)[0]
    return 0


def meets_wall():
    """Whether a line comes to a round wall, and where first. One that begins in it goes on, as in the game's own; and none counts that only just does or doesn't."""
    layers, line, listener = guest.arg(1), [real(each) for each in guest.words(guest.arg(2), 6)], guest.arg(3)
    if guest.arg(0) != SPACE or layers != 9:
        raise SystemExit("the way through the level is asked for otherwise")
    x, y, to_x, to_y, along, up = line
    if abs(to_x - x - along) + abs(to_y - y - up) > 0.01:
        raise SystemExit("a line with another way than from its one end to the other")
    wall_x, wall_y, radius = now["wall"]
    if not layers & now["wall on"]:
        return 0
    length = math.hypot(along, up) or 1
    nearest = ((wall_x - x) * along + (wall_y - y) * up) / length
    share = max(0, min(length, nearest)) / length
    off = math.hypot(x + share * along - wall_x, y + share * up - wall_y)
    begins = math.hypot(x - wall_x, y - wall_y)
    now["close"] |= min(abs(off - radius), abs(begins - radius)) < 0.05
    if not off < radius < begins:
        return 0
    if listener:
        comes = (nearest - math.sqrt(max(0, radius * radius - math.hypot(x + nearest / length * along - wall_x, y + nearest / length * up - wall_y) ** 2))) / length
        guest.put(listener + 0xC, bits(x + comes * along), bits(y + comes * up), 0)
        now["met"] = True
    return 1


def on_screen():
    for i in range(2):
        value = real(bits(real(word(guest.arg(1) + 4 * i)) - real(now["corner"][i])))
        guest.put(guest.arg(2 + i), 0 if math.isnan(value) else max(-1 << 31, min(int(value), (1 << 31) - 1)) & 0xFFFFFFFF)
    return 1


def muzzle():
    if now["muzzle"] is None or said(1) != "DC_Shot":
        return 0
    guest.put(guest.arg(2), *now["muzzle"])
    return 1


def enable():
    if guest.arg(2) and guest.arg(3):
        raise SystemExit("an effect that it carries begins again")
    now["effects"][said(1)] = guest.arg(2)
    return 0


def told():
    if guest.text_at(guest.arg(1)).decode() != "OnAnalogAimingLaserCreated":
        raise SystemExit("the script is told something else")
    now["told"] += 1
    return 0


def places():
    if guest.arg(1):
        raise SystemExit("the animation tells of its events")
    now["set"] = floats(1)[0]
    return 0


def fades():
    now["shot"] = [*floats(3)]
    now["shot off"] = guest.arg(2)
    now["effects"][next(name for name, at in now["carried"].items() if at == guest.arg(0))] = guest.arg(1)
    return 0


def plays():
    if floats(1)[0] != bits(-1):
        raise SystemExit("an action starts in another time than its own")
    return say(f"plays {said(1)} {guest.arg(2):x} {guest.arg(3)}", 1)


def hurts():
    hit = guest.arg(1)
    w = lambda at, count: " ".join(f"{each:x}" for each in guest.words(hit + at, count))   # noqa: E731
    say(f"hurts {w(4, 1)} {int(word(hit + 8) == now['own'])} '{guest.said(hit + 0x68)}' {w(0x64, 1)} {w(0x24, 1)} {byte(hit + 0xD)} {w(0x28, 11)}")
    return 0


def damage():
    if guest.text_at(guest.arg(0)).decode() != "fDamageAutrackShot":
        raise SystemExit("another damage is asked for")
    return gives(DAMAGE)


LIFE_HIT = 0x5A305C
STANDS = {0x593378: sounds, 0x5933E0: stops, 0x20EEBC: lambda: say(f"stops {said(1)} {floats(1)[0]:x}"), 0x19BC68: pitch, 0x20B438: meets_wall, 0x1D9BD0: on_screen, 0x19DFBC: muzzle,
          0x1C5C40: enable, 0x26A488: lambda: now["carried"][said(1)], 0x20F0F0: told, 0x1E1F48: lambda: now.__setitem__("held", guest.arg(1)) or 0, 0x351C10: places, 0x1E1FF8: plays,
          0x5B353C: lambda: gives(now["seconds"]), 0x5B2808: lambda: now["flies"], 0x3D2264: damage, 0x1A5654: lambda: now["player"], LIFE_HIT: hurts,
          SCALES: lambda: now["scales"].__setitem__(guest.arg(0), guest.words(guest.arg(1), 3)) or 0, UNSEEN: lambda: now.__setitem__("unseen", guest.arg(1)) or 0, FADES: fades}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
for each in (0x103580, 0x1BE718, 0x1D9E7C, 0x522F78, 0x1FE2CC, 0x2551E0, 0x20EE90):   # the original's own
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
        guest.CALLED.pop(each)
effects_noted.listen()


class Original(gullugg_dive.Original):
    def __init__(self, black, *numbers):
        super().__init__()
        out.clear()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for each in (0x724908, 0x724910, 0x724914):      # sounds' names that it makes when it first needs them
            guest.put(each, 0)
        guest.put(PRESET + 8, 0x390094)
        guest.put(0x76F218, room(4))                     # what fires effects is there
        self.settings = its = room(0x2A0)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x128)))
        uc.mem_write(its + 0x99, b"\1")                  # as 0x40FFE4 has these two
        uc.mem_write(its + 0x115, b"\1")
        guest.put(its, 0x6DF528 if black else 0x6DCC54)
        self.shot_settings = its + 0x128
        guest.call(0x438390, self.shot_settings)
        guest.call(0x40F8CC, its)
        guest.put(its + 0x26C, *numbers)
        self.text(its + 0x28C, "fDamageAutrackShot")
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        guest.put(self.ai, 0x6D8FB4 if black else 0x6D2F80)
        big = room(0x940)                                # that of an autrack is greater
        uc.mem_write(big, bytes(uc.mem_read(self.ai, 0x8D8)))
        self.ai, self.shot = big, big + 0x8E0
        guest.call(0x3C51BC, self.shot)
        for offset, each in ((0x3C, b"lasertarget"), (0x44, b"charge"), (0x48, b"maxcharge"), (0x4C, b"laser")):   # what its fields begin with (0x3C470C)
            guest.new_name(self.shot + offset, each)
        guest.put(self.shot + 8, self.entity)
        now["is"] = {self.shot_settings: (SHOT_SETTINGS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674, 0x78B570), self.shot: (SHOT, 0x77B898), its: (SETTINGS, 0x78C05C, 0x7837D0)}
        now["player"], now["own"] = self.hers, self.entity
        guest.call(0x40F8F0, its)
        guest.call(0x355F54, self.ai, its, 0)
        guest.put(self.shot + 8, self.entity)
        self.model, self.life_part, self.fx, self.script, self.box, self.her_moves = room(0x40), room(0x60), room(0x40), room(0x40), room(0x90), room(0x250)
        self.shown = room(0x100)
        guest.put(self.model + 0x30, self.shown)
        guest.put(self.life_part, table := room(0x100))
        guest.put(table + 0x8C, LIFE_HIT)
        guest.put(self.her_moves + 0x240, self.box)
        guest.put(table := room(0x100), 0)
        for offset, at in ((0x10, SCALES), (0x44, UNSEEN), (0x48, FADES)):
            guest.put(table + offset, at)
        now["carried"] = {each: room(0x60) for each in EFFECTS}
        for each in now["carried"].values():
            guest.put(each, table)
        now["scales"] = {each: [bits(1)] * 3 for each in now["carried"].values()}
        now["effects"], now["told"], now["held"] = dict.fromkeys(EFFECTS, None), 0, 0

    def begun(self):
        its, ai, shot = self.shot_settings, self.ai, self.shot
        w = lambda at, *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        own = self.settings
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}",
                "numbers " + w(its, 0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x84, 0x88, 0x8C, 0x90, 0x94, 0x98, 0x9C, 0xA0, 0xCC) + f" '{self.words_of(its + 0xA4)}'",
                "preset " + w(preset, 0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C)
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == shot)} {int(word(shot + 0xC) == its)} {int(word(shot + 0x10) == its)} {byte(own + 0x54)}{byte(own + 0x8C)}{byte(own + 0x115)}{byte(own + 0x99)}"]

    def words_of(self, at):
        return guest.text_at(word(at)).decode() if word(at) else ""

    def do(self, what, *given):
        entity, hers, shot = self.entity, self.hers, self.shot
        answer = lambda: uc.reg_read(guest.R[0]) & 0xFF   # noqa: E731
        if what == "around":
            how, now["seconds"], drift, *rest = given
            here, angles, joint, there, box, now["corner"], size = rest[:3], rest[3:6], rest[6:18], rest[18:21], rest[21:25], rest[25:27], rest[27:]
            for offset in range(0x128, 0x1BC, 4):
                guest.put(entity + offset, 0)
                guest.put(hers + offset, 0)
            guest.put(entity + 0x60, self.level)
            guest.put(self.level + 0x4D8, SPACE)
            guest.put(entity + 0x16C, self.ai)
            guest.put(entity + 0x15C, self.animations[0])
            guest.put(entity + 0x160, self.model)
            guest.put(entity + 0x194, self.fx if how & 1 else 0)
            guest.put(entity + 0x140, self.script)
            guest.put(entity + 0x148, self.moves if how & 2 else 0)
            guest.put(hers + 0x14C, self.her_moves)
            guest.put(hers + 0x12C, self.life_part if how & 4 else 0)
            now["muzzle"] = joint if how & 8 else None
            if not how & 16:
                now["seconds"] = 0
            uc.mem_write(self.shown + 0xEC, bytes([how >> 7 & 1]))
            now["flies"] = how >> 5 & 1
            guest.put(0x70EBF8, bits(0.3) if how & 64 else bits(1))
            guest.put(entity + 0x11C, drift)
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
            guest.put(entity + 0xA4, *angles)
            guest.put(entity + 0xBC, 3)
            guest.put(self.box + 0x78, *box)
            guest.put(entity + 0xCC, *size[:2])
            guest.put(entity + 0xD8, size[2])
        elif what == "wall":
            now["wall on"], now["wall"] = given[0], [real(each) for each in given[1:]]
        elif what == "may":
            its = room(0x84)                             # that all attacks ask for is asked in vain
            now["target"] = self.hers
            uc.mem_write(self.ai + 0x1A0, b"\1")
            guest.put(self.ai + 0x7F4, bits(5))          # it is on the screen for so long
            guest.call(0x2EC3FC, its)
            guest.put(shot + 0xC, its)
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, self.ai + 0x1DC)
            guest.call(0x5BEF80, shot, asked, 0)
            out.append(f"may {answer()}")
            guest.put(shot + 0xC, self.shot_settings)
        elif what == "screen":
            answers = []
            for mode in (0, 1, 3, 2):
                guest.call(0x1BE718, entity, mode)
                answers.append(answer())
            out.append("stands {} partly {} mostly {} all {}".format(*answers))
        elif what == "struck":
            hit = room(0x80)
            guest.new_name(hit + 0x68, given[0].strip("-").encode())
            guest.put(self.settings + 0xCC, given[1])
            table = word(self.settings)
            answers = []
            for of in (0, hit):
                guest.call(word(table + 0x3C), self.settings, entity, 0, of)
                answers.append(answer())
            guest.call(word(table + 0x40), self.settings, hit)
            out.append("struck {} {} reaction {}".format(*answers, answer()))
        elif what == "met":
            uc.mem_write(entity + 0x1C5, bytes(given[:1]))
            uc.mem_write(self.ai + 0x21C, bytes(given[1:]))
            guest.call(0x3C3D7C, self.ai, room(0x80))
            out.append(f"answers {answer()} sleeps {byte(entity + 0x1C5)} {byte(self.ai + 0x21C)}")
            uc.mem_write(entity + 0x1C5, b"\0")
        elif what == "goes":
            guest.call(0x5B4320, self.ai)
            out.append(f"goes {answer()}")
        else:
            now["shot"], now["unseen"], now["set"], now["pitch"], now["met"] = None, 1, None, None, False
            if what == "step":
                guest.call(0x101001, given[0])
                uc.reg_write(arm.UC_ARM_REG_S0, given[1])
            guest.call({"begins": 0x3C5050, "ends": 0x3C4818, "step": 0x3C4868}[what], shot)
            out.extend(effects_noted.said())
            w = lambda at, *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
            heard = [int(word(shot + at) != 0 and word(word(shot + at)) != 0) for at in (0x50, 0x58)]
            if now["set"] is not None and now["set"] != word(shot + 0x38):
                raise SystemExit("the animation is put somewhere else")
            line = (f"phase {w(shot, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34, 0x38)} {int(word(shot + 0x40) == now['carried']['lasertarget'])} {heard[0]} {heard[1]} held {now['held']} "
                    f"set {int(now['set'] is not None and now['seconds'] != 0)} on " + " ".join(str(now["effects"][each] or 0) for each in EFFECTS))
            out.append(line + (f" pitch {now['pitch']:x}" if now["pitch"] is not None and heard[0] else ""))
            scale = lambda each: " ".join(f"{n:x}" for n in now["scales"][now["carried"][each]])   # noqa: E731
            out.append("line " + scale("lasertarget"))
            out.append("shot " + scale("laser") + (" " + " ".join(f"{now['shot'][i]:x}" for i in (0, 1, 2)) + f" {now['shot off']} {now['unseen']}" if now["shot"] else ""))
        done = out[:]
        out.clear()
        return done


def alike(wanted, got):
    """All but how long the line is that ends at a wall: that may be a twentieth off."""
    if len(wanted) != len(got):
        return False
    for one, other in zip(wanted, got):
        if one == other:
            continue
        ours, theirs = one.split(), other.split()
        if ours[0] != "line" or theirs[0] != "line" or ours[2:] != theirs[2:] or abs(real(int(ours[1], 16)) - real(int(theirs[1], 16))) > 0.05:
            return False
    return True


def main():
    rng = random.Random("autrack")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return answer

    def requests(black):
        for _ in range(6):
            yield "struck", a(("-", "fDamageAutrackShot", "fDamageAutrackDefault")), rng.randrange(6)
        odd = rng.random() < 0.2                         # with numbers that are none
        f = lambda value, chance=0.1: NAN if odd and rng.random() < chance else bits(value)     # noqa: E731
        here, seconds, angle = (u(-3000, 3000), u(-3000, 3000), a((0, 0, 7))), a((2.0, 1.3, 4)), a((0, 0, u(-3, 3), 9))
        side, upright = a((math.pi / 2, -math.pi / 2, 0)), a((0, 0, u(-1, 1)))
        there = [here[0] + u(-250, 250), here[1] + u(-250, 250), 0]
        corner = [here[0] - 200, here[1] - 120]
        wall = lambda: ("wall", a((1, 8, 9, 2)), bits(here[0] + u(-200, 200)), bits(here[1] + u(-200, 200)), bits(u(1, 40)))   # noqa: E731
        most = lambda bit, chance: bit if rng.random() < chance else 0                     # noqa: E731

        def around():
            joint = [f(u(-1, 1), 0.02) if i % 4 < 3 else f(here[i // 4] + u(-20, 20) if i < 8 else a((0, 5)), 0) for i in range(12)]
            how = sum(drawn_how(most))
            box = [there[0] - 20, there[1] - a((0, 0, 40, 80)), there[0] + 20, there[1] + a((90, 140))]
            return ("around", how, bits(seconds), bits(a((1, 0.3))), *map(bits, here), f(upright), f(side), f(0), *joint, *map(bits, there), *map(bits, box), *map(bits, corner), bits(a((60, 130))),
                    bits(a((60, 130))), bits(a((0, 30))))

        yield wall()
        yield around()
        yield ("goes",)
        if black:
            yield "met", a((0, 1)), a((0, 1))
        for _ in range(a((1, 2))):
            for _ in range(3):
                yield around()
                yield ("screen",)
                if not odd:
                    yield ("may",)
            yield ("begins",)
            for _ in range(a((20, 60, 90))):
                if rng.random() < 0.2:
                    there = [there[0] + u(-30, 30), there[1] + u(-30, 30), 0] if rng.random() < 0.9 else [here[0] + u(-500, 500), here[1] + u(-300, 300), 0]
                    if rng.random() < 0.3:
                        corner = [here[0] - 200 + a((0, 0, 170, -170, 230, 600)), here[1] - 120 + a((0, 0, 100, -130, 300))]
                    yield around()
                    yield ("screen",)
                if rng.random() < 0.08:
                    yield wall() if rng.random() < 0.5 else ("wall", 9, bits(there[0] + u(-40, 40)), bits(there[1] + u(0, 110)), bits(u(15, 45)))      # or one close to her
                yield "step", rng.randrange(1, 1 << 31), f(a((1 / 30, 1 / 30, 1 / 60, 0.1)), 0.02)
            if rng.random() < 0.8:
                yield ("ends",)

    def drawn_how(most):
        return 1, most(2, 0.5), most(4, 0.95), most(8, 0.95), most(16, 0.95), most(32, 0.5), most(64, 0.15), most(128, 0.05)

    count = left_out = 0
    now["close"] = False
    for creature in range(150):
        black = rng.random() < 0.3
        numbers = [bits(each) for each in (a((1.3, 6, u(0.5, 9))), a((0.5, 3)), a((3, 0.5, 0.2, 0.8)), a((2, 0.4)), a((10, 0.5)), a((0.4, 0.1)), a((0.18, 0.05)), a((100, 30)))]
        theirs = Original(black, *numbers)
        wanted, got = theirs.begun(), send("new", int(black), *numbers)
        if wanted != got:
            raise SystemExit(f"new:\n  original {wanted}\n  ours     {got}")
        for line in requests(black):
            now["close"] = False
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each.split()[0] + " " + each.split()[1] for each in wanted if each.split()[0] in ("plays", "sound", "may", "goes", "stops", "fired")])
            found.update([line[0] + " " + " ".join(wanted[0].split()[1:])] if line[0] in ("screen", "struck") else [])
            if line[0] == "step":
                found["a line to a wall"] += now["met"]
                found["hurts"] += any(each.startswith("hurts") for each in wanted)
            if now["close"]:
                left_out += 1                            # a line nearly touches the wall, which the test's own reckoning can't tell; what follows goes by it
                break
            if not alike(wanted, got):
                raise SystemExit(f"creature {creature}, request {count}: {line}\n  original {wanted}\n  ours     {got}")
    if left_out > 40:
        raise SystemExit(f"{left_out} left out")
    for case in ("may 0", "may 1", "goes 0", "goes 1", "plays analogrelax", "plays analogshot", "plays close", "sound actors/autrack/autrack_loop.wav", "sound actors/autrack/autrack_move_loop.wav",
                 "sound actors/autrack/autrack_shoot_01.wav", "sound actors/autrack/autrack_shoot_02.wav", "stops 8", "hurts", "a line to a wall", "fired actors/characters/autrack/fx/explosion.bcptl"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['step']} steps, {found['hurts']} shots, {found['plays close']} times closed, {found['a line to a wall']} lines to a wall; {left_out} left out")


if __name__ == "__main__":
    main()
