#!/usr/bin/env python3
"""How a boss's fight begins and ends, ours (src/game/world/boss_ai.h, with alpha_ai.h) against the original's: whether Samus is in its place (0x2E9034), that the fight is asked for (0x2E7E78, 0x2E71E4), its doors
(0x2E6C5C, 0x32F480, 0x32C0A4), that it is on or off (0x2E6DF4, 0x2E79BC), the names it is kept by (0x2E98F8, 0x2E7488), what is kept of its life and what it recovers (0x2E88C4, 0x2E89BC, 0x5ABB10), what is done as
it is put away (0x2E7B58, 0x2E9174), its presets by its life (0x257F68, 0x2570F0, 0x256C50), what the camera keeps in view (0x5BAA4C, 0x5C1C54) and that a missile staggers it (0x30C4D0). All that they go by is drawn.

Stood in for: the target (0x19E80C), whether something is in the shape of its spawn point (0x25B0FC, which `alpha_ai` has), whether it is out of view (0x1BBDC4), the action's tags, and the start of one (0x1E1FF8),
the camera and its controllers (0x1802CC, 0x18267C, 0x1826E8, 0x2D2BFC, 0x162564, 0x1C6B84), the level's camera by its name (0x1801E8), the script that brings back the usual one (0x18406C), a door by its name
(0x1C5E0C) and whether an open one can be closed (0x5B01F8: no, as there is no player), what gives a section of the blackboards and takes a number (0x1C5428, 0x1BF92C), and what all AIs do as they begin, step, are hurt
and are put away. Not run, as ours leaves it out: the map (0x1A4D30), what is written down for its makers (0x3A3CE4), the boss's name for the game (0x26DAE0), Samus as it is put away (0x1A5654: nobody).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ai  # noqa: E402
from alpha_ai import attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

BOSS_CAMERA, OTHER_CAMERA = word(0x1C68C0), 1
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


STANDS = {0x25B0FC: lambda: int(now["inside"][guest.arg(1)]), 0x1BBDC4: lambda: now["out of view"], 0x1802CC: lambda: now["camera"], 0x1801E8: lambda: now["level camera"] if guest.text_at(guest.arg(1)) == b"CAM" else 0,
          0x18267C: lambda: now["boss camera"], 0x1826E8: lambda: now["first"], 0x2D2BFC: watch, 0x162564: shows, 0x1C6B84: lambda: 0, 0x18406C: leaves,
          0x1C5E0C: lambda: now["doors"].get(guest.said(guest.arg(1)), 0), 0x5B01F8: lambda: 0, 0x1C5428: lambda: now["sections"].get((guest.arg(0), word(guest.arg(1))), 0), 0x1BF92C: keeps_number,
          0x1ED424: lambda: guest.SECTION_ID, 0x20A154: lambda: 1, 0x1D412C: lambda: 0,
          **{each: lambda: 0 for each in (0x25C1AC, 0x256BD8, 0x1A4D30, 0x3A3CE4, 0x26DAE0, 0x1A5654, 0x2E97EC)},
          0x1E1FF8: lambda: out.append(f"starts {guest.said(guest.arg(1))} {guest.arg(2)}") or 1}
for each in (0x2E9034, 0x2E7E78):
    uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.pop(each)
IS_BOSS, IS_OTHER = 0x7230, 0x7240
STANDS |= {IS_BOSS: lambda: BOSS_CAMERA, IS_OTHER: lambda: OTHER_CAMERA}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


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
        guest.put(word(0x2E79B4), room(0x10))                        # the bosses that the map has: none
        now.update({"entity": entity, "handle": self.handle(entity), "camera": room(0x10), "level camera": room(0x60), "boss camera": controller(True), "other camera": controller(False), "shown": 0,
                    "out of view": 0, "inside": {entity: 1, self.hers: 1}, "life board": {}, "target": 0, "sections": {}, "parts": {}})
        now["first"] = now["other camera"]
        self.doors, now["doors"], now["is"] = [], {}, dict(now["is"])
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

    def do(self, what, *given):
        a, entity, life = self.alpha, self.entity, self.life
        self.give_sections()
        if what == "around":
            target, there, own, out_of_view, tags, state, told, time, recovers, in_view, group, x, y, z = given
            now.update({"target": self.hers if target else 0, "inside": {entity: own, self.hers: there}, "out of view": out_of_view})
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
            guest.call(0x2E941C, a)
        elif what == "ask":
            guest.call(0x2E7E78, a, 1, given[0])
        elif what == "away":
            guest.call(0x2E7B58, a)
        elif what == "preset":
            guest.call(0x257F68, a)
            out.append(f"next {uc.reg_read(guest.R[0])}")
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
        w = lambda *all: " ".join(f"{word(a + each):x}" for each in all)          # noqa: E731
        out.extend(f"door {word(each + 0x10C)} {word(each + 0x184):x} {byte(each + 0x1CC)}" for each in self.doors)
        out.append(f"fights {byte(a + 0xA5C)} {w(0xA60)} {byte(a + 0xA64)} inside {byte(a + 0x974)} {w(0x978, 0x97C, 0x980)} of {word(a + 0x8D8)}")
        out.append(f"names '{guest.said(a + 0x988)}' '{guest.said(a + 0xA68)}' '{guest.said(a + 0xA6C)}'")
        out.append(f"camera {int(now['first'] == now['boss camera'])} {now['shown']} {int(word(now['boss camera'] + 0x154) != 0)}")
        kept = [now["life board"].get(f"{GROUP}{each}") for each in ("_Life", "_Time")]
        out.append(f"life {word(life + 0x38):x} {byte(life + 0x51)} preset {word(a + 0x1C0)} found {self.found} kept {' '.join('-' if each is None else f'{each:x}' for each in kept)}")
        done = out[:]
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
    yield "camera", a(("CAM", "CAM", "CAM", "CAM", "OTHER", "-"))
    for _ in range(14):
        what = a(("around", "step", "step", "step", "step", "step", "doors", "doors", "life", "sizes", "ask", "away", "preset", "preset", "hurt", "hurt", "board"))
        if what == "around":
            yield around(rng.random() < 0.6)
        elif what == "step":
            yield what, bits(a((1 / 30, 1 / 60, 0.5)))
        elif what == "doors":
            yield what, *((a((3, 3, 3, 1, 2)) for _ in DOORS) if rng.random() < 0.6 else (3, 3, 3))
        elif what == "life":
            yield what, bits(a((700, 462, 461, 463, 231, 230, 105, 104, 50, 0, rng.uniform(0, 700)))), bits(700)
        elif what == "sizes":
            yield what, *(bits(rng.uniform(0, 500)) for _ in range(3)), bits(rng.uniform(-200, 200)), *(bits(a((150, 0, 40, 900))) for _ in range(3))
        elif what == "ask":
            yield what, a((0, 1))
        elif what == "hurt":
            yield what, a((4, 4, 4, 1, 8, 0x404)), *(bits(rng.uniform(-1, 1)) for _ in range(2)), 0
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
    for _ in range(500):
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
            found.update(each.split(" ")[0] for each in wanted if each[:3] in ("sta", "the"))
            before = fights, waits, preset, its["life"][1], kept
    for case in ("step: it begins", "ask: it begins", "step: it ends", "away: it ends", "waits for a door", "no longer waits", "next preset", "recovers", "keeps its life", "starts", "the"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
