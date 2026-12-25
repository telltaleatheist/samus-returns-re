#!/usr/bin/env python3
"""The game object's lists of entities (src/game/world/entity_lists.h), ours against the original's: entities of drawn actor files are made with
drawn names, added, removed, renamed, deleted and looked for, and the lists settled (0x116338) now and then. After each step the lists, the names
and what the parts were told are compared.

The original's lists are its own, at the game object's places; the entities and their parts are as in entities.py. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
from pathlib import Path
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
from entities import GAME, actors, byte, call, files, name_at, out, put, uc, word  # noqa: E402

NAMES = ["door", "door_1", "door_left", "a_b_c", "_x", "x_", "7", "door_2", "metroid"]
entities_made = []     # 0 once deleted


def ready():
    entities.ready()
    game = word(GAME)
    for table in (0x18, 0xD4):
        call(0x12D8BC, game + table, 256, 0x13)
    for pooled in (0x194, 0x1D4, 0x214):
        put(game + pooled + 0x10, files.ALLOCATOR, 0x13)
    put(game + 0x3C, 0, 0, 0, 10, 1, files.ALLOCATOR)     # the enemies
    entities_made.clear()


for left_out in (0x16D428, 0x183958):
    uc.hook_add(entities.UC_HOOK_CODE, entities.return_now, begin=left_out, end=left_out)


def index(entity):
    return entities_made.index(entity) if entity else -1


def nodes(at):
    node = word(at)
    while node:
        yield word(node)
        node = word(node + 4)


def show():
    game = word(GAME)

    def table(at):
        return "".join(f" {name_at(word(game + at + 4) + 4 * i)}={index(word(word(game + at) + 4 * i))}" for i in range(word(game + at + 8)))
    enemies = "".join(f" {index(word(word(game + 0x3C) + 4 * i))}" for i in range(word(game + 0x40)))
    leaving = "".join(f" {index(word(handle + 8))}" for handle in nodes(game + 0x1DC))
    waiting = "".join(f" {index(entity)}" for entity in nodes(game + 0x21C))
    marks = "".join(f" {name_at(e + 0x3C)}:{byte(e + 0xE8)}{byte(e + 0xE9)}" if e else " -" for e in entities_made)
    out.append(f"lists stepped{table(0x18)} idle{table(0xD4)} enemies{enemies} leaving{leaving} waiting{waiting} marks{marks}")


def new(actor, flags, name):
    text, flag = files.SCRATCH + 0x700, files.SCRATCH + 0x760
    uc.mem_write(text, name.encode() + b"\0")
    call(0x1912A8, files.SCRATCH + 0x740, text)
    uc.mem_write(flag, bytes([int(flags)]))
    entities_made.append(call(0x1A8290, 0, files.SCRATCH + 0x740, actors.actors()[actor], flag))
    show()


def find(name, flags):
    files.name_of("" if name == "-" else name, files.SCRATCH + 0x740)
    uc.mem_write(files.SCRATCH + 0x760, bytes([int(flags)]))
    out.append(f"found {index(call(0x1C5E0C, word(GAME), files.SCRATCH + 0x740, files.SCRATCH + 0x760))}")


def settle():
    call(0x116338, word(GAME))
    show()


def on_one(what):
    def command(i, more="0"):
        entity = entities_made[int(i)]
        if what == "add":
            call(0x1C5CE8, word(GAME), entity)
        elif what == "remove":
            call(0x1A4D48, word(GAME), entity)
        elif what == "delete":
            files.slot(entity, 4)
            entities_made[int(i)] = 0
        elif what == "rename":
            files.name_of(more, entity + 0x3C)
        else:
            uc.mem_write(entity + 0x40, bytes([more != "0"]))
            put(entity + 0xE4, int(more == "2"))
        show()
    return command


COMMANDS = {"fresh": lambda: None, "new": new, "find": find, "settle": settle} | {what: on_one(what) for what in ("add", "remove", "delete", "rename", "going")}


def in_a_table(entity):
    """One that was renamed can be in a table twice, and stays there when it is taken out."""
    game = word(GAME)
    held = [word(word(game + at) + 4 * i) for at in (0x18, 0xD4) for i in range(word(game + at + 8))]
    held += [word(word(game + 0x3C) + 4 * i) for i in range(word(game + 0x40))]
    return entity in held or entity in nodes(game + 0x21C)


def requests(rng, things):
    yield ("fresh",)
    for _ in range(150):
        there = [str(i) for i, entity in enumerate(entities_made) if entity]
        kind = rng.choice(("new", "new", "find", "find", "find", "settle", "settle", "add", "remove", "remove", "rename", "going", "delete"))
        if kind == "new" and len(there) < 25:
            yield "new", rng.choice(things)[0], str(rng.choice((2, 2, 2, 6, 0))), rng.choice(NAMES)
        elif kind == "find":
            names = [name_at(entities_made[int(i)] + 0x3C) for i in there]
            yield "find", rng.choice([*NAMES, "-", *names]), str(rng.choice((0, 0, 4, 8, 12)))
        elif kind == "settle":
            yield ("settle",)
        elif kind == "delete":
            loose = [i for i in there if not in_a_table(entities_made[int(i)])]
            if loose:
                yield "delete", rng.choice(loose)
        elif kind != "new" and there:
            more = {"rename": [rng.choice(NAMES)], "going": [rng.choice("0012")]}.get(kind, [])
            if kind not in ("rename", "going") or rng.random() < 0.4:
                yield kind, rng.choice(there), *more


def main():
    rng = random.Random("entity lists")
    ours, _, asked = entities.compare(rng, entities.drawn(rng), requests, COMMANDS, ready)
    print(f"the lists after {len(asked)} requests as the original's, lines compared: {entities.kinds_of(ours)}")


if __name__ == "__main__":
    main()
