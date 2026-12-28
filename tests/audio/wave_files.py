#!/usr/bin/env python3
"""A sound's file (src/game/sound/wave_file.h) as ours reads it and as the original's nn::snd does (0x1C93D0, 0x1C93F4, 0x1E29BC),
and what each has a voice play of it (0x1ADEF4).

Without an argument: drawn files, which are also played by our mixer and compared with the format's own rule, written down here
again; and damaged ones, which only ours is given. With "real": every file of the player's dump, once. The original has no decoder:
the 3DS's sound processor has it. So ours is checked against what the files say themselves: the two samples before a loop's first,
which who made the file wrote into it. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools")]
from harness.original import FPSCR, MEMORY, RETURN, STACK_TOP, Original  # noqa: E402

uc = Original().uc
from unicorn import arm_const as arm  # noqa: E402

VOICE, DRIVER, FIRST, AGAIN, FILE = MEMORY, MEMORY + 0x100, MEMORY + 0x300, MEMORY + 0x320, MEMORY + 0x400
for lock in (0x2FD65C, 0x2FE52C):   # there is one thread here
    uc.mem_write(lock, bytes.fromhex("1eff2fe1"))


def call(function, *arguments):
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 64)
    uc.mem_write(STACK_TOP - 64, struct.pack("<I", arguments[4] if len(arguments) > 4 else 0))
    for i, value in enumerate(arguments[:4]):
        uc.reg_write(getattr(arm, f"UC_ARM_REG_R{i}"), value)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    uc.emu_start(function, RETURN, count=1_000_000)
    return uc.reg_read(arm.UC_ARM_REG_R0)


def get(form, at):
    return struct.unpack("<" + form, uc.mem_read(at, struct.calcsize("<" + form)))


def original(head):
    """The same lines as our probe's, from the file's first bytes: nothing looks at the samples."""
    uc.mem_write(FILE, head)
    info = call(0x1C93D0, FILE)
    how, loops, rate, start, end = get("BBxxIII", info)
    count = call(0x1C93E0, FILE)
    out = [f"{how} {int(loops != 0)} {rate} {start} {end} {count}"]
    for channel in range(count):
        line = f"channel {call(0x1C93F4, FILE, channel) - FILE}"
        numbers = call(0x1E29BC, FILE, channel)
        if how == 2:
            line += "".join(f" {c}" for c in get("16h", numbers))
        for loop in (0, 1):
            uc.mem_write(VOICE, bytes(0x400))
            uc.mem_write(VOICE + 0x68, struct.pack("<I", DRIVER))
            line += " plays"
            # As 0x19C06C asks: a second buffer only for a file that loops and a sound that does. Without it the loop's mark is no matter.
            uc.mem_write(info + 1, bytes([loops if loop else 0]))
            assert call(0x1ADEF4, VOICE, FILE, FIRST, AGAIN if loop and loops else 0, channel) == 1
            uc.mem_write(info + 1, bytes([loops]))
            assert get("I", DRIVER + 0x20)[0] == rate and get("H", DRIVER + 0x1E)[0] & 15 == how << 2 | 1
            assert how != 2 or uc.mem_read(DRIVER + 0x7C, 32) == uc.mem_read(numbers, 32)
            buffer = get("I", DRIVER + 0x30)[0]
            while buffer:
                data, length, context = get("3I", buffer)
                again, following = get("B", buffer + 0x10)[0], get("I", buffer + 0x14)[0]
                line += f" {data - FILE}+{length}{'again' if again else ''}"
                if context:
                    line += " %d,%d,%d" % get("Hhh", context)
                buffer = following
        out.append(line)
    return out


class Ours:
    def __init__(self):
        self.program = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def __call__(self, order, data):
        self.program.stdin.write(order + data)
        self.program.stdin.flush()
        out = []
        while (line := self.program.stdout.readline().decode().rstrip("\n")) != ".":
            if not line and self.program.poll() is not None:
                sys.exit("our program ended")
            out.append(line)
        return out


def sized(data):
    return struct.pack("<I", len(data)) + data


def size_of(how, samples):
    return samples if how == 0 else 2 * samples if how == 1 else samples // 14 * 8 + (1 + (samples % 14 + 1) // 2 if samples % 14 else 0)


def drawn(rng, how):
    """A file, its parts in any order that its places allow."""
    count, end = rng.randrange(1, 4), rng.randrange(20, 300)
    start = rng.randrange(end - 1) // 14 * 14 if how == 2 else rng.randrange(end - 1)
    loops, rate = rng.random() < 0.6, rng.randrange(1, 50000)
    around = lambda: bytes(rng.randrange(3) * 4)  # noqa: E731
    channels, places, numbers = bytearray(), [], []
    samples, firsts = bytearray(24) + around(), []
    for _ in range(count):
        firsts.append(len(samples))
        samples += rng.randbytes(size_of(how, end)) + around()
    table = 0x14 + 4 + 8 * count - 0x14   # from the count's own place
    for i in range(count):
        channels += around()
        places.append(table + len(channels))
        leads = 0x14 + rng.randrange(3) * 4
        channels += struct.pack("<HHIHHI", 0x1F00, 0, firsts[i], 0x300 if how == 2 else 0, 0, leads if how == 2 else 0xFFFFFFFF) + bytes(leads - 16)
        if how == 2:
            channels += struct.pack("<16h", *(rng.randrange(-2048, 4096) for _ in range(16)))
            channels += b"".join(struct.pack("<Hhh", rng.randrange(256), rng.randrange(-32768, 32768), rng.randrange(-32768, 32768)) for _ in range(2)) + bytes(2)
    info = struct.pack("<BBHIIIII", how, loops, 0, rate, start, end, 0, count) + b"".join(struct.pack("<HHI", 0x7100, 0, p) for p in places) + channels
    info_at = 0x40 + 4 * rng.randrange(4)
    data_at = info_at + 8 + len(info)
    head = b"CWAV" + struct.pack("<HHIIII", 0xFEFF, 0x40, 0x2010000, data_at + 8 + len(samples), 2, 0x7000)
    head = head[:0x14] + struct.pack("<II", 0x7000, info_at) + struct.pack("<I", 8 + len(info)) + struct.pack("<III", 0x7001, data_at, 8 + len(samples))
    file = head.ljust(info_at, b"\0") + b"INFO" + struct.pack("<I", 8 + len(info)) + info + b"DATA" + struct.pack("<I", 8 + len(samples)) + samples
    return file


def by_the_rule(file, lines):
    """The first 480 samples of the first channel by the format's rule: once through, then from the loop's start again and again."""
    how, loops, _, start, end, _ = map(int, lines[0].split())
    words = lines[1].split()
    at = int(words[1])
    if how == 0:
        whole = [256 * v for v in struct.unpack_from(f"{end}b", file, at)]
        repeated = whole[start:]
    elif how == 1:
        whole = list(struct.unpack_from(f"<{end}h", file, at))
        repeated = whole[start:]
    else:
        coefs = [int(v) for v in words[2:18]]
        contexts = [tuple(map(int, w.split(","))) for w in words[words.index("plays", 21):] if "," in w]

        def decoded(first, context):
            out = [context[2], context[1]]
            for i in range(first, end):
                head = file[at + i // 14 * 8]
                code = file[at + i // 14 * 8 + 1 + i % 14 // 2] >> (0 if i % 2 else 4) & 15
                code -= 16 if code > 7 else 0
                pair = head >> 4 & 7
                total = (code << (head & 15) + 11) + 1024 + coefs[2 * pair] * out[-1] + coefs[2 * pair + 1] * out[-2]
                total = (total + 2 ** 31) % 2 ** 32 - 2 ** 31
                out.append(max(-32768, min(32767, total >> 11)))
            return out[2:]
        whole = decoded(0, contexts[0])
        repeated = decoded(start, contexts[1]) if loops else []
    while loops and len(whole) < 480:
        whole += repeated
    return (whole + 480 * [0])[:480]


def complain(what, theirs, ours):
    for a, b in zip(theirs, ours):
        if a != b:
            sys.exit(f"{what}: the original\n  {a[:600]}\nours\n  {b[:600]}")
    if len(theirs) != len(ours):
        sys.exit(f"{what}: {len(theirs)} lines, ours {len(ours)}")


def draw():
    rng, ours = random.Random(291), Ours()
    for how in range(3):
        for samples in [*range(60), *(rng.randrange(2 ** 27) for _ in range(60))]:
            channels = rng.randrange(1, 3)
            theirs = f"{call(0x1C935C, how, samples)} {call(0x1ADEB0, samples, how, channels)}"
            complain(f"{samples} of format {how}", [theirs], ours(b"c", struct.pack("<3I", how, samples, channels)))
    for i in range(90):
        file = drawn(rng, i % 3)
        said = ours(b"s", sized(file))
        complain(f"drawn file {i}", original(file), said[:-1])
        heard = [int(v) for v in said[-1].split()[1:]]
        wanted = by_the_rule(file, said)
        for at, (a, b) in enumerate(zip(wanted, heard)):
            if a != b:
                sys.exit(f"drawn file {i}, sample {at}: by the rule {a}, ours {b}")
        if len(heard) != 480:
            sys.exit("not all was heard")
    refused = 0
    for i in range(600):
        file = bytearray(drawn(rng, i % 3))
        if i % 2:
            file = file[:rng.randrange(len(file))]
        else:
            file[rng.randrange(0x90)] = rng.randrange(256)
        refused += ours(b"s", sized(bytes(file))) == ["damaged"]
    if not 200 < refused < 600:
        sys.exit(f"{refused} of 600 damaged files refused")
    print(f"90 drawn files, {refused} of 600 damaged ones refused")


def real():
    import packs
    rom, seen, ours = packs.RomFs(os.environ["MSR_DUMP"]), set(), Ours()
    loops = 0

    def one(data):
        nonlocal loops
        if data[:4] != b"CWAV" or hash(data) in seen:
            return
        seen.add(hash(data))
        said = ours(b"r", sized(data))
        parts = [line.partition(" at-loop ") for line in said]
        complain(f"file {len(seen)}", original(data[:0x1000]), [p[0] for p in parts])
        for line, mark, decoded in parts:
            if mark:
                loops += 1
                if line.split()[-1] != decoded:
                    sys.exit(f"file {len(seen)}: before the loop {line.split()[-1]}, ours {decoded}")
    for name in sorted(rom.files):
        if name.endswith(".bcwav"):
            one(rom.read(name))
        elif name.endswith(".pkg"):
            data = rom.read(name)
            for _, start, end in packs.read_pack(data):
                one(data[start:end])
    if len(seen) < 1000 or loops < 50:
        sys.exit(f"only {len(seen)} files, {loops} loops")
    print(f"{len(seen)} files, {loops} channels that loop")


real() if sys.argv[1:] == ["real"] else draw()
