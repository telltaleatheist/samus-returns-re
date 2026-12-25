#!/usr/bin/env python3
"""The animations of actions, ours (src/game/world/shared_animations.h, Action in actor_actions.h) against the original's, on the same drawn
requests: actions are made with animations of their own or with ones that another actor's file brings, files are brought and given back,
animations are asked for, and actions go. After each request every entry, every loaded file in order and every resource's uses are compared.

The original loads real resources of drawn animations. Left out is only the scene's list of things to delete (0x19B120): the test gives back at
once the two uses that go when the next frame begins (0x13D5EC). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "resource")]
import model_requests as models  # noqa: E402
from model_requests import allocate, call, drawn_animation, files, name_of, out, put, resource, uc, word  # noqa: E402

SHARED, SCENE, DEFAULT, KEY = 0x76F288, 0x76F360, 0x708168, files.SCRATCH + 0x340
SETS, ACTIONS, ACTORS, WHENS = ["Top", "Bottom"], ["grab", "walk"], ["samus", "alpha"], ["Default", "up", "down"]
FILES, MISSING = [f"a/f{i}.bcskla" for i in range(5)], "a/none.bcskla"
actions, parts, gone = {}, {}, []

for address, answer in ((0x19B1B4, lambda: 0), (0x19B120, lambda: gone.append(files.arg(1)) or 0)):
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def shared():
    models.models()
    actions.clear()
    parts.clear()
    name_of(files.text_at(0x60946C), DEFAULT)   # the text its initializer gives it
    things = allocate(0x80)
    uc.mem_write(things, bytes(0x80))
    put(things + 4, files.ALLOCATOR)
    put(things + 0x10, things + 0x7C, 1, 1)
    put(SCENE, allocate(0x400))
    put(word(SCENE) + 0x210, things)
    put(SHARED, call(0x216B6C, allocate(0x34)))


def key(actor, of, action, when):
    """As the original takes it: by the addresses of names."""
    for i, name in enumerate((actor, of, action, when)):
        name_of(name, KEY + 4 * i)
    return KEY, DEFAULT, KEY + 4, KEY + 8, KEY + 12


def name_at(at):
    return files.text_at(word(word(at))) or "-"


def kept(animation):
    if not animation:
        return "null"
    held = word(animation)
    return f"{held and word(held + 8):08x},{word(animation + 0x68) if held else 0},{word(animation + 0x60) if held else 0:08x}"


def go():
    """What the scene does when the next frame begins."""
    for held in map(word, filter(None, gone)):
        if held:
            call(0x18FA6C, word(models.files_manager()), held)
            call(0x18FA6C, word(models.files_manager()), held)
    gone.clear()


def act(number, of, name, actor, flags, *rows):
    group = allocate(0x5C)
    uc.mem_write(group, bytes(0x5C))
    name_of(of, group + 0x54)
    at = actions[number] = allocate(0xF8)
    call(0x1F905C, at)
    buckets = allocate(44)
    uc.mem_write(buckets, bytes(44))
    put(at + 0x54, buckets, 11, 11)   # its reader's part (0x1F8800)
    put(at, group)
    put(at + 0x1C, flags)
    name_of(name, at + 0x20)
    name_of(actor, at + 0x28)
    for when, file in zip(rows[::2], rows[1::2]):
        name_of(when, KEY + 0x10)
        uc.mem_write(files.SCRATCH + 0x380, files.shown(file).encode() + b"\0")
        call(0x209DBC, at, at + 0x28, group + 0x54, KEY + 0x10, files.SCRATCH + 0x380, flags >> 6 & 1)


def get(number, when):
    out.append("gets " + kept(call(0x2184F0, actions[number], name_of(when, KEY + 0x10))))


def leave(number):
    call(0x592094, actions.pop(number))
    go()


def part(number, *names):
    """The part of an actor file that brings them, once it is read."""
    at = parts[number] = call(0x40F4EC, 0x40)
    rows = allocate(4 * len(names))
    for i, name in enumerate(names):
        name_of(name, rows + 4 * i)
    put(at + 0x30, rows, len(names), len(names))
    call(0x40F564, at)


def part_goes(number):
    call(0x40F5E4, parts.pop(number))
    go()


def back(name):
    call(0x34EF24, word(SHARED), name_of(name, KEY + 0x10))
    go()


def show():
    if not word(SHARED):
        return
    at = word(SHARED)
    for entry in range(word(at), word(at) + 0x1C * word(at + 4), 0x1C):
        out.append("entry" + "".join(f" {name_at(entry + 4 * i)}" for i in range(6)) + f" {kept(word(entry + 0x18))}")
    out.append("loaded" + "".join(f" {name_at(word(at + 0x1C) + 4 * i)}={kept(word(word(at + 0x18) + 4 * i))}" for i in range(word(at + 0x20))))
    for number, action in actions.items():
        node, line = word(action + 0x70), f"action {number}"
        while node:
            line += f" {name_at(node)}={kept(word(node + 4))}"
            node = word(node + 8)
        out.append(line)
    for name in files.names:
        if one := resource(name):
            out.append(f"resource {name} {word(one + 4)}")


files.COMMANDS.update({
    "shared": shared, "act": act, "get": get, "leave": leave, "back": back, "part": part, "part_goes": part_goes,
    "want": lambda *given: call(0x20F20C, word(SHARED), *key(*given[:4]), name_of(given[4], KEY + 0x10)),
    "find": lambda *given: out.append("finds " + kept(call(0x21AEE4, word(SHARED), *key(*given)))),
    "forget": lambda *given: call(0x34EC50, word(SHARED), *key(*given)),
    "bring": lambda name: call(0x21DB78, word(SHARED), name_of(name, KEY + 0x10))})
files.show = show


def a_run(rng):
    yield ("new",)
    for name in (*FILES, MISSING):
        yield "name", name
    for name in FILES:
        yield "file", "rom", name, "whole", drawn_animation(rng).hex()
    yield ("boot",)
    yield ("shared",)
    made, there, brought, singly = 0, [], [], []

    def one_key():
        return tuple(map(rng.choice, (ACTORS, SETS, ACTIONS, WHENS)))
    for _ in range(rng.randrange(20, 50)):
        what = rng.choice(("act", "act", "get", "get", "leave", "bring", "bring", "back", "back", "want", "find", "forget", "part", "part_goes"))
        name = rng.choice((*FILES, *FILES, MISSING))
        if what == "act":
            is_shared = rng.random() < 0.6
            rows = [part for when in ("Default", *rng.choices(WHENS[1:], k=rng.randrange(3))) for part in (when, rng.choice((*FILES, MISSING, *(() if is_shared else ("-",)))))]
            yield "act", made, rng.choice(SETS), rng.choice(ACTIONS), rng.choice(ACTORS), 0x40 * is_shared | rng.choice((0, 0x3F, 0x80)), *rows
            there.append(made)
            made += 1
        elif what in ("get", "leave"):
            if there:
                number = there.pop(rng.randrange(len(there))) if what == "leave" else rng.choice(there)
                yield (what, number) if what == "leave" else (what, number, rng.choice((*WHENS, "other")))
        elif what == "part":
            yield what, made, *rng.choices((*FILES, MISSING), k=rng.randrange(1, 4))
            brought.append(made)
            made += 1
        elif what == "part_goes":
            if brought:
                yield what, brought.pop(rng.randrange(len(brought)))
        elif what == "bring":
            yield what, name
            singly.append(name)
        elif what == "back":   # only what was brought, as the parts do: one more would take a use of another's
            if singly:
                yield what, singly.pop(rng.randrange(len(singly)))
        elif what == "want":
            yield what, *one_key(), name
        else:
            yield what, *one_key()


if __name__ == "__main__":
    files.main("shared_animations", a_run, 60, lambda command: [command])
