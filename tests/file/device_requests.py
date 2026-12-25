#!/usr/bin/env python3
"""The file devices and pack mounting, ours (src/game/file) against the original's, on the same drawn requests.

The original boots its own devices (0x0011262C) in Unicorn from a made-up cartridge and answers through them. Only what
lies under them is replaced: the 3DS's file service, the allocator, the locks, and the loader thread, which is never
started. After each request its answer is compared, which files were opened on the cartridge, the mounted packs in order with their
counts, and the shared files with theirs. Every name and byte is made up here. Run by the test ledger (docs/testing.md), which sets
MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from harness.original import BSS, BSS_SIZE, DATA, FPSCR, MEMORY, MEMORY_SIZE, RETURN, STACK_TOP, Original  # noqa: E402
from packs import name_hash  # noqa: E402

uc = Original().uc
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
SP, LR, PC = arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR, arm.UC_ARM_REG_PC
ALLOCATOR, VTABLE, SCRATCH, HEAP = MEMORY, MEMORY + 0x100, MEMORY + 0x1000, MEMORY + 0x2000
TAKE, GIVE_BACK, FORCED, DONE = RETURN + 0x100, RETURN + 0x104, RETURN + 0x108, RETURN + 0x200
FAILED, GONE = 0x80001800, 0xC8804586   # results of the file service: any error; "not found" (module 0x11, description 390)
REGISTRY, MANAGER = 0x76F2E8, 0x76F2E0
LEVEL_PACKS = SCRATCH + 0x800

out, cartridge, handles, blocks, held, devices, names = [], {}, {}, {}, {}, {}, []
top = HEAP


def word(at):
    return struct.unpack("<I", uc.mem_read(at, 4))[0]


def put(at, *words):
    uc.mem_write(at, struct.pack(f"<{len(words)}I", *(w & 0xFFFFFFFF for w in words)))


def text_at(at):
    return bytes(uc.mem_read(at, 512)).split(b"\0")[0].decode() if at else ""


def arg(i):
    return uc.reg_read(R[i]) if i < 4 else word(uc.reg_read(SP) + 4 * (i - 4))


# --- what lies under the devices -------------------------------------------------------------------------------------------

def allocate(size):
    """Memory is never used twice, so what the original still reads after freeing it is as it was."""
    global top
    at, top = top, top + (size + 31 & ~15)
    if top > MEMORY + MEMORY_SIZE:
        raise SystemExit("the test's heap is full")
    uc.mem_write(at, b"\xA5" * size)
    blocks[at] = size
    return at


def give_back(at):
    if at and blocks.pop(at, None) is None:
        raise SystemExit(f"the original frees 0x{at:08X}, which it doesn't hold")
    return 0


def file_open():
    path = bytes(uc.mem_read(arg(1), 256)).decode("utf-16-le", "replace").split("\0")[0]
    out.append("opens " + path)
    if path not in cartridge:
        return FAILED
    handle = 2 * (len(handles) + 1)
    handles[handle] = path
    put(arg(0), handle)
    return 0


def file_size():
    kind, data = cartridge[handles[word(arg(0))]]
    if kind == "nosize":
        return FAILED
    put(arg(1), len(data), 0)
    return 0


def file_read():
    kind, data = cartridge[handles[word(arg(0))]]
    if kind in ("gone", "failed"):
        return GONE if kind == "gone" else FAILED
    size = len(data) - (kind == "short")
    if arg(3) != len(data):
        raise SystemExit("the original reads a part of a file")
    uc.mem_write(arg(2), data[:size])
    put(arg(1), size)
    return 0


def widened():
    """A character of a path as 16 bits, for the file service. The C library's own asks the thread for its language."""
    put(SCRATCH + 0xF0, uc.mem_read(arg(1), 1)[0])
    uc.mem_write(arg(0), bytes(uc.mem_read(SCRATCH + 0xF0, 2)))
    return 1


CALLED = {
    0x104C0A: lambda: int(uc.mem_read(arg(0), 1)[0] != 0), 0x104C30: widened,
    TAKE: lambda: allocate(arg(1)), GIVE_BACK: lambda: give_back(arg(1)),
    0x18F964: lambda: ALLOCATOR, 0x19E928: lambda: allocate(arg(0)), 0x30490C: lambda: give_back(arg(0)),
    0x151004: lambda: ALLOCATOR, 0x13AE20: lambda: 0, 0x107CB0: lambda: 0,                                      # its heaps; what to do at exit
    0x2FD658: lambda: 0, 0x2FE52C: lambda: 0, 0x13C7BC: lambda: 1, 0x13C7A8: lambda: 1,    # locks and events
    0x13C7D8: lambda: 1, 0x2FE060: lambda: 0,                                              # the loader thread
    0x422D24: file_open, 0x5C6410: file_size, 0x423FB8: lambda: 0, 0x423F30: file_read, 0x423100: lambda: 0,
    0x12DDD8: lambda: out.append("forced") or 0,
    **{DONE + 4 * i: lambda i=i: out.append(f"done {i}") or 0 for i in range(1, 8)},
}


def at_call(_uc, address, _size, _data):
    uc.reg_write(R[0], CALLED[address]())
    uc.reg_write(PC, uc.reg_read(LR))   # its lowest bit says whether the caller is Thumb code


for address in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=address, end=address)
DATA_AT_START = bytes(uc.mem_read(DATA, BSS + BSS_SIZE - DATA))


def call(function, *arguments):
    stack = arguments[4:]
    sp = STACK_TOP - 64 - (4 * len(stack) + 7 & ~7)
    if stack:
        put(sp, *stack)
    for r, value in zip(R, arguments):
        uc.reg_write(r, value & 0xFFFFFFFF)
    uc.reg_write(SP, sp)
    uc.reg_write(LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    try:
        uc.emu_start(function, RETURN, count=20_000_000)
    except UcError as error:
        raise SystemExit(f"the original stopped at 0x{uc.reg_read(PC):08X}: {error}") from None
    if uc.reg_read(PC) != RETURN:
        raise SystemExit(f"the original didn't return from 0x{function:08X}")
    return uc.reg_read(R[0])


def slot(thing, offset, *arguments):
    return call(word(word(thing) + offset), thing, *arguments)


# --- the requests, on the original's side ------------------------------------------------------------------------------------

def shown(name):
    return "" if name == "-" else name


def name_of(name, at=SCRATCH):
    """The game's own interned name of a text."""
    uc.mem_write(SCRATCH + 0x100, shown(name).encode() + b"\0")
    call(0x1B2D94, at, SCRATCH + 0x100)
    return at


def path_of(path):
    """A path as its device and its name (0x001B267C)."""
    uc.mem_write(SCRATCH + 0x200, shown(path).encode() + b"\0")
    put(SCRATCH + 0x40, SCRATCH + 0x200)
    call(0x1B267C, SCRATCH + 0x20, SCRATCH + 0x40)
    return SCRATCH + 0x20


def device(name):
    if name not in devices:
        devices[name] = call(0x13B984, word(REGISTRY), name_of(name, SCRATCH + 0x10))
    return devices[name]


def new():
    global top
    top = HEAP
    for kept in (cartridge, handles, blocks, held, devices, names):
        kept.clear()
    uc.mem_write(DATA, DATA_AT_START)
    uc.mem_write(ALLOCATOR, bytes(0x2000))
    put(ALLOCATOR, VTABLE)
    put(VTABLE + 0x20, TAKE, GIVE_BACK)


def boot():
    for initializer in (0x6A3988, 0x5ECD24):   # the empty names that code compares with
        call(initializer)
    call(0x11262C)
    out.append(f"table {uc.mem_read(device('binaries') + 0xC, 1)[0]}")


def taken(slot_number, good):
    if good and word(SCRATCH + 0x50):
        held[slot_number] = word(SCRATCH + 0x50)


def open_path(path, slot_number):
    pair = path_of(path)
    put(SCRATCH + 0x50, 0)
    good = call(0x51F124, word(REGISTRY), pair, SCRATCH + 0x50, 1, 0, 4, 3) & 0xFF
    taken(slot_number, good)
    out.append(f"found {good}")


def count(path):
    out.append(f"found {call(0x51F124, word(REGISTRY), path_of(path), 0, 1, 0, 4, 3) & 0xFF}")


def uncount(path, force):
    out.append(f"found {call(0x51EAC4, word(REGISTRY), path_of(path), force) & 0xFF}")


def drop(which, name, force):
    put(SCRATCH + 0x48, name_hash(shown(name)) if shown(name) else word(word(name_of("-")) + 0x10))
    out.append(f"status {slot(device(which), 0x20, SCRATCH + 0x48, force)}")


def info_block(exists):
    uc.mem_write(SCRATCH + 0x60, bytes([exists]) + bytes(31))
    put(SCRATCH + 0x90, 1)   # which fields are wanted: the size
    return SCRATCH + 0x60, SCRATCH + 0x90


def info_shown():
    return f"{uc.mem_read(SCRATCH + 0x60, 1)[0]} {word(SCRATCH + 0x68)}"


def info(path, exists):
    pair = path_of(path)
    good = call(0x51EB50, word(REGISTRY), pair, *info_block(exists)) & 0xFF
    out.append(f"found {good} {info_shown()}")


def ask(which, name, slot_number):
    at, name = device(which), name_of(name)
    put(SCRATCH + 0x50, 0)
    status = slot(at, 0x1C, name, SCRATCH + 0x50, 1, 0, 4, 3)
    taken(slot_number, status == 0)
    out.append(f"status {status}")


def stat(which, name, exists):
    at, name = device(which), name_of(name)
    status = slot(at, 0x18, name, *info_block(exists))
    out.append(f"status {status} {info_shown()}")


def read(slot_number):
    file = held[slot_number]
    at, size = slot(file, 0x14), slot(file, 0x18)
    out.append("bytes " + bytes(uc.mem_read(at, size)).hex())


def shut(which):
    at = device(which)
    slot(at, 0x10)
    out.append(f"open {slot(at, 0x14) & 0xFF}")


def start(which):
    at = device(which)
    out.append(f"good {slot(at, 0xC) & 0xFF}")
    out.append(f"open {slot(at, 0x14) & 0xFF}")


def pack_set(key):
    found = SCRATCH + 0xA0
    put(found, *[0] * 8)
    put(found + 0x10, ALLOCATOR)
    there = call(0x16CF00, word(MANAGER) + 4, name_of(key), found) & 0xFF
    packs, node = [], word(found + 8)
    while there and node:
        packs.append(text_at(word(word(node))))
        node = word(node + 4)
    out.append(" ".join([f"set {there}", *packs]))


def manager(function, name, *rest):
    return call(function, word(MANAGER), name_of(name), *rest) & 0xFF


def level_packs(key):
    """Before a level is read: its packs, and their twins for the time of the loading. The game object has the set's name."""
    if not word(LEVEL_PACKS):
        name_of("-", LEVEL_PACKS)
    call(0x132EF8, LEVEL_PACKS - 0x31C, name_of(key))


COMMANDS = {
    "new": new, "boot": boot, "open": open_path, "info": info, "ask": ask, "stat": stat, "count": count, "uncount": uncount, "drop": drop, "read": read, "shut": shut, "start": start,
    "file": lambda where, name, kind, data: cartridge.update({("rom:/" if where == "rom" else "data:/") + name: (kind, bytes.fromhex(shown(data)))}),
    "name": names.append, "set": pack_set,
    "close": lambda n: slot(held.pop(n), 4),
    "mount": lambda pack: out.append(f"good {manager(0x1B2660, pack)}"),
    "unmount": lambda pack, force: out.append(f"gone {manager(0x16D2AC, pack, force)}"),
    "level_packs": level_packs, "level_is_read": lambda: call(0x1335C0, LEVEL_PACKS - 0x31C),
    "sweep": lambda: call(0x16D428, word(MANAGER)),
    "lock": lambda pack, locked: out.append(f"there {manager(0x1902C0, pack, locked)}"),
    "mounted": lambda pack: out.append(f"there {manager(0x19024C, pack)}"),
    "request": lambda pack, done: manager(0x16CC84, pack, 0, 0, DONE + 4 * done if done else 0),
    "serve": lambda: out.append(f"good {call(0x151674, word(MANAGER)) & 0xFF}"),
}


SHOW_TOO = []   # what a test built on this one shows besides (tests/resource/resource_requests.py)


def show():
    """What a request leaves: the mounted packs in order, and the shared files."""
    packs = device("packs")
    listed = word(packs + 0x18)
    for i in range(word(packs + 0x1C)):
        pack = word(listed + 4 * i)
        mounts, files = struct.unpack("<ii", uc.mem_read(pack + 4, 4) + uc.mem_read(pack + 0x7C, 4))
        out.append(f"pack {text_at(word(word(pack + 0xC)))} {mounts} {files} {uc.mem_read(pack + 0x78, 1)[0]}")
    shared = device("binaries") + 0x68
    uses = {}
    size = word(shared + 4)
    for node in filter(None, struct.unpack(f"<{size}I", uc.mem_read(word(shared), 4 * size) if size else b"")):
        while node:
            uses[word(node)] = word(word(node + 4) + 4)
            node = word(node + 8)
    out.extend(f"uses {name} {uses[name_hash(name)]}" for name in names if name_hash(name) in uses)
    if uses.keys() - set(map(name_hash, names)):
        raise SystemExit("the original shares a file under a name the test didn't give")


# --- the draws -----------------------------------------------------------------------------------------------------------------

FILES = [f"dir{i % 3}/f{i}.bin" for i in range(14)]
PACKS = [f"packs/p{i}.pkg" for i in range(7)]
TWINS = [f"packs/p{i}_discardables.pkg" for i in range(4)]
SYSTEM = ["packs/system/system.pkg", "packs/system/system_discardables.pkg"]
TABLE, SETS = "system/files.toc", "system/pkg/pack_sets.bpsi"
DEVICES = ["rom", "savedata", "packs", "binaries_queue", "binaries"]


def drawn_pack(rng):
    inside = rng.sample(FILES, rng.randrange(0, 9))
    if inside and rng.random() < 0.1:
        inside.append(inside[0])   # one name twice: the last is found
    entries, data, at = b"", b"", 12 + 12 * len(inside)
    for name in inside:
        part = rng.randbytes(rng.choice((0, 4, 8, 20)))
        entries += struct.pack("<3I", name_hash(name), at + len(data), at + len(data) + len(part))
        data += part
    whole = struct.pack("<3I", at, len(data), len(inside)) + entries + data
    return whole[:rng.randrange(0, at)] if rng.random() < 0.06 else whole


def drawn_sets(rng, keys):
    def text(s):
        return struct.pack("<I", len(s) + 1) + s.encode() + b"\0"
    data = struct.pack("<3I", 0, 0, len(keys))
    for key in keys:
        packs = rng.sample(PACKS, rng.randrange(0, 5))
        data += text(key) + struct.pack("<I", len(packs)) + b"".join(text(p) for p in packs)
    return data


def a_run(rng):
    yield ("new",)
    every = FILES + PACKS + TWINS + SYSTEM + [TABLE, SETS, "nowhere.bin"]
    for name in every:
        yield "name", name
    broken = rng.random() < 0.3
    keys = [f"set{i}" for i in range(rng.randrange(0, 5))]
    contents = {name: drawn_pack(rng) for name in PACKS + TWINS + SYSTEM if rng.random() < 0.9}
    contents.update({name: rng.randbytes(rng.choice((0, 1, 7, 32))) for name in FILES if rng.random() < 0.5})
    contents[SETS] = drawn_sets(rng, keys)
    if rng.random() < 0.85:   # the gate; without it every name may be asked for
        listed = [(name_hash(n), rng.randrange(1000)) for n in every if rng.random() < 0.85]
        contents[TABLE] = struct.pack("<I", len(listed)) + b"".join(struct.pack("<2I", *pair) for pair in listed)
        if rng.random() < 0.05:
            contents[TABLE] = contents[TABLE][:rng.randrange(0, 4)]
    for name, data in contents.items():
        kind = rng.choice(("nosize", "short", "gone", "failed")) if broken and data and rng.random() < 0.3 else "whole"
        yield "file", "rom", name, kind, data.hex() or "-"
    for name in rng.sample(FILES, 4):
        yield "file", "save", name, "whole", rng.randbytes(5).hex()
    yield ("boot",)
    for key in (*keys, "set9"):
        yield "set", key

    slots = {}   # which device's file each holds
    free = iter(range(10_000))
    waiting = 0
    for _ in range(rng.randrange(20, 90)):
        what = rng.randrange(100)
        pack = rng.choice(PACKS + PACKS + SYSTEM + ["packs/none.pkg"])
        file = rng.choice(every if rng.random() < 0.15 else FILES)
        if what < 22:
            n = next(free)
            slots[n] = "binaries"
            yield "open", rng.choice(("", "", "", "", "binaries:", "rom:", "savedata:", "packs:", "nodevice:", ":")) + file, n
        elif what < 28:
            n, which = next(free), rng.choice(DEVICES)
            slots[n] = which
            yield "ask", which, rng.choice((file, file, file, "-")), n
        elif what < 34:
            yield "info", rng.choice(("", "", "rom:", "packs:", "nodevice:")) + file, rng.getrandbits(1)
        elif what < 36:
            path = rng.choice(("", "", "", "binaries:", "packs:")) + file
            yield "count", path
            if rng.random() < 0.5:
                yield "uncount", path, rng.getrandbits(1)
        elif what < 38:
            yield "uncount", rng.choice(("", "", "", "binaries:", "packs:", "rom:", "nodevice:")) + file, rng.getrandbits(1)
        elif what < 39:
            yield "drop", rng.choice(DEVICES), rng.choice((file, file, file, "-")), rng.getrandbits(1)
        elif what < 43:
            yield "stat", rng.choice(DEVICES), rng.choice((file, file, file, "-")), rng.getrandbits(1)
        elif what < 58:
            yield "CLOSE", rng.random()
        elif what < 72:
            yield "mount", pack
        elif what < 82:
            yield "unmount", pack, int(rng.random() < 0.15)
        elif what < 86:
            yield ("sweep",)
        elif what < 90:
            yield "lock", pack, rng.getrandbits(1)
        elif what < 92:
            yield "mounted", pack
        elif what < 97:
            many = rng.choice((1, 2, 3, 5)) if rng.random() < 0.97 else rng.randrange(120, 150)   # the ring holds 128
            for _ in range(many):
                yield "request", rng.choice((*PACKS, "-")), rng.randrange(8)
            waiting += many
            if rng.random() < 0.8:
                yield ("serve",)
        elif what < 98 and keys:
            yield "level_packs", rng.choice((*keys, "set9"))
            if rng.random() < 0.8:
                yield ("level_is_read",)
        elif what < 99:
            which = rng.choice(("packs", "rom", "savedata"))
            yield "shut", which
            if rng.random() < 0.8:
                yield "start", which
    yield ("CLOSE ALL",)
    yield ("sweep",)
    yield "shut", "binaries"
    yield "shut", "binaries_queue"


def close_some(command):
    """Which files are open is only known on the way."""
    if command[0] == "CLOSE":
        n = sorted(held)[int(command[1] * len(held))] if held else None
        # Not read when another user has closed it: the original would read freed memory.
        return [("read", n)] * bool(held and slot(held[n], 8)) + [("close", n)] * bool(held)
    if command[0] == "CLOSE ALL":
        return [("close", n) for n in sorted(held)]
    return [command]


def main(label="device_requests", a_run=a_run, runs=400, on_the_way=close_some):
    rng = random.Random(label)
    program = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    requests, kinds = 0, {}
    lines, commands, theirs = [], [], []
    for number in range(runs):
        for command in a_run(rng):
            for one in on_the_way(command):
                out.clear()
                COMMANDS[one[0]](*one[1:])
                if one[0] not in ("new", "file", "name"):
                    show()
                    for more in SHOW_TOO:
                        more()
                    requests += 1
                    kinds[one[0]] = kinds.get(one[0], 0) + 1
                lines.append(" ".join(map(str, one)))
                commands.append((number, one))
                theirs.append(list(out))
    ours = program.communicate("\n".join(lines) + "\n")[0].splitlines()
    if program.returncode:
        raise SystemExit(f"our program stopped with {program.returncode}")
    at = 0
    for (number, command), wanted in zip(commands, theirs):
        got = ours[at:at + len(wanted)]
        if got != wanted:
            first = next(i for i in range(len(wanted)) if i >= len(got) or got[i] != wanted[i])
            raise SystemExit(f"run {number}, {command}, line {first} of {len(wanted)}:\n  the original: {wanted[first]}\n"
                             f"  ours:         {got[first] if first < len(got) else 'nothing'}")
        at += len(wanted)
    if at != len(ours):
        raise SystemExit(f"ours says {len(ours) - at} lines more, first: {ours[at]}")
    print(f"{runs} runs, {requests} requests answered as the original does ({', '.join(f'{n} {k}' for k, n in sorted(kinds.items()))})")


if __name__ == "__main__":
    main()
