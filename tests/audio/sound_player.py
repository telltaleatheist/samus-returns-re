#!/usr/bin/env python3
"""The sound effects' player (src/game/sound/sound_player.h) against the original's: drawn effects are loaded, begun at a place and everywhere,
moved, faded and ended, groups change, the ear moves, and steps are taken. After each call everything is compared: the answer, which handle, sound
and voice each has, its volume, sides, pitch and filter, what is counted for its name, and what is over.

The original runs whole: 0x1275C8, 0x51D8DC, 0x1B1A7C, 0x51C578, 0x1511E0, 0x16C948, 0x1B1CA8, 0x1B237C, 0x1E490C, 0x51D620 and what they call, with
nn::snd's voices (0x1ADE98). Stood in for: memory, locks, the resource manager (0x1B17B8, 0x18FA6C), the DSP's shared memory, and the DSP: how far
each voice has played is told to it as our mixer has it. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from audio.cwav import drawn  # noqa: E402
from harness.original import FPSCR, MEMORY, RETURN, STACK_TOP, Original  # noqa: E402

uc = Original().uc
import unicorn  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

RETURNS = bytes.fromhex("1eff2fe1")
GAME, DEVICE = MEMORY, MEMORY + 4
CLOCK, NN, DRIVERS, SCRATCH, HEAP = MEMORY + 0x3000, MEMORY + 0x4000, MEMORY + 0x6000, MEMORY + 0x9000, MEMORY + 0x10000
POOL, SOUNDS = 0x7C9D64, 0x771F20
S = [getattr(arm, f"UC_ARM_REG_S{i}") for i in range(6)]
R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
free_from, given = HEAP, RETURN + 0x100


def get(form, at):
    out = struct.unpack("<" + form, uc.mem_read(at, struct.calcsize("<" + form)))
    return out[0] if len(out) == 1 else out


def put(form, at, *values):
    uc.mem_write(at, struct.pack("<" + form, *values))


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def allocate(size):
    global free_from
    at = free_from
    free_from += size + 15 & ~7
    uc.mem_write(at, bytes(size))
    return at


def stand_in(address, does=None):
    """The function returns at once; what `does` answers is in r0."""
    uc.mem_write(address, RETURNS)

    def run(*_):
        answer = does(*(uc.reg_read(r) for r in R))
        if answer is not None:
            uc.reg_write(R[0], answer)
    if does:
        uc.hook_add(unicorn.UC_HOOK_CODE, run, begin=address, end=address)


def callable_at(does):
    global given
    given += 8
    stand_in(given, does)
    return given


def call(function, *arguments, floats=(), until=RETURN):
    rest = arguments[4:]
    sp = STACK_TOP - 0x100
    uc.reg_write(arm.UC_ARM_REG_SP, sp)
    uc.mem_write(sp, struct.pack(f"<{len(rest)}I", *rest))
    for register, value in zip(R, arguments):
        uc.reg_write(register, value & 0xFFFFFFFF)
    for register, value in zip(S, floats):
        uc.reg_write(register, value)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    try:
        uc.emu_start(function, until, count=5_000_000)
    except unicorn.UcError as error:
        sys.exit(f"the original stopped at 0x{uc.reg_read(arm.UC_ARM_REG_PC):X} in 0x{function:X}: {error}, from 0x{uc.reg_read(arm.UC_ARM_REG_LR):X}")
    if uc.reg_read(arm.UC_ARM_REG_PC) != until:
        sys.exit(f"the original didn't return from 0x{function:X}: at 0x{uc.reg_read(arm.UC_ARM_REG_PC):X}")
    return uc.reg_read(R[0])


# ---- what stands around it

def crc(name):
    """0x1D0248"""
    value = 0xFFFFFFFF
    for each in name.encode():
        value ^= each
        for _ in range(8):
            value = value >> 1 ^ (0xEDB88320 if value & 1 else 0)
    return value


names, resources = {}, {}


def name_at(name):
    """Where a pointer to the name's entry is: the entry has the text's address, at 0x10 the hash, at 0x14 the uses."""
    if name not in names:
        entry, text = allocate(0x20), allocate(len(name) + 1)
        uc.mem_write(text, name.encode() + b"\0")
        put("I", entry, text), put("I", entry + 0x10, crc(name)), put("I", entry + 0x14, 1)
        names[name] = allocate(4)
        put("I", names[name], entry)
    return names[name]


def text(at):
    data = bytes(uc.mem_read(at, 0x100))
    return data[:data.index(0)].decode()


cartridge = {}


def load(_manager, name, _group, kind):
    assert kind == 0xB
    if name not in made_of:
        raise RuntimeError("a name that nobody made")
    path = made_of[name]
    if path not in cartridge:
        return 0
    if path not in resources:
        data = cartridge[path]
        at, its_file, its_bytes = allocate(0x20), allocate(8), allocate(len(data))
        uc.mem_write(its_bytes, data)
        put("I", its_file, FILE_TABLE), put("I", its_file + 4, its_bytes)
        lengths[its_file] = len(data)
        put("I", at + 4, 0), put("I", at + 8, crc(path)), put("I", at + 0xC, its_file)
        resources[path] = at
    put("I", resources[path] + 4, get("I", resources[path] + 4) + 1)
    return resources[path]


def give_back(_manager, resource, *_):
    left = get("I", resource + 4) - 1
    assert left >= 0
    put("I", resource + 4, left)
    if not left:
        del resources[next(path for path, at in resources.items() if at == resource)]
    return left


made_of, lengths = {}, {}


def intern(to, string, *_):
    made_of[to] = text(get("I", string))
    return to


def assign(to, source, *_):
    put("I", to, get("I", source))
    return to


reading = [b"", 0]


def read(_stream, to, size, *_):
    data = reading[0][reading[1]:reading[1] + size]
    uc.mem_write(to, data)
    reading[1] += size
    return len(data)


MEMORY_TABLE, MEMORY_OBJECT, FILE_TABLE, STREAM_TABLE = SCRATCH, SCRATCH + 0x40, SCRATCH + 0x80, SCRATCH + 0xC0
put("I", MEMORY_TABLE + 0x20, callable_at(lambda _self, size, *_: allocate(size)))
put("I", MEMORY_TABLE + 0x24, callable_at(lambda *_: None))
put("I", MEMORY_OBJECT, MEMORY_TABLE)
put("I", FILE_TABLE + 0x14, callable_at(lambda its, *_: get("I", its + 4)))
put("I", FILE_TABLE + 0x18, callable_at(lambda its, *_: lengths[its]))
put("I", STREAM_TABLE + 0x2C, callable_at(read))
stand_in(0x18F964, lambda *_: MEMORY_OBJECT)
for lock in (0x2FD65C, 0x2FE52C, 0x2FD0C8, 0x2FD7E4):
    stand_in(lock)
for shared in (0x1F4328, 0x204A28, 0x204A74, 0x204A34, 0x1E2BFC, 0x59A1C0):   # the DSP's memory, the cache, and the streams' step
    stand_in(shared)
stand_in(0x1F3E8C, lambda *_: 0)
stand_in(0x1B17B8, load)
stand_in(0x18FA6C, give_back)
stand_in(0x1B2EBC, intern)
stand_in(0x1B3180)
stand_in(0x1D0DD4, assign)
stand_in(0x1D13D4, lambda at, *_: put("I", at, STREAM_TABLE))
for opening in (0x1912A8, 0x190668, 0x1906A8, 0x1D1240, 0x1D12C0, 0x1D1414):
    stand_in(opening)
stand_in(0x191690, lambda *_: 1)
stand_in(0x53837C)   # the time since the last step, which is told to it
put("I", 0x76F2D8, SCRATCH + 0x100)
put("I", 0x76F368, CLOCK)
put("I", 0x76F340, GAME)
put("I", 0x7049EC, SCRATCH + 0x200)
put("I", 0x708990, get("I", name_at("nothing")))
put("I", 0x708170, get("I", name_at("DEFAULT")))
put("I", 0x70967C, SCRATCH + 0x240)

# nn::snd's 24 voices, each with its driver's part.
for i in range(24):
    put("I", POOL + 4 * (0x637 + i), NN + 0x80 * i)
    put("I", NN + 0x80 * i, i), put("I", NN + 0x80 * i + 0x68, DRIVERS + 0x100 * i), put("I", DRIVERS + 0x100 * i, i)


def begin_player(limits):
    call(0x1275C8, GAME)
    # As 0x59ACA8 leaves it, which also starts the DSP and the threads.
    one = bits(1)
    put("9I", DEVICE + 0x1CF4, 0, 0, 0, 0, 0, bits(-1), 0, one, 0), put("7I", DEVICE + 0x1D18, one, 0, 0, one, 0, 0, bits(0.95))
    put("I", DEVICE + 0x1D34, 0)
    for i in range(6):
        for at, value in ((0x1D6C, one), (0x1D9C, one), (0x1D84, 0), (0x1DB4, one)):
            put("I", DEVICE + at + 4 * i, value)
    for i in range(16):
        slot = DEVICE + 100 * i
        voice = call(0x1ADE98, 0x80, 0)
        call(0x1E2BD0, voice, 1)
        uc.mem_write(slot, bytes(100))
        put("I", slot, voice), put("B", slot + 0x15, 3), put("B", slot + 0x2D, 3), put("B", slot + 0x55, 1)
        put("I", slot + 0x44, one), put("I", slot + 0x50, bits(10000)), put("I", slot + 0x5C, i)
    put("BB", GAME + 0x1EE5, 1, 1)
    put("I", GAME + 0x1EF4, 0x21)                     # 0x51CE14
    reading[:] = [limits, 8]                          # 0x1D1240 goes past the first eight
    call(0x51D8DC, GAME + 0x1F70)


# ---- the calls

handles = {}


def handle_of(number):
    """The handle with that number, or 0 as the callers do with one that is another's by now."""
    at = handles.get(number, 0)
    return at if at and get("I", at + 0xC) == number else 0


def begun():
    where, number = get("II", SCRATCH + 0x300)
    if where:
        assert get("I", where) == where - 8
        handles[number] = where - 8
    return number if where else 0


def original(words):
    what, given_with = words[0], words[1:]
    number = lambda i: int(given_with[i], 16)  # noqa: E731
    if what == "file":
        cartridge[given_with[0]] = bytes.fromhex(given_with[1])
    elif what == "load":
        return call(0x1B1A7C, GAME, name_at(given_with[0]), name_at(given_with[0]))
    elif what == "unload":
        return call(0x51C578, GAME, name_at(given_with[0]))
    elif what == "end_all":
        call(0x1511E0, GAME, number(0), number(1))
    elif what in ("begin", "begin_at"):
        file, limited_as = name_at(given_with[0]), name_at(given_with[1])
        volume, pitch, fade, group, repeats, now = (number(i) for i in range(2, 8))
        put("I", CLOCK + 0x24, now)
        if what == "begin":
            call(0x16C948, SCRATCH + 0x300, GAME, group, file, repeats, limited_as, floats=(volume, pitch, fade))
        else:
            put("3I", SCRATCH + 0x320, *(number(i) for i in range(8, 11)))
            near, far = number(11), number(12)
            call(0x1B1CA8, SCRATCH + 0x300, GAME, group, file, SCRATCH + 0x320, repeats, limited_as, floats=(volume, near, far, pitch, fade))
        return begun()
    elif what == "stop":
        if handle_of(number(0)):
            call(0x1B237C, GAME, handle_of(number(0)))
    elif what == "fade":
        call(0x1E490C, GAME, handle_of(number(0)), floats=(number(1), number(2)))
    elif what in ("volume", "pitch"):
        if handle_of(number(0)):
            call(0x19BB6C if what == "volume" else 0x19BC68, handle_of(number(0)), floats=(number(1),))
    elif what == "place":
        put("3I", SCRATCH + 0x320, *(number(i) for i in range(1, 4)))
        if handle_of(number(0)):
            call(0x19BC04, handle_of(number(0)), SCRATCH + 0x320)
    elif what == "reach":
        if handle_of(number(0)):
            call(0x1E9B58, handle_of(number(0)), floats=(number(2), number(1)))
    elif what == "group":
        call(0x13AF84, GAME, number(0), floats=(number(1), number(2)))
    elif what in ("hold", "silence"):
        put("I", SCRATCH + 0x320, number(0))
        call(0x1274E8 if what == "hold" else 0x1510D8, GAME, number(1), SCRATCH + 0x320)
    elif what == "master":
        call(0x51D37C, GAME, floats=(number(0),))
    elif what == "muffle":
        call(0x51D560, GAME, number(0), floats=(number(1),))
    elif what == "ear":
        for i in range(9):
            put("I", SCRATCH + 0x320 + 4 * i, number(i))
        call(0x1B2090, GAME, SCRATCH + 0x320, SCRATCH + 0x32C, SCRATCH + 0x338)
    elif what == "goes":
        put("B", GAME + 0x1EE6, number(0))
    elif what == "step":
        put("I", DEVICE + 0x1F18, number(0))
        call(0x597A60, DEVICE, until=GROUPS_END)
        call(0x51D620, GAME, floats=(number(0),))
    return 0


def played(said):
    """The DSP's part: each voice's two buffers as our mixer has them."""
    for i, pair in enumerate(said.split()[1:]):
        slot = DEVICE + 100 * i
        voice = get("I", slot)
        driver, chain = get("I", voice + 0x68), []
        for at, status in ((slot + 4, int(pair[0])), (slot + 0x1C, int(pair[1]))):
            put("B", at + 0x11, status)
            if status != 3:
                chain.append(at)
        put("I", driver + 0x30, chain[0] if chain else 0)
        for at, after in zip(chain, chain[1:] + [0]):
            put("I", at + 0x14, after)


def show():
    index = lambda at: (at - SOUNDS) // 100  # noqa: E731
    listed = lambda at: [get("I", get("I", DEVICE + at) + 4 * i) for i in range(get("I", DEVICE + at + 4))]  # noqa: E731
    hexed = lambda form, at: "".join(f" {v:x}" for v in struct.unpack("<" + form, uc.mem_read(at, struct.calcsize("<" + form))))  # noqa: E731
    out = ["playing" + "".join(f" {(h - DEVICE - 0x1F94) // 16}:{index(get('I', h + 4))}" for h in listed(0x2114))]
    sounds = listed(0x1D3C)
    out.append("sounds" + "".join(f" {index(at)}" for at in sounds))
    heard = listed(0x1D54)
    out.append("heard" + "".join(f" {index(at)}" for at in heard))
    for at in sounds:
        line = f"sound {index(at)} {get('i', at) if at in heard else -1} {get('I', at + 0x50)} {get('B', at + 0x54)}{get('B', at + 0x58)}{get('B', at + 0x59)}"
        line += hexed("4I", at + 4) + hexed("3I", at + 0x1C) + hexed("6I", at + 0x30)
        out.append(line + (hexed("I", at + 0x14) if get("B", at + 0x58) else "") + hexed("I", at + 0x5C))
    for i in range(16):
        slot = DEVICE + 100 * i
        voice = get("I", slot)
        is_free = get("B", slot + 0x55)
        line = f"voice {is_free}{get('B', slot + 0x40)}{get('B', slot + 0x42)}{get('B', slot + 0x60)} state {get('B', voice + 4)}" + hexed("I", slot + 0x44) + hexed("I", voice + 0x64)
        if not is_free:
            gains = get("12I", voice + 0x34)
            assert gains[2:4] == gains[:2] or gains[2:4] == (0, 0)   # the rear as the front, but for a voice that was just begun
            line += hexed("3I", slot + 0x34) + hexed("3I", slot + 0x48) + hexed("I", voice + 0x1C) + f" {gains[0]:x} {gains[1]:x}" + (" %d %d" % get("hh", voice + 8) if get("B", voice + 7) else "")
        out.append(line)
    limits = [get("3I", get("I", GAME + 0x1F74) + 12 * i) for i in range(get("I", GAME + 0x1F78))]
    out.append("limits" + "".join(f" {name:x}:{most}:{now}" for name, most, now in limits))
    out.append("groups" + hexed("2I", GAME + 0x2190) + "".join(hexed("I", at + 4 * i) for i in range(6) for at in (GAME + 0x2148, DEVICE + 0x1D6C, DEVICE + 0x1D84, DEVICE + 0x1D9C)))
    out.append(f"filter {get('i', GAME + 0x1EF8)} {get('i', GAME + 0x1EFC)} {get('i', GAME + 0x1F00)}" + hexed("2I", GAME + 0x1F04) + hexed("I", DEVICE + 0x1D34)
               + hexed("3I", DEVICE + 0x1CF4) + hexed("3I", DEVICE + 0x1D18))
    out.append(f"next {get('I', DEVICE + 0x1DD0)} {get('I', 0x70953C)} {get('I', 0x76F370)}")
    out.append(f"files {get('I', GAME + 0x21A4)} leaving {get('I', GAME + 0x21F8)}")
    return out



# ---- the draws

LIMITS = (("ONE", 1), ("DEFAULT", 14), ("TWO", 2), ("NEVER", 0))
FILES = [f"drawn/{which}.wav" for which in ("One", "two", "three", "four", "five", "six")] + ["drawn/missing.wav", "Drawn\\Seven.wav"]


class Draw:
    def __init__(self, seed):
        self.rng = random.Random(seed)
        self.now, self.begun, self.next, self.leaving = 1.0, [0], [], False

    def real(self, *choices):
        """One of these, or something between the least and the most."""
        value = self.rng.choice(choices) if self.rng.random() < 0.6 else self.rng.uniform(min(choices), max(choices))
        return f"{bits(value):x}"

    def place(self):
        return " ".join(self.real(-3000, 0, 3000) if self.rng.random() < 0.2 else self.real(-600, 0, 600) for _ in range(3))

    def which(self):
        return f"{self.rng.choice(self.begun[-12:]):x}"

    def effect(self):
        rng = self.rng
        group = rng.choice((0, 0, 0, 0, 1, 2, 3, 4, 5))
        file = rng.choice(FILES[:6]) if rng.random() < 0.95 else rng.choice(FILES)
        limit = rng.choice(("DEFAULT", "DEFAULT", "DEFAULT", "ONE", "TWO", "NEVER", "ANOTHER"))
        return (f"{file} {limit} {self.real(0, 0.3, 0.6, 1, -0.5) if rng.random() < 0.2 else self.real(0.3, 0.6, 1)} {self.real(0.5, 1, 1, 1.3, -0.1)} "
                f"{self.real(0, 0, 0, 0.1)} {group} {int(rng.random() < 0.4)} {bits(self.now):x}")

    def call(self):
        if self.next:
            return self.next.pop()
        rng, kind = self.rng, self.rng.random()
        if kind < 0.18:
            return "begin " + self.effect()
        if kind < 0.42:
            near = rng.choice((300, 600, 0, 500))
            far = near + rng.choice((800, 2400, 0, -100))
            return f"begin_at {self.effect()} {self.place()} {bits(near):x} {bits(far):x}"
        if kind < 0.62:
            delta = rng.choice((1 / 60, 1 / 60, 1 / 30, 0.2))
            self.now += delta
            return f"step {bits(delta):x}"
        if kind < 0.76:
            return f"mix {rng.choice((1, 3, 4, 7)):x}"
        if kind < 0.79:
            return "stop " + self.which()
        if kind < 0.82:
            return f"fade {self.which()} {self.real(0, 0.05, 0.3)} {self.real(-1, -1, 0, 0.1)}"
        if kind < 0.84:
            return f"volume {self.which()} {self.real(0, 0.5, 1)}"
        if kind < 0.86:
            return f"pitch {self.which()} {self.real(0.5, 1, 2)}"
        if kind < 0.88:
            return f"place {self.which()} {self.place()}"
        if kind < 0.89:
            return f"reach {self.which()} {self.real(0, 500)} {self.real(500, 2000)}"
        if kind < 0.91:
            return f"group {rng.randrange(6)} {self.real(0, 0.5, 1)} {self.real(0, 0, 0.1, 0.5)}"
        if kind < 0.93:
            return f"{rng.choice(('hold', 'silence'))} {rng.choice((1, 1, 2, 0x20, 0x3F)):x} {int(rng.random() < 0.4)}"
        if kind < 0.94:
            return f"master {self.real(0, 0.5, 1)}"
        if kind < 0.955:
            return f"muffle {rng.choice((-1, 0, 900, 4000, 16000, 20000)) & 0xFFFFFFFF:x} {self.real(0, 0.2)}"
        if kind < 0.97:
            return f"ear {self.place()} {self.place()} {bits(0):x} {bits(1):x} {bits(0):x}"
        if kind < 0.975:
            self.next = ["goes 1", *("mix 1", f"step {bits(1 / 60):x}") * rng.randrange(3)]
            return "goes 0"
        if kind < 0.982:
            return "load " + rng.choice(FILES)
        if kind < 0.99:
            return "unload " + rng.choice(FILES)
        if rng.random() < 0.6:
            return "end_all 1 0"
        self.next = ["load " + name for name in FILES]
        # A file that is unloaded but still heard: there the original gives back what it plays from, and ours waits.
        return f"end_all {rng.randrange(2)} {1 if self.leaving else rng.randrange(2)}"


def main():
    seed = 292
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def tell(line):
        ours.stdin.write(line + "\n")
        ours.stdin.flush()
        out = []
        while (said := ours.stdout.readline()) != ".\n":
            if not said:
                sys.exit(f"our program ended at: {line}")
            out.append(said.rstrip("\n"))
        return out

    draw = Draw(seed)
    limits = b"CLSN" + struct.pack("<III", 0xB0001, 18, len(LIMITS)) + b"".join(name.encode() + b"\0" + struct.pack("<I", most) for name, most in LIMITS)
    begin_player(limits)
    tell("limits " + limits.hex())
    lines = [f"file sounds/drawn/{name}.bcwav {drawn(draw.rng, i % 3).hex()}" for i, name in enumerate(("one", "two", "three", "four", "five", "six", "seven"))]
    lines += ["load " + name for name in FILES]
    seen = {"refused": 0, "begun": 0, "over": 0, "voices": 0}
    before = 0
    for count in range(6000):
        line = lines[count] if count < len(lines) else draw.call()
        said = tell(line)
        if line.startswith("mix"):
            played(said.pop(0))
        theirs = [f"answer {original(line.split()):x}"] + show()
        if theirs != said:
            wrong = next(((a, b) for a, b in zip(theirs, said) if a != b), ("", ""))
            sys.exit(f"call {count}, {line[:200]}: the original\n  {wrong[0]}\nours\n  {wrong[1]}")
        if line.startswith("begin"):
            answer = int(said[0].split()[1], 16)
            seen["begun" if answer else "refused"] += 1
            if answer:
                draw.begun.append(answer)
        draw.leaving = not said[-1].endswith("leaving 0")
        heard = len(said[3].split()) - 1
        if line.startswith("step"):
            seen["over"] += max(0, before - heard)
        before = heard
        seen["voices"] = max(seen["voices"], heard)
    ours.stdin.close()
    last = ours.stdout.read()
    if ours.wait() or last != "resources left 0\n":
        sys.exit(f"at the end: {last!r}")
    print(f"6000 calls: {seen['begun']} begun, {seen['refused']} refused, {seen['over']} over in a step, {seen['voices']} at once at the most")
    if seen["voices"] < 16 or seen["begun"] < 300 or seen["refused"] < 100 or seen["over"] < 100:
        sys.exit("too little happened")


GROUPS_END = 0x597B1C
if __name__ == "__main__":
    main()
