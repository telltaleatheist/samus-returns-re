#!/usr/bin/env python3
"""Samus pulls at what the Grapple Beam holds, ours (src/game/world/samus_grapple.cpp) against the original's: her states' step (0x6A9D88) from the moment the beam holds a point (0x36E160) on, with 0x3F8520, 0x3F8484,
0x34BC30, 0x436AC4, 0x436C10, 0x436FE8, 0x436D00, 0x437334, 0x4366C8, 0x436B24, and how it ends: 0x34B518, 0x34B740, 0x34B81C, 0x3F683C, 0x29F064, 0x29F0AC, as she dies 0x2CC310 and lives again 0x2CC600; and what the point does,
0x3A5B8C, 0x3A5964, 0x3A57E8.

Drawn points that she pulls at, of all three kinds, with drawn places, sticks, tags and stages of her action, step by step. What is started, how she moves, looks and aims, her speed, the frame's place and turn, the beam and the point are
compared bit by bit.

Stood in for in the original: the tags of actions (0x1ED38C, 0x5B342C, 0x1BECA4), what is started (0x1E1FF8), the aim's own ways to begin and end (0x2A045C, 0x29F244), effects (0x1C5C40, 0x17FF4C, 0x26A488, 0x1B7394, 0x1A058C), scripts, what
the save keeps (0x3A61D0; grapple_in_play has it), how a block goes along that she moves (0x3A66B0), and that she takes hold of an edge or steps up (0x36EAE8, 0x36E3D4), which samus_hangs has. Run by the test ledger (docs/testing.md), which sets
MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent)]
import grapple_beam as beams  # noqa: E402
from grapple_beam import bits, byte, guest, link, matrix, number, room, told, uc, word  # noqa: E402

GRAPPLES, SPINS, NOT_PULLED = 1, 2, 4
GUNS = 7                                                                                               # the class of her gun part
ACTIONS = "relaxshot", "grapplerelaxwide", "grappledragwide", "relax", "grapplerelaxwideturn", "relaxshot2drag", "fall", "another drag", "an event's"
NAMES = {0x70846C: "grapplerelaxwideturn", 0x708B8C: "relaxshot2drag", 0x708434: "grappledragwide", 0x708468: "grapplerelaxwide", 0x7082BC: "fall", 0x708B88: "relaxshot", 0x708418: "Grapple", 0x708D98: "Spin Jump",
         0x769548: "Ignore Grapple Pull", 0x708B34: "PullStage", 0x708D1C: "shot", 0x708F9C: "wide", 0x707D40: "Action", 0x749328: "dust", 0x749324: "break", 0x708428: "grapplebeam", 0x708230: "", 0x7049F8: ""}
found = collections.Counter()
now = None


def tag():
    name = guest.said(guest.arg(1))
    if guest.arg(0) == now.point_tree:
        return int(name == "Ignore Grapple Pull" and bool(now.tags & NOT_PULLED))
    return int(name == "Grapple" and bool(now.tags & GRAPPLES) or name == "Spin Jump" and bool(now.tags & SPINS))


def stage():
    if not now.tags & GRAPPLES or now.stage == 9:
        return 0
    guest.put(guest.arg(3), now.stage)
    return 1


def started():
    name, flags, seconds = guest.said(guest.arg(1)), guest.arg(2), uc.reg_read(beams.S0)
    if name == now.action and not flags & 2:
        return 0
    now.action = name
    now.out.append(f"plays {name} {bits(0.75) if number(seconds) < 0 else seconds:x} {flags:x}")
    return 1


def dust(on, ends):
    if on:
        now.dust = 1
    elif ends and now.dust:
        now.ended = 1
    uc.mem_write(now.dust_item + 0xE5, bytes([now.dust]))
    return 0


def used():
    now.used = guest.arg(2)
    guest.put(guest.arg(0) + 0x44, now.used)
    return 0


def turned():
    if guest.arg(0) == now.point_entity:
        now.point_on = guest.arg(1) & 0xFF
    return 0


HOOKS = {0x1208D4: lambda: GUNS, 0x1BEDB4: lambda: room(guest.arg(0)), 0x1ED38C: tag, 0x5B342C: stage, 0x1BECA4: lambda: int(guest.said(guest.arg(1)) in now.action), 0x1E1FF8: started, 0x2A045C: lambda: 0, 0x29F244: lambda: 0, 0x1C5C40: lambda: dust(1, 0) if guest.said(guest.arg(1)) == "dust" else 0,
         0x17FF4C: lambda: dust(guest.arg(2) & 0xFF, guest.arg(3) & 0xFF), 0x26A488: lambda: now.dust_item, 0x5A4228: lambda: 1, 0x581C04: lambda: 0, 0x1B7394: lambda: dust(0, 1), 0x1A058C: lambda: now.out.append(
             "fired break " + " ".join(f"{uc.reg_read(beams.S0 + i):x}" for i in range(7))) or 0, 0x3A61D0: used, 0x3A66B0: lambda: 0, 0x36EAE8: lambda: 0, 0x36E3D4: lambda: 0, 0x1B9B64: turned, 0x2A8AFC: lambda: now.gun, 0x5A8698: lambda: now.gun}
for each, does in HOOKS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = does
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)

FAR_BOX = b"MSCD" + bytes(4) + beams.struct.pack("<I", 1) + b"collision\0" + beams.struct.pack("<I", 1) + b"far\0\0\0GENERIC\0\1AABOX2D\0" + beams.struct.pack("<5f", 0, -3000, 0, 50, 50)


def place(at, where, angles):
    """An object's place whose angles are known, with its matrix yet to be made of them."""
    guest.put(at, *[0x3F800000 if i % 5 == 0 else 0 for i in range(16)])
    for i in range(3):
        guest.put(at + 0xC + 0x10 * i, where[i])
    guest.put(at + 0x40, *angles, *[0x3F800000] * 3, 3)


class Original(beams.Original):
    def __init__(self, kind, has_drag, used_before, at, places):
        global now
        now = beams.now = self
        self.action, self.point_tree, self.dust_item, self.point_entity, self.dust, self.ended, self.used, self.point_on = "", 0, 0, 0, 0, 0, 0, 1
        super().__init__(FAR_BOX, [bits(each) for each in (1100, 3500, 8000)], [bits(each) for each in (-10, 0, 10, 40)])
        now = beams.now = self
        self.dust_item = room(0x200)
        for where, text in NAMES.items():
            guest.new_name(where, text.encode())
        guest.put(word(0x2CD098), word(word(0x2CD09C)) + 4)       # a sound's name that is none
        guest.call(0x2CCC88, room(0xBE4))
        self.moves = moves = uc.reg_read(guest.R[0])
        guest.put(self.samus + 0x148, moves, 0, moves)
        guest.put(moves + 8, self.samus)
        guest.put(moves + 0x28C, bits(600), bits(400))
        guest.call(0x2A22B4, room(0x280))
        self.aim = uc.reg_read(guest.R[0])
        guest.put(self.samus + 0x1A8, self.aim)
        guest.put(self.aim + 8, self.samus)
        guest.put(word(self.samus + 0x15C) + 8, self.samus)
        guest.new_name(word(self.samus + 0x15C) + 0x34, b"relax")
        guest.put(self.guns + 0x6C, rows := room(0x18), 1)
        guest.put(rows, one := room(4), 1)
        guest.put(one, self.gun)
        guest.new_name(self.gun + 0x10, b"grapplebeam")
        guest.put(self.guns + 0x9C, self.gun)
        uc.mem_write(self.guns + 0xA4, b"\1")
        self.thing("point", kind, 0, 0, at, [(name, 0, 0x80, 0, *(bits(each) for each in (-50, -50, 50, 50)), *where) for name, where in zip(("GrapplePoint", "CollisionHitLeft", "CollisionHitRight"), places)])
        (self.point_entity, self.point), = self.points.items()
        guest.put(self.point + 4, link(self.point))
        guest.put(self.point + 0x44, used_before)
        self.used = used_before
        says = word(self.point + 0x28)
        guest.new_name(says + 0x38, b"another drag" if has_drag else b"")
        guest.put(self.point + 0x54, says)
        guest.put(self.point_entity + 0x11C, 0x3F800000)
        guest.put(self.point_entity + 0x15C, plays := room(0x140))
        self.point_tree = room(0x100)
        guest.put(plays + 0x30, self.point_tree)
        guest.put(self.point_entity + 0x194, room(0x40))
        self.states, self.seconds = {}, bits(1 / 30)
        uc.mem_write(moves + 0x785, b"\0")                          # as at 0x2C83E4, once she has been made
        guest.put(moves + 0x780, 1)
        guest.call(0x6A9C94, moves + 0x74C)
        self.classes[self.guns] = GUNS

    def beam_state(self, which):
        machine = self.beam + 0x2A0
        if not self.states:
            for at in range(self.beam + 0x2A0, self.beam + 0x3AC, 4):
                if word(at) >= self.beam and word(at) < self.beam + 0x3AC and word(word(at) + 8) in (1, 2, 3, 4):
                    self.states[word(word(at) + 8)] = word(at)
        assert machine
        guest.put(self.beam + 0x2B4, self.states[which])

    def do(self, what, *given):
        beam, moves, aim, self.out, frame = self.beam, self.moves, self.aim, [], None
        if what == "holds":
            self.beam_state(3)
            guest.put(beam + 0x2F0, given[0], given[0], link(self.point))
            guest.put(self.point + 0x30, link(beam))
            return []
        if what == "drops":
            self.beam_state(4)
            guest.put(beam + 0x2F8, 0)
            guest.put(self.point + 0x30, 0)
            return []
        if what == "step":
            at, angles, to, stick, speed = given[:3], given[3:6], given[6:9], given[9:11], given[11:14]
            stands, in_air, holds, self.tags, self.stage, action = given[14:]
            self.action = ACTIONS[action]
            frame = room(0x120)
            guest.put(frame, self.seconds)
            self.frame = frame
            place(self.samus + 0x64, at, angles), place(frame + 4, at, angles), place(frame + 0xB8, to, angles)
            guest.put(frame + 0x78, *[0x40000000 if i % 5 == 0 else 0 for i in range(16)])
            guest.put(self.input + 0xBA4, *stick)
            guest.put(moves + 0x128, *speed)
            uc.mem_write(moves + 0x1B0, bytes([stands]))
            uc.mem_write(moves + 0x81, bytes([in_air]))
            uc.mem_write(aim + 0x17C, bytes([holds]))
            guest.call(0x6A9D88, moves + 0x74C, frame)
        elif what == "dies":
            guest.call(0x2CC310, moves)
        elif what == "lives":
            guest.call(0x2CC600, moves)
        elif what == "event":
            uc.mem_write(aim + 0x17C, bytes([given[0]]))
            with_ = room(0x60)
            data = room(0x20)
            uc.mem_write(data, b"an event's\0" if given[1] == 1 else b"\0")
            guest.put(with_, one := room(0xC), int(given[1] > 0))
            guest.put(one, word(word(0x707D40) + 0x10), 0, ord("s"))
            guest.put(with_ + 0x44, data)
            guest.call(0x2C86B4, moves, 0x2A, with_)
        its = lambda at, *offsets: " ".join(f"{word(at + each):x}" for each in offsets)                           # noqa: E731
        state, pull = word(moves + 0x754), moves + 0x794 + 0x27C
        own = word(pull + 0x14)
        ref = word(moves + 0x794 + 0x338)
        lines = [f"moves {word(state + 8)} {word(moves + 0x780)} pulls {int(own != 0 and word(own + 8) == 3)} {byte(pull + 0x48)} {word(pull + 0x4C)} {int(ref != 0 and word(ref + 8) != 0)}",
                 f"aim {word(word(aim + 0x38) + 8) if word(aim + 0x38) else 1} {byte(aim + 0x174)}", f"beam {word(word(beam + 0x2B4) + 8)} " + its(beam, 0x2F0, 0x2F4),
                 "look " + its(moves, 0x48, 0x4C, 0x50) + "  speed ".replace("  ", " ") + its(moves, 0x128, 0x12C, 0x130)]
        if frame:
            guest.call(0x1D9014, frame + 0xB8) if not word(frame + 0xB8 + 0x58) & 1 else None
            lines.append("to " + its(frame + 0xB8, 0xC, 0x1C, 0x2C, 0x40, 0x44, 0x48) + f" turn {word(frame + 0x78):x}")
        return [*sorted(self.out, key=lambda each: each.startswith("fired")), *lines, f"point {self.point_on} {self.used - (self.used >> 31 << 32)} {int(word(self.point + 0x30) != 0)} dust {self.dust} {self.ended}"]


def main():
    rng = random.Random("samus pulls")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(line, answers=True):
        print(line, file=ours.stdin, flush=True)
        out = []
        while answers and (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    for turn in range(int(os.environ.get("TURNS", 3000))):
        kind, has_drag, before_ = rng.choice((4, 4, 4, 3, 5)), rng.randrange(2), rng.choice((0, 0, 1, 0xFFFFFFFF))
        steep = rng.random() < 0.5
        at = [bits(each) for each in (rng.uniform(-500, 500) if steep else rng.choice((1, -1)) * rng.uniform(100, 900), rng.uniform(-100, 900) if steep else rng.uniform(-30, 30), 0)]
        places = [[bits(number(at[0]) + aside), at[1], 0] for aside in (rng.uniform(-60, 60), -50, 50)]
        theirs = Original(kind, has_drag, before_, at, places)
        send(f"new {kind:x} {has_drag:x} {before_:x} " + told(f"{each:x}" for each in (*at, *sum(places, []))), answers=False)
        her, faces = [rng.uniform(-60, 60), rng.uniform(-60, 60), 0], rng.choice((1, -1))
        stands, stage, said = int(rng.random() < 0.9), 0, []
        steps = ["step", "holds"] if rng.random() < 0.5 else ["holds"]
        for i in range(rng.choice((4, 10, 16))):
            steps += ["step"] + (["event"] if rng.random() < 0.1 else []) + (["drops"] if rng.random() < 0.03 else []) + (["dies", "lives"] if rng.random() < 0.02 else [])
        grapples = 0
        for step in steps:
            given = []
            if step == "holds":
                grapples, given = 1, [bits(rng.choice((120, 349, 360, 800)))]
            elif step == "event":
                given = [rng.randrange(2), rng.choice((0, 1, 1, 2))]
            elif step == "step":
                stage = rng.choice((stage, stage, stage, 0, 1, 1, 2, 3, 9)) if rng.random() < 0.5 else stage
                her = [her[0] + rng.uniform(-30, 30), her[1] + rng.uniform(-80, 80) * (rng.random() < 0.3), 0]
                stands = stands if rng.random() < 0.95 else 1 - stands
                faces = faces if rng.random() < 0.9 else -faces
                tags = (GRAPPLES if grapples and rng.random() < 0.95 else 0) | (SPINS if rng.random() < 0.3 else 0) | (NOT_PULLED if rng.random() < 0.1 else 0)
                angles = [rng.choice((0, 0, 0.3)), faces * rng.choice((1.5707964, 1.5707964, 0.7, 0)), rng.choice((0, 0, -0.2))]
                stick = rng.choice(((0, 0), (1, 0), (-1, 0), (-0.7, 0.7), (0.7, 0.7), (0, 1), (0, -1)))
                speed = rng.choice((0, 300, -300, 900, -900, 1500, -2000)), rng.choice((0, -200, 400)), 0
                given = [bits(each) for each in (*her, *angles, her[0] + rng.uniform(-3, 3), her[1], 0, *stick, *speed)] + [stands, int(not stands or rng.random() < 0.1), rng.randrange(2), tags, stage, rng.randrange(len(ACTIONS))]
            before, said = said, theirs.do(step, *given)
            mine = send(f"{step} " + told(f"{each:x}" for each in given), answers=step not in ("holds", "drops"))
            if mine != said:
                sys.exit(f"turn {turn}, kind {kind}, {step} {[number(each) if each > 99 else each for each in given]}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            count(kind, step, before, said)
            if step == "step" and grapples and said[-6 if step == "step" else -5].startswith("moves 1"):
                grapples = 0
    ours.stdin.close()
    wanted = ("step", "event", "dies", "she begins to pull", "it comes off", "she lets go", "she falls", "dust begins", "dust ends", "the event's action", *(f"plays {each}" for each in ACTIONS[:-1]), *(f"she aims {each}" for each in (1, 2, 3)),
              *(f"it is of kind {each}" for each in (3, 4, 5)))
    for each in wanted:
        if found[each] < 10:
            sys.exit(f"hardly any time {each}: {dict(found)}")
    print(", ".join(f"{many} {what}" for what, many in found.items()))


def count(kind, step, before, said):
    found[step] += 1
    of = lambda lines, what: next((each.split() for each in lines if each.startswith(what)), ["0"] * 9)             # noqa: E731
    was, its = of(before, "moves "), of(said, "moves ")
    if was[1] != "2" and its[1] == "2":
        found["she begins to pull"] += its[4] == "1"
        found[f"it is of kind {kind}"] += 1
    if its[4] == "1":
        found[f"she aims {of(said, 'aim')[2]}"] += 1
    if was[1] == "2" and its[1] == "1" and step == "step":
        found["it comes off" if its[5] == "1" else "she lets go"] += 1
        found["she falls"] += any(each.startswith("plays fall") for each in said)
    for each in said:
        if each.startswith("plays "):
            found[each.rsplit(" ", 2)[0]] += 1
    found["the event's action"] += step == "event" and any(each.startswith("plays") for each in said)
    old, new = of(before, "point "), of(said, "point ")
    found["dust begins"] += old[5] == "0" and new[5] == "1"
    found["dust ends"] += old[6] == "0" and new[6] == "1"


if __name__ == "__main__":
    main()
