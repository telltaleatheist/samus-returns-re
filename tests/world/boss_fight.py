#!/usr/bin/env python3
"""How a boss's fight begins and ends, ours (src/game/world/boss_ai.h, with alpha_ai.h) against the original's: whether Samus is in its place (0x2E9034), that the fight is asked for (0x2E7E78, 0x2E71E4), its doors
(0x2E6C5C, 0x32F480, 0x32C0A4), that it is on or off (0x2E6DF4, 0x2E79BC), the names it is kept by (0x2E98F8, 0x2E7488), what is kept of its life and what it recovers (0x2E88C4, 0x2E89BC, 0x5ABB10), what is done as
it is put away (0x2E7B58, 0x2E9174; Samus is given back), its presets by its life (0x257F68, 0x2570F0, 0x256C50), what the camera keeps in view (0x5BAA4C, 0x5C1C54) and that a missile staggers it (0x30C4D0), and
what its death does (0x2E9274, 0x30BE64), and that a missile has it cry out a little later (0x2E97EC; sounds_noted.py). All that they go by is drawn.

Stood in for: the target (0x19E80C), whether something is in the shape of its spawn point (0x25B0FC, which `alpha_ai` has), whether it is out of view (0x1BBDC4), the action's tags, and the start of one (0x1E1FF8),
the camera and its controllers (0x1802CC, 0x18267C, 0x1826E8, 0x2D2BFC, 0x162564, 0x1C6B84), the level's camera by its name (0x1801E8), the script that brings back the usual one (0x18406C), a door by its name
(0x1C5E0C) and whether an open one can be closed (0x5B01F8: no, as there is no player), what gives a section of the blackboards and takes a number (0x1C5428, 0x1BF92C), and what all AIs do as they begin, step, are hurt
and are put away. Samus is the target (0x1A5654); that her input is ignored (0x145164, 0x133BD8) and what the checkpoints before a boss hear (0x3A3CE4,
0x3A412C: `boss_checkpoints` has them). That its husk is told is by `meet_metroid_003355D8`. Not run, as ours leaves it out: the map and a newborn's message (0x1A4D30), the boss's name for the game (0x26DAE0), and the music (0x57A988); and who
hears that a life begins again (0x2C1E6C: `life` has that). Her gun isn't there, whose
charge ends.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ai  # noqa: E402
import sounds_noted  # noqa: E402
from alpha_ai import attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

BOSS_CAMERA, OTHER_CAMERA, ANIMATED_CAMERA = word(0x1C68C0), 1, 2
LEVEL_BOARD, LIFE_BOARD = guest.GAME + 0x4A8, guest.GAME + 0x6A8
GROUP, DOORS = "SG_Boss", ("Door001", "Door002", "Door003")
found = collections.Counter()


def controller(of_boss):
    its = room(0x230)
    guest.put(its, table := room(0x40))
    guest.put(table + 8, IS_BOSS if of_boss else IS_OTHER)
    return its


def watch():
    guest.put(guest.arg(0) + 0x154, now["handle"] if guest.arg(1) else 0)
    if guest.arg(1) not in (0, now["entity"]):
        raise SystemExit("another boss is watched")
    return 0


def shows():
    camera, its, at_once, takes, plays = guest.arg(0), guest.arg(1), guest.arg(2), guest.arg(3), word(uc.reg_read(attack_choice.attack.SP))
    if (camera, its, at_once, takes, plays) != (now["camera"], now["level camera"], 0, 1, 1):
        raise SystemExit("the camera is shown otherwise")
    now["shown"], now["first"] = 1, now["boss camera"]
    return 0


def leaves():
    if guest.text_at(guest.arg(0)) != b"Scenario.ActivateDefaultCamera":
        raise SystemExit("another script is called")
    now["first"] = now["other camera"]
    out.append("the usual camera")
    return 0


def keeps_number():
    section = {guest.hash_of(b"LIFE"): now["life board"]}[word(guest.arg(1))]
    if guest.arg(0) != LIFE_BOARD:
        raise SystemExit("a number is kept elsewhere")
    section[guest.said(guest.arg(2))] = word(guest.arg(3))
    return 0


def is_ignored(seconds=None):
    its = guest.arg(0)
    if seconds is None:
        if guest.arg(2):
            raise SystemExit("she is stopped, too")
        uc.mem_write(its + 0xC32, bytes([guest.arg(1)]))
        guest.put(its + 0xC2C, 0)
    else:
        guest.put(its + 0xC2C, seconds)
    uc.mem_write(its + 0xC33, bytes([int(byte(its + 0xC32) or real(word(its + 0xC2C)) > 0)]))
    return 0


def begins():
    if now["target"] and byte(now["life"] + 0x51) != 2 and real(word(now["life"] + 0x38)) > 0:      # it would read through null without her
        now["whom"] = guest.text_at(word(guest.arg(1))).decode()
    return 0


def is_over():
    now["whom"], now["over"] = "", guest.arg(1)
    return 0


STANDS = {0x145164: is_ignored, 0x133BD8: lambda: is_ignored(uc.reg_read(attack_choice.S0)), 0x3A3CE4: begins, 0x3A412C: is_over, 0x1A5654: lambda: now["target"], 0x185948: lambda: ANIMATED_CAMERA,
          0x25B0FC: lambda: int(now["inside"][guest.arg(1)]), 0x1BBDC4: lambda: now["out of view"], 0x1802CC: lambda: now["camera"], 0x1801E8: lambda: now["level camera"] if guest.text_at(guest.arg(1)) == b"CAM" else 0,
          0x18267C: lambda: now["boss camera"], 0x1826E8: lambda: now["first"], 0x2D2BFC: watch, 0x162564: shows, 0x1C6B84: lambda: 0, 0x18406C: leaves,
          0x1C5E0C: lambda: now["doors"].get(guest.said(guest.arg(1)), 0), 0x5B01F8: lambda: 0, 0x1C5428: lambda: now["sections"].get((guest.arg(0), word(guest.arg(1))), 0), 0x1BF92C: keeps_number,
          0x1ED424: lambda: guest.SECTION_ID, 0x20A154: lambda: 1, 0x1D412C: lambda: 0,
          **{each: lambda: 0 for each in (0x25C1AC, 0x256BD8, 0x1A4D30, 0x25BBA0)},
          0x1E1FF8: lambda: out.append(f"starts {guest.said(guest.arg(1))} {guest.arg(2)}") or 1}
for each in (0x2E9034, 0x2E7E78):
    uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.pop(each)
IS_BOSS, IS_OTHER, IS_ANIMATED = 0x7230, 0x7240, 0x7250
STANDS |= {IS_ANIMATED: lambda: ANIMATED_CAMERA, IS_BOSS: lambda: BOSS_CAMERA, IS_OTHER: lambda: OTHER_CAMERA}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
sounds_noted.listen(0x103580)


class Original(alpha_ai.Original):
    def __init__(self):
        super().__init__()
        a, entity = self.alpha, self.entity
        for at, text in ((word(0x2E8298), b"BOSS"), (word(0x2E89B8), b"LIFE"), (word(0x2E9B30), b""), (0x7049F8, b"")):
            guest.new_name(at, text)
        for each in (0x2E829C, 0x2E82C4, 0x30C898, 0x5B283C, 0x30C89C):
            guest.new_name(word(each), {0x2E829C: b"Ignore Boss Camera", 0x2E82C4: b"Force Boss Camera", 0x30C898: b"Alpha Allow Missile Stagger", 0x5B283C: b"Flying", 0x30C89C: b"stagger"}[each])
        guest.put(entity + 0x12C, life := self.life)
        guest.put(life, 0x6D1514)
        guest.put(life + 8, entity)
        guest.put(entity + 0x148, self.its_moves)
        guest.put(entity + 0x184, room(0x60))                        # nothing holds it
        guest.put(entity + 0x19C, 0)
        self.point, self.group = room(0x90), room(0x1D0)
        guest.put(life + 0x30, self.handle(self.point))
        guest.new_name(self.group + 0x3C, GROUP.encode())
        guest.put(word(0x2E79B4), husks := room(0x990))              # one husk, near where it comes from
        for at, text in ((0, b"s010_area1"), (0x14, GROUP.encode()), (0x28, b"Husk")):
            guest.put(husks + 4 + at, held := room(0x20), len(text), 0, 0, guest.hash_of(text))
            uc.mem_write(held, text + b"\0")
        guest.put(husks, 1)
        guest.put(word(guest.GAME + 0x318) + 0xC, husks + 4)   # a name's entry begins as a String does
        self.husks = husks
        now.update({"entity": entity, "handle": self.handle(entity), "camera": room(0x10), "level camera": room(0x60), "boss camera": controller(True), "other camera": controller(False), "shown": 0,
                    "out of view": 0, "inside": {entity: 1, self.hers: 1}, "life board": {}, "target": 0, "sections": {}, "parts": {}})
        now["first"] = now["other camera"]
        self.doors, now["doors"], now["is"] = [], {}, dict(now["is"])
        self.takes = room(0x250)
        guest.new_name(0x707D78, b"ADNSCANNERUSER")
        now["parts"][self.hers, "ADNSCANNERUSER"] = self.takes
        now["is"][self.takes] = (0x77B56C,)
        guest.put(self.takes + 0x38, state := room(0x10))
        guest.put(state + 8, 1)
        guest.call(0x120474)
        door_class = uc.reg_read(guest.R[0])
        for name in DOORS:
            its, part = room(0x1C8), room(0x244)
            guest.put(its + 0x12C, part)
            guest.put(part + 8, its)
            guest.put(part + 0xE0, state := room(0x10))
            guest.put(state + 8, 4)                                  # none yet
            guest.put(part + 0x10C, 4)
            guest.put(part + 0x184, bits(-1))
            uc.mem_write(part + 0x110, b"\1")
            now["doors"][name], now["is"][part] = its, (door_class,)
            self.doors.append(part)
        now["doors"]["Plate"] = room(0x1C8)
        self.found = 0
        guest.new_name(word(0x2E7E64), b"death")
        self.music, mode, goes = room(0x4F0), room(0x10), room(0x10)
        guest.put(0x76F2C8, self.music)
        guest.put(self.music + 8, mode)
        guest.put(mode + 8, 3)                                       # play goes on
        guest.put(entity + 0x5C, kind := room(0x60))
        guest.new_name(kind + 0x38, b"gammaevolved")
        for at, text in ((0x7083AC, b"gamma"), (0x708FC4, b"zeta"), (0x7089BC, b"omega"), (0x708230, b""), (guest.GAME + 0x17F4, b""), (guest.GAME + 0x17F8, b"")):
            guest.new_name(at, text)
        guest.put(0x76F228, room(0x98))
        now["animated camera"] = its = room(0x3A8)
        guest.put(its, table := room(0x40))
        guest.put(table + 8, IS_ANIMATED)
        now["life"], self.input, now["whom"], now["over"] = room(0x100), room(0xC80), "", 0
        guest.put(self.hers + 0x12C, now["life"], now["life"])
        guest.put(self.hers + 0x13C, self.input)
        guest.put(self.hers + 0x1A4, 0)
        guest.put(self.input + 8, self.hers)
        guest.put(now["life"] + 0x38, bits(99))

    @staticmethod
    def handle(of):
        guest.put(at := room(0xC), 0, 1000, of)
        return at

    def section(self, rows):
        """With room for more, and what is in it."""
        at = room(0x5C)
        guest.put(at + 4, room(12 * 8), 0, 8)
        guest.call(0x1D13D4, at + 0x34)
        for i, (name, kind, value) in enumerate(rows):
            guest.put(kept := room(4), value)
            guest.call(0x1D1378, at + 0x34, kept, 1 if kind == "b" else 4, 1)
            guest.put(word(at + 4) + 12 * i, guest.hash_of(name.encode()), sum(1 if each[1] == "b" else 4 for each in rows[:i]), ord(kind))
            guest.put(at + 8, i + 1)
        return at

    def give_sections(self):
        name = guest.hash_of(b"LIFE")
        now["sections"] = {(LEVEL_BOARD, guest.SECTION_ID): self.section([(f"{GROUP}_Found", "b", 1)] if self.found else [("other", "b", 1)]),
                           (LIFE_BOARD, name): self.section([(each, "f", value) for each, value in now["life board"].items()])}

    def take_sections(self):
        its = now["sections"][LEVEL_BOARD, guest.SECTION_ID]
        for i in range(word(its + 8)):
            key, at = guest.words(word(its + 4) + 12 * i, 2)
            if key == guest.hash_of(f"{GROUP}_Found".encode()):
                guest.call(0x1D1240, its + 0x34, at, 0)
                guest.call(0x1D1230, its + 0x34, said := room(4), 1)
                self.found = byte(said)

    def draws(self):
        guest.call(0x103580 | 1)
        out.append(f"draws {uc.reg_read(guest.R[0]):x}")

    def do(self, what, *given):
        a, entity, life = self.alpha, self.entity, self.life
        self.give_sections()
        if what == "around":
            target, there, own, out_of_view, tags, state, told, time, recovers, in_view, group, x, y, z = given
            now.update({"target": self.hers if target else 0, "inside": {entity: own, self.hers: there}, "out of view": out_of_view})
            guest.put(guest.GAME + 0xF0, self.handle(self.hers) if target else 0)
            now["tags"][0].clear()
            now["tags"][0].update(each for i, each in enumerate(("Ignore Boss Camera", "Force Boss Camera", "Alpha Allow Missile Stagger", "Flying")) if tags >> i & 1)
            uc.mem_write(life + 0x51, bytes([state]))
            uc.mem_write(life + 0xB0, bytes([told]))
            guest.put(guest.GAME + 0x3B0, time)
            guest.put(self.settings + 0x17C, recovers)
            uc.mem_write(self.settings + 0x154, bytes([in_view]))
            guest.put(self.point + 0x38, self.handle(self.group) if group else 0)
            for offset, value in ((0x70, x), (0x80, y), (0x90, z)):
                guest.put(entity + offset, value)
        elif what == "takes":                        # what her part for taking DNA does
            guest.put(self.takes + 0x38, state := room(0x10))
            guest.put(state + 8, given[0])
        elif what == "sizes":
            guest.put(entity + 0xCC, *given[:4])
            guest.put(self.settings + 0x1E0, *given[4:])
            box = room(24)
            guest.call(0x5C1C54, self.settings, entity, box)
            out.append("box " + " ".join(f"{each:x}" for each in guest.words(box, 6)))
        elif what == "life":
            guest.put(life + 0x34, given[1], given[0])
        elif what == "doors":
            for door, state in zip(self.doors, given):
                guest.put(word(door + 0xE0) + 8, state)
                guest.put(door + 0x10C, 4)
        elif what == "renew":
            guest.call(0x30A434, a)
            guest.put(a + 0x1C0, 0)
            now["first"], now["shown"] = now["other camera"], 0
            guest.put(now["boss camera"] + 0x154, 0)
        elif what == "names":
            guest.call(0x2E98F8, a)
        elif what == "door":
            guest.put(text := room(32), 0)
            uc.mem_write(text, given[0].encode() + b"\0")
            guest.call(0x2E6C5C, a, text, given[1])
        elif what == "camera":
            guest.put(text := room(16), 0)
            uc.mem_write(text, given[0].strip("-").encode() + b"\0")
            guest.put(a + 0x94C, text)
        elif what == "board":
            now["life board"] = {f"{GROUP}_Life": given[1], f"{GROUP}_Time": given[2]} if given[0] & 1 else {}
            self.found = given[0] >> 1 & 1
            self.give_sections()
        elif what == "step":
            uc.reg_write(attack_choice.S0, given[0])
            guest.call(0x101000 | 1, given[1])
            guest.call(0x2E941C, a)
            self.draws()
        elif what == "cries":
            guest.put(self.settings + 0x184, *given[:2])
            for i in range(2):
                guest.new_name(self.settings + 0x18C + 4 * i, (b"one.wav", b"two.wav")[i] if given[2] >> i & 1 else b"")
        elif what == "ask":
            guest.call(0x2E7E78, a, 1, given[0])
        elif what == "away":
            guest.call(0x2E7B58, a)
        elif what == "preset":
            guest.call(0x257F68, a)
            out.append(f"next {uc.reg_read(guest.R[0])}")
        elif what == "her":
            hers = now["life"]
            uc.mem_write(hers + 0x51, bytes([given[0]]))
            guest.put(hers + 0x38, given[1])
            uc.mem_write(hers + 0x48, bytes([given[2]]))
            uc.mem_write(hers + 0x50, bytes([given[3]]))
            uc.mem_write(self.input + 0xC32, bytes([given[4], given[4]]))
            guest.put(self.input + 0xC2C, 0)
        elif what == "file":
            guest.new_name(now["animated camera"] + 0x15C, given[0].encode())
            now["first"] = now["animated camera"]
        elif what == "died":
            stops, guards, impulse, says, x, y, stays = given
            uc.mem_write(self.settings + 0x179, bytes([stays]))
            guest.put(word(0x76F228) + 0x90, self.handle(entity))
            uc.mem_write(self.settings + 0x180, bytes([stops, guards]))
            guest.put(self.settings + 0x1C8, impulse)
            hit = room(0x80)
            guest.put(hit + 0x34, x, y, bits(0.5))
            guest.put(hit + 0x50, says)
            guest.put(self.its_moves + 0x128, 0, 0, 0)
            uc.mem_write(self.its_moves + 0x81, b"\1")
            guest.call(0x30BE64, a, hit)
            out.append("speed " + " ".join(f"{each:x}" for each in guest.words(self.its_moves + 0x128, 3)) + f" the boss {int(word(word(0x76F228) + 0x90) != 0)}")
        elif what == "hurt":
            hit = room(0x80)
            guest.put(hit + 0x34, *given[1:])
            guest.put(hit + 0x64, given[0])
            guest.put(self.its_moves + 0x128, 0, 0, 0)
            uc.mem_write(self.its_moves + 0x81, b"\1")
            guest.put(self.settings + 0x1C4, bits(500))
            guest.call(0x30C4D0, a, hit)
            out.append("speed " + " ".join(f"{each:x}" for each in guest.words(self.its_moves + 0x128, 3)))
        self.take_sections()
        state = word(self.music + 0x49C)
        out.append(f"music {state} {word(self.music + 0x4A0) if state else 0:x} {byte(self.music + 0x44)} fights '{guest.said(guest.GAME + 0x17F8)}' '{guest.said(guest.GAME + 0x17F4)}'")
        for at in (0x17F4, 0x17F8):
            guest.new_name(guest.GAME + at, b"")
        guest.put(self.music + 0x49C, 0)
        uc.mem_write(self.music + 0x44, b"\0")
        w = lambda *all: " ".join(f"{word(a + each):x}" for each in all)          # noqa: E731
        out.extend(f"door {word(each + 0x10C)} {word(each + 0x184):x} {byte(each + 0x1CC)}" for each in self.doors)
        out.append(f"fights {byte(a + 0xA5C)} {w(0xA60)} {byte(a + 0xA64)} inside {byte(a + 0x974)} {w(0x978, 0x97C, 0x980)} of {word(a + 0x8D8)}")
        out.append(f"names '{guest.said(a + 0x988)}' '{guest.said(a + 0xA68)}' '{guest.said(a + 0xA6C)}' husk {byte(self.husks + 0x40)}")
        out.append(f"camera {int(now['first'] == now['boss camera'])} {now['shown']} {int(word(now['boss camera'] + 0x154) != 0)}")
        hers = now["life"]
        out.append(f"her {byte(hers + 0x48)} {byte(hers + 0x50)} {byte(self.input + 0xC32)} {word(self.input + 0xC2C):x} {byte(self.input + 0xC33)} fought '{now['whom']}' {now['over']}")
        kept = [now["life board"].get(f"{GROUP}{each}") for each in ("_Life", "_Time")]
        out.append(f"life {word(life + 0x38):x} {byte(life + 0x51)} preset {word(a + 0x1C0)} found {self.found} kept {' '.join('-' if each is None else f'{each:x}' for each in kept)}")
        done = [each for each in out if not each.startswith("alive")]
        done += [f"cries {w(0xA70, 0xA74)}", *sounds_noted.said()]
        out.clear()
        return done


def requests(rng):
    a = rng.choice

    def around(calm):
        most = 0.9 if calm else 0.6
        likely = lambda: int(rng.random() < most)          # noqa: E731
        tags = sum(1 << i for i, share in enumerate((0.05 if calm else 0.2, 0.3, 0.8, 0.8)) if rng.random() < share)
        return ("around", likely(), likely(), likely(), int(rng.random() < 0.3), tags, a((0, 0, 0, 1, 2)) if not calm else 0, a((0, 1)), bits(rng.uniform(100, 200)), bits(a((10, 10, 10, 0, -1, 2.5))), a((0, 1)),
                a((1, 1, 1, 0)), *(bits(rng.uniform(-3000, 3000)) for _ in range(3)))

    yield ("renew",)
    yield around(True)
    yield "life", bits(700), bits(700)
    yield "board", a((0, 1, 2, 3)), bits(rng.uniform(1, 700)), bits(rng.uniform(1, 150))
    if rng.random() < 0.9:
        yield ("names",)
    for _ in range(a((0, 1, 2, 3, 4))):
        yield "door", a((*DOORS, *DOORS, "Plate", "Nothing")), a((0, 0, 1))
    yield "cries", bits(a((0.6, 0.6, 1, 0))), bits(a((1, 1, 0.1, 0))), a((3, 3, 3, 1, 2))
    yield "camera", a(("CAM", "CAM", "CAM", "CAM", "OTHER", "-"))
    for _ in range(14):
        what = a(("around", "step", "step", "step", "step", "step", "doors", "doors", "life", "sizes", "ask", "away", "preset", "preset", "hurt", "hurt", "board", "died", "died", "her", "file", "takes"))
        if what == "around":
            yield around(rng.random() < 0.6)
        elif what == "step":
            yield what, bits(a((1 / 30, 1 / 60, 0.5))), rng.randrange(1, 9999)
        elif what == "doors":
            yield what, *((a((3, 3, 3, 1, 2)) for _ in DOORS) if rng.random() < 0.6 else (3, 3, 3))
        elif what == "life":
            yield what, bits(a((700, 462, 461, 463, 231, 230, 105, 104, 50, 0, rng.uniform(0, 700)))), bits(700)
        elif what == "sizes":
            yield what, *(bits(rng.uniform(0, 500)) for _ in range(3)), bits(rng.uniform(-200, 200)), *(bits(a((150, 0, 40, 900))) for _ in range(3))
        elif what == "ask":
            yield what, a((0, 1))
        elif what == "her":
            yield what, a((1, 1, 1, 2)), bits(a((99, 99, 0))), a((0, 1)), a((0, 1)), a((0, 1))
        elif what == "takes":
            yield what, a((1, 1, 2, 4, 6))
        elif what == "file":
            yield what, a(("cameras/death.bccam", "death", "cameras/other.bccam"))
            yield ("away",)
        elif what == "died":
            yield what, a((1, 1, 0)), a((1, 1, 0)), bits(a((500, 800, 0))), a((0x20, 0x28, 8, 0)) if now["target"] else 0x20, bits(rng.uniform(-1, 1)), bits(rng.uniform(-1, 1)), a((0, 0, 1))
            if rng.random() < 0.5:
                yield ("away",)
        elif what == "hurt":
            yield what, a((4, 4, 4, 1, 8, 0x404)), *(bits(rng.uniform(-1, 1)) for _ in range(2)), 0
            for _ in range(a((0, 3, 5))):
                yield "step", bits(1 / 30), rng.randrange(1, 9999)
        elif what == "board":
            yield what, a((0, 1, 1, 3)), bits(a((-1, 90, 300, 690, 0))), bits(a((-1, 50, 150, 199, 0)))
        else:
            yield (what,)


def main():
    rng = random.Random("boss_fight")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(600):
        theirs, asked, before = Original(), [], None
        send("new")
        for line in requests(rng):
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {asked}\n  original {wanted}\n  ours     {got}")
            its = {each.split()[0]: each.split() for each in wanted}
            fights, waits, preset, kept = its["fights"][1], its["fights"][3], int(its["life"][4]), its["life"][8]
            if before:
                found.update(name for name, is_so in ((f"{line[0]}: it begins", fights > before[0]), (f"{line[0]}: it ends", fights < before[0]), ("waits for a door", waits > before[1]), ("no longer waits", waits < before[1]),
                                                      ("next preset", preset > before[2]), ("recovers", line[0] == "step" and its["life"][1] != before[3]), ("keeps its life", line[0] != "board" and kept not in (before[4], "bf800000"))) if is_so)
            hers, said = its["her"], line[0]
            found.update(name for name, is_so in (("died: she hears nothing", said == "died" and hers[3] == "1"), ("died: she only reacts", said == "died" and hers[2] == "1"), ("died: thrown", said == "died" and its["speed"][1] != "0"),
                                                  ("away: she is given back", said == "away" and hers[4] == "3dcccccd"), ("away: not yet", said == "away" and hers[3] == "1"), ("it begins with all its life", hers[7] != "''")) if is_so)
            found.update(each.split(" ")[0] for each in wanted if each[:3] in ("sta", "the"))
            found.update(each.split(" ")[1] for each in wanted if each.startswith("sound "))
            before = fights, waits, preset, its["life"][1], kept
    for case in ("step: it begins", "ask: it begins", "step: it ends", "away: it ends", "waits for a door", "no longer waits", "next preset", "recovers", "keeps its life", "starts", "the", "died: she hears nothing", "died: she only reacts", "died: thrown", "away: she is given back", "away: not yet",
                 "it begins with all its life", "one.wav", "two.wav"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
