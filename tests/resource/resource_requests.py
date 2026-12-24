#!/usr/bin/env python3
"""The resource manager, ours (src/game/resource) against the original's, on the same drawn requests: loading, giving back,
holding, and the folders. Both load from the devices of tests/file/device_requests.py, booted from a made-up cartridge.

After each request it compares the answer, the files opened in order, the objects made and destroyed in order, every resource with its
uses, kind and what it holds, the folders, and the open files. Every name and byte is made up. Run by the test ledger, which sets
MSR_PROGRAM."""
import collections
import hashlib
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "file"))
import device_requests as files  # noqa: E402
from device_requests import SCRATCH, call, name_hash, name_of, out, put, uc, word  # noqa: E402
from harness.original import MEMORY, MEMORY_SIZE, RETURN  # noqa: E402
from unicorn import UC_HOOK_CODE, UC_PROT_ALL  # noqa: E402

MANAGER, DECIDE, STUB = 0x76F2D8, RETURN + 0x300, MEMORY + MEMORY_SIZE - 0x1000
LOOKS = SCRATCH + 0x300
made = set()
loads = collections.Counter()   # how often each name was loaded and not given back: what the test may give back
aims = []


def stub():
    """The test's maker, in the original's place for graphics: asks decide() below, then makes the plain resource, or gives one back
    and fails, or just fails."""
    pool, code = [], []

    def far(function):   # ldr ip, [the pool]; blx ip
        pool.append(function)
        code.extend((("pool", len(pool) - 1), 0xE12FFF3C))
    code += [0xE92D4070, 0xE1A04000, 0xE1A05001]                                    # push {r4-r6, lr}; r4 = file; r5 = name
    far(DECIDE)
    code += [0xE3500001, ("fail", 0x0A), 0xE3500000, ("give", 0x1A), 0xE3A00030]    # 1: fail; more: give that one back; 0: make
    far(0x19E928)
    code += [0xE1A01004, 0xE1A02005]
    far(0x18FFE0)
    code += [0xE8BD8070]
    give = len(code)
    code += [0xE1A01000, ("manager",)]
    far(0x18FA6C)
    fail = len(code)
    code += [0xE3A00000, 0xE8BD8070]
    pool.append(0)       # the manager, put in at each start
    for i, one in enumerate(code):
        if isinstance(one, tuple):
            if one[0] in ("pool", "manager"):
                n = one[1] if one[0] == "pool" else len(pool) - 1
                code[i] = 0xE59FC000 & ~(0xC000 if one[0] == "manager" else 0) | 4 * (len(code) + n) - 4 * i - 8
            else:
                code[i] = one[1] << 24 | ({"fail": fail, "give": give}[one[0]] - i - 2) & 0xFFFFFF
    return code + pool


CODE = stub()
uc.mem_protect(STUB, 0x1000, UC_PROT_ALL)


def resource(name):
    """The one with that name's hash, as the game finds it."""
    manager = word(MANAGER)
    entry = word(word(manager + 0x14) + 4 * (name_hash(name) % word(manager + 0x1C)))
    while entry and word(entry) != name_hash(name):
        entry = word(entry + 0x10)
    return word(entry + 4) if entry else 0


def decide():
    name, kind = files.text_at(word(word(files.arg(1)))), files.arg(2)
    out.append(f"makes {name} {kind}")
    if "swap" in name and (aim := aims.pop() if aims else None):
        loads[aim] -= 1
        return resource(aim)
    return int("bad" in name or "swap" in name)


def at_make(_uc, _address, _size, _data):
    if STUB <= uc.reg_read(files.LR) < STUB + 4 * len(CODE):
        made.add(uc.reg_read(files.R[0]))


def at_destroy(_uc, _address, _size, _data):
    one = uc.reg_read(files.R[0])
    if one in made:
        made.discard(one)
        out.append(f"gone {word(one + 8):08x}")


files.CALLED[DECIDE] = decide
uc.hook_add(UC_HOOK_CODE, files.at_call, begin=DECIDE, end=DECIDE)
uc.hook_add(UC_HOOK_CODE, at_make, begin=0x18FFE0, end=0x18FFE0)
uc.hook_add(UC_HOOK_CODE, at_destroy, begin=0x51C3EC, end=0x51C3EC)


def resources():
    for kept in (made, loads, aims):
        kept.clear()
    manager = call(0x113E94)
    call(0x112ED4, manager)
    push("maps/textures/")
    uc.mem_write(STUB, struct.pack(f"<{len(CODE)}I", *CODE[:-1], manager))
    put(manager + 0x78, STUB)


def with_name(text, at=LOOKS):
    """A name for one call: ours keeps none after it either."""
    return name_of(text, at)


def push(folder):
    call(0x16C8BC, word(MANAGER), with_name(folder))
    call(0x1B3180, LOOKS)


def loaded(one):
    data = bytes(uc.mem_read(files.slot(word(one + 0xC), 0x14), files.slot(word(one + 0xC), 0x18))).hex() if one else ""
    out.append(f"loaded {word(one + 8) if one else 0:08x} {data}")


def load(name, group, kind, *folders):
    chain = 0
    if folders:
        chain = LOOKS + 0x20
        for i, folder in enumerate(folders):
            node = LOOKS + 0x40 + 8 * i
            with_name(folder, node)
            put(node + 4, node + 8 if i + 1 < len(folders) else 0)
        put(chain, 0, 0, LOOKS + 0x40)
    one = call(0x1B17B8, word(MANAGER), with_name(name), group, kind, chain, 0)
    for i in range(len(folders)):
        call(0x1B3180, LOOKS + 0x40 + 8 * i)
    call(0x1B3180, LOOKS)
    aims.clear()
    loaded(one)
    if one:
        loads[next(n for n in files.names if name_hash(n) == word(one + 8))] += 1


def hold(holder, name, group, kind):
    one = call(0x51C1CC, resource(holder), with_name(name), group, kind, 0)
    call(0x1B3180, LOOKS)
    loaded(one)


def give(name):
    loads[name] -= 1
    out.append(f"left {call(0x18FA6C, word(MANAGER), resource(name))}")


files.COMMANDS.update({
    "resources": resources, "push": push, "pop": lambda: call(0x16C864, word(MANAGER)), "load": load, "hold": hold,
    "give": give, "aim": aims.append,
})


def show():
    manager = word(MANAGER)
    if not manager:
        return
    folders, node = [], word(manager + 0x3C)
    while node:
        folders.append(files.text_at(word(word(node))))
        node = word(node + 4)
    out.append(" ".join([f"resources {word(manager + 0x10)}", *folders]))
    if len(folders) != word(manager + 0x38):
        raise SystemExit("the original's count of folders is off")
    for name in files.names:
        if one := resource(name):
            held, node = [], word(one + 0x20)
            while node:
                held.append(f"{word(word(node) + 8):08x}:{word(node + 4)}")
                node = word(node + 8)
            out.append(" ".join([f"resource {name} {word(one + 4)} {uc.mem_read(one + 0x10, 1)[0]}", *held]))


files.SHOW_TOO.append(show)


# --- the draws -----------------------------------------------------------------------------------------------------------------

def one_hash():
    """Two names with one hash."""
    seen = {}
    for i in range(1_000_000):
        name = f"m/{hashlib.md5(b'%d' % i).hexdigest()[:10]}.bcmdl"
        if (other := seen.setdefault(zlib.crc32(name.encode()), name)) != name:
            return [other, name]


TWINS = one_hash()
FOLDERS = ["fa/", "fb/", "fc/", "maps/textures/"]
TEXTURES = ["t0.bctex", "t1_lookup.bctex", "t2.bctex", "t3.bctex.old", "bad.bctex", "swap.bctex"]
OTHERS = ["a.bcmdl", "b.bcskla", "c.bcptl", "d.bcwav", "e.ogg", "f.bin", "bad.bcmdl", "swap.bin", "g.bshdat", *TWINS]
KINDS = (2, 3, 9, 9, 0xB, 0xC, 0x1B, 0x3B)


def a_run(rng):
    yield ("new",)
    every = OTHERS + [folder + name for folder in ["", *FOLDERS] for name in TEXTURES] + ["p.pkg"]
    for name in every + ["rom:" + name for name in TEXTURES + OTHERS]:
        yield "name", name
    there = {name: rng.randbytes(rng.choice((0, 3, 9))) for name in every if rng.random() < (0.35 if "/t" in name or "/b" in name else 0.7)}
    inside = [name for name in there if rng.random() < 0.3]
    entries, data, at = b"", b"", 12 + 12 * len(inside)
    for name in inside:
        entries += struct.pack("<3I", name_hash(name), at + len(data), at + len(data) + len(there[name]))
        data += there.pop(name)
    there["p.pkg"] = struct.pack("<3I", at, len(data), len(inside)) + entries + data
    if rng.random() < 0.4:   # without files.toc every name is asked for on the cartridge, so the order of the folders shows
        there[files.TABLE] = struct.pack("<I", len(every)) + b"".join(struct.pack("<2I", name_hash(name), 1) for name in dict.fromkeys(every))
    for name, content in there.items():
        yield "file", "rom", name, "whole", content.hex() or "-"
    yield ("boot",)
    yield ("resources",)
    for _ in range(rng.randrange(20, 70)):
        what, name = rng.randrange(100), rng.choice(TEXTURES + TEXTURES + OTHERS)
        path = rng.choice(("", "", "", "", "rom:", "nodevice:")) + name
        if what < 45:
            folders = rng.sample(FOLDERS, rng.choice((0, 0, 0, 1, 2, 3)))
            yield "load", path, rng.getrandbits(1), rng.choice(KINDS), *folders
        elif what < 60:
            yield "HOLD", rng.random(), name, rng.getrandbits(1), rng.choice(KINDS)
        elif what < 85:
            yield "GIVE", rng.random()
        elif what < 88:
            yield "give", "nowhere.bin"
        elif what < 93:
            yield "push", rng.choice(FOLDERS)
        elif what < 96:
            yield ("pop",)
        elif what < 98:
            yield "mount", "p.pkg"
        else:
            yield "unmount", "p.pkg", 0
    yield ("GIVE ALL",)


def on_the_way(command):
    """Which resources are loaded is only known then. Each is given back as often as it was loaded, at the end those left too; what holds
    another gives it back by itself."""
    names = [name for name in files.names if loads[name] > 0]
    name = names[int(command[1] * len(names))] if names and command[0] in ("HOLD", "GIVE") else ""
    if command[0] == "HOLD":
        yield from [("hold", name, *command[2:])] * bool(name)
    elif command[0] == "GIVE":
        yield from [("give", name)] * bool(name)
    elif command[0] == "GIVE ALL":
        for name in names:
            yield from [("give", name)] * loads[name]
    else:
        if command[0] == "load" and "swap" in command[1] and names:
            yield "aim", names[0]
        yield command


if __name__ == "__main__":
    files.main("resource_requests", a_run, 100, on_the_way)
