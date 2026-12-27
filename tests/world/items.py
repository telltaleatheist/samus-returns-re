#!/usr/bin/env python3
"""The part of an item that the player takes, ours (src/game/world/pickable_component.h) against the original's (0x3ADD68, vtable 0x6D7498, over 0x347630): what an actor file gives it (0x3AD090, 0x3ADBB0),
which name it is kept under (0x3ACE04), how it comes into a level and leaves it (0x3AD4AC, 0x3AD860, 0x59DC24), what it does as the player is reset (0x3AD58C), its step (0x3AD968, 0x347248, with the two boxes
of 0x5927BC), how it is taken (0x3AC5DC, 0x3ACFDC, 0x346D18) and given (0x3AC77C), and what its functions answer (0x3ADA34, 0x347510); and the life part of the sphere around an ability (0x39C338): how a hit
breaks it (0x39BF60), and that it isn't there once she has what is in it (0x39C298, 0x3AD8A8). In place of the item's own a suit's part (0x6D7538: 0x3ADF48,
0x3AE070) or the Spring Ball's (0x6DD554: 0x41A930) is made in some runs. The player's and the item's places are drawn anew before a step, in, out of and at the border of each other's
box, NaN among them. Compared after each: which scripts are called, what the entity is told, all that the part keeps, what she has among her items and in one of her parts, and what the blackboard has.

Stood in for: her items (0x27109C, 0x1C895C, 0x1A9FE0, 0x368F00), the values of one of her parts (0x5A4CDC, 0x276F38), scripts (0x20F0F0, 0x203D84, 0x18406C), the blackboard's sections (0x1C5428, 0x6A5A4C, 0x1DB19C), the
checkpoint (0x1802E0; the names it is asked for), the entity's turning, showing, placing and going (0x1B9B64, 0x1D6480, 0x1D73E0, 0x1D71EC), the effects (0x1A058C), and the fades (0x14369C, 0x15C8F8; what they are asked for is compared). Not compared: its color as it
fades, the block before a hidden one, its sound, the messages, the menu's and the map's part (docs/items.md). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import NAN, S0, bits, byte, guest, room, say, uc, word  # noqa: E402

NAMES = {0x74E418: b"SpringBallPosition", 0x7079C0: b"_unveiled", 0x707C38: b"_PROGRESS", 0x70839C: b"GAME", 0x7083A0: b"GAME_PROGRESS", 0x708A88: b"PICKABLE", 0x7083CC: b"GetInventoryItemID", 0x7083C8: b"GetInventoryItemAmount",
         0x7087F0: b"LivingTime", 0x708230: b""}
ITEMS = ("ITEM_A", "ITEM_B")
TABLES = {"suit": 0x6D7538, "ball": 0x6DD554}
STREAM = 0x6E6E84                                       # the table of a stream over memory
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]   # noqa: E731
now, found = {}, collections.Counter()


def script(name, *texts):
    found[f"script {name}"] += 1
    return say(" ".join(("script", name, *texts)), 1)


def calls_any():
    name = guest.text_at(guest.arg(0)).decode()
    return script(name, *([guest.text_at(guest.arg(2)).decode()] if guest.text_at(guest.arg(1)) else []))


def turns():
    at, on = guest.arg(0), guest.arg(1)
    if byte(at + 0x1C4) != on:
        uc.mem_write(at + 0x1C4, bytes([on]))
        say("on" if on else "off")
    return 0


def goes():
    uc.mem_write(guest.arg(0) + 0x40, b"\1")
    return 0


def places():
    for i, at in enumerate((0x70, 0x80, 0x90)):
        guest.put(guest.arg(0) + at, word(guest.arg(1) + 4 * i))
    return 0


def amount():
    return base.real(now["items"].get(guest.said(guest.arg(1)), 0))


def set_amount():
    now["items"][next(each for each in ITEMS if guest.hash_of(each.encode()) == guest.arg(1))] = uc.reg_read(S0)
    found["item given"] += 1
    return 0


def has():
    return int(real(now["items"].get(guest.said(guest.arg(1)), 0)) > 0)


def value_of():
    guest.put(guest.arg(2), now["values"][guest.text_at(guest.arg(1)).decode()])
    return 1


def set_value():
    now["values"][guest.text_at(guest.arg(1)).decode()] = uc.reg_read(S0)
    found["value given"] += 1
    return 0


def section():
    asked = word(guest.arg(1))
    its = now["board"][guest.SECTION_ID if asked == guest.hash_of(b"") else asked]      # the level's, which has no name here
    at = room(0x5C)
    guest.put(at + 4, room(12 * len(its) + 4), len(its))
    data = b"".join(value if isinstance(value, bytes) else struct.pack("<I", value) for value in ((struct.pack("<3I", *v) if k == "v" else v[0] if isinstance(v, tuple) else v) for k, v in its.values()))
    uc.mem_write(kept := room(len(data) + 4), data)
    guest.put(at + 0x34, STREAM)
    guest.put(at + 0x34 + 0x14, kept, len(data))
    where = 0
    for i, (key, (kind, _)) in enumerate(its.items()):
        guest.put(word(at + 4) + 12 * i, key, where, ord(kind))
        where += 12 if kind == "v" else 4
    return at


def set_count():
    now["board"][word(guest.arg(1))][guest.arg(2)] = ("i", word(guest.arg(3)))
    return 0


def set_flag():
    now["board"][word(guest.arg(1))][word(word(guest.arg(2)) + 0x10)] = ("b", byte(guest.arg(3)))
    return 0


def keeps():
    now["checkpoint"] = guest.text_at(word(guest.arg(1))).decode()
    assert not guest.text_at(word(guest.arg(2)))
    found["checkpoint"] += 1
    return 1


def part_of():
    return {"PART": now["part"], "PICKABLE": now["item"]}.get(guest.said(guest.arg(1)), 0)


for at, its in {0x1A5654: lambda: now["there"], 0x1C895C: amount, 0x1A9FE0: set_amount, 0x368BB0: None, 0x368F00: has, 0x1E9878: part_of, 0x1EB828: lambda: 1, 0x5A4CDC: value_of, 0x276F38: set_value,
                0x20F0F0: lambda: script(guest.text_at(guest.arg(1)).decode()), 0x18406C: calls_any,
                0x203D84: lambda: script(guest.text_at(guest.arg(1)).decode(), guest.text_at(guest.arg(3)).decode()), 0x270C60: lambda: 0, 0x1A4D30: lambda: 0, 0x48EA6C: lambda: 0, 0x48EA78: lambda: 0,
                0x495264: lambda: 0, 0x49A388: lambda: 0, 0x1F5AEC: lambda: 0, 0x1AE614: lambda: 0, 0x1CEE98: lambda: 0, 0x270C3C: lambda: now["level"], 0x1C5428: section, 0x6A5A4C: set_count,
                0x1DB19C: set_flag, 0x1802E0: keeps, 0x1B9B64: turns, 0x1D6480: lambda: say(f"seen {guest.arg(1)}"), 0x1D73E0: places, 0x1D71EC: goes, 0x20A154: lambda: now["group"],
                0x1ED424: lambda: guest.SECTION_ID, 0x346EB8: lambda: 0, 0x346F48: lambda: 0, 0x1A058C: lambda: 0, 0x1A3BEC: lambda: 0}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    if its:
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def fades_out():
    now["fade"] = [1, round(real(uc.reg_read(S0)) * 1000), word(guest.arg(1)), 0, bits(0.26) if real(uc.reg_read(S0 + 1)) > 0.249 else uc.reg_read(S0 + 1)]
    now["fade in"] = [0] * 7
    if guest.arg(2) and now["there"] and word(now["there"] + 0x13C):
        now["deaf"] = bits(real(uc.reg_read(S0)) - real(0x3D088889))
        uc.mem_write(word(now["there"] + 0x13C) + 0xC33, b"\1")
    found["fade"] += 1
    return 0


def fades_in():
    now["fade in"] = [1, *(uc.reg_read(S0 + i) for i in range(3)), *(word(guest.arg(1) + 4 * i) for i in range(3))]
    return 0


for at, its in {0x14369C: fades_out, 0x15C8F8: fades_in, 0x27109C: lambda: word(now["there"] + 0x18C) if now["there"] else 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def one_added():                                       # what add() begins with: the amount there is, or null
    value = room(4)
    guest.put(value, now["items"][next(each for each in ITEMS if guest.hash_of(each.encode()) == word(word(guest.arg(1)) + 0x10))])
    return value


guest.CALLED[0x1AAC10] = one_added
guest.HOOKS[0x1AAC10] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1AAC10, end=0x1AAC10)


def string(at, text):
    kept = room(len(text) + 1)
    uc.mem_write(kept, text + b"\0")
    guest.put(at, kept, len(text), 0, 0, guest.hash_of(text))


def handle(entity):
    guest.put(at := room(0xC), 0x6E6DEC, 100, entity)
    return at


class Original:
    def __init__(self, kind):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(0x74E244, guest.hash_of(b""))
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, 0)
        self.part, self.sphere = room(0xDC), room(0xD0)
        guest.call(0x3ADD68, self.part)
        if kind != "item":
            guest.put(self.part, TABLES[kind])
        guest.call(0x39C338, self.sphere)
        self.it, self.player, self.ball, self.input, self.script, group, level = room(0x1C8), room(0x1C8), room(0x1C8), room(0xC40), room(0x80), room(0x300), room(0x140)
        now.update(there=0, items=dict.fromkeys(ITEMS, 0), values=dict.fromkeys(ITEMS, 0), board={guest.SECTION_ID: {}, guest.hash_of(b"GAME"): {}, guest.hash_of(b"GAME_PROGRESS"): {}}, checkpoint="-",
                   part=room(8), item=self.part, group=group, level=level, deaf=0)
        now.update({"fade": [0] * 5, "fade in": [0] * 7})
        self.group = group
        guest.put(group + 0x2B0, guest.ALLOCATOR)
        guest.put(level + 0x134, scenario := room(0x10))
        guest.new_name(scenario + 8, b"lv")
        for entity, name in ((self.it, b"it"), (self.player, b"Samus"), (self.ball, b"ball")):
            guest.new_name(entity + 0x3C, name)
            for i in range(4):
                guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
            uc.mem_write(entity + 0x1C4, b"\1")
        guest.put(self.it + 0x60, group)
        guest.put(self.player + 0x18C, room(8))
        guest.put(self.ball + 0xF4, bits(-1))
        string(self.script + 0x5C, b"S")
        guest.put(self.part + 8, self.it)
        guest.put(self.part + 0x28, room(0x40))
        guest.put(self.sphere + 8, self.ball)

    def stream(self, data):
        at = room(0x24)
        guest.call(0x1D13D4, at)
        guest.put(at + 0xC, 0)
        uc.mem_write(kept := room(len(data) + 4), data)
        guest.put(at + 0x14, kept, len(data))
        return at

    def slot(self, part, offset, *arguments):
        guest.call(word(word(part) + offset), part, *arguments)
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        base.out.clear()
        part = self.part
        if what == "settings":
            guest.call(0x3AD090, part, self.stream(bytes.fromhex(given[0])))
        elif what == "begin":
            self.slot(part, 0x2C)
            uc.mem_write(part + 0xB8, bytes([given[0]]))
            guest.call(0x3AD4AC, part, self.group)
        elif what == "left":
            guest.call(0x3AD860, part, self.group)
            guest.call(0x3AD4AC, part, self.group)
        elif what == "waits":
            guest.put(part + 0xB4, given[0])
        elif what == "player":
            now["there"] = self.player if given[0] else 0
            guest.put(self.player + 0x13C, self.input if given[1] else 0)
            uc.mem_write(self.input + 0xC33, bytes([given[2]]))
            guest.put(self.it + 0x140, self.script if given[3] else 0)
        elif what == "places":
            for entity, its in ((self.it, given[:7]), (self.player, given[7:])):
                for at, value in zip((0x70, 0x80, 0x90, 0xCC, 0xD0, 0xD4, 0xD8), its):
                    guest.put(entity + at, value)
        elif what == "has":
            now["items"], now["values"] = dict(zip(ITEMS, given[:2])), dict(zip(ITEMS, given[2:]))
        elif what == "board":
            level, game, progress = now["board"].values()
            for each in (level, game, progress):
                each.clear()
            for name, value in ((b"entity_it_enabled", given[0]), (b"it_unveiled", given[1])):
                if value < 2:
                    level[guest.hash_of(name)] = ("b", value)
            for each, value in ((game, given[2]), (progress, given[3])):
                if value != 0xFFFFFFFF:
                    each[guest.hash_of(b"lv_PROGRESS")] = ("i", value)
        elif what == "lies":
            now["board"][guest.SECTION_ID].update({guest.hash_of(b"SpringBallPosition"): (given[0], given[1:])})
        elif what == "ends":
            self.slot(part, 0x98)
            say(f"answer {uc.reg_read(guest.R[0])}")
        elif what == "reset":
            self.slot(part, 0x4C, guest.GAME + 0x4A8)
        elif what == "step":
            base.real(given[0])
            self.slot(part, 0x54)
        elif what == "taken":
            self.slot(part, 0x88, self.player)
        elif what == "renew":
            self.slot(part, 0x34)
        elif what == "call":
            name, from_file, value = given
            call = room(0x40)
            data = struct.pack("<I", value) if from_file else b""
            guest.call(0x1D13D4, call + 8)
            uc.mem_write(kept := room(0x100), data)
            guest.put(call + 8 + 0x14, kept, len(data))
            guest.new_name(call + 4, name.encode())
            uc.mem_write(call + 0x30, bytes([from_file]))
            guest.call(0x3ADA34, part, call)
            line = f"answer {uc.reg_read(guest.R[0])}"
            if not from_file:
                line += "".join(f" {each:02x}" for each in uc.mem_read(word(call + 8 + 0x14), word(call + 8 + 0x18)))
            say(line)
        elif what == "holds":
            guest.put(self.sphere + 0xC8, handle(self.it) if given[0] else 0)
        elif what == "sphere":
            guest.call(0x39C298, self.sphere, guest.GAME + 0x4A8)
        elif what == "breaks":
            for at in (0x70, 0x80, 0x90):
                guest.put(self.ball + at, word(self.player + at))
            guest.put(self.ball + 0xF4, given[0])
            guest.put(self.ball + 0x140, self.script if given[1] else 0)
            guest.call(0x39BF60, self.sphere, room(0x80))
            say(f"answer {uc.reg_read(guest.R[0])}")
        return list(base.out) + self.show()

    def show(self):
        part, it, ball = self.part, self.it, self.ball
        name = lambda at: f"{word(word(at) + 0x10):x}"                                                          # noqa: E731
        lines = [f"item {name(part + 0x58)} amount {word(part + 0x5C):x} custom {word(part + 0x60):x} kind {word(part + 0x64)} other {name(part + 0x68)} part {name(part + 0x6C)} ability {byte(part + 0x98)} "
                 f"{byte(part + 0xB0)} living {word(part + 0x38):x} kept {name(part + 0xCC)} marks {byte(part + 0xD4)} message {byte(part + 0xD5)} taken {byte(part + 0xC8)} given {byte(part + 0xD6)} "
                 f"for {word(part + 0xD8):x}",
                 "has " + " ".join(f"{now[each][item]:x}" for each in ("items", "values") for item in ITEMS) + f" on {byte(it + 0x1C4)} going {byte(it + 0x40)} hidden {word(self.group + 0x2A4)} "
                 f"sphere {int(word(self.sphere + 0xC8) != 0)} {byte(ball + 0x1C4)} {word(ball + 0xF4):x} at " + " ".join(f"{word(it + at):x}" for at in (0x70, 0x80, 0x90))]
        level, game, progress = now["board"].values()
        kept = [level.get(guest.hash_of(each)) for each in (b"entity_it_enabled", b"it_unveiled")] + [each.get(guest.hash_of(b"lv_PROGRESS")) for each in (game, progress)]
        lines.append("board " + " ".join("-" if each is None else str(struct.unpack("<i", struct.pack("<I", each[1]))[0]) for each in kept) + f" checkpoint {now['checkpoint']}")
        lines.append("fade " + " ".join(f"{each:x}" for each in (*now["fade"], *now["fade in"], now["deaf"])))
        now["checkpoint"] = "-"
        return lines


def text(value):
    return value.encode() + b"\0"


def settings(rng):
    a = rng.choice
    amounts = (bits(1), bits(1), bits(3), bits(100), bits(-5), bits(1e-8), 0x34000000, 0x34000001, 0, 0x80000000, NAN)
    part = a(("", "", "", "PART", "PART", "NONE"))
    data = text(a((*ITEMS, "ITEM_A", "ITEM_A", *([] if part else [""])))) + struct.pack("<II", a(amounts), a((0, bits(-1), bits(-1), bits(-1), bits(2), bits(0.5), NAN)))
    data += text(a(("", "Tank", "Tank", "Full", "Full", "Custom", "tank"))) + text(a(ITEMS)) + text(part) + text(a(("#A Beam", "#B"))) + text(a(("", "F.G"))) + bytes([a((0, 0, 1))])
    extra = [bytes([a((0, 0, 1))]), bytes([a((0, 1))]), text(a(("", "x"))), struct.pack("<I", a((bits(2), bits(-2))))]
    return data + b"".join(extra[:rng.randrange(5)])


def a_place(rng):
    a = rng.choice
    size = lambda: a((bits(100), bits(100), bits(33.3), 0))                                                # noqa: E731
    its, hers = ([a((0, bits(1000))), a((0, bits(-1))), 0, size(), size(), size(), a((0, bits(50)))] for _ in range(2))
    hers[:3] = its[:3]
    if rng.random() < 0.5:
        axis = rng.randrange(3)
        reach = (real(its[3 + axis]) + real(hers[3 + axis])) / 2
        offset = real(hers[6]) - real(its[6]) if axis == 1 else 0
        hers[axis] = a((bits(real(its[axis]) + reach - offset), bits(real(its[axis]) - reach - offset), bits(real(its[axis]) + reach + 1), bits(real(its[axis]) + 1000), NAN))
    return "places", *its, *hers


SECONDS = (bits(1 / 30), bits(1 / 30), bits(0.25), bits(1), 0, NAN)


def requests(rng, kind):
    a = rng.choice
    amount = lambda: a((0, 0, bits(-5), bits(24), bits(99), bits(0.5), NAN))                               # noqa: E731
    flag, count = lambda: a((0, 1, 2, 2)), lambda: a((0xFFFFFFFF, 0, 3, 3, 7, 0xFFFFFFFE))                  # noqa: E731
    lies = a("vvvvf")                                   # a name's kind stays
    yield "settings", settings(rng).hex()
    yield "player", 1, 1, 0, 1
    yield "has", amount(), amount(), amount(), amount()
    yield "begin", a((0, 0, 1, 3))
    yield a_place(rng)
    for _ in range(rng.randrange(6, 16)):
        what = "ends" if kind == "suit" and rng.random() < 0.1 else "lies" if kind == "ball" and rng.random() < 0.15 else a(("player", "has", "board", "places", "places", "step", "step", "step", "step", "step", "reset", "reset", "taken", "renew", "left", "call", "waits", "holds", "holds", "sphere", "breaks"))
        if what == "player":
            yield what, a((1, 1, 1, 0)), a((1, 1, 0)), a((0, 0, 0, 1)), a((1, 1, 0))
        elif what == "has":
            yield what, amount(), amount(), amount(), amount()
        elif what == "board":
            yield what, flag(), flag(), count(), count()
        elif what == "places":
            yield a_place(rng)
        elif what == "step":
            yield what, a(SECONDS)
        elif what == "waits":
            yield what, a((0, 0, bits(0.5), bits(-1), NAN))
        elif what == "call":
            from_file = a((0, 1))
            yield what, a(("LivingTime",) if from_file else ("GetInventoryItemID", "GetInventoryItemAmount")), from_file, a((bits(3), bits(-1)))
        elif what == "holds":
            yield what, a((1, 1, 0))
        elif what == "lies":
            yield what, lies, *(a((0, bits(-2000), bits(431.5))) for _ in range(3))
            yield ("reset",)
        elif what == "breaks":
            yield what, a((bits(-1), bits(-1), 0, bits(5))), a((1, 1, 0))
        else:
            yield (what,)


def main():
    rng = random.Random("items")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(3000):
        kind = rng.choice(("item", "item", "suit", "ball"))
        theirs, asked = Original(kind), []
        wanted, got = theirs.do("nothing"), send("new", kind)
        for line in requests(rng, kind):
            if wanted != got:
                break
            if line[0] in ("taken", "sphere", "step") and not now["there"]:
                if line[0] == "taken" or byte(theirs.part + 0xC8):
                    continue                           # the original reads through null
            if line[0] == "sphere" and not word(theirs.sphere + 0xC8):
                continue                               # the same
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each for each in wanted[:-4] if each.split()[0] in ("on", "off", "seen", "answer") and len(each.split()) < 3)
            found["is gone"] += byte(theirs.it + 0x40)
        if wanted != got:
            raise SystemExit(f"request {count} of the {kind}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in ("script OnPickedUp", "script CurrentScenario.OnPickedUp", "script guicallbacks.OnPlayerReinit", "script F.G", "script OnOpen", "item given", "value given", "checkpoint", "on", "off", "seen 0", "answer 0",
                 "answer 1", "is gone", "fade", "answer 1"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
