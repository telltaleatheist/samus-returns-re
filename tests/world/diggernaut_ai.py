#!/usr/bin/env python3
"""The AI of the Diggernaut without its attacks, its ring and its death, ours (src/game/world/diggernaut_ai.h) against the original's: what it is as it is renewed and begins (0x3DA038, 0x3DE640); how much room the fight's camera
gives it (0x5CAAC0) and what her armor answers (0x5CABFC); what a hit does to its head, and to an arm on the floor (0x3DD86C with 0x3D92B8, 0x256C50, 0x3D9618 and 0x3D9CF8); each step, on its feet and stunned (0x3DCF68, 0x6A7E08,
0x3D9854, 0x5C1314): when it gets up, which bombs it sets off and which it waits for (0x3DC45C, 0x3DB354, 0x2A4AEC); what it does as it hurt someone (0x3DA0D4) and as an attack begins (0x3D94F4); which way it turns whom it hurts,
and by which collider it hurts no one (0x420D30, 0x420C60); and what follows the scene of its death (0x3DAD48). Hits, bombs, boxes, times and what its action says are drawn; NaN are among them where a time or a place is compared.

Stood in for: as in `alpha_ai`, and an action's start (0x1E1FF8), whether one goes on (0x19E888), an action by its name (0x1BBCD4), a control of its tree (0x59C0BC) and where its joint is and is at rest (0x19DFBC, 0x5E0D10), a sound's start
(0x593378), a thing by its name (0x1C5E0C), a bomb that goes off or into the store (0x2A48C4, 0x1D71EC), and what a boss does at each step, as it is renewed, begins and hurt someone (0x2E941C, 0x2E7284, 0x2E98F8, 0x256BA8, 0x326564).
Not compared: the shares of its ring's two joints, and a bomb in the last stage, which counts by where the ring is: `diggernaut_ring` does. Not run, as there is neither a model nor an effect here: colors, parts of the model, effects, and the sound that comes with its lightning. They are looked at in `diggernaut_in_play`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

from unicorn import arm_const

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ai  # noqa: E402
from alpha_ai import BOSS, attack_choice, bits, byte, found, guest, now, out, real, room, uc, word  # noqa: E402

DIGGERNAUT, CONTROL, FACTORS, COLLISION, WALL = 0x787C74, 0x77A0A8, 0x787BCC, 0x790778, 0x78D7A4
NAMES = {0x708230: "", 0x708354: "FullBody", 0x708904: "Modify Collider State", 0x708918: "head", 0x733380: "fDamageManicMinerBotRotatingLaser", 0x73356C: "Manic Miner Bot Destroy Stun Bombs", 0x733570: "Stunned",
         0x733574: "stunstage1init", 0x733578: "stunstage2initleft", 0x73357C: "stunstage2initright", 0x733580: "stunstage1initfromvortex", 0x733584: "stunstage2initfromvortexleft",
         0x733588: "stunstage2initfromvortexright", 0x73358C: "Manic Miner Bot Absorption Vortex", 0x733590: "Manic Miner Bot Stop Head Rotation", 0x733594: "Manic Miner Bot Allow Bomb Damage",
         0x733598: "finalstuninit", 0x73359C: "finalstun", 0x7335A0: "finalstunend", 0x7335A4: "stunend", 0x7335A8: "head", 0x7335C0: "headringsmall", 0x7335C4: "headringbig", 0x7335C8: "headringdc",
         0x7335CC: "ROTATINGLASER1", 0x7335D0: "ROTATINGLASER2", 0x7335D4: "ABSORPTIONVORTEX", 0x7335D8: "leftarm01", 0x7335DC: "leftarm02", 0x7335E0: "leftarm03", 0x7335E4: "rightarm01", 0x7335E8: "rightarm02",
         0x7335EC: "rightarm03", 0x7335F8: "drillstun", 0x7335FC: "stun", 0x733600: "stunstage1", 0x733604: "stunstage2left", 0x73360C: "in", 0x733610: "drillleftstundownin", 0x733614: "drillrightstundownin",
         0x733618: "stun2leftarm", 0x73361C: "stun2rightarm", 0x733620: "drillstundownin", 0x733624: "stunrelax", 0x733628: "stundamage", 0x733638: "LE_PowerUp_Powerbomb", 0x733640: "elecrays", 0x733674: "drillleft",
         0x733678: "drillright", 0x73367C: "drillleftcircle", 0x733680: "drillrightcircle", 0x733894: "manicminerbotstunnedhead", 0x733898: "stundamage", 0x7049F8: "", 0x733634: "LE_ManicMinerWall", 0x7336B4: "WALLCONTROLLER", 0x733630: "demolish", 0x7336A8: "manicminerarm"}
TAGS = ("Stunned", "Manic Miner Bot Allow Bomb Damage", "Manic Miner Bot Destroy Stun Bombs", "Manic Miner Bot Absorption Vortex", "Modify Collider State")
CONTROLS = ("headringsmall", "headringbig", "leftarm01", "leftarm02", "leftarm03", "rightarm01", "rightarm02", "rightarm03")
ACTIONS = ("stunstage1init", "stunstage1", "stunstage2initleft", "stunstage2left", "finalstuninit")
# Its colliders here: name, kind, and whether it is a box.
ROWS = (("drillleftstundownin", "drillstundownin", 1), ("drillleftstundownin", "drillstundownin", 0), ("other", "drillstundownin", 1), ("drillrightstundownin", "drillstundownin", 1), ("drillleftstuninit", "drillstuninit", 1),
        ("drillrightstuninit", "drillstuninit", 0), ("drillleftstun", "drillstun", 0), ("drillrightstun", "drillstun", 0), ("stundamage001", "stundamage", 0), ("stundamage002", "stundamage", 0), ("head", "head", 0),
        ("drillleft", "drillleft", 1), ("drillright", "drillright", 1), ("drillleftcircle", "drillleftcircle", 0), ("drillrightcircle", "drillrightcircle", 0), ("manicminerbotstunnedhead", "manicminerbotstunnedhead", 0))
STATE = ((0xB0C, 4), (0xB10, 4), (0xB14, 4), (0xB18, 4), (0xB1C, 1), (0xB1D, 1), (0xB20, 4), (0xB28, 4), (0x1C0, 4))
WRECK = "manicminerarm", "other", "manicminerarm"   # its colliders
SETTINGS = (*range(0x778, 0x798, 4), *range(0x798, 0x7B0, 4))


def start():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2)}" + (" by the wreck" if guest.arg(0) == now["wreck"] else ""))
    return 1


def sound():
    volume, near, far, pitch = (uc.reg_read(getattr(arm_const, f"UC_ARM_REG_S{i}")) for i in range(4))
    guest.put(guest.arg(0), 0, 0)
    out.append(f"sounds {guest.said(guest.arg(3))} {volume:x} {near:x} {far:x} {pitch:x} {word(uc.reg_read(attack_choice.attack.SP) + 4)}")
    return guest.arg(0)


def bomb_goes_off():
    its = guest.arg(0)
    uc.mem_write(its + 0x2C4, b"\1")
    out.append(f"goes off {now['bombs'].index(its)}")
    return 0


def deleted():
    if guest.arg(0) not in now["gone"]:
        now["gone"].append(guest.arg(0))
    return 0


for each in (0x1D1240, 0x1D1230, 0x1C5428):
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
STANDS = {0x1E1FF8: start, 0x19E888: lambda: int(guest.said(guest.arg(1)) == now["goes_on"]), 0x1BBCD4: lambda: now["actions"].get(guest.said(guest.arg(2)), 0), 0x59C0BC: lambda: now["controls"].get(guest.said(guest.arg(1)), 0),
          0x593378: sound, 0x2A48C4: bomb_goes_off, 0x1D71EC: deleted, 0x1A5654: lambda: now["target"], 0x1C5E0C: lambda: now["things"].get(guest.said(guest.arg(1)), 0), 0x1B9B64: lambda: out.append(f"item {guest.arg(1)}") or 0,
          **{each: lambda: 0 for each in (0x2E941C, 0x2E7284, 0x2E98F8, 0x256BA8, 0x255EA8, 0x5E0D10, 0x326564, 0x19DFBC)}}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(alpha_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        for at in (0x733544, 0x733548):              # the names of two sounds are made when they are first asked for
            guest.put(at, 0)
        self.settings, self.its, self.target, self.life_of_her, self.its_life, self.part = room(0x7CC), room(0xF08), room(0x200), room(0x100), room(0x100), room(0x1EC)
        a, its = self.its, self.settings
        guest.put(its, 0x6DFA5C)
        guest.put(its + 0x30, 0)
        guest.call(0x43FD44, its)                    # its three stages
        guest.put(a, 0x6DA848)
        for offset in (0x28, 0x814, 0xA80, 0xB08):
            guest.put(a + offset, its)
        guest.new_name(its + 0x74C, b"")
        guest.new_name(its + 0x7B4, b"stunned")
        guest.put(a + 0xA84, 0x6CD150, 0, 0, 0, 2, a + 0xAC0, a + 0xAE4)
        guest.put(a + 0xAB8, 3, 0)
        for at, number, functions in ((a + 0xAC0, 1, (0, 0, 0x3D8F58)), (a + 0xAE4, 2, (0x3D9CF8, 0x3D9618, 0x3D9854))):
            guest.put(at, 0x6CE274, a + 0xA84, number)
            for offset, function in zip((0xC, 0x14, 0x1C), functions):
                if function:
                    guest.put(at + offset, a, function)
        guest.put(a + 0xB0C, bits(-1.0))
        now["is"] = {a: (BOSS, DIGGERNAUT)}
        for each in (a, self.its_life, self.part):
            guest.put(each + 8, self.entity)
        guest.put(self.entity + 0x12C, self.its_life)
        guest.put(self.entity + 0x16C, a)
        guest.put(self.entity + 0x15C, self.animations[0])
        for offset in (0x160, 0x194):
            guest.put(self.entity + offset, 0)
        guest.put(self.target + 0x12C, self.life_of_her)
        guest.put(0x76F320, room(0xC80))
        self.model = room(0x40)
        guest.put(self.model + 0x30, room(0x100))
        self.controls = {}
        for each in (*CONTROLS, "headringdc"):         # the last one's share is 0: its ring doesn't turn yet
            guest.put(at := room(0x40), 0)
            guest.put(at + 0x14, room(0x58))
            self.controls[each] = at
            now["is"][at] = (CONTROL,)
        self.rows, self.bodies, self.parts = room(0x1C * len(ROWS)), [], room(0x94)
        for i, (name, kind, box) in enumerate(ROWS):
            body, shape, row = room(0x90), room(0x54), self.rows + 0x1C * i
            guest.new_name(row, name.encode())
            guest.new_name(row + 4, kind.encode())
            guest.new_name(row + 8, b"")
            guest.put(row + 0x18, body)
            guest.new_name(body + 0x28, name.encode())
            guest.put(body + 8, self.parts)
            guest.put(body + 0x74, shape)
            guest.put(body + 0x88, 1)
            guest.put(shape, 0x6E74B8 if box else 0x6E74E0)
            self.bodies.append(body)
        guest.put(self.parts + 8, self.entity)
        guest.put(self.parts + 0x30, self.rows, len(ROWS))
        now["is"][self.parts] = (COLLISION,)
        self.item, self.level = room(0x200), room(0x600)
        guest.put(guest.GAME + 0x318, self.level)
        now.update(target=self.target, things={"LE_PowerUp_Powerbomb": self.item}, wreck=0, actions={}, controls=self.controls, goes_on="", bombs=[], gone=[])
        guest.put(self.entity + 0x1A0, self.parts)

    def shows(self):
        a = self.its
        at = word(a + 0xA8C)
        state = word(at + 8) if at else 0
        wanted = word(a + 0xAB8)
        out.append(f"is {state} {0 if wanted == 3 else wanted} " + " ".join(f"{word(a + each) if size == 4 else byte(a + each):x}" for each, size in STATE))
        out.append("shares " + " ".join(f"{word(word(self.controls[each] + 0x14) + 4):x}" for each in CONTROLS[2:]))
        out.append("layers " + " ".join(f"{word(each + 0x88) & 0xFFFF:x}" for each in self.bodies))
        out.append("gone " + " ".join(str(now["entities"].index(each)) for each in sorted(now["gone"])) if now["gone"] else "gone")

    def do(self, what, *given):
        a, its, entity = self.its, self.settings, self.entity
        if what == "settings":
            guest.put(its + 0x778, *given[:8])
            guest.put(its + 0x798, *given[8:14])
            guest.put(FACTORS, *given[14:21])
            guest.put(0x70EBF8, given[21])
            guest.put(its + 0xCC, given[22])
        elif what == "seconds":
            now["actions"] = {}
            for name, (there, seconds) in zip(ACTIONS, zip(given[::2], given[1::2])):
                if there:
                    guest.put(at := room(0x20), 0)
                    guest.put(at + 0x10, seconds)
                    now["actions"][name] = at
        elif what == "says":
            now["tags"][0].clear()
            now["tags"][0].update(each for i, each in enumerate(TAGS) if given[0] >> i & 1)
            now["goes_on"] = ("", "stunrelax", "finalstun")[given[1]]
            uc.mem_write(self.its_life + 0x51, bytes([given[2]]))
        elif what == "is":
            guest.put(a + 0xA8C, a + (0xAC0 if given[0] == 1 else 0xAE4))
            for (offset, size), value in zip(STATE, given[1:], strict=True):
                uc.mem_write(a + offset, value.to_bytes(size, "little"))
        elif what == "boxes":
            for i, body in enumerate(self.bodies):
                guest.put(body + 0x78, *given[4 * i:4 * i + 4])
        elif what == "layers":
            for body, layers in zip(self.bodies, given, strict=True):
                uc.mem_write(body + 0x88, layers.to_bytes(2, "little"))
        elif what == "bombs":
            now["bombs"], now["entities"], now["gone"] = [], [], []
            chain = 0
            rows = list(zip(*[iter(given)] * 5))
            for enabled, on, went_off, x, y in rows:
                bomb, body = room(0x2E0), room(0x1C8)
                guest.put(bomb, 0x6CCA6C)
                guest.put(bomb + 8, body)
                uc.mem_write(bomb + 0x18, bytes([enabled]))
                uc.mem_write(bomb + 0x2C4, bytes([went_off]))
                uc.mem_write(body + 0x1C4, bytes([on]))
                guest.put(body + 0xBC, 3)
                for offset, value in ((0x70, x), (0x80, y)):
                    guest.put(body + offset, value)
                now["bombs"].append(bomb)
                now["entities"].append(body)
            for bomb in reversed(now["bombs"]):
                guest.put(node := room(8), bomb, chain)
                chain = node
            guest.put(self.level + 0x210, chain)
        elif what == "her":
            guest.put(self.target + 0x12C, self.life_of_her if given[0] else 0)
            uc.mem_write(self.life_of_her + 0x48, bytes([given[0] == 2]))
            guest.put(self.life_of_her + 0x4C, bits(1.0 if given[0] == 3 else 0.0))
        elif what == "place":
            uc.mem_write(entity + 0xBC, b"\3")
            for offset, value in zip((0x70, 0x80, 0x90, 0xCC, 0xD0, 0xD4, 0xD8), given):
                guest.put(entity + offset, value)
        elif what == "hit":
            kinds, damage, touched, bomb, laser = given
            guest.put(hit := room(0x80), 0, damage, now["entities"][bomb] if bomb < len(now["entities"]) else entity)
            guest.put(hit + 0x20, self.bodies[touched] if touched < len(ROWS) else 0)
            guest.put(hit + 0x64, kinds)
            guest.new_name(hit + 0x68, b"fDamageManicMinerBotRotatingLaser" if laser else b"fDamageManicMinerBotGrab")
            guest.call(0x5CABFC, its, hit)
            out.append(f"armor {uc.reg_read(guest.R[0])}")
            guest.call(0x3DD86C, a, hit)
            out.append(f"answers {uc.reg_read(guest.R[0])} {word(hit + 4):x}")
            self.shows()
        elif what == "hurt":
            by, x, drawn = given
            now["random"] = [drawn]
            guest.put(hit := room(0x80), 0)
            guest.put(hit + 0x54, self.bodies[by] if by < len(ROWS) else 0)
            guest.call(0x3DA0D4, a, self.target, hit)
            guest.put(self.target + 0x70, x)
            guest.call(0x420C60, self.part, self.target, hit, turned := room(0xC))
            out.append("turns " + " ".join(f"{each:x}" for each in guest.words(turned, 3)))
            guest.put(guest.STACK_TOP - 64, self.bodies[by] if by < len(ROWS) else 0)
            guest.call(0x420D30, self.part, self.target, hit, 0)
            out.append(f"hurts {int(uc.reg_read(guest.R[0]) != 7)} {word(hit + 0x64):x}")
            self.shows()
        elif what == "attack":
            name, drawn = given
            now["random"] = [drawn]
            guest.new_name(self.their_settings[0] + 0x24, name.encode())
            guest.call(0x3D94F4, a, self.attacks[0])
            self.shows()
        elif what == "step":
            uc.reg_write(attack_choice.S0, given[0])
            guest.call(0x3DCF68, a)
            self.shows()
        elif what == "box":
            guest.put(box := room(0x18), *[bits(math.inf)] * 3, *[bits(-math.inf)] * 3)
            guest.call(0x5CAAC0, its, entity, box)
            out.append("box " + " ".join(f"{each:x}" for each in guest.words(box, 6)))
        elif what == "scene":
            there, controller, is_its, plays, collides, *layers, reacts, lives = given
            wreck, part, parts, rows = room(0x200), room(0x34), room(0x94), room(0x1C * len(WRECK))
            now["wreck"], now["things"]["LE_ManicMinerWall"], now["parts"] = room(0x20), wreck if there else 0, {(wreck, "WALLCONTROLLER"): part} if controller else {}
            now["is"][part] = (WALL,) if is_its else ()
            guest.put(wreck + 0x15C, now["wreck"] if plays else 0)
            guest.put(wreck + 0x1A0, parts if collides else 0)
            guest.put(parts + 8, wreck)
            guest.put(parts + 0x30, rows, len(WRECK))
            bodies = [room(0x90) for _ in WRECK]
            for i, (name, body) in enumerate(zip(WRECK, bodies)):
                guest.new_name(rows + 0x1C * i, name.encode())
                guest.put(rows + 0x1C * i + 0x18, body)
                guest.put(body + 8, parts)
                guest.put(body + 0x88, layers[i])
            uc.mem_write(self.life_of_her + 0x50, bytes([reacts]))
            uc.mem_write(self.its_life + 0x51, b"\1")
            guest.put(entity + 0x12C, self.its_life if lives else 0)
            guest.call(0x3DAD48, a)
            guest.put(entity + 0x12C, self.its_life)
            handle = word(part + 0x30)
            out.append(f"scene {int(handle != 0 and word(handle + 8) == entity)} {byte(self.life_of_her + 0x50)} {byte(self.its_life + 0x51)} " + " ".join(f"{word(each + 0x88) & 0xFFFF:x}" for each in bodies))
            now["things"].pop("LE_ManicMinerWall")
        elif what == "renew":
            guest.put(a + 0x1C0, 0)                  # as what all AIs do then has it
            guest.call(0x3DA038, a)
            self.shows()
        elif what == "begin":
            now["random"] = [given[0]]
            guest.put(entity + 0x160, self.model)        # only here: the rest of it would ask for colors
            guest.call(0x3DE640, a)
            guest.put(entity + 0x160, 0)
            self.shows()
        done = out[:]
        out.clear()
        return done


def requests(rng, random_of):
    a = rng.choice
    nan = lambda *all: bits(a((*all, float("nan")) if rng.random() < 0.05 else all))                 # noqa: E731
    pairs = [a(((2, 2), (2, 3), (1, 4), (3, 2))) for _ in range(3)]
    yield ("settings", *(bits(a((1000, 500.7, 40.5, 2000))) for _ in range(6)), bits(1.5), bits(a((8, 2))), *(each for pair in pairs for each in pair), *(bits(rng.uniform(0, 3)) for _ in range(7)), bits(a((1, 1, 0.5))), rng.randrange(5))
    yield ("renew",)
    yield "begin", random_of()
    for _ in range(14):
        yield "seconds", *(each for _ in ACTIONS for each in (a((0, 1, 1, 1, 1, 1)), bits(a((1, 3.3, 7.7)))))
        x, y = rng.uniform(-900, 900), rng.uniform(-900, 900)
        yield "place", *map(bits, (x, y, a((0, 30.0)), 300, 400, 100, 200))
        boxes = [(x + rng.uniform(-500, 400), y + rng.uniform(-200, 100)) for _ in ROWS]
        yield "boxes", *(bits(each) for left, low in boxes for each in (left, low, left + 220, low + 150))
        yield "layers", *(a((0, 1, 0x100, 0x101, 0x40)) for _ in ROWS)
        yield "box"
        bombs = []
        for _ in range(rng.randrange(5)):
            left, low = boxes[a((0, 0, 1, 2, 3, 3, 4, 4, 5))]
            bombs.append((a((1, 1, 1, 1, 0)), a((1, 1, 1, 1, 0)), a((0, 0, 0, 1)), nan(left - 1, left, left + 100, left + 100, left + 100, left + 220, left + 221), nan(low + 75, low + 75, low + 75, low - 1, low + 150, low + 151)))
        yield "bombs", *(each for bomb in bombs for each in bomb)
        yield "her", a((0, 1, 1, 1, 2, 3))
        for _ in range(12):
            if rng.random() < 0.4:
                yield ("is", a((1, 2)), nan(-1, 0, 1, 40, 900), nan(0, 3, 10.9, 18.6, 30), rng.randrange(4), rng.randrange(4), a((0, 0, 1)), a((0, 0, 1)), nan(0, 0.01, 0.2), rng.randrange(3), a((0, 0, 1, 1, 2)))
            yield "says", a((0, 0, 3, 3, 1, 7, 1 << rng.randrange(5), 17, rng.randrange(32))), a((0, 0, 0, 1)), a((0, 0, 0, 2))
            kinds = a((1, 4, 8, 0x10, 0x10, 0x10, 0x8000, 0x8001, 0x8080, 0x8480, 0x8400, 0x80, 0x88, 0x20, 0x400, 1 << rng.randrange(25)))
            yield "hit", kinds, nan(rng.uniform(1, 400)), a((0, 0, 3, 3, rng.randrange(len(ROWS) + 1))), rng.randrange(max(len(bombs), 1)), a((0, 1))
            if rng.random() < 0.4:
                yield "hurt", rng.randrange(len(ROWS) + 1), nan(x, x - 10, x + 10), random_of()
            if rng.random() < 0.3:
                yield "attack", a(("ROTATINGLASER1", "ROTATINGLASER2", "ABSORPTIONVORTEX", "GRAB", "ROCKTHROWING")), random_of()
            yield "step", bits(a((1 / 60, 1 / 60, 0.5, 5)))
        for left in (0, 1):                          # the end of its head's life while it draws her in
            yield "is", 1, bits(1.0), 0, 0, 0, left, 0, 0, 0, a((0, 1, 1))
            yield "says", 8, 0, 0
            yield "hit", 4, bits(500.0), 0, 0, 0
            yield "step", bits(1 / 60)
        for _ in range(4):
            yield "scene", *(a((0, 1, 1, 1)) for _ in range(5)), *(a((0, 1, 0x80, 0x100, 0x181)) for _ in WRECK), a((0, 1)), a((0, 1, 1))
        if rng.random() < 0.2:
            yield ("renew",)


def main():
    rng = random.Random("diggernaut_ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(60):
        theirs = Original()
        send("new")
        last, given = [], {}
        for line in requests(rng, lambda: int(send("random", rng.randrange(1, 1 << 31))[0])):
            if line[0] == "hit" and line[1] & 0x10 and word(theirs.its + 0x1C0) == 2:
                continue                                 # a bomb in the last stage counts by where the ring and its three bombs are
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(" ".join(each.split()[:2]) for each in wanted if each.split()[0] not in ("shares", "layers", "turns", "box"))
            given[line[0]] = line
            last = (last + [line])[-6:]
            if wanted != got:
                raise SystemExit(f"request {count}: {last}, {[given.get(each) for each in ('place', 'boxes', 'bombs', 'her', 'seconds')]}\n  original {wanted}\n  ours     {got}")
    for case in ("is 1", "is 2", "armor 5", "answers 1", "answers 7", "hurts 0", "hurts 1", "sounds actors/autrack/autrack_bumped_01.wav", "sounds actors/autrack/autrack_bumped_02.wav", "goes off", "plays demolish", "scene 0", "scene 1",
                 "item 0", *(f"plays {each}" for each in ("stunstage1init", "stunstage2initleft", "stunstage2initright", "stunstage1initfromvortex", "stunstage2initfromvortexleft", "stunstage2initfromvortexright", "finalstuninit",
                                                           "finalstunend", "stunend", "stunrelax", "stun2leftarm", "stun2rightarm"))):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['plays stun2leftarm']} left and {found['plays stun2rightarm']} right arms lost, {found['plays stunrelax']} waits for a bomb, {found['goes off']} set off")


if __name__ == "__main__":
    main()
