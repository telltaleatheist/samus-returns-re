#!/usr/bin/env python3
"""The wallfires and the shield of the black ones, ours (src/game/world/wallfire_ai.h, robot_ai.h, enemy_shield_component.h, src/game/behavior/wallfire_behaviors.h) against the
original's: the attack's settings (0x442360) and that the AI has it (0x3E4DF0 with 0x38C0CC), whether there is room for the long flame (0x3E4C0C), the attack's begin, steps, event and
end (0x38C00C, 0x38BEA0, 0x38BE30, 0x38BE80, 0x5A4AB8), what comes of a hit (0x320D34, of the black one 0x42D3BC), of having hurt someone and of being run into (0x32096C, 0x3E4B94
with 0x320AC0, 0x3209B0), what its fire's hits are (0x4220FC), how long it waits for the next (0x28BE74), whether an action plays (0x28F094), and the shield: its heat by a hit
(0x396A24), and as it cools, with its color and its sound (0x396750, 0x396BA4, 0x396338). All numbers are drawn; NaN are among them where no wall is looked for.

Stood in for: what `attack_choice` and `gullugg_dive` name, sounds (0x593378, 0x5933E0, 0x19BB6C), effects (effects_noted.py) and the ones that it carries (0x26A488), a line through
the level's walls (0x20B438: one round wall, by the test's own reckoning), its colliders (0x19DEA4, 0x5B4BCC), the start and the length of an action (0x1E1FF8, 0x19E888, 0x1BBCD4), a
value by its name (0x5A6194), a flag that the AI's values get (0x1DB19C), the color of a model (0x57D2A8) and what all do of a hit that its fire gives (0x326564).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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
AI, BLACK_AI, TIMED, FLAME, ATTACK = 0x78C174, 0x78BD14, 0x77C52C, 0x78BE2C, attack_choice.SETTINGS
SPACE, GUARDS = 0x7000, (0x73E59C, 0x73E5A0, 0x73E5AC)
NAMES = {0x7402FC: b"attackflamepreparation", 0x740300: b"attackflameinit", 0x740304: b"attackflameend", 0x740308: b"attackflameshort", 0x74030C: b"attackflame", 0x740310: b"ShortFlame",
         0x740314: b"Flame", 0x740A40: b"Flame", 0x740A44: b"flamethrower", 0x740A48: b"shortflamethrower", 0x740C18: b"Flame", 0x740C1C: b"ShortFlame", 0x718544: b"attackflameopen",
         0x71854C: b"attackflameclose", 0x718550: b"attackflameinit", 0x718554: b"attackflameend", 0x74C438: b"actors/samus/wb_heatbreak.wav", 0x74C43C: b"generic/wboost_enemyheat.wav",
         0x708354: b"FullBody"}
ACTIONS = ("attackflameopen", "attackflameinit", "attackflameend", "attackflameclose")
COLLIDERS = ("Flame", "ShortFlame", "body")
LASER, CURVES = 1 << 23, ("-", "S", "S", "s", "C", "o")
found = collections.Counter()
floats = lambda count: [uc.reg_read(arm.UC_ARM_REG_S0 + i) for i in range(count)]   # noqa: E731
said = lambda i: guest.said(guest.arg(i))                                          # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def sounds():
    file, stack = said(3), guest.words(uc.reg_read(arm.UC_ARM_REG_SP), 6)
    say(f"sound {file} " + " ".join(f"{each:x}" for each in floats(5)) + f" {stack[1]} {stack[2]}")
    guest.put(its := room(8), 1, 77)
    now["loud"] = None
    guest.put(guest.arg(0), its, 77)
    return guest.arg(0)


def stops():
    say("stops " + " ".join(f"{each:x}" for each in floats(2)))
    guest.put(word(guest.arg(1)), 0, 0)
    return 0


def loud():
    now["loud"] = floats(1)[0]
    return 0


def meets_wall():
    """Whether a line, from one end to the other and the way between them, comes to a round wall. One that begins in it goes on, as in the
    game's own; and none counts that only just does or doesn't."""
    layers, line = guest.arg(1), [real(each) for each in guest.words(guest.arg(2), 6)]
    if guest.arg(0) != SPACE or layers != 3 or guest.arg(3):
        raise SystemExit("the way through the level is asked for otherwise")
    x, y, to_x, to_y, along, up = line
    if abs(to_x - x - along) + abs(to_y - y - up) > 0.01:
        raise SystemExit("a line with another way than from its one end to the other")
    wall_x, wall_y, radius = now["wall"]
    if not layers & now["wall on"]:
        return 0
    share = max(0, min(1, ((wall_x - x) * along + (wall_y - y) * up) / ((along * along + up * up) or 1)))
    off = math.hypot(x + share * along - wall_x, y + share * up - wall_y)
    begins = math.hypot(x - wall_x, y - wall_y)
    now["close"] = min(abs(off - radius), abs(begins - radius)) < 0.05
    return int(off < radius < begins)


def its_effect():
    guest.put(its := room(0x10), room(0x50))
    guest.put(word(its) + 0x44, 0x5A3050 + 0)
    now["effect"] = said(1)
    return its


def action_of():
    if said(1) != "FullBody" or guest.arg(3):
        raise SystemExit("the length of an action is asked for otherwise")
    length = now["lengths"].get(said(2), 0xFFFFFFFF)
    if length == 0xFFFFFFFF:
        return 0
    guest.put((at := room(0x20)) + 0x10, length)
    return at


def number_named():
    if said(1) == "fAttackFrequency":
        guest.put(guest.arg(2), now["frequency"])
        return 1
    return 0


STANDS = {0x593378: sounds, 0x5933E0: stops, 0x19BB6C: loud, 0x20B438: meets_wall, 0x26A488: its_effect,
          0x19DEA4: lambda: now["colliders"][said(1)], 0x5B4BCC: lambda: now["kind"] if guest.arg(1) else guest.new_name(room(4), b""), 0x1E1FF8: lambda: say(f"plays {said(1)} {guest.arg(2):x} {guest.arg(3)}", 1),
          0x19E888: lambda: int(said(1) == now["plays"]), 0x1BBCD4: action_of, 0x5A6194: number_named,
          0x1DB19C: lambda: now["flags"].__setitem__(said(2), byte(guest.arg(3))) or 0, 0x57D2A8: lambda: say("color " + " ".join(f"{each:x}" for each in guest.words(guest.arg(2), 4))),
          0x326564: lambda: 0, 0x5A3050: lambda: say(f"effect {now['effect']} {guest.arg(1)}"), 0x1A5654: lambda: now["player"]}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
for each in (0x103580, 0x256BA8, 0x255EA8):            # the original's own
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
        guest.CALLED.pop(each)
effects_noted.listen()


class Original(gullugg_dive.Original):
    def __init__(self, black, lasts, burns_after, short, bump):
        super().__init__()
        out.clear()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for each in GUARDS:                              # names that it makes when it first needs them
            guest.put(each, 0)
        guest.put(PRESET + 8, 0x390094)
        guest.put(0x76F218, room(4))                     # what fires effects is there
        self.black = black
        self.settings = its = room(0x24C)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6E0248 if black else 0x6DFB98)
        guest.new_name(its + 0x124, bump.strip("-").encode())
        guest.put(its + 0x128, bits(3), bits(0.5), lasts, burns_after, short)
        self.flame_settings = its + 0x13C
        guest.call(0x2EC3FC, self.flame_settings)
        guest.put(self.flame_settings, 0x6DDBD4)
        guest.put(self.flame_settings + 0x84, bits(0.5), bits(3), 0, 0)
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        table = self.table = room(0x200)
        guest.put(table, *guest.words(0x6DE568 if black else 0x6DAE2C, 0x80))
        guest.put(self.ai, table)
        guest.put(self.ai + 0x8D8, its, its)
        self.flame = self.ai + 0x8E4
        guest.put(self.flame, 0x6D5618, 0, self.entity)
        guest.new_name(self.flame + 0x28, b"")
        guest.put(self.flame + 0x24, bits(-1))
        now["is"] = {self.flame_settings: (FLAME, ATTACK), self.ai: (AI, 0x79A674, 0x78B570) + (BLACK_AI,) * black, self.flame: (0x78BF44, TIMED, 0x77B898)}
        now["is"][self.settings] = (0x78C05C, 0x7837D0)
        now["player"] = self.hers
        guest.call(0x442360, its)
        guest.call(0x3E4DF0, self.ai)
        guest.put(self.flame + 8, self.entity)
        self.rows = {each: room(0x90) for each in COLLIDERS}
        for each, at in self.rows.items():
            guest.new_name(at + 0x28, each.encode())
        self.fire_part, self.shield, self.life_part, self.frozen_part = room(0x1FC), room(0x54), room(0xC0), room(0x80)
        guest.put(self.shield, 0x6D5DC0, 0, self.entity)
        now["lengths"], now["flags"], now["frequency"], now["plays"], now["loud"] = {}, {}, 0, "", None

    def begun(self):
        its, ai, flame = self.flame_settings, self.ai, self.flame
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x84, 0x88, 0x90)),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == flame)} {int(word(flame + 0xC) == its)} {int(word(flame + 0x14) == its)}"]

    def say_flame(self):
        flame, fire = self.flame, word(self.flame + 0x2C)
        which = next((name for name, at in self.rows.items() if at == fire), "-")
        out.append(f"phase {word(flame + 0x20)} {word(flame + 0x18):x} {word(flame + 0x1C):x} {word(flame + 0x24):x} '{guest.said(flame + 0x28)}' {which} {byte(fire + 0x8A) if fire else 0}")

    def hit(self, kinds, by):
        hit = room(0x80)
        guest.put(hit + 0x64, kinds)
        guest.put(hit + 0x54, self.rows.get(by, 0))
        return hit

    def do(self, what, *given):
        ai, entity, hers, flame, shield = self.ai, self.entity, self.hers, self.flame, self.shield
        answer = lambda: uc.reg_read(guest.R[0]) & 0xFF   # noqa: E731
        if what == "around":
            how, now["plays"], *numbers = given
            for offset in (0x1A0, 0x194, 0x160, 0x1B4):    # it is turned without a part that hears of it
                guest.put(entity + offset, 0)
            guest.put(angles := room(12), *numbers[3:6])
            guest.call(0x1D7200, entity, angles)
            out.clear()
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x15C, self.animations[0])
            guest.put(entity + 0x1A0, room(0x40) if how & 1 else 0)
            guest.put(entity + 0x194, room(0x40) if how & 2 else 0)
            guest.put(entity + 0x158, self.moves if how & 4 else 0)
            now["is"][self.moves] = (gullugg_dive.MOVES,)
            uc.mem_write(entity + 0x1C5, bytes([how >> 3 & 1]))
            uc.mem_write(ai + 0x21C, bytes([how >> 4 & 1]))
            uc.mem_write(ai + 0x8E0, bytes([how >> 5 & 1]))
            now["colliders"] = self.rows
            for at in self.rows.values():
                uc.mem_write(at + 0x8A, b"\0")
            for whose, at in ((entity, numbers[:3]), (hers, numbers[7:10])):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
            guest.put(entity + 0x11C, numbers[6])
            guest.put(self.moves + 0x90, *numbers[10:13])
        elif what == "goes":
            now["wall on"], now["wall"], now["close"] = given[0], [real(each) for each in given[1:]], False
            guest.put(entity + 0x60, self.level)
            guest.put(self.level + 0x4D8, SPACE)
            guest.call(0x3E4C0C, ai)
            guest.put(entity + 0x60, 0)
            out.append(f"short {byte(ai + 0x8E0)}")
        elif what == "begins":
            guest.call(0x38C00C, flame)
            self.say_flame()
        elif what == "event":
            guest.call(0x38BE30, flame)
            self.say_flame()
        elif what == "step":
            now["plays"] = given[1]
            uc.reg_write(arm.UC_ARM_REG_S0, given[0])
            guest.call(0x38BEA0, flame)
            self.say_flame()
        elif what == "ends":
            guest.call(0x38BE80, flame)
            self.say_flame()
        elif what == "pause":
            guest.put(flame + 0x10, given[0])
            guest.call(0x5A4AB8, flame, entity, 0)
            out.append(f"pause {floats(1)[0]:x}")
        elif what in ("met", "hurts", "bumps"):
            kinds, by, kind, seed = given
            hit = self.hit(kinds, by)
            now["kind"], now["flags"] = guest.new_name(room(4), kind.strip("-").encode()), {}
            guest.call(0x101001, seed)
            if what == "met":
                guest.call(0x42D3BC if self.black else 0x320D34, ai, hit)
                out.append(f"answer {answer()} sleeps {byte(entity + 0x1C5)} {byte(ai + 0x21C)}")
            else:
                guest.call(0x32096C if what == "hurts" else 0x3E4B94, ai, hers, hit)
            out.append(f"impacted {now['flags'].get('bEntityImpacted', 0)}")
            out.extend(effects_noted.said())
        elif what == "blocked":
            now["flags"] = {}
            guest.call(0x3209B0, ai, hers)
            out.append(f"impacted {now['flags'].get('bImpacted', 0)}")
        elif what == "fire":
            hit = self.hit(*given)
            guest.call(0x4220FC, self.fire_part, hers, hit, 0)
            out.append(f"kinds {word(hit + 0x64):x}")
        elif what == "frequency":
            there, name, seconds, pause, prepares, lasts, named, now["frequency"], *lengths = given
            now["lengths"] = dict(zip(ACTIONS, lengths))
            node = room(0x38)
            guest.put(node, 0x6E2204, 0, 0, entity if there else 0)
            guest.call(0x16E660, node + 0x18, self.letters(name.strip("-")))
            guest.put(node + 0x2C, seconds)
            guest.new_name(node + 0x30, named.strip("-").encode())
            guest.put(flame + 0x10, pause)
            guest.put(self.flame_settings + 0x84, prepares, lasts)
            guest.call(0x28BE74, node)
            out.append(f"status {byte(node + 0x34)} {word(flame + 0x10):x}")
        elif what == "playing":
            node = room(0x20)
            guest.put(node + 0xC, entity if given[0] else 0)
            guest.new_name(node + 0x1C, given[1].strip("-").encode())
            now["plays"] = given[2].strip("-")
            guest.call(0x28F094, node)
            out.append(f"holds {answer()}")
        elif what == "shield":
            heat, most, was_hit, through, factor, hears, frozen, dead, cools, color, curve = given
            guest.put(shield + 0x30, heat, most)
            uc.mem_write(shield + 0x38, bytes([was_hit, through]))
            guest.put(shield + 0x3C, factor)
            for bit, offset in ((1, 0x40), (2, 0x48)):
                guest.put(its := room(8), 1, 55)
                guest.put(shield + offset, *((its, 55) if hears & bit else (0, 0)))
            guest.put(shield + 0x50, link := room(0x10))
            guest.put(link + 8, self.life_part)
            uc.mem_write(self.life_part + 0x51, bytes([2 if dead else 1]))
            uc.mem_write(self.frozen_part + 0x44, bytes([frozen]))
            guest.put(entity + 0x1B4, self.frozen_part)
            guest.put(entity + 0x160, model := room(0x40))
            guest.put(model + 0x30, room(0x10))
            guest.call(0x16E660, 0x790DF0 + 0x38, self.letters(curve))
            guest.put(0x790DF0 + 0x4C, cools, color)
        elif what in ("heats", "cools", "renews"):
            now["loud"] = None
            if what == "heats":
                hit = room(0x80)
                guest.put(hit + 0x6C, *given)
                guest.call(0x396A24, shield, hit)
                out.append(f"answer {answer()}")
            elif what == "cools":
                uc.reg_write(arm.UC_ARM_REG_S0, given[0])
                guest.call(0x396750, shield)
            else:
                guest.call(0x396338, shield)
            colors = [each for each in out if each.startswith("color")]
            out[:] = [each for each in out if not each.startswith("color")] + colors
            if now["loud"] is not None:
                out.append(f"loud {now['loud']:x}")
            out.append(f"heat {word(shield + 0x30):x} {word(shield + 0x34):x} {byte(shield + 0x38)} {byte(shield + 0x39)} {int(word(shield + 0x40) != 0)} {int(word(shield + 0x48) != 0)}")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("wallfires")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def time(most):
        return a((0, NAN, bits(-0.0), *(bits(u(0, most)) for _ in range(9))))

    def requests():
        wall_for = 0
        for _ in range(25):
            here, there = (u(-900, 900), u(-900, 900), u(-50, 50)), (u(-900, 900), u(-900, 900), 0)
            angles = a(((0, math.pi / 2, 0), (0, -math.pi / 2, 0), (0, 0.4, 0), (u(-3, 3), u(-3, 3), u(-3, 3))))
            how = sum(1 << bit for bit, often in enumerate((0.9, 0.8, 0.9, 0.5, 0.5, 0.5)) if rng.random() < often)
            speed = a(((0, 0, 0), tuple(u(-9, 9) for _ in range(3)), tuple(u(-9, 9) for _ in range(3))))
            yield "around", how, "-", *map(bits, (*here, *angles, u(0.2, 2), *there, *speed))
            yield ("blocked",)
            if how & 1:
                yield "goes", a((1, 1, 2, 2, 4)), *map(bits, (here[0] + u(-500, 500), here[1] + u(-500, 500), u(50, 300)))
                wall_for += 1
            yield "playing", int(rng.random() < 0.9), a(ACTIONS), a(ACTIONS)
            for _ in range(3):
                kinds = a((0, 1, 1 << rng.randrange(27), 1 << rng.randrange(27), 0x90AC, 1 << rng.randrange(27) | 1 << rng.randrange(27), LASER, LASER | 1))
                yield a(("met", "met", "hurts", "hurts", "bumps")), kinds, a(("-", *COLLIDERS)), a(("Flame", "Flame", "damage", "-")), rng.randrange(1 << 31)
            yield "fire", 1 << rng.randrange(27), a(("-", *COLLIDERS))
            # Its attack from one end to the other, or not quite.
            yield "around", how, "-", *map(bits, (*here, *angles, 1, *there, *speed))
            yield ("begins",)
            delta = a((1 / 60, 1 / 30, 0.2))
            for _ in range(rng.randrange(4, 30)):
                yield "step", a((bits(delta),) * 20 + (NAN, 0)), a(("attackflamepreparation", "attackflamepreparation", "attackflameopen", "attackflameinit"))
                if rng.random() < 0.12:
                    yield ("event",)
            yield ("ends",)
            yield "pause", time(5)
            yield ("frequency", int(rng.random() < 0.95), a(("FLAME",) * 8 + ("-", "OTHER")), time(9), bits(7), time(1), time(4), a(("-", "fAttackFrequency", "fAttackFrequency", "fNone")), time(9),
                   *(a((0xFFFFFFFF, *(bits(u(0, 2)),) * 5)) for _ in ACTIONS))
            # The shield by itself: it is struck and cools.
            heat = a((0, 0, u(0, 1), 1, u(0.4, 0.6), 0.5))
            yield ("shield", bits(heat), bits(a((heat, 0.5, 1))), a((0, 1)), a((0, 1)), bits(a((1, 1, 0.5, 3))), rng.randrange(4), a((0, 0, 0, 0, 1, 2)), a((0, 0, 0, 1)), bits(u(0, 1)),
                   a((bits(1), bits(u(0, 1)))), a(CURVES))
            for _ in range(rng.randrange(3, 14)):
                if rng.random() < 0.4:
                    yield "heats", a((bits(1), bits(1), bits(u(0, 1)), bits(0.6), 0, NAN)), a((bits(u(0, 1)), bits(0.1), bits(1), NAN))
                yield "cools", bits(a((1 / 60, 1 / 60, 0.3)))
            if rng.random() < 0.3:
                yield ("renews",)

    count = close = 0
    for number in range(100):
        new = number % 2, bits(u(0.1, 3)), bits(a((0, 0.1, u(0, 1)))), bits(a((450, u(100, 800)))), a(("-", "system/fx/generic/bump.bcptl"))
        theirs = Original(*new)
        got, wanted = send("new", *new), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            now["close"] = False
            wanted, got = theirs.do(*line), send(*line)
            if now["close"]:
                close += 1
                continue
            count += 1
            found.update([line[0], *(" ".join(each.split()[:2]) for each in wanted if not each.startswith(("heat", "color", "loud", "kinds", "pause"))),
                          *(each.split()[0] for each in wanted if each.startswith(("color", "loud")))])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("short 0", "short 1", "answer 0", "answer 2", "phase 0", "phase 1", "phase 2", "phase 3", "impacted 1", "status 5", "status 6", "holds 1", "loud", "color",
                 "stops 0", "sound actors/samus/wb_heatbreak.wav", "sound generic/wboost_enemyheat.wav", "sound actors/autrack/autrack_bumped_01.wav",
                 "sound actors/autrack/autrack_bumped_02.wav", "plays attackflameshort", "plays attackflame", "plays attackflameend", "fired system/fx/generic/bump.bcptl"):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found}")
    if close > 30:
        raise SystemExit(f"{close} lines only just meet the wall")
    print(f"{count} requests alike, {close} lines too near to a wall's edge left out: {found['step']} steps of the attack, {found['short 1']} short flames of {found['goes']}, "
          f"{found['heats']} hits on the shield and {found['cools']} of its steps, {found['met']} hits on the creature")


if __name__ == "__main__":
    main()
