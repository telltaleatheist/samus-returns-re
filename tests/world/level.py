#!/usr/bin/env python3
"""Two whole levels of the player's dump, ours (src/game/world/scenario.h) against the original's: the greatest and the title's. Their lists are read (0x157910), groups are
turned on and off (0x1789EC, 0x178C28), first without a player and then with one, and everything takes its steps (0x26DBD4) in between.

The parts are doubles as in entities.py, but for the colliders: each side has its own (src/game/world/collision_component.h), read from the actors' own
files, and what stands in the level's space is compared. The level's walls aren't in it. No action has a tag for them, and no model has a bone. Run by the
test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_lists as lists  # noqa: E402
import entity_steps as steps  # noqa: E402
import scenario_list  # noqa: E402
from entities import GAME, PARTS, byte, files, hexed, name_at, out, put, uc, word  # noqa: E402

COLLISION, STEP_COUNT, DELTA = "CCollisionComponent", 0x7049FC, 1 / 30
entities.real_ones.add(COLLISION)
for at in (0x1ED304, 0x1ED38C, 0x19DFBC):      # a tag of the action, whether it has one, and a bone of the model
    uc.hook_add(entities.UC_HOOK_CODE, steps.left_out(0), begin=at, end=at)


def scenario():
    put(STEP_COUNT, 0)
    put(word(GAME) + 0x280, files.allocate(0x100))     # which part of the program runs, for the step
    scenario_list.scenario()


def step(*how):
    put(STEP_COUNT, word(STEP_COUNT) + 1)
    steps.step(*how)


def space():
    at = word(steps.scene["at"] + 0x4D8)
    groups = [word(group + 0xC + 4) for group in range(at + 0x5C, at + 0x5C + 0x24 * word(at + 0x58), 0x24)]
    out.append("space" + "".join(f" {count}" for count in (word(at + 8), word(at + 0x44), *groups)))
    for one in lists.nodes(at + 0xC):
        out.append(f"collider {name_at(one + 0x28)} {word(one + 0x88) & 0xFFFF:x} {int(byte(one + 0x8C) != 0)} {byte(one + 0x8E)}{hexed(one + 0x34, 16)}")


def requests(rng, things):
    names, time = [name for name, _ in things], 0.0

    def a_step():
        nonlocal time
        time += DELTA
        return "step", "100", steps.shown(DELTA), steps.shown(time), "0"

    def turn(group, on):
        yield "turn_group", group, on
        while "done 1" not in out:
            yield a_step()
            yield "turn_group", group, on
    yield ("fresh",)
    yield ("scenario",)
    yield "list", scenario_list.given[names[0]].hex(), *names
    groups = sorted((line.split(" ")[1:] for line in out if line.startswith("group ")), key=len, reverse=True)
    yield a_step()
    for i, (group, *members) in enumerate(groups[:9]):
        if i == 1:                     # from here on it takes several steps
            yield "player", next(which for which in members if word(lists.entities_made[int(which)] + PARTS + 4))
        yield from turn(group, "1")
        yield ("settle",)
        yield ("space",)
        for _ in range(3):
            yield a_step()
    for group, *_ in groups[:9]:       # all, or some would still be in the scenario without being on its list when it ends: freed memory to the original
        yield from turn(group, "0")
    yield from turn(groups[-1][0], "1")
    yield from turn(groups[0][0], "1")
    yield ("settle",)
    yield ("space",)
    yield a_step()
    yield ("end",)


def the_levels():
    """The files of each, with those that their colliders are in."""
    import packs
    levels = []
    for things in filter(None, scenario_list.of_the_dump()):
        data = scenario_list.given[things[0][0]]           # until the next one comes
        levels.append((sum(data.count(name.encode() + b"\0") for name, _ in things), data, things))
    levels.sort(key=lambda level: level[0])
    wanted, found = {}, {}
    for _, _, things in (levels[0], levels[-1]):
        for _, data in things:
            wanted |= {packs.name_hash(path.decode()): path.decode() for path in re.findall(rb"[\w/.]+\.bmscd", data)}
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            found |= {wanted[name]: pack[start:end] for name, start, end in packs.read_pack(pack) if name in wanted}
    for _, data, things in (levels[0], levels[-1]):
        scenario_list.given[things[0][0]] = data
        own = {path.decode() for _, data in things for path in re.findall(rb"[\w/.]+\.bmscd", data)}
        if own - set(found):
            raise SystemExit(f"{len(own - set(found))} of the colliders' files aren't in the dump")
        yield [*things, *((path, found[path]) for path in sorted(own))]


COMMANDS = scenario_list.COMMANDS | {"scenario": scenario, "step": step, "space": space}


def main():
    ours, _, asked = entities.compare(random.Random("level"), the_levels(), requests, COMMANDS, steps.ready)
    most = max(int(line.split(" ")[1]) for line in ours if line.startswith("space "))
    inside = max(line.split(" |")[0].count(" ") for line in ours if line.startswith("scenario "))
    if inside != 256:                  # as many as the original has room for, though more are turned on
        raise SystemExit(f"at most {inside} are in the scenario: too few are turned on to see where its list ends")
    print(f"{sum(line.startswith('actor ') for line in ours)} actors of two levels in {sum(line.startswith('step ') for line in asked)} steps as the original's, with at most {most} "
          f"colliders in the space, lines compared: {entities.kinds_of(ours)}")


if __name__ == "__main__":
    main()
