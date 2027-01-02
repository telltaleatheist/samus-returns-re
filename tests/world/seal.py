#!/usr/bin/env python3
"""The part of a seal, which takes the Metroids' DNA, ours (src/game/world/dna_seal.h) against the original's (0x3F61EC, vtable 0x6DBA7C): what its level says of it (0x3F4D24), what its model shows as play begins (0x3F3ED0, 0x3F5F4C), what is kept of the game (0x3F5878), how it is
found and lights up (0x3F4F70, 0x3F4FB0), explained (0x3F5A44), used, and takes what Samus has, one after another (0x3F4A68, 0x3F5CA4, 0x3F3DFC, 0x3F4024), drains its pool (0x3F4DFC) and is over (0x3F488C), and how the level's script comes to it (0x235A78). With the states of
0x2FB07C. Compared after each: what both do, which of the parts of its model are there with which colors, its effects, how much DNA she has, the pools, what the blackboard has, and all that the part keeps.

Stood in for: actions (0x1E1FF8, 0x203F64, 0x19E888), her inventory (0x1C895C, 0x1A9FE0), the model's own part (0x3AB26C, 0x3AB28C, 0x5BC3A0, 0x586048, 0x586214, 0x5E0D98, 0x1BD000), effects (0x17FF4C, 0x26A488, 0x1B6054, 0x577320), the pools' own part (0x3A7340, 0x3A72A4), what fills
her up (0x2F9B90, 0x2F99FC, 0x2FAD44), the platform (0x519880) and the checkpoint (0x1802E0). The flash as one lights up is only looked at on the original's side: where it is, and how large. How the camera's file is played (0x2FA4A0) is only looked at, too, and compared in camera_around.py. What is heard is compared as both ask for it (sounds_noted.py), but not the piece of music. Not compared here, though ours has it: the lower screen's count (0x478138).
While it wants more it chooses a husk and lights it (0x335BF4, 0x335B40), and goes on when that was shown (0x335D70). What the HUD does about it (0x499B74) and that a flash on the map ends (0x50FF88) is only noted that it is asked for. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pool as pools  # noqa: E402
from pool import BOARD, value_of  # noqa: E402
from life import NAN, S0, bits, byte, guest, real, room, say, uc, word  # noqa: E402
import life as base  # noqa: E402
import panels_noted  # noqa: E402
import sounds_noted  # noqa: E402

SEAL, POOLS = b"LE_Seal", ("LE_HazarousPool", "LE_B")
FLASH = b"actors/props/systemmechdna/fx/systemflash.bcptl"
PLACES = {at + 4 * i: text(i + 1) for at, text in ((0x792954, lambda i: b"dna%02d" % i), (0x79297C, lambda i: b"cristal0%d" % i), (0x7929A4, lambda i: b"empty%02d" % i), (0x7929CC, lambda i: b"MP_DNABubbleMtl00_04%d" % i)) for i in range(10)}
NAMES = {**pools.NAMES, 0x750EE8: b"props/unlockarea/adn_orb.wav", 0x750EE0: b"props/unlockarea/adn_orb.wav", 0x750ED0: b"props/unlockarea/adn_insert.wav", 0x750ED8: b"props/unlockarea/adn_insert_loop.wav", **PLACES, 0x707C08: b"DNAMechIntroDone", 0x7086B8: b"ITEM_ADN", 0x708938: b"MP_FXMeshMtl00_00", 0x708D48: b"SMARTOBJECT", 0x707BF8: b"CurrentHusk", **{0x708C0C + 4 * i: each for i, each in enumerate((b"s020_area2", b"s025_area2b", b"s028_area2c", b"s030_area3", b"s033_area3b", b"s036_area3c", b"s040_area4", b"s050_area5", b"s060_area6", b"s065_area6b", b"s067_area6c"))}, 0x707C94: b"relaxon", 0x707C90: b"activating", 0x7084D8: b"LE_HazarousPool", 0x7084D4: b"HAZAROUSPOOL", 0x708F3C: b"USABLE",
         0x707D84: b"AfterDNAStatueEnable", 0x750EFC: FLASH, 0x708F48: b"useend", 0x708414: b"Grabber Track", 0x708230: b""}
KEPT = ((b"", b"entity_LE_Seal_usedDNA"), (b"", b"|LE_Seal"), (b"GAME", b"DNAMechIntroDone"), (b"GAME", b"CurrentDNAMechID"), (b"GAME", b"CurrentDNAMechScenario"), (b"GAME", b"CurrentDNAMechMax"), (b"GAME", b"CurrentHusk"))
PLACED, SIZED, TURNED, NOTHING = (guest.RETURN + 0xA00 + 0x10 * i for i in range(4))
HUSKS = (b"H0", b"H1", b"H2")
now, found = {}, collections.Counter()


def starts():
    assert uc.reg_read(S0) == 0xBF800000
    return say(f"play {'samus' if guest.arg(0) == now['her animation'] else 'seal'} '{guest.said(guest.arg(1))}' {guest.arg(2)}", 1)


def can_do():
    if guest.arg(2):
        guest.put(guest.arg(2), now["action"])
    return 1


def shows(on):
    def does():
        now["shown"][guest.said(guest.arg(1))] = on
        return 0
    return does


def four(at):
    return guest.words(at, 4)


def sets_color():
    assert guest.arg(2) == 1
    now["colors"][guest.said(guest.arg(1))] = four(guest.arg(3))
    now["changes"].pop((guest.said(guest.arg(1)), 1), None)
    return 1


def changes_color():
    if word(guest.arg(1)) not in guest.texts:             # the eleventh of its ten names
        found['no such place'] += 1
        return 0
    now["changes"][guest.said(guest.arg(1)), guest.arg(2)] = (*four(guest.arg(3)), uc.reg_read(S0))
    return 1


def tells_color():
    assert guest.arg(2) == 0
    guest.put(guest.arg(3), *now["colors"][guest.said(guest.arg(1))])
    return 1


def joint():
    guest.put(guest.arg(2), bits(5), bits(6), bits(7))
    return say(f"flash at {guest.said(guest.arg(1))}", 1)


def placed():
    assert list(guest.words(guest.arg(1), 3)) == [bits(5), bits(6), bits(7)]
    found["flash"] += 1
    return 0


def sized():
    assert list(guest.words(guest.arg(1), 3)) == [bits(1)] * 3
    return 0


def turned():
    assert list(guest.words(guest.arg(1), 3)) == [0] * 3
    return 0


def activates():
    its = now["effects"][now["names"][guest.said(guest.arg(1))]]
    if guest.arg(2):
        uc.mem_write(its + 0xE5, b"\1")
    if guest.arg(3) and byte(its + 0xE5):
        uc.mem_write(its + 0x112, b"\1")
    return 0


def goes_on():
    uc.mem_write(guest.arg(0) + 0xE5, bytes([guest.arg(1)]))
    return 0


def sets_item():
    assert guest.arg(1) == guest.hash_of(b"ITEM_ADN")
    now["dna"] = uc.reg_read(S0)
    found["taken"] += 1
    return 0


def finds_entity():
    name = guest.said(guest.arg(1))
    return {"LE_Seal": now["seal"], **now["pools"]}.get(name, 0)


def finds_part():
    at, name = guest.arg(0), guest.said(guest.arg(1))
    if name == "HAZAROUSPOOL":
        return at if at in now["pools"].values() else 0
    return {("SMARTOBJECT", now["platform"]): now["smart"], ("USABLE", now["seal"]): now["part"]}.get((name, at), 0)


def with_pool(what):
    def does():
        if guest.arg(0):
            now[what].add(next(name for name, at in now["pools"].items() if at == guest.arg(0)))
            found[what] += 1
            if what == "drains":                           # as the pool does, which `pool` compares
                panels_noted.now.update(locked=1, lit=(1, 0, 0, 1))
        return 0
    return does


def finishes():
    now["finished"] = 1
    return 0


def keeps():
    assert [guest.arg(3), *guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)] == [1, 0, 1, 0, 1]
    found["checkpoint"] += 1
    now["keeps"] = 1
    return say(f"keeps {guest.text_at(word(guest.arg(1))).decode()} {guest.text_at(word(guest.arg(2))).decode()}", 1)


def approaches():
    guest.put(guest.arg(2), now["seal name"])
    guest.put(guest.arg(3), now["wants"])
    return 1


def camera():
    """0x2FA4A0: around whom, which file, which of its cameras, how long back, to the other side, again and again"""
    assert guest.arg(1) == now["samus"]
    found["camera"] += 1
    other, loops = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 2)
    return say(f"camera '{guest.text_at(word(word(guest.arg(2)))).decode()}' '{guest.text_at(word(guest.arg(3))).decode()}' {uc.reg_read(S0):x} {other} {loops}")


def lights():
    assert (guest.arg(2), guest.arg(3)) == (1, 1) and guest.text_at(word(guest.arg(1))) in HUSKS
    now["lit"].add(guest.text_at(word(guest.arg(1))))
    return 0


def shows_husk():
    found["a husk is shown"] += 1
    now["enough"] = 4
    panels_noted.now.update(locked=1, lit=(0, 0, 0, 1))
    return 0


def flash_ends():
    now["flash ends"] = 1
    return 0


nothing = lambda: 0                                                                                          # noqa: E731
for at, its in {0x1E1FF8: starts, 0x203F64: can_do, 0x19E888: lambda: now["busy"], 0x3AB26C: shows(0), 0x3AB28C: shows(1), 0x5BC3A0: lambda: now["shown"].get(guest.said(guest.arg(1)), 0), 0x586048: sets_color, 0x586214: changes_color, 0x5E0D98: tells_color, 0x1BD000: joint,
                PLACED: placed, SIZED: sized, TURNED: turned, NOTHING: nothing, 0x1D7510: lambda: now["flash"], 0x1C534C: nothing, 0x17FF4C: activates, 0x26A488: lambda: now["effects"][now["names"][guest.said(guest.arg(1))]], 0x1B6054: goes_on, 0x577320: nothing,
                0x1C895C: lambda: real(now["dna"]), 0x1A9FE0: sets_item, 0x1A5654: lambda: now["samus"] if now["there"] else 0, 0x1C5E0C: finds_entity, 0x1E9878: finds_part, 0x1EB828: lambda: 1, 0x3A7340: with_pool("drains"), 0x3A72A4: with_pool("fills"), 0x519880: finishes,
                0x2F9B90: lambda: say("she is filled up"), 0x2F99FC: nothing, 0x2FAD44: nothing, 0x1802E0: keeps, 0x2251B8: approaches, 0x2FA4A0: camera, 0x1B5CB0: nothing, 0x57ADB4: nothing, 0x1CF684: nothing, 0x307608: nothing,
                0x478138: nothing, 0x50FF88: flash_ends, 0x499B74: shows_husk, 0x179E9C: lights, 0x1A4D30: nothing, 0x1AE614: nothing, 0x249974: nothing, 0x1ED404: lambda: guest.hash_of(b""), 0x1ED424: lambda: guest.hash_of(b""),
                0x1D9F34: lambda: guest.new_name(guest.arg(0), b"") and 0, 0x18F964: lambda: guest.ALLOCATOR, base.ASKED: lambda: say("the platform is told")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()
panels_noted.listen()


def keep(section, name, kind, value):
    key = room(4)
    guest.put(key, guest.hash_of(section))
    guest.put(at := room(4), value)
    guest.call(0x1DB19C if kind == "b" else 0x1DB444, BOARD, key, guest.new_name(room(4), name), at)


class Original:
    def __init__(self, wants, *texts):
        guest.begin()
        panels_noted.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, scenario := room(0x400))
        guest.new_name(scenario + 0xC, b"")
        guest.call(0x114D0C, BOARD)
        guest.put(0x76F278, husks := room(0x98C))
        self.husks = husks
        guest.put(husks, len(HUSKS))
        for i, name in enumerate(HUSKS):
            guest.name_text(husks + 4 + 0x40 * i, b"s010_area1" if i == 1 else b"")
            guest.name_text(husks + 4 + 0x40 * i + 0x28, name)
        now.update({"lit": set(), "enough": 0, "flash ends": 0})
        guest.put(0x76F2C8, room(0x500))
        guest.put(0x76F218, shared := room(0x100))
        guest.put(shared + 0x6C, rows := room(4), 1, 1)
        guest.put(rows, row := room(0x14))
        guest.put(row, guest.hash_of(FLASH), room(4))
        for at, values in ((0x7929F4, (0, 0, 0, 0)), (0x792A04, (0, 0, 0, bits(1))), (0x792A14, (0, 0, 0))):
            guest.put(at, *values)
        guest.call(0x3F61EC, room(0x270))
        self.part = part = uc.reg_read(guest.R[0])
        seal, samus, platform, its, model, held = room(0x1C8), room(0x1C8), room(0x1C8), room(0xCC), room(0x80), room(0x1C0)
        flash, table = room(0x100), room(0x60)
        guest.put(flash, table)
        for at, does in ((8, PLACED), (0xC, TURNED), (0x10, SIZED), (0x2C, NOTHING), (0x4C, NOTHING), (0x50, NOTHING)):
            guest.put(table + at, does)
        now.update(seal=seal, samus=samus, platform=platform, part=part, flash=flash, smart=room(0x260), action=room(0x40), shown={}, changes={}, busy=0, dna=0, there=1, drains=set(), fills=set(), finished=0, wants=0)
        now["colors"] = {"MP_FXMeshMtl00_00": (bits(1), bits(1), 0, bits(1))}
        now["pools"] = {each: room(0x1C8) for each in POOLS}
        guest.put(smart_table := room(0xB0), 0)
        guest.put(smart_table + 0xAC, base.ASKED)
        guest.put(now["smart"], smart_table)
        uc.mem_write(name := room(16), SEAL)
        now["seal name"] = name
        for entity in (seal, samus):
            guest.put(entity + 0x15C, animation := room(0x140))
            guest.put(animation + 8, entity)
            guest.put(animation + 0x30, room(0x150))
            guest.new_name(animation + 0x34, b"relax")
            guest.put(entity + 0x60, entity)
        now["her animation"] = word(samus + 0x15C)
        self.animation = word(seal + 0x15C)
        guest.new_name(seal + 0x3C, SEAL)
        guest.put(seal + 0x160, model)
        guest.put(seal + 0x11C, bits(1))
        guest.put(model + 0x30, held)
        guest.put(held + 0xF0, room(0x200))
        guest.put(seal + 0x194, room(0x108))
        now["names"], now["effects"] = {"blink": 0, "receive": 1}, [room(0x120), room(0x120)]
        for i, each in enumerate(now["effects"]):
            guest.put(each + 8, 6 << 24)
            guest.put(each + 0x114, room(0x48))
        guest.put(samus + 0x18C, room(8))
        self.hers, self.platforms = room(0xC), room(0xC)
        guest.put(self.hers, 0x6E6DEC, 100, samus)
        guest.put(self.platforms, 0x6E6DEC, 100, platform)
        guest.put(samus + 0x124, self.hers)
        guest.put(guest.GAME + 0xF0, self.hers)
        guest.new_name(part + 0x254, b"blink")
        guest.new_name(part + 0x258, b"receive")
        for at in (*range(0x6C, 0x98, 4), *range(0xA0, 0xCC, 4)):
            guest.new_name(its + at, b"a%x" % at)
        self.slot(0x14, its, 0)
        guest.put(part + 8, seal)                       # it empties that
        values = b""
        if wants >= 0:
            values = wants.to_bytes(4, "little") + b"".join(each.encode() + b"\0" for each in texts)
        given = base.Original.stream(None, values)
        guest.put(given + 0xC, 0)                       # from its start
        self.slot(0x24, given)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        base.out.clear()
        if what in ("begin", "reset"):
            used, explained, was_found = given
            if used < 100:
                keep(b"", b"entity_LE_Seal_usedDNA", "i", used)
            if explained < 2:
                keep(b"GAME", b"DNAMechIntroDone", "b", explained)
            if was_found < 2:
                keep(b"", b"|LE_Seal", "b", was_found)
            if what == "begin":
                self.slot(0x2C), self.slot(0x30)
            else:
                self.slot(0x4C, BOARD)
        elif what == "around":
            now["busy"], now["dna"], now["there"], belongs = given
            guest.put(self.part + 0xB4, self.platforms if belongs else 0)
        elif what == "step":
            real(given[0])
            self.slot(0x54)
        elif what == "use":
            self.slot(0x84, now["samus"])
        elif what == "husks":
            for i, met in enumerate(given):
                uc.mem_write(self.husks + 0x40 + 0x40 * i, bytes([met]))
        elif what == "shown":
            guest.call(0x335D70, self.husks)
        elif what == "approach":
            now["wants"] = given[0]
            guest.call(0x235A78, 0)
        elif what in ("may", "can", "hint"):
            base.out.append(f"answer {self.slot({'may': 0x8C, 'can': 0x90, 'hint': 0xC8}[what])}")
        elif what == "explained":
            guest.call(0x3F5A44, self.part)
        else:
            self.slot({"renew": 0x34, "find": 0x94, "receive": 0xD0, "comes": 0x104}[what])
        if now.pop("keeps", 0):
            guest.call(0x1A89C8, self.husks, BOARD)       # with the rest that a checkpoint writes
        p = self.part
        texts = " ".join(f"'{guest.text_at(word(p + at)).decode() if word(p + at) else ''}'" for at in (0x214, 0x228, 0x23C))
        lines = [*base.out, *sounds_noted.said(), panels_noted.said()]
        base.out.clear()
        lines.append(f"state {word(word(p + 0xD0) + 8) if word(p + 0xD0) else 8} {byte(p + 0x204)} {byte(p + 0x205)} {byte(p + 0x206)} {word(p + 0x208):x} {word(p + 0x20C):x} wants {word(p + 0x210)} found {byte(p + 0xC4)} {texts} default {guest.said(self.animation + 0x34)}")
        lines.append("model " + "".join(str(now["shown"].get(PLACES[at + 4 * i].decode(), 0)) for at in (0x792954, 0x79297C, 0x7929A4) for i in range(10)) + " "
                     + "".join(str(int(now["colors"].get(PLACES[0x7929CC + 4 * i].decode(), (0,) * 4)[3] != 0)) for i in range(10)))
        lines += sorted(f"changes {name} {which} " + " ".join(f"{each:x}" for each in values) for (name, which), values in now["changes"].items())
        lines.append("effects " + " ".join(f"{byte(at + 0xE5)}{byte(at + 0x112)}" for at in now["effects"]) + f" dna {now['dna']:x} drains {' '.join(sorted(now['drains']))} fills {' '.join(sorted(now['fills']))} finished {now['finished']}")
        in_use = word(self.husks + 0x984)
        lines.append(f"husks {''.join(str(int(each in now['lit'])) for each in HUSKS)} in use '{guest.text_at(word(in_use + 0x28)).decode() if in_use else ''}' {byte(self.husks + 0x989)}{byte(self.husks + 0x98A)} says {now['enough']} flash ends {now['flash ends']}")
        now.update({"enough": 0, "flash ends": 0})
        lines.append("kept " + " ".join(value_of(guest.hash_of(section), name) for section, name in KEPT))
        return lines


def an_around(rng, busy=None):
    a = rng.choice
    return "around", a((0, 0, 0, 1)) if busy is None else busy, a((0, bits(1), bits(1), bits(2), bits(3), bits(5), bits(0.5), bits(-1))), int(rng.random() < 0.95), int(rng.random() < 0.9)


def steps(rng, count):
    for _ in range(count):
        yield "step", rng.choice((bits(1 / 30), bits(1 / 30), bits(0.1), bits(0.1), bits(0.3), bits(0.65), bits(1), bits(3), 0, *((NAN,) if rng.random() < 0.02 else ())))


def kept(rng, wants):
    a = rng.choice
    return a((100, 0, 0, 1, max(wants, 0), max(wants - 1, 0))), a((2, 0, 1, 1)), a((2, 0, 1))


def requests(rng, wants):
    a = rng.choice
    yield an_around(rng)
    yield ("begin", *kept(rng, wants))
    yield ("husks", *(int(rng.random() < 0.4) for _ in HUSKS))
    for _ in range(rng.randrange(3, 9)):
        what = a(("used", "used", "used", "used", "found", "around", "reset", "renew", "may", "can", "hint", "receive", "approach", "explained", "step", "comes", "husks", "shown"))
        if what == "used":
            yield an_around(rng, 0)
            yield ("explained",)
            yield ("find",)
            yield from steps(rng, rng.randrange(1, 12))
            yield ("use",)
            for _ in range(rng.randrange(1, 40)):
                if rng.random() < 0.05:
                    yield a((an_around(rng), ("receive",)))
                if rng.random() < 0.04:
                    yield ("shown",)
                yield from steps(rng, 1)
        elif what == "found":
            yield ("find",)
            yield from steps(rng, rng.randrange(12))
        elif what == "around":
            yield an_around(rng)
        elif what == "reset":
            yield ("reset", *kept(rng, wants))
        elif what == "approach":
            yield "approach", a((1, 4))
        elif what == "step":
            yield from steps(rng, 3)
        elif what == "husks":
            yield ("husks", *(int(rng.random() < 0.4) for _ in HUSKS))
        else:
            yield (what,)


def main():
    rng = random.Random("seal")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(500):
        a = rng.choice
        wants = a((1, 1, 2, 3, 4, 8, 0, -1))
        texts = [a(("", "", "LE_B", "LE_None")), a(("", "x")), a(("", "LE_B", "LE_None"))][:a((1, 2, 3, 3, 3))]
        theirs, asked = Original(wants, *texts), []
        send("new", wants, *(f"'{each}" for each in texts))
        for line in requests(rng, wants):
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            found["state " + next(each for each in wanted if each.startswith("state")).split()[1]] += 1
            found["all"] += now["finished"]
            if wanted != got:
                raise SystemExit(f"wants {wants} {texts}, request {count}, after {asked[-12:]}\n  original {wanted}\n  ours     {got}")
    for each, least in {"taken": 200, "flash": 200, "drains": 60, "fills": 10, "all": 100, "camera": 100, "checkpoint": 200, "state 2": 50, "state 4": 50, "state 5": 200, "state 7": 50, "approach": 50, "a husk is shown": 50}.items():
        if found[each] < least:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['taken']} times DNA was taken, {found['drains']} pools drained")


if __name__ == "__main__":
    main()
