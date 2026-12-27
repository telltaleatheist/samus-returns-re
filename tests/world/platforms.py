#!/usr/bin/env python3
"""The platform that goes down under the player, ours (src/game/world/smart_object.h) against the original's (0x518CCC, vtable 0x6E04F8): it is given its states (0x518DD0), begun (0x519CF4), told what is
kept of the game (0x519A8C), stood on (0x39F754, 0x518C2C), as the player's movement tells it (0x2DD420, 0x2DD5A8), told that its usable part was found (0x519A3C), that the player is ready (0x518B84) and leaves (0x518A80), finished (0x519880) and stepped
(0x519C84, 0x6A65F8, with the states' own functions, 0x5BBA08, 0x518F9C, 0x519F64, 0x51A040), while the player stands on it, beside it, over it or isn't there, is Samus or the ball, moves or not, and its
actions play and are so far. Compared after each: the actions it starts, what it asks of its usable part, its state and time, the colors of its model, whether its dust is on, where its colliders are and
whether they go with it, for how long the player's input is off, whether Samus is asked for in place of the ball, whom its usable part belongs to, and what is kept.

Stood in for: the actions (0x1E1FF8, 0x19E888, 0x1D77CC), the usable part, the effect (0x26A488, 0x1B6054, 0x1B7394), the colliders' placing (0x5B4F3C, 0x14B368), a shape's box, the level and
the blackboard's section (0x1C5428). That the dust is born (0x581C04) isn't compared. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import NAN, S0, bits, byte, guest, room, say, uc, word  # noqa: E402

NAMES = {0x708F3C: b"USABLE", 0x708AF8: b"press", 0x708AFC: b"pressed", 0x708B98: b"release", 0x708B9C: b"released", 0x708354: b"FullBody", 0x708D48: b"SMARTOBJECT", 0x708D44: b"smartobject", 0x7049F8: b""}
ACTIONS = ("press", "pressed", "release", "released")
FINISHED = b"entity_LE_Platform_finished"
MAY, PREPARE, USE, LEAVE, BOX, NOTHING = (guest.RETURN + at for at in range(0x940, 0x9A0, 0x10))
now, found = {}, collections.Counter()


def starts():
    assert guest.arg(0) == now["animation"] and uc.reg_read(S0) == 0xBF800000 and word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) == 0 and guest.arg(3) == 0
    return say(f"play '{guest.said(guest.arg(1))}' {guest.arg(2)}", 1)


def plays():
    assert guest.arg(2) == 0 and guest.arg(0) == now["tree"]
    return int(guest.said(guest.arg(1)) in now["plays"])


def effect_on():
    if not now["dust"][0]:
        now["dust"] = [1, 0]
    return 0


def effect_ends():
    if now["dust"][0]:
        now["dust"][1] = 1
    return 0


def places():
    if byte(guest.arg(0) + 0x49) or guest.arg(1):
        now["placed"] = word(now["thing"] + 0x70)
    return 0


def smart_collider():
    x, y = (base.struct.unpack("<f", uc.mem_read(now["thing"] + at, 4))[0] for at in (0x70, 0x80))
    guest.put(now["collider"] + 0x78, bits(x - 120), bits(y - 10), bits(x + 120), bits(y + 20))
    return now["collider"]


def box():
    guest.put(guest.arg(0), 0, 0, 0, *now["box"], 0)
    return guest.arg(0)


def asks_for_samus():
    stack = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 2)
    now["change"] = f"1 {guest.arg(1)} {guest.arg(2)} {guest.arg(3)} '{guest.said(stack[0])}' {stack[1]}"
    return 0


def deaf_for():
    assert guest.arg(1) == 0
    guest.put(guest.arg(0) + 0xC2C, uc.reg_read(S0))
    uc.mem_write(guest.arg(0) + 0xC33, bytes([0 < uc.reg_read(S0) < 0x7F800000]))
    return 0


def leaves():
    return say(f"leave '{guest.text_at(word(guest.arg(2))).decode() if word(guest.arg(2)) else ''}'", 1)


for at, its in {0x1E1FF8: starts, 0x19E888: plays, 0x1D77CC: lambda: now["nodes"][guest.arg(0)], 0x1E9878: lambda: {"USABLE": now["usable"], "SMARTOBJECT": now["smart"]}[guest.said(guest.arg(1))], 0x1EB828: lambda: now["is_a"], 0x1A5654: lambda: now["player"],
                0x1C5428: lambda: now["section"], 0x1ED424: lambda: 0, 0x20A154: lambda: 1, 0x1BB540: lambda: now["other"], 0x26A488: lambda: now["effect"], 0x5A4228: lambda: 1, 0x581C04: lambda: 0,
                0x1B6054: effect_on, 0x1B7394: effect_ends, 0x5B4F3C: smart_collider, 0x14B368: places, 0x1BE018: lambda: 0, 0x1A52D8: asks_for_samus, 0x133BD8: deaf_for, 0x344918: lambda: 0, NOTHING: lambda: 0,
                MAY: lambda: now["may"], PREPARE: lambda: say("prepare"), USE: lambda: say("use", 1), LEAVE: leaves, BOX: box}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.call(0x518CCC, 0)
        self.part = uc.reg_read(guest.R[0])
        self.thing, self.other, self.player = (room(0x1C8) for _ in range(3))
        animation, self.colliders, updater, self.movement, shape, table, self.usable, self.input = (room(size) for size in (0x140, 0x50, 0x40, 0x250, 8, 0xA0, 0x204, 0xC40))
        self.players, self.animation = room(0xC), room(0x140)
        model, drawn, materials = room(0x540), room(0x100), room(12)
        now.update(animation=animation, tree=room(0x150), thing=self.thing, collider=room(0x90), other=self.other, player=0, usable=self.usable, is_a=1, smart=self.part, effect=room(0x20), section=room(0x5C), plays=set(), may=0, dust=[0, 0],
                   placed=0, change="0", box=(0, 0))
        tree = room(0x150)
        self.node, self.players_node = room(0xA0), room(0xA0)
        self.action, self.players_action = room(0xF8), room(0xF8)
        now["nodes"] = {}
        for its_tree, node, action in ((now["tree"], self.node, self.action), (tree, self.players_node, self.players_action)):
            uc.mem_write(node + 0x10, b"\1")
            guest.put(all_nodes := room(4), node)
            guest.put(named := room(4), all_nodes)
            guest.put(its_tree + 0xB4, all_nodes, 1)
            guest.put(node + 0x84, action)
            now["nodes"][its_tree] = named
        guest.put(animation + 0x30, now["tree"])
        guest.put(self.animation + 0x30, tree)
        guest.new_name(self.thing + 0x3C, b"LE_Platform")
        guest.put(self.thing + 0x15C, animation, updater)
        guest.put(self.thing + 0x194, room(0x40))
        guest.put(self.thing + 0x1A0, self.colliders)
        uc.mem_write(self.colliders + 0x49, b"\1")
        guest.put(updater + 0x30, drawn_model := room(0x100))
        guest.put(drawn_model + 0xF0, shown := room(0x2C8))
        guest.put(shown + 0x44, model)
        guest.put(model + 0x34, materials)
        self.materials = [room(0x100) for _ in range(3)]
        for i, material in enumerate(self.materials):
            guest.put(materials + 4 * i, material)
            guest.put(material, file := room(0x100))
            for which in range(3):
                guest.put(file + 0x58 + 0x10 * which, *map(bits, (0.25, 0.5, 0.75, 1)))
                guest.put(material + 0x24 + 4 * which, file + 0x58 + 0x10 * which)
        guest.put(table, *(0,) * 0x28)
        for at, its in ((0x80, PREPARE), (0x84, USE), (0x88, LEAVE), (0x8C, MAY), (0xD0, NOTHING), (0xD4, NOTHING)):
            guest.put(table + at, its)
        guest.put(self.usable, table)
        guest.put(shape, shape_table := room(0x20))
        guest.put(shape_table + 0x10, BOX)
        guest.put(collider := room(0x90), 0)
        guest.put(collider + 0x74, shape)
        guest.put(self.movement + 0x1BC, collider)
        guest.put(self.players, 0x6E6DEC, 100, self.player)
        guest.put(self.player + 0x124, self.players)
        guest.put(self.player + 0x13C, self.input)
        guest.put(self.player + 0x15C, self.animation)
        guest.put(self.part + 8, self.thing)
        guest.put(self.colliders + 8, self.thing)
        section = now["section"]
        for at, size in ((4, 0xC), (0x1C, 4)):
            guest.put(section + at, room(8 * size), 0, 8, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, section + 0x34)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def around(self, there, ball, x, y, width, height, samus, speed, may, was_found, plays_, frame, frames, repeats, seconds, time, runs, deaf, thing_x, thing_y, wait):
        now.update(player=self.player if there else 0, may=may, plays={each for i, each in enumerate(ACTIONS) if plays_ >> i & 1}, box=(width, height))
        guest.put(guest.GAME + 0xF4, self.players if ball else 0)
        guest.put(self.player + 0x70, x)
        guest.put(self.player + 0x80, y)
        guest.put(self.player + 0x148, self.movement)
        guest.put(self.player + 0x150, self.movement if samus else 0)
        guest.put(self.movement + 0x90, speed)
        uc.mem_write(self.usable + 0xC4, bytes([was_found]))
        guest.put(self.node + 0x70, frame)
        guest.put(self.action + 0xC, frames)
        uc.mem_write(self.players_action + 4, bytes([repeats]))
        guest.put(self.players_action + 0x10, seconds)
        guest.put(self.players_node + 0x6C, time)
        uc.mem_write(self.players_node + 0x10, bytes([runs]))
        uc.mem_write(self.input + 0xC33, bytes([deaf]))
        guest.put(self.thing + 0x70, thing_x)
        guest.put(self.thing + 0x80, thing_y)
        guest.put(self.part + 0x108, wait)

    def do(self, what, *given):
        base.out.clear()
        now["change"] = "0"
        guest.put(self.input + 0xC2C, 0)
        answers = ""
        if what == "around":
            self.around(*given)
        elif what == "link":
            guest.new_name(self.part + 0x70, b"other")
        elif what == "make":
            self.slot(0x2C)
        elif what == "begin":
            self.keep(given[0])
            self.slot(0x30)
        elif what == "reset":
            self.keep(given[0])
            self.slot(0x4C, guest.GAME + 0x4A8)
        elif what == "step":
            base.real(given[0])
            self.slot(0x54)
        elif what == "event":
            now["smart"] = self.part if given[1] else 0
            guest.call(0x2DD5A8, self.movement, given[0])
        elif what in ("stood", "met"):
            now["smart"] = self.part if what == "stood" or given[1] else 0
            guest.put(collider := room(0x90) if given[0] else now["collider"], 0)
            guest.new_name(collider + 0x28, b"other" if given[0] == 1 else b"smartobject")
            guest.put(collider + 8, 0 if given[0] == 2 else self.colliders)
            guest.put(collider + 0x28, word(0x708D44) if given[0] != 1 else word(collider + 0x28))
            if what == "stood":
                answers = f" {self.slot(0x84, collider, 0)}"
            else:
                guest.call(0x2DD420, self.movement, collider if given[0] < 3 else 0, 0)
        elif what == "start":
            stream = room(0x24)
            guest.call(0x1D13D4, stream)
            if given[0] != "-":
                uc.mem_write(text := room(16), given[0].encode() + b"\0")
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, stream, text, len(given[0]) + 1, 1)
            self.slot(0x88, stream)
        elif what == "ready":
            self.slot(0x94)
        elif what == "found":
            self.slot(0xAC)
        elif what == "finish":
            guest.call(0x519880, self.part)
        part, state = self.part, word(self.part + 0x144)
        lines = list(base.out)
        lines.append(f"state {word(state + 8) if state else 7} {word(part + 0x10C):x} dust {now['dust'][0]} {now['dust'][1]} follows {byte(self.colliders + 0x49)} at {now['placed']:x} deaf {word(self.input + 0xC2C):x} change {now['change']}"
                     f" linked {int(word(part + 0x94) != 0)} belongs {int(word(self.usable + 0xB4) != 0)} kept {self.kept()} uses {int(word(self.movement + 0x23C) != 0)}{answers}")
        lines.append("colors " + " ".join(f"{each:x}" for i, which in ((0, 0), (2, 1)) for each in guest.words(word(self.materials[i] + 0x24 + 4 * which), 4)))
        return lines

    def keep(self, value):
        section = now["section"]
        guest.put(section + 8, 0)
        guest.call(0x1D13D4, section + 0x34)
        if value < 2:
            uc.mem_write(at := room(4), bytes([value]))
            guest.put(word(section + 4), guest.hash_of(FINISHED), word(section + 0x4C), ord("b"))
            guest.put(section + 8, 1)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, section + 0x34, at, 1, 1)

    def kept(self):
        at, count = guest.words(now["section"] + 4, 2)
        if not count:
            return "-"
        assert count == 1 and word(at) == guest.hash_of(FINISHED) and word(at + 8) & 0xFF == ord("b")
        guest.call(0x1D1240, now["section"] + 0x34, word(at + 4), 0)
        guest.call(0x1D1230, now["section"] + 0x34, value := room(4), 1)
        return byte(value)


def an_around(rng):
    a = rng.choice
    x, y = a((0, 0, 1000, -9350)), a((0, 1895))
    width, height = a((80, 80, 100, 0)), a((150, 150, 90))
    half = width / 2
    edge = 120 + half * 0.9
    over = y + 5 + height / 2 + 15
    beside = a((0, 0, 0, 0, 0, 40, -100, edge - 0.5, edge + 0.5, -edge + 0.5, -edge - 0.5, 400))
    off = a((0, 0, 0, 0, 0, 49, 49.5, 50, -49.75, -50, 200))
    playing = a((0, 1, 1, 2, 2, 2, 4, 8, rng.randrange(16)))
    frames = a((20, 20, 30, 1, 0))
    return ("around", int(rng.random() < 0.95), int(rng.random() < 0.15), bits(x + beside), bits(over + off), bits(width), bits(height), a((1, 1, 1, 0)), a((0, 0, 0, bits(0.001), bits(-0.001), bits(0.0011), bits(-300), NAN)),
            a((1, 1, 1, 0)), a((1, 1, 1, 0)), playing, rng.randrange(frames + 1), frames, a((1, 1, 1, 0, 2)), a((bits(0.5), bits(1), 0)), a((0, bits(0.25))), a((1, 1, 1, 0)), a((0, 0, 1)), bits(x), bits(y),
            a((bits(0.3),) * 5 + (0, bits(-1), NAN)))


def requests(rng):
    a = rng.choice
    linked = rng.random() < 0.9
    if linked:
        yield ("link",)
    yield an_around(rng)
    yield ("make",)
    yield "begin", a((0, 0, 0, 2, 2, 1))
    for _ in range(rng.randrange(15, 35)):
        what = a(("around",) * 5 + ("step",) * 10 + ("stood",) * 2 + ("met",) * 2 + ("event", "start", "ready", "found", "reset", "finish"))
        if what == "around":
            yield an_around(rng)
        elif what == "step":
            yield what, a((bits(1 / 30), bits(1 / 30), bits(0.1), bits(0.3), bits(1), 0, NAN))
        elif what == "stood":
            yield what, a((0, 0, 0, 1, 2))
        elif what == "met":
            yield what, a((0, 0, 0, 1, 2, 3)), a((1, 1, 1, 0))
        elif what == "event":
            yield what, a((33, 33, 37, 4)), a((1, 1, 1, 0))
        elif what == "start":
            yield what, a(("-", "", "s020"))
        elif what == "reset":
            yield what, a((0, 1, 2))
        elif what != "finish" or rng.random() < 0.2:
            yield (what,)


def main():
    rng = random.Random("platforms")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1200):
        theirs, asked = Original(), []
        wanted, got = theirs.do("nothing"), send("new")
        for line in requests(rng):
            if wanted != got:
                break
            asked.append(line)
            before = wanted
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if before[-2].split()[1] != (state := wanted[-2].split()[1]):
                found[f"state {state}"] += 1
            found.update(" ".join(each.split()[:2]) for each in wanted[:-2])
            found["another color"] += before[-1] != wanted[-1]
            found["Samus asked for"] += "change 1" in wanted[-2]
            found["input off"] += "deaf 0" not in wanted[-2]
        if wanted != got:
            raise SystemExit(f"request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in (*(f"state {i}" for i in range(1, 7)), *(f"play '{each}'" for each in ACTIONS), "prepare", "use", "leave ''", "leave 's020'", "another color", "Samus asked for", "input off"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
