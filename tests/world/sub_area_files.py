#!/usr/bin/env python3
"""The packs and actor files of a level's sub-areas, ours (src/game/world/sub_area_files.cpp) against the original's: what must come and what may go for
a sub-area (0x1615F8), the change (0x15FEA4), and the end of a level (0x1619AC). The original reads the sub-areas (0x1465BC), the pack sets, the packs
and the actor files itself, through its own devices, from a made-up cartridge.

"drawn": sub-areas entered one after another, while files and actor files are held from outside, with packs and files that aren't there. What isn't
ported (cutscenes, sounds, effects, the store of entities, what isn't drawn yet) is said, in its place. "real": every sub-area of the player's dump,
in the file's order and back, with the spawn points that the levels' lists have; only what comes and goes. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actor_files as actors  # noqa: E402
from actor_files import files, name_at  # noqa: E402
from device_requests import R, arg, call, name_of, out, put, text_at, uc, word  # noqa: E402
from packs import name_hash  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

GAME, SURROUNDINGS, EFFECTS, STORE, LISTS, SOUNDS, SCENE = 0x76F314, 0x76F28C, 0x76F218, 0x76F230, 0x76F270, 0x76F340, 0x76F360
VTABLES = {"plain": 0x6D538C, "swarm": 0x6DECBC, "other": 0x6CBB28, "none": 0x6D538C}
KNOWN_BY = {"other": "SPAWNPOINT", "none": "ELSE"}
STATE = 0x2C
there = {}      # the manager; the spawn points; the groups


# --- the original's side -----------------------------------------------------------------------------------------------------

def new_object(size):
    at = files.allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def boot():
    files.boot()
    for at in (SCENE, SURROUNDINGS, EFFECTS, SOUNDS, LISTS):
        put(at, new_object(0x400))
    actors.register()
    put(actors.ACTORS, call(0x184768, files.allocate(0x70)))
    game, scenario, music = new_object(0x1C00), new_object(0x600), new_object(0x48)
    put(GAME, game)
    put(game + 0x318, scenario)
    put(word(SURROUNDINGS), music)
    for at in (0, 0x18, 0x30):
        put(music + at, 0, 0, 0, 10, 0x0F01, files.ALLOCATOR)
    there.update(points={}, groups={})


def areas(name):
    at = there["manager"] = files.allocate(0x1C8)
    call(0x1A71A8, at)
    texts = files.allocate(0x20)
    uc.mem_write(texts + 0x10, b"level\0")
    put(texts, texts + 0x10)
    name_of(name, texts + 4)
    name_of(name, word(word(GAME) + 0x318) + 0xC)
    call(0x1465BC, at, texts, texts + 4)
    out[:] = ["areas 1"]                                              # it ends the level before first: "drop" has that


def stream(data):
    at = files.allocate(0x24)
    call(0x1D13D4, at)
    if data:
        bytes_at = files.allocate(len(data))
        uc.mem_write(bytes_at, data)
        call(0x1D1378, at, bytes_at, len(data), 1)
        call(0x1D1240, at, 0, 0)
    return at


def point(name, kind, told):
    part, entity, handle = new_object(0xA0), new_object(0x1C8), new_object(0xC)
    for at in (0x30, 0x34, 0x3C, 0x84, 0x8C):
        name_of("-", part + at)
    for at in (0x40, 0x54):
        call(0x1912A8, part + at, files.SCRATCH + 0x7F0)
    name_of(name, entity + 0x3C)
    put(entity + 0x60, word(word(GAME) + 0x318))
    put(part, VTABLES[kind], 0, entity)
    put(handle + 8, entity)
    there["points"][name] = part, handle, kind
    if kind != "other":
        files.slot(part, 0x24, stream(bytes.fromhex(told)))
        out.append(f"makes {name_at(part + 0x30)}")


def makes(name, actor):
    part, given = there["points"][name][0], new_object(0x34)
    name_of("CharClass", given + 4)
    told = stream(actor.encode() + b"\0")
    uc.mem_write(given + 8, bytes(uc.mem_read(told, 0x24)))
    uc.mem_write(given + 0x30, b"\1")
    out.append(f"answer {files.slot(part, 0x6C, given)}")
    out.append(f"makes {name_at(part + 0x30)}")


def group(name, *members):
    handles = files.allocate(4 * len(members) + 4)
    members = [each for each in members if each != "-"]
    for i, each in enumerate(members):
        put(handles + 4 * i, there["points"][each][1])
    its = there["groups"][name] = files.allocate(8)
    put(its, handles, len(members))


def find_group():
    return there["groups"].get(text_at(word(word(arg(1)))), 0)


def find_part():
    if text_at(word(word(arg(1)))) != "SPAWNPOINT":
        raise SystemExit("the original asks an entity for another part")
    return next((part for part, handle, kind in there["points"].values() if word(handle + 8) == arg(0) and kind != "none"), 0)


def names_at(at):
    return "".join(f" [{name_at(word(at) + 4 * i)}]" for i in range(word(at + 4)))


def show(what, *lists):
    out.append(what)
    out.extend(which + names_at(at) for which, at in zip(("actor files", "cutscenes", "packs"), lists))


def left():
    at = there["manager"]
    show("loaded", at + 0xF0, at + 0x108, at + 0x120)
    device = files.device("packs")
    for i in range(word(device + 0x1C)):
        pack = word(word(device + 0x18) + 4 * i)
        out.append(f"pack {name_at(pack + 0xC)} {actors.signed(word(pack + 4))} {actors.signed(word(pack + 0x7C))} {actors.byte(pack + 0x78)}")
    found = actors.actors()
    out.extend(f"actor {name} {word(found[name] + 0x50)}" for name in files.names if name in found)


def plan(which):
    at = there["manager"]
    state = word(at + 0x140) + STATE * int(which)
    put(files.STACK_TOP - 64, 0)
    call(0x1615F8, at, 0, state, at + 0x60, 0)
    show("go", at + 0x60, at + 0xA8, at + 0xC0)
    show("come", at + 0x78, at + 0x90, at + 0xD8)


def enter(which):
    plan(which)
    call(0x15FEA4, there["manager"], there["manager"] + 0x60)
    if any(word(there["manager"] + at + 4) for at in range(0x60, 0xF0, 0x18)):
        raise SystemExit("the original's plan isn't emptied")
    left()


def then_left(does):
    def both(*arguments):
        does(*arguments)
        left()
    return both


def use(name):
    name_of(name, files.SCRATCH + 0x400)
    call(0x1912A8, files.SCRATCH + 0x420, files.SCRATCH + 0x7F0)
    out.append(f"used {int(call(0x18451C, word(actors.ACTORS), files.SCRATCH + 0x400, files.SCRATCH + 0x420) != 0)}")


def let_go(name):
    if one := actors.actors().get(name):
        call(0x184500, word(actors.ACTORS), one)


COMMANDS = {
    "file": lambda name, data: files.cartridge.update({"rom:/" + name: ("whole", bytes.fromhex(data))}), "name": files.names.append,
    "boot": boot, "areas": areas, "point": point, "makes": makes, "group": group, "enter": enter,
    "drop": then_left(lambda: call(0x1619AC, there["manager"])), "use": then_left(use), "let_go": then_left(let_go),
    "open": then_left(lambda name: files.open_path(name, name)), "close": then_left(lambda name: name in files.held and files.slot(files.held.pop(name), 4)),
    "mount": then_left(lambda name: out.append(f"good {files.manager(0x1B2660, name)}")),
}


def said(what, i=None):
    return lambda: out.append(what if i is None else f"{what} {name_at(arg(i))}") or 0


def stored():
    listed = arg(1)
    out.append("stores" + "".join(f" {name_at(word(word(listed) + 4 * i) + 0x38) if word(word(listed) + 4 * i) else '-'}" for i in range(word(listed + 4))))
    return 0


LEFT_OUT = {
    0x14322C: said("effects"), 0x184680: said("drops", 1), 0x163048: said("loads", 1), 0x185390: said("ends", 1), 0x184980: said("forgets", 1),
    0x185488: said("ends all"), 0x163998: stored, 0x14428C: said("deletes"), 0x1511E0: said("sounds"), 0x1581D0: said("settles"),
    0x156A1C: lambda: 0, 0x13EFC8: said("drawing"),                      # ours has one name for both
    0x1802CC: lambda: 0, 0x1C5E0C: lambda: 0, 0x15103C: lambda: 0, 0x151084: lambda: 0,      # no camera; the thread's priority
    0x592094: lambda: 0, 0x34EF24: lambda: 0,                             # what animations are shared goes: shared_animations.py
    0x17F204: lambda: 0, 0x1BED4C: find_group, 0x1D9E28: find_part,
    # What else a spawn point does when it is told of the level: others that it looks for, and its state in the blackboard.
    0x59DA4C: lambda: 0, 0x1BB540: lambda: 0, 0x1C5428: lambda: 0, 0x1ED424: lambda: 0, 0x1B9B64: lambda: 0, 0x249974: lambda: 0}
for address in LEFT_OUT:
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=address, end=address)
files.CALLED.update(LEFT_OUT)


# --- the draws -----------------------------------------------------------------------------------------------------------------

def text(words):
    return words.encode() + b"\0"


def listed(items):
    return struct.pack("<I", len(items)) + b"".join(map(text, items))


def pack_of(contents):
    entries, data, at = b"", b"", 12 + 12 * len(contents)
    for name, part in contents.items():
        entries += struct.pack("<3I", name_hash(name), at + len(data), at + len(data) + len(part))
        data += part
    return struct.pack("<3I", at, len(data), len(contents)) + entries + data


def pack_sets(sets):
    def sized(words):
        return struct.pack("<I", len(words) + 1) + text(words)
    return struct.pack("<3I", 0, 0, len(sets)) + b"".join(sized(key) + struct.pack("<I", len(its)) + b"".join(map(sized, its)) for key, its in sets.items())


def told_of(actor):
    """As in a level's list: nine texts and numbers, of which only the second text is of use here."""
    return (b"group\0" + text(actor) + b"\0\0\0\0").hex()


def a_run(rng):
    actor_names, levels = [f"thing{i}" for i in range(9)], [f"packs/maps/p{i}.pkg" for i in range(7)]
    films = [f"packs/cutscenes/cutscene{i}.pkg" for i in range(3)]
    draw, sets, setups = actors.Draw(rng), {}, []
    inside = {pack: {} for pack in (*levels, *(each.replace(".pkg", "_discardables.pkg") for each in (*levels, *films)), *films)}
    for pack in inside:
        inside[pack][pack + "/thing.bin"] = rng.randbytes(8)
    for i, name in enumerate(actor_names[:-1]):                       # the last is nowhere
        needs = rng.sample(actor_names[i + 1:-1], min(rng.choice((0, 0, 1)), len(actor_names) - i - 2))
        data = draw.actor(needs)
        for pack in rng.sample(sorted(inside), 6):
            inside[pack][actors.path_of("characters", name)] = data
    some = lambda of, most: rng.sample(of, rng.randrange(most + 1))  # noqa: E731
    names = [f"area{i}" for i in range(6)]
    same = [some(actor_names, 3) for _ in range(2)]
    for area in names:
        for setup in ["Default"] + rng.choice(([], ["Other"])):
            group_name = rng.choice(("", "", "eg_one", "eg_two", "eg_none"))
            cutscenes = [f"cutscene{rng.randrange(3)}_{rng.randrange(2)}" for _ in range(rng.randrange(3))] + rng.choice(([], [], [""], ["[empty]"]))
            wanted = rng.choice((*same, *same, some(actor_names, 4))) + [""] * (rng.random() < 0.2)
            rng.shuffle(wanted)
            setups.append(text(setup) + text("look") + text("") + text("") + text(group_name) + text("") + listed([]) + listed(wanted) + listed(cutscenes) + text("") + b"\0")
            if rng.random() < 0.85:
                its = some(levels, 4) + some(films, 2) * (rng.random() < 0.6)
                rng.shuffle(its)
                sets[f"subarea_level_one_{area}_{setup}".lower()] = its
        setups.append(None)
    data, now = b"MSSA\1\0\1\0" + struct.pack("<I", len(names)), []
    left_names = iter(names)
    for one in setups:
        if one is None:
            data += text(next(left_names)) + struct.pack("<I", len(now)) + b"".join(now)
            now = []
        else:
            now.append(one)
    missing = rng.sample(sorted(inside), rng.choice((0, 1, 3)))
    yield "file", "maps/levels/level/level_one/level_one.bmssa", data.hex()
    yield "file", "system/pkg/pack_sets.bpsi", pack_sets(sets).hex()
    for pack, contents in inside.items():
        if pack not in missing:
            yield "file", pack, pack_of(contents).hex()
    yield from (("name", name) for name in actor_names)
    yield ("boot",)
    yield "areas", "level_one"
    points = [f"point{i}" for i in range(7)]
    for each in points:
        yield "point", each, rng.choice(("plain", "plain", "plain", "swarm", "other", "none")), told_of(rng.choice(("", *actor_names)))
    for name in ("eg_one", "eg_SubArea_area0", "eg_SubArea_area3"):
        yield "group", name, *(some(points, 5) or ["-"])
    holdable = [pack + "/thing.bin" for pack in inside]
    for _ in range(30):
        what = rng.random()
        if what < 0.6:
            yield "enter", str(rng.randrange(len(names)))
        elif what < 0.7:
            yield "open", rng.choice([name for name in holdable if name not in files.held] or ["nowhere"])
        elif what < 0.8:
            yield "close", rng.choice([*files.held, "nowhere"])
        elif what < 0.85:
            yield "use", rng.choice(actor_names)
        elif what < 0.9:
            yield "mount", rng.choice(sorted(inside))
        else:
            able = [name for name, (_, _, kind) in there["points"].items() if kind in ("plain", "none")]
            if able:
                yield "makes", rng.choice(able), rng.choice(actor_names)
    yield ("drop",)


def spawn_points(data):
    """Of a level's list: the entities' names and what their spawn points are told. Each has it as the first thing told, after its place."""
    at = 0
    while (at := data.find(b"SPAWNPOINT\0", at)) >= 0:
        file_end = at - 29
        name_end = data.rindex(b"\0", 0, file_end)
        name = data[data.rindex(b"\0", 0, name_end) + 1:name_end]      # maybe with the end of the number before it
        function_end = data.index(b"\0", at + 11)
        count, at, told = struct.unpack_from("<i", data, function_end + 1)[0], function_end + 5, b""
        for _ in range(count):
            kind, at = data[at], at + 4
            size = data.index(b"\0", at) + 1 - at if kind == ord("s") else 1 if kind == ord("b") else 4
            told, at = told + data[at:at + size], at + size
        yield name.decode("latin-1"), told


def members(data, name):
    """Of the group with that name, the last there is."""
    at = data.rfind(b"\0" + name.encode() + b"\0")
    if at < 0:
        return None
    count, at, found = struct.unpack_from("<I", data, at + len(name) + 2)[0], at + len(name) + 6, []
    for _ in range(count):
        end = data.index(b"\0", at)
        found.append(data[at:end].decode("latin-1"))
        at = end + 1
    return found


def of_the_dump():
    import packs
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    sets = rom.read("system/pkg/pack_sets.bpsi")
    for path in sorted(rom.files):
        if not path.endswith("_discardables.pkg"):
            continue
        pack, scenario = rom.read(path), path.split("/")[-2]
        its = {pack[start:start + 4]: pack[start:end] for _, start, end in packs.read_pack(pack) if pack[start:start + 4] in (b"MSSA", b"MSLD")}
        if b"MSSA" not in its:
            continue
        yield scenario, its[b"MSSA"], its.get(b"MSLD", b""), sets


def packs_in(sets, scenario):
    for key in re.finditer(rb"subarea_" + scenario.lower().encode() + rb"_[^\0]*\0", sets):
        count, at = struct.unpack_from("<I", sets, key.end())[0], key.end() + 4
        for _ in range(count):
            length = struct.unpack_from("<I", sets, at)[0]
            yield sets[at + 4:at + 3 + length].decode()
            at += 4 + length


def a_level(scenario, data, level_list, sets):
    yield "file", f"maps/levels/level/{scenario}/{scenario}.bmssa", data.hex()
    yield "file", "system/pkg/pack_sets.bpsi", sets.hex()
    for pack in sorted(set(packs_in(sets, scenario))):               # nothing is in them: what comes and goes is what counts
        for each in (pack, pack.replace(".pkg", "_discardables.pkg")):
            yield "file", each, pack_of({}).hex()
    yield ("boot",)
    yield "areas", scenario
    manager, wanted = there["manager"], {}
    for state in range(word(manager + 0x144)):
        area = word(word(manager + 0x140) + STATE * state)
        for name in [name_at(area + 0x1C), *(name_at(setup + 0x24) for setup in range(word(area + 4), word(area + 4) + 0x80 * word(area + 8), 0x80))]:
            wanted[name] = members(level_list, name) if name else None
    known, points = {each for its in wanted.values() for each in its or ()}, {}
    for name, told in spawn_points(level_list):
        if its_name := max((name[i:] for i in range(len(name)) if name[i:] in known), key=len, default=None):
            points[its_name] = told
            yield "point", its_name, "plain", told.hex()
    for name, its in wanted.items():
        if its is not None:
            yield "group", name, *([each for each in its if each in points] or ["-"])
    order = list(range(word(manager + 0x144)))
    for state in (*order, *reversed(order)):
        yield "enter", str(state)


def main():
    real = sys.argv[1:] == ["real"]
    rng = random.Random("sub_area_files")
    actors.classes_wanted()
    runs = (a_level(*each) for each in of_the_dump()) if real else (a_run(rng) for _ in range(12))
    lines, wanted, count = [], [], 0
    for run in runs:
        files.new()
        for command in run:
            out.clear()
            COMMANDS[command[0]](*command[1:])
            lines.append(" ".join(each or "-" for each in command))
            wanted += [(command[0], line) for line in out]
            count += 1
        lines.append("new")
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(lines) + "\n", capture_output=True, text=True)
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    ours = answer.stdout.splitlines()
    for i, ((command, theirs), line) in enumerate(zip(wanted, ours)):
        if theirs != line:
            raise SystemExit(f"line {i}, of {command}" + ("" if real else f":\n  the original: {theirs:.400}\n  ours:         {line:.400}"))
    if len(ours) != len(wanted):
        raise SystemExit(f"ours says {len(ours)} lines, not {len(wanted)}")
    kinds = {}
    for _, line in wanted:
        kind = line.split(" ")[0]
        kinds[kind] = kinds.get(kind, 0) + 1
    print(f"{sum(line.startswith('enter ') for line in lines)} sub-areas' packs and actor files come and go as in the original: " +
          ", ".join(f"{n} {kind}" for kind, n in sorted(kinds.items())))


if __name__ == "__main__":
    main()
