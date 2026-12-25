#!/usr/bin/env python3
"""What is made of a loaded model, ours (src/game/resource/model.h) against the original's, with the original's own maker (0x153918):
drawn models are loaded and given back, with the textures, shaders and animations that they name, or without some of them.

After each request it compares the files opened, what is loaded with its uses and what it holds, the shaders with their uses, and of each
model the vertices, the indices, the textures, the matrices and the animation. Every name and byte is made up. Run by the test
ledger, which sets MSR_PROGRAM."""
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "graphics")]
import graphics_requests as graphics  # noqa: E402
from graphics_requests import files, resource  # noqa: E402
from device_requests import SCRATCH, allocate, call, name_of, out, put, uc, word  # noqa: E402
from model_files import Builder, drawn_animation, drawn_model  # noqa: E402
from shader_files import made_up  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

NAMED, EVERY = 0x76F334, 0x76F338
FORMATS, ATTRIBUTES, BUFFERS, POOLED = 0x7ADDE8, 0x7B1DE8, 0x7A0C18, 200


def no_programs():
    """A shader's file without what is read in it, which tests/graphics/shader_files.py compares."""
    uc.mem_write(files.arg(0), bytes(0xFFC))
    return files.arg(0)


for called, answer in {0x5503E8: no_programs, 0x54FBB4: lambda: 0, 0x550558: lambda: files.arg(0)}.items():
    files.CALLED[called] = answer
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=called, end=called)


def models():
    graphics.graphics()
    for initializer in (0x6294B8, 0x62AEA0, 0x5EF8F0):   # the endings of a shader file's name and a texture's, and the name of the one for want of any
        call(initializer)
    put(EVERY, call(0x153DF4, allocate(0x4C)))
    put(NAMED, call(0x15394C, allocate(0x3C)))
    for pool in (FORMATS, ATTRIBUTES, BUFFERS):
        put(pool, *(allocate(0x50) for _ in range(POOLED)))
        for i in range(POOLED):
            uc.mem_write(word(pool + 4 * i), bytes(0x50))


def shader_of(name):
    shader = call(0x1D95E4, word(NAMED), name_of(name, SCRATCH + 0x300))
    call(0x1B3180, SCRATCH + 0x300)
    return shader


def things(entry):
    while entry:
        yield word(entry)
        entry = word(entry + 4)


def owner(texture):
    """Whose file a texture is in."""
    return next((name for name in files.names if (thing := graphics.made_texture(resource(name))) and word(thing + 4) == texture), "nobody")


def show_model(one, name):
    model = word(one + 0x30)
    file, base = word(model + 4), graphics.file_of(one)[0]
    animation = word(model + 0xC)
    out.append(f"model {name} {word(animation + 8) if animation else 0:08x}")
    for v in things(word(file + 8)):
        made = word(v)
        line = f"vertices {word(made) - base if word(made) else -1} {' '.join(str(word(made + at)) for at in (4, 8, 0x10, 0x14))} {uc.mem_read(made + 0x48, 1)[0]}"
        for use in range(9):
            if a := word(made + 0x18 + 4 * use):
                line += f" [{use} {word(a + 4) - base} {word(a + 8)} {uc.mem_read(a + 0xC, 1)[0]}]"
        out.append(line)
    for i in things(word(file + 0xC)):
        made = word(i)
        out.append(f"indices {word(made) - base} {word(made + 4)} {word(made + 0xC)} {uc.mem_read(made + 0x14, 1)[0]} {word(made + 0x18)} {word(made + 0x20)}")
    for material in things(word(file + 0x14)):
        places = [word(material + at) for at in (0x98, 0xA0, 0xA8)]
        out.append("textures" + "".join(f" {owner(word(place)) if place and word(place) else '-'}" for place in places))
    for t in things(word(file + 0x20)):
        out.append("transform " + bytes(uc.mem_read(t + 0x24, 0x40)).hex())


def show():
    if not word(NAMED):
        return
    for name in files.names:
        if shader := shader_of(name):
            out.append(f"shader {name} {word(shader + 0x28)} {word(shader + 0x18)}")
        if not (one := resource(name)):
            continue
        held, node = [], word(one + 0x20)
        while node:
            held.append(f"{word(word(node) + 8):08x}:{word(node + 4)}")
            node = word(node + 8)
        out.append(" ".join([f"resource {name} {word(one + 4)} {uc.mem_read(one + 0x10, 1)[0]}", *held]))
        if uc.mem_read(one + 0x34, 1)[0] == 0:
            show_model(one, name)


def load(name):
    one = call(0x1B17B8, word(files_manager()), name_of(name, SCRATCH + 0x300), 1, 2, 0, 0)
    call(0x1B3180, SCRATCH + 0x300)
    out.append(f"loaded {word(one + 8) if one else 0:08x}")


def files_manager():
    return graphics.loads.MANAGER


def give(name):
    out.append(f"left {call(0x18FA6C, word(files_manager()), resource(name))}")


files.COMMANDS.update({"models": models, "load": load, "give": give, "destroy": lambda: call(0x153B98, word(EVERY))})
files.show = show
files.SHOW_TOO.clear()

MODELS = ["m0.bcmdl", "a/m1.bcmdl", "a/b.c/m2.bcmdl", "a/b.c/m3"]
SHADERS = ["mp_a", "mp_b", "mp_c", "error"]
TEXTURES = ["stone", "a/moss", "gone"]
FOLDERS = ["", "maps/textures/", "m0.bcmdl/textures/", "a/textures/", "a/b.c/textures/"]
DEBUG = "system/engine/textures/debug.bctex"


def a_run(rng):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    animations = ["m0.bcskla", "a/m1.bcskla", "a/b.c/m2.bcskla", "a/b.bcskla"]
    textures = [folder + name + ".bctex" for folder in FOLDERS for name in TEXTURES]
    for name in [*MODELS, *animations, *map(path, SHADERS), *SHADERS, *textures, DEBUG]:
        yield "name", name
    there = {name: drawn_model(rng, SHADERS[:3], TEXTURES) for name in MODELS}
    there.update({name: drawn_animation(rng) for name in animations if rng.random() < 0.6})
    there.update({path(name): made_up(rng) for name in SHADERS if rng.random() < 0.7})
    there.update({name: graphics.texture_file(rng, i) for i, name in enumerate(textures) if "gone" not in name and rng.random() < 0.3})
    if rng.random() < 0.7:
        there[DEBUG] = graphics.texture_file(rng, 99)
    for name, content in there.items():
        yield "file", "rom", name, "whole", content.hex()
    yield ("boot",)
    yield ("models",)
    loaded = []
    for _ in range(rng.randrange(4, 14)):
        if not loaded or rng.random() < 0.6:
            loaded.append(rng.choice(MODELS))
            yield "load", loaded[-1]
        elif rng.random() < 0.8:
            yield "give", loaded.pop(rng.randrange(len(loaded)))
        else:
            yield ("destroy",)
    for name in loaded:
        yield "give", name
    yield ("destroy",)


if __name__ == "__main__":
    files.main("model_requests", a_run, 40, lambda command: [command])
