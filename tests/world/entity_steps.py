#!/usr/bin/env python3
"""Everyone's step (0x26DBD4) and the scenario's groups (0x1789EC, 0x178C28, and 0x1795A4 and 0x1798B4 for all but what another has too), ours (src/game/world/entity_lists.h, scenario_entities.h)
against the original's: which part steps when and by how much, and who steps after what a part does in the middle of it. In their step parts have
entities added, taken out, deleted, put in the scenario and out of it, turned on and off, and have other parts enabled.

Without an argument: entities of drawn actor files. With "real": of the player's dump's actor files. The lists and the parts are as in
entity_lists.py. Of a model or a billboard the test says whether it is in view. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
from pathlib import Path
import random
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_lists as lists  # noqa: E402
from entities import GAME, PARTS, R, arm, byte, call, files, hexed, name_at, out, put, uc, word  # noqa: E402

SPEED, STORE, SUB_AREAS, CUTSCENES, MODEL, BILLBOARD, CAMERA = 0x70EBF8, 0x76F270, 0x76F240, 0x76F320, 0x160, 0x164, 0x174
made, plans, scene = lists.entities_made, {}, {}
show_lists = lists.show


def ready():
    lists.ready()
    plans.clear()
    scene.clear()
    for pointer in (0x76F228, 0x76F2E0, CUTSCENES):
        put(pointer, files.allocate(0x1000))
        uc.mem_write(word(pointer), bytes(0x1000))
    put(STORE, files.allocate(0x30))               # of entities made ahead: none
    call(0x163ACC, word(STORE))
    put(SPEED, 0x3F800000)


def left_out(answer):
    def leave(*_):
        uc.reg_write(R[0], answer)
        entities.return_now()
    return leave


def billboard_hidden(*_):
    uc.reg_write(R[0], byte(uc.reg_read(R[0]) + 0xEC))
    entities.return_now()


def ear_placed(*_):
    out.append("ear")
    entities.return_now()


def on_delete(*_):
    made[made.index(uc.reg_read(R[0]))] = 0


# The player's kept timers, the player exchanged, where the ear is, who forgets an entity, its sounds, and whether one without a model is in view.
for at, answer in {0x254300: 0, 0x1E12AC: 0, 0x2EA6D8: 1, 0x162928: 0, 0x180B24: 0, 0x19B834: 0, 0x1BE718: 1}.items():
    uc.hook_add(entities.UC_HOOK_CODE, left_out(answer), begin=at, end=at)
uc.hook_add(entities.UC_HOOK_CODE, billboard_hidden, begin=0x1BBDF0, end=0x1BBDF0)
uc.hook_add(entities.UC_HOOK_CODE, ear_placed, begin=0x1B2090, end=0x1B2090)
uc.hook_add(entities.UC_HOOK_CODE, on_delete, begin=0x14456C, end=0x14456C)


def parts_of(entity):
    return [word(word(entity + PARTS) + 4 * i) for i in range(word(entity + PARTS + 4))]


def show():
    show_lists()
    if not scene:
        return
    game, at = word(GAME), scene["at"]
    inside = "".join("".join(f" {lists.index(e)}" for e in lists.nodes(at + chain + 8)) + " |" for chain in (0xE8, 0x128, 0x168))
    going = "".join(f" {lists.index(e)}" for e in lists.nodes(game + 0x19C))
    groups = "".join(" |" + "".join(f" {lists.index(word(word(group) + 4 * i))}" for i in range(word(group + 4))) for group in range(game + 0x58, game + 0xB8, 0x18))
    player = word(game + 0xFC)
    out.append(f"scenario{inside} going{going}{groups} turn {word(game + 0xD0)} player {lists.index(word(player + 8)) if player else -1}")
    for e in made:
        if e:
            own = "".join(f" {byte(p + 0x18)}:{word(p + 0x14):08x}:{word(p + 0x1C):08x}" for p in parts_of(e))
            out.append(f"one {lists.index(e)} {byte(e + 0x40)} {byte(e + 0x1C4)} {int(word(e + 0x60) == at)} {byte(e + 0x1C5)} {byte(e + 0x1C7)}{hexed(e + 0xEC, 1)}"
                       f"{hexed(e + 0xF4, 1)} {word(e + 0x1BC)} {word(e + 0x1C0)}{own}")


lists.show = show


def handle(entity):
    """What it shares with its handles, held once more than there are."""
    if not word(entity + 0x124):
        put(entity + 0x124, files.allocate(12))
        put(word(entity + 0x124), 0x6E6DEC, 1, entity)
    put(word(entity + 0x124) + 4, word(word(entity + 0x124) + 4) + 1)
    return word(entity + 0x124)


def scenario():
    game, at = word(GAME), files.allocate(0x600)
    uc.mem_write(at, bytes(0x600))
    for chain in (0xE8, 0x128, 0x168):
        put(at + chain + 0x10, files.ALLOCATOR, 0x13)
    put(at + 0x70, 0, 0, 0, 10, 1, files.ALLOCATOR)
    uc.mem_write(at + 0x8C, b"\1")
    put(at + 0x384, files.allocate(4), 0, 1)       # the groups, all in one chain
    put(word(at + 0x384), 0)
    put(game + 0x318, at)
    call(0x125844, game + 0x34, 0, 4)              # the enemies' groups
    put(game + 0x280, files.allocate(0x100))
    scene.update(at=at)


def handles(numbers):
    given = files.allocate(4 * len(numbers) + 4)
    put(given, *(handle(made[int(i)]) for i in numbers), 0)
    return given, len(numbers)


def actors(_, *numbers):
    put(scene["at"] + 0x514, *handles(numbers))


def group_of(name, *numbers):
    node, first = files.allocate(0x28), word(scene["at"] + 0x384)
    put(node, 0, *handles(numbers), len(numbers), 0, 0, files.ALLOCATOR, 0, 0, word(first))
    files.name_of(name, node)
    put(first, node)
    put(scene["at"] + 0x388, word(scene["at"] + 0x388) + 1)


def doing(what, which, more="0"):
    """The original's function for what a part does or the test has done, and its arguments."""
    entity, game, more = made[int(which)], word(GAME), int(more)
    if not entity:
        return None
    if what == "enable":
        return 0x5E3CE4, parts_of(entity)[more // 2], more % 2
    if what == "turn":
        return 0x1B9B64, entity, more
    return {"add": (0x1C5CE8, game, entity), "remove": (0x1A4D48, game, entity), "delete_later": (0x18002C, game, entity), "scenario_add": (0x1D7F6C, scene["at"], entity),
            "scenario_remove": (0x157370, scene["at"], entity), "scenario_later": (0x19D528, scene["at"], entity)}[what]


def in_step(part, delta):
    """Goes on in what the part does, which then returns to the entity's step."""
    if plans.get(part):
        what = doing(*plans[part].pop(0))
        put(part + 0x20, delta)                    # what CComponent's own step does
        uc.mem_write(part + 0x25, b"\0")
        if not what:
            entities.return_now()
            return
        for register, value in zip(R, what[1:]):
            uc.reg_write(register, value)
        uc.reg_write(files.PC, what[0])


entities.state["in_step"] = in_step


def act(*what):
    if doing(*what):
        call(*doing(*what))
    show()


def turn_group(name, on):
    out.append(f"done {call(0x1789EC if on == '1' else 0x178C28, scene['at'], files.name_of(name, files.SCRATCH + 0x740))}")
    show()


def turn_but(name, on, staying, spawns):
    """All of a group but what another has too, in a faded crossing also what makes creatures."""
    put(SUB_AREAS, files.allocate(0x1C8))
    put(word(SUB_AREAS) + 8, 2 * int(spawns))
    for text, at in (("SPAWNPOINT", 0x708D7C), ("SPAWNGROUP", 0x708D70)):
        files.name_of(text, at)
    names = files.name_of(staying, files.SCRATCH + 0x740), files.name_of(name, files.SCRATCH + 0x744)
    out.append(f"done {call(0x1795A4 if on == '1' else 0x1798B4, scene['at'], *names)}")
    show()


def step(how, delta, time, _):
    game = word(GAME)
    uc.mem_write(files.SCRATCH + 0x700, b"MAINMENU\0" if how[1] == "1" else b"INGAME\0")
    call(0x1912A8, word(game + 0x280) + 4, files.SCRATCH + 0x700)
    cutscene = files.allocate(0x100)
    uc.mem_write(cutscene + 0xF4, bytes([how[2] == "1"]))
    put(word(CUTSCENES), cutscene)
    put(game + 0x1860, int(time, 16))
    uc.reg_write(arm.UC_ARM_REG_S0, int(delta, 16))
    call(0x26DBD4, game, int(how[0]))
    show()


def one(which, sleeps, may_wake, always, left):
    uc.mem_write(made[int(which)] + 0x1C5, bytes(map(int, (sleeps, may_wake, always))))
    put(made[int(which)] + 0xF4, int(left, 16))


def hide(which, *hidden):
    ways = [word(made[int(which)] + way) for way in (MODEL, BILLBOARD)]
    for part, hides in zip(filter(None, ways), hidden):
        uc.mem_write(part + 0xEC, bytes([int(hides)]))


def enemy(actor):
    """Its file makes enemies, which step."""
    put(entities.actors.actors()[actor] + 0x118, 0)
    uc.mem_write(entities.actors.actors()[actor] + 0xE4, b"\0")


COMMANDS = lists.COMMANDS | {
    "scenario": scenario, "enemy": enemy, "act": act, "turn_group": turn_group, "turn_but": turn_but, "step": step, "one": one, "hide": hide, "actors": actors, "group_of": group_of,
    "plan": lambda e, part, *what: plans.setdefault(parts_of(made[int(e)])[int(part)], []).append(what),
    "camera": lambda e: put(made[int(e)] + CAMERA, parts_of(made[int(e)])[0]),
    "player": lambda e: put(word(GAME) + 0xFC, handle(made[int(e)])), "speed": lambda speed: put(SPEED, int(speed, 16)),
    "interval": lambda e, part, seconds: put(parts_of(made[int(e)])[int(part)] + 0x10, int(seconds, 16))}


# --- what is asked ---------------------------------------------------------------------------------------------------------------

def shown(x):
    return f"{struct.unpack('<I', struct.pack('<f', x))[0]:08x}"


TURNS = 45 if sys.argv[1:] == ["real"] else 110
DELTA, DOES = 1 / 30, ["add", "add", "remove", "remove", "delete_later", "scenario_add", "scenario_remove", "scenario_later", "turn", "enable"]


def something(rng, there):
    """What a part does to an entity, or the test."""
    what, which = rng.choice(DOES), rng.choice(there)
    if what == "scenario_later" and word(made[which] + 0x60) == 0:
        what = "scenario_add"          # the original would later look at it after it was deleted
    count = word(made[which] + PARTS + 4)
    if what == "enable" and not count:
        what = "turn"
    return what, str(which), str(rng.randrange(2 * count if what == "enable" else 2))


def set_up(rng, which):
    parts = parts_of(made[which])
    if rng.random() < 0.8:
        yield "one", str(which), str(int(rng.random() < 0.15)), str(int(rng.random() < 0.7)), str(int(rng.random() < 0.05)), shown(rng.choice((-1, -1, -1, -1, 0, 0.05, 0.2)))
    if rng.random() < 0.8:
        yield "hide", str(which), "1", "1"
    for i in range(len(parts)):
        yield "interval", str(which), str(i), shown(rng.choice((0, 0, 0, 0, DELTA, 0.05, 0.01, 0.5, -1, float("nan"))))


def requests(rng, things):
    yield ("fresh",)
    yield ("scenario",)
    for name, _ in things:
        if rng.random() < 0.6:
            yield "enemy", name
    time, groups = 0.0, []

    def there():
        return [i for i, entity in enumerate(made) if entity]
    for turn in range(TURNS):
        if turn < 22 or (rng.random() < 0.15 and len(there()) < 26):
            yield "new", rng.choice(things)[0], str(rng.choice((2, 2, 2, 0x22, 0x62, 0x42, 0, 0x82))), f"thing{len(made)}"       # a name for two is entity_lists.py's
            yield from set_up(rng, len(made) - 1)
        if turn == 25:
            yield "actors", "-", *(str(i) for i in rng.sample(there(), 8))
            for name, count in (("one", 7), ("many", 200), ("empty", 0)):
                yield "group_of", name, *(str(rng.choice(there())) for _ in range(count))
                groups.append(name)
            by_hash = sorted(there(), key=lambda i: word(word(made[i] + 0x3C) + 0x10))      # as the level's own groups are
            for name, count in (("some", 12), ("others", 14)):
                chosen = set(rng.sample(there(), min(count, len(there()))))
                yield "group_of", name, *(str(i) for i in by_hash if i in chosen)
                groups.append(name)
        kind = rng.random()
        if kind < 0.1:
            with_parts = [i for i in there() if parts_of(made[i])]
            if with_parts:
                yield "player", str(rng.choice(with_parts))
                if rng.random() < 0.5:         # no file has a camera
                    yield "camera", str(rng.choice(with_parts))
        elif kind < 0.2:
            yield "speed", shown(rng.choice((1, 1, 0.25, 0.5)))
        elif kind < 0.35:
            yield "act", *something(rng, there())
        elif kind < 0.5 and groups:
            yield "turn_group", rng.choice([*groups, "other"]), str(rng.randrange(2))
        elif kind < 0.62 and groups:
            yield "turn_but", rng.choice([*groups, "other"]), str(rng.randrange(2)), rng.choice([*groups, "other"]), str(int(rng.random() < 0.3))
        elif kind < 0.7:
            yield "find", rng.choice(["none", *(name_at(made[i] + 0x3C) for i in there())]), str(rng.choice((2, 2, 6, 10)))
        for which in there():
            if rng.random() < 0.03:
                yield "hide", str(which), str(int(rng.random() < 0.6)), str(rng.randrange(2))
            parts = len(parts_of(made[which]))
            if parts and rng.random() < 0.1:
                yield "plan", str(which), str(rng.randrange(parts)), *something(rng, there())
        time += DELTA
        yield "step", f"{int(rng.random() < 0.8)}{rng.randrange(2)}{int(rng.random() < 0.2)}", shown(rng.choice((DELTA, DELTA, DELTA, 0, 0.3))), shown(time), "0"
        if rng.random() < 0.7:
            queue = scene["at"] + 0x70     # one that is deleted while it is queued is freed memory to the original
            while any(byte(word(word(queue) + 12 * i) + 0x40) for i in range(word(queue + 4))):
                yield "turn_group", "other", "1"
            yield ("settle",)


def some_of_the_dump(rng):
    """Every actor file there is, 24 to a game."""
    every = [thing for batch in entities.of_the_dump() for thing in batch]
    rng.shuffle(every)
    for first in range(0, len(every), 24):
        yield every[first:first + 24]


def main():
    rng = random.Random("entity steps")
    batches = some_of_the_dump(rng) if sys.argv[1:] == ["real"] else entities.drawn(rng)
    ours, _, asked = entities.compare(rng, batches, requests, COMMANDS, ready)
    print(f"everyone's steps after {len(asked)} requests as the original's, lines compared: {entities.kinds_of(ours)}")


if __name__ == "__main__":
    main()
