#!/usr/bin/env python3
"""Samus walks, runs and turns with the stick, ours (src/game/world/samus_movement.h) against the original's whole step (0x2C6478) with 0x2C50B8,
0x2C7A18, 0x2C4AD4, 0x2C571C, 0x2C89AC, 0x32A308, 0x344EFC, 0x345384, 0x345634, 0x345A24 and 0x2CA3FC, and the actions that these start, which
carry her. After each step all that her movement holds, where she is, which action plays in each half of her and how far into it are compared.

She jumps with the button too, in "jumps" and "jumps_real": 0x2CB7B0, 0x2CC388, 0x2C5A64 and 0x2C8418; in "walls" and
"walls_real" off walls: 0x2C5E70, and beside oil 0x5A9C7C; in "crouches" and "crouches_real" she crouches and stands up: 0x2C984C and 0x2C6C1C.

In "aims" and "aims_real" she has the original's aim, from its constructor (0x2A22B4), and a gun, whose fields are drawn: 0x2A2128, 0x2A21B4 with 0x29ED48,
which state she aims in (0x2A2010, 0x6A6388, 0x29F228), 0x2A127C, 0x5A7724, 0x3BA7A8 and 0x2A1138. What the aim holds and the animation that each half of her takes
for it are compared too. Not covered, as this file answers in place of the original:
- what the laser (0x29F608) shows, as there is no part for effects: how long it waits is compared, and aim_laser.py has the rest;
- 0x1D42CC, her model brought up to date at once: nothing;
- 0x2184F0, where an action's animation is kept: an object for each entry;
- what the gun and the lock are told (0x2AC8B8, 0x2AB1A0, 0x2AD274, 0x2A1370): nothing.
Her movement (0x2C6478) asks the same aim and gun, with 0x2C8230, and hears event 182 (0x2C86B4). In the other modes both do nothing.
The lock comes in "locks" alone, and off never. With a gun of hers it is told before she becomes the ball: 0x2CA734 with 0x2AAA18 and 0x2A1A94.
The events come without their "Time", and in "aims_real" there are none and the gun's fields stay.

In "frees" and "frees_real" she also aims freely, with L held for long: 0x5A72A8, 0x2A045C, 0x29EC28, 0x2A1C5C, 0x5A7CE8, 0x5A7B7C, 0x34598C and 0x29F244.

In "shoots" and "shoots_real" she fires: a gun part and a part "FIRE" from the original's constructors, heard and told as their 0x2A92B0 and the aim's
0x2A0678 make it, with the power beam's gun alone. A step is the original's: aim, movement, gun (0x2AC8D4 with 0x2A7FE0 and 0x2AC270), action, model, "FIRE"
(0x2BD17C with 0x2B07D0), and after them the shots (0x273E94). What the gun and the part hold and every shot are compared too. Stood in for there: whether the gun
can charge (0x5CC460: no), effects (0x51AE18, 0x547920), scripts (0x20F0F0), the map on the touch screen, how the shots are drawn, and that the
place behind a shot is off the screen (0x5DECBC). She has the input part's attention all the time.

While she aims freely her shots also look for who is near her aim (0x5A65C0, 0x5A68C8), and there is nobody; near_aims.py has it with creatures.

In "locks" and "locks_real" there is also a creature that she is locked on now and then, as after a blow of hers: 0x2A1370, 0x2A1330, 0x2A0AB0, 0x2A082C, 0x2A0940,
0x2A0D50, 0x5A82F8, 0x5A7C48 and 0x29EFA0. It plays what she plays and has her joints, so its actions' tags are drawn like hers. Now and then it is frozen, which keeps her locked on it without a tag. Not covered: the camera "MELEE", and the queen.

"drawn": drawn actions, their tags and animations, on drawn floors with a drawn stick. "real": her own model, tree, actor file and animations on the
floors of the player's own first level. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM.

The movement (movements.py) and the actions (actions.py) each have an original of their own here, with what each replaces of it, but both on one memory:
what the first calls of the actions' is run by the second."""
import math
import mmap
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / each) for each in ("tests", "tools", "tests/graphics", "tests/world")]
import ctypes  # noqa: E402
import unicorn  # noqa: E402
import harness.original as harness  # noqa: E402
from harness.uncounted import without_count  # noqa: E402

SHARED = {}


def one_memory(uc, at, size, perms=unicorn.UC_PROT_ALL, own=unicorn.Uc.mem_map):
    """Mapped as ever, but what isn't code is the same for both."""
    if at in (harness.TEXT, harness.RODATA, harness.RETURN):
        return own(uc, at, size, perms)
    if at not in SHARED:
        SHARED[at] = mmap.mmap(-1, size + 0x4000)
    return uc.mem_map_ptr(at, size, perms, ctypes.addressof(ctypes.c_char.from_buffer(SHARED[at])))


unicorn.Uc.mem_map = one_memory
import actions  # noqa: E402
import movements  # noqa: E402
import sounds_noted  # noqa: E402
from movements import Both, SAMUS, a_box, a_file, a_floor, floats, found, guest, made_up_samus, real, start, stick, word  # noqa: E402

files, trees = actions.files, actions.trees
without_count(files.uc)
actions.NAMES.update({0x708104: "crouchshotend", 0x708B90: "relaxshotend"})
files.HEAP = harness.MEMORY + 0x500000                          # below it the movement's
files.STACK_TOP = actions.steps.scene.animations.STACK_TOP = harness.STACK_TOP - 0x10000                   # and above it, while the movement waits
SPOT = files.SCRATCH + 0x7F0
HERE = (0x1ED38C, 0x1ED304, 0x5B33F8, 0x353AF8, 0x35153C, 0x344EFC, 0x2C4AD4, 0x2C89AC, 0x1BECA4, 0x1E1FF8)   # what movements.py answers for the original
THERE = (0x1E1FF8, 0x5B4078, 0x5B4248, 0x5B3938)                # run by the actions' original
MODEL_TOLD = (0x1733B0, 0x173384)                               # where she is and how she stands; it isn't drawn
for each in (*HERE, 0x5B3750, 0x2C8230):                         # her action of a name that moves her; the last is a spin's end by her gun
    guest.uc.hook_del(guest.HOOKS.pop(each))


def handle_of(thing):
    """One that nothing lets go of."""
    at = guest.allocate(12)
    guest.put(at, 0, 100, thing)
    return at


def run_there(address):
    def its():
        sp = guest.uc.reg_read(files.SP)
        for each in (files.arm.UC_ARM_REG_S0, files.arm.UC_ARM_REG_S1):
            files.uc.reg_write(each, guest.uc.reg_read(each))
        moving = movements.current
        before = moving.real_aim and word(moving.entity + 0x1A8) == moving.real_aim
        if moving.real_aim:
            moving.aims_with(True)                              # an action that begins takes its animation by her aim
        answer = files.call(address, *map(guest.arg, range(4)), *guest.words(sp, 4))
        if moving.real_aim:
            moving.aims_with(before)
        return answer
    return its


for each in (0x354294, 0x186814):                               # the actions for water, and no longer
    guest.CALLED[each] = run_there(each)
    guest.HOOKS[each] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
for each in (*THERE, *MODEL_TOLD):
    guest.CALLED[each] = run_there(each) if each in THERE else lambda: 0
    guest.HOOKS[each] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
files.CALLED[0x2A127C] = lambda: 0                              # her aim, brought up to date
NO_AIM = files.uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x2A127C, end=0x2A127C)
NOT_IN_LOW = "Ignore Slomo In Low Water"                        # of an action: slowed only while the chest is under
DOES_NOTHING = guest.RETURN + 0xA20                             # a function that only returns
POWER_BEAM, GUN_NUMBERS, SHOT = 0x79001C, 0x78FAC4, 0x1BC       # two tunables, and a shot's size
FIRE, SCENARIO, COLLIDING, SAMUS_NODE, ANIMATED_NODE, BLOCKS = 0x78F92C, 0x79BF74, 0x790778, word(0x123188), 0x779CB0, 0x798340   # six classes
AIMS = [b"", b"up", b"frontup", b"front", b"frontdown", b"down"]


def name(text):
    """The movement's names are the actions' own."""
    if text not in guest.ids:
        at = guest.ids[text] = word(files.name_of(text.decode("latin-1"), SPOT))
        guest.texts[at] = text
    return guest.ids[text]


guest.name = name


def high_jump_shown():
    if guest.texts[word(guest.arg(1))] != b"highjump" or guest.arg(0) != EFFECTS or guest.arg(2) != 1 or guest.arg(3) != 1:
        raise SystemExit("another effect than that of the high jump")
    shown.append(1)
    return 0


EFFECTS, shown = guest.RETURN + 0xA40, []                       # her part for effects, of which only 0x1C5C40 is asked
guest.CALLED[0x1C5C40] = high_jump_shown
guest.HOOKS[0x1C5C40] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1C5C40, end=0x1C5C40)


def oil_shown():
    its = movements.current
    if guest.arg(1) != its.moving + 0x388:
        raise SystemExit("another effect than that of oil")
    its.slipped.append("oilimpact" + movements.bits(*(guest.uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(10))))
    found["times she slips on oil"] += 1
    return 0


def dust_taken():
    if guest.arg(0) != EFFECTS or guest.arg(1) or guest.arg(3):
        raise SystemExit("dust from elsewhere")
    guest.put(0x70813C, name(b"DC_Floor"))
    movements.current.slipped.append("dust " + guest.texts[word(guest.arg(2))].decode())
    return DUST


def dust_put():
    its = movements.current.slipped
    if guest.arg(0) != EFFECTS or guest.arg(1) != DUST or guest.arg(2) != 3 or guest.arg(3) != word(name(b"DC_Floor")):
        raise SystemExit("dust put elsewhere")
    its[-1] += " DC_Floor" + movements.bits(*(guest.uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(6)))
    return 0


def dust_let_go():
    if guest.arg(1) != DUST:
        raise SystemExit("another effect than the dust")
    movements.current.slipped[-1] += " flies"
    found["puffs of dust as she lands"] += 1
    return 0


DUST = guest.RETURN + 0xA60
for at, answers in ((0x2657FC, dust_taken), (0x269F7C, dust_put), (0x2673EC, dust_let_go)):
    guest.CALLED[at] = answers
    guest.HOOKS[at] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
for at, part in ((0x2CC95C, EFFECTS), (0x2CCBB0, 0)):                 # she has that part only while the dust is asked for
    guest.uc.hook_add(guest.UC_HOOK_CODE, lambda *_, part=part: guest.put(movements.current.entity + 0x194, part), begin=at, end=at)
guest.CALLED[0x1A058C] = oil_shown
guest.uc.hook_del(guest.HOOKS.pop(0x5A9C7C))


def made(by):
    guest.call(by, files.ALLOCATOR)
    return guest.uc.reg_read(guest.R[0])


class Original(movements.Original):
    def __init__(self, walls, in_use):
        self.slipped = []
        super().__init__(walls, in_use)
        for at, text in ((0x74EDB0, b"WhileAimPressed"), (0x74EDB4, b"relaxanalogwideturn"), (0x74ED94, b"Set Action If Charging"),   # 0x6199F8, 0x619A10
                         (0x749E14, b"Gun Unpossess Check Cant Fire"), (0x749E18, b"Buffer Input Action"), (0x749E1C, b"Buffer Input Action Forbidden"),
                         (0x707FA8, b"Cant Charge"), (0x708710, b"ITEM_WEAPON_CHARGE_BEAM"), (0x749C44, b"Gun Check Back Hang Distance"), (0x749C3C, b"Gun Check Back Analog Distance"), (0x749C40, b"Gun Check Back Analog Fall Distance"),
                         (0x708168, b"Default"), (0x74ED8C, b"highjump"), (0x708494, b"Hang"), (0x708574, b"Ignore Hang"),
                         (0x74D920, b"Change Character Collider"), (0x708020, b"Collider"), (0x708E94, b"Time"), (0x74ED90, b"LockViewDirChange")):
            guest.new_name(at, text)

    def room(self, what, size):
        part = actions.the["part"]
        there = {"entity": word(part + 8), "kind": word(word(part + 8) + 0x5C), "action": part}
        return there.get(what) or super().room(what, size)

    real_aim = None

    def with_aim(self, settings):
        """An aim as its constructor and its reset (0x2A2128) leave it, and a gun."""
        self.says_bounds = bool(movements.byte(self.game + 0x12E))   # as may_hang() has it
        self.real_aim, self.real_gun, its = guest.allocate(0x270), guest.allocate(0x400), guest.allocate(0x64)
        for at, size in ((self.real_aim, 0x270), (self.real_gun, 0x400), (its, 0x64)):
            guest.uc.mem_write(at, bytes(size))
        guest.uc.mem_write(its + 0x50, settings[:4] + settings[16:] + settings[4:16])
        guest.call(0x2A22B4, self.real_aim)                        # its constructor, with the four states
        guest.put(self.real_aim + 8, self.entity)
        guest.put(self.real_aim + 0xFC, its)
        guest.uc.mem_write(self.real_aim + 0x11C, settings[16:])   # as 0x2A2284 does
        guest.call(0x2A2128, self.real_aim)
        guest.uc.mem_write(self.real_gun + 0xA4, b"\1")
        guest.new_name(word(0x2A1274), b"Time")
        guest.put(0x77B7E8, *guest.words(0x601B64, 12))            # what a static initializer puts there, 0x60194C
        self.no_gun = word(self.entity + 0x1A4)
        guest.put(self.entity + 0x150, self.moving)
        self.aims_with(True)

    def aims_with(self, real_ones):
        guest.put(self.entity + 0x1A4, *((self.real_gun, self.real_aim) if real_ones else (self.no_gun, self.aim)))

    fires = level_part = None

    def with_gun(self, numbers):
        """A gun part, the part "FIRE" and the power beam's gun as their constructors leave them, each asked to hear the others; and no shot yet."""
        self.real_gun, self.fires, gun = self.room("gun", 0x178), made(0x2BD0BC), made(0x2AF698)
        guest.call(0x2AD938, self.real_gun)
        its = self.room("its", 0x30)
        for each in (self.real_gun, self.fires):
            guest.put(each + 8, self.entity)
            guest.put(each + 0x28, its)
        guest.put(gun + 0xC, self.entity)
        guest.uc.mem_write(gun + 0x18, numbers[20:24])
        self.beam = gun
        guest.put(self.real_gun + 0x9C, gun)
        guest.uc.mem_write(POWER_BEAM + 0x38, numbers[:8])
        for at, first in ((0x48, 8), (0x4C, 12), (0x64, 16)):
            guest.uc.mem_write(POWER_BEAM + at, numbers[first:first + 4])
        guest.uc.mem_write(GUN_NUMBERS + 0x38, numbers[24:40])
        self.shots, self.level_part, creature = self.room("shots", 0x26C44), self.room("level", 0x90), self.room("nobody", 0x1C8)
        guest.call(0x10F86C, self.shots)
        guest.put(0x76F31C, self.shots)
        guest.put(self.level_part + 8, creature)
        guest.put(self.level_part + 0x28, self.room("settings", 0x50))
        guest.put(handle := self.room("handle", 0xC), 0, 1, self.entity)
        guest.put(self.game + 0xF0, handle)                         # who plays
        guest.put(self.entity + 0x14C, self.moving)
        guest.put(word(word(self.entity + 0x160) + 0x30) + 0xE8, actions.the["thing"])   # the model once more
        self.aims_with(True)
        guest.CALLED[0x1E9878] = lambda: self.fires
        guest.call(0x2A92B0, self.real_gun)
        guest.call(0x2A0678, self.real_aim)
        guest.uc.mem_write(self.real_aim + 0x1A8, b"\1")          # its property's own value

    def shots_now(self):
        """All that fly and one more, which may have ended at once."""
        first = word(self.shots)
        flying = [i for i in range(50) if movements.byte(first + SHOT * i + 0xBA)]
        for i in range(min(50, max(flying, default=-1) + 2)):
            at = first + SHOT * i
            shooter, byte, words = word(at + 0x5C), movements.byte, guest.words
            if not shooter or not word(shooter + 8):                # it was never fired
                continue
            yield f"shot {i}" + movements.bits(byte(at + 4), byte(at + 5), *words(at + 8, 6), *words(at + 0x28, 12), word(at + 0x60), *words(at + 0x64, 15), byte(at + 0xB8), byte(at + 0xB9),
                                               byte(at + 0xBA), *words(at + 0xBC, 2))

    def fired(self):
        gun, fires, byte = self.real_gun, self.fires, movements.byte
        yield "gun" + movements.bits(byte(gun + 0xA6), word(gun + 0xA8), byte(gun + 0xAC), word(gun + 0xB0), byte(gun + 0xC8), byte(gun + 0xDA), word(self.beam + 0x20))
        yield "charge" + movements.bits(byte(gun + 0xAD), *guest.words(gun + 0xC0, 2), word(gun + 0xCC), byte(gun + 0xD1), byte(gun + 0xD9), byte(gun + 0xD0))
        yield "fires" + movements.bits(int(word(fires + 0x30) != 0), byte(fires + 0x34), word(fires + 0x38), byte(fires + 0x3C), byte(fires + 0x3D))
        yield from self.shots_now()

    def may_hang(self):
        """Edges hold her, and no boss is fought (0x76F228)."""
        for at, text in ((0x7084AC, b"hanginit"), (0x7084B0, b"hanginitback"), (0x769AB4, b"hangshotfireinit"), (0x769AB8, b"hang2fall"), (0x70849C, b"Hang Shot"),
                         (0x707FAC, b"Cant Fire"), (0x707F10, b"blockhang"), (0x7088A8, b"meleehang"), (0x708354, b"FullBody"), (0x708418, b"Grapple"), (0x708540, b"Ignore Climb"), (0x7084A4, b"hangclimb"), (0x7084A8, b"hangclimb2mb"), (0x708008, b"climb1m2mb"), (0x70800C, b"climb2m2mb"), (0x7084BC, b"hangshotend"), (0x708B40, b"queen"), (0x7089C4, b"manicminerbot"), (0x708158, b"DC_RootMotion")):
            guest.new_name(at, text)
        guest.uc.mem_write(self.game + 0x12E, b"\1")
        guest.put(0x76F228, self.room("bosses", 0x98))
        guest.put(0x7C3E48 + 0xB8, 0x3F400000)          # the Grapple Beam's share of gravity, as the probe has it

    has_actions = True

    def do(self, what, a, b, more):
        part = actions.the["part"]
        if what == "~":                  # as there, and b: 8, 16, into one more water, out of one, with the actions for that
            super().do(what, a, b, more)
            before = word(part + 0x128)
            for bit, function in ((8, 0x252EDC), (16, 0x15C97C)):
                if b & bit:
                    guest.call(function, word(movements.finds.THE_GAME) + 0x100, 0)
            found["actions changed for water"] += word(part + 0x128) != before
            return self.lines()
        if what == "G":
            self.with_gun(more)
            guest.uc.mem_write(self.beam + 0x40, bytes([a]))            # it can charge, and she has the Charge Beam
            self.charges = b
            guest.put(self.entity + 0x18C, self.stick)
        elif what == "9":                # her charge, a: 1, it is full at once, as her melee makes it, 2, it is another number of seconds
            if a & 2:
                guest.uc.mem_write(self.real_gun + 0xCC, more)
            if a & 1:
                movements.with_float(-1)
                guest.call(0x2ABAB4, self.real_gun)
                found["charges filled at once" if guest.uc.reg_read(guest.R[0]) else "charges not filled"] += 1
        elif what == "g":                # what her gun hears, digits of base 4 for each event: a of the fire button, b of the jump's
            rows = [(bit, digit) for bit, digits in ((4, a), (0x20, b)) for digit in digits_of(digits)]
            guest.uc.mem_write(self.heard + 0x180, b"".join(struct.pack("<HBx5f", bit, digit, 0, 0, 0, 0, 1) for bit, digit in rows))
            guest.put(self.real_gun + 0x60, len(rows), self.heard + 0x180)
        elif what == "Z":
            before = word(self.fires + 0x30), movements.byte(self.real_gun + 0xAC), now_played()
            charging = movements.byte(self.real_gun + 0xC8)
            movements.with_float(struct.unpack("<f", more)[0])
            guest.call(0x2AC8D4, self.real_gun)
            asked = word(self.fires + 0x30) != 0 and not before[0]
            found["shots asked for"] += asked
            found["of them charged"] += asked and movements.byte(self.fires + 0x3C)
            found["of them with a charge given her"] += asked and movements.byte(self.fires + 0x3D)
            found["charges begun"] += not charging and movements.byte(self.real_gun + 0xC8)
            found["charges ended"] += charging and not movements.byte(self.real_gun + 0xC8)
            found["charges that wait to be fired"] += movements.byte(self.real_gun + 0xAD) and movements.byte(self.real_gun + 0xC8)
            found["of them kept from the step before"] += asked and before[1]
            found["of them with an action of their own"] += asked and now_played() != before[2]
            found["shots kept for the next step"] += movements.byte(self.real_gun + 0xAC)
        elif what == "q":
            asked, flew = word(self.fires + 0x30) != 0, sum("shot" in each for each in self.shots_now())
            aims = movements.byte(actions.nodes()[0] + 0xA9)
            for each in self.colliders:
                guest.put(each + 8, self.level_part)
            speed = bytes(guest.uc.mem_read(self.moving + 0x94, 4))
            if a:
                guest.uc.mem_write(self.moving + 0x94, floats(math.nan))
            movements.with_float(struct.unpack("<f", more)[0])
            guest.call(0x2BD17C, self.fires)
            guest.uc.mem_write(self.moving + 0x94, speed)
            fired = word(self.beam + 0x20) == word(self.game + 0x1860)
            if asked:
                found["shots fired" if fired else "shots that the gun held back"] += 1
            if asked and fired:
                found["fired with a speed that is no number"] += a
                found["fired aiming " + (AIMS[aims].decode() or "nowhere" if aims < 6 else "where no name is")] += 1
                found["fired running, falling or jumping"] += word(self.moving + 0x90) & 0x7FFFFFFF != 0 or word(self.moving + 0x94) & 0x7FFFFFFF != 0
            movements.with_float(struct.unpack("<f", more)[0])
            guest.call(0x273E94, self.shots)
            for each in self.colliders:
                guest.put(each + 8, 0)
            if asked and fired:
                found["ended as they were fired"] += sum("shot" in each for each in self.shots_now()) == flew
        elif what == "Y":
            self.with_aim(more)
        elif what == "H":
            rows = [(bit, value) for i, (bit, value) in enumerate(zip((0x1000, 0x2000, 0x40), (*struct.unpack("<2f", more), 1))) if a & 1 << i]
            guest.uc.mem_write(self.heard + 0x100, b"".join(struct.pack("<HBx5f", bit, b, 0, 0, 0, 0, value) for bit, value in rows))
            guest.put(self.real_aim + 0x140, len(rows), self.heard + 0x100)
        elif what == "*":                # whom she may be locked on, a: 1, it has life, 2, actions, 4, a joint to aim at, 8, a model, 16, she is from now on, 32, no longer, 64, it is gone, 128, an action of hers says so; b: its state
            self.lock_parts = whom, life, ai, its = self.lock_parts or tuple(self.room(each, size) for each, size in (("whom", 0x1C8), ("its life", 0xB4), ("its ai", 0x900), ("its own", 0x120)))
            x, y, z, angle, dead_for, *rest = struct.unpack("<8I", more)
            for at, value in ((0x70, x), (0x80, y), (0x90, z)):
                guest.put(whom + at, value)
            guest.put(whom + 0xA4, 0, angle, 0, 0x3F800000, 0x3F800000, 0x3F800000, 3)
            guest.put(life + 0x58, dead_for)
            guest.uc.mem_write(life + 0x51, bytes([b & 3]))
            guest.put(whom + 0x1B4, ice := guest.allocate(0xA0))
            guest.uc.mem_write(ice + 0x44, bytes([b >> 2]))         # frozen, or not
            guest.put(word(self.real_aim + 0xFC) + 0x40, *rest)
            guest.put(ai + 0x28, its)
            guest.put(its + 0xBC, word(guest.new_name(guest.ARGUMENTS, b"joint1")) if a & 4 else word(0x7049EC) + 4)
            tree = word(part + 0x30)
            rows = guest.words(word(tree + 0xCC), word(tree + 0xD0))
            if len(rows) == 2:                                      # the upper half goes by "FullBody" too, which that one is asked for
                guest.put(also := guest.allocate(0x1C), *guest.words(rows[0], 6), word(guest.new_name(guest.ARGUMENTS, b"FullBody")))
                guest.put(more_rows := guest.allocate(12), *rows, also)
                guest.put(tree + 0xCC, more_rows, 3)
            for at, bit, part_of_it in ((0x12C, 1, life), (0x15C, 2, part), (0x160, 8, word(self.entity + 0x160)), (0x16C, 0xFF, ai)):
                guest.put(whom + at, part_of_it if a & bit else 0)
            if not word(whom + 0x124):
                guest.put(whom + 0x124, handle_of(whom))
            if a & 16:
                guest.call(0x2A1370, self.real_aim, whom, 1)
            if a & 32:
                guest.call(0x2A1330, self.real_aim)
            if a & 64:
                guest.put(word(whom + 0x124) + 8, 0)
                guest.put(whom + 0x124, 0)
            if a & 128:
                guest.call(0x2A1138, self.real_aim, 111, 0)
        elif what == "V":
            movements.with_float(struct.unpack("<f", more)[0])
            guest.call(0x2A21B4, self.real_aim)
            guest.put(self.game + 0x1860, struct.unpack("<I", floats(struct.unpack("<f", struct.pack("<I", word(self.game + 0x1860)))[0] + struct.unpack("<f", more)[0]))[0])
        elif what == "W" and a == 19:    # her event 19: how many Space Jumps she has made in this spin, and whether she has effects
            jumps, effects = struct.unpack("<2i", more[:8])
            kept = guest.words(self.moving + 0x324, 1)
            guest.put(self.moving + 0x324, jumps & 0xFFFFFFFF)
            guest.put(self.entity + 0x18C, self.stick)
            guest.put(self.entity + 0x194, EFFECTS if effects else 0)
            shown.clear()
            none = guest.allocate(0x54)
            guest.uc.mem_write(none, bytes(0x54))
            guest.call(0x2C86B4, self.moving, 19, none)
            guest.put(self.entity + 0x194, 0)
            guest.put(self.moving + 0x324, *kept)
            found["events of a high jump, shown" if shown else "events of a high jump, not shown"] += 1
            return ["high jump" + movements.bits(*(shown or [0])), *self.lines()]
        elif what == "W" and a == 76:    # with what its event says, b: 1, how long, 2, as a whole number, 4, whether she keeps her look, 8, that she does
            says = self.room("says", 0x60)
            guest.uc.mem_write(says, bytes(0x60))
            files.call(0x57CA80, says, 0x3D)
            if b & 3:
                files.uc.reg_write(files.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
                files.call(0x6BCCCC if b & 2 else 0x1DCE6C, says, files.name_of("Time", SPOT), int(struct.unpack("<f", more)[0]))
            if b & 4:
                files.call(0x218A3C, says, files.name_of("LockViewDirChange", SPOT), b >> 3 & 1)
            guest.call(0x2C86B4, self.moving, 76, says)
        elif what == "W":
            guest.uc.mem_write(self.real_gun + 0xA4, bytes([b & 1, 0, b >> 1 & 1]))
            guest.uc.mem_write(self.real_gun + 0xA8, more[8:])
            guest.uc.mem_write(self.real_gun + 0xC8, bytes([b >> 2 & 1]))
            guest.uc.mem_write(self.real_gun + 0xAC, bytes([b >> 5 & 1]))
            guest.put(self.real_gun + 0xB0, 2 * (b >> 6 & 1))
            guest.uc.mem_write(self.real_gun + 0xDA, bytes([b >> 7 & 1]))
            for bit, at in ((8, 0), (16, 4)):
                if b & bit:
                    guest.uc.mem_write(self.real_aim + 0x180 + at, more[at:at + 4])
            if a:
                none = guest.allocate(0x54)
                guest.uc.mem_write(none, bytes(0x54))
                guest.call(*((0x2C86B4, self.moving) if a in (4, 161, 169, 182) else (0x2A1138, self.real_aim)), a, none)
        elif what == "P":
            files.uc.reg_write(files.arm.UC_ARM_REG_S0, 0xBF800000)
            files.call(0x1E1FF8, part, actions.name(more[:-1].decode()), a, 0, 0)
        elif what == "L":
            guest.call(0x1D2730, self.colliders[a], b)
        elif what == "^":                # the ball takes her place
            guest.call(0x2C83D8, self.moving, self.entity)
        elif what == "U":
            guest.put(self.colliders[a] + 8, self.colliding)
        elif what == ",":                # the ball that she could be, as far as a climb looks at it: it goes about in one of her own colliders
            guest.put(DOES_NOTHING, 0xE12FFF1E)
            guest.new_name(self.vector, b"Ball")
            guest.call(0x19DEA4, self.colliding, self.vector)
            found_there = guest.uc.reg_read(guest.R[0])
            guest.put(table := self.room("table", 0x200) + 0xF0, DOES_NOTHING)
            guest.put(moves := self.room("ball's", 0x400), table - 0xF0)
            guest.put(moves + 0x1BC, found_there)
            guest.put(ball := self.room("ball", 0x400), 0)
            guest.put(ball + 0x14C, moves)
            guest.put(handle := guest.allocate(12), 0, 100, ball)
            guest.put(self.game + 0xF4, handle)
        elif what == "D":
            actions.with_float(struct.unpack("<f", more)[0], 0x35410C, part)
        elif what == "K":
            guest.put(part + 0xA4, a)
        elif what == "y":                # the boss who came out of the store, a: there is one; its class
            its, kind = self.room("boss", 0x1C8), self.room("its class", 0x100)
            guest.new_name(kind + 0x38, more[:-1])
            guest.put(its + 0x5C, kind)
            guest.put(word(0x76F228) + 0x90, handle_of(its) if a else 0)
        elif what == "h":                # an edge that she touches: how much she looks and goes that way
            state, kept, values = guest.allocate(0x800), bytes(guest.uc.mem_read(self.moving + 0x30, 0x34)), struct.unpack("<21I", more)
            guest.uc.mem_write(state, bytes(0x800))
            on = self.colliders[a - 1] if a else 0
            whose = word(on + 8) if on else 0
            if on and b & 6:
                guest.put(on + 8, self.colliding if b & 2 else self.a_block)
            guest.uc.mem_write(self.moving + 0xBC0, bytes([b & 1]))
            guest.put(state + 0x754, handle_of(on) if on else 0)
            guest.put(state + 0x30, *values[:3])
            guest.put(state + 0x75C, *values[3:12])
            guest.put(self.moving + 0x48, *values[12:15])
            guest.put(self.moving + 0x30, *values[15:18])
            guest.put(self.moving + 0x60, values[18])
            guest.put(state + 0xC, values[19])
            guest.put(state + 0x18, values[20])
            guest.call(0x2C8EF4, self.moving, state)
            answer = guest.arg(0) & 0xFF
            found["low edges asked for" if not answer else "low edges found"] += 1
            if on:
                guest.put(on + 8, whose)
            guest.uc.mem_write(self.moving + 0x30, kept)
            return ["low edge found" + movements.bits(answer), *self.lines()]
        elif what == "i":                # the step up from it
            kept, frame, values = bytes(guest.uc.mem_read(self.moving + 0x48, 12)), guest.allocate(0x114), struct.unpack("<9I", more)
            guest.uc.mem_write(frame, bytes(0x114))
            for at in (4, 0xB8):
                guest.uc.mem_write(frame + at, bytes(guest.uc.mem_read(self.entity + 0x64, 0x5C)))
            guest.uc.mem_write(frame + 0x60, floats(1, 2, 3, 1, 2, 3))
            guest.uc.mem_write(frame + 0x78, floats(2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1))
            guest.uc.mem_write(self.moving + 0xBC0, bytes([b & 1]))
            guest.put(self.moving + 0xBC4, *values[:6])
            guest.put(self.moving + 0x48, *values[6:])
            guest.call(0x36E3D4, word(self.moving + 0x754), frame)
            answer = guest.arg(0) & 0xFF
            found["steps up asked for" if not answer else "steps up made"] += 1
            guest.uc.mem_write(self.moving + 0x48, kept)
            matrices = []
            for at in (frame + 4, frame + 0xB8):
                guest.call(0x1D91D4, at)
                matrices += guest.words(guest.arg(0), 16)
            return ["steps up" + movements.bits(answer, *matrices, *guest.words(frame + 0x78, 16), *guest.words(frame + 0x60, 6)), *self.lines()]
        elif what == "M":                # her model's step
            thing = actions.the["thing"]
            files.uc.mem_write(thing + 0x40, bytes([a & 1]))
            if b:
                files.call(0x1D53C8, thing, self.entity + 0x64)
            files.uc.mem_write(thing + 0x2C2, b"\1")
            actions.with_float(struct.unpack("<f", more)[0], 0x1D5504, thing, a >> 1)
        return self.lines() if what in "APDKMYHVWGgZqLUy*" else super().do(what, a, b, more)

    def lines(self):
        part = actions.the["part"]
        mover = word(word(part + 0x30) + 0x144)
        said = [f"actions {trees.name_at(part + 0x34)}" + movements.bits(*guest.words(part + 0xA8, 2))]
        for node in actions.nodes():
            p = node + 0x5C
            its = trees.name_at(word(p + 0x28) + 0x20) if word(p + 0x28) else "-"
            found["steps of " + its] += self.stepped
            said.append(f"plays {its}{' and moves her' if node == mover else ''}" + movements.bits(word(p + 4), *guest.words(p + 0x10, 2)))
        self.stepped = 0
        oil, self.slipped = self.slipped, []
        return [*super().lines(), *oil, *said, *(self.aimed() if self.real_aim else ()), *(self.fired() if self.fires else ())]

    def aimed(self):
        at = self.real_aim
        said = ["aim" + movements.bits(*guest.words(at + 0x14C, 10), movements.byte(at + 0x174), word(at + 0x178), movements.byte(at + 0x17C), *guest.words(at + 0x180, 2),
                                       movements.byte(at + 0x188), word(at + 0x120),
                                       word(word(at + 0x38) + 8), *guest.words(at + 0x100, 8), word(at + 0x1BC), word(at + 0x1B4), *guest.words(at + 0x258, 2),
                                       int(word(at + 0x254) != 0 and word(word(at + 0x254) + 8) != 0), *(guest.words(at + 0x1D8, 3) if word(word(at + 0x38) + 8) == 3 else ()))]
        for node in actions.nodes():
            taken = word(node + 0xA0)
            said.append(f"shows {actions.the['file of'][taken] if taken else 'none'}" + movements.bits(movements.byte(node + 0xA9)))
        return said

    stepped = a_block = 0
    lock_parts = ()


movements.Original = Original


def send(what, a=0, b=0, more=b""):
    movements.ours.stdin.write(struct.pack("<3I", ord(what), a, b) + more)


def one_of_her(walls, model, tree, actor, animations, colliders, scale=1.0, in_use=False, greatest=90, hangs=False):
    """Samus with those files, in a level of those walls."""
    actions.new()
    send("N")
    path = "system/shd/{}_ctr.bshdat".format
    for each in [actions.MODEL, *animations, *map(path, actions.SHADERS), *actions.SHADERS]:
        files.names.append(each)
    for each, data in {actions.MODEL: model, actions.TREE: tree, actions.ACTOR: actor, **animations}.items():
        files.cartridge["rom:/" + each] = "whole", data
        send("F", len(each), len(data), each.encode() + data)
    files.boot()
    actions.creature(actions.MODEL, actions.TREE, actions.ACTOR)
    send("E", int(hangs))
    both = Both(walls, in_use)
    if hangs:
        both.original.may_hang()
    more = struct.pack("<3I5f", SAMUS, 1, 0, 0, 0, 0, scale, greatest) + colliders
    both.original.do("c", len(colliders), 0, more)
    send("c", len(colliders), 0, more)
    movements.ours.stdin.flush()
    movements.ours.stdout.read(struct.unpack("<I", movements.ours.stdout.read(4))[0])   # before she has actions
    gun = guest.allocate(0x400)       # one that does nothing
    guest.uc.mem_write(gun, bytes(0x400))
    guest.put(both.original.entity + 0x1A4, gun)
    if 0x212C5C in guest.HOOKS:       # the model once more, for where its joints are
        guest.put(word(word(both.original.entity + 0x160) + 0x30) + 0xE8, actions.the["thing"])
    both.do("A")
    both.do("M", 1, 1, floats(0))     # the model's place was still each side's own
    return both


def now_played():
    at = word(actions.nodes()[0] + 0x84)
    return trees.name_at(at + 0x20) if at else "nothing"


def aims(rng, both, low=False, fires=True, freely=False):
    """The stick at and beside the borders between the directions, the free aim's stick and button, and a gun that fires, has another field set or is of the second kind."""
    both.do("Y", more=floats(*rng.choice(((0.4, 1, 0.45, 0.45, 15.7), (0.1, 0.3, 0.1, 0.2, 5)))))
    left, now, holds, messages, to = 0, stick(0, 0), 0, 0, None

    def change(both, _step):
        nonlocal left, now, holds, messages, to
        if not left:
            left = rng.choice((1, 2, 5, 9, 14))
            angle = math.radians(rng.choice((0, 0, 22.5, 45, 67.5, 90, 90, 112.5, -22.5, -45, -67.5, -90, -90, -112.5)) + rng.choice((0, 0, -0.001, 0.001, 9)))
            if low and rng.random() < 0.6:
                angle = math.radians(rng.choice((90, -90)))
            side, length = rng.choice((-1, 1)), rng.choice((1, 1, 1, 1, 0.9995, 0.998, 0.6, 0.0005, 0))
            now = stick(side * math.cos(angle) * length, length, math.sin(angle) * length)
            both.do("S", more=now)
        left -= 1
        if not holds:
            holds, messages = rng.choice((3, 9, 20)), rng.choice((0, 7, 7, 7, 4) if freely else (0, 0, 1, 2, 3, 4, 7, 7))
            to = rng.choice((lambda: (rng.uniform(-1, 1), rng.uniform(-1, 1)), lambda its=(rng.uniform(-1, 1), rng.uniform(-1, 1)): its, lambda its=rng.choice((-1, 1)): (0, its)))
        holds -= 1
        both.do("H", messages, rng.choice((2, 2, 2, 2, 1, 3)) if not freely or rng.random() < 0.1 else 2, floats(*to()))
        if fires and rng.random() < 0.15:
            gun = (rng.random() < 0.8) | (rng.random() < 0.3) << 1 | (rng.random() < 0.2) << 2 | (rng.random() < 0.3) << 3 | (rng.random() < 0.3) << 4 | (rng.random() < 0.3) << 5 | (rng.random() < 0.4) << 6 | (rng.random() < 0.3) << 7
            both.do("W", rng.choice((0, 0, 3, 3, 0xB3, 0xB3, 182, 182)), gun, floats(rng.choice((-1, 0, 0.35)), rng.choice((0, 0.05, 0.3)), rng.choice((0, 0, 0.1))))
        aim = both.original.real_aim
        found["steps aiming " + dict(enumerate(each.decode() or "nowhere" for each in AIMS)).get(movements.byte(aim + 0x174), "where no name is")] += 1
        found["steps in state %d" % word(word(aim + 0x38) + 8)] += 1
        found["steps aiming freely " + now_played()] += word(word(aim + 0x38) + 8) == 2
        found["steps with another animation than Default"] += any(movements.byte(node + 0xA9) for node in actions.nodes())
    return change


def locks(rng, both, low=False):
    """She shoots, jumps and aims freely as ever, and is locked on a creature about her that moves on; for a while then her stick is mostly let go of."""
    shooting = shoots(rng, both, low, freely=True)
    quiet, off, by, has, numbers, dead_for, frozen = 0, [0, 0], [0, 0], 15, (3, 0.5, 0.66), 0.0, 0
    aim, entity = both.original.real_aim, both.original.entity
    before = [1, 0, 0]

    def change(both, step):
        nonlocal quiet, off, by, has, numbers, dead_for, frozen
        shooting(both, step)
        a = 0
        if rng.random() < 0.3:
            quiet, off, by = rng.choice((4, 15, 30)), [rng.uniform(-300, 300), rng.uniform(-300, 300)], [rng.uniform(-9, 9), rng.uniform(-30, 30)]
            has = rng.choice((1, 1, 1, 1, 1, 0)) | rng.choice((2, 2, 2, 2, 2, 0)) | rng.choice((0, 0, 4)) | rng.choice((8, 8, 0))
            numbers, dead_for = rng.choice(((3, 0.5, 0.66), (6, 0.2, 0.5), (0.5, 2, 0.1), (15, 0.05, 0.5))), 0.0
            a, frozen = 16, rng.choice((0, 0, 8))
        elif rng.random() < 0.02:
            a = rng.choice((32, 64, 128, 128))
        dying = dead_for > 0 or rng.random() < 0.02
        dead_for += dying / 30
        off = [off[0] + by[0], off[1] + by[1]]
        place = [real(entity + 0x70) + off[0], real(entity + 0x80) + off[1], rng.choice((0, 0, 5))]
        both.do("*", a | has, (2 if dying else 1) | frozen, floats(*place, rng.uniform(-math.pi, math.pi), math.nan if rng.random() < 0.01 else dead_for, *numbers))
        if quiet:
            quiet -= 1
            both.do("S", more=stick(*rng.choice((*[(0, 0)] * 12, (0.09, 0.09), (0.11, 0.11), (0, 0.11, -0.11), (0.7, 1, 0.7)))))
        now, shots, off_now = word(word(aim + 0x38) + 8), word(aim + 0x25C), real(aim + 0x1B4)
        found["locks begun"] += now == 3 != before[0]
        found["locks begun as she aims freely"] += now == 3 and before[0] == 2
        found["locks ended"] += now == 1 and before[0] == 3
        found["locks ended into the free aim"] += now == 2 and before[0] == 3
        found["steps locked"] += now == 3
        found["steps locked on a frozen one"] += now == 3 and frozen > 0
        found["steps locked with L held"] += now == 3 and movements.byte(aim + 0x17C)
        found["shots while locked"] += now == 3 and shots > before[1]
        found["steps that turn to it"] += now == 3 and off_now != before[2]
        before[:] = now, shots, off_now
    return change


def digits_of(number):
    digits = []
    while number:
        number, digit = divmod(number, 4)
        digits.append(digit)
    return digits


def shoots(rng, both, low=False, freely=False):
    """She aims as in `aims`, and the fire button is used as someone does: tapped, again and again, held, held from before, and let go and pressed within a step."""
    aiming = aims(rng, both, low, fires=False, freely=freely)
    both.do("G", rng.random() < 0.9, rng.random() < 0.9, more=floats(*(rng.uniform(0, 9) for _ in range(3))) + struct.pack("<I", rng.getrandbits(12)) + floats(rng.random(), rng.choice((0, 0, -1, 0.1, 0.3)), 90, 120, 140, 125))
    left = 0

    def change(both, step):
        nonlocal left
        aiming(both, step)
        says = 0
        if left:
            left -= 1
            says = 2 if left else 3
        elif rng.random() < 0.35:
            left = rng.choice((1, 1, 2, 2, 3, 12, 20, 40, 50))
            says = rng.choice((1, 1, 1, 2, 1 | 3 << 2 | 1 << 4, 1 | 2 << 2))
        both.do("g", says, rng.choice((0, 0, 0, 1, 2)))
        if rng.random() < 0.06:
            both.do("9", rng.choice((1, 1, 2, 3)), more=floats(rng.choice((math.nan, 0.499, 0.5, 1.1985, 1.1995, 1.2, 1.2015))))
    return change


def walked(both, place, steps, change, look=1, odd_order=False):
    start(both, None, place, look)
    both.do("P", 0, 6, b"relax\0")
    for step in range(steps):
        if both.original.real_aim and math.isnan(real(both.original.entity + 0x64)):   # a drawn animation left her matrix without numbers: the original's aim then turns such an angle forever
            found["walks that ended without numbers"] += 1
            break
        change(both, step)
        both.original.stepped = 1
        # The game's order has the model's step last. Unshown it stays as it was; `odd_order`: at another time too, or not at all.
        when = step % 7 if odd_order else 0
        shown = (step % 11 < 8) | (step % 11 == 9) << 1 if odd_order else 1
        if when == 3:
            both.do("M", shown, 1, floats(1 / 30))
        if both.original.fires:
            both.do("V", more=floats(1 / 30))
        both.step()
        if both.original.fires:
            both.do("Z", more=floats(1 / 30))
        elif both.original.real_aim:
            both.do("V", more=floats(1 / 30))
        both.do("D", more=floats(1 / 30))
        if when not in (3, 5):
            both.do("M", shown, when != 1, floats(1 / 30))
        if both.original.fires:
            both.do("q", int(step % 2 and movements.byte(actions.nodes()[0] + 0xA9) == AIMS.index(b"up")), more=floats(1 / 30))   # upward: at times with a speed that is no number
    found["walks"] += 1


def sticks(rng):
    """A stick as someone holds it: a while to one side, then something else."""
    left, now = 0, stick(0, 0)

    def change(both, _step):
        nonlocal left, now
        if not left:
            left = rng.choice((1, 3, 8, 14, 25))
            side = rng.choice((-1, 1))
            now = rng.choice((stick(0, 0), stick(side), stick(side), stick(side), stick(-side * 0.6, 0.9), stick(side * 0.7, 1, -0.714), stick(side * 0.38, 1, 0.92),
                              stick(0.0005 * side, 1, 1), stick(0.6 * side, 1, -0.8)))
            both.do("S", more=now)
        left -= 1
    return change


def buttons(rng, both):
    """The jump button as someone uses it: held short or long, pressed and let go within a step, held from before she lands, pressed soon after a ledge."""
    left, was_in_air = 0, 0

    def change(both, _step):
        nonlocal left, was_in_air
        moving = both.original.moving
        in_air = movements.byte(moving + 0x81)
        says = []
        if left:
            left -= 1
            says = [2] if left else [3]
        elif rng.random() < (0.5 if in_air and not was_in_air else 0.12):
            left = rng.choice((0, 1, 2, 6, 14, 30))
            says = [1] if left else rng.choice(([1, 3], [1, 3, 1], [3, 1], [1]))
            found["presses"] += 1
            found["presses in the air"] += in_air
        was_in_air = in_air
        if says:
            both.do("B", sum(each << 2 * i for i, each in enumerate(says)))
        found["steps on the way up"] += in_air and real(moving + 0x12C) > 0
        found["Space Jumps"] = max(found["Space Jumps"], word(moving + 0x324))
    both.do("I", rng.choice((0, 0, 1, 2, 3, 3)))
    return change


def at_walls(rng, both, has):
    """Spins that go on and on, toward one wall and then the other: the button early, as soon as the wall can be jumped off, late, or in the air again with the Space Jump."""
    both.do("I", has)
    moving = both.original.moving
    side, waits, pressed = rng.choice((-1, 1)), 0, None

    def change(both, step):
        nonlocal side, waits, pressed
        in_air, at_wall = movements.byte(moving + 0x81), movements.byte(moving + 0x30D)
        jumped, was = movements.byte(moving + 0x2E8), word(moving + 0x324)
        if pressed:
            found["jumps off a wall" if pressed == "wall" and jumped else "presses with no room" if pressed == "wall" else "presses at oil"] += 1
        pressed = None
        found["steps at a wall"] += at_wall
        found["steps off a wall"] += jumped
        found["most Space Jumps in a spin"] = max(found["most Space Jumps in a spin"], was)
        if step % 5 == 0:
            if jumped:
                side = rng.choice((-1, 1))
            elif rng.random() < 0.1:
                side = -side
            both.do("S", more=stick(side * (rng.random() < 0.93)))
        if waits:
            waits -= 1
        ready = not in_air or at_wall or (has & 2 and real(moving + 0x12C) < 0 and real(moving + 0x2C4) > 0.4)
        if not waits and rng.random() < (0.6 if ready else 0.05):
            both.do("B", 1)
            pressed = "wall" if at_wall else "oil" if movements.byte(moving + 0x3C4) else None
            waits = rng.choice((0, 1, 2, 5))
        elif rng.random() < 0.7:
            both.do("B", 2)
    return change


def crouches(rng, both, ball, low=()):
    """The stick down, up and to the sides, held or tapped twice, with a jump or a way asked for while she crouches. low: where a ceiling hangs above her, x from and to, and its lower side."""
    both.do("I", 4 if ball else 0)
    moving = both.original.moving
    left, now, was, jumps, then = 0, stick(0, 0), (False, False), 0, []

    def change(both, _step):
        nonlocal left, now, was, jumps, then
        crouching = trees.name_at(moving + 0x340) == "Crouch Collider" and not movements.byte(moving + 0x81)
        stands_up, x, y = movements.byte(moving + 0x306), real(both.original.entity + 0x70), real(both.original.entity + 0x80)
        # her body is 170 high, by her scale
        under = any(first < x < last and side - y < 170 * real(both.original.entity + 0xB0) for first, last, side in low)
        found["steps crouching"] += crouching
        found["steps crouching where she can't stand"] += crouching and under
        if stands_up and not was[1]:
            found["times she stood up"] += 1
            found["times she stood up where she can't stand"] += under
        if was[0] and movements.byte(moving + 0x81) and jumps:
            found["jumps from crouching"] += 1
        was = crouching, stands_up
        if not left:
            side = rng.choice((-1, 1))
            if ball and not under and rng.random() < 0.2:        # let fall, with the stick down twice on the way
                both.do("p", more=floats(x, y + rng.choice((300, 600)), 0))
                both.do("P", 0, 5, b"fall\0")
                then = [(stick(0, 0), 2), (stick(0, 1, -1), 2), (stick(0, 0.2, -0.2), 1), (stick(0, 1, -1), 3)]
            down, up = stick(0, 1, -1), stick(0, 1, 1)
            if then:
                (now, left), *then = then
            elif rng.random() < 0.15:         # twice down, soon after each other or not
                now, left = stick(0, 0), 2
                then = [(down, 2), (stick(0, 0.2, -0.2), rng.choice((1, 3))), (down, 8)]
            elif rng.random() < 0.08:         # crouching with the stick held up from before
                now, left = up, 9
                both.do("p", more=floats(x, y + 15, 0))
                both.do("P", 0, 7, b"crouch\0")
            elif crouching:
                now, left = rng.choice(((up, 8), (up, 14), (up, 10), (down, 6), (stick(side), 10), (stick(side), 3), (stick(0, 0), 4), (stick(side * 0.6, 1, -0.8), 6), (stick(side * 0.3, 1, 0.954), 6)))
            elif under:
                now, left = rng.choice(((down, 12), (down, 3), (stick(0, 0), 2), (up, 5), (stick(side), 3)))
            else:
                now, left = rng.choice(((down, 12), (down, 12), (down, 2), (stick(0, 0), 2), (up, 5), (stick(side), 9), (stick(side * 0.36, 1, -0.933), 8), (stick(side * 0.42, 1, -0.9075), 6)))
            both.do("S", more=now)
            found["ways asked for while crouching"] += crouching and now in (stick(-1), stick(1))
        if (now in (stick(0, 1, -1), stick(0, 1, 1)) and rng.random() < 0.15) or rng.random() < 0.01:
            both.do("P", 0, 5, b"shot\0")
        left -= 1
        jumps = rng.random() < (0.04 if crouching else 0.005)
        if jumps:
            both.do("B", 1)
            found["presses while crouching"] += crouching
        elif AS_BALL and movements.byte(moving + 0x81) and rng.random() < 0.3:   # the stick pushed down anew, as it seems to her
            both.do("B", 0, rng.choice((1, 1, 1, 2)), floats(rng.choice((-1, -1, -0.5, 1, math.nan))))
    return change


# --- drawn ---------------------------------------------------------------------------------------------------------------------------

ACTIONS = ["relax", "run", "runinit", "relaxturn", "runturn", "crouchturn", "fallend", "fallend2run", "spinfallend", "spinfallend2run", "crouch", "fall", "jump2fall", "jumpinit", "spinjumpinit"]


def values(*rows):
    kinds = {"f": lambda v: struct.pack("<f", v), "i": lambda v: struct.pack("<i", v), "b": lambda v: bytes([v]), "s": lambda v: v.encode() + b"\0"}
    return struct.pack("<I", len(rows)) + b"".join(struct.pack("<I", guest.hash_of(key.encode())) + kind.encode() + kinds[kind](value) for key, kind, value in rows)


def does(rng, text, frames):
    """The tags of a drawn action, those that say how she stands, walks and turns the most often."""
    flag, one = lambda: rng.random() < 0.5, lambda *names: rng.choice(names)   # noqa: E731
    every = {"Force Default Action": lambda: [(key, "b", flag()) for key in ("relax", "run") if rng.random() < 0.7],
             "To Run": lambda: [("Action", "s", one("run", "runinit", "", "gone")), ("Maintain Frame", "b", flag()), ("Frame", "i", rng.randrange(6))][rng.random() < 0.1:],
             "To Relax": lambda: [("Action", "s", one("relax", "fallend", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.1:],
             "Tweak Turn Action": lambda: [("Action", "s", one("runturn", "relaxturn", "", "gone"))][rng.random() < 0.1:],
             "Tweak Fall End Action": lambda: [("Action", "s", one("relax", "fallend", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.2:],
             "Tweak Fall Action": lambda: [("Action", "s", text if text.startswith("spin") else one("fall", "jump2fall", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.2:],
             "Tweak Gravity": lambda: [("Gravity", "f", rng.uniform(500, 6000)), ("Min Time On Air To Apply", "f", rng.uniform(0, 0.3))][:rng.randrange(1, 3)],
             "Tweak Air Friction": lambda: [("Friction", "f", rng.uniform(0, 40)), ("NonAffectedSpeed", "f", rng.uniform(0, 300))][rng.random() < 0.2:],
             "Project Displacement On Floor": lambda: [(key, "b", rng.random() < 0.8) for key in "XY"],
             "Turn": lambda: [], "Ignore Turn": lambda: [], "Ignore Rotation": lambda: [], "Ignore ViewDir Change": lambda: [], "Ignore Fall End": lambda: [],
             "Change Character Collider": lambda: [("Collider", "s", rng.choice(("To Morph Collider", "To Morph Collider", "Character", "nosuch")))][rng.random() < 0.1:],
             "Analog Aim": lambda: [], "Crouch": lambda: [], "Spin Jump": lambda: [], "Jump": lambda: [], "Hang": lambda: [], "Ignore Jump": lambda: [], "Ignore Air Movement": lambda: [], "Climbing": lambda: [], "Ignore SpinJump": lambda: []}
    often = {"Force Default Action": 0.6, "To Run": 0.3, "To Relax": 0.2, "Tweak Turn Action": 0.3, "Project Displacement On Floor": 0.6, "Turn": 0.8 if "turn" in text else 0.1,
             "Tweak Fall End Action": 0.2, "Tweak Fall Action": 0.7 if text == "spinjumpinit" else 0.06, "Crouch": 0.8 if text.startswith("crouch") else 0.02, "Hang": 0.01, "Ignore Fall End": 0.02, "Analog Aim": 0.03,
             "Spin Jump": 0.9 if text.startswith("spin") else 0.03, "Jump": 0.9 if text == "jumpinit" else 0.05, "Ignore Jump": 0.03, "Ignore Air Movement": 0.04, "Climbing": 0.04, "Ignore SpinJump": 0.05}
    rows = []
    for key, its in every.items():
        if rng.random() < often.get(key, 0.06):
            span = (0, frames) if rng.random() < 0.6 else sorted(rng.sample(range(frames + 1), 2))
            rows.append(struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", *span) + values(*its()))
    return rows


def spins(text, frames):
    """The tags of an action in which she spins, all of its time, and goes on spinning as she falls."""
    return [struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", 0, frames) + values(*its) for key, its in (("Spin Jump", []), ("Tweak Fall Action", [("Action", "s", text)]))]


CROUCHING = ["relax2crouch", "crouch2relax", "relax2crouchshot", "crouch2relaxshot", "shot", "crouch2mb", "fall2mb", "spinfall2mb"]


def low_tags(rng, text, frames):
    """The tags of an action from standing to crouching, most of its time, and those that keep her from it now and then."""
    often = {"Crouch": 0.95 if text in ("crouch", "relax2crouch", "relax2crouchshot", "crouchturn") else 0.5 if text == "shot" else 0.05, "Force Default Action": 0.6 if text == "crouch2relax" else 0.2, "Turn End": 0.4 if "turn" in text else 0.05,
             "Turn": 0.7 if "turn" in text else 0.05, "Ignore Crouch": 0.05, "Ignore Crouch End": 0.08, "Ignore Morphball": 0.08,
             "Instant Morphball Conversion": 0.5 if text in ("fall", "jumpinit") else 0.05}
    rows = []
    for key, chance in often.items():
        if rng.random() < chance:
            span = (0, frames) if rng.random() < 0.8 else sorted(rng.sample(range(frames + 1), 2))
            its = [("relax", "b", rng.random() < 0.5), ("run", "b", rng.random() < 0.5)] if key.startswith("Force") else []
            rows.append(struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", *span) + values(*its))
    if text in ("crouch", "relax2crouch", "relax2crouchshot", "crouchturn"):
        rows.append(struct.pack("<I", 1) + trees.text("To Relax") + struct.pack("<2i", 0, frames) + values(("Action", "s", "crouch")))
    return rows


HANGING = ["hanginit", "hanginitback", "hang", "hang2fall", "hangclimb", "hangshotfireinit", "hangshotend", "blockhang", "meleehang", "hanganalog",
           "hangaimend", "fallanalog"]


turning = lambda rng: 0   # noqa: E731  the flag with which an action turns her, in "gaps"
CLIMBS, CLIMBS_LOW = "climbs.bcskla", "climbslow.bcskla"
CLIMBING = "hangclimb", "hangclimb2mb", "borderup", "climb1m2mb", "climb2m2mb"


def a_hanging_action(rng, text):
    """Those in which she hangs say so for nearly all of their time, and one leads to the next. As in her own file, they name no action for when she lands, and running doesn't end them."""
    frames, hangs = rng.randrange(8, 34), "hang" in text and text != "hang2fall"
    its = {"Hang": 0.97 if hangs else 0.01, "Analog Aim": 0.9 if "analog" in text else 0, "Ignore Hang": 0.03, "Spin Jump": 0.9 if text.startswith("spin") else 0.03, "Climbing": 0.95 if text in CLIMBING else 0.03, "Grapple": 0.02,
           "Ignore SpinJump": 0.04, "Ignore Climb": 0.05, "Cant Fire": 0.1, "Hang Shot": 0.15 if hangs else 0, "Crouch": 0.03,
           "Tweak Fall End Action": 0.96 if hangs else 0.1, "Ignore Rotation": 0.5 if hangs else 0, "Ignore Jump": 0.1}
    if text == "borderup":                                          # as her own has them
        its |= dict.fromkeys(("Ignore Air Movement", "Ignore Gravity", "Force Default Action", "Tweak Fall Action", "Tweak Fall End Action", "Ignore Turn"), 0.9)
    rows = [struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", *((0, frames) if rng.random() < 0.8 else (0, rng.randrange(1, frames)))) + values() for key, chance in its.items() if rng.random() < chance]
    repeats = text in ("relax", "run", "crouch", "fall", "hang")
    follows = "" if repeats or text == "borderup" and rng.random() < 0.7 else rng.choice(("relax", "fall")) if text in CLIMBING else "hang" if hangs and rng.random() < 0.9 else "fall"
    return struct.pack("<H6B", frames, len(rows), 0, 0, 0, 0, 0) + trees.text(text) + trees.text((CLIMBS_LOW if text == "climb1m2mb" else CLIMBS) if text in CLIMBING and rng.random() < 0.9 else rng.choice(actions.PLAYED)) + trees.text(follows) + \
        struct.pack("<Ii2f", int(repeats) | 4 | turning(rng), 2 if hangs or text.startswith("spin") else 0, rng.choice((0.0, 0.12)), -1.0) + b"".join(rows)


FREELY = ["fallanalog", "hanganalog", "crouchanalogwide", "relaxanalogwide", "relaxanalogwideturn", "fallanaloginvert", "hangaimend", "crouchshot", "relaxshot", "crouchshotend", "relaxshotend"]


def that_fires(rng):
    """The tags of an action that have to do with shots."""
    plays = lambda *names: [("Action", "s", rng.choice(names)), ("BlendTime", *rng.choice((("f", 0.1), ("f", 0.0), ("i", 0), ("s", "0.1")))), ("Maintain Frame", "b", rng.random() < 0.5)]   # noqa: E731
    return [("Cant Fire", 0.15, [("Buffer Input", "b", rng.random() < 0.8), ("Buffer Input Action", "s", rng.choice(("relax", "crouchshot", "nosuch", "")))][:rng.randrange(3)]),
            ("Fire Action", 0.3, plays("relaxshot", "crouchshot", "fall")[:rng.choice((0, 1, 2, 3))]), ("Fire Action Shot", 0.3, plays("relaxshot", "fall", "run")[:rng.choice((1, 2, 3))]),
            ("Cant Charge", 0.1, []), ("Use DC_Shot Orientation", 0.3, []), ("Invert Aim", 0.1, []), ("Gun Check Back Hang Distance", 0.06, []), ("Gun Check Back Analog Distance", 0.1, []),
            ("Gun Check Back Analog Fall Distance", 0.06, [])]


def with_joint(rng, model, count, name=b"DC_Shot"):
    """One joint of the model gets that name, or that of the arm cannon's end; which one."""
    at = lambda place: struct.unpack_from("<I", model, place)[0]   # noqa: E731
    which, model = rng.randrange(count), bytearray(model)
    entry, new = at(at(0x24)), len(model)
    model += name + b"\0"
    while entry:
        for name in (4, 8):
            if at(its := at(entry) + name) and bytes(model[at(its):]).startswith(b"joint%d\0" % which):
                struct.pack_into("<I", model, its, new)
        entry = at(entry + 4)
    return bytes(model), which


def renamed(animation, which):
    """The same joint's name in an animation."""
    if which is None:
        return animation
    old, new = (struct.pack("<I", zlib.crc32(each) ^ 0xFFFFFFFF) for each in (b"joint%d" % which, b"DC_Shot"))
    for i in range(struct.unpack_from("<I", animation, 0x10)[0]):
        at = 0x14 + 0x28 * i
        if animation[at:at + 4] == old:
            return animation[:at] + new + animation[at + 4:]
    return animation


locking = False


def an_aimed_action(rng, text, low, freely=False, fires=False):
    """One with an animation for most directions and recoils, each another file, and the tags that her aim asks for. Those of the free aim are nearly always marked as such."""
    data = an_action(rng, text, low=low)
    frames = data[0] | data[1] << 8
    names = [name for name in (*(each.decode() for each in AIMS[1:]), "recoil", *("recoil" + each.decode() for each in AIMS[1:])) if rng.random() < 0.8]
    if rng.random() < 0.1:
        names = []
    tags = [("Ignore Aim Blend To Default", 0.5, []), ("Force Aim Direction", 0.04, [("Direction", "i", rng.randrange(8))][rng.random() < 0.2:]), ("Hang", 0.12, []), ("Climbing", 0.1, []), ("Spin Jump", 0.12, []),
            ("Set Action If Charging", 0.1, [("Action", "s", rng.choice(("relax", "fall", "run"))), ("BlendTime", "f", 0.2)][:rng.choice((1, 2))]),
            ("Force Default Action", 0.12, [("run", "b", True), ("WhileAimPressed", "b", True)][:rng.choice((1, 1, 2))])]
    if freely:
        tags += [("Analog Aim", 0.95 if "analog" in text else 0, []), ("Ignore Aim", 0.08, []), ("Crouch", 0.9 if "crouch" in text else 0.1, [])]
    tags += that_fires(rng) if fires else []
    tags += [("Crazy", 0.8, []), ("Can Be Grabbed", 0.1, []), ("Flying", 0.6, [])] if locking else []   # of what she is locked on, which plays the same
    if movements.wet:
        tags.append((NOT_IN_LOW, 0.3, []))
    calls = [struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", *((0, frames) if rng.random() < 0.7 else sorted(rng.sample(range(frames + 1), 2)))) + values(*its)
             for key, chance, its in tags if rng.random() < chance]
    files_of_it = rng.sample(actions.PLAYED, len(names) + 1)
    head, rest = data[:8], data[8:]
    first, default, rest = rest.split(b"\0", 2)
    follows, rest = rest.split(b"\0", 1)
    numbers, own = rest[:16], rest[16:]
    return head[:2] + bytes([head[2] + len(calls), len(names)]) + head[4:] + first + b"\0" + trees.text(files_of_it[0]) + follows + b"\0" + numbers + b"".join(calls) + own + \
        b"".join(trees.text(name) + trees.text(file) for name, file in zip(names, files_of_it[1:]))


def an_action(rng, text, only_spins=False, low=False):
    frames = rng.randrange(8, 34)
    if low:
        own = low_tags(rng, text, frames)
        flags = int(text in ("relax", "run", "crouch")) | 4 | (8 if "turn" in text else 0)
        return struct.pack("<H6B", frames, len(own), 0, 0, 0, 0, 0) + trees.text(text) + trees.text(rng.choice(actions.PLAYED)) + \
            trees.text({"relax2crouch": "crouch", "relax2crouchshot": "crouch", "crouchturn": "crouch", "runinit": "run"}.get(text, "" if text in ("relax", "run", "crouch") else "relax")) + \
            struct.pack("<Ii2f", flags, int(text == "shot"), rng.choice((0.0, 0.12)), -1.0) + b"".join(own)   # "relax" doesn't end a shot
    own = spins(text, frames) if only_spins and text in ("spinjumpinit", "spinfall") else does(rng, text, frames)
    repeats = text in ("relax", "run", "crouch")
    flags = int(repeats) | (4 if rng.random() < 0.8 else 0) | (8 if "turn" in text or rng.random() < 0.15 else 0) | (0x10 if rng.random() < 0.2 else 0)
    follows = "" if repeats or text == "spinjumpinit" or rng.random() < 0.5 else rng.choice(("run", "relax", "fallend"))
    return struct.pack("<H6B", frames, len(own), 0, 0, 0, 0, 0) + trees.text(text) + trees.text(rng.choice(actions.PLAYED)) + trees.text(follows) + \
        struct.pack("<Ii2f", flags, 0 if repeats else rng.randrange(3), rng.choice((0.0, 0.12)), -1.0) + b"".join(own)


def an_actor(rng, halves, only_spins=False, low=False, aimed=False, freely=False, fires=False):
    texts = [*ACTIONS, "spinfall"] if only_spins else [*ACTIONS, *CROUCHING] if low else [*ACTIONS, *FREELY] if freely else ACTIONS
    sets = [trees.text(half) + trees.listed([an_aimed_action(rng, text, low, freely, fires) if aimed else an_action(rng, text, only_spins, low) for text in texts]) for half in halves]
    return actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed(sets)])


def floors(rng):
    level = a_box(b"floor", b"GENERIC", 9000, 200)
    rise = rng.choice((-250, -90, -20, 20, 90, 250))
    slope = a_floor((-900, 0), (-900, 300 + abs(rise)), (-100, 300 + abs(rise)), (300, 300 + abs(rise) + rise), (900, 300 + abs(rise) + rise), (900, 0))
    steps = [a_box(b"step_%d" % i, b"GENERIC", 90, 200, 45 + 90 * i, (0, 0, 20, 20, 60, 60)[i]) for i in range(6)]
    gap = [a_box(b"one", b"GENERIC", 900, 200, -500), a_box(b"other", b"GENERIC", 900, 200, 500)]
    return rng.choice(((a_file(level), 102), (a_file(slope), 330 + abs(rise)), (a_file(a_box(b"floor", b"GENERIC", 1800, 200, -900), *steps), 102), (a_file(*gap), 102),
                       (a_file(level, a_box(b"wall", b"GENERIC", 100, 600, 250), a_box(b"ledge", b"GENERIC", 100, 220, -300)), 102)))


OILY = []                                                       # more of the walls have oil, and most of those are upright


def shaft(rng):
    """Two walls, each upright, leaning a little or much, of boxes or polygons, some with oil, some narrow enough that there is no room to jump off."""
    wide, rows = rng.choice((130, 190, 260, 380)), [a_box(b"floor", b"GENERIC", 9000, 200)]
    for side in (-1, 1):
        near, lean, name = side * wide / 2, rng.choice((0, 0, 0, 0, 0, 20, -0.5) if OILY else (0, 0, 0, 20, -20, 150, 700)), b"left" if side < 0 else b"right"
        if not OILY and rng.random() < 0.4:
            rows.append(a_box(name, b"GENERIC", 200, 5000, near + side * 100, 2500))
            continue
        corners = [(near, 50), (near + side * lean, 5000), (near + side * (abs(lean) + 300), 5000), (near + side * (abs(lean) + 300), 50)]
        rows.append(a_floor(*(corners if side > 0 else corners[::-1]), name=name, surface=2 if OILY else rng.choice((1, 1, 1, 2))))
    return a_file(*rows), 102


def ceilings(rng):
    """A floor with ceilings from lower than she crouches to a little higher than she stands, with gaps between them; and where they are."""
    wide, places = 9000 if rng.random() < 0.6 else 700, []
    for x in range(-900, 900, 300):
        if rng.random() < 0.7:
            places.append((x + 20, x + 280, 100 + rng.choice((120, 150, 165, 171, 175, 200))))
    rows = [a_box(b"low_%d" % i, b"GENERIC", last - first, 100, (first + last) / 2, side + 50) for i, (first, last, side) in enumerate(places)]
    return a_file(a_box(b"floor", b"GENERIC", wide, 200), *rows), 102, places


def a_climb(rng, up=None, ahead=None):
    """An animation that carries her ahead and up about as far as from an edge onto it, now and then too far or not far enough."""
    drawn_up, drawn_ahead, frames = rng.choice((66, 66, 70, 90, 40)), rng.choice((60, 90, 90, 90, 150)), rng.randrange(4, 8)
    up, ahead = drawn_up if up is None else up, drawn_ahead if ahead is None else ahead
    tracks, at = b"", 0x14 + 0x28
    places = []
    for to in (0, up, ahead):
        places.append(at + len(tracks))
        tracks += struct.pack("<2H12f", 3, 2, 0, 0, 0, 0, frames, to, 0, 0, 1000, to, 0, 0)   # after a key the original goes on by its slope, far away
    for still in (0, 0, 0, 1, 1, 1):                                         # its turns and its size
        places.append(at + len(tracks))
        tracks += struct.pack("<2HIf", 0, 2, 0, still)
    return struct.pack("<4s2IfI10I", b"MANM", 0x60001, 0, 1000, 1, zlib.crc32(b"DC_RootMotion") ^ 0xFFFFFFFF, *places) + tracks


def pillars(rng, only=None):
    """Pillars with square corners, their tops where she takes hold or can't: near the ground, under a ceiling, leaning, with something on them. Where each corner is, and on which side of it the wall."""
    rows, corners = [a_box(b"floor", b"GENERIC", 9000, 200)], []
    for i, x in enumerate(range(-1800, 1801, 600)):
        wide, high, kind = rng.choice((60, 100, 300)), rng.choice((235, 260, 500, 900)), only or rng.choice(("plain", "plain", "plain", "plain", "plain", "ceiling", "taken", "leans", "beside", "slopes"))
        wide = 300 if kind == "farther" else wide
        top, half = 100 + high, wide / 2
        name = b"pillar_%d" % i
        if kind in ("leans", "slopes"):
            by = rng.choice((2, 20, 60))
            shape = [(x - half, 100), (x - half + (by if kind == "leans" else 0), top), (x + half, top + (by if kind == "slopes" else 0)), (x + half, 100)]
            rows.append(a_floor(*shape, name=name))
        else:
            rows.append(a_box(name, b"GENERIC", wide, high, x, 100 + high / 2))
        if kind == "ceiling":
            rows.append(a_box(b"over_%d" % i, b"GENERIC", 500, 50, x, top + 25 + rng.choice((15, 25, 60, 120))))
        if kind == "taken":
            rows.append(a_box(b"on_%d" % i, b"GENERIC", 40, 40, x + rng.choice((-1, 1)) * (half - 20 - rng.choice((0, 10, 30))), top + 20))
        if kind == "farther":                                          # room to hang and to begin a climb, but not to end one
            rows.append(a_box(b"on_%d" % i, b"GENERIC", 140, 110, x, top + 55))
        if kind == "beside":
            rows.append(a_box(b"beside_%d" % i, b"GENERIC", 40, high, x - half - 100, 100 + high / 2 - rng.choice((0, 50))))
        corners += [(x - half, top, 1), (x + half, top, -1)]
    return a_file(*rows), corners


def at_edges(rng, both, corners, walls):
    """She is thrown at one corner after another, holding the stick to it; when she hangs she aims about, and now and then lets go, jumps off or loses what she hangs from."""
    its, since, side = both.original, 99, 1
    both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
    if walls:
        both.do(",")
    both.do("I", rng.choice((0, 4, 5)))
    if walls and rng.random() < 0.3:
        both.do("U", rng.randrange(1, walls))
    away = None

    def change(both, _step):
        nonlocal since, side, away
        hangs = word(its.moving + 0x754) and word(word(its.moving + 0x754) + 8) == 3   # she has no state before her first step
        found["steps hanging"] += hangs
        since += 1
        if away is not None:
            both.do("L", away, 1)
            away = None
        carried_off = not abs(real(its.entity + 0x80)) < 1e6             # a drawn animation may carry her anywhere
        if carried_off or since > (30 if hangs else 14) or not hangs and since > 3 and movements.byte(its.moving + 0x1B0):
            x, y, side = rng.choice(corners)
            both.do("p", more=floats(x - side * rng.uniform(15, 70), y - 63.5 + rng.uniform(-30, 45), 0))
            both.do("f", more=floats(0, rng.choice((1, 1, 1, -1)) * side * math.pi / 2, 0))
            both.do("v", more=floats(side * rng.choice((0, 200)), rng.choice((0.002, 200, -200, -900)), 0))
            name = rng.choice((b"fall", b"fall", b"spinjumpinit", b"fallanalog")) + b"\0"
            both.do("P", rng.choice((2, 0)), len(name), name)
            both.do("S", more=stick(side))
            if rng.random() < 0.7:
                both.do("W", 19, more=struct.pack("<3i", rng.choice((0, 0, 1, 2, -1)), rng.random() < 0.9, 0))
            both.do("H", 7, rng.choice((3, 3, 2, 1)), floats(rng.uniform(-1, 1), rng.uniform(-1, 1)))
            since = 0
        elif hangs and since % 6 == 5 or rng.random() < 0.03:
            angle, length = math.radians(rng.choice((0, 0, 30, 45, 90, 90, 180, 180, 150, 225, 270))), rng.choice((1, 1, 0.4, 0))
            both.do("S", more=stick(math.cos(angle) * length, length, math.sin(angle) * length))
        if hangs:
            what = rng.random()
            if what > 0.98:
                both.do("^")
                found["hangs that the ball ends"] += 1
            if what < 0.06:
                both.do("B", 1)
                found["presses hanging"] += 1
            elif what < 0.10 and since:                                         # what the original hears is one list, not two
                both.do("H", 7, rng.choice((3, 2, 1)), floats(rng.uniform(-1, 1), rng.uniform(-1, 1)))
            elif what < 0.14:
                name = rng.choice((b"blockhang", b"meleehang", b"hang", b"hanginit", b"fall")) + b"\0"
                both.do("P", 2, len(name), name)
            elif what < 0.2:
                if rng.random() < 0.2:
                    both.do("W", 19, more=struct.pack("<3i", rng.choice((0, 1)), 1, 0))
                both.do("W", rng.choice((0, 0, 161, 169, 169, 4)), rng.choice((1, 1, 5, 5, 5, 0x41, 0xC1)), floats(0, 0, 0))
            elif what < 0.23 and walls:
                on = movements.behind(word(word(its.moving + 0x754) + 0x34))
                if on in its.colliders:
                    away = its.colliders.index(on)
                    both.do("L", away, rng.choice((2, 1, 9)))
    return change


def count_hangs():
    """What of it happens in the original."""
    where = {0x3BBB80: "times she took hold", 0x3BB700: "times she let go", 0x3BB304: "jumps off", 0x3BB120: "times she fell", 0x5E3B88: "changes heard", 0x3BB9E4: "guns raised", 0x36F29C: "holds looking away",
             0x36F2F8: "holds aiming freely", 0x3BB568: "climbs", 0x3BB68C: "climbs as the ball", 0x3BB5BC: "climbs refused",
             0x5AA284: "motions of a climb looked at", 0x5AA3B0: "with room half way", 0x5AA3F4: "and at its end", 0x3BAED0: "events that put her up there", 0x3BAE90: "events that end a shot", 0x2C44FC: "corners of someone's", 0x36EF18: "corners near the ground, or none"}

    def one(_uc, address, _size, _data):
        found[where[address]] += 1
    for at in where:
        found[where[at]] = 0
        guest.uc.hook_add(guest.UC_HOOK_CODE, one, begin=at, end=at)
    return where.values()


def with_edges():
    with_her_aim()
    guest.uc.hook_del(guest.HOOKS.pop(0x36EAE8))
    guest.CALLED[0x1EB828] = is_a
    guest.CALLED[0x212C5C] = run_there(0x212C5C)                          # where a joint of her model is in an action
    guest.HOOKS[0x212C5C] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x212C5C, end=0x212C5C)

    def as_ours(uc, _address, _size, _data):                             # of a matrix without an inverse the original leaves what its stack held
        to, of = guest.arg(0), guest.arg(1)
        uc.mem_write(to, bytes(uc.mem_read(of, 0x40)))
    guest.uc.hook_add(guest.UC_HOOK_CODE, as_ours, begin=0x5B403C, end=0x5B403C)
    return count_hangs()


def hangs_drawn(rng):
    counted = with_edges()
    actions.PLAYED[:] = [CLIMBS, *(f"{each}.bcskla" for each in "abcdefghijklmn")]
    for turn in range(40):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        count = actions.joints_of(model)
        mover = None
        if turn % 8:                                                # the joint that moves her; without one she can't climb
            model, mover = with_joint(rng, model, count, b"DC_RootMotion")
        halves = ("Top", "Bottom")                                  # the free aim asks for the upper one by its name
        bones = [f"joint{i}" if i != mover else "DC_RootMotion" for i in range(count)]
        moves = lambda half: trees.listed([trees.text("RootMotion") + b"b" + bytes([half != "Top" and turn % 4 in (1, 2)]), trees.text("Bone") + b"s" + trees.text(rng.choice(bones))])  # noqa: E731
        nodes = [trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]), *(trees.text(half) + trees.text(trees.ANIMATED[3]) + moves(half) for half in halves)]
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves]) + trees.text("n")
        texts = dict.fromkeys([*ACTIONS, *CROUCHING, *HANGING, "hangclimb2mb", *FREELY])
        actor = actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed([trees.text(half) + trees.listed([a_hanging_action(rng, text) for text in texts]) for half in halves])])
        walls, corners, hers = *pillars(rng, "farther" if turn % 3 == 1 else None), made_up_samus(movements.a_circle(b"Ball", 22, 22))
        if turn % 3:                                                # else her own box is in the way of most climbs, as it is there
            hers = hers.replace(b"Stand Collider\0\0\0GENERIC\0", b"Stand Collider\0\0\0AI\0")
        both = one_of_her(walls, model, tree, actor, {each: actions.with_mover(rng, count) if each != CLIMBS else a_climb(rng) for each in actions.PLAYED}, hers, rng.choice((1, 1, 1.25)), greatest=rng.choice((42, 42, 42, 60, 25)), hangs=True)
        walked(both, (0, 102, 0), 120, at_edges(rng, both, corners, len(both.original.colliders)), odd_order=turn % 4 == 3)
    if not all(found[each] for each in counted):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def drawn(rng, jumps=False, walls_too=False, low=False, aimed=False, freely=False, fires=False):
    for turn in range(36 if locking else 20 if fires else 40):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        muzzle = None
        if fires and turn % 8:                                                  # now and then without one
            model, muzzle = with_joint(rng, model, actions.joints_of(model))
        count, two = actions.joints_of(model), rng.random() < 0.5 or freely     # the free aim asks for the upper half by its name
        halves = ["Top", "Bottom"] if two else ["FullBody"]

        def told(moves):
            rows = [trees.text("RootMotion") + b"b" + bytes([moves])] + ([trees.text("Bone") + b"s" + trees.text(f"joint{rng.randrange(count)}")] if two else [])
            return trees.listed(rows)
        nodes = [trees.text(half) + trees.text(trees.ANIMATED[3 if aimed else 0]) + told(half != "Top" and not (low and turn % 4)) for half in halves]
        if two:
            nodes.insert(0, trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]))
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves] if two else []) + \
            trees.text("n" if two else halves[0])
        places = ()
        if low and turn % 2:
            walls, high, places = ceilings(rng)
        else:
            walls, high = shaft(rng) if walls_too else floors(rng)
        under = sum(rng.choice(places)[:2]) / 2 if places else 0
        both = one_of_her(walls, model, tree, an_actor(rng, halves, walls_too, low, aimed, freely, fires), {each: renamed(actions.with_mover(rng, count), muzzle) for each in actions.PLAYED}, made_up_samus(
            *(a_box(b"on_" + bone, b"DAMAGE", 20, 20, 5, 9, bone=bone) for bone in (b"joint0", b"joint%d" % (count - 1), b"nowhere")), *([a_box(b"To Morph Collider", b"GENERIC", 84, 84, 0, 42)] if not aimed else []), *([a_box(b"Spin Jump Collider", b"GENERIC", 60, 90, 0, 80)] if walls_too else []), *([a_box(b"Crouch Collider", b"HITTABLE_PLAYER", 60, 90, 0, 45)] if low else [])), rng.choice((1, 1, 1.25)))
        change, presses = at_walls(rng, both, (0, 0, 1, 2, 3)[turn % 5]) if walls_too else crouches(rng, both, turn % 5 == 0 or AS_BALL, places) if low else sticks(rng), buttons(rng, both) if jumps else None
        if aimed:
            ways = change
            change = locks(rng, both, low) if locking else shoots(rng, both, low, freely) if fires else aims(rng, both, low, freely=freely)
            if AS_BALL:
                change = one_after_the_other(change, ways)

        def all_of_it(both, step):
            change(both, step)
            if rng.random() < 0.05:                                             # as when a drag with the Grapple Beam ends
                both.do("W", 76, rng.choice((1, 2, 5, 13, 13, 13, 12)), floats(rng.choice((0.15, 0.4, 1, 1, -1))))
            held = real(both.original.moving + 0x2DC) > 0
            found["steps held to her side"] += held
            found["of them asked to the other"] += held and real(both.original.moving + 0x60) > 0 and real(both.original.moving + 0x30) * real(both.original.moving + 0x48) < 0
            found["steps with another collider"] += word(both.original.moving + 0x1C0) != 0
            if jumps and not (locking and step % 40 < 30):
                presses(both, step)
            if step % 16 == 5 and not low:
                both.do("K", rng.choice((0, 2, 6, 6)))
            if not abs(real(both.original.entity + 0x80) - high) < (4000 if walls_too else 400 if low else 1500):             # a drawn animation may carry her anywhere
                both.do("p", more=floats(under, high, 0))
                both.do("f", more=floats(0, 1.5707964, 0))
            if rng.random() < (0.005 if locking else 0.02 if low else 0.06) and not walls_too:
                both.do("P", rng.choice((0, 2)), len(its := rng.choice(ACTIONS).encode() + b"\0"), its)
        walked(both, (under if places else 0 if walls_too else rng.uniform(-300, 200), high + rng.choice((0, 0, 40)), 0), 70, all_of_it, rng.choice((-1, 1)), odd_order=turn % 2 > 0)
    if not (jumps or walls_too or low or aimed) and not (found["of them asked to the other"] and found["steps with another collider"]):
        raise SystemExit(f"never held to her side, or never with another collider: {movements.summary()}")
    return movements.summary()


# --- the player's own -----------------------------------------------------------------------------------------------------------------

def in_first_level(rng, jumps=False, walls_too=False, low=False, aimed=False, freely=False, fires=False, hangs=False, low_edged=False, gaps=False):
    import packs
    import re
    rom, its = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for key, first, end in packs.read_pack(pack):
                its.setdefault(key, bytes(pack[first:end]))

    def file(path):
        return its[guest.hash_of(path.encode())]
    hers = "actors/characters/samus/"
    actor, walls = file(hers + "charclasses/samus.bmsad"), file("maps/levels/c10_samus/{0}/{0}.bmscd".format("s010_area1" if gaps else "s000_surface"))
    group = actions.GROUP.search(actor)
    animations = {each: file(each) for each in sorted({each.decode() for each in re.findall(rb"[\w/.\-]+\.bcskla", actor)})
                  if re.match(r"(relax|run|fallend|crouch|walk|jump|spin|fall|turn|hang|meleehang|blockhang|border|climb)" if gaps else r"(relax|run|fallend|crouch|walk|jump|spin|fall|turn|hang|meleehang|blockhang|border)" if aimed else r"(relax|run|fallend|crouch|walk|jump|spin|fall)" if jumps or walls_too or low else
                              r"(relax|run|fallend|crouch|walk)", each.split("/")[-1]) and not re.search("no such" if fires or hangs else "recoil" if aimed else "analog|recoil|shot", each)}
    actions.PLAYED[:] = animations
    found["of her animations"] = len(animations)
    for each in {each.decode() for each in re.findall(rb"[\w/.\-]+\.bcskla", actor)} - set(animations):   # stood in for by one of those
        animations[each] = animations[actions.instead_of(each)]
    model, tree = file(hers + "models/samuspower.bcmdl"), file("system/animtrees/samus.bmsat")
    shapes = file(hers + "collisions/samus.bmscd")
    if gaps:                             # the ball's circle too, as that of the ball that she could be
        at = shapes.index(b"\0", 12) + 1
        shapes = shapes[:at] + struct.pack("<I", struct.unpack_from("<I", shapes, at)[0] + 1) + shapes[at + 4:] + movements.a_circle(b"Ball", 42, 0)
    for turn in range(12 if low or locking else 6):
        both = one_of_her(walls, model, tree, actions.head(rng) + actor[group.start():], animations, shapes, in_use=True, greatest=42 if hangs else 90, hangs=hangs)
        level = next(each for each in both.original.colliders if movements.space.said(each + 0x28) == "collision")
        points = [struct.unpack("<2f", guest.uc.mem_read(corner, 8)) for polygon in movements.space.rows(word(level + 0x74) + 0x44, 0x30) for corner in movements.space.rows(polygon, 0xC)]
        polygons = [[struct.unpack("<2f", guest.uc.mem_read(corner, 8)) for corner in movements.space.rows(polygon, 0xC)] for polygon in movements.space.rows(word(level + 0x74) + 0x44, 0x30)]
        if walls_too:                    # where a wall goes up a good way
            points = [min(one, other, key=lambda at: at[1]) for its_own in polygons for one, other in zip(its_own, its_own[1:]) if abs(one[1] - other[1]) > 400 and abs(one[0] - other[0]) < 60]
        if low:                          # in the middle of a floor
            points = [((one[0] + other[0]) / 2, (one[1] + other[1]) / 2) for its_own in polygons for one, other in zip(its_own, its_own[1:]) if other[0] - one[0] > 300 and abs(other[1] - one[1]) < 100]
        if gaps:                         # one or two blocks above a floor, and one block high
            found["gaps in the level"] = len(corners := gaps_of(polygons, real(level + 0x40), real(level + 0x50)))
            x, y, side = rng.choice(corners)
            walked(both, (x - side * 45, y + HER_FEET, 0), 240, at_gaps(rng, both, corners, HER_FEET, (38, 78), (7, 8, 10)))
            continue
        if hangs:                        # where a level top ends at an upright wall
            dx, dy, corners = real(level + 0x40), real(level + 0x50), []
            for its_own in polygons:
                for i, (x, y) in enumerate(its_own):
                    last, following = its_own[i - 1], its_own[(i + 1) % len(its_own)]
                    for (ax, ay), (bx, by) in ((last, following), (following, last)):
                        if abs(ay - y) < 0.01 and abs(ax - x) > 1 and abs(bx - x) < 0.01 and by < y - 60:
                            corners.append((x + dx, y + dy, 1 if ax > x else -1))
            found["corners in the level"] = len(corners)
            x, y, _ = rng.choice(corners)
            if low_edged:
                both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
                both.original.a_block = both.original.room("a block", 0x100)
            walked(both, (x, y + 30, 0), 200, low_edges(rng, both, corners, HER_FEET) if low_edged else at_edges(rng, both, corners, 0))
            for corner in rng.sample(corners, 6) if low_edged else ():
                asked_directly(rng, both, corner, HER_FEET)
            continue
        x, y = rng.choice(points)
        walks, presses = at_walls(rng, both, (0, 1, 2)[turn % 3]) if walls_too else crouches(rng, both, turn % 6 == 5) if low else sticks(rng), buttons(rng, both) if jumps else None
        if aimed:
            walks = locks(rng, both) if locking else shoots(rng, both, freely=freely) if fires else aims(rng, both, fires=False, freely=freely)

        def change(both, step):
            walks(both, step)
            if jumps:
                presses(both, step)
        walked(both, (x + real(level + 0x40) + rng.uniform(-150, 150), y + real(level + 0x50) + rng.choice((1, 30)), 0), 120, change, rng.choice((-1, 1)))
    return movements.summary()


def own_animation():
    """Each of an action's animations is an object of its own in the original (0x209DBC), also when two name one file: "front" and "Default" often do."""
    shared = actions.animation_then()
    if not shared:
        return 0
    key, own = (files.arg(0), word(files.arg(1))), actions.the.setdefault("own", {})
    if key not in own:
        own[key] = files.allocate(0x6C)
        data = [each - shared + own[key] if shared <= each < shared + 0x6C else each for each in struct.unpack("<27I", files.uc.mem_read(shared, 0x6C))]
        files.uc.mem_write(own[key], struct.pack("<27I", *data))
        actions.the.setdefault("file of", {})[own[key]] = next(name for name, its in actions.the["loaded"].items() if its - 0x10 == shared)
    return own[key]


def gun_that_fires():
    """0x2A8AFC, as the laser (0x29F608) asks it whether to stay away: no. Nobody else gets one."""
    if guest.uc.reg_read(guest.arm.UC_ARM_REG_LR) != 0x29F664:
        return 0
    beam = movements.current.room("gun that fires", 0x40)
    guest.put(beam, 0x6CCD80)
    return beam


def with_her_aim():
    guest.uc.hook_del(guest.HOOKS.pop(0x2C7B54))                     # jumping into a gap: only one with an aim does
    guest.uc.hook_add(guest.UC_HOOK_CODE, lambda *at: None if movements.current.real_aim else guest.at_call(*at), begin=0x2C7B54, end=0x2C7B54)
    files.CALLED[0x2184F0] = own_animation
    guest.CALLED[0x2A8AFC] = gun_that_fires
    guest.CALLED[0x2A127C] = lambda: files.call(0x2A127C, guest.arg(0))
    for each in (0x351C10, 0x3512D0):                               # her actions' time, and whether one may play
        guest.CALLED[each] = run_there(each)
    for each in (0x2A127C, 0x351C10, 0x3512D0):
        guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
    files.uc.hook_del(NO_AIM)
    files.CALLED[0x1D42CC] = lambda: 0                              # her model, brought up to date at once
    files.uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x1D42CC, end=0x1D42CC)
    actions.NAMES.update({0x70F388: "Ignore Aim Blend To Default", 0x70F38C: "Force Aim Direction", 0x70F3AC: "fallanaloginvert", 0x70F390: "Crazy"})   # 0x6016FC's


def aims_drawn(rng):
    with_her_aim()
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    drawn(rng, jumps=True, aimed=True)
    return drawn(rng, low=True, aimed=True)


def walls_drawn(rng):
    drawn(rng, walls_too=True)
    OILY.append(True)
    drawn(rng, walls_too=True)
    if found["times she slips on oil"] < 10:
        raise SystemExit(f"hardly slips on oil: {movements.summary()}")
    return movements.summary()


def in_water(rng):
    """What slows her comes and goes, and with water the actions for it."""
    movements.wet = random.Random("wet")
    with_her_aim()
    actions.NAMES[0x7085B8] = NOT_IN_LOW
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    drawn(rng, jumps=True, aimed=True)
    drawn(rng, walls_too=True)
    for each in ("times slowed", "times another is slowed", "actions changed for water"):
        if found[each] < 20:
            raise SystemExit(f"hardly {each}: {movements.summary()}")
    return movements.summary()


def aims_in_first_level(rng):
    with_her_aim()
    return in_first_level(rng, jumps=True, aimed=True)


def frees_drawn(rng):
    with_her_aim()
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    return drawn(rng, jumps=True, aimed=True, freely=True)


def frees_in_first_level(rng):
    with_her_aim()
    return in_first_level(rng, jumps=True, aimed=True, freely=True)


def hangs_in_first_level(rng):
    counted = with_edges()
    in_first_level(rng, aimed=True, hangs=True)
    if not all(found[each] for each in counted if each in ("times she took hold", "times she let go", "jumps off", "times she fell", "holds looking away", "holds aiming freely")):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def low_edges(rng, both, corners, feet=0):
    """She is thrown at one corner after another, her feet about as high as it; they are so far below her place."""
    its, since, side = both.original, 99, 1

    def change(both, _step):
        nonlocal since, side
        since += 1
        if not abs(real(its.entity + 0x80)) < 1e6 or since > 7 or since > 2 and movements.byte(its.moving + 0x1B0):
            x, y, side = rng.choice(corners)
            both.do("p", more=floats(x - side * rng.uniform(15, 60), y + (feet + rng.uniform(-45, 25) if rng.random() < 0.7 else rng.uniform(-93, -18)), 0))   # or as high as where she hangs
            both.do("f", more=floats(0, rng.choice((1, 1, 1, 1, -1)) * side * math.pi / 2, 0))
            both.do("v", more=floats(side * rng.choice((0, 200, 500)), rng.choice((0.002, 200, -200, -900)), 0))
            name = rng.choice((b"fall", b"fall", b"spinjumpinit", b"hang2fall")) + b"\0"
            both.do("P", rng.choice((2, 0)), len(name), name)
            both.do("S", more=stick(rng.choice((side, side, side, 0, -side))))
            since = 0
    return change


HER_FEET = 126.6                                                    # of her own collision file
STAGES = {0x2C8FC8: "low edges looked and moved at", 0x2C901C: "with a side that is upright or level", 0x2C9128: "that she may go to", 0x2C9158: "with an action",
          0x2C92B4: "near her", 0x2C930C: "with room asked for", 0x2C9310: "low edges found in all", 0x36E410: "steps up begun", 0x36E558: "steps up played", 0x36EB50: "holds asked for in a boss's fight", 0x36EB74: "holds that no boss forbids"}


def count_low_edges():
    def one(_uc, address, _size, _data):
        found[STAGES[address]] += 1
    for at, what in STAGES.items():
        found[what] = 0
        guest.uc.hook_add(guest.UC_HOOK_CODE, one, begin=at, end=at)
    return STAGES.values()


def a_small_climb(rng):
    return a_climb(rng, rng.choice((0, 0, 10, 20, 40)), rng.choice((0, 20, 30, 45, 60)))


def asked_directly(rng, both, corner, feet=0):
    """Its answer and hers in one place, with each number that a branch asks now and then none."""
    x, y, side = corner
    for _ in range(30):
        place = [x - side * rng.uniform(10, 45), y + feet + rng.uniform(-15, 15), 0]
        both.do("p", more=floats(*place))
        both.do("f", more=floats(0, side * math.pi / 2, 0))
        name = rng.choice((b"fall", b"fall", b"fall", b"hang")) + b"\0"
        both.do("P", 2, len(name), name)
        around = lambda *of: rng.choice(of)  # noqa: E731
        values = [*place, x, y + rng.choice((0, 0, -10, 30)), 0,
                  side * around(1, 1, 1, 0.5, -1), around(0, 0, -0.9, -0.95, -0.85, 0.5), 0,
                  *around((-side, 0), (-side, 0), (0, 1), (0.6, 0.8), (0.1, 0.8), (-0.1, 0.8), (0.8, 0.1), (0.8, -0.1), (0.05, 0.9), (0.10000001, -0.10000001)), 0,
                  side * around(1, 1, 1, -1), 0, 0, side * around(1, 1, 0, -1), 0, 0, around(1, 1, 0, 0.3), around(0, 0, 200, -200, -300), around(0, 0, 100, -100)]
        if rng.random() < 0.4:                                      # the place, the touch, the look, the way, how much and the speeds
            which = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 12, 15, 18, 19, 20))
            values[which] = rng.choice((math.nan, math.nan, -math.nan, math.inf, -math.inf, 0.0, -0.0))
            found["asked with a number that is none"] += values[which] != values[which]
        found["asked directly"] += 1
        both.do("h", rng.choice((1, 1, 1, 1, 1, 1, 1, 0)), rng.choice((0, 0, 0, 0, 1, 2, 4)), floats(*values))
        kept = [*place, side * around(1, 1, 1, -1, math.nan), 0, 0, side * around(1, 1, 1, -1, math.nan), 0, 0]
        made = found["steps up made"]
        both.do("i", 0, rng.choice((1, 1, 1, 1, 0)), floats(*kept))
        for _ in range(3 if found["steps up made"] > made else 0):  # she goes on with it
            both.original.stepped = 1
            both.step()
            both.do("V", more=floats(1 / 30))
            both.do("D", more=floats(1 / 30))
            both.do("M", 1, 1, floats(1 / 30))
        found["steps up asked with a number that is none"] += kept[3] != kept[3] or kept[6] != kept[6]


def polygons(corners_of, name=b"collision"):
    """The walls in use of a level: one collider of several polygons."""
    box = lambda points: floats(*(f(each[i] for each in points) for f in (min, max) for i in (0, 1)))  # noqa: E731
    data = struct.pack("<I", len(corners_of))
    for points in corners_of:
        data += struct.pack("<If?", len(points), 7, True) + b"".join(struct.pack("<2fI", *each, 0) for each in points) + box(points)
    return name + b"\0\0\0GENERIC\0\1POLYCOLLECTION2D\0" + floats(0, 0, 0) + data + box([each for points in corners_of for each in points]) + b"\0"


def with_low_edges():
    counted = [*with_edges(), *count_low_edges()]
    guest.uc.hook_del(guest.HOOKS.pop(0x12091C))
    guest.CALLED[0x5B4B04] = lambda: 0                              # the block at a touch: none is one of a level's
    guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x5B4B04, end=0x5B4B04)
    return counted


def low_edges_drawn(rng):
    counted = with_low_edges()
    actions.PLAYED[:] = [CLIMBS, *(f"{each}.bcskla" for each in "abcdefghijklmn")]
    for turn in range(24):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        count = actions.joints_of(model)
        model, mover = with_joint(rng, model, count, b"DC_RootMotion")
        halves = ("Top", "Bottom")
        bones = [f"joint{i}" if i != mover else "DC_RootMotion" for i in range(count)]
        moves = lambda half: trees.listed([trees.text("RootMotion") + b"b" + bytes([half != "Top" and turn % 4 in (1, 2)]), trees.text("Bone") + b"s" + trees.text(rng.choice(bones))])  # noqa: E731
        nodes = [trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]), *(trees.text(half) + trees.text(trees.ANIMATED[3]) + moves(half) for half in halves)]
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves]) + trees.text("n")
        texts = dict.fromkeys([*ACTIONS, *CROUCHING, *HANGING, *FREELY, *["borderup"] * (turn % 8 != 7)])
        actor = actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed([trees.text(half) + trees.listed([a_hanging_action(rng, text) for text in texts]) for half in halves])])
        rows, corners, over = [[(-3000, 0), (-3000, 100), (3000, 100), (3000, 0)]], [], []
        for x in range(-1800, 1801, 600):
            top, half, lean = 100 + rng.choice((60, 150, 400)), rng.choice((60, 150)), rng.choice((0, 0, 0, 2, 40))
            rows.append([(x - half, 90), (x - half + lean, top), (x + half - lean, top), (x + half, 90)])
            corners += [(x - half + lean, top, 1), (x + half - lean, top, -1)]
            if rng.random() < 0.3:                                  # no room up there
                rows.append([(x - half, top + 60), (x - half, top + 90), (x + half, top + 90), (x + half, top + 60)])
        both = one_of_her(a_file(polygons(rows)), model, tree, actor, {each: actions.with_mover(rng, count) if each != CLIMBS else a_small_climb(rng) for each in actions.PLAYED}, made_up_samus(),
                          rng.choice((1, 1, 1.25)), in_use=True, greatest=rng.choice((42, 90)), hangs=True)
        both.original.a_block = both.original.room("a block", 0x100)
        both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
        boss = (b"", b"queen", b"ridley", b"manicminerbot")[turn // 2 % 4] + b"\0"
        both.do("y", int(boss != b"\0"), len(boss), boss)
        found[f"with {boss[:-1].decode() or 'no boss'}"] += 1
        walked(both, (0, 102, 0), 90, low_edges(rng, both, corners))
        for corner in rng.sample(corners, 3):
            asked_directly(rng, both, corner)
        both.do("y", 0, len(boss), boss)
    if not all(found[each] for each in (*STAGES.values(), "times she took hold", "steps of borderup", "steps up made", "steps up asked with a number that is none")):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def low_edges_in_first_level(rng):
    with_low_edges()
    in_first_level(rng, aimed=True, hangs=True, low_edged=True)
    if not all(found[each] for each in (*list(STAGES.values())[:9], "steps of borderup", "steps up made")):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


GAPS = {0x2C7BE8: "gaps asked for", 0x2C7F00: "beside a wall", 0x2C7D98: "with a wall looked for", 0x2C7E14: "and found", 0x2C7EDC: "turned round for it", 0x2C7E8C: "turned away for good",
        0x2C7F34: "with the ball", 0x2C7FC0: "climbs of one looked at", 0x2C8068: "climbs of two looked at", 0x2C808C: "with room for two", 0x2C8184: "gaps found", 0x2C817C: "with room for her too",
        0x2C5408: "climbs of one", 0x2C542C: "climbs of two"}


def with_gaps():
    counted = with_edges()

    def one(_uc, address, _size, _data):
        found[GAPS[address]] += 1
    for at, what in GAPS.items():
        found[what] = 0
        guest.uc.hook_add(guest.UC_HOOK_CODE, one, begin=at, end=at)
    return counted


def at_gaps(rng, both, corners, feet=0, reach=(20, 45), after=(2, 3, 5, 8)):
    """She stands before one gap after another, the stick to it for some steps or since now, looking there or away, and jumps."""
    its, since, side, waits = both.original, 99, 1, 0
    both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
    both.do(",")

    def change(both, _step):
        nonlocal since, side, waits
        since += 1
        if not abs(real(its.entity + 0x80)) < 1e6 or since > waits + 5:
            x, y, side = rng.choice(corners)
            both.do("p", more=floats(x - side * rng.uniform(*reach), y + feet + rng.choice((0, 0, 0.5, 2)), 0))
            both.do("f", more=floats(0, rng.choice((1, 1, 1, 1, -1)) * side * math.pi / 2, 0))
            both.do("v", more=floats(0, 0, 0))
            name = rng.choice((b"relax", b"relax", b"run", b"crouch")) + b"\0"
            both.do("P", rng.choice((2, 0)), len(name), name)
            both.do("S", more=stick(rng.choice((side, side, side, side, 0))))
            both.do("I", rng.choice((4, 4, 4, 4, 5, 6, 0)))
            both.do("H", 7, rng.choice((3, 3, 3, 3, 2)), floats(rng.uniform(-1, 1), rng.uniform(-1, 1)))
            since, waits = 0, rng.choice(after)
        if since == waits:
            if rng.random() < 0.7:
                both.do("S", more=stick(rng.choice((side, side, side, side, -side, side * 0.6))))
            both.do("B", 1)
    return change


def gaps_of(polygons, dx, dy):
    """The corners at their floors' ends, as high as the floor outside: where, and on which side of it the gap."""
    corners, level_ones = [], [(min(one[0], other[0]), max(one[0], other[0]), one[1]) for each in polygons for one, other in zip(each, each[1:] + each[:1]) if abs(one[1] - other[1]) < 1]
    over = lambda x: sorted(y for left, right, y in level_ones if left <= x <= right)  # noqa: E731
    for each in polygons:
        for i, (x, y) in enumerate(each):
            for (ax, ay), (bx, by) in ((each[i - 1], each[(i + 1) % len(each)]), (each[(i + 1) % len(each)], each[i - 1])):
                if abs(ay - y) < 1 and abs(ax - x) > 90 and abs(bx - x) < 1 and by < y - 60:
                    side = 1 if ax > x else -1
                    ceiling, floor = next((at for at in over(x + side * 50) if at > y + 5), y), max((at for at in over(x - side * 45) if at < y - 5), default=y)
                    room = min((at for at in over(x - side * 45) if at > y), default=math.inf) - floor   # for her before it
                    if 90 < ceiling - y < 130 and 90 < y - floor < 225 and room > 260:
                        corners.append((x + dx, floor + dy, side))
    return corners


def gaps_drawn(rng):
    global turning
    turning = lambda its: 8 * (its.random() < 0.2)   # noqa: E731
    with_gaps()
    actions.PLAYED[:] = [CLIMBS, CLIMBS_LOW, *(f"{each}.bcskla" for each in "abcdefghijklmn")]
    for turn in range(24):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        count = actions.joints_of(model)
        model, mover = with_joint(rng, model, count, b"DC_RootMotion")
        halves = ("Top", "Bottom")
        moves = lambda half: trees.listed([trees.text("RootMotion") + b"b" + bytes([half != "Top"]), trees.text("Bone") + b"s" + trees.text("DC_RootMotion")])  # noqa: E731
        nodes = [trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]), *(trees.text(half) + trees.text(trees.ANIMATED[3]) + moves(half) for half in halves)]
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves]) + trees.text("n")
        texts = dict.fromkeys([*ACTIONS, *CROUCHING, *HANGING, *CLIMBING, *FREELY])
        actor = actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed([trees.text(half) + trees.listed([a_hanging_action(rng, text) for text in texts]) for half in halves])])
        rows, corners = [[(-3000, 0), (-3000, 100), (3000, 100), (3000, 0)]], []
        for x in range(-1800, 1801, 600):
            top, half, lean = 100 + rng.choice((30, 30, 63.5, 63.5, 63.5, 120)), rng.choice((60, 150)), rng.choice((0, 0, 0, 0, 2, 20))
            rows.append([(x - half - lean, 90), (x - half, top), (x + half, top), (x + half + lean, 90)])
            corners += [(x - half, 102, 1), (x + half, 102, -1)]
            if room := rng.choice((50, 50, 50, 60, 30, 300, 0)):    # the ball's 44, and hers
                rows.append([(x - half, top + room), (x - half, top + room + 300), (x + half, top + room + 300), (x + half, top + room)])
            if rng.random() < 0.2:                                  # it ends right behind
                rows.append([(x - half + 40, top), (x - half + 40, top + 90), (x + half - 40, top + 90), (x + half - 40, top)])
        animations = {each: actions.with_mover(rng, count) if each not in (CLIMBS, CLIMBS_LOW) else a_climb(rng, *((rng.choice((66, 70, 40)) if each == CLIMBS else rng.choice((32, 36, 20))), rng.choice((50, 60, 90)))) for each in actions.PLAYED}
        ball = movements.a_circle(b"Ball", 22, 22)
        both = one_of_her(a_file(polygons(rows)), model, tree, actor, animations, made_up_samus(ball).replace(b"Stand Collider\0\0\0GENERIC\0", b"Stand Collider\0\0\0AI\0"),
                          rng.choice((1, 1, 1.25)), in_use=True, greatest=42, hangs=True)
        both.do("I", 4)
        walked(both, (0, 102, 0), 130, at_gaps(rng, both, corners))
    if not all(found[each] for each in GAPS.values()):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def gaps_in_area1(rng):
    with_gaps()
    in_first_level(rng, aimed=True, hangs=True, gaps=True)
    if not all(found[each] for each in ("beside a wall", "and found", "turned round for it", "with the ball", "climbs of one", "climbs of two")):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def hangs_on_blocks(rng):
    """Edges and low edges of a level's blocks, of every kind, as the Screw Attack goes on and off: one that she breaks doesn't hold her (0x34CEB4, 0x5B3070)."""
    with_edges()
    blocks = movements.with_blocks()
    guest.CALLED[0x1ED38C] = run_there(0x1ED38C)                    # her actions have tags
    actions.PLAYED[:] = [CLIMBS, *(f"{each}.bcskla" for each in "abcdefghijklmn")]
    where = {0x36EE88: "edges of blocks asked for", 0x34CF1C: "blocks that she broke", 0x3BBB80: "times she took hold", 0x2C9088: "low edges of blocks asked for", 0x2C930C: "low edges with room asked for"}

    def one(_uc, address, _size, _data):
        found[where[address]] += 1
        if address == 0x36EE88 and movements.byte(guest.arg(0) + 0x150):
            found["of them with the Screw Attack"] += 1
    for at in where:
        guest.uc.hook_add(guest.UC_HOOK_CODE, one, begin=at, end=at)
    for turn in range(16):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        count = actions.joints_of(model)
        model, mover = with_joint(rng, model, count, b"DC_RootMotion")
        halves = ("Top", "Bottom")
        bones = [f"joint{i}" if i != mover else "DC_RootMotion" for i in range(count)]
        moves = lambda half: trees.listed([trees.text("RootMotion") + b"b\0", trees.text("Bone") + b"s" + trees.text(rng.choice(bones))])  # noqa: E731
        nodes = [trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]), *(trees.text(half) + trees.text(trees.ANIMATED[3]) + moves(half) for half in halves)]
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves]) + trees.text("n")
        texts = dict.fromkeys([*ACTIONS, *CROUCHING, *HANGING, *FREELY, "borderup"])
        actor = actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed([trees.text(half) + trees.listed([a_hanging_action(rng, text) for text in texts]) for half in halves])])
        low = turn % 2
        tall = 1 if low else 4
        kinds = (b"screw_attack", b"screw_attack", b"power_beam", b"undefined", b"bomb", b"missile", b"weight")
        cells, corners = [], []
        for i in range(5):
            kind = rng.choice(kinds)
            cells += [((600.0 * i, 100.0 * y), kind) for y in range(tall)]
            corners += [(600 * i, 100 * tall, 1), (600 * i + 100, 100 * tall, -1)]
        both = one_of_her(a_file(a_box(b"floor", b"GENERIC", 9000, 200, 0, -100)), model, tree, actor, {each: actions.with_mover(rng, count) if each != CLIMBS else a_small_climb(rng) for each in actions.PLAYED},
                          made_up_samus(movements.a_circle(b"Ball", 22, 22)).replace(b"Stand Collider\0\0\0GENERIC\0", b"Stand Collider\0\0\0AI\0"), 1.0, in_use=False, greatest=rng.choice((42, 90)), hangs=True)
        file = blocks.written([(len(cells), 1, [(kind, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind in cells])], [(b"bg_all", [0])])
        both.do("Q", len(file), more=file)
        both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
        both.do("}", 1)
        thrown = low_edges(rng, both, corners) if low else at_edges_of_blocks(rng, both, corners)

        def change(both, step):
            if rng.random() < 0.06:
                both.do("}", int(rng.random() < 0.5))
            if step % 23 == 22:
                both.do("R")
            thrown(both, step)
        walked(both, (300, 102, 0), 90, change)
    if not all(found[each] for each in (*where.values(), "of them with the Screw Attack")):
        raise SystemExit(f"not what was meant: {movements.summary()}")
    return movements.summary()


def at_edges_of_blocks(rng, both, corners):
    """She falls along one corner after another with the stick to it, and lets go again after a few steps."""
    since, side = 99, 1

    def change(both, _step):
        nonlocal since, side
        since += 1
        if since > 9 or not abs(real(both.original.entity + 0x80)) < 1e6:
            x, y, side = rng.choice(corners)
            both.do("p", more=floats(x - side * rng.uniform(15, 70), y - 63.5 + rng.uniform(-30, 45), 0))
            both.do("f", more=floats(0, side * math.pi / 2, 0))
            both.do("v", more=floats(side * rng.choice((0, 200)), rng.choice((0.002, 200, -200, -900)), 0))
            name = rng.choice((b"fall", b"fall", b"spinjumpinit")) + b"\0"
            both.do("P", rng.choice((2, 0)), len(name), name)
            both.do("S", more=stick(side))
            since = 0
    return change


def is_a():
    """0x1EB828, for what the gun, "FIRE" and the shots ask: nothing else here has its class."""
    of, its, now = guest.arg(0), guest.arg(1), movements.current
    return int((of, its) in ((now.fires, FIRE), (now.level_part, SCENARIO), (now.colliding, COLLIDING), (now.a_block, BLOCKS)) or (its in (SAMUS_NODE, ANIMATED_NODE) and of in actions.nodes()))


def charge_sounds():
    """0x593378: the gun's step looks at once at what became of its charge's sound."""
    sounds_noted.STANDS[0x593378]()
    if 0x2AC8D4 <= guest.uc.reg_read(guest.arm.UC_ARM_REG_LR) < 0x2AD270:
        guest.put(guest.arg(0), 0, 0)
    return guest.arg(0)


def with_her_gun():
    with_her_aim()
    guest.CALLED[0x1EB828] = is_a
    guest.uc.hook_del(guest.HOOKS.pop(0x2AB1A0))
    nothing = guest.allocate(0x2500)
    guest.uc.mem_write(nothing, bytes(0x2500))
    for each in (0x212C5C, 0x1BD000):                              # where a joint of her model is: in an action, and now
        guest.CALLED[each] = run_there(each)
    answers = {0x1A4D30: nothing, 0x1E9878: 0, **dict.fromkeys((0x5A9388, 0x2A94F0, 0x5471A0, 0x5476D4, 0x548ABC, 0x5B4B04, 0x51AE18, 0x1B7394, 0x547920, 0x29EB80, 0x2D8FC0, 0x5DECBC, 0x595DD0, 0x59613C, 0x117F34, 0x11B3CC), 0)}
    for each, answer in answers.items():
        guest.CALLED[each] = lambda its=answer: its
    guest.CALLED[0x593378] = charge_sounds
    others = guest.CALLED[0x1C895C]
    guest.CALLED[0x1C895C] = lambda: movements.with_float(movements.current.charges) or 0 if word(guest.arg(1)) == word(0x708710) else others()
    guest.CALLED[0x1147C0] = lambda: guest.uc.mem_write(guest.arg(0), bytes(0x2C)) or 0
    for each in (0x212C5C, 0x1BD000, 0x1147C0, *answers):
        if each not in guest.HOOKS:
            guest.HOOKS[each] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
    for each in (0x2AAA18, 0x2A1A94):                               # her gun and her aim are told before she becomes the ball
        guest.uc.hook_del(guest.HOOKS.pop(each))


def with_a_lock():
    global locking
    locking = True
    with_her_gun()
    guest.uc.hook_del(guest.HOOKS.pop(0x2A1370))
    actions.NAMES.update({0x707F9C: "Can Be Grabbed", 0x708304: "Flying"})


def locks_asked(*more):
    for each in ("locks begun as she aims freely", "locks ended", "locks ended into the free aim", "steps locked with L held", "shots while locked", "steps that turn to it", "steps locked on a frozen one", *more):
        if found[each] < (1 if each in more else 5):
            raise SystemExit(f"hardly any {each}: {movements.summary()}")
    return movements.summary()


def locks_drawn(rng):
    with_a_lock()
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    guest.uc.hook_add(guest.UC_HOOK_CODE, lambda *_: found.update(["led by what it does"]), begin=0x2A1070, end=0x2A1070)
    drawn(rng, jumps=True, aimed=True, freely=True, fires=True)
    drawn(rng, low=True, aimed=True, freely=True, fires=True)
    return locks_asked("led by what it does")                       # which her own actions never do in the first level


def locks_in_first_level(rng):
    with_a_lock()
    in_first_level(rng, jumps=True, aimed=True, freely=True, fires=True)
    return locks_asked()


AS_BALL = []                                                    # she shoots, and becomes the ball over and over


def one_after_the_other(*all_of_them):
    def change(both, step):
        for each in all_of_them:
            each(both, step)
    return change


def lowers_gun(*_):
    """0x2AAA18."""
    found["times her gun is lowered for the ball"] += 1
    found["of them with a charge"] += movements.byte(movements.current.real_gun + 0xC8)


def shoots_as_ball(rng):
    with_her_gun()
    guest.uc.hook_add(guest.UC_HOOK_CODE, lowers_gun, begin=0x2AAA18, end=0x2AAA18)
    guest.uc.hook_add(guest.UC_HOOK_CODE, lambda *_: found.update({"times the stick down anew was enough": not movements.byte(movements.current.moving + 0xBB8)}), begin=0x2C9A70, end=0x2C9A70)
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    AS_BALL.append(True)
    drawn(rng, low=True, aimed=True, fires=True)
    drawn(rng, low=True, aimed=True, fires=True)
    drawn(rng, low=True, aimed=True, freely=True, fires=True)
    if found["times the stick down anew was enough"] < 5:
        raise SystemExit(f"hardly ever by the stick down anew: {movements.summary()}")
    return movements.summary()


def shoots_drawn(rng):
    with_her_gun()
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    drawn(rng, jumps=True, aimed=True, fires=True)
    drawn(rng, low=True, aimed=True, fires=True)
    return drawn(rng, jumps=True, aimed=True, freely=True, fires=True)


def shoots_in_first_level(rng):
    with_her_gun()
    in_first_level(rng, jumps=True, aimed=True, fires=True)
    return in_first_level(rng, jumps=True, aimed=True, freely=True, fires=True)


if __name__ == "__main__":
    actions.classes_wanted()
    movements.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": in_first_level, "jumps": lambda rng: drawn(rng, True), "jumps_real": lambda rng: in_first_level(rng, True),
           "walls": walls_drawn, "walls_real": lambda rng: in_first_level(rng, False, True),
           "crouches": lambda rng: drawn(rng, low=True), "crouches_real": lambda rng: in_first_level(rng, low=True),
           "water": in_water, "aims": aims_drawn, "aims_real": aims_in_first_level,
           "frees": frees_drawn, "frees_real": frees_in_first_level,
           "hangs": hangs_drawn, "hangs_real": hangs_in_first_level, "hangs_on_blocks": hangs_on_blocks, "gaps": gaps_drawn, "gaps_real": gaps_in_area1, "low_edges": low_edges_drawn, "low_edges_real": low_edges_in_first_level,
           "locks": locks_drawn, "locks_real": locks_in_first_level,
           "shoots_as_ball": shoots_as_ball, "shoots": shoots_drawn, "shoots_real": shoots_in_first_level}[sys.argv[1]](random.Random(sys.argv[1])))
