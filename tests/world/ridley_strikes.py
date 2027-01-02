#!/usr/bin/env python3
"""What Ridley's attacks share, and his landing, take-off, stomp, swipes and when he uses his fire, ours (src/game/world/ridley_attacks.h, ridley_ai.h, CAIComponent::may_follow) against the original's: their settings
(0x3FF740, over what makes one, 0x3A49DC, 0x3F2AD4, 0x42FFB0, 0x430068), whether each may be chosen (0x5A8850, 0x5AF008, 0x5B9104, 0x5B9260, 0x5B2BE0, 0x5B2DEC, 0x5BCA74, 0x5BC508, 0x5BC740), how far off its target may be
(0x5AF120, 0x5B9198, 0x5B2D24, 0x5BC594, 0x5BC868), what each does as it begins, at its event 148 and as it ends (0x2B208C, 0x3207EC, 0x38664C, 0x386778, 0x34B364, 0x38658C, 0x34B2DC, 0x2B201C), which of them go first (0x349618), whether he
could come down (0x5B2888) and whether the Baby is about to drain him (0x5B2990), which puts the sweep off, his turns in the air and on foot with what forces him to one, and a stomp or a take-off for a target beside him (0x34A15C with 0x349ABC and 0x5B2A30), his next stage
(0x349C74, 0x348544), his actions' events 11, 94, 157 and 181 (0x3486AC; on foot again and whether the Baby drains him, his turn's end), those that have
him stomp or shoot instead (8 and 83 of the same), what every creature's AI makes of an event (0x258084: an action that follows, a function of its script's, or its state hears of it) and whether an attack goes on (0x5A2448). Places, times, tags, chances and what the events say are drawn.

Stood in for: as in `ridley_ai`, and what all attacks ask first (0x5E19D4: drawn), his movement's change to another way (0x2BC838), its collider and its turn (its table's +0x100, 0x2BC504), her Space Jump
(0x5A9F00), the start of an attack (0x325124, 0x2E674C) and that he gives his turn up (0x2744D4), the usual order (0x5A1DA8), the start of an action (0x1E1FF8), whether her input counts (0x145164), who plays
(0x1A5654), his level's script (0x1DE238, 0x20D9EC, 0x17F304, 0x1C3BAC), his own script (0x203D84), the classes by their names (0x1E15D8, 0x1EB828), what his state does with an event, and his colors (0x349DE4).
Not run: the attacks of the tail, which `ridley_tail` has, the grab, which `ridley_grab` has, and, as ours leaves it out, the camera that shows his next stage.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import ridley_ai
from branches import Branches
from ridley_ai import SIDE, floats, words
from queen_combos import bits, byte, call, host, name_at, now, put, stand_in, stands_no_more, text_in, uc, word

HIS = ("Flying", "Turn", "Ignore Attack", "Ridley Lock To Ground", "Ridley Preset Change", "Ridley Stage Cutscene Raw", "Ridley Tweak Preset Change Flying", "Ridley Tweak Preset Change Ground")
NAMES_THERE = {0x73CD88: HIS[4], 0x73CD84: "Run", 0x73DE20: HIS[5], 0x73DE58: HIS[6], 0x73DE5C: HIS[7], 0x73DE1C: "airpresetchange", 0x73DE18: "presetchange", 0x70852C: HIS[2], 0x707D40: "Action",
               0x73DE34: "Action Fast", 0x708328: "Frame", 0x708B08: "Probability", 0x708AB4: "Player On View Dir", 0x707FF0: "Check Player Not Invulnerable", 0x707FEC: "Check Player Invulnerable",
               0x75CA2C: "Check Player Max Distance", 0x75CA30: "Check Player Min Distance", 0x75CA3C: "Check Player Max Up Distance", 0x75CA40: "Check Player Min Up Distance",
               0x75CA34: "Check NavPath Max Distance", 0x75CA38: "Check NavPath Min Distance", 0x707EC4: "Behavior Preset Min", 0x707EC0: "Behavior Preset Max", 0x75CA5C: "Check In Combat",
               0x73DE24: "Check Player Min Distance", 0x73DE28: "Check NavPath Min Distance", 0x73DE2C: "Blend Time", 0x707F78: "CallbackName", 0x707DA0: "AIState"}
# Each attack: where it is in the AI and in the settings, and its functions: whether it may be, begins, ends, event 148, distances.
# In the original's order as his settings make them, but for those that aren't ported.
ATTACKS = {"grab": (0xC68, 0x634, 0x5AF008, 0x3207EC, 0x2B201C, 0, 0x5AF120), "air": (0xBE0, 0x470, 0x5BC508, 0, 0, 0, 0x5BC594), "ground": (0xC98, 0x6D0, 0x5BC508, 0, 0, 0, 0x5BC594), "sweep": (0xCF8, 0x804, 0x5BC740, 0, 0, 0, 0x5BC868),
           "landing": (0xC18, 0x514, 0x5B9104, 0x38664C, 0x386648, 0x38658C, 0x5B9198), "takeoff": (0xC40, 0x5A4, 0x5B9260, 0x386778, 0x386774, 0, 0), "swipe": (0xCD0, 0x774, 0x5B2DEC, 0x2B208C, 0x2B201C, 0, 0),
           "mega": (0xD30, 0x89C, 0x5BCA74, 0x2B208C, 0x2B201C, 0, 0), "stomp": (0xD58, 0x92C, 0x5B2BE0, 0x34B364, 0x34B2DC, 0, 0x5B2D24)}
FIRE = "air", "ground", "sweep"                       # what they do as they begin and end is compared in `ridley_fire`
MAKES = {"grab": 0x3F2AD4, "air": 0x42FFB0, "ground": 0x42FFB0, "sweep": 0x430068}   # the settings; those of the others 0x3A49DC
UP, NONE, MOVES_TABLE, PART_TABLE = (0x78AE48, 0x78AD30, 0x78AC18), 0x7049EC, 0x6CD730, 0x6D75DC
FLOATS = "Probability", "Check Player Max Distance", "Check Player Min Distance", "Check Player Max Up Distance", "Check Player Min Up Distance", "Check NavPath Max Distance", "Check NavPath Min Distance", "Blend Time"
YES_OR_NO = "Player On View Dir", "Check Player Not Invulnerable", "Check Player Invulnerable", "Check In Combat"
NUMBERS = "Behavior Preset Min", "Behavior Preset Max", "Frame"
NEVER = {0x3488D8: "the effects that event 174 ends aren't here",
         **dict.fromkeys((0x348838, 0x348890, 0x348894, 0x348898, 0x3488F0), "he always has his movement, his life and the Baby's share"),
         **dict.fromkeys((0x348964, 0x34896C, 0x3489A0, 0x3489A8), "his angles and his size are always known here")}
found = collections.Counter()


def has():
    name = name_at(host.arg(1))
    if host.arg(0) == now["her tree"]:
        if name != "Run":
            raise SystemExit(f"the original asks for her tag '{name}'")
        return now["runs"]
    if name not in HIS:
        raise SystemExit(f"the original asks for his tag '{name}', which isn't drawn")
    return now["tags"] >> HIS.index(name) & 1


def says(line, answer=0):
    host.out.append(line + "\n")
    return answer


def may():
    flying = byte(word(host.arg(0) + 0xC) + 0x28)
    return int(now["may"] and not now["tags"] >> 2 & 1 and flying in (0, 1 + (now["tags"] & 1)))


def goes_over():
    now["state"] = host.arg(1)
    return 0


def begins():
    return says(f"starts {name_at(host.arg(3)) or name_at(word(host.arg(1) + 0xC) + 0x20)} {host.arg(2)} {word(uc.reg_read(host.SP))} {floats(1)[0]:x} 0")


def starts():
    return says(f"starts {name_at(host.arg(1))} {host.arg(2)} {word(uc.reg_read(host.SP))} {floats(1)[0]:x} {host.arg(3)}")


def plays():
    return says(f"plays {name_at(host.arg(1))} {host.arg(2)} {host.arg(3)}")


def deaf():
    now["deaf"] = host.arg(1)
    return says("she stops") if host.arg(2) and host.arg(1) else 0


def pushes():
    now["pushed"].append(host.arg(1))
    return 0


def tells():
    if host.arg(1) != 2 or now["pushed"][0] != now["entity"]:
        raise SystemExit("the script is told otherwise")
    says(f"tells {now['pushed'][1]}")
    now["pushed"] = []
    return 0


def calls():
    return says(f"calls {host.text_at(host.arg(1))} '{host.text_at(host.arg(3))}'" + ("" if host.text_at(host.arg(2)) == "s" else " otherwise"))


def class_called():
    return {"CAIState": A_CLASS, "CEntity": OTHER_CLASS}.get(host.text_at(word(host.arg(1))), 0)


def varied():
    if (host.arg(3), word(uc.reg_read(host.SP))) != (1, 4):
        raise SystemExit("the usual order otherwise")
    return 0


def finds():
    if host.text_at(host.arg(1)) != "CurrentScenario.OnRidleyPresetChange":
        raise SystemExit("another function of a script")
    return 1


A_CLASS, OTHER_CLASS, STATE_HEARS = 0x10, 0x20, 0x6D472C + 0x44   # two classes, and where a state's table has what hears of events
for at in (0x349ABC, 0x258084, 0x1EB828):
    stands_no_more(at)
for at, does in {0x1ED38C: has, 0x5E19D4: may, 0x2BC838: goes_over, 0x5A9264: lambda: now["state"], 0x2BC504: lambda: says(f"turns {host.arg(1)}"), 0x5A9F00: lambda: now["spins"],
                 0x325124: begins, 0x2744D4: lambda: 0, 0x203D84: calls, 0x1E15D8: class_called, 0x1EB828: lambda: int(host.arg(1) != OTHER_CLASS), 0x5A1DA8: varied, 0x1E1FF8: plays, 0x145164: deaf,
                 0x1A5654: lambda: now["samus"], 0x1DE238: finds, 0x20D9EC: pushes, 0x17F304: pushes, 0x1C3BAC: tells, 0x349DE4: lambda: 0, 0x2E8CCC: lambda: 0, 0x2A7CE4: lambda: 0,
                 0x18406C: lambda: says(f"script {host.text_at(host.arg(0))}"),
                 0x5A9960: lambda: now["safe"], 0x1A4D30: lambda: 0, 0x1D71EC: lambda: 0, 0x1C6B04: lambda: 0}.items():
    stand_in(at, does)
stand_in(word(MOVES_TABLE + 0x100), lambda: now.update(collider=host.arg(1)) or 0)
stand_in(word(PART_TABLE + 0x80), starts)
stand_in(word(STATE_HEARS), lambda: says(f"his state hears of {host.arg(1)}"))
stand_in(word(PART_TABLE + 0x88), lambda: says("gives up"))
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name.encode()))
    if name_at(at) != name:
        raise SystemExit(f"0x{at:X} is '{name_at(at)}'")
put(0x77C4A0 + 8, 0x390094)                          # what makes a preset
for at in UP:
    put(at, 0, bits(1), 0)


class Original(ridley_ai.Original):
    def __init__(self):
        super().__init__()
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        ai, own, its = self.ai, self.entity, self.settings
        self.asks, self.her_moves, self.ball, self.her_plays, self.her_life, self.ground, self.points, self.says = (make(size) for size in (0x40, 0x400, 0x400, 0x40, 0x60, 0x10, 0x100, 0x60))
        self.name, self.done = make(8), make(0x20)
        self.script, self.states, handle, state = make(0x40), make(0x40), make(0x10), make(0x40)
        put(state, STATE_HEARS - 0x44)
        put(handle + 8, state)
        put(self.states + 0xC, handle)
        put(own + 0x3C, make(4))
        now.update(ai=ai, entity=own, pushed=[], deaf=0, collider=0, state=3)
        now["her tree"] = self.her_tree = make(0x10)
        put(self.her_plays + 0x30, self.her_tree)
        put(self.moves, MOVES_TABLE)
        put(self.part, PART_TABLE)
        put(own + 0x190, self.part)
        put(self.samus + 0x15C, self.her_plays)
        put(self.samus + 0x13C, make(0x10))
        put(self.ground + 8, make(8))
        self.flying, self.usual = self.touched, self.other
        put(ai + 0x28, its)
        put(its + 0x1DC, bits(0.66), bits(0.33))
        put(its, 0x6DC3FC)
        put(its + 0x194, *map(bits, (650, 950, 850, 1050)))
        self.plain = {name: make(0xA4) for name in ATTACKS}
        for name, (at, _, *_) in ATTACKS.items():
            put(ai + at + 8, own, self.plain[name], self.plain[name])
            put(ai + at + 0x24, self.plain[name])
            call(0x1B2D94, self.plain[name] + 0x20, text_in(host.SCRATCH, b"attack" + name.encode()))
            call(0x1B2D94, self.plain[name] + 0x24, text_in(host.SCRATCH, b"NAMED"))
        for name, flying in zip(FIRE, (2, 1, 2)):
            uc.mem_write(self.plain[name] + 0x28, bytes([flying]))

    def tell_ways(self):
        ai = self.ai
        host.out.append(f"wants {word(ai + 0xAA4)} for {word(ai + 0xAA8):x} of {word(ai + 0xAAC):x} forced {byte(ai + 0xAB0)} low {word(ai + 0xABC):x} high {word(ai + 0xAC0):x} stands {word(ai + 0xAC4):x} not_down {word(ai + 0xACC):x} turned "
                        f"{word(ai + 0x810)} state {now['state']} usual {int(now['collider'] == self.usual)} deaf {now['deaf']} reacts {byte(self.her_life + 0x50)}\n")

    def values(self, given):
        put(self.says, *[0] * 0x18)
        call(0x57CA80, self.says, 0x3D)
        for name, value in zip((*YES_OR_NO, *NUMBERS, *FLOATS), given):
            if value == "-":
                continue
            call(0x1B2D94, self.name, text_in(host.SCRATCH, name.encode()))
            if name in FLOATS:
                call(0x1DCE6C, self.says, self.name, floats=(value,))
            else:
                call(0x218A3C if name in YES_OR_NO else 0x6BCCCC, self.says, self.name, value)
        for name, value in zip(("Action", "Action Fast"), given[len(YES_OR_NO) + len(NUMBERS) + len(FLOATS):]):
            if value == "-":
                continue
            call(0x1B2D94, self.name, text_in(host.SCRATCH, name.encode()))
            call(0x1F7B8C, self.says, self.name, text_in(host.SCRATCH, name.replace(" ", "").encode() if value else b""))

    def do(self, what, *given):
        ai, own, its = self.ai, self.entity, self.settings
        host.out.clear()
        if what == "settings":
            whole = host.allocate(0x9BC)
            uc.mem_write(whole, bytes(0x9BC))
            for name, (_, at, *_) in ATTACKS.items():
                call(MAKES.get(name, 0x3A49DC), whole + at)
            for at in (0x218, 0x2A8, 0x33C, 0x3D8):   # those that aren't ported
                call(0x3A49DC, whole + at)
            put(whole + 0x1F4, bits(1300), bits(2100))
            put(whole + 0x1FC, bits(777), bits(333))
            call(0x3FF740, whole)
            for name, (_, at, *_) in ATTACKS.items():
                at += whole
                host.out.append(f"{name} '{name_at(at + 0x24)}' '{name_at(at + 0x20)}' {' '.join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51, 0x84))}"
                                f" {' '.join(f'{word(at + each):x}' for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x74, 0x78, 0x7C, 0x80, 0x88, 0x8C))}"
                                f"{''.join(f' {word(at + each):x}' for each in {'grab': (0x90, 0x94, 0x98), 'sweep': (0x90, 0x94)}.get(name, (0x90, 0x94, 0x98, 0x9C, 0xA0) if name in FIRE else ()))}\n")
                for preset in words(word(at + 8), word(at + 0xC))[:3]:   # the stomp is set up twice, so it has each once more, which nothing gets to
                    host.out.append(f"  {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {' '.join(f'{word(preset + each):x}' for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54))}\n")
            return self.took()
        if what == "numbers":
            for at, value in zip((0x1A4, 0x1A8, *range(0x1AC, 0x1D4, 4), 0x204), given):
                put(its + at, value)
            put(self.records[1] + 0xC, given[-2])
            put(self.records[2] + 0xC, given[-1])
            return []
        if what == "stands":
            (x, y, turned, look, x2, y2, *room, tags, now["runs"], has_target, now["state"], stage, wants, so_for, whole, forced, low, high, stood, swept, turns, busy, left, dead, moves2, speed, air2, now["spins"], ball, floor,
             steep, now["safe"], named, scene, usual, has_life, fights, lines, end, other_end, way, steep_x, half, fired, grabbed) = given
            now["tags"] = tags
            for thing, at in ((own, (x, y)), (self.samus, (x2, y2))):
                put(thing + 0x70, at[0])
                put(thing + 0x80, at[1])
            put(own + 0xA4, 0, turned, 0)
            put(own + 0xBC, 3)
            put(self.moves + 0x48, look, 0, 0)
            put(ai + 0xA90, *room)
            now["samus"] = self.samus if has_target else 0
            put(ai + 0x1C0, stage)
            put(ai + 0xAA4, wants, so_for, whole)
            uc.mem_write(ai + 0xAB0, bytes([forced]))
            put(ai + 0xABC, low, high, stood)
            uc.mem_write(ai + 0xB24, bytes([swept, scene]))
            put(ai + 0x810, turns)
            uc.mem_write(self.part + 0x2D, bytes([busy]))
            put(self.life + 0x34, left, left)
            uc.mem_write(self.life + 0x51, bytes([2 if dead else 1]))
            put(self.samus + 0x148, self.her_moves if moves2 else 0)
            put(self.samus + 0x150, self.her_moves if moves2 == 1 else 0)
            put(self.samus + 0x154, self.ball if ball else 0)
            put(self.her_moves + 0x9C, speed)
            for thing in (self.her_moves, self.ball):
                uc.mem_write(thing + 0x81, bytes([air2]))
            put(self.ball + 0xA0, self.ground if floor else 0)
            put(self.ball + 0xC0, steep_x, steep, 0)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            put(self.moves + 0x1BC, self.usual if usual else self.flying)
            for each in (self.usual, self.flying):
                put(each + 0x78, 0, 0, half, bits(10))
            uc.mem_write(ai + 0xAD0, bytes([grabbed, fired]))
            uc.mem_write(own + 0xF8, b"\0")
            put(self.samus + 0x12C, self.her_life if has_life else 0)
            uc.mem_write(self.her_life + 0x50, b"\0")
            put(ai + 0x8B8, word(self.plain["air"] + 0x24) if named else word(NONE) + 4)
            now["collider"], now["deaf"] = self.usual if usual else self.flying, 0
            uc.mem_write(ai + 0xA5C, bytes([fights]))
            uc.mem_write(its + 0x99, bytes([1]))
            for i in range(lines + 1):               # his path
                put(self.points + 0xC * i, end if i == 0 else other_end if i == lines else bits(1), 0, 1)
            put(ai + 0x4C, self.points, lines + 1)
            return []
        if what == "may":
            name, stage, now["may"], least, hers, has_shot, far, whole_life, drained = given
            left = word(self.life + 0x38)
            put(self.life + 0x34, whole_life)
            uc.mem_write(ai + 0xAB8, bytes([drained & 1, drained >> 1]))
            uc.mem_write(ai + 0xBE0 + 0x2A, bytes([has_shot]))
            uc.mem_write(ai + 0xC98 + 0x2A, bytes([has_shot]))
            put(ai + 0xCF8 + 0x30, far)
            at, _, may, *_, reach = ATTACKS[name]
            put(self.plain[name] + 0x88, least, hers)
            answer = call(may, ai + at, self.asks, stage) & 1
            drain = call(0x5B2990, ai)
            put(self.life + 0x34, left)
            found[f"{name} may {answer}"] += now["may"]
            found["not before he is drained"] += name == "sweep" and now["may"] and not answer and drain > 0
            host.out.append(f"may {answer}\n")
            if reach:
                put(self.out, 0, 0)
                call(reach, ai + at, 0, self.out, self.out + 4)
                host.out.append(f"distances {word(self.out):x} {word(self.out + 4):x}\n")
            return self.took()
        if what in ("begins", "ends", "is_down"):
            does = ATTACKS[given[0]][{"begins": 3, "ends": 4, "is_down": 5}[what]]
            if does:
                call(does, ai + ATTACKS[given[0]][0])
            found[f"{given[0]} {what}"] += 1
            if given == ("grab",):
                host.out.append(f"at {word(own + 0x80):x} placed {byte(own + 0xF8)} grabbed {byte(ai + 0xAD0)}\n")
        elif what == "order":
            stage, *which = given
            nodes = [host.allocate(8) for _ in which]
            for i, name in enumerate(which):
                put(nodes[i], ai + ATTACKS[name][0], nodes[i + 1] if i + 1 < len(which) else 0)
            put(self.asks + 0x18, 0, len(which), nodes[0] if which else 0, nodes[-1] if which else 0, host.ALLOCATOR, 0)
            put(self.asks + 0x14, self.done)
            call(0x349618, ai, self.asks, stage, 0)
            node, left = word(self.asks + 0x20), []
            while node:
                left.append({ai + its[0]: name for name, its in ATTACKS.items()}[word(node)])
                node = word(node + 4)
            found["goes first"] += len(left) < len(which)
            host.out.append(f"order {' '.join(left)}\n")
            return self.took()
        elif what == "comes_down":
            host.out.append(f"could {call(0x5B2888, ai, floats=given)}\n")
        elif what == "steps":
            now["random"] = 2 * [given[1]]
            wants, forced = word(ai + 0xAA4), byte(ai + 0xAB0)
            call(0x34A15C, ai, floats=given[:1])
            found["changes its way"] += word(ai + 0xAA4) != wants
            found["is forced up"] += byte(ai + 0xAB0) > forced
            found["may walk again"] += byte(ai + 0xAB0) < forced
            for each in "attackstomp", "attacktakeoff":
                found[f"has to {each}"] += any(each in line for line in host.out)
            found["tells"] += any("tells" in line for line in host.out)
        elif what == "stage":
            now["random"] = 2 * [given[0]]
            call(0x349C74, ai)
            for line in host.out:
                found[" ".join(line.split()[:2])] += 1
        elif what == "event":
            now["random"] = 2 * [given[1]]
            function, state, has_script, has_state = given[-4:]
            self.values(given[2:-4])
            for name, value in (("CallbackName", function), ("AIState", state)):
                if value != "-":
                    call(0x1B2D94, self.name, text_in(host.SCRATCH, name.encode()))
                    call(0x1F7B8C, self.says, self.name, text_in(host.SCRATCH, value.strip("'").encode()))
            put(own + 0x140, self.script if has_script else 0)
            put(ai + 0x1BC, self.states if has_state else 0)
            call(0x3486AC, ai, given[0], self.says)
            put(ai + 0x1BC, 0)
            for each in ("calls", "his state hears", "starts Action"):
                found[f"event {given[0]} {each}"] += any(line.startswith(each) for line in host.out)
            if given[0] in (8, 83):
                found[f"event {given[0]}"] += "gives up\n" in host.out
                found["fire on foot"] += any("starts attackground" in line for line in host.out)
                found["fire in the air"] += any("starts attackair" in line for line in host.out)
            found["goes on"] += any("starts attack" in line or "starts Action" in line for line in host.out)
        elif what == "action_ends":                  # on foot again, in the air, or turned round
            kind, now["random"], whole_life, drained = given[0], 2 * [given[1]], *given[2:]
            left = word(self.life + 0x38)
            put(self.life + 0x34, whole_life)
            uc.mem_write(ai + 0xAB8, bytes([drained & 1, drained >> 1]))
            uc.mem_write(own + 0x108, b"\0")
            call(0x3486AC, ai, kind, self.says)
            put(self.life + 0x34, left)
            for line in host.out:
                found[" ".join(line.split()[:2])] += line.startswith("script")
            found[f"event {kind}"] += 1
            host.out.append(f"looks {word(own + 0xA8):x} {byte(own + 0x108)} drained {byte(ai + 0xAB8)} {byte(ai + 0xAB9)}\n")
        elif what == "follows":
            now["random"] = 2 * [given[0]]
            self.values(given[1:])
            answer = call(0x5A2448, ai, self.says) & 1
            found[f"follows {answer}"] += 1
            host.out.append(f"follows {answer}\n")
        self.tell_ways()
        return self.took()

    def took(self):
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    yield ("settings",)
    high = low = 0
    for i in range(40000):
        if rng.random() < 0.03 or not i:
            high, low = rng.uniform(300, 1200), rng.uniform(300, 900)
            yield ("numbers", bits(high), bits(low), *(u(0, 30) for _ in range(8)), u(0, 15), u(0, 1), u(0, 3000), u(0.5, 0.9), u(0.1, 0.7))
        floor, left, right = rng.uniform(-900, 900), rng.uniform(-9000, -5000), rng.uniform(-3000, 0)
        x = rng.uniform(left, right)
        y = floor + a((low, low + 24, low + 25, low + 26, 0, rng.uniform(0, 2000)))
        x2 = a((x, x + a((-1, 1)) * a((299, 300, 301)), x + rng.uniform(-400, 400), rng.uniform(left - 100, right + 100), left + rng.uniform(550, 650), right - rng.uniform(550, 650)))
        y2 = a((floor, floor + high, floor + rng.uniform(-10, 2 * high), y - a((199, 200, 201)), y + a((99, 101, 399, 401)), floor + a((199, 201, 249, 251)), y))
        tags = sum(1 << each for each in range(8) if rng.random() < (0.6 if not each else a((0, 0, 0.1, 0.3))))
        turned, whole = a((SIDE, -SIDE, SIDE, -SIDE, 0, rng.uniform(-3, 3))), rng.uniform(1, 30)
        state = a((2, 3, 3, 2, 3, 5))
        so_for = a((0, whole - 0.01, whole / 2, rng.uniform(0, 30)))
        time = lambda: a((0, 0, u(0, 0.2), u(0, 3)))  # noqa: E731
        air, target = a((0, 0, 1)), a((0, 1, 1, 1, 1, 1, 1))
        yield ("stands", bits(x), bits(y), bits(turned), a((bits(1 if turned > 0 else -1), bits(1), bits(-1), 0)), bits(x2), bits(y2), bits(left), bits(floor), bits(right), bits(floor + 5000), tags,
               a((0, 0, 1)), target, state, a((0, 1, 1, 2, 2)), a((2, 3)), bits(so_for), a((bits(-1), bits(whole), bits(whole), bits(whole), bits(whole))), a((0, 0, 0, 1)), time(), time(), time(),
               a((0, 0, 0, 1)), a((0, 0, 2, 3, 3, 4)), a((0, 0, 0, 1)), a((u(1, 3000), u(1, 20000))), a((0, 0, 0, 0, 0, 1)), a((0, 1, 1, 1, 2)), a((0, bits(0.1), u(0, 0.3), u(0, 900))), air, a((0, 0, 0, 1)),
               a((0, 1, 1)), a((0, 1, 1)), a((bits(0.7), bits(1), u(-1, 1), u(-1, 1))), a((0, 0, 1)), a((0, 0, 0, 1)), a((0, 0, 0, 0, 1)), a((0, 1)), a((0, 1, 1, 1, 1)), a((0, 1)), a((0, 1, 1, 2, 3)),
               bits(x + a((-1, 1)) * a((99, 101, 700))), bits(x + a((-1, 1)) * a((99, 101, 700))), a((1, 2, 2, 4)), a((bits(0.5), bits(0.96), bits(-0.96), bits(0.95), bits(-0.95), u(-1, 1))), a((bits(300), u(0, 3000), u(2000, 6000))), a((0, 0, 1)), a((0, 0, 1)))
        what = a(("may", "may", "may", "begins", "ends", "is_down", "order", "comes_down", "steps", "steps", "steps", "steps", "stage", "event", "event", "follows", "follows"))
        often = a((0.1, 0.3))
        some = lambda draw: draw() if rng.random() < often else "-"  # noqa: E731
        distance = lambda: a((0, bits(-1), u(0, 900), bits(100)))  # noqa: E731
        says = lambda: (*(some(lambda: a((0, 1))) for _ in YES_OR_NO), *(some(lambda: a((-1 & 0xFFFFFFFF, 0, 1, 2))) for _ in range(2)), some(lambda: a((-1 & 0xFFFFFFFF, 0, 7))),  # noqa: E731
                        "-" if rng.random() < 0.05 else a((bits(1), bits(1), bits(1), u(0, 1), 0, bits(-1))), *(some(distance) for _ in range(6)), some(lambda: u(0, 1)), a((1, 1, 1, 1, 1, 1, 1, 0, "-")), a((1, 1, 0, "-")))
        if what == "may":
            yield what, a([*ATTACKS, "stomp", "stomp"]), a((0, 1, 1, 2, 2)), a((0, 1, 1, 1, 1)), a((0, 0, 0, bits(-1), u(0, 3000))), a((0, 0, 0, bits(-1), u(0, 3000))), a((0, 0, 1)), u(0, 900), a((bits(1), u(1, 9000), u(9000, 90000))), a((0, 1, 2, 3, 3, 3))
        elif what in ("begins", "ends"):
            yield what, a([name for name in ATTACKS if name not in FIRE])
        elif what == "is_down":
            yield what, "landing"
        elif what == "order":
            which = [each for each in ATTACKS if rng.random() < 0.5]
            rng.shuffle(which)
            yield what, a((0, 1, 2)), *which
        elif what == "comes_down":
            yield what, a((0, u(0, 3)))
        elif what == "steps":
            yield what, bits(a((1 / 30, 1 / 30, 0, 0.2, 5))), rng.randrange(1 << 31)
        elif what == "stage":
            yield what, rng.randrange(1 << 31)
        elif what == "event":                        # without a target the original's 11 reads through null
            kind, given = a((11, 11, 11, *10 * [83], 8, 8, 8, 181, 16, *4 * [7], *3 * [25])) if target else a((181, 8, 83, 25)), says()
            if kind == 83:                           # without an action it plays the attack's own, which says which one it is
                given = (*given[:-2], a((1, 0, "-", "-")), "-")
            yield (what, kind, rng.randrange(1 << 31), *given, a((*3 * ["CurrentScenario.Hears"], "''", "-")), a((*4 * ["CAIState"], "CEntity", "CNothing", "''", "-")), int(rng.random() < 0.9), int(rng.random() < 0.8))
        else:
            yield what, a((rng.randrange(1 << 31), 0x7FFF, 0)), *says()


def with_ends(lines):
    """The same, and now and then an action of his ends."""
    rng = random.Random("ends")
    for line in lines:
        yield line
        if line[0] == "stands" and rng.random() < 0.08:
            yield ("action_ends", rng.choice((94, 94, 94, 157, 181, 95, 200)), rng.randrange(1 << 31), bits(rng.choice((1, rng.uniform(1, 9000), rng.uniform(9000, 90000)))), rng.choice((0, 1, 1, 1, 2, 3)))


def main():
    ways = Branches(uc, (0x3487B0 + 0x58, 0x3489D8), (0x348A60, 0x348B4C))    # the events 94 to 181, and which drain
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in with_ends(requests(random.Random("ridley_strikes"))):
        line = " ".join([what, *(each if isinstance(each, str) else f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        empty = host.top
        wanted = original.do(what, *given)
        if what in ("event", "follows") and asked[what] > 1000:   # by now every name is there, so what else it takes is only for the one
            host.top = empty
        before = [*before[-1:], line]
        if said != wanted:
            differs = [(one, other) for one, other in zip(wanted, said) if one != other]
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {differs[0][0] if differs else wanted}\n  ours:         {differs[0][1] if differs else said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = (*(f"{name} may {answer}" for name in ATTACKS for answer in (0, 1)), "goes first", "changes its way", "is forced up", "may walk again", "has to attackstomp", "has to attacktakeoff", "tells",
              "plays airpresetchange", "plays presetchange", "goes on", "follows 0", "follows 1", "landing is_down",
              "not before he is drained", "event 8", "event 83", "event 7 starts Action", "event 25 calls", "event 16 his state hears", "fire on foot", "fire in the air",
              *(f"event {kind}" for kind in (94, 157, 181)), *(f"script CurrentScenario.LaunchRidleyDrained{which}{side}" for which in "AB" for side in ("Left", "Right")))
    if rare := [each for each in wanted if found[each] < 40]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    ways.check(20, never=NEVER)
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
