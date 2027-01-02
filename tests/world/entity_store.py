#!/usr/bin/env python3
"""The store of entities made ahead, ours (src/game/world/entity_store.h) against the original's: as many as an actor file says, taken by the maker
(0x1A8290, with 0x08), put back in place of being deleted (0x14428C, 0x1447DC), and deleted with their actor files. Between two uses each is made
dirty: put and turned somewhere, its parts turned off, its counts and marks changed, with steps in which parts do things to others. After each
request: what the parts were told, the entity, the lists, the store in its order, how many use each actor file, and which boss is noted (+0x90 of the object at *0x76F228).

Without an argument: drawn actor files, some of which need others. With "real": those of the player's dump that are stored. Also a spawn point that
enters a level and leaves it (0x38AE3C, 0x38AF34), and a level that is taken down with some of them in it (0x158234, 0x158518, twice), after which they are used again. The lists, the parts and what they do are as in entity_steps.py. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
from pathlib import Path
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_steps as steps  # noqa: E402
from entities import GAME, PARTS, R, actors, arm, byte, call, files, name_at, out, put, uc, word  # noqa: E402

STORE, CLOCK, POINT, BOSSES = steps.STORE, 0x76F368, files.SCRATCH + 0x800, 0x76F228
lists, made, REAL = steps.lists, steps.made, sys.argv[1:] == ["real"]


# --- the original's side -----------------------------------------------------------------------------------------------------

def gone(register):
    """Deleted or put away: the handles that there were have nothing."""
    def note(*_):
        entity = uc.reg_read(register)
        if entity in made:
            made[made.index(entity)] = 0
    return note


def visible(*_):
    entities.says("shown" if uc.reg_read(R[1]) else "hidden")()


HOOKS = {0x249394: entities.file_ends, 0x2498D0: entities.says("renew"), 0x249914: entities.says("away"), 0x249828: visible, 0x593450: gone(R[0]), 0x19B728: gone(R[0]),
         0x15103C: entities.return_now, 0x151084: entities.return_now}   # which heap
for address, action in HOOKS.items():
    uc.hook_add(entities.UC_HOOK_CODE, action, begin=address, end=address)
# One in the store is in no list of the test's, but can be in the game's.
lists.index = lambda entity: -1 if not entity else made.index(entity) if entity in made else len(made)


def chain(at, link):
    node = word(at)
    while node:
        yield node
        node = word(node + link)


def show():
    lists.show()
    store = word(STORE)
    kept = "".join(f" {name_at(node + 4)}:{word(node + 8)}" + "".join(
        f" {name_at(word(row + 8) + 0x3C)}={byte(row)}" for row in range(word(node + 0xC), word(node + 0xC) + 12 * word(node + 0x10), 12)) for node in chain(store + 0x2C, 0x24)) if store else ""
    out.append("store" + kept)
    noted = word(word(BOSSES) + 0x90)
    out.append(f"boss {lists.index(word(noted + 8)) if noted else -1}")
    out.append("classes" + "".join(f" {name_at(node)}:{word(word(node + 4) + 0x50)}" for node in chain(word(actors.ACTORS) + 0x44, 8)))


def ready():
    steps.ready()
    put(STORE, 0)
    put(CLOCK, files.allocate(0x40))


def new(*rows):
    for name, users, count in zip(rows[::3], rows[1::3], rows[2::3]):
        of = actors.actors()[name]
        put(of + 0x50, int(users))
        if count != "-":
            uc.mem_write(of + 0x114, bytes([count != "0"]))
            put(of + 0x10C, int(count))
    put(STORE, files.allocate(0x30))
    call(0x163ACC, word(STORE))


def named(name):
    return files.name_of(name, files.SCRATCH + 0x740)


def take(name, flags):
    uc.mem_write(files.SCRATCH + 0x700, b"asked\0")
    call(0x1912A8, files.SCRATCH + 0x720, files.SCRATCH + 0x700)
    uc.mem_write(files.SCRATCH + 0x760, bytes([int(flags)]))
    entity = call(0x1A8290, 0, files.SCRATCH + 0x720, actors.actors()[name], files.SCRATCH + 0x760)
    made.append(entity)
    if entity:
        entities.state["entity"] = entity
        entities.show()
        out.append(f"used {word(entity + 0xE4)} {byte(entity + 0xE8)}")


def make_all(*names):
    given = files.allocate(4 * len(names))
    put(given, *(actors.actors()[name] for name in names))
    put(files.SCRATCH + 0x780, given, len(names))
    call(0x163998, word(STORE), files.SCRATCH + 0x780)


def place(which, *numbers):
    for function, three in ((0x1D73E0, numbers[:3]), (0x1D7200, numbers[3:])):
        put(files.SCRATCH + 0x780, *(int(x, 16) for x in three))
        call(function, made[int(which)], files.SCRATCH + 0x780, 0)


def spawn(name, what):
    put(steps.scene["at"] + 0x2C8, files.ALLOCATOR, 0x13)
    put(POINT + 0x38, 0)
    files.name_of("" if name == "-" else name, POINT + 0x30)
    call(0x38AE3C if what == "enters" else 0x38AF34, POINT, steps.scene["at"])


def back(which):
    """Out of the scenario first, as what puts one back in play does it (0x14428C, 0x1447DC). One taken from the store comes into the scenario with the next step: put back before that, it would
    come in at rest, and stay in the list when it is deleted with its actor file."""
    call(0x157370, steps.scene["at"], made[int(which)])
    out.append(f"back {call(0x163814, word(STORE), made[int(which)])}")


def level_goes():
    """As a level is taken down (in 0x1329FC): all that is in it leaves and goes, or is put back; and once more as the scenario itself goes (0x59E5BC)."""
    for last in (0x14428C, 0x116338):
        call(0x158234, steps.scene["at"])
        call(0x158518, steps.scene["at"])
        call(last, word(GAME))


def end():
    call(0x134E8C, word(STORE))
    put(STORE, 0)
    call(0x14428C, word(GAME))


ASKS = {"new": new, "make": lambda name, needed: call(0x184CE4, word(STORE), actors.actors()[name], int(needed)), "list": make_all,
        "each": lambda: call(0x14A814, word(STORE)), "take": take, "back": back,
        "used": lambda name: out.append(f"some {call(0x185390, word(STORE), named(name), 1)}"), "forget": lambda name: call(0x184980, word(STORE), named(name), 1),
        "unused": lambda: call(0x185488, word(STORE)), "waiting": lambda: call(0x1447DC, word(GAME)), "let": lambda name: call(0x162FC8, word(actors.ACTORS), named(name)),
        "place": place, "spawn": spawn, "leaves": level_goes, "end": end}


def ask(what, *more):
    ASKS[what](*more)
    out[:] = [line for line in out if not line.startswith("opens ")]
    show()


COMMANDS = steps.COMMANDS | {"store": ask}


# --- what is asked ---------------------------------------------------------------------------------------------------------------

needed_by = {}      # of drawn files: which each needs


def drawn(rng):
    draw = entities.Draw(rng)
    draw.by_way["AI"] += 2 * [name for name in entities.classes if "CBossAIComponent" in draw.line(name) and name in actors.components]
    for run in range(6):
        names = [f"thing{run}_{i}" for i in range(9)]
        things = []
        for i, name in enumerate(names):                 # after those that it needs
            needs = rng.sample(names[:i], min(i, rng.choice((0, 0, 1, 2))))
            needed_by[name] = needs
            draw.always = ["AI"] if i % 2 else []
            things.append((name, draw.actor(needs)))
        yield things


def of_the_dump():
    """Those that are stored, by what their file says; they need none that is there."""
    stored = []
    for batch in entities.of_the_dump():
        files.new()
        actors.animations.clear()
        files.cartridge.update({f"rom:/actors/{name}.bmsad": ("whole", data) for name, data in batch})
        files.boot()
        actors.register()
        entities.ready()
        for name, _ in batch:
            actors.use(name, f"actors/{name}.bmsad")
        stored += [thing for thing in batch if byte(actors.actors()[thing[0]] + 0x114)]
    for first in range(0, len(stored), 12):
        yield stored[first:first + 12]


def dirty(rng, which):
    entity = made[which]
    yield "store", "place", str(which), *(entities.number(rng, most) for most in (900, 900, 900, 7, 7, 7))
    yield from steps.set_up(rng, which)
    parts = word(entity + PARTS + 4)
    for _ in range(rng.randrange(3) if parts else 0):
        yield "act", "enable", str(which), str(rng.randrange(parts) * 2)
    if rng.random() < 0.3:
        yield "act", *steps.something(rng, [which])


def requests(rng, things):
    names, time = [name for name, _ in things], 0.0
    yield ("fresh",)
    yield ("scenario",)
    rows = []
    for name in names:
        users = 1 + sum(name in needed_by.get(other, ()) for other in names)
        rows += [name, str(users), "-" if REAL else str(rng.choice((0, 1, 2, 3, 5)))]
    yield "store", "new", *rows

    def classes():
        return list(actors.actors())

    def there():
        return [i for i, entity in enumerate(made) if entity]
    if rng.random() < 0.5 and not REAL:
        yield "store", "list", *rng.sample(names, 3)
    for name in rng.sample(names, 2):
        yield "store", "make", name, str(rng.randrange(2))
    yield "store", "each"
    held = set(names)                                    # a user each, which the test gives up
    for turn in range(50 if REAL else 160):
        if not classes():
            break
        if len(there()) < 14:
            yield "store", "take", rng.choice(classes()), str(rng.choice((0x28, 0x2A, 0x2A, 0x2E, 0x3A, 0x6A, 0xAA, 0x0A)))
            if made[-1] and rng.random() < 0.8:
                yield from dirty(rng, len(made) - 1)
        kind = rng.random()
        if kind < 0.3 and there():
            yield "act", "delete_later", str(rng.choice(there())), "0"
        elif kind < 0.4 and there():
            yield "act", *steps.something(rng, there())
        elif kind < 0.5 and there():
            yield "store", "back", str(rng.choice(there()))
        elif kind < 0.54:
            yield "store", "used", rng.choice([*classes(), "nobody"])
        elif kind < 0.57:
            yield "store", "forget", rng.choice([*classes(), "nobody"])
        elif kind < 0.6:
            yield "store", "make", rng.choice(classes()), str(rng.randrange(2))
        elif kind < 0.63:
            which = rng.choice(there() or [None])
            name = name_at(made[which] + 0x3C) if there() else None
            if name:                                     # one is called as the camera meanwhile
                yield "rename", str(which), "MainCamera"
            yield "store", "waiting"
            if name and made[which]:
                yield "rename", str(which), name
        elif kind < 0.7:
            name = rng.choice([*classes(), "-", "nobody"])
            yield "store", "spawn", name, "enters"
            yield "store", "spawn", name, "leaves"
        elif kind < 0.74 and held and turn > 40:
            name = rng.choice(sorted(held))
            held.discard(name)
            if name in classes():
                yield "store", "let", name
        elif kind < 0.78 and turn > 40:
            yield "store", "unused"
        elif kind < 0.81:
            yield "store", "leaves"
        time += steps.DELTA
        yield "step", "100", steps.shown(steps.DELTA), steps.shown(time), "0"
        queue = steps.scene["at"] + 0x70                 # one that is deleted while it is queued is freed memory to the original
        while any(byte(word(word(queue) + 12 * i) + 0x40) for i in range(word(queue + 4))):
            yield "turn_group", "other", "1"
        yield ("settle",)
    yield "store", "end"


def main():
    rng = random.Random("entity store")
    ours, _, asked = entities.compare(rng, of_the_dump() if REAL else drawn(rng), requests, COMMANDS, ready)
    again = sum(line.startswith("used ") and line.split(" ")[1] not in "01" for line in ours)
    if again < 100:
        raise SystemExit(f"only {again} were used again")
    noted = len({line for line in ours if line.startswith("boss ")}) - 1
    if noted < (1 if REAL else 20):
        raise SystemExit(f"only {noted} bosses noted")
    print(f"the store after {len(asked)} requests as the original's, {again} entities used again, {noted} bosses noted, lines compared: {entities.kinds_of(ours)}")


if __name__ == "__main__":
    main()
