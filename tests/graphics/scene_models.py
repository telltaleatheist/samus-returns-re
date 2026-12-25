#!/usr/bin/env python3
"""A thing of the scene and its model, ours (DrawnModel, src/game/graphics/model_in_pass.h) against the original's: a file gives it a model, the
sphere around it and an animation, which its steps then play; another file's model takes the first one's place. After each command the sphere, the
place, the animation's frame, the joints and what bends the meshes are compared bit by bit. With "real": some of the player's own. Run by the test
ledger, which sets MSR_PROGRAM."""
import sys

import animations  # noqa: E402  the folder of a script is searched first
from animations import PLAYER, bits, drawn_animation, joints_of, real, show_joints, with_float  # noqa: E402
from model_object import SHADERS, allocate, byte, call, drawn_model, files, hexed, models, out, put, resource, the, uc, word  # noqa: E402

FIRST, SECOND, ANIMATION = "one.bcmdl", "two.bcmdl", "one.bcskla"
DRAWER = 0x76F348
files.CALLED[0x1D58C0] = lambda: 0   # what is to be moved by name: nothing is
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x1D58C0, end=0x1D58C0)


def begin():
    animations.begin()
    put(DRAWER, allocate(0xCEC0))
    uc.mem_write(word(DRAWER), bytes(0xCEC0))
    put(word(DRAWER) + 8, bits(1.0))
    the["thing"] = call(0x175580)
    uc.mem_write(the["thing"] + 0x2BD, b"\0")


def give(name):
    models.load(name)
    thing = the["thing"]
    call(0x1B8E68, thing, resource(name))
    skeleton = word(word(thing + 0x44) + 0x3C)
    the["object"] = word(thing + 0x44)
    the["joints"] = [word(skeleton + 4) + 0x74 * i for i in range(word(skeleton))]
    the["meshes"] = [word(word(the["object"] + 0x30) + 4 * i) for i in range(word(the["object"] + 0x1C))]


def move(seconds):
    put(0x7049FC, word(0x7049FC) + 1)   # the game's steps, one of which moves a material once
    with_float(seconds, 0x1D5504, the["thing"], 0)
    out.append(f"settled {byte(the['thing'] + 0x2BD)}")
    uc.mem_write(the["thing"] + 0x2BD, b"\0")


def uses(name):
    """Less those of objects that are to go at the next frame: ours have gone."""
    if not (one := resource(name)):
        return "-"
    every = word(models.EVERY)
    leaving = [word(word(word(every + 0x34) + 4 * i) + 4) for i in range(word(every + 0x38))]
    return str(word(one + 4) - leaving.count(one))


def show():
    if "thing" not in the:
        return
    s = the["thing"]
    out.append(f"thing {hexed(s + 0xC, 12)} {byte(s + 0x3C)} place {hexed(s + 0x48, 16)} shown {byte(s + 0x40)} holds {byte(s + 0x2C0)} with scene {byte(s + 0x2C2)} corners {byte(s + 0x2C3)}" + "".join(f" {byte(word(word(the['object'] + 0x34) + 4 * i) + 0xBE)}" for i in range(word(the["object"] + 0x20) if "object" in the else 0)))
    if "object" not in the:
        return
    out.append(" ".join(["uses", *(uses(name) for name in (FIRST, SECOND, ANIMATION))]))
    table = word(the["object"] + 0x38)
    out.append(" ".join(["moves", *(f"{byte(a + 0x18)}:{word(a + 0xC):08x}" for i in range(word(the["object"] + 0x24)) if (a := word(table + 4 * i)))]))
    if player := word(s + PLAYER):
        main = word(player + 0x40)
        out.append(f"at {hexed(main + 0xC, 2)} mixed {hexed(main + 0x78, 3)} runs {byte(main + 0x2D)} over {byte(player + 0x8C)}")
    show_joints()


def only_shown(shown):
    uc.mem_write(the["thing"] + 0x40, bytes([shown]))


def hold(still):
    uc.mem_write(the["thing"] + 0x2C0, bytes([still]))


files.COMMANDS.update({"things": begin, "give": give, "move": move, "shown": only_shown, "hold": hold, "corners": lambda on: call(0x586150, the["thing"], on), "scene_speed": lambda x: put(word(DRAWER) + 8, bits(x))})
files.show = show


def run_of(first, second, animation):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in [FIRST, SECOND, ANIMATION, *map(path, SHADERS), *SHADERS]:
        yield "name", name
    for name, data in ((FIRST, first), (SECOND, second), (ANIMATION, animation)):
        yield "file", "rom", name, "whole", data.hex()
    yield ("boot",)
    yield ("things",)
    third = 1 / 30
    yield "give", FIRST
    for seconds in (0.0, third, 0.0123):
        yield "move", seconds
    yield "shown", 0
    yield "move", third
    yield "shown", 1
    yield "scene_speed", 0.5
    yield "move", 0.1
    yield "hold", 1
    yield "move", 0.1
    yield "hold", 0
    yield "corners", 1
    yield "corners", 0
    yield "give", SECOND   # which has none of its own: the first one's goes on
    for seconds in (0.0, 0.07):
        yield "move", seconds


if __name__ == "__main__":
    own = real() if sys.argv[1:] == ["real"] else None
    given = iter(own or [])

    def draw(rng):
        if own:
            model, moves = next(given)
            return run_of(model, model, moves[0])
        first, second = (drawn_model(rng, SHADERS[:1], ["stone"], jointed=True) for _ in range(2))
        return run_of(first, second, drawn_animation(rng, joints_of(first)))
    files.main("scene_models", draw, len(own) if own else 30, lambda command: [command])
