#!/usr/bin/env python3
"""The AI part of a creature and its states, ours (src/game/world/ai_component.h, ai_states.h) against the original's: how it is made (0x25C504), started (0x2557C4 with
0x5BA960, 0x5C967C), told of its play (0x255B68), taken into use anew (0x256560), put away (0x256BD8) and turned off (0x255894), its step (0x25B630 with 0x259580,
0x2592F8, 0x255EFC), its death (0x25B5A8), the states' (0x2CFC80 with 0x2CF7B0, and the five classes'), and five functions that scripts call (0x255A14, 0x2571C4, 0x259D98,
0x257A54 with 0x257AFC, 0x256898: paths of the level, which are looked up by 0x59D734), with the choice of one (0x5A22F8 with 0x5A1AFC, 0x5A8C24). With them its behavior
tree (src/game/behavior/): the file, drawn, is read (0x28A274 with 0x289588, 0x289404), copied (0x5A5000 with 0x275974), its values given to the AI (0x5C9614), and its nodes
run (0x27B414 with 0x29D3AC and the nodes' own functions). And its navigation part (src/game/world/ai_navigation.h), made (0x3A2070), told of its play (0x3A1618), taken
into use anew (0x3A1B80), given orders (0x1E2360, by the tree's idle node, the idle state, one that is turned off, and one that is turned round: 0x1D7200) and its step
(0x3A1C68 with 0x6A9A1C and the standing mode's 0x3FC430, 0x3FC194, 0x3FC2E0, and the one's that follows a path: 0x4075F4, 0x40720C, 0x406CA8, 0x406D08, 0x405F74, 0x405D28 with 0x406184,
0x406858, 0x4059B8, 0x5C4300, 0x5C4768, 0x5C4170, 0x5C49F4, 0x522A50, 0x407458). The original builds the tables of the nodes' classes itself (0x13CACC). What is around it, its times and which
state follows which are drawn. All that ours keeps is compared after each call, bit by bit: with the tree's, its values, which nodes are on, and what each node keeps.

To a path it goes by a way through polygons that are drawn (0x2DC8B4, 0x6BF6F0, which `ways` compares on their own), read
by 0x16EE2C, some of them closed.

Stood in for: that a way hears when a polygon closes (0x6B7FA8), where a joint is (0x1BD000), the movement, which says what it is asked for (its vtable +0xC8), the action's tags (0x1ED38C), the start of an action (0x1E1FF8), where it stands (0x1D9E7C), whether that is on the screen (0x1BE718), who plays (0x1A5654), the
time (0x2498D0 reads it), whether it is a boss (0x1EB828: no), the class of a number in a file (0x275908),
an action's tag with what it says (0x5B33F8), whether an action plays (0x19E888), what a spawn point has the settings and the script do (0x25C400), the parts of an effect at a joint (0x26A488,
0x2657FC, 0x2648FC, 0x266208, 0x1E0858, 0x267330, 0x2673EC): which it is, where, and how it ends are compared; and the list of those that wait to attack (0x15D4F0, 0x15CF18, 0x180B24).
What stores a place in a value (0x28AAAC with 0x29CBA0) finds the other creature by a stand-in (0x1C5E0C). `patrol` has the node that goes to and fro on the ground.
Of two nodes only the settings are compared here, and what they do without an attack is stood in for: CCanAttackCondition (0x283610) and CAttackAction (0x27AA68, 0x27A83C, 0x27A8E8). attack_choice runs them.
That the movement tells the behavior tree of its steps (0x2BA5B8, 0x2B90FC) is stood in for too.
CFollowPathAction's own functions are the original's (0x27F570, 0x27ED9C, 0x27F08C, 0x27F3E8, 0x27F2A4, with 0x5A51AC, 0x5A51CC, 0x5A5178, 0x5A0424, 0x5A057C), and so are those of the one that takes a path for when it doesn't fight (0x5A54CC, 0x5A54C4).
Not in it, as ours lacks them: its attacks (0x256930, 0x5BABF4 has none), the navigation's modes 3 and 4, effects, a script part, which the entity here doesn't
have; a node that waits for the end of its action (`frozen` has it); that scripts give it a vector (0x2571C4), a preset below 0 or more paths than there is room for. The part of its model that marks a placeholder: `arachnus_in_play`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
import nav_ways  # noqa: E402
from sub_areas import uc, word  # noqa: E402
import seen_near  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
STREAM, STREAM_SIZE = 0x14, 0x18              # in a stream: its bytes, and how many
SEARCHER = 0x76F238                           # where the original keeps what searches for a way
SECTION_NUMBER = 0x718D20                     # where the original keeps the number of the section that the values are in
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
theirs = None
signed = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]                  # noqa: E731
said, found, now = [], collections.Counter(), {}


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def place():
    for i, value in enumerate(now["hers"] if guest.arg(0) == theirs.hers else now["place"]):
        uc.reg_write(S0 + i, value)
    return 0


def asked():
    said.append("asks " + " ".join(f"{each:x}" for at, count in ((1, 3), (2, 3), (3, 1)) for each in guest.words(guest.arg(at), count)))
    return 0


def plays():
    stack = word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if uc.reg_read(S0) != bits(-1.0) or stack:
        raise SystemExit("an action is started in another way")
    said.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {signed_of(guest.arg(3))}")
    return int("Refused" not in now["tags"])


def joint():
    uc.mem_write(guest.arg(2), struct.pack("<3I", *now["joint"]))
    return 1


def tag_says():
    """What the action has with that tag: values by name, of which "Action" is one here, or none."""
    if guest.said(guest.arg(1)).replace(" ", "_") not in now["tags"]:
        return 0
    values, rows = room(0x58), []
    if "Names_Other" in now["tags"]:
        rows.append((b"Action", b"other"))
    if "Names_Joint" in now["tags"]:
        rows.append((b"SpeedSampleNode", b"one" if "Names_Other" in now["tags"] else b"another"))
    guest.put(values, row := room(12 * len(rows)), len(rows))
    guest.put(values + 0x44, text := room(8 * len(rows)))
    for i, (key, its) in enumerate(rows):
        uc.mem_write(text + 8 * i, its)
        guest.put(row + 12 * i, guest.hash_of(key), 8 * i, ord("s"))
    return values


def made():
    guest.put(its := room(8), guest.arg(2))
    now["path"] = guest.said(guest.arg(2))
    return its


def put_there():
    whose, joint_at = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 2)
    assert guest.arg(2) == 0 and guest.arg(3) == 6 and guest.text_at(whose) == b""
    now["there"] = f"{guest.text_at(joint_at).decode()} " + " ".join(f"{uc.reg_read(S0 + i):x}" for i in range(6))
    return 0


def kept_as():
    now["effects"][guest.said(guest.arg(2))] = guest.arg(1)
    said.append(f"shows {guest.said(guest.arg(2))} {now['path']} {now['there']}")
    return 0


def switched():
    if not guest.arg(2):
        said.append("off at once")
    return 0


def born():
    assert guest.arg(2) != guest.arg(3)                 # no more, and it ends after the last
    return 0


def let_fly():
    name = next(name for name, its in now["effects"].items() if its == guest.arg(1))
    del now["effects"][name]
    said.append(f"lets go {name}")
    return 0


ASKED = 0x2B951C                              # a function of a creature's movement; here in the place of the one that it is asked through
signed_of = lambda value: value - (value >> 31 << 32)                            # noqa: E731
for each in (0x1D1240, 0x1D1318, 0x1B3180, 0x1C5428):    # texts out of a stream, names that go, sections: the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x19E928: lambda: room(guest.arg(0)), 0x1BEDB4: lambda: room(guest.arg(0)), 0x30490C: lambda: 0,
                0x1ED38C: lambda: int(guest.said(guest.arg(1)).replace(" ", "_") in now["tags"]), 0x1E1FF8: plays, 0x1D9E7C: place,
                0x1BE718: lambda: int(not (now["model"] and now["out"]) and (bool(guest.arg(1)) or now["screen"])), 0x1A5654: lambda: now["player"],
                0x15D4F0: lambda: 0, 0x15CF18: lambda: 0, 0x180B24: lambda: 0, 0x256930: lambda: 0, 0x26A488: lambda: next((its for name, its in now["effects"].items() if name == guest.said(guest.arg(1))), 0), 0x2657FC: made, 0x2648FC: put_there, 0x266208: kept_as, 0x1E0858: switched, 0x267330: born, 0x2673EC: let_fly, 0x1EB828: lambda: 0,
                0x275908: lambda: BY_HASH.get(guest.arg(1), 0), 0x5B33F8: tag_says, 0x19E888: lambda: int("Plays" in now["tags"]), 0x25C400: lambda: 0,
                0x283610: lambda: 0, 0x27AA68: lambda: 0, 0x27A83C: lambda: 6, 0x27A8E8: lambda: 7,
                0x1BD000: joint, 0x6B7FA8: lambda: 0, 0x2BA5B8: lambda: 0, 0x2B90FC: lambda: 0,  0x173384: lambda: 0, 0x1C5E0C: lambda: theirs.hers if guest.said(guest.arg(1)) == "some" else 0, 0x163DE0: lambda: 0, ASKED: asked, 0x1337E8: lambda: 0}.items():
    guest.CALLED[at] = its
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

NAMES = {0x708220: "Electrified", 0x70851C: "Ignore AI", 0x707FA4: "Can Blend to Relax", 0x707ECC: "bImpacted", 0x707EB4: "bDamaged", 0x707ED0: "bEntityImpacted", 0x70828C: "fAccumulatedDamage", 0x7085B4: "Ignore Rotation",
         0x708508: "ID", 0x708A64: "Params", 0x707D40: "Action", 0x7129A8: "Allow Crazy End", 0x708520: "Ignore AI Navigation", 0x708F08: "Tweak Motion Speed", 0x708294: "Factor", 0x744354: "SpeedSampleNode", 0x70855C: "Ignore Follow Path", 0x714DB8: "Ignore Follow Path Action Speed Interpolation", 0x7680FC: "Ignore Follow Path Speed Interpolation"}
FUNCTIONS = {"AddPresetLogicPath": 0x257A54, "AddIdleLogicPath": 0x256898, "AddLandmark": 0x255A14, "AddBlackboardParam": 0x2571C4, "SetNavPathPolyGenerationType": 0x259D98}
CLASSES = {0x779C90: b"CAIInitialState", 0x79A700: b"CAIIdleState", 0x78D830: b"CAIBehaviorTreeState"}   # their records begin with their names
# Of each class: its record, its parent, what makes one and what declares its fields. The nodes, and the settings, whose fields a node may name.
TABLES = {"CTypedObject": (0x7994B0, None, 0, 0), "CCharClassComponent": (0x79C224, "CTypedObject", 0, 0x35DF8C), "CCharClassAIComponent": (0x783484, "CCharClassComponent", 0, 0x3922FC),
          "CCharClassBehaviorTreeAIComponent": (0x783638, "CCharClassAIComponent", 0, 0x438584),
          "CBehavior": (0x77EB88, "CTypedObject", 0, 0x29D39C), "CComposite": (0x77EC14, "CBehavior", 0, 0x279274), "CDecorator": (0x780B10, "CBehavior", 0, 0x27967C),
          "CBaseCondition": (0x77EB08, "CBehavior", 0, 0x27B93C), "CBaseAction": (0x77EA88, "CBehavior", 0, 0x279B24), "CGotoAction": (0x77D4FC, "CBaseAction", 0, 0x279B58),
          "CSetEndAnimAction": (0x77C98C, "CBaseAction", 0, 0x28107C), "CParallel": (0x780E10, "CComposite", 0x29D748, 0x29DFFC), "CSelector": (0x780E90, "CComposite", 0x29E1AC, 0x29E314),
          "CSequence": (0x780F10, "CComposite", 0x29E348, 0x29E4A0), "CRepeat": (0x780C10, "CDecorator", 0x29CA04, 0x29CB20), "CRepeatIfFailed": (0x780C90, "CDecorator", 0x27CE9C, 0x27CFA4),
          "CRepeatIfSuccess": (0x780D10, "CDecorator", 0x27E6FC, 0x27E820), "CStorePosInBlcAction": (0x77CE6C, "CBaseAction", 0x28AA50, 0x28ABE4),
          "CIsDead": (0x77FB40, "CBaseCondition", 0x29C984, 0x29C9C4),
          "CIsElectrified": (0x77FBCC, "CBaseCondition", 0x27BC24, 0x27BC64), "CIsAIIgnored": (0x77FA28, "CBaseCondition", 0x27A2B0, 0x27A2F0),
          "CHasTrackAtCondition": (0x77ED14, "CBaseCondition", 0x28A7A0, 0x28A7F4), "CCanAttackCondition": (0x77EDA0, "CBaseCondition", 0x28347C, 0x2834E4),
          "CIdleAction": (0x77DADC, "CBaseAction", 0x279B5C, 0x279D8C), "CWaitAction": (0x77E97C, "CBaseAction", 0x27A034, 0x27A0F4),
          "CSetCrazyEndAnimAction": (0x77C874, "CSetEndAnimAction", 0x28D358, 0x28D3E0), "CAttackAction": (0x77CA98, "CBaseAction", 0x27A7D0, 0x27A95C),
          "CFollowPathAction": (0x77D3E4, "CGotoAction", 0x27ED5C, 0x27F0A0), "CFollowIdlePathAction": (0x77D2CC, "CFollowPathAction", 0x28ACC4, 0x28AD04)}
MORE = {}                                     # what other tests add of their nodes: what each keeps beyond its base
REPEATS, FOLLOWS = ("CRepeat", "CRepeatIfFailed", "CRepeatIfSuccess"), ("CFollowPathAction", "CFollowIdlePathAction")
BY_HASH = {guest.hash_of(each.encode()): its[0] for each, its in TABLES.items()}
NAME_AT = {its[0]: each for each, its in TABLES.items()}
FILES = 0x76F2BC                              # the owner of the trees' files, made at its first use
TIMES = (0x1A4, 0x1A8, 0x1AC, 0x1B4, 0x1B8, 0x1D4, 0x2C4, 0x2C8, 0x2CC, 0x2D0, 0x2D4, 0x8C4, 0x8CC, 0x220)
FLAGS = (0x48, 0x49, 0x8C0, 0x8C8, 0x21E)


class Original:
    def new(self, tree, sleeps, navigates, by_speed, speed, data=b""):
        guest.begin()
        for each, text in NAMES.items():
            guest.new_name(each, text.encode())
        for at, text in ((0x25606C, b"FX Crazy"), (0x256070, b"crazy"), (0x256074, b"system/fx/generic/stun.bcptl")):
            guest.new_name(word(at), text)
        guest.new_name(0x75CA44, b"lightning")
        guest.new_name(0x75CA48, b"system/fx/hits/lightningarmorhit.bcptl")
        guest.new_name(0x7049F8, b"")
        for each, text in CLASSES.items():
            uc.mem_write(at := room(len(text) + 1), text)
            guest.put(each, at)
        for each in (0x2559F8, 0x2559FC, 0x25BA58):       # one object each, made when it is first asked for: nobody is in them
            guest.put(word(each), 0)
        guest.put(SECTION_NUMBER, guest.hash_of(b"Params"))
        guest.put(FILES, 0)
        now.update(effects={}, tags=set(), place=(0, 0, 0), hers=(0, 0, 0), joint=(0, 0, 0), player=0, model=0, out=0, screen=0)
        self.settings, self.ai, self.entity, self.hers = room(0x1A8), room(0x924), room(0x1C8), room(0x1C8)
        guest.call(0x4385F4 if tree else 0x393670, self.settings)
        guest.put(self.settings, 0x6DF5B0 if tree else 0x6D5C08)
        for i in range(6):                               # where its effects are at their joints
            guest.put(self.settings + 0xE0 + 4 * i, bits(1 + i)), guest.put(self.settings + 0xFC + 4 * i, bits(7 + i))
        uc.mem_write(self.settings + 0x69, bytes([sleeps]))
        guest.call(0x25C504, self.ai)
        guest.put(self.ai + 0x28, self.settings)
        guest.put(self.ai + 0x814, self.settings)
        guest.put(self.ai + 8, self.entity)
        guest.put(self.entity + 0x38, 1)
        guest.put(self.entity + 0x194, room(8))          # its effects, which the stand-ins never read
        self.life, self.her_life, self.animation, self.model, held = room(0xC0), room(0xC0), room(0x100), room(0x100), room(0x200)
        guest.put(self.entity + 0x12C, self.life)
        guest.put(self.hers + 0x12C, self.her_life)
        guest.put(self.entity + 0x16C, self.ai)
        guest.new_name(self.animation + 0x34, b"relax")
        guest.put(self.animation + 0x30, room(4))         # its tree, which the stand-ins never read
        guest.put(self.model + 0x30, held)
        self.held, self.tree = held, tree
        self.movement, table, its = room(0x3E4), room(0x140), room(0x40)
        guest.put(self.movement, table)
        guest.put(table + 0xC8, ASKED)
        guest.put(self.movement + 8, self.entity)
        guest.put(self.movement + 0x144, its)
        guest.put(its + 0x30, speed)
        guest.put(self.entity + 0x148, self.movement)
        self.navigation = room(0x2438) if navigates else 0
        guest.put(self.entity + 0x19C, self.navigation)
        if navigates:
            guest.call(0x3A2070, self.navigation)
            guest.put(self.navigation + 8, self.entity)
            guest.put(self.navigation + 0x28, its := room(0x4C))
            guest.put(its + 0x30, 0, *map(bits, (150, 1, 25, 120, 3, 0.5)))
        guest.put(guest_table := room(0x200), *guest.words(word(self.ai), 0x80))
        guest.put(guest_table + 0x84, 0x5B6B68 if by_speed else 0x5A0ACC)
        guest.put(self.ai, guest_table)
        if not data:
            return
        for each, (record, parent, creates, declares) in TABLES.items():
            uc.mem_write(at := room(len(each) + 1), each.encode())
            guest.put(record, at, TABLES[parent][0] if parent else 0, creates, declares, 0, 0, 0, 0)
        for record, *_ in TABLES.values():
            guest.call(0x13CACC, record)
        guest.load(data)
        guest.new_name(self.settings + 0x120, b"a.bmtre")
        guest.put(FILES, owner := room(0x40))
        guest.call(0x28A3E8, owner)
        guest.call(0x28A274, owner, self.settings + 0x120)

    def nodes(self, tree):
        """The nodes of its tree in the file's order: each one's place, and its class."""
        def below(at):
            kind = NAME_AT[next(record for record in BY_HASH.values() if VTABLES[NAME_AT[record]] == word(at))]
            yield at, kind
            if kind in ("CParallel", "CSelector", "CSequence"):
                first, count = guest.words(at + 0x18, 2)
                for i in range(count):
                    yield from below(word(first + 4 * i))
            elif kind in REPEATS or kind == "CSuppressDecorator":
                yield from below(word(at + 0x18))
        return list(below(word(tree + 0x4C)))

    def behavior(self, tree):
        nodes = self.nodes(tree)
        number = {0: "end", **{at: str(i) for i, (at, _) in enumerate(nodes)}}
        tasks, at = [], word(tree + 0x14)
        while at:
            tasks.append(f"{byte(at + 4)}:{number[word(at + 8)]}")
            at = word(at + 0xC)
        yield " ".join(["tasks", *tasks])
        text = lambda at: "'" + guest.text_at(word(at)).decode() + "'"          # noqa: E731
        for i, (at, kind) in enumerate(nodes):
            b = lambda *all: [str(byte(at + each)) for each in all]             # noqa: E731
            its = [] if TABLES[kind][1] != "CBaseCondition" else b(0x18, 0x19, 0x1A)
            if kind == "CParallel":
                its = [*b(0x32), *(str(signed(at + each)) for each in (0x74, 0x78, 0x7C))]
                active = word(at + 0x3C)
                while active:
                    its.append(number[word(active)])
                    active = word(active + 4)
            elif kind in ("CSelector", "CSequence"):
                its = [str(signed(at + 0x30)), *b(0x34)]
            elif kind in MORE:
                its += MORE[kind](at, b, text)
            elif kind in REPEATS:
                its = b(0x1C, 0x1D, 0x1E)
            elif kind == "CHasTrackAtCondition":
                its.append(text(word(at + 0x1C)))
            elif kind == "CCanAttackCondition":
                its += [text(at + 0x1C), *b(0x30, 0x31, 0x32)]
            elif kind == "CIdleAction":
                its = b(0x18)
            elif kind == "CWaitAction":
                its = [f"{word(at + 0x18):x}", text(word(at + 0x1C)), f"{word(at + 0x20):x}", f"{word(at + 0x24):x}", *b(0x28, 0x29)]
            elif kind == "CSetCrazyEndAnimAction":
                its = b(0x18, 0x19, 0x1A, 0x1B, 0x1C)
            elif kind == "CAttackAction":
                its = [text(at + 0x18), text(word(at + 0x2C)), *b(0x30)]
            elif kind == "CStorePosInBlcAction":
                its = [text(word(at + 0x18)), text(word(at + 0x1C))]
            elif kind == "CWasImpacted":
                its += [f"{word(at + 0x1C):x}", *b(0x20)]
            elif kind == "CTurnWhenImpacted":
                its = [f"{word(at + 0x18):x}"]
            elif kind == "CCheckDamageAndTurnAction":
                its = [f"{word(at + 0x18):x}", text(word(at + 0x1C)), f"{word(at + 0x20):x}", text(word(at + 0x24))]
            elif kind == "CPatrolBlcPosAction":
                its = [*b(0x18), *(f"{each:x}" for each in (*guest.words(at + 0x1C, 3), *guest.words(at + 0x2C, 3), word(at + 0x3C), word(at + 0x44))), *(text(word(at + each)) for each in (0x28, 0x38, 0x40, 0x48)), *b(0x4C, 0x4D)]
            elif kind in FOLLOWS:
                its = [f"{word(at + 0x18):x}", f"{word(at + 0x1C):x}", *b(0x20), str(signed(at + 0x24)), *b(0x34, 0x35), self.paths[word(at + 0x28)], *(f"{each:x}" for each in guest.words(at + 0x2C, 2)), *b(0x36)]
            yield " ".join(["node", str(i), kind, *its])

    def machine(self):
        """The states in their order, and the machine that has them."""
        its, states = word(self.ai + 0x1BC), []
        at = word(its + 0x34) if its else 0
        while at:
            states.append(word(at + 0x14))
            at = word(at + 0x18)
        return its, states

    def do(self, what, *given):
        said.clear()
        if what == "new":
            self.new(*given)
        elif what == "there":
            on, enabled, waits, animated, now["model"], now["out"], now["screen"], life, hers, who, steps, *where = given[:17]
            now["place"], now["hers"], now["tags"] = where[:3], where[3:6], set(given[17:]) if animated else set()
            now["animated"] = animated
            for i in range(3):
                guest.put(self.entity + 0x70 + 0x10 * i, where[i])
                guest.put(self.hers + 0x70 + 0x10 * i, where[3 + i])
            now["player"] = (0, self.hers, self.entity)[who]
            uc.mem_write(self.entity + 0x1C4, bytes([on]))
            uc.mem_write(self.ai + 0x18, bytes([enabled]))
            uc.mem_write(self.entity + 0x120, bytes([waits]))
            uc.mem_write(self.life + 0x51, bytes([life]))
            uc.mem_write(self.her_life + 0x51, bytes([hers]))
            uc.mem_write(self.held + 0xEC, bytes([now["out"]]))
            guest.put(self.entity + 0x15C, self.animation if animated else 0)
            guest.put(self.entity + 0x160, self.model if now["model"] else 0)
            guest.put(self.entity + 0x1BC, steps)
        elif what == "level":
            guest.put(self.settings + 0x30, given[0])
            guest.call(0x101000 | 1, given[1])
            guest.put(guest.GAME + 0x318, scenario := room(0x44) if given[2] else 0)
            self.paths, self.by_name, below = {0: "none"}, {}, 0
            its = list(given[4:])[::-1]
            for _ in range(given[3]):
                text, lines = its.pop(), its.pop()
                name, path = guest.name(text.encode()), room(0x30)
                self.paths[path], self.by_name[text] = text, path
                guest.put(path, 0x6CBC00)
                guest.put(path + 0x18, first := room(0x38 * lines), lines)
                for i in range(lines):
                    count = its.pop()
                    guest.put(first + 0x38 * i, 0x6CD4C8, places := room(0x10 * count), count)
                    uc.mem_write(first + 0x38 * i + 0x1C, b"\1")
                    for j in range(count):
                        guest.put(places + 0x10 * j, 0x6CDE9C, its.pop(), its.pop(), its.pop())
                row, below = room(0x24), below if _ else 0
                guest.put(row, at := room(len(text) + 1))
                uc.mem_write(at, text.encode())
                guest.put(row + 0x14, path)
                guest.put(row + 0x20, below)
                below = row
            if scenario:
                guest.put(scenario + 0x2C, bucket := room(4), 1, 1)     # one row for every name
                guest.put(bucket, below)
        elif what == "ways":
            data, through, has_one, *sides, count = given[:8]
            nav_ways.read(data)
            guest.put(SEARCHER, 0)
            uc.mem_write(self.settings + 0xC4, bytes([through]))
            self.body = room(0x100)
            guest.put(self.body + 0x78, *sides)
            guest.put(self.movement + 0x1BC, self.body if has_one else 0)
            guest.put(self.entity + 0x158, self.movement)
            for each in given[8:]:
                uc.mem_write(nav_ways.polygons()[each] + 0x38, b"\0")
            guest.put(SEARCHER, its := room(0x1304))
            guest.call(0x181D80, its)
            guest.put(its, nav_ways.MESH, nav_ways.MESH)
        elif what == "choose":
            guest.put(self.ai + 0x1C0, given[0])
            guest.call(0x5A22F8, self.ai)
            said.append(f"chose {self.paths[uc.reg_read(guest.R[0])]}")
        elif what == "poke":
            for at, value in zip(TIMES, given):
                guest.put(self.ai + at, value)
            for at, value in zip(FLAGS, given[len(TIMES):]):
                uc.mem_write(self.ai + at, bytes([value]))
        elif what == "link":
            _, states = self.machine()
            when, to = given
            if not word(states[to] + 4):
                guest.put(states[to] + 4, handle := room(12))
                guest.put(handle, 0, 1000, states[to])
            guest.put(states[1] + (0x2C, 0x30, 0x34, 0x38)[when], word(states[to] + 4))
        elif what in ("step", "electrify"):
            uc.reg_write(S0, given[0])
            guest.call(0x25B630 if what == "step" else 0x2592F8, self.ai)
        elif what in ("goes", "turned"):
            if what == "goes":
                uc.reg_write(S0, given[0])
                guest.call(0x3A1C68, self.navigation)
            else:
                uc.mem_write(at := room(12), struct.pack("<3I", 0, given[0], 0))
                guest.call(0x1D7200, self.entity, at)
        elif what == "order":                                   # its kind, whether it is all, and what it says: a look, how much, a place, each or not
            kind, every, looks, much, where, *its = given
            guest.put(at := room(0x3C), 0x6E4794, *its[:3], looks, its[3], much, 0, 0, 0, kind, *its[4:7], where)
            guest.call(0x1E2360, self.navigation, at, every)
        elif what == "follow":
            every, name, has_path, typed, kind, much, share, near, reached, far, ahead, quick, change, looks, how, high, full, most, factor, toward, x, y, z, passes, through, farther, offset, looks_there, to_path = given
            guest.put(at := room(0x88), 0x6E47C4, 0, 0, 0, 0, share, much, 0, 0, 0, 2, self.by_name.get(name, 0) if has_path else 0, has_path, kind, typed, reached, near, ahead, far, change, quick,
                      how, looks, full, high, factor, most, x, y, z, toward, 0, 0, 0)
            guest.put(at + 0x7C, offset, farther)
            uc.mem_write(at + 0x81, bytes([to_path, looks_there, through, passes]))
            guest.call(0x1E2360, self.navigation, at, every)
        elif what == "acts":
            now["tags"] = set(given) if now["animated"] else set()
        elif what == "at":
            *where, angle, speed, now["joint"] = *given[:5], given[5:]
            now["place"] = where
            for i in range(3):
                guest.put(self.entity + 0x70 + 0x10 * i, where[i])
            guest.put(self.entity + 0xA4, 0, angle, 0)
            guest.put(self.entity + 0xBC, 1)
            seen_near.put(self.entity, False)          # the requests say whether it is on
            guest.put(self.movement + 0x9C, speed)
        elif what in ("nav_begins", "nav_renews"):
            guest.call(0x3A1618 if what == "nav_begins" else 0x3A1B80, self.navigation)
        elif what == "may_go":
            if mode := word(self.navigation + 0x60):
                wanted = guest.words(mode + 0x10, 3)
                at = room(36)
                for i, each in enumerate(given):
                    uc.mem_write(at + 4 * i, struct.pack("<f", min(max(struct.unpack("<f", struct.pack("<I", wanted[i % 3]))[0], -1e9), 1e9) + each))
                guest.call(word(word(mode) + 0x20), mode, at, at + 12, at + 24)
                yes = uc.reg_read(guest.R[0])
                said.append(f"may {yes} " + " ".join(f"{each:x}" for each in guest.words(at + 24, 3)))
        elif what == "came":
            guest.call(0x5C9614 if self.tree else 0x25C400, self.ai)
        elif what == "calls":
            at = room(0x24)
            guest.call(0x1D13D4, at)
            uc.mem_write(filled := room(len(given[1])), given[1])
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, filled, len(given[1]), 1)
            guest.call(0x1D1240, at, 0, 0)
            guest.call(FUNCTIONS[given[0]], self.ai, at)
        else:
            guest.call({"start": 0x2557C4, "pre_begin_play": 0x255B68, "renew": 0x256560, "put_away": 0x256BD8, "died": 0x25B5A8, "turned_off": 0x255894}[what], self.ai)
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())

    def state(self):
        a = self.ai
        x = lambda *all: " ".join(f"{word(a + at):x}" for at in all)          # noqa: E731
        b = lambda *all: " ".join(str(byte(a + at)) for at in all)            # noqa: E731
        yield " ".join(("part", b(0x2D, 0x2E, 0x38), x(0x30, 0x34), b(0x38), str(signed(a + 0x3C)), x(0x40, 0x44), b(0x48, 0x49), x(0x198), b(0x1A0), x(0x1A4),
                        x(0x1A8, 0x1AC, 0x1B0, 0x1B4, 0x1B8, 0x1D4, 0x220, 0x228, 0x22C, 0x230, 0x234, 0x2B8, 0x2BC, 0x2C4, 0x2C8, 0x2CC, 0x2D0, 0x2D4, 0x7F4, 0x7F8, 0x8C4, 0x8CC),
                        b(0x21C, 0x21D, 0x21E, 0x2C0, 0x7FC), str(signed(a + 0x810)), b(0x8C0, 0x8C1, 0x8C8), f"'{guest.said(a + 0x8B8)}'", str(signed(a + 0x8BC)), b(0x8D4),
                        str(byte(self.entity + 0x1C5)), str(word(self.entity + 0x38)), b(0x224)))
        for i in range(word(a + 0x56C)):
            yield f"landmark {guest.text_at(word(a + 0x570 + 0x28 * i)).decode()} {guest.text_at(word(a + 0x584 + 0x28 * i)).decode()}"
        for i in range(word(a + 0x2D8)):
            yield " ".join(["paths", *self.names(a + 0x2DC + 0xA4 * i)])
        yield " ".join(["idle paths", *self.names(a + 0x4C8)])
        its, states = self.machine()
        if not its:
            return
        of = lambda handle: guest.text_at(word(word(handle + 8) + 0x10)).decode() if handle and word(handle + 8) else "none"     # noqa: E731
        yield f"states {of(word(its + 0xC))} after {of(word(its + 0x10))}"
        for each in states:
            yield f"state {guest.text_at(word(each + 0x10)).decode()} {word(each + 8):x} next {of(word(each + 0x28))}"
        if self.tree and (tree := word(states[1] + 0x38)):
            yield from self.behavior(tree)

    def names(self, at):
        return [guest.text_at(word(at + 4 + 0x14 * i)).decode() for i in range(word(at))]

    def goes(self):
        if n := self.navigation:
            mode, x = word(n + 0x60), lambda at, count: " ".join(f"{each:x}" for each in guest.words(at, count))
            yield f"goes {byte(n + 0x2D)} {x(n + 0x30, 10)} {byte(n + 0x2401)}" + (f" by {word(mode + 8)} {x(mode + 0x10, 7)}" if mode else "") + (
                f" held '{guest.said(n + 0x2404)}' {x(n + 0x2408, 4)}") + ("" if not mode or word(mode + 8) not in (2, 4) else " on " + " ".join(
                    "none" if each == 0x80000001 else str(signed_of(each)) for each in (word(mode + 0x64), 0x80000001 if word(mode + 0x64) == 0x80000001 else word(mode + 0x68), word(mode + 0x74), byte(mode + 0x80), byte(self.movement + 0x140)))
                    + f" {x(mode + 0x78, 2)} {x(mode + 0x8C, 2)} {x(mode + 0x9C, 3)} " + (self.paths[word(mode + 0xD4)] if byte(mode + 0xD8) else "-"))
            if mode and word(mode + 8) in (2, 4) and 0x80000001 < word(mode + 0x64):
                yield f"way to {signed(mode + 0x6C)}" + "".join(f" {x(mode + 0x148 + 0x18 * i, 2)}" for i in range(word(mode + 0x13C)))

    def kept(self):
        names = {guest.hash_of(text): text.decode() for text in guest.ids}
        sections, numbers, count = guest.words(self.ai + 0x23C, 3)
        for i in range(count):
            if word(numbers + 4 * i) != guest.hash_of(b"Params"):
                raise SystemExit("the values are in another section")
            its = word(sections + 4 * i)
            for at in guest.rows(its + 4, 12):
                its_hash, offset, kind = guest.words(at, 3)
                if names[its_hash] == "ID":        # the section's number itself
                    continue
                # A place stored under a number's name spills into the value behind it, and a flag there is then any byte: on, unless 0.
                value, kind = word(its + 0x34 + STREAM) + offset, chr(kind & 0xFF)
                yield f"kept {names[its_hash]} {kind} " + {"b": lambda: str(int(byte(value) != 0)), "i": lambda: str(signed(value)), "f": lambda: f"{word(value):x}",
                                                          "v": lambda: " ".join(f"{each:x}" for each in guest.words(value, 3)), "s": lambda: guest.text_at(value).decode()}[kind]()


NAN = 0x7FC00000
LEFT = tuple(map(bits, (0, 0, 0, 0.01, 1 / 60, 1 / 30, 1, 5, -1, -0.0, 1e-40))) + (NAN,)
SINCE = tuple(map(bits, (-1, -1, 0, 0, -0.0, 0.5, 7, -1e-40, -0.01)))
DELTAS = (*map(bits, (1 / 60, 1 / 60, 1 / 30, 1 / 30, 1, 0) * 3), NAN)
TAGS = ("Electrified", "Ignore_AI", "Can_Blend_to_Relax", "Crazy", "FX_Crazy", "FX_Crazy", "Allow_Crazy_End", "Ignore_AI_Navigation", "Ignore_Follow_Path", "Ignore_Follow_Path_Speed_Interpolation", "Ignore_Follow_Path_Action_Speed_Interpolation", "Names_Joint", "Names_Other", "Refused", "Plays")   # the last four are the test's own
VTABLES = {"CParallel": 0x6E4160, "CSelector": 0x6E41B4, "CSequence": 0x6E4208, "CRepeat": 0x6E3FAC, "CRepeatIfFailed": 0x6E13E8, "CRepeatIfSuccess": 0x6E165C, "CStorePosInBlcAction": 0x6E1FEC, "CIsDead": 0x6E3F50, "CIsElectrified": 0x6E1288, "CIsAIIgnored": 0x6E0F9C,
           "CHasTrackAtCondition": 0x6E1EE0, "CCanAttackCondition": 0x6E1B70, "CIdleAction": 0x6E0E44, "CWaitAction": 0x6E0F48, "CSetCrazyEndAnimAction": 0x6E240C,
           "CAttackAction": 0x6E1104, "CFollowPathAction": 0x6E1704, "CFollowIdlePathAction": 0x6E2040}
BY_HASH = {guest.hash_of(each.encode()): TABLES[each][0] for each in VTABLES}    # those that a file may have
STATUSES = ("Running", "Success", "Success", "Failed", "Failed", "Aborted", "Suspended", "Invalid", "Aborting", "Other")
ASKS = {"bNegate": (0, 1), "eReturnStatusSuccess": STATUSES, "eReturnStatusFailed": STATUSES}
FIELDS = {"CRepeat": {"bWait": (0, 1, 1)}, "CRepeatIfFailed": {"bWait": (0, 1, 1)}, "CRepeatIfSuccess": {"bWait": (0, 1, 1)}, "CStorePosInBlcAction": {"sEntityNameBlc": ("sText", "sText", "", "fCrazyTime"), "sPropName": ("InitialPos", "vPlace", "iCount")},
          "CIsDead": ASKS, "CIsElectrified": ASKS, "CIsAIIgnored": ASKS, "CHasTrackAtCondition": {**ASKS, "sTrack": ("Crazy", "Electrified", "None")},
          "CCanAttackCondition": {**ASKS, "sAttack": ("ONE", ""), "bCheckRotation": (0, 1), "bIgnoreDistance": (0, 1), "bUseSuitableAttack": (0, 1)},
          "CIdleAction": {"bUpdateViewDirection": (0, 1)},
          "CWaitAction": {"fTime": (0.0, 0.01, 0.05, 1.0, -1.0, float("nan")), "sTime": ("", "fCrazyTime", "fNowhere", "fChaseMinDistance", "fShortDistance", "bYes"), "bWaitTick": (0, 1)},
          "CSetCrazyEndAnimAction": {"bForce": (0, 1), "bWaitIfFrozen": (0, 1)}, "CAttackAction": {"sAttack": ("ONE", ""), "sAttackBlc": ("sText", ""), "bWaitOnAbort": (0, 1)},
          "CFollowPathAction": {"fTimeToChangePath": (0.0, 3.5, 0.05, float("nan")), "fRadiusOffset": (0.0, -20.0, 25.0, float("nan")), "bLookToInitialPathNode": (0, 1), "ePathType": ("Once", "PingPong", "Loop", "Other"),
                                "bStartGoingToThePlayer": (0, 1), "bIgnoreCollisionInPath": (0, 1)}}


FIELDS["CFollowIdlePathAction"] = FIELDS["CFollowPathAction"]


def in_file(kind, value):
    return {"b": lambda: bytes([value]), "f": lambda: struct.pack("<f", value), "i": lambda: struct.pack("<i", value),
            "v": lambda: struct.pack("<3f", *value), "s": lambda: value.encode() + b"\0", "e": lambda: value.encode() + b"\0"}[kind]()


def node(rng, depth):
    leaves = [each for each in VTABLES if each not in ("CParallel", "CSelector", "CSequence", *REPEATS)]
    kind = rng.choice(("CParallel", "CParallel", "CSelector", "CSequence", *REPEATS)) if depth < 2 or depth < 4 and rng.random() < 0.4 else rng.choice(leaves)
    fields = [each for each in FIELDS.get(kind, {}).items() if rng.random() < 0.4]
    below = 0 if kind in leaves else 1 if kind[:7] == "CRepeat" else rng.choice((0, 1, 2, 2, 3, 3, 4))
    return b"".join((struct.pack("<II", guest.hash_of(kind.encode()), len(fields)),
                     *(struct.pack("<I", guest.hash_of(name.encode())) + in_file(name[0], rng.choice(values)) for name, values in fields),
                     struct.pack("<I", below), *(node(rng, depth + 1) for _ in range(below))))


def tree_file(rng):
    values = [each for each in (("fCrazyTime", 0.05), ("iCount", -3), ("bYes", 1), ("sText", "some"), ("eKind", "Loop"), ("vPlace", (1.5, -2, 1e6))) if rng.random() < 0.6]
    return b"BTRE" + struct.pack("<II", 1, len(values)) + b"".join(name.encode() + b"\0" + in_file(name[0], value) for name, value in values) + node(rng, 0)


# Those of several places are without a NaN, and on a round or to and fro so are how far it looks ahead and where it is: the original never ends with one. Nor does it on a round of one place.
FLIGHTS = ("FLY_a", "FLY_b", "FLY_one")


def flight(rng, follows):
    """It is told to follow a path, and goes where its navigation says, about as fast as that says. At last it is told to stand."""
    a = rng.choice
    some = lambda *all: (int(rng.random() < 0.5), bits(a(all)))                     # noqa: E731
    nan = float("nan")

    ways = a((FLIGHTS[:2], FLIGHTS[:2], FLIGHTS[:2], FLIGHTS[2:]))
    types = (0, 1, 2, 2, 3, 3, 3) if len(ways) > 1 else (0, 1, 2)
    path, kind, ahead, lost = None, 0, 120, False

    def ends():
        """The point runs on until it is as far off as it is to look ahead: on a path that stays nearer than that the original never ends."""
        if not path or kind < 2:
            return True
        if lost:
            return False
        first, count = guest.words(word(path + 0x18) + 4, 2)
        places = (struct.unpack("<2f", uc.mem_read(first + 0x10 * i + 4, 8)) for i in range(count))
        return any((x - at[0]) ** 2 + (y - at[1]) ** 2 > (ahead + 1) ** 2 for x, y in places)

    def told():
        """What the mode keeps: it forgets an order that is done, and an action of its tree may have given another."""
        return (word(mode + 0xD4) if byte(mode + 0xD8) else None, word(mode + 0xDC) if byte(mode + 0xE0) else 0,
                struct.unpack("<f", uc.mem_read(mode + 0xEC, 4))[0] if byte(mode + 0xF0) else 120)

    def follow(every):
        nonlocal path, kind, ahead
        before = (None, 0, 120) if every else told()
        while True:
            its = ("follow", every, a(ways), int(rng.random() < (0.97 if every else 0.2)), int(rng.random() < 0.85), a(types), *some(0, 0.5, 1, 1, 2, nan), *some(5, 25, 60, nan), *some(0, 30, 120, 400, nan),
                   *some(0.5, 2, 30, nan), int(rng.random() < 0.6), a((0, 1, 2, 3, 4, 5)), *some(0, 50, 150, nan), *some(0.5, 1, nan), int(rng.random() < 0.3),
                   *(bits(a((0, 1, -1, 0.5, nan))) for _ in range(3)), int(rng.random() < 0.7), a((0, 1)), *some(0, 30, -20, nan), int(rng.random() < 0.7), a((0, 1)))
            path, kind, ahead = (None, 0, 120) if every else before
            if its[3]:
                path = theirs.by_name.get(its[2])
            if its[4]:
                kind = its[5]
            if its[10]:
                ahead = struct.unpack("<f", struct.pack("<I", its[11]))[0]
            # With another kind of way on the same path, and through walls without a path, the original can read through null.
            if ends() and (its[3] or not its[4]) and (path or not its[-5]):
                return its

    def there(speed=None):
        nonlocal lost
        lost = not follows and (not path or kind < 2) and rng.random() < 0.1
        return ("at", *map(bits, (*((nan, *at[1:]) if lost else at), a((0, 1.5, -1.5, 0.5, -0.5, 1.0, -1.0, nan)), a((0, 60, 150, 400, nan)) if speed is None else speed, *(rng.uniform(-10, 10) * a((0, 1, 1, 1)) for _ in range(3)))))
    at, quick = [rng.uniform(-200, 200), rng.uniform(-200, 200), a((0, 0, 7))], a((3, 10, 40))
    yield there()
    yield follow(1)
    mode = word(theirs.navigation + 0x60)
    for _ in range(14):
        its = [struct.unpack("<f", struct.pack("<I", each))[0] for each in guest.words(theirs.navigation + 0x30, 2)]
        far = ((its[0] - at[0]) ** 2 + (its[1] - at[1]) ** 2) ** 0.5
        if far < 1e6:                                                               # to there, with some wind, or somewhere else
            by = min(1, quick / far) if far else 0
            at = [at[i] + (its[i] - at[i]) * by + rng.uniform(-1, 1) * a((0, 0, 1, 25)) for i in (0, 1)] + at[2:]
        if rng.random() < 0.05:
            at[a((0, 1))] += a((-1, 1)) * 100
        lost, (path, kind, ahead) = False, told()
        if not ends():
            break
        yield there()
        if rng.random() < 0.4:
            yield "acts", *(each for each in TAGS if rng.random() < 0.3)
        if rng.random() < 0.15:
            yield a((follow, follow, lambda every: ("step", a(DELTAS)), lambda every: ("nav_renews",)))(a((0, 1)))
        yield "goes", a([each for each in DELTAS[:-1] if each])                     # in no time a joint is infinitely fast, and that is a NaN too
        if byte(theirs.ai + 0x8C8) and byte(mode + 0xC0) and not lost:              # nearly as fast as it is told to go
            much, whole = (struct.unpack("<f", uc.mem_read(each, 4))[0] for each in (mode + 0xBC, word(theirs.movement + 0x144) + 0x30))
            yield there(much * whole * a((0.9, 1.0, 1.05)))
            yield "step", a(DELTAS)
    yield "follow", 1, "FLY_a", *(0,) * 27                                          # an action of its tree would go on along that path from anywhere
    yield "order", 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0


PATHS = ("PATH_a", "PATH_b", "PATH_c", "PATH_d")


def level(rng, follows):
    """Its paths. With an action that follows them they all reach farther than the point runs ahead, have an end, and are without a NaN, as the original would never end."""
    a = rng.choice
    paths = []
    for name in (each for each in PATHS if rng.random() < 0.8 or follows):
        paths += (name, lines := a((1, 1, 1, 1, 1, 1, 1, 2 if follows else 0, 2)))
        for _ in range(lines):
            paths.append(count := a((2, 2, 3, 4, 4) if follows else (0, 1, 2, 2, 3, 4, 4)))
            middle, wide = rng.uniform(-120, 120), a((0.5, 50, 300, 300))
            paths += (NAN if rng.random() < 0.01 and not follows else bits(each) for i in range(count) for each in
                      (middle + rng.uniform(-wide, wide), (-130, 130)[i] if follows and i < 2 else rng.uniform(-50, 50), a((0, 5))))
    for name in FLIGHTS:
        paths += (name, lines := a((1, 1, 1, 1, 2, 0)))
        for _ in range(lines):
            paths.append(count := 1 if name == "FLY_one" else a((2, 2, 3, 4, 5)))
            wide = a((40, 200, 500))
            paths += (bits(each) for _ in range(count) for each in (rng.uniform(-wide, wide) if count > 1 or rng.random() < 0.9 else float("nan"), rng.uniform(-wide, wide), a((0, 0, 5))))
    there = rng.random() < 0.95 or follows
    return "level", a((1, 1, 2, 3, 1 if follows else 0)), rng.getrandbits(31), int(there), sum(isinstance(each, str) for each in paths) if there else 0, *(paths if there else ())


def some_ways(rng):
    """Where its level's creatures can go: polygons around all the paths, some of them closed; and how large its collider is."""
    corners, faces, boxes = nav_ways.made_up(rng, [], 600)
    closed = [i for i in range(len(faces)) if rng.random() < 0.05]
    half = rng.choice((0, 20, 60, 60))
    return ("ways", nav_ways.written(corners, faces, boxes), rng.choice((0, 0, 1)), int(rng.random() < 0.8), *map(bits, (-half, -half * rng.uniform(0, 1.2), half, half)), len(closed), *closed)


def along(rng):
    """One whose tree only follows paths, awake and near them, with a target that goes about; an action often has it move as it begins."""
    a = rng.choice
    kind = a((*FOLLOWS, FOLLOWS[0]))
    fields = [(name, a(values)) for name, values in FIELDS[kind].items() if rng.random() < 0.6]
    yield ("new", 1, 0, 1, a((0, 1)), bits(a((1, 120, 300))), b"BTRE" + struct.pack("<IIII", 1, 0, guest.hash_of(kind.encode()), len(fields))
           + b"".join(struct.pack("<I", guest.hash_of(name.encode())) + in_file(name[0], value) for name, value in fields) + bytes(4))
    yield from (("start",), ("pre_begin_play",), ("nav_begins",), level(rng, True), some_ways(rng))
    for name in ("PATH_a", *(each for each in PATHS[1:] if rng.random() < 0.8)):
        yield "calls", "AddPresetLogicPath", struct.pack("<f", 0) + name.encode() + b"\0"
        yield "calls", "AddIdleLogicPath", name.encode() + b"\0"
    hers = [rng.uniform(-200, 200), 0, 0]
    yield "order", 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0
    for i in range(20):
        at = [bits(each) for each in (rng.uniform(-200, 200), rng.uniform(-50, 50), 0)]
        if rng.random() < 0.4:
            hers[0] = rng.uniform(-300, 300) if rng.random() < 0.95 else float("nan")
        often = 0.8 if i < 4 else 0.2
        tags = [each for each in TAGS if each[:9] != "Ignore_AI" and rng.random() < (often if each == "Names_Joint" else 0.2)] + ["Ignore_AI_Navigation"] * (rng.random() < often)
        yield ("there", 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 0, *at, *map(bits, hers), *tags)
        yield ("at", *at, *map(bits, (a((1.5, -1.5, 1.5, -1.5, 0, float("nan"))), a((0, 60, 150)), *(rng.uniform(-10, 10) for _ in range(3)))))
        yield "goes", a([each for each in DELTAS[:-1] if each])
        yield "step", a(DELTAS[:-1])


def requests(rng):
    a = rng.choice
    if rng.random() < 0.3:
        yield from along(rng)
        return
    tree = a((0, 1))
    has_file = tree and rng.random() < 0.6
    file = tree_file(rng) if has_file else b""
    # An action that follows a path. The original reads through null for it without a navigation, an animation, a path when it was let go, and a target when it begins toward that.
    follows = any(struct.pack("<I", guest.hash_of(each.encode())) in file for each in FOLLOWS)
    toward = struct.pack("<IB", guest.hash_of(b"bStartGoingToThePlayer"), 1) in file
    navigates = a((0, 1, 1)) or follows
    yield ("new", tree, a((0, 1, 1)), navigates, a((0, 1)), bits(a((0, 1, 120, 300))), *((file,) if has_file else ()))
    yield ("start",)
    if rng.random() < 0.8:
        yield ("renew",)
    yield ("pre_begin_play",)
    if navigates:
        yield ("nav_begins",)
    if tree and rng.random() < 0.7:
        yield ("came",)
    yield level(rng, follows)
    yield some_ways(rng)
    its_paths = ("calls", "AddPresetLogicPath", struct.pack("<f", 0) + b"PATH_a\0"), ("calls", "AddIdleLogicPath", b"PATH_a\0")
    if follows:
        yield from its_paths
    given_path = lambda name: ("calls", name, (struct.pack("<f", a((0, 0, 0, 0, 0, 1, 2, 0.75))) if name[:9] == "AddPreset" else b"") + a((*PATHS, *PATHS, "PATH_none")).encode() + b"\0")   # noqa: E731
    named = 3
    for _ in range(named):
        yield given_path("AddPresetLogicPath")
    text = lambda *all: b"".join(each.encode() + b"\0" for each in all)         # noqa: E731
    landmarks = 0
    for _ in range(4):
        here = [a((0, 1.5, -2000, 750.25)) for _ in range(3)]
        yield ("there", *(a((1, 1, 1, 1, 1, 0)) for _ in range(2)), a((0, 0, 0, 0, 1)), a((1 if follows else 0, 1, 1, 1)), a((0, 1)), a((0, 1)), a((0, 1)), a((0, 1, 1, 1, 2)), a((0, 1, 1, 1, 2)), 1 if toward else a((0, 1, 1, 1, 2)),
               a((0, 1, 2, 3)), *map(bits, here), *(NAN if rng.random() < 0.05 else bits(a((0, 1.5, -2000, rng.uniform(-150, 150), rng.uniform(-150, 150)))) for _ in range(3)), *(tag for tag in TAGS if rng.random() < 0.4))
        if rng.random() < 0.6:
            yield ("poke", *(a(LEFT if at in (0x1A4, 0x1D4, 0x2D4, 0x8C4, 0x220) else SINCE) for at in TIMES), *(a((0, 0, 1)) for _ in FLAGS))
        if rng.random() < 0.5:
            yield "link", a((0, 1, 2) if tree else (0, 1, 2, 3)), a((0, 0, 1))
        for _ in range(8 if navigates else 5):
            if navigates and now["animated"] and rng.random() < 0.12:               # without an animation the original reads through null
                yield from flight(rng, follows)
                continue
            what = a(("goes", "goes", "goes", "goes", "order", "order", "turned", "nav_renews", "may_go", "may_go") if navigates and rng.random() < 0.5 else ("step", "step", "step", "step", "electrify", "renew", "put_away", "turned_off", "start", "calls", "calls", "calls", "choose", "choose", "came", "died"))
            if what in ("step", "goes"):
                yield what, a(DELTAS)
            elif what == "order":
                yield (what, a((1, 1, 1, 0, 5)), *(a((0, 1)) for _ in range(4)), *(bits(a((0, 1, -1, 0.5))) for _ in range(3)), bits(a((0, 1, 1, 0.5))),
                       *(bits(each + a((0, 0, 1.5, -2.5, 40))) for each in here))
            elif what == "turned":
                yield what, bits(a((0, 1.5, -1.5, -0.0, float("nan"))))
            elif what == "may_go":
                yield what, *(a((0.0, 5.0, -5.0, 0.5, 40.0, -80.0)) for _ in range(6))
            elif what == "electrify":
                yield what, a(LEFT)
            elif what == "choose":
                yield what, a((0, 0, 0, 0, 0, 1, 2)) if not follows else 0
            elif what == "calls":
                name = a(tuple(FUNCTIONS))
                if "LogicPath" in name:
                    if named == 8:                                              # there is room for no more
                        continue
                    named += 1
                    yield given_path(name)
                elif name == "AddLandmark":
                    if landmarks == 4:
                        continue
                    landmarks += 1
                    yield what, name, text(a(("LM_One", "LM_Two")), a(("a", "b")))
                elif name == "AddBlackboardParam":
                    its = a(("fCrazyTime", "iCount", "bYes", "sText", "vOff", "xOther"))
                    value = {"b": bytes([a((0, 1))]), "s": text(a(("", "some", "other"))), "v": struct.pack("<3f", *(a((0, 550, 550.0005, -3, float("nan"))) for _ in range(3)))}.get(its[0], struct.pack("<I", a((*LEFT, bits(2.75), bits(-3.5), bits(1e12), 0x7FC00000))))
                    yield what, name, text(its) + value, its
                else:
                    yield what, name, bytes([a((0, 1))])
            else:
                yield (what,)
                if what == "renew" and follows:                                     # which forgets them
                    yield from its_paths
                    named = 1


def main():
    rng = random.Random("ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{bits(each):x}" if isinstance(each, float) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return [each for each in answer if each[:4] != "kept"] + sorted(each for each in answer if each[:4] == "kept")

    global theirs
    theirs, count, on, joint = Original(), 0, [], False
    nodes = {}
    for _ in range(1500):
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            goes = next((each.partition(" held ")[2].partition(" on ") for each in wanted if each[:5] == "goes "), ("", "", ""))
            on, before, joint, held = goes[2].split(), [] if line[0] == "new" else on, goes[0][:2] != "''" and goes[0] != "", False if line[0] == "new" else joint
            old, nodes = {} if line[0] == "new" else nodes, {each.split()[1]: each.split()[9:] for each in wanted if any(kind in each for kind in FOLLOWS)}
            changes = [(old.get(at, its), its) for at, its in nodes.items()]
            for case, there in (("asks", wanted[0][:5] == "asks "), ("goes by itself", wanted[0][:5] == "asks " and wanted[0].split()[1] not in ("0", "80000000")),
                                ("chose", wanted[0][:6] == "chose " and wanted[0] != "chose none"), ("held", line[0] == "goes" and any(each[:5] == "goes " and each.split()[12] == "1" for each in wanted)), ("may go", wanted[0][:5] == "may 1"), ("slows down", wanted[0][:5] == "asks " and wanted[0].split()[7] not in ("0", "3f000000", "3f800000")),
                                ("plays", wanted[0][:5] == "plays"), ("INITIAL after", any(each.startswith("states INITIAL after ") and "none" not in each for each in wanted)),
                                ("sleeps", line[0] == "step" and wanted[-1] and any(each[:4] == "part" and each.split()[-3] == "1" for each in wanted)),
                                ("tasks", line[0] == "step" and any(each[:6] == "tasks " for each in wanted)), ("ends early", any(each[:6] == "tasks " and " 1:end" in each for each in wanted)),
                                ("along a path", bool(on) and on[0] != "none"), ("through walls", bool(on) and on[4] == "1"), ("at its end", bool(before) and before[0] != "none" and before[-1] != "-" and on[-1:] == ["-"] and line[0] == "goes"),
                                ("along a way", bool(on) and on[0][0] == "-"), ("from a way to its path", bool(on and before) and before[0][0] == "-" and on[0].isdigit()), ("another place", bool(on and before) and "none" not in (on[0], before[0]) and on[0] != before[0]), ("let go", bool(held and not joint)),
                                ("takes a path", any(a[0] == "none" != b[0] for a, b in changes)), ("changes paths", any("none" not in (a[0], b[0]) and a[0] != b[0] for a, b in changes)),
                                ("goes on in front", any(a[3] != "1" == b[3] for a, b in changes)), ("no longer", any(a[3] == "1" != b[3] for a, b in changes)),
                                *((kind, line[0] == "step" and any(each.split()[2] == kind for each in wanted if each[:5] == "node ")) for kind in VTABLES),
                                *((f"kept {kind}", any(each[:4] == "kept" and each.split()[2] == kind for each in wanted)) for kind in "bifsv")):
                found[case] += there
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("chose", "asks", "goes by itself", "held", "may go", "turned", "order", "slows down", "step", "electrify", "link", "turned_off", "plays", "INITIAL after", "sleeps", "kept b", "kept i", "kept f", "kept s", "kept v", "tasks", "ends early", "along a path", "along a way", "from a way to its path", "another place", "through walls", "at its end", "let go", "takes a path", "changes paths", "goes on in front", "no longer", *VTABLES):
        if found[case] < (20 if case in ("slows down", "goes on in front", "no longer") else 50):
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['step']} steps, {found['asks']} times asked to go, {found['chose']} paths chosen, {found['plays']} actions started, {found['along a path']} times along a path")


if __name__ == "__main__":
    main()
