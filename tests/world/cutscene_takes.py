#!/usr/bin/env python3
"""A cutscene's take, ours (src/game/world/cutscene.h) against the original's: drawn files are read (0x1761BC), some of which end early, and the scene is stepped (0x1BAB74) with the
camera and what it looks at at drawn places, for where it is heard from. Compared bit by bit. Every text and number is made up. Run by the test ledger, which sets MSR_PROGRAM.

Written here in place of the original: opening the file (0x191690), its pack, the cast, of which it finds no one, and in the step what the actors, the camera and the sounds do.
So an actor's own rows are only passed by; cutscenes_in_play has them, and the step's time, for a real one."""
from pathlib import Path
import struct
import sys

sys.path.append(str(Path(__file__).resolve().parents[1] / "file"))
import device_requests as files  # noqa: E402

uc, put, word, call = files.uc, files.put, files.word, files.call
arm = files.arm
at = {}
SPEED_ONE = 0x3F800000


def zeros(size):
    place = files.allocate(size)
    uc.mem_write(place, bytes(size))
    return place


def opened():
    stream, data = files.arg(0), at["data"]
    call_inside(0x1D1240, stream, 0, 0)
    call_inside(0x1D1378, stream, at["bytes"], len(data), 1)
    return 1


def call_inside(function, *arguments):
    """A call of the original's from a stand-in: the registers are put back."""
    kept = {r: uc.reg_read(r) for r in (*(getattr(arm, f"UC_ARM_REG_R{i}") for i in range(13)), files.SP, files.LR, arm.UC_ARM_REG_CPSR)}
    sp = kept[files.SP] - 0x200 & ~7
    for r, value in zip(files.R, arguments):
        uc.reg_write(r, value)
    uc.reg_write(files.SP, sp)
    uc.reg_write(files.LR, INSIDE)
    uc.emu_start(function, INSIDE, count=1_000_000)
    for r, value in kept.items():
        uc.reg_write(r, value)


def heard():
    files.out.append("ear " + " ".join(f"{word(files.arg(1) + 4 * i):08x}" for i in range(3)))
    return 0


def nothing():
    return 0


INSIDE, STEPS = files.RETURN + 0x600, files.RETURN + 0x604
for address, answer in {
        0x191690: opened, 0x19C5C8: lambda: 1, 0x19CBA0: nothing, 0x19DC34: nothing, 0x1829FC: nothing, 0x183D9C: nothing, 0x1B972C: nothing, 0x1901B0: nothing, 0x19B1B4: nothing,
        0x1B17B8: nothing,
        0x1D846C: lambda: 9999, 0x1D849C: lambda: put(files.arg(3), SPEED_ONE) or 1, 0x1D83EC: lambda: at["action"], 0x1ED108: nothing, 0x1D8444: nothing, 0x1D8414: nothing, 0x1EAFA0: nothing,
        0x1D7B50: nothing, 0x19B850: nothing, STEPS: nothing, 0x1B2090: heard}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def begin():
    files.new()
    at.clear()
    for initializer in (0x6A3988, 0x5ECD24):
        call(initializer)
    at.update(action=zeros(8))
    uc.mem_write(at["action"] + 4, b"\1")      # it repeats, so the take isn't over
    put(0x76F360, zeros(0x400))
    put(0x76F320, zeros(0xC48))
    for place in (0x1BAEC4, 0x1BB190, 0x1BB194):
        put(word(place), zeros(0x400))
    at["take"] = zeros(0x20C)
    call(0x17818C, at["take"])


def text(offset):
    return files.text_at(word(at["take"] + offset))


def read(data):
    begin()
    at["data"] = bytes.fromhex(data)
    at["bytes"] = files.allocate(len(at["data"]) + 1)
    uc.mem_write(at["bytes"], at["data"])
    name = zeros(0x14)
    call(0x1912A8, name, files.SCRATCH + 0x7F0)
    take = at["take"]
    files.out.append(f"good {call(0x1761BC, take, name, 0) & 0xFF}")
    files.out.extend(f"text {text(offset)}" for offset in (0x68, 0xA4, 0xB8, 0xCC, 0xE0))
    files.out.append(f"camera {files.text_at(word(word(take + 0x34)))}")
    files.out.append("on" + "".join(" " + files.text_at(word(word(word(take + 0x50) + 12 * i))) for i in range(word(take + 0x54))))
    files.out.append("flags " + " ".join(str(uc.mem_read(take + offset, 1)[0]) for offset in (0x108, 0x109, 0x208, 0x12C, 0x12D, 0x1A5, 0x1A7, 0x158)))
    files.out.append("numbers " + " ".join(f"{word(take + offset):08x}" for offset in (0x10C, 0x110, 0x114, 0x130, 0x134, 0x138, 0x148, 0x14C, 0x150)))


def ear(*numbers):
    take = at["take"]
    if "steers" not in at:
        entity, camera, steers, actor = zeros(0x200), zeros(0x100), zeros(0x400), zeros(0x38)
        table, holds, looks = zeros(0x80), zeros(0x10), zeros(0x100)
        put(table + 0x54, STEPS)
        put(camera, table)
        put(camera + 0x30, looks)
        put(looks + 0xEC, zeros(0x100))
        put(holds + 8, camera)
        put(take + 0x160, holds)
        holds = zeros(0x10)
        put(holds + 8, steers)
        put(take + 0x164, holds)
        put(entity + 0x15C, zeros(0x200))
        put(actor, entity)
        put(take + 0x100, actor)
        put(take + 0xC, 0)
        put(take + 8, 0)
        uc.mem_write(take + 0xF4, b"\1")
        at["steers"] = steers
    values = [int(each, 16) for each in numbers]
    put(at["steers"] + 0x34, *values[:3])
    put(at["steers"] + 0x304, *values[3:])
    uc.reg_write(arm.UC_ARM_REG_S0, 0x3D088889)   # the time, which says nothing here
    call(0x1BAB74, take)
    files.out[-1] += f" share {word(take + 0x154):08x}"


files.COMMANDS.clear()
files.COMMANDS.update({"read": read, "ear": ear})
files.show = lambda: None


def bits(value):
    return f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}"


def a_file(rng):
    def text(chance=0.5):
        return (rng.choice(("one", "Two.Three", "a/b.c", "x")) if rng.random() < chance else "").encode() + b"\0"

    def flag():
        return bytes([rng.random() < 0.5])

    def floats(count, *often):
        return b"".join(struct.pack("<f", rng.choice(often) if often and rng.random() < 0.5 else rng.uniform(-900, 900)) for _ in range(count))
    data = b"MSCU" + bytes(4) + text() + text() + b"\0\0" + b"".join(text() for _ in range(4)) + flag() + flag() + flag() + floats(3) + flag()
    data += struct.pack("<f", rng.choice((200.0, 50.0, -20.0, 900.0))) + floats(2, -1.0, 100.0) + flag() + flag()
    actors = rng.randrange(4)
    data += struct.pack("<i", actors)
    for _ in range(actors):
        data += text(1) + flag() + text() + flag() + text() + text() + struct.pack("<i", rng.randrange(-1, 90))
    data += text(0.7)
    turned_on = rng.choice((0, 0, 1, 3))
    data += struct.pack("<i", turned_on) + b"".join(text(1) for _ in range(turned_on)) + bytes(4)
    rest = [floats(1, -1.0), floats(1, -1.0), floats(1, -1.0), *(flag() for _ in range(5))]
    return (data + b"".join(rest[:rng.choice((8, 8, 8, *range(8)))])).hex()


def a_run(rng):
    yield "read", a_file(rng)
    for _ in range(12):
        near = rng.choice((900, 900, 60))
        yield "ear", *(bits(rng.uniform(-near, near)) for _ in range(6))


if __name__ == "__main__":
    files.main("cutscene_takes", a_run, 150, lambda command: [command])
