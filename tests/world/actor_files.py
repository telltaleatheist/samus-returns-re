#!/usr/bin/env python3
"""The actor files, as ours finds and reads them (src/game/world/actor_classes.h) and as the original does (0x18451C), from a made-up
cartridge: every number, every part with what it is told and its settings, and how many use the file.

What a part or an action loads is left out: of an animation the name and who is asked for it are compared. Of a part whose class
isn't ported, the bytes that ours keeps are compared with those the original goes through there.

Without an argument: drawn files, and damaged ones, which only ours is given. With "real": every actor file of the player's dump. Run by
the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "file"), str(ROOT / "tools")]
import device_requests as files  # noqa: E402
from device_requests import call, out, put, text_at, uc, word  # noqa: E402
import reflection  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

ACTORS, CLASSES, SCRATCH = 0x76F260, 0x76F230, files.SCRATCH + 0x400
SYSTEM = [reflection.INIT_TABLE + 4 * 961]   # the initializer that asks the 3DS's system
NAVIGATION_FIELDS = [("f", at) for at in range(0x30, 0x44, 4)]
PORTED = ["CCharClassComponent", "CCharClassModelUpdaterComponent", "CCharClassAnimationComponent", "CCharClassFXComponent", "CCharClassCollisionComponent",
          "CCharClassMenuAnimationChangeComponent", "CCharClassMovementComponent", "CCharClassAimComponent", "CCharClassItemLifeComponent",
          "CCharClassEnemyLifeComponent", "CCharClassAIComponent", "CCharClassBehaviorTreeAIComponent", "CCharClassGulluggAIComponent",
          "CCharClassWeaponMovement", "CCharClassProjectileMovement", "CCharClassEnemyMovement", "CCharClassAINavigationComponent",
          "CCharClassAttackComponent", "CCharClassHornoadAIComponent", "CCharClassAbilityComponent", "CCharClassDoorShieldLifeComponent", "CCharClassFrozenComponent",
          "CCharClassDropComponent", "CCharClassShipRechargeComponent", "CCharClassSaveStationUsableComponent", "CCharClassUsableComponent",
          "CCharClassAlphaAIComponent", "CCharClassElevatorUsableComponent", "CCharClassGrabComponent", "CCharClassMetroidDNAUsableComponent", "CCharClassMoheekAIComponent", "CCharClassAlphaElectricMineMovement",
          "CCharClassGravittAIComponent", "CCharClassDummyMovement", "CCharClassBombFanComponent", "CCharClassChuteLeechAIComponent", "CCharClassHornoadSpit", "CCharClassDrivelAIComponent",
          "CCharClassDrivelStrongerAIComponent", "CCharClassDrivelStrongAcidBombMovement", "CCharClassGunzooAIComponent",
          "CCharClassMetroidAIComponent", "CCharClassTsumuriAIComponent", "CCharClassTsumuriAttackComponent", "CCharClassSceneModelAnimationComponent", "CCharClassPersistenceComponent",
          "CCharClassGammaAIComponent", "CCharClassGammaMovement",
          "CCharClassMotoAIComponent", "CCharClassRockIcicleAIComponent", "CCharClassWallfireFlameAIComponent", "CCharClassWallfireFlameBlackAIComponent",
          "CCharClassBlockingPlantAIComponent",
          "CCharClassAlphaGiantElectricMineMovement", "CCharClassArachnusBallAIComponent", "CCharClassArachnusAIComponent", "CCharClassArachnusFireSplash",
          "CCharClassFleechSwarmAIComponent", "CCharClassFleechSwarmMovement", "CCharClassGrapplePointComponent", "CCharClassGrappleBeamComponent",
          "CCharClassBillboardComponent", "CCharClassSwarmControllerComponent", "CCharClassFlockingSwarmControllerComponent",
          "CCharClassSwarmAttackComponent", "CCharClassGlowflyAIComponent", "CCharClassGlowflyMovementComponent", "CCharClassGammaValveComponent",
          "CCharClassHornoadStrongerAIComponent", "CCharClassGravittAdamantAIComponent",
          "CCharClassAutrackAIComponent", "CCharClassAutrackBlackAIComponent", "CCharClassRamulkenAIComponent",
          "CCharClassBeeSwarmControllerComponent", "CCharClassHalzynAIComponent", "CCharClassWallfireAIComponent", "CCharClassWallfireBlackAIComponent",
          "CCharClassWallfireFireBall", "CCharClassBlobThrowerAIComponent", "CCharClassManicMinerBotHiddenMovement",
          "CCharClassGawronAIComponent", "CCharClassMotoStrongerAIComponent", "CCharClassContinuousDroolComponent", "CCharClassAutoadAIComponent",
          "CCharClassZetaAIComponent", "CCharClassZetaMovement", "CCharClassZetaFireBallMovement", "CCharClassOmegaAIComponent",
          "CCharClassAutoadBlackAIComponent", "CCharClassManicMinerBotAIComponent", "CCharClassManicMinerWallControllerComponent",
          "CCharClassManicMinerBotLaserComponent", "CCharClassManicMinerBotRockMovement", "CCharClassQueenAIComponent", "CCharClassQueenPlasmaBalls",
          "CCharClassBabyHatchlingAIComponent", "CCharClassRidleyAIComponent", "CCharClassRidleyFireBallMovement", "CCharClassRidleyFireSweepBallMovement"]
ZETA_BALLS = ["CCharClassZetaFireBallMovement", *PORTED[-2:]]   # and those that derive from it
BALL_FIELDS = [*(("f", at) for at in range(0x128, 0x138, 4)), ("t", 0x1E0)]
AUTOAD_FIELDS = [*(("f", at) for at in range(0x128, 0x13C, 4)), ("t", 0x13C), ("t", 0x150), ("t", 0x164)]
BEE_FIELDS = [*(("f", at) for at in (*range(0xD4, 0xF8, 4), 0xFC, 0x100, *range(0x104, 0x11C, 4), 0xF8, 0x120, 0x124)), ("s", 0x11C), ("s", 0x128)]
AUTRACK_FIELDS = [("s", 0x124), *(("f", at) for at in range(0x26C, 0x28C, 4)), ("t", 0x28C)]
GUNZOO_FIELDS = [("s", 0x124), ("f", 0x128), *(("f", at) for at in range(0x248, 0x264, 4))]
WALLFIRE_FIELDS = [("s", 0x124), *(("f", at) for at in range(0x128, 0x13C, 4))]
AI_FIELDS = [("f", 0x60), ("f", 0x64), ("b", 0x69), ("b", 0x8C), ("s", 0x90), ("s", 0x94), ("f", 0x9C), ("f", 0xA0), ("b", 0xA4), ("f", 0xA8), ("b", 0xAC), ("b", 0xAD), ("b", 0xAE), ("f", 0xB0),
             ("f", 0xB4), ("f", 0xB8), ("s", 0xBC), ("s", 0xC8), ("b", 0xCC), ("s", 0xD4), ("s", 0xDC), ("v", 0xE0), ("v", 0xEC), ("s", 0xF8), ("v", 0xFC), ("v", 0x108)]
MOVE_FIELDS = [("f", 0x30), ("f", 0x34), ("b", 0x38), ("f", 0x3C), ("f", 0x40), ("s", 0x44), ("s", 0x48), ("s", 0x4C), ("s", 0x50), ("s", 0x54), ("s", 0x58), ("s", 0x5C), ("s", 0x60), ("s", 0x64),
               ("s", 0x68), ("s", 0x6C), ("s", 0x70), ("s", 0x74), ("f", 0x78), ("f", 0x7C), ("f", 0x80), ("b", 0x84), ("f", 0x88), ("s", 0x8C), ("s", 0x90), ("s", 0x94),
               ("s", 0x9C), ("b", 0xA4), ("f", 0xA8), ("f", 0xAC), ("f", 0xB0), ("f", 0xB4), ("f", 0xB8), ("f", 0xBC), ("s", 0xC0), ("s", 0xC4), ("f", 0xC8), ("f", 0xCC),
               ("f", 0xD0), ("f", 0xD4), ("b", 0xD8), ("b", 0xD9), ("b", 0xDA), ("b", 0xDB), ("b", 0xDC), ("b", 0xDD), ("f", 0xE0), ("b", 0xE4), ("b", 0xE5), ("f", 0xE8)]
FROZEN_FIELDS = [("b", 0x30), ("b", 0x31), ("b", 0x32), ("s", 0x34), ("s", 0x38), ("f", 0x3C), ("b", 0x58), ("f", 0x5C), ("f", 0x60), ("s", 0x64)] + [("f", at) for at in range(0x68, 0xB8, 4)]
DROP_FIELDS = [("f", at) for at in (*range(0x30, 0x88, 4), *range(0x90, 0xA0, 4))] + [("b", at) for at in range(0x88, 0x90)] + [("s", 0xA0), ("v", 0xA4), ("v", 0xB0), ("t", 0xBC), ("b", 0xD0), ("b", 0xD1)]
GAMMA_FIELDS = [("b", 0x1C0), *(("f", at) for at in range(0x1C4, 0x23C, 4)), *(("f", at) for at in range(0x26C, 0x27C, 4)), ("f", 0x2B8), ("f", 0x2BC), ("v", 0x2C8), ("s", 0x2D4),
                ("s", 0x2D8), ("s", 0x2DC), *(("f", at) for at in range(0x2E0, 0x2F4, 4)), ("s", 0x2F4), ("f", 0x2F8), ("s", 0x2FC), ("s", 0x300), ("s", 0x304), ("s", 0x308), ("f", 0x30C),
                ("f", 0x310)]
CAMERAS_FIELDS = [("b", 0), ("b", 1), ("b", 2), ("f", 4)] + [(letter, camera + at) for camera in (0x8, 0x1C) for letter, at in (("f", 0), ("b", 4), ("f", 8), ("f", 0xC), ("s", 0x10))]
GAMMA_FIELDS += [(letter, cameras + at) for cameras in (0x124, 0x288) for letter, at in CAMERAS_FIELDS]
ZETA_FIELDS = [*(("s", at) for at in range(0x194, 0x1A8, 4)), ("b", 0x1A8), *((letter, 0x124 + at) for letter, at in CAMERAS_FIELDS)]
OMEGA_FIELDS = [*(("f", at) for at in range(0x194, 0x1A0, 4)), ("s", 0x1A0), ("s", 0x1A4), ("s", 0x1A8), ("b", 0x1AC), *((letter, 0x124 + at) for letter, at in CAMERAS_FIELDS)]
DIGGERNAUT_FIELDS = [("s", 0x74C), *(("f", at) for at in range(0x750, 0x7B0, 4)), *(("s", at) for at in range(0x7B4, 0x7CC, 4)), *((letter, 0x124 + at) for letter, at in CAMERAS_FIELDS)]
QUEEN_FIELDS = [*(("f", at) for at in range(0x10B0, 0x10F4, 4) if at not in (0x10BC, 0x10E4, 0x10E8)), ("s", 0x10E4), ("s", 0x10E8), *((letter, 0x124 + at) for letter, at in CAMERAS_FIELDS)]
RIDLEY_FIELDS = [*(("f", at) for at in range(0x194, 0x208, 4)), ("s", 0x208), ("s", 0x20C), ("f", 0x210), ("f", 0x214), *((letter, 0x124 + at) for letter, at in CAMERAS_FIELDS)]
BABY_FIELDS = [("f", 0x124), ("f", 0x128)]
ARACHNUS_BALL_FIELDS = [("s", 0x218), ("s", 0x21C), ("f", 0x220), ("f", 0x224), ("s", 0x33C), ("f", 0x340), ("s", 0x344), ("s", 0x348), ("s", 0x34C), ("s", 0x350),
                        ("s", 0x2AC), ("f", 0x2B0), ("b", 0x2B4), ("b", 0x2B5)]   # the first four of his ram, the last of his jump
ARACHNUS_FIELDS = [("s", 0x3B4), ("f", 0x3B8), ("f", 0x3BC), ("f", 0x3C0), ("s", 0x3C4), ("s", 0x3C8)]
ARACHNUS_FIELDS += [("f", 0x218), ("s", 0x240), ("v", 0x244), ("f", 0x2D4), ("f", 0x2FC), ("s", 0x300), ("v", 0x304), ("f", 0x318), ("f", 0x3AC)]   # what his attacks have from here: the rest of them is left out too
BILLBOARD_FIELDS = [("s" if at in (0x44, 0x74, 0x78, 0x80, 0x8C, 0x90, 0x94, 0x9C, 0xA8) else "b" if at == 0x88 else "f", at) for at in range(0x30, 0xB8, 4)]
FIGHTERS = [0x6DB100, 0x6DB1EC, 0x6DF494, 0x6DD998, 0x6DA244, 0x6DB2A8, 0x6DFA5C, 0x6DB314, 0x6DC3FC]   # the tables of an Alpha's, a Gamma Metroid's, a Zeta's, an Omega's, the Diggernaut's, the Queen's, both Arachnus's and Ridley's AI settings, which are changed after reading: its tree and attacks are left out (0x438520)
PLAIN = ["CInputComponent", "CGammaElectricPulse"]
BY_ANCESTOR = ["CTsumuriAcidDroolCollision", "CBossLifeComponent"]
animations, places, records, components, without_fields, initializers = {}, {}, {}, [], [], []
fields, seen = {}, set()   # of each settings class by its name: what a file can set, its parents' too, if a file can have it; and the classes that a run had


# --- the original's side -----------------------------------------------------------------------------------------------------

def classes_wanted():
    """The classes of the components and of their parts."""
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.calls = collections.defaultdict(list)
    reader.read_classes()
    reader.read_fields()
    by_name = {c["name"]: c for c in reader.classes}

    def derives(c, name):
        while c and c["name"] != name:
            c = by_name.get(c["parent"])
        return c is not None
    for c in reader.classes:
        component = derives(c, "CComponent")
        records[c["record"]] = c["name"]
        if component or not (derives(c, "CCharClassComponent") or c["name"] in ("CTypedObject", "CCharClass")):
            without_fields.append(c["record"])
        if component and by_name.get("CCharClass" + c["name"][1:], {"create": 0})["create"]:
            components.append(c["name"])
    own = collections.defaultdict(list)
    for field in reader.fields:
        if field["kind"] != reflection.READ_ONLY:
            own[field["class"]].append((field["name"].removeprefix("m_"), field["type"]))
    for c in reader.classes:
        if c["create"]:                              # the others are only parents, as an AI's
            fields[c["name"]] = [field for each in (c, *reader.ancestors(c)) for field in own[each["name"]]]
    initializers.extend((at + reader.image.word(at)) & 0xFFFFFFFF for at in range(reflection.INIT_TABLE, reflection.INIT_TABLE_END, 4)
                        if at not in SYSTEM)


def register():
    """By the game's own initializers. Of a class that is no part only the name and what it derives from matter: its fields are left out."""
    for initializer in initializers:
        call(initializer)
    for record in without_fields:
        put(record + 0xC, 0x35DF88)   # does nothing
    put(CLASSES, call(0x1A5820, files.allocate(0x58)))
    call(0x11E3E0, word(CLASSES))


def stream():
    return uc.reg_read(files.arm.UC_ARM_REG_R11)


def animation():
    """Asked for, by an action: which, for which of its names, and whether another actor's file brings it."""
    of, name = uc.reg_read(files.R[0]), word(files.arg(3))
    animations.setdefault((of, name), f"{text_at(word(name))}={text_at(files.arg(4))},{files.arg(5)}")


uc.hook_add(UC_HOOK_CODE, lambda *_: animation(), begin=0x209DBC, end=0x209DBC)
files.CALLED[0x107824] = lambda: files.arg(0)   # the C++ library, made ready


def before_settings(*_):
    places[uc.reg_read(files.arm.UC_ARM_REG_R7)] = word(stream() + 0xC)


def after_settings(*_):
    part, at = uc.reg_read(files.arm.UC_ARM_REG_R7), stream()
    start = places[part]
    places[part] = bytes(uc.mem_read(word(at + 0x14) + start, word(at + 0xC) - start)).hex()
    if word(part) not in FIGHTERS:
        uc.reg_write(files.PC, 0x1E2228)       # what the class does after reading: loading


def go_on(at):
    return lambda *_: uc.reg_write(files.PC, at)


for address, action in ((0x1E2214, before_settings), (0x1E2218, after_settings), 
                        (0x4492DC, go_on(0x449474)), (0x393B08, go_on(0x3953AC))):   # a model's animation, an effect
    uc.hook_add(UC_HOOK_CODE, action, begin=address, end=address)
# A lock; the scripts' memory; what animations are made into, or asked of.
for address in (0x107824, 0x18BAAC, 0x15C2D4, 0x189320, 0x14D830, 0x13662C, 0x20F20C, 0x216B6C, 0x212B64, 0x19B1B4, 0x438520):
    files.CALLED.setdefault(address, lambda: 0)
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=address, end=address)


def name_at(at):
    return text_at(word(word(at)))


def byte(at):
    return uc.mem_read(at, 1)[0]


def names_at(at):
    return "".join(f" {name_at(word(at) + 4 * i)}" for i in range(word(at + 4)))


def names_in(at, count):
    return "".join(f" {name_at(at + 4 * i)}" for i in range(count))


def bytes_at(stream):
    return bytes(uc.mem_read(word(stream + 0x14), word(stream + 0x18))).hex() if word(stream + 0x18) else ""


def signed(value):
    return struct.unpack("<i", struct.pack("<I", value))[0]


def hexed(at, count):
    return "".join(f" {word(at + 4 * i):08x}" for i in range(count))


def show_part(part):
    kind = records[files.slot(part, 8)]
    seen.add(kind)
    says = f"part {name_at(part + 8)} {name_at(part + 0xC)} {word(part + 0x10):08x} {signed(word(part + 0x14))} "
    if kind not in PORTED:
        kind = None
        says += places[part]
    else:
        says += kind
    if kind == PORTED[1]:
        says += hexed(part + 0x30, 6)
    elif kind == PORTED[2]:
        says += names_at(part + 0x30)
    elif kind == PORTED[3]:
        rows = [word(part + 0x30) + 0xC * i for i in range(word(part + 0x34))]
        says += "".join(f" {name_at(row)},{signed(word(row + 4))},{signed(word(row + 8))}" for row in rows)
    elif kind == PORTED[4]:
        says += f" {text_at(word(part + 0x30))} {byte(part + 0x44)} {byte(part + 0x45)}{hexed(part + 0x48, 3)}"
    elif kind in (PORTED[6], "CCharClassManicMinerBotHiddenMovement"):
        says += hexed(part + 0x30, 2)
    elif kind in (PORTED[33], "CCharClassFleechSwarmMovement"):
        says += hexed(part + 0x30, 2) + f" {byte(part + 0x38)}" + (hexed(part + 0x3C, 2) if kind != PORTED[33] else "")
    elif kind == PORTED[34]:
        says += hexed(part + 0x30, 1)
    elif kind == PORTED[7]:
        says += hexed(part + 0x30, 13)
    elif kind == PORTED[8]:
        says += hexed(part + 0x30, 12)
    elif kind == PORTED[9]:
        says += f"{hexed(part + 0x30, 12)} {byte(part + 0x60)}{hexed(part + 0x64, 3)} {byte(part + 0x70)} {byte(part + 0x71)}"
    elif kind in (*PORTED[13:15], PORTED[31], PORTED[36], "CCharClassAlphaGiantElectricMineMovement", "CCharClassArachnusFireSplash", "CCharClassWallfireFireBall", *ZETA_BALLS,
                  "CCharClassDrivelStrongAcidBombMovement", "CCharClassManicMinerBotRockMovement"):
        says += f" {text_at(word(part + 0x34))} {text_at(word(part + 0x48))}{hexed(part + 0x5C, 4)}"
        if kind != PORTED[13]:
            says += f" {name_at(part + 0x6C)} {byte(part + 0x70)}"
        if kind in (PORTED[31], "CCharClassAlphaGiantElectricMineMovement"):
            says += hexed(part + 0x74, 1)
        if kind == "CCharClassDrivelStrongAcidBombMovement":
            says += f" {name_at(part + 0x74)} {name_at(part + 0x78)}"
        if kind in ZETA_BALLS:
            says += f" {word(part + 0x74)}"
        if kind == ZETA_BALLS[2]:
            says += f" {name_at(part + 0x78)}"
        if kind == "CCharClassManicMinerBotRockMovement":
            says += f" {name_at(part + 0x74)}{hexed(part + 0x78, 1)}"
        if kind == "CCharClassArachnusFireSplash":
            says += f"{hexed(part + 0x74, 1)} {byte(part + 0x78)}{hexed(part + 0x7C, 3)}"
    elif kind in (PORTED[17], "CCharClassTsumuriAttackComponent", "CCharClassSwarmAttackComponent"):
        says += f" {text_at(word(part + 0x30))} {text_at(word(part + 0x44))}{hexed(part + 0x58, 1)} {' '.join(str(byte(part + at)) for at in (0x5C, 0x5D, 0x64, 0x65))} {word(part + 0x60)}"
        says += "".join(" " + text_at(word(part + at)) for at in (0x68, 0x7C, 0x90, 0xA4))
        if kind == "CCharClassSwarmAttackComponent":
            says += hexed(part + 0xB8, 1)
        elif kind != PORTED[17]:
            says += f"{hexed(part + 0xB8, 2)} {name_at(part + 0xC0)}"
    elif kind == "CCharClassGrappleBeamComponent":
        says += f" {text_at(word(part + 0x34))} {text_at(word(part + 0x48))}{hexed(part + 0x5C, 4)}{hexed(part + 0x6C, 1)}"
    elif kind == "CCharClassGrapplePointComponent":
        says += f" {word(part + 0x30)} {byte(part + 0x34)} {name_at(part + 0x38)}"
    elif kind == "CCharClassPersistenceComponent":
        says += names_in(part + 0x30, 4)
    elif kind == PORTED[19]:
        says += f" {byte(part + 0x30)} {name_at(part + 0x34)} {name_at(part + 0x38)}"
    elif kind == PORTED[20]:
        says += f"{hexed(part + 0x30, 12)} {byte(part + 0x60)}{hexed(part + 0x64, 1)}"
    elif kind in (*PORTED[23:26], PORTED[27], PORTED[29]):
        says += "".join(f" '{text_at(word(part + at)) if word(part + at) else ''}'" for at in (0x30, 0x44, 0x58) + ((0xA0, 0xB4) if kind == PORTED[23] else ())) + names_in(part + 0x6C, 11) + hexed(part + 0x98, 2)
        if kind == PORTED[24]:
            says += " " + name_at(part + 0xA0)
        if kind == PORTED[27]:
            says += names_in(part + 0xA0, 4)
        if kind == PORTED[29]:
            says += names_in(part + 0xA0, 9)
    elif kind == PORTED[28]:
        says += " " + name_at(part + 0x48)
        one = word(part + 0x38)
        for _ in range(word(part + 0x34)):               # the creatures that it can hold
            says += f" {byte(one)} {name_at(one + 4)} {name_at(one + 8)}{hexed(one + 0x10, 1)} {' '.join(str(byte(one + at)) for at in range(0x14, 0x19))}"
            says += "".join(hexed(one + at, 8) + f" {word(one + at + 0x20) >> 2 & 1} {word(one + at + 0x24) >> 2 & 1}" for at in (0x1C, 0x44))
            one = word(one + 0x6C)
    elif kind == "CCharClassSceneModelAnimationComponent":
        says += " " + name_at(part + 0x30) + "".join(f" {name_at(row)},{name_at(row + 4)}" for row in range(word(part + 0x34), word(part + 0x34) + 0xC * word(part + 0x38), 0xC))
    elif kind in ("CCharClassSwarmControllerComponent", "CCharClassFlockingSwarmControllerComponent", "CCharClassBeeSwarmControllerComponent"):
        says += hexed(part + 0x30, 8) + "".join(f" {word(part + at)}" + names_in(part + at + 4, word(part + at)) for at in (0x50, 0x7C, 0xA8))
        if kind == "CCharClassFlockingSwarmControllerComponent":
            says += hexed(part + 0xD4, 8) + f" {byte(part + 0xF4)}"
        if kind == "CCharClassBeeSwarmControllerComponent":
            says += "".join(" " + name_at(part + at) if letter == "s" else hexed(part + at, 1) for letter, at in BEE_FIELDS)
    elif kind == "CCharClassContinuousDroolComponent":
        says += f" {name_at(part + 0x30)} {name_at(part + 0x34)}" + hexed(part + 0x38, 1)
    elif kind in ("CCharClassGammaValveComponent", "CCharClassManicMinerWallControllerComponent"):
        pass                                             # nothing of its own
    elif kind in ("CCharClassManicMinerBotLaserComponent", "CCharClassQueenPlasmaBalls"):
        says += " " + text_at(word(part + 0x30))
    elif kind in PORTED[10:]:
        for letter, at in MOVE_FIELDS if kind in (PORTED[15], "CCharClassZetaMovement") else BILLBOARD_FIELDS if kind == "CCharClassBillboardComponent" else MOVE_FIELDS + [("s", at) for at in range(0xEC, 0x108, 4)] if kind == "CCharClassGammaMovement" else MOVE_FIELDS + [("s", 0xEC)] if kind == "CCharClassGlowflyMovementComponent" else NAVIGATION_FIELDS if kind == PORTED[16] else FROZEN_FIELDS if kind == PORTED[21] else DROP_FIELDS if kind == PORTED[22] else AI_FIELDS + ([("s", 0x120)] if kind != PORTED[10] else []) + ([("f", 0x124), ("f", 0x128), ("f", 0x12C)] if kind in (PORTED[18], "CCharClassHornoadStrongerAIComponent") else [("f", 0x124)] if kind in (PORTED[32], "CCharClassGravittAdamantAIComponent", "CCharClassMotoAIComponent", "CCharClassMotoStrongerAIComponent", "CCharClassBlockingPlantAIComponent") else [("f", at) for at in range(0x124, 0x144, 4)] if kind == "CCharClassRamulkenAIComponent" else [("s", 0x124), ("f", 0x128), ("f", 0x12C), ("v", 0x130), ("v", 0x13C)] if kind == "CCharClassBlobThrowerAIComponent" else [("f", at) for at in range(0x124, 0x134, 4)] if kind in ("CCharClassHalzynAIComponent", "CCharClassDrivelStrongerAIComponent") else [("f", at) for at in range(0x260, 0x284, 4)] if kind == "CCharClassGawronAIComponent" else AUTOAD_FIELDS if kind.startswith("CCharClassAutoad") else AUTRACK_FIELDS if kind.startswith("CCharClassAutrack") else GUNZOO_FIELDS if kind == "CCharClassGunzooAIComponent" else WALLFIRE_FIELDS if kind.startswith("CCharClassWallfireFlame") else BALL_FIELDS if kind.startswith("CCharClassWallfire") else [("f", at) for at in range(0x124, 0x13C, 4)] if kind == "CCharClassTsumuriAIComponent" else [*(("f", at) for at in range(0x124, 0x140, 4)), ("t", 0x140)] if kind == "CCharClassGlowflyAIComponent" else GAMMA_FIELDS if kind == "CCharClassGammaAIComponent" else ZETA_FIELDS if kind == "CCharClassZetaAIComponent" else OMEGA_FIELDS if kind == "CCharClassOmegaAIComponent" else DIGGERNAUT_FIELDS if kind == "CCharClassManicMinerBotAIComponent" else QUEEN_FIELDS if kind == "CCharClassQueenAIComponent" else RIDLEY_FIELDS if kind == "CCharClassRidleyAIComponent" else BABY_FIELDS if kind == "CCharClassBabyHatchlingAIComponent" else ARACHNUS_BALL_FIELDS if kind == "CCharClassArachnusBallAIComponent" else ARACHNUS_FIELDS if kind == "CCharClassArachnusAIComponent" else []):
            says += {"s": lambda: " " + name_at(part + at), "b": lambda: f" {byte(part + at)}", "f": lambda: hexed(part + at, 1), "v": lambda: hexed(part + at, 3), "t": lambda: " " + text_at(word(part + at))}[letter]()
    out.append(says)
    for i in range(word(part + 0x1C)):
        one = word(part + 0x18) + 0x44 * i
        values = word(one + 4)
        entries = [word(values) + 0xC * n for n in range(word(values + 4))]
        out.append(f"call {name_at(one)} {byte(one + 8)} {byte(one + 9)}" + "".join(f" {word(e):08x}{chr(byte(e + 8))}{word(e + 4)}" for e in entries) +
                   f" {bytes_at(values + 0x30)} {name_at(one + 0x10)} {name_at(one + 0x14)} {word(one + 0xC)} {int(word(one + 0x3C) == one)} {byte(one + 0x40)} "
                   f"{bytes_at(one + 0x18)}")


def values_at(values):
    return "".join(f" {word(e):08x}{chr(byte(e + 8))}{word(e + 4)}" for e in range(word(values), word(values) + 0xC * word(values + 4), 0xC)) + f" {bytes_at(values + 0x30)}"


def table_at(table):
    """Each key and where its value is, in the order they were added."""
    node = word(table + 0x2C)
    while node:
        yield name_at(node), node + 4
        node = word(node + 8)


def items(at, size):
    return range(word(at), word(at) + size * word(at + 4), size)


def half(at):
    return struct.unpack("<h", uc.mem_read(at, 2))[0]


def show_calls(at):
    for one in items(at, 0x20):
        out.append(f"does {name_at(one)} {byte(one + 0x1C)}" + "".join(f" {signed(word(s))}-{signed(word(s + 4))}{values_at(word(s + 8))}" for s in items(one + 4, 0xC)))


def show_action(name, one, inside):
    numbers = f"{int(word(one) == inside)} {byte(one + 4)} {signed(word(one + 8))} {word(one + 0xC)}{hexed(one + 0x10, 3)} {word(one + 0x1C):08x}"
    node, shown = word(one + 0x70), ""
    while node:
        shown += " " + animations[one, word(node)]
        node = word(node + 8)
    out.append(f"action {name} {name_at(one + 0x20)} {name_at(one + 0x24)} {name_at(one + 0x28)} {numbers}{shown}")
    show_calls(one + 0x2C)
    frames = [word(at) for at in items(one + 0x98, 4)]
    for frame, events in enumerate(frames):
        for event in map(word, items(events, 4) if events else ()):
            out.append(f"event {frame} of {len(frames)} {word(event + 0xC)} {half(event + 4)} {byte(event + 0x10)}{values_at(word(event + 8))}")
    for which, at in enumerate((0xB0, 0xC8, 0xE0)):
        for note in items(one + at, 0xC):
            out.append(f"note {which} {half(note + 4)}{values_at(word(note + 8))}")


def show_group(name, group):
    out.append(f"group {name} {name_at(group + 0x30)}")
    show_calls(group + 0x34)
    for key, at in table_at(group):
        one = word(at)
        out.append(f"set {key} {name_at(one + 0x54)} {int(word(one + 0x58) == group)}")
        node = word(one + 0x2C)
        while node:   # with the action in it
            show_action(name_at(node), node + 4, one)
            node = word(node + 0xFC)


def show(name, one):
    out.append(f"actor {name} {name_at(one + 0x38)} {text_at(word(one + 0x3C))} {word(one + 0x50)} {byte(one + 0xE4)}{hexed(one + 0xE8, 9)} "
               f"{signed(word(one + 0x10C))} {signed(word(one + 0x110))} {byte(one + 0x114)} {byte(one + 0x115)} {byte(one + 0x116)} {word(one + 0x118)} "
               f"{byte(one + 0x11C)} needs{names_at(one + 0x84)} and{names_at(one + 0x9C)}")
    link = word(one + 0x10)
    while link:
        show_part(word(link))
        link = word(link + 4)
    for key, at in table_at(one + 0x54):
        show_group(key, word(at))
    link, sounds = word(one + 0x28), "sounds"
    while link:
        sounds, link = f"{sounds} {name_at(link)}", word(link + 4)
    out.append(sounds)


def actors():
    """Every actor file that is read, by name, the last added first."""
    table, found = word(ACTORS), {}
    node = word(table + 0x40) if table else 0
    while node:
        found.setdefault(name_at(node), word(node + 4))
        node = word(node + 0xC)
    return found


def use(name, path=""):
    if not word(ACTORS):
        put(ACTORS, call(0x184768, files.allocate(0x70)))
    files.name_of(name, SCRATCH)
    uc.mem_write(SCRATCH + 0x100, path.encode() + b"\0")
    call(0x1912A8, SCRATCH + 0x20, SCRATCH + 0x100)
    call(0x18451C, word(ACTORS), SCRATCH, SCRATCH + 0x20)
    found = actors()
    out.append(f"used {int(name in found)}")
    for known in files.names or [name]:
        if known in found:
            show(known, found[known])


files.COMMANDS["use"] = use


# --- drawn files -----------------------------------------------------------------------------------------------------------------

class Draw:
    def __init__(self, rng):
        self.rng = rng

    def text(self, longest=12):
        return bytes(self.rng.choice(b"abcXYZ_09./") for _ in range(self.rng.choice((1, 3, longest)))) + b"\0"

    def number(self, letter):
        rng = self.rng
        return {"f": lambda: struct.pack("<f", rng.choice((0.0, -0.0, -1.0, 1.0, 30.0, rng.uniform(-99, 99)))), "i": lambda: struct.pack("<i", rng.randrange(-99, 99)),
                "u": lambda: rng.randbytes(4), "b": lambda: bytes([rng.getrandbits(1)]), "s": self.text,
                "v": lambda: struct.pack("<3f", *(rng.uniform(-9, 9) for _ in range(3))), "c": lambda: self.counted(lambda: rng.randbytes(1), 6)}[letter]()

    def counted(self, make, most=3):
        count = self.rng.randrange(most + 1)
        return struct.pack("<i", count) + b"".join(make() for _ in range(count))

    def rows(self, layout):
        return b"".join(map(self.number, layout))

    def values(self):
        def one():
            letter = self.rng.choice("fsibcuv")
            return struct.pack("<I", self.rng.choice((1, 2, 3, self.rng.getrandbits(32)))) + letter.encode() + self.number(letter)
        return self.counted(one, 5)

    def settings(self):
        words = {"float": "f", "int": "i", "bool": "b", "vec3": "v", "string": "s", "vec4": ""}

        def one():
            word = self.rng.choice(("vec3", *words))
            name = self.rng.choice((b"vInitPosWorldOffset\0", b"vInitAngWorldOffset\0", b"v3SpawnPointCollisionSizeInc\0", self.text()))
            return name + word.encode() + b"\0" + self.rows(words[word])
        return self.counted(one, 4)

    def after_settings(self, component):
        if "Animation" in component and component not in ("CSceneModelAnimationComponent", "CMenuAnimationChangeComponent"):
            return self.counted(self.text)
        if component == "CFXComponent":
            return self.counted(lambda: self.text() + self.number("i") + struct.pack("<i", self.rng.randrange(9)))
        if "Collision" in component:
            return self.rows("sbb")
        if "SwarmController" in component:
            return b"".join(self.counted(self.text) for _ in range(3))
        if component == "CBillboardComponent":
            return self.text() + self.counted(lambda: self.rows("siiibiif")) + self.text() + self.counted(lambda: self.rows("sb") + self.counted(lambda: self.rows("iii")))
        if component == "CGrabComponent":
            return self.counted(lambda: self.rng.choice(("Default", "Grabber", "Grabbed", "other")).encode() + b"\0" + self.rows("ssfbbbb" + 2 * "ffffffffbb"))
        if component == "CSceneModelAnimationComponent":
            return self.counted(lambda: self.text() + self.counted(lambda: self.rows("ss")))
        return b""

    def set_all(self, kind):
        """Each field once, no two numbers the same, so that none can stand for another."""
        words = {"f": "float", "i": "int", "b": "bool", "v": "vec3", "s": "string"}
        all_ = [name.encode() + b"\0" + words[letter].encode() + b"\0" + (self.text(12) if letter == "s" else struct.pack("<i", self.rng.randrange(1 << 20)) if letter == "i" else self.number(letter) if letter == "b" else
                struct.pack(f"<{3 if letter == 'v' else 1}f", *(self.rng.uniform(-99, 99) for _ in range(3 if letter == "v" else 1)))) for name, letter in fields[kind]]
        return struct.pack("<i", len(all_)) + b"".join(all_)

    def part(self, kind=None):
        component = kind and ("C" + kind.removeprefix("CCharClass") if kind != PORTED[0] else PLAIN[0]) or self.rng.choice((self.rng.choice(components), self.rng.choice(PLAIN + BY_ANCESTOR), "CModelUpdaterComponent", "CAnimationComponent", "CFXComponent", "CGrabComponent",
                                     "CCollisionComponent"))
        calls = self.counted(lambda: self.rows("sbb") + self.values())
        return self.text() + component.encode() + b"\0" + self.rows("if") + calls + (self.set_all(kind) if kind else self.settings()) + self.after_settings(component)

    def actor(self, needs, kinds=()):
        def names(of):
            return struct.pack("<i", len(of)) + b"".join(n.encode() + b"\0" for n in of)
        return b"MSAD\1\0\x2c\0" + self.rows("ss" + "bfffffffffbiibbb") + self.rng.choice((b"\0", b"Enemies\0", b"enemies\0")) + self.number("b") + names(needs) + \
            names([self.text(5)[:-1].decode() for _ in range(self.rng.randrange(3))]) + (struct.pack("<i", len(kinds)) + b"".join(map(self.part, kinds)) if kinds else self.counted(self.part, 5)) + self.groups() + \
            self.rng.choice((b"", self.counted(lambda: self.rows("sb"), 4)))

    def does(self, frames):
        count, start = self.rng.choice((0, 1, 1, 2)), self.rng.randrange(9)
        spans = [struct.pack("<2i", start, start + self.rng.choice((frames, 5))) + self.values() for _ in range(count)]
        return struct.pack("<I", count) + self.text() + b"".join(spans)

    def action(self):
        rng, frames = self.rng, self.rng.choice((0, 7, 30, 500))
        does, animations, events, *notes = (rng.randrange(4) for _ in range(6))
        head = struct.pack("<H6B", frames, does, animations, events, *notes)
        name = rng.choice((b"walk\0", b"run\0", self.text()))
        numbers = struct.pack("<Ii2f", rng.getrandbits(8), rng.randrange(-5, 5000), rng.random(), -1.0)
        body = b"".join(self.does(frames) for _ in range(does))
        body += b"".join(struct.pack("<2i", rng.choice((0, rng.randrange(frames + 12))), rng.randrange(-9, 70000)) + self.number("b") + self.values() for _ in range(events))
        body += b"".join(struct.pack("<i", rng.randrange(-9, 70000)) + self.values() for _ in range(sum(notes)))
        body += b"".join(rng.choice((b"Default\0", b"up\0", self.text())) + self.text() for _ in range(animations))
        return head + name + self.text() + rng.choice((b"\0", b"relax\0")) + numbers + body

    def groups(self):
        """One name twice adds to the group, but then only without calls and with no more actions for a set that is
        there: the original frees the first calls' arguments, and has room for the first actions alone."""
        twice, names = self.rng.random() < 0.3, self.rng.sample((b"FullBody\0", b"Top\0", b"Bottom\0"), 3)
        groups = [b"one\0" + bytes(4) + self.sets(names[:1]), b"one\0" + bytes(4) + self.sets(names[1:], names[:1])] if twice else [
            name + self.counted(lambda: self.does(0)) + self.sets(names[:self.rng.randrange(4)]) for name in (b"one\0", b"two\0")[:self.rng.randrange(3)]]
        return struct.pack("<I", len(groups)) + b"".join(groups)

    def sets(self, names, empty=()):
        return struct.pack("<I", len(names) + len(empty)) + b"".join(name + self.counted(self.action, self.rng.choice((3, 9))) for name in names) + b"".join(
            name + bytes(4) for name in empty)


FOLDERS = ["weapons", "characters", "props", "logic", "items", "spawnpoints", "events", "swarms"]


def path_of(folder, name):
    return f"actors/{folder}/{name}/charclasses/{name}.bmsad"


def a_run(rng, draw):
    every = [f"thing{i}" for i in range(14)]
    paths = {}
    for i, name in enumerate(every):
        for folder in rng.sample(FOLDERS, rng.choice((0, 1, 1, 1, 2))):
            needs = rng.sample(every[i + 1:], min(rng.choice((0, 0, 1, 2)), len(every) - i - 1))
            paths[path_of(folder, name)] = draw.actor(needs)
    paths["elsewhere/one.bmsad"] = draw.actor([])
    yield from (("file", name, data.hex()) for name, data in paths.items())
    yield from (("name", name) for name in (*every, "one"))
    yield ("boot",)
    yield "use", "one", "elsewhere/one.bmsad"
    yield from (("use", name) for name in rng.choices(every, k=18))


def every_class(draw):
    """Each that we have at least once, by itself, with all that a file can set."""
    kinds = [kind for kind in PORTED if kind in fields]
    yield from (("file", f"actors/{kind}.bmsad", draw.actor([], [kind]).hex()) for kind in kinds)
    yield ("boot",)
    yield from (("use", kind, f"actors/{kind}.bmsad") for kind in kinds)


def of_the_dump():
    """Each under a name of its own, so that those it needs aren't found."""
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            seen.update({name: pack[start:end] for name, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSAD"})
    every = list(seen.values())
    for first in range(0, len(every), 50):   # the original has room for 256, the test's memory for fewer
        yield [("file", f"actors/{i}.bmsad", data.hex()) for i, data in enumerate(every[first:first + 50])] + [("boot",)] + [
            ("use", f"actor{i}", f"actors/{i}.bmsad") for i in range(len(every[first:first + 50]))]


def damaged(rng, data):
    data = bytearray(data)
    if rng.random() < 0.5:
        return bytes(data[:rng.randrange(len(data))])
    for _ in range(rng.randrange(1, 4)):
        struct.pack_into("<I", data, rng.randrange(8, len(data) - 4), rng.choice((0xFFFFFFFF, 0x7FFFFFFF, len(data), rng.getrandbits(32))))
    return bytes(data)


def main():
    real, rng = sys.argv[1:] == ["real"], random.Random("actor_files")
    draw = Draw(rng)
    classes_wanted()
    lines, wanted_lines, spoiled = [], [], 0 if real else 300
    for run in of_the_dump() if real else [every_class(Draw(random.Random("every class"))), *(a_run(rng, draw) for _ in range(6))]:
        files.new()
        animations.clear()
        for command in run:
            out.clear()
            if command[0] == "file":
                files.cartridge["rom:/" + command[1]] = "whole", bytes.fromhex(command[2])
            elif command[0] == "boot":
                files.boot()
                put(0x76F360, files.allocate(0x400))   # the scene, asked for the store of animations
                uc.mem_write(word(0x76F360), bytes(0x400))
                register()
            else:
                {"name": files.names.append, "use": use}[command[0]](*command[1:])
            lines.append(" ".join(command))
            wanted_lines += out
        lines.append("new")
    lines += [f"damaged - {damaged(rng, draw.actor([])).hex()}" for _ in range(spoiled)]
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(lines) + "\n", capture_output=True, text=True,
                            errors="replace")   # a damaged file's names are in the log
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    said = answer.stdout.splitlines()
    ours, refused = said[:len(said) - spoiled], said[len(said) - spoiled:].count("read 0")
    for i, (theirs, line) in enumerate(zip(wanted_lines, ours)):
        if theirs != line:
            at = next((n for n, (a, b) in enumerate(zip(theirs, line)) if a != b), min(len(theirs), len(line)))
            raise SystemExit(f"line {i}, {' '.join(theirs.split(' ')[:6])}, from character {max(at - 40, 0)}:\n  the original: {theirs[max(at - 40, 0):][:200]}\n  ours:         {line[max(at - 40, 0):][:200]}")
    if len(ours) != len(wanted_lines):
        raise SystemExit(f"ours says {len(ours)} lines, not {len(wanted_lines)}")
    if not real and not spoiled // 2 < refused < spoiled:
        raise SystemExit(f"{refused} of {spoiled} damaged files refused")
    if missing := [kind for kind in PORTED if not real and kind in fields and kind not in seen]:
        raise SystemExit(f"never drawn: {missing}")
    parts = [line.split(" ") for line in ours if line.startswith("part ")]
    unported = sum(part[5] not in PORTED for part in parts)
    print(f"{sum(line.startswith('actor ') for line in ours)} actors shown with {len(parts)} parts and {sum(line.startswith('action ') for line in ours)} actions as the original has them; of {unported} parts the settings are kept as "
          f"the file has them" + ("" if real else f"; {refused} of {spoiled} damaged files refused"))


if __name__ == "__main__":
    main()
