#!/usr/bin/env python3
"""The gunzoos, ours (src/game/world/gunzoo.h) against the original's: the settings (0x3FDFC4, 0x3FDC88, 0x3FDCA0, 0x5C39E8) and that the AI has its laser (0x331AA4), its beginning and steps (0x331754, 0x331698) with its
rail (0x33105C, 0x331320, 0x331270); whether the laser may begin (0x5B074C), its begin, event, steps and end (0x3336DC, 0x333118, 0x3331E8, 0x331EDC) with all that these call of the attack's own (0x331B30, 0x331C58, 0x331F28,
0x332040, 0x3320E4, 0x332234, 0x332394, 0x3324F0, 0x3326B8, 0x3327CC, 0x332880, 0x333814, 0x5B07B8, 0x5B0920), what comes when it is where it was sent (0x33313C) and the way to the other end of its rail, which the game never
asks for (0x332A60); how it is turned and how far it may go (0x2D6BC8, 0x2D6C1C, 0x2D6B20); and the order of its tree's node (0x28FAF0). Places, paths, times and what is in the laser's way are drawn. The state in which it goes
to the other end, which nothing leads to, is set by the test.

Stood in for: what `gullugg_dive` and `autrack` name; of its AI and its movement what all have (0x25C1AC, 0x25B62C, 0x25B574, 0x2BC998), and that a path or the box around Samus keep it (0x2BA748, off by its own switch); which
of its paths it takes (0x5A0984, 0x5A22F8, which `ai` has); a line through the level (0x20B438: one round thing, by the test's own reckoning, so what goes by where the line ends is compared to a tenth); how it is seen to be turned
(0x592748); what its effects are told, whose place, angles, size and light are compared, but not that sparks are born at the rail's ends (0x17FF4C) nor that the rail is dark at first; and the life of who is hit.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import itertools
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import autrack  # noqa: E402
from autrack import attack_choice, bits, byte, effects_noted, floats, guest, gullugg_dive, now, out, real, room, said, say, uc, word  # noqa: E402

AI, SETTINGS, ATTACK, ATTACK_SETTINGS, MOVES, COLLISION, SPACE = 0x7868C0, 0x786834, 0x7867A8, 0x786708, 0x78694C, 0x790778, 0x7000
S0 = attack_choice.S0
NAMES = {0x72F678: b"attackopen", 0x72F680: b"attackshooting", 0x72F684: b"attackcooldown", 0x72F688: b"close", 0x72F68C: b"fDamageGunzooLaserWall", 0x72F860: b"fDamageGunzooLaserWall",
         0x72F690: b"actors/characters/gunzoo/fx/explosion.bcptl", 0x72F694: b"actors/autrack/autrack_loop.wav", 0x72FA30: b"laserrailup", 0x72FA34: b"laserendtop", 0x72FA38: b"laserendbottom", 0x72FA3C: b"railcircles",
         0x72FC0C: b"OnDirectionChanged", 0x70815C: b"DC_Shot", 0x708354: b"FullBody"}
EFFECTS = ("laserrailup", "laserendtop", "laserendbottom", "railcircles", "charge", "maxcharge", "laser")
PLACED, TURNED, SCALED, UNSEEN, FADES, ALPHA, JUMPS = (guest.RETURN + 0xB40 + 4 * i for i in range(7))
found = collections.Counter()
hexed = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)                                      # noqa: E731
effects, last = {}, {}


def told():
    return next(each for each in effects.values() if each["at"] == guest.arg(0))


def takes(what):
    def its():
        told()[what] = list(guest.words(guest.arg(1), 3))
        return 0
    return its


def unseen():
    told()["unseen"] = guest.arg(1)
    return 0


def fades():
    its, (seconds, alpha, begins) = told(), floats(3)
    its["fade"], its["on"] = [seconds, alpha, begins if begins != bits(-1) else 0, guest.arg(2)], int(its["on"] or guest.arg(1))
    if guest.arg(1) != 1:
        raise SystemExit("a light that doesn't go on")
    return 0


def goes_dark():
    if guest.arg(0) != effects["laserrailup"]["at"] or floats(1)[0]:
        raise SystemExit("another effect goes dark")
    return 0


def enable():
    its = effects[said(1)]
    if guest.arg(2) and guest.arg(3):
        raise SystemExit("an effect that it carries begins again")
    its["on"] = guest.arg(2)
    return 0


def activate():
    if guest.arg(3):
        raise SystemExit("an effect goes off after its last spark")
    if guest.arg(2):
        effects[said(1)]["on"] = 1
    return 0


def order():
    at = guest.arg(1)
    if uc.reg_read(guest.arm.UC_ARM_REG_LR) == 0x1D7338:   # that it is turned
        return 0
    if guest.arg(2) != 1 or byte(at + 0x10):
        raise SystemExit("an order of another kind")
    last["there"] = (word(at + 0x1C), word(at + 0x20)) if byte(at + 0x24) else None
    if word(at + 0x28) == 1:
        last["order"] = f"order 1 much {word(at + 0x14):x} place {hexed(guest.words(at + 0x2C, 3))} hears {int(last['there'] is not None)}"
    else:
        if any(byte(at + each) for each in (0x40, 0x48, 0x50, 0x58, 0x60, 0x68, 0x80, 0x82, 0x84)) or not byte(at + 0x18) or not byte(at + 0x30) or not byte(at + 0x38):
            raise SystemExit("more is said of the path")
        last["order"] = f"order 2 much {word(at + 0x14):x} path {int(word(at + 0x2C) == now['path'] != 0)} type {word(at + 0x34)} toward {hexed(guest.words(at + 0x6C, 3)) if byte(at + 0x78) else '-'}"
    return 0


def sounds():
    file, stack = said(3), guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 6)
    say(f"sound {file} {hexed(floats(5))} {stack[1]} {stack[2]}")
    guest.put(its := room(8), 1, 77)
    guest.put(guest.arg(0), its, 77)
    return guest.arg(0)


def stops():
    say(f"stops {hexed(floats(2))}")
    guest.put(word(guest.arg(1)), 0, 0)
    return 0


def meets():
    """Whether a line comes to a round thing, and where first. One that begins in it goes on, as in the game's own; and none counts that only just does or doesn't."""
    line, listener = [real(each) for each in guest.words(guest.arg(2), 6)], guest.arg(3)
    if guest.arg(0) != SPACE or guest.arg(1) != 0x29:
        raise SystemExit("the way through the level is asked for otherwise")
    x, y, to_x, to_y, along, up = line
    if abs(to_x - x - along) + abs(to_y - y - up) > 0.01:
        raise SystemExit("a line with another way than from its one end to the other")
    at_x, at_y, radius = now["thing"]
    length = math.hypot(along, up)
    if not now["thing is"] or length < 1:
        return 0
    nearest = ((at_x - x) * along + (at_y - y) * up) / length
    share = max(0, min(length, nearest)) / length
    off, begins = math.hypot(x + share * along - at_x, y + share * up - at_y), math.hypot(x - at_x, y - at_y)
    now["close"] |= min(abs(off - radius), abs(begins - radius)) < 0.05
    if not off < radius < begins:
        return 0
    comes = (nearest - math.sqrt(max(0, radius * radius - math.hypot(x + nearest / length * along - at_x, y + nearest / length * up - at_y) ** 2))) / length
    guest.put(handle := room(12), 0, 1000, collider := room(0x90))
    guest.put(collider + 8, now["part"])
    guest.put(listener + 4, handle, 1, bits(x + comes * along), bits(y + comes * up), 0)
    now["met"] = True
    return 1


def shows_point():
    x, y = (real(each) - real(corner) for each, corner in zip(guest.words(guest.arg(1), 2), now["corner"]))
    now["close"] |= now["met"] and min(abs(x - edge) for edge in (0, 401)) < 0.2 or now["met"] and min(abs(y - edge) for edge in (0, 241)) < 0.2
    return int(0 <= int(x) <= 400 and x > -1 and 0 <= int(y) <= 240 and y > -1)


def starts():
    if floats(1)[0] != bits(-1):
        raise SystemExit("an action starts in another time than its own")
    return say(f"plays {said(1)} {guest.arg(2):x} {guest.arg(3)}", 1)


def hurts():
    hit = guest.arg(1)
    say(f"hurts {'her' if guest.arg(0) == now['her life'] else 'another'} {int(word(hit + 8) == now['own'])} {int(word(hit + 0x20) == now['own box'])} '{guest.said(hit + 0x68)}' {word(hit + 0x64):x} {word(hit + 0x24):x} "
        f"{byte(hit + 0xD)} {word(hit + 4):x} {hexed(guest.words(hit + 0x28, 11))}")
    return 0


def own_box():
    if guest.arg(1) != 0x80:
        raise SystemExit("another box of its own")
    return now["own box"]


def damage():
    if guest.text_at(guest.arg(0)).decode() != "fDamageGunzooLaserWall":
        raise SystemExit("another damage is asked for")
    return autrack.gives(bits(50))


def chooses():
    guest.put(guest.arg(1), 0 if now["path"] else 0xFFFFFFFF)
    guest.put(guest.arg(3), int(now["path"] != 0))
    return 0


STANDS = {0x1E2360: order, 0x593378: sounds, 0x5933E0: stops, 0x20B438: meets, 0x5E1198: shows_point, 0x1C5C40: enable, 0x17FF4C: activate, 0x26A488: lambda: effects[said(1)]["at"] if effects[said(1)]["there"] else 0,
          0x1E1FF8: starts, 0x19E888: lambda: int(said(1) == now["goes on"] and guest.arg(2) == 0), 0x3D2264: damage, autrack.LIFE_HIT: hurts, 0x5B51F8: own_box, 0x5A0984: chooses, 0x59D734: lambda: now["path"],
          0x5A22F8: lambda: now["path"], 0x5A0AB8: lambda: now["names"], 0x25C1AC: lambda: 0, 0x25B62C: lambda: 0, 0x25B574: lambda: int(now["target"] != 0), 0x2BC998: lambda: 0, 0x592748: lambda: now["seen"],
          0x20F0F0: lambda: say(f"hears {guest.text_at(guest.arg(1)).decode()}"),
          PLACED: takes("place"), TURNED: takes("angles"), SCALED: takes("scale"), UNSEEN: unseen, FADES: fades, ALPHA: goes_dark, JUMPS: lambda: now["jumps"]}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
effects_noted.listen()


class Original(gullugg_dive.Original):
    def __init__(self, *numbers):
        super().__init__()
        out.clear(), last.clear()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(0x786794, word(guest.name(b"fDamageGunzooLaserWall")))
        guest.put(gullugg_dive.PRESET + 8, 0x390094)
        guest.put(0x76F218, room(4))                     # what fires effects is there
        guest.put(0x76F360, room(4))
        guest.put(0x76F314, game := room(0x400))
        guest.put(game + 0x318, room(0x4E0))
        guest.call(0x3FDFC4, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        guest.call(0x3FDC88, its)
        guest.put(its + 0x248, *numbers)
        guest.call(0x3311E4, 0)
        self.ai = ai = uc.reg_read(guest.R[0])
        for at, value in ((8, self.entity), (0x28, its), (0x814, its)):
            guest.put(ai + at, value)
        self.laser, self.its_laser = ai + 0x8FC, its + 0x12C
        for offset, each in ((0x28, b"lasertarget"), (0x2C, b"charge"), (0x30, b"maxcharge"), (0x34, b"laser")):   # what its fields begin with (0x3325AC)
            guest.new_name(self.laser + offset, each)
        guest.put(self.laser + 8, self.entity)
        uc.mem_write(self.laser + 0x41, b"\0")            # which nothing sets before it goes to an end
        guest.call(0x2D6AA0, 0)
        self.moves = uc.reg_read(guest.R[0])
        guest.put(self.moves + 8, self.entity)
        uc.mem_write(self.moves + 0x21D, b"\0")
        self.collision, self.navigation, self.mode, self.level = room(0x20), room(0x2438), room(0x1100), room(0x500)
        guest.put(self.navigation + 0x60, self.mode)
        self.others = room(0x1C8), room(0x1C8)            # one with a life alone, and one with an AI
        self.lives = room(0x60), room(0x60)
        guest.put(table := room(0x100), 0)
        guest.put(table + 0x8C, autrack.LIFE_HIT)
        for each in self.lives:
            guest.put(each, table)
        guest.put(self.hers + 0x12C, self.lives[0])
        guest.put(self.others[0] + 0x12C, self.lives[1])
        guest.put(self.others[1] + 0x12C, self.lives[1])
        guest.put(self.others[1] + 0x16C, room(4))
        self.parts = []
        for each in (self.entity, self.hers, *self.others):
            guest.put(part := room(0x90), 0, 0, each)
            guest.put(each + 0x124, handle := room(12))
            guest.put(handle, 0, 1000, each)
            self.parts.append(part)
        guest.put(jumps := room(0x200), 0)
        guest.put(jumps + 0x124, JUMPS)
        guest.put(self.her_moves, jumps)
        self.model, self.box = room(0x40), room(0x90)
        guest.put(self.model + 0x30, room(0x100))
        guest.put(table := room(0x100), 0)
        for offset, at in ((8, PLACED), (0xC, TURNED), (0x10, SCALED), (0x44, UNSEEN), (0x48, FADES), (0x64, ALPHA)):
            guest.put(table + offset, at)
        effects.clear()
        for each in EFFECTS:
            guest.put(at := room(0x60), table)
            effects[each] = {"at": at, "there": True, "on": 0, "unseen": 1, "place": [0] * 3, "angles": [0] * 3, "scale": [bits(1)] * 3, "fade": None}
        now["is"] = {self.its_laser: (ATTACK_SETTINGS, attack_choice.SETTINGS), ai: (AI, 0x79A674, 0x78B570), self.laser: (ATTACK,), its: (SETTINGS, 0x7837D0), self.moves: (MOVES, 0x799CD4), **{each: (COLLISION,) for each in self.parts}}
        now.update({"player": self.hers, "own": self.entity, "own box": self.box, "her life": self.lives[0], "path": 0, "names": room(0x20), "seen": room(12), "goes on": "", "jumps": 0,
                    "thing": (0, 0, 1), "thing is": 0, "part": 0, "met": False, "close": False, "target": self.hers, "muzzle": None, "corner": [0, 0], "pitch": None, "seconds": 0, "flies": 0})
        guest.call(0x3FDCA0, its)
        guest.call(0x331AA4, ai, its, 0)
        guest.put(self.laser + 8, self.entity)

    def begun(self):
        its, ai, laser, own = self.its_laser, self.ai, self.laser, self.settings
        w = lambda at, *offsets: hexed(word(at + offset) for offset in offsets)   # noqa: E731
        preset = word(word(its + 8))
        now["is"][preset] = (gullugg_dive.PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}",
                "numbers " + w(its, 0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x88, 0xE8, 0x100, 0x104, 0x108, 0x110, 0x114, 0x118) + f" {byte(its + 0x91)}",
                "preset " + w(preset, 0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == laser)} {int(word(laser + 0xC) == its)} {int(word(laser + 0x10) == its)} {byte(own + 0x99)} {byte(own + 0x69)}"]

    def state(self):
        laser, moves = self.laser, self.moves
        heard = int(word(laser + 0x38) != 0 and word(word(laser + 0x38)) != 0)
        out.append(f"laser {hexed(guest.words(laser + 0x14, 3))} {word(laser + 0x44):x} {byte(laser + 0x20)} {byte(laser + 0x22)} state {word(laser + 0x24)} {byte(laser + 0x40)} {byte(laser + 0x41)} side {byte(moves + 0x3F4)} "
                   f"always {byte(self.entity + 0x1C7)} hums {heard}" + (f" pitch {now['pitch']:x}" if now["pitch"] is not None and heard else ""))

    def lights(self):
        for name in EFFECTS:
            its = effects[name]
            out.append(f"~{name} {its['on']} {its['unseen']} {hexed(its['place'])} {hexed(its['angles'])} {hexed(its['scale'])}" + (f" fade {hexed(its['fade'])}" if its["fade"] else ""))
            its["fade"] = None

    def do(self, what, *given):
        ai, entity, hers, laser, moves = self.ai, self.entity, self.hers, self.laser, self.moves
        answer = lambda: uc.reg_read(guest.R[0]) & 0xFF   # noqa: E731
        now["met"], now["pitch"] = False, None
        last["order"] = None
        if what == "around":
            how, thing, *rest = given
            here, there, angles, seen, joint, speed, corner, size, round_thing, drift = (rest[a:b] for a, b in ((0, 3), (3, 6), (6, 9), (9, 12), (12, 24), (24, 27), (27, 29), (29, 32), (32, 35), (35, 36)))
            scene = self.level
            guest.put(scene + 0x4D8, SPACE)
            for offset, its in ((0x60, scene), (0x16C, ai if how & 1 else 0), (0x15C, self.animations[0] if how & 2 else 0), (0x160, self.model), (0x194, room(4)), (0x140, room(4)), (0x148, moves), (0x158, moves), (0x19C, self.navigation),
                                (0x1A0, self.collision)):
                guest.put(entity + offset, its)
            guest.put(hers + 0x14C, self.her_moves)
            now["muzzle"] = joint if how & 4 else None
            now["goes on"] = "attackopen" if how & 8 else ""
            now["jumps"] = how >> 4 & 1
            uc.mem_write(word(self.model + 0x30) + 0xEC, bytes([how >> 5 & 1]))
            uc.mem_write(ai + 0x8E1, bytes([how >> 6 & 1]))
            now["target"] = 0 if how & 128 else hers
            now["thing is"], now["part"] = thing, ([0, 0] + self.parts)[thing]
            now["thing"], now["corner"] = [real(each) for each in round_thing], corner
            guest.put(now["seen"], *seen)
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
            guest.put(self.others[0] + 0x70, bits(1)), guest.put(self.others[0] + 0x80, bits(2))
            guest.put(entity + 0xA4, *angles)
            guest.put(entity + 0xBC, 3)
            guest.put(entity + 0xCC, *size[:2])
            guest.put(entity + 0xD8, size[2])
            guest.put(entity + 0x11C, *drift)
            guest.put(moves + 0x90, *speed)
        elif what == "path":
            count, lines, *rest = given
            now["path"] = path = room(0x30)
            guest.put(path, 0x6CBC00)
            guest.put(path + 0x18, first := room(0x3C), lines)
            guest.put(first, 0x6CD4C8, places := room(0x10 * count + 4), count)
            uc.mem_write(first + 0x1C, b"\1")
            for i in range(count):
                guest.put(places + 0x10 * i, 0x6CDE9C, *rest[2 * i:2 * i + 2], 0)
        elif what == "plays":                                # its AI begins to play; without some of its effects
            for i, name in enumerate(EFFECTS[:3]):
                effects[name]["there"] = not given[0] >> i & 1
            uc.mem_write(ai + 0x2C0, b"\0")
            guest.put(ai + 0x50, 0)
            guest.call(0x331754, ai)
        elif what == "ai":                                   # a step of its AI; how it goes by its path, if it has none yet
            mode, limited = given
            if not limited:
                uc.mem_write(ai + 0x2C0, b"\0")
            guest.put(self.mode + 8, mode)
            guest.put(self.mode + 0xD4, now["path"], 1)
            guest.put(self.mode + 0x90, now["path"], 1)
            uc.reg_write(S0, bits(1 / 30))
            guest.call(0x331698, ai)
        elif what == "lights":
            guest.call(0x331270, ai, given[0])
        elif what == "state":                                # for what the game leads to seldom or never
            guest.put(laser + 0x24, given[0])
            uc.mem_write(laser + 0x20, bytes([given[1]]))
            uc.mem_write(laser + 0x41, bytes([given[2]]))
            guest.put(laser + 0x1C, given[3])
        elif what == "may":
            its = room(0x84)                                 # that all attacks ask for is asked in vain
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x7F4, bits(5))                   # it is on the screen for so long
            guest.call(0x2EC3FC, its)
            guest.put(laser + 0xC, its)
            guest.call(0x2E3E90, asked := room(0x30), entity, ai + 0x1DC)
            guest.call(0x5B074C, laser, asked, 0)
            out.append(f"may {answer()}")
            guest.put(laser + 0xC, self.its_laser)
        elif what == "struck":
            guest.new_name((hit := room(0x80)) + 0x68, given[0].strip("-").encode())
            guest.put(self.settings + 0xCC, given[1])
            guest.call(0x5C39E8, self.settings, hit)
            out.append(f"reaction {answer()}")
        elif what == "there":
            if last.get("there"):
                its, function = last["there"]
                if its != laser:
                    raise SystemExit("another hears that it is there")
                guest.call(function, its)
            self.state()
        elif what == "faces":                                # it, by its side; or as it begins to play
            side, before, keeps, begins, *angles = given
            uc.mem_write(moves + 0x3F4, bytes([side, before]))
            uc.mem_write(moves + 0x3E4, bytes([keeps]))
            guest.put(moves + 0x3E8, *angles)
            guest.put(entity + 0x140, room(4))
            if begins:
                guest.call(0x2D6BC8, moves)
            else:
                guest.call(0x2D6C1C, moves, at := room(12))
                out.append(f"angles {hexed(guest.words(at, 3))}")
            out.append(f"looks {hexed(guest.words(moves + 0x48, 3))} told {byte(moves + 0x3F5)}")
            uc.mem_write(moves + 0x3E4, b"\0")
        elif what == "goes":
            guest.put(self.navigation + 0x30, *given[6:9])
            guest.put(entity + 0x19C, self.navigation if given[9] else 0)
            guest.put(at := room(36), *given[:6], 0, 0, 0)
            guest.call(0x2D6B20, moves, at, at + 12, at + 24)
            out.append(f"goes {answer()} {hexed(guest.words(at + 24, 3))}")
            guest.put(entity + 0x19C, self.navigation)
        elif what == "follows":
            guest.call(0x28FAAC, 0)
            node = uc.reg_read(guest.R[0])
            guest.put(node + 0xC, entity)
            guest.put(node + 0x24, given[0], now["path"])
            guest.put(node + 0x30, given[1])
            guest.call(0x28FAF0, node)
        else:
            if what == "step":
                uc.reg_write(S0, given[0])
            guest.call({"begins": 0x3336DC, "ends": 0x331EDC, "step": 0x3331E8, "event": 0x333118, "other": 0x332A60}[what], laser, given[0] if what == "other" else 0)
            out.extend(effects_noted.said())
            self.state()
        if what in ("plays", "ai"):
            points = word(ai + 0x50)
            out.append(f"ai {byte(ai + 0x8E0)} {byte(ai + 0x8E1)} way {hexed(guest.words(ai + 0x8F0, 3))} path {byte(ai + 0x2C0)} {byte(ai + 0x68)}" + "".join(f" {hexed(guest.words(word(ai + 0x4C) + 0xC * i, 3))}" for i in range(points)))
            out.append(f"side {byte(moves + 0x3F4)}")
        if last["order"]:
            out.append(last["order"])
        if what in ("plays", "ai", "lights", "step", "begins", "ends"):
            self.lights()
        done = out[:]
        out.clear()
        return done


def alike(wanted, got):
    """What goes by where the laser ends may be a tenth off."""
    if len(wanted) != len(got):
        return False
    for one, other in zip(wanted, got):
        if one == other:
            continue
        ours, theirs = one.split(), other.split()
        if one[0] != "~" and ours[0] != "fired" or len(ours) != len(theirs) or any(a != b and abs(real(int(a, 16)) - real(int(b, 16))) > (0.1 if len(a) > 2 or len(b) > 2 else 0) for a, b in zip(ours[1:], theirs[1:]) if a != b and "/" not in a):
            return False
    return True


def main():
    rng = random.Random("gunzoo")
    a, u, most = rng.choice, rng.uniform, lambda bit, chance: bit if rng.random() < chance else 0
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{int(each):x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return answer

    def requests():
        for _ in range(4):
            yield "struck", a(("-", "fDamageGunzooLaserWall", "fDamageGunzooDefault")), rng.randrange(6)
        for _ in range(6):
            yield "faces", rng.randrange(4), rng.randrange(4), rng.random() < 0.1, rng.random() < 0.2, *(bits(u(-3, 3)) for _ in range(3))
            here, goal = (u(-900, 900), u(-900, 900)), (a((0, 0, u(-90, 90))), a((0, 0, u(-90, 90))))
            goal, by = (here[0] + goal[0], here[1] + goal[1]), a((0.5, 0.999, 1, 1.01, 3, -1))
            yield "goes", *map(bits, (*here, 0, here[0] + by * (goal[0] - here[0]), here[1] + by * (goal[1] - here[1]) + a((0, 0, 9)), 0, *goal, a((0, 5)))), rng.random() < 0.95
        lies, half, middle, tilt = rng.random() < 0.6, a((500, 300, 120)), (u(-3000, 3000), u(-3000, 3000)), a((0, 0, 0, 30))
        ends = [(middle[0] - half, middle[1] - tilt), (middle[0] + half, middle[1] + tilt)] if lies else [(middle[0] - tilt, middle[1] - half), (middle[0] + tilt, middle[1] + half)]
        path = [ends[0], *([(middle[0] + a((0, 40)), middle[1] + a((0, 40)))] * a((0, 0, 1))), ends[1]]
        if rng.random() < 0.5:
            path.reverse()
        yield "path", len(path), 1, *(bits(each) for at in path for each in at)
        here = [middle[0] + (u(-half, half) if lies else 0), middle[1] + (0 if lies else u(-half, half)), 0]
        side = a((math.pi / 2, -math.pi / 2, 0))
        far = lambda: [here[0] + u(-450, 450), here[1] + u(-450, 450), 0] if rng.random() < 0.9 else [here[0] + u(-900, 900), here[1] + u(-900, 900), 0]   # noqa: E731
        there, inside, corner = far(), 64, [here[0] - 200, here[1] - 120]

        def around(more=0):
            across = (0, a((1, -1))) if lies else (a((1, -1)), 0)
            if rng.random() < 0.1:
                across = math.cos(angle := u(-3, 3)), math.sin(angle)
            begins = [here[0] + 70 * across[0], here[1] + 70 * across[1]]
            joint = [*(u(-1, 1) for _ in range(2)), -across[0], begins[0], *(u(-1, 1) for _ in range(2)), -across[1], begins[1], *(u(-1, 1) for _ in range(2)), 0, 0]
            on = u(0, 1)
            thing = [there[0], there[1]] if rng.random() < 0.3 else [begins[0] + across[0] * 600 * on + u(-40, 40), begins[1] + across[1] * 600 * on + u(-40, 40)]
            angles = (0, side, a((0, 1.5)))
            how = (most(1, 0.97) if word(theirs.laser + 0x24) != 2 else 1) | (most(2, 0.95) if word(theirs.laser + 0x24) else 2) | most(4, 0.93) | most(8, 0.5) | most(16, 0.2) | most(32, 0.5) | inside | more
            return ("around", how, rng.choice((0, 0, 1, 1, 2, 3, 3, 3, 4, 5)), *map(bits, (*here, *there, *angles, *(each + a((0, 0, 0.05, 0.3)) for each in angles), *joint, *(a((0, 0, 5, -300, 0.2)) for _ in range(2)), 0, *corner,
                    a((60, 130)), a((60, 130)), a((0, 30)), *thing, u(5, 60), a((1, 0.3)))))

        yield around()
        yield "plays", a((0, 0, 0, 0, 1, 2, 4))
        yield "ai", a((2, 3)), rng.random() < 0.8
        yield "follows", rng.randrange(4), bits(u(0, 1))
        yield "lights", 1
        yield "lights", 0
        for _ in range(3):
            yield around(most(128, 0.1) | 3)
            yield ("may",)
        for _ in range(a((1, 2, 3))):
            yield around(most(128, 0.05))
            yield ("begins",)
            yield around()                               # while it opens it has animations: without them the original reads through null
            for _ in range(a((20, 60, 90))):
                if rng.random() < 0.3:
                    here[0 if lies else 1] += u(-60, 60)
                    if rng.random() < 0.4:
                        there = far()
                    inside = 64 * (rng.random() < 0.97)
                    if rng.random() < 0.2:
                        corner = [here[0] - 200 + a((0, 0, 300, -300)), here[1] - 120 + a((0, 100, -200))]
                    yield around()
                yield "step", bits(a((1 / 30, 1 / 30, 1 / 60, 0.1)))
                which = rng.random()
                if which < 0.12:
                    yield ("there",)
                elif which < 0.15:
                    yield ("event",)
                elif which < 0.19:
                    yield "ai", a((2, 3)), rng.random() < 0.9
                elif which < 0.25:
                    inside = most(64, 0.4)
                    yield around(1)
                    yield "state", a((1, 2, 2, 2)), rng.random() < 0.8, rng.randrange(4), bits(a((0, 0, 0.5)))
                elif which < 0.27:
                    yield "other", rng.randrange(4)
                elif which < 0.29:
                    yield around(3)                      # without an AI or animations the original reads through null
                    yield ("may",)
            yield ("ends",)

    count = left_out = 0
    for creature in range(110):
        numbers = [bits(each) for each in (a((1, 0.5, 2)), a((1, 0.2)), a((500, 300, 150)), a((1, 0.5)), a((1, 0.4)), 0.3, a((0.5, 0.1)))]
        theirs = Original(*numbers)
        wanted, got = theirs.begun(), send("new", *numbers)
        if wanted != got:
            raise SystemExit(f"new:\n  original {wanted}\n  ours     {got}")
        for line in requests():
            now["close"] = False
            if line[0] == "other":
                uc.mem_write(theirs.laser + 0x41, bytes([line[1]]))
            before = word(theirs.laser + 0x24)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("plays", "sound", "may", "goes", "stops", "fired", "hurts", "order", "hears", "reaction")])
            if line[0] == "step":
                found[f"from {before} to {word(theirs.laser + 0x24)}"] += 1
                found["always"] += byte(theirs.entity + 0x1C7)
            if now["close"]:
                left_out += 1                            # a line nearly touches the thing, which the test's own reckoning can't tell; what follows goes by it
                break
            if not alike(wanted, got):
                raise SystemExit(f"creature {creature}, request {count}: {line}\n" + "\n".join(f"  original {one}\n  ours     {other}" for one, other in itertools.zip_longest(wanted, got, fillvalue="-") if one != other or len(wanted) != len(got)))
    if left_out > 40:
        raise SystemExit(f"{left_out} left out")
    print(sorted(found.items())) if os.environ.get("MSR_SHOW") else None
    for case in ("may 0", "may 1", "goes 0", "goes 1", "plays attackopen", "plays attackshooting", "plays attackcooldown", "plays close", "sound actors/autrack/autrack_loop.wav", "hurts her", "hurts another", "order 1", "order 2",
                 "hears OnDirectionChanged", "reaction 5", "fired actors/characters/gunzoo/fx/explosion.bcptl", "always", "from 0 to 1", "from 1 to 3", "from 1 to 4", "from 1 to 5", "from 2 to 1", "from 2 to 2", "from 2 to 4",
                 "from 3 to 4", "from 5 to 1"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {sorted(found.items())}")
    if found["from 1 to 2"]:
        raise SystemExit("it goes on to the other end after all")   # docs/discoveries.md says that it never does
    print(f"{count} requests alike, {found['step']} steps, {found['begins']} attacks, {found['hurts her']} times it hurts her and {found['hurts another']} times another thing, {found['from 1 to 5']} times it turns; {left_out} left out")


if __name__ == "__main__":
    main()
