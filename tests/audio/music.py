#!/usr/bin/env python3
"""The streams (src/game/sound/stream_player.h) and the keeper of the music (music_keeper.h) against the original's: drawn files begin, fade, pause, go on,
repeat and end, pieces of a drawn .bmdefs play, wait and give way, the game's mode changes, fights begin, end and are over, levels load, and frames and
steps are taken. After each call everything that they keep is compared,
and of each buffer that a voice has its samples and what its decoder begins with.

The original runs whole: 0x1CF684, 0x597A60 with its 0x59A350, 0x598F84 and 0x599A90, 0x1D7734, 0x1B5CB0, 0x1E7F4C, 0x172CA4, 0x57B694, 0x113880, 0x57A988,
0x1544DC, 0x159934, 0x15435C, 0x19E478 and what they call.
Stood in for, besides what sound_player.py does: files, the threads (what they are woken for is read behind the frame), and where
the game says whom Samus fights. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from audio import sound_player as base  # noqa: E402
from audio.cwav import drawn, size_of  # noqa: E402
from audio.sound_player import DEVICE, GAME, SCRATCH, allocate, bits, call, callable_at, get, name_at, put, stand_in, text, uc  # noqa: E402

KEEPER = allocate(0x4F0)
PIECE, FLAGS, MASK, WHAT, NAME = (allocate(0x80) for _ in range(5))
KEPT_AWAY, PLAYED, GIVEN = 0x20000000, 0x40000000, 0x80000000
stream_at = lambda i: DEVICE + 0x640 + 0x59C * i  # noqa: E731
cartridge, opened, woken, given_with, over = {}, {}, [], {}, []


# ---- what stands around it

def open_file(at, name, *_):
    path = bytes(uc.mem_read(name, 0x200)).decode("utf-16-le", "replace").split("\0")[0]
    put("I", at, 2)
    opened[at] = [cartridge[path.removeprefix("rom:/")], 0]
    return 0


def seek(at, _unused, low, _high):
    opened[at][1] = low
    return 0


def read_file(at, _done, to, size):
    data, place = opened[at]
    uc.mem_write(to, data[place:place + size])
    opened[at][1] += size
    return 0


def intern(to, name, *_):
    entry = get("I", name_at(text(name)))
    put("I", entry + 4, len(text(name))), put("I", to, entry)
    return to


code = Path(os.environ["MSR_CODE_BIN"]).read_bytes()
for at in (0x59A1C0, 0x1912A8):   # sound_player.py stands in for them
    uc.mem_write(at, code[at - 0x100000:][:4])
stand_in(0x1B2D94, intern)
stand_in(0x1B2EBC, lambda to, string, *_: intern(to, get("I", string)))
stand_in(0x1B2FE0, lambda to, *_: put("I", to, get("I", name_at(""))) or to)
stand_in(0x422D24, open_file)
stand_in(0x423FB8, seek)
stand_in(0x423F30, read_file)
stand_in(0x423100, lambda *_: 0)
stand_in(0x599764, lambda *_: 1)
stand_in(0x15BCC4)
stand_in(0x2FE068, lambda at, *_: woken.append((at - 0x18C - stream_at(0)) // 0x59C))
GAME_OBJECT, LEVEL, PLAY, NOBODY = (allocate(size) for size in (0x1900, 0x20, 0x70, 4))
stand_in(0x1A5608, lambda *_: PLAY)
for at, does in ((0x104BF8, lambda *_: None), (0x104C0A, lambda of, *_: int(bool(text(of)))), (0x104C30, lambda to, of, *_: put("H", to, uc.mem_read(of, 1)[0]) or 1)):
    stand_in(at, does)
    uc.mem_write(at, bytes.fromhex("7047"))   # the C library's, which is Thumb
tell_over = callable_at(lambda name, *_: over.append(text(name)))


def note(_uc, _at, _size, _user):
    voice, buffer = uc.reg_read(base.R[0]), uc.reg_read(base.R[1])
    given_with[voice, buffer] = get("I", buffer + 8)


uc.hook_add(base.unicorn.UC_HOOK_CODE, note, begin=0x1C94EC, end=0x1C94EC)


entry_of = lambda name: get("I", name_at("" if name == "-" else name))  # noqa: E731


def begin_all(limits):
    base.begin_player(limits)
    put("B", DEVICE + 0x1EE2, 1), put("4I", DEVICE + 0x1F34, 0, 0, bits(0.99), bits(0.99))   # as 0x597990 sets it
    for i in range(4):
        at = stream_at(i)
        put("I", at, allocate(0x400))
        for k in range(8):
            put("I", at + 0xCC + 4 * k, allocate(0x4000))
        put("I", at + 0x19C, i), put("I", at + 0x58C, i), put("B", at + 0x590, 2)
        for side in range(2):
            for k in range(4):
                put("B", at + 0xC + 0x60 * side + 0x18 * k + 0x11, 1)
    put("I", 0x76F2C8, KEEPER)
    put("I", 0x76F314, GAME_OBJECT), put("I", GAME_OBJECT + 0x318, LEVEL)
    put("I", 0x7049EC, entry_of("-") - 4), put("I", 0x70816C, entry_of("default"))
    for at in (GAME_OBJECT + 0x17F4, GAME_OBJECT + 0x17F8, LEVEL + 0xC):
        put("I", at, entry_of("-"))
    call(0x15454C, KEEPER)
    base.reading[:] = [b"MDEF" + bytes(4 * 4), 8]
    call(0x113880, KEEPER)


# ---- the calls

def original(words):
    what, rest = words[0], words[1:]
    number = lambda i: int(rest[i], 16)  # noqa: E731
    string = lambda i: get("I", get("I", name_at(rest[i])))  # noqa: E731
    if what == "file":
        cartridge[rest[0]] = bytes.fromhex(rest[1])
    elif what == "pieces":
        base.reading[:] = [bytes.fromhex(rest[0]), 8]
        call(0x129034, KEEPER)
    elif what == "begin":
        put("8I", WHAT, number(2), 0xFFFFFFFF, 0xFFFFFFFF, number(3), number(4), number(5), number(6), number(6))
        return call(0x1CF684, GAME, number(0), string(1), WHAT)
    elif what == "there":
        return call(0x1B21C0, GAME, string(0), 1)
    elif what == "count":
        return call(0x1D8DCC, DEVICE, number(0))
    elif what == "sample":
        return call(0x20A534, GAME, string(0), 0)
    elif what == "stop":
        call(0x1CFE54, GAME, string(0))
    elif what == "fade":
        call(0x1B209C, GAME, string(0), floats=(number(1), number(2)))
    elif what == "fade_groups":
        call(0x1CFFDC, DEVICE, number(0), number(3), floats=(number(1), number(2)))
    elif what == "end_group":
        call(0x51CA14, GAME, number(0), floats=(number(1),))
    elif what == "pause":
        call(0x1E4958, GAME, string(0), floats=(0,))
    elif what == "pause_group":
        call(0x13B028, GAME, number(0))
    elif what == "go_on":
        call(0x51D434, GAME, number(0))
    elif what == "hold_group":
        call(0x51D388, GAME, number(0), number(1))
    elif what == "frame":
        put("I", DEVICE + 0x1F18, number(0))
        call(0x597A60, DEVICE)
        for i in woken:
            call(0x599A90, DEVICE, stream_at(i), 0)
        woken.clear()
    elif what == "step":
        call(0x51D620, GAME, floats=(number(0),))
    elif what == "play":
        put("I", FLAGS, number(2))
        call(0x1912A8, NAME, string(0))
        call(0x1B5CB0, KEEPER, NAME, number(1), FLAGS, number(5), number(6), floats=(number(3), number(4)))
    elif what == "play_piece":
        put("4I", PIECE, 0xFFFFFFFF, 0xFFFFFFFF, number(3), tell_over if number(11) else 0)
        call(0x16E660, PIECE + 0x10, string(1))
        put("5I", PIECE + 0x24, *(number(i) for i in (2, 4, 5, 6, 7))), put("B", PIECE + 0x38, 0)
        put("3I", PIECE + 0x3C, number(8), number(8), number(9)), put("B", PIECE + 0x48, number(10))
        put("I", FLAGS, number(12))
        call(0x1E7F4C, KEEPER, number(0), PIECE, FLAGS)
    elif what == "stop_music":
        put("I", MASK, number(0)), put("I", FLAGS, number(1))
        call(0x172CA4, KEEPER, FLAGS, MASK, floats=(number(2),))
    elif what == "step_music":
        call(0x57B694, KEEPER, floats=(number(0),))
    elif what == "fight":
        for at, name in zip((GAME_OBJECT + 0x17F8, GAME_OBJECT + 0x17F4, LEVEL + 0xC), rest):
            put("I", at, entry_of(name))
    elif what == "her_end":
        put("B", PLAY + 0x68, number(0))
    elif what == "mode":
        put("I", KEEPER + 0x34, number(0))   # the end of 0x57AEF4
        call(0x159934, KEEPER)
    elif what == "ask":
        call(0x57A988, KEEPER, number(0), number(2), floats=(0, number(1)))
    elif what == "begin_level":
        call(0x1544DC, KEEPER)
    elif what == "keep":
        put("B", KEEPER + 0x44, number(0))
    elif what == "load":
        call(0x15435C, KEEPER, number(0))
    elif what == "plays":
        put("I", MASK, number(1))
        call(0x1912A8, NAME, string(0))
        return call(0x19E478, KEEPER, NAME, MASK)
    elif what == "volume":
        call(0x13CF08, KEEPER, floats=(number(0),))
    elif what == "enable":
        call(0x57B8E0, KEEPER, number(0))
    elif what == "volume_of":
        call(0x57ADB4, KEEPER, string(0))
        return uc.reg_read(base.S[0])
    else:
        return base.original(words)
    return 0


def played(said):
    """The DSP's part: each stream's buffers as our mixer has them."""
    pairs = said.split()[1:]
    for i in range(4):
        at = stream_at(i)
        for side in range(2):
            voice, waits = get("I", at + 4 + 4 * side), []
            for k, status in enumerate(pairs[2 * i + side]):
                buffer = at + 0xC + 0x60 * side + 0x18 * k
                if voice and get("I", at + 0x16C + 0x10 * side + 4 * k) & GIVEN:
                    put("B", buffer + 0x11, int(status))
                    if status != "3":
                        waits.append(((k - get("I", at + 0x150)) % 4, buffer))
            if voice:
                chain = [buffer for _, buffer in sorted(waits)]
                put("I", get("I", voice + 0x68) + 0x30, chain[0] if chain else 0)
                for buffer, after in zip(chain, chain[1:] + [0]):
                    put("I", buffer + 0x14, after)


def show():
    hexed = lambda form, at: "".join(f" {v:x}" for v in struct.unpack("<" + form, uc.mem_read(at, struct.calcsize("<" + form))))  # noqa: E731
    word = lambda at: text(get("I", at)) or "-" if get("I", at) else "-"  # noqa: E731
    begins, out = get("I", DEVICE + 0x1ED8), []
    for i in range(4):
        at, header = stream_at(i), get("I", stream_at(i))
        asks = [(get("B", a), get("i", a + 0x2C), get("I", a + 0x38)) for a in range(at + 0x1C8, at + 0x588, 0x3C)]
        voices = get("2I", at + 4)
        goes = begins >> i & 1 or bool(voices[0] and get("B", voices[0] + 4) != 1)
        line = f"stream {goes:d}{begins >> i & 1} {word(at + 0x128)} {get('I', at + 0x594)} at {get('I', at + 0x150)} {get('I', at + 0x154)} {get('I', at + 0x158)}"
        line += f" {get('I', at + 0x15C)} {get('I', at + 0x160)} to {get('i', at + 0x1C0)}" + hexed("I", at + 0x598) + hexed("6I", at + 0x1A8) + f" asks {get('i', at + 0x588)}"
        out.append(line + "".join(f" {what}:{repeats}:{wait:x}" for what, repeats, wait in asks if what))
        for side, voice in enumerate(voices):
            held = get("4I", at + 0x16C + 0x10 * side)
            line = "side" + "".join(f" {each:x}" for each in held)
            if voice:
                gains = get("12I", voice + 0x34)
                line += f" state {get('B', voice + 4)}" + hexed("I", voice + 0x64) + hexed("I", voice + 0x1C) + f" {gains[0]:x} {gains[1]:x}"
                assert gains[2:4] == (0, 0)
                line += " %d %d" % get("hh", voice + 8) if get("B", voice + 7) else ""
                for k, each in enumerate(held):
                    if each & GIVEN and not each & PLAYED:
                        buffer = at + 0xC + 0x60 * side + 0x18 * k
                        data = uc.mem_read(get("I", buffer), size_of(2, each & 0xFFFFFF))
                        begins_with = given_with[voice, buffer] - get("I", at + 0xEC + 4 * side) if given_with[voice, buffer] else 0
                        line += f" {zlib.crc32(data):x}:{ {0: 0, 0x20: 1, 0x26: 2}[begins_with]}"
            out.append(line)
        assert header
    states = [get("4I", get("I", DEVICE + 0x1EA8) + 16 * i) for i in range(get("I", DEVICE + 0x1EAC))]
    out.append(f"held {get('I', GAME + 0x1F90):x} states" + "".join(f" {each[3]}:{each[2] & 0xFF}" for each in states) + " most"
               + "".join(f" {get('I', GAME + 0x2178 + 4 * i)}" for i in range(6)))

    def piece(at):
        return (f" {word(at + 0x10)} {get('i', at + 8)} {get('I', at + 0x24)} {get('I', at + 0x34)}{hexed('I', at + 0x3C)} {get('B', at + 0x48)}"
                + hexed("3I", at + 0x28) + hexed("I", at + 0x44))
    out.append(f"keeper {get('B', KEEPER + 0x3B)}{get('B', KEEPER + 0x4ED)}" + hexed("I", KEEPER + 0x40))
    for i in range(2):
        line, each = "place" + piece(get("I", KEEPER + 0x48) + 0x4C * i), get("I", call(0x1C2740, KEEPER + 0x78, i) + 8)
        while each:
            line, each = line + " waits" + piece(each), get("I", each + 0x4C)
        out.append(line)
    line, at = "defined", get("I", KEEPER + 0x90)
    for each in range(at, at + 0x2C * get("I", KEEPER + 0x94), 0x2C):
        line += f" {word(get('I', each))} {word(get('I', each + 4))} {get('i', each + 8)} {get('i', each + 0x14)} {get('B', each + 0x24)}" + hexed("3I", each + 0x18) + hexed("I", each + 0x28)
    state = lambda at: get("I", get("I", at) + 8)  # noqa: E731
    return out + [line, f"goes on {state(KEEPER + 8)} {get('I', KEEPER + 0x34)} in play {state(KEEPER + 0xF0)} {get('I', KEEPER + 0x11C)} before {get('I', KEEPER + 0x494)}"
                  f" asked {get('I', KEEPER + 0x49C)}{hexed('2I', KEEPER + 0x4A0)} kept {get('B', KEEPER + 0x44)} loads {get('B', KEEPER + 0x4EC)}"] + base.show()


def fights():
    hexed = lambda count, at: "".join(f" {v:x}" for v in struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count)))  # noqa: E731
    word, at, out = lambda at: text(get("I", get("I", at))) or "-", get("I", KEEPER + 0xA8), []  # noqa: E731
    for each in range(at, at + 0x50 * get("I", KEEPER + 0xAC), 0x50):
        line = f"fight {get('I', each)} {word(each + 4)} {word(each + 8)} {word(each + 0xC)} {get('i', each + 0x10)} {word(each + 0x14)} {get('i', each + 0x2C)} {get('B', each + 0x30)}"
        line += hexed(3, each + 0x18) + hexed(1, each + 0x34)
        fades = get("I", each + 0x38)
        out.append(line + "".join(f" {get('I', of)}{hexed(1, of + 4)}" for of in range(fades, fades + 8 * get("I", each + 0x3C), 8)))
    return out


# ---- the draws

FILES = [f"drawn/{which}.wav" for which in ("one", "two", "Three", "four", "five", "six")]
OTHERS = ["drawn/missing.wav", "drawn/one.mp3"]
BOSSES, LEVELS, GROUPS = ["b_one", "b_two", "b_three"], ["s_one", "s_two"], ["g_one", "g_two"]
CALLS = 14_000
PIECES = ["m_one", "m_two", "m_three", "m_four", "m_five"]


class Draw(base.Draw):
    SHARE_OF_WHAT_GOES_ON = 0.1

    def file(self):
        return self.rng.choice(FILES)

    def piece_file(self):
        """Of one length: a piece that waits can be told the sample of another, and the original isn't to come behind the end with that."""
        return self.rng.choice(FILES[2:])

    def pieces(self):
        rng, out = self.rng, b""
        for name in PIECES:
            places = [0, 1] if rng.random() < 0.4 else [rng.randrange(2)]
            out += name.encode() + b"\0" + struct.pack("<I", len(places))
            for place in places:
                loop = rng.choice(((-1, -1), (100, 50), (10, 20000)))
                out += struct.pack("<i", place) + self.piece_file().encode() + b"\0" + struct.pack("<iii", *loop, rng.choice((-1, -1, 0, 1)))
                out += struct.pack("<fffBf", rng.choice((0, 0.1, 0.5)), rng.choice((0, 0.1, 0.5)), rng.choice((0.9, 0.5, 1)), rng.randrange(2), rng.choice((0, 0.4, 1)))
        return b"MDEF" + struct.pack("<III", 1, 8, len(PIECES)) + out + self.fights()

    def fights(self):
        """Every boss anywhere, and some in a level or with a group of their own; a few in silence."""
        rng, out = self.rng, struct.pack("<II", 100, len(BOSSES))
        for boss in BOSSES:
            levels = rng.sample(["default"] + LEVELS, rng.randrange(1, 4))
            out += boss.encode() + b"\0" + struct.pack("<I", len(levels))
            for level in levels:
                groups = rng.sample(["default"] + GROUPS, rng.randrange(1, 4))
                out += level.encode() + b"\0" + struct.pack("<I", len(groups))
                for group in groups:
                    states = [] if rng.random() < 0.15 else rng.sample(["RELAX", "DEATH", "COMBAT"], 3)
                    out += group.encode() + b"\0" + struct.pack("<I", len(states))
                    for state in states:
                        places = rng.choice(([0], [0], [1], [0, 1], [0, 2]))
                        out += state.encode() + b"\0" + struct.pack("<I", len(places))
                        for place in places:
                            out += struct.pack("<i", place) + (self.piece_file() if rng.random() < 0.9 else "").encode() + b"\0"
                            out += struct.pack("<fffiiiBf", rng.choice((0, 0.1, 0.5)), rng.choice((0, 0.1, 0.5)), rng.choice((0.9, 0.5)), -1, -1, rng.choice((-1, -1, 0, 1)),
                                               rng.randrange(2), rng.choice((0, 0.4, 1)))
                            fades = rng.sample(["RELAX", "DEATH", "COMBAT"], rng.randrange(3))
                            out += struct.pack("<I", len(fades)) + b"".join(each.encode() + b"\0" + struct.pack("<f", rng.choice((-1, 0, 0.1, 0.4))) for each in fades)
        return out

    def goes_on(self):
        rng, kind = self.rng, self.rng.random()
        if rng.random() < 0.4:   # as a fight goes: it begins, the boss dies or gets away, and it is calm again
            fight = f"fight {rng.choice(BOSSES)} {rng.choice(GROUPS)} {rng.choice(LEVELS)}"
            steps = [f"step_music {bits(1 / 30):x}"] * rng.randrange(1, 9)
            self.next = steps + [f"ask {rng.choice((1, 1, 2)):x} {bits(0.03):x} 1"] + steps + ["mode 3", f"ask 3 {bits(0.03):x} 1", "her_end 0"]
            return fight
        if kind < 0.35:
            return f"ask {rng.choice((0, 1, 2, 2, 3, 3, 3)):x} {self.real(0, 0.03, 0.1)} {int(rng.random() < 0.3)}"
        if kind < 0.6:
            return f"fight {rng.choice(BOSSES * 2 + ['-'])} {rng.choice(GROUPS + ['-'])} {rng.choice(LEVELS + ['-'])}"
        if kind < 0.72:
            return f"mode {rng.choice((3, 3, 3, 3, 1, 2, 4, 5, 6)):x}"
        if kind < 0.8:
            return "begin_level"
        if kind < 0.85:
            return f"keep {int(rng.random() < 0.3)}"
        if kind < 0.88:
            return f"her_end {int(rng.random() < 0.3)}"
        if kind < 0.93:
            return f"load {int(rng.random() < 0.4)}"
        return f"plays {rng.choice(PIECES + ['m_none'])} {rng.choice((0x3FF, 0x3FF, 0x80, 8)):x}"

    def call(self):
        if self.next:
            return self.next.pop()
        rng, kind = self.rng, self.rng.random()
        repeats = lambda: f"{rng.choice((-1, -1, 0, 1, 2)) & 0xFFFFFFFF:x}"  # noqa: E731
        # Never behind the end of a file, where the original's buffer has fewer samples than none.
        start = lambda: f"{rng.choice((0, 0, 0, -1, 14, rng.randrange(280))) & 0xFFFFFFFF:x}"  # noqa: E731
        way = lambda: f"{rng.choice((0, 0, 2, 4, 0xC, 0x10, 0x14, 0x20, 0x20, 0x30, 0x60, 0x80, 0xA0)):x}"  # noqa: E731
        importance = lambda: f"{rng.randrange(1, 10):x}"  # noqa: E731
        if rng.random() < self.SHARE_OF_WHAT_GOES_ON:
            self.next = [f"step_music {bits(1 / 30):x}"]
            return self.goes_on()
        if kind < 0.40:
            # A frame of the mixer's, a step of the player's: each often enough for a buffer to come to its end.
            self.next = [f"frame {bits(rng.choice((0.0049, 0.0049, 0.03, 0.2))):x}", f"mix {rng.choice((1, 1, 2, 5)):x}"]
            return f"frame {bits(0.0049):x}"
        if kind < 0.50:
            return f"step {bits(1 / 30):x}"
        if kind < 0.57:
            return f"step_music {bits(rng.choice((1 / 30, 1 / 30, 0.2))):x}"
        if kind < 0.63:
            return (f"begin {rng.choice((0, 1, 1, 1, 1, 2, 5, 5)):x} {self.file() if rng.random() < 0.95 else OTHERS[1]} {repeats()} {self.real(0.5, 0.9, 1, 0)} "
                    f"{self.real(0, 0, 0.1, 0.5)} {self.real(0, 0, 0.1)} {start()}")
        if kind < 0.66:
            return f"there {self.file()}"
        if kind < 0.67:
            return f"count {rng.choice((1, 2, 0x20, 0x3F)):x}"
        if kind < 0.68:
            return f"sample {self.file()}"
        if kind < 0.69:
            return f"stop {self.file()}"
        if kind < 0.71:
            return f"fade {self.file()} {self.real(0, 0.1, 0.4)} {self.real(0, 0, 0.5, 1)}"
        if kind < 0.72:
            return f"fade_groups {rng.choice((2, 0x20, 0x3F)):x} {self.real(0, 0.1, 0.4)} {self.real(0, 0.5, 1)} {rng.randrange(2)}"
        if kind < 0.725:
            return f"end_group {rng.choice((1, 1, 5)):x} {self.real(-1, 0, 0.1, 0.4)}"
        if kind < 0.735:
            return f"pause {self.file()}"
        if kind < 0.745:
            return f"pause_group {rng.choice((1, 5)):x}"
        if kind < 0.77:
            return f"go_on {rng.choice((1, 1, 5)):x}"
        if kind < 0.785:
            return f"hold_group {rng.choice((1, 5)):x} {int(rng.random() < 0.4)}"
        if kind < 0.80:
            return f"group {rng.choice((1, 1, 5)):x} {self.real(0, 0.5, 1)} {self.real(0, 0.1)}"
        if kind < 0.81:
            return f"muffle {rng.choice((-1, 900, 4000, 16000, 20000)) & 0xFFFFFFFF:x} {self.real(0, 0.2)}"
        if kind < 0.89:
            return f"play {rng.choice(PIECES) if rng.random() < 0.97 else 'm_none'} {importance()} {way()} {self.real(-1, -1, 0, 0.2)} {self.real(-1, -1, 0, 0.2)} {rng.randrange(3)} {start()}"
        if kind < 0.94:
            return (f"play_piece {rng.randrange(2)} {self.piece_file()} {importance()} {repeats()} {self.real(0.3, 1)} {self.real(0, 0.2)} {self.real(0, 0.2)} {rng.randrange(1, 3)} {start()} "
                    f"{self.real(0, 1)} {rng.randrange(2)} {rng.randrange(2)} {way()}")
        if kind < 0.965:
            return f"stop_music {rng.choice((0x3FF, 0x3FF, 0x10, 0x1F0)):x} {rng.choice((0, 2, 2, 4, 8, 0xA, 0xC)):x} {self.real(-1, 0, 0.2)}"
        if kind < 0.98:
            return f"volume {self.real(0.2, 0.5, 1)}"
        if kind < 0.985:
            self.next = ["enable 1", f"step_music {bits(1 / 30):x}"]
            return "enable 0"
        if kind < 0.99:
            self.next = ["goes 1", f"step {bits(1 / 30):x}"]
            return "goes 0"
        return f"volume_of {self.file() if rng.random() < 0.7 else OTHERS[0]}"


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def tell(line):
        ours.stdin.write(line + "\n")
        ours.stdin.flush()
        out = []
        while (said := ours.stdout.readline()) != ".\n":
            if not said:
                sys.exit(f"our program ended at: {line[:200]}")
            out.append(said.rstrip("\n"))
        return out

    draw = Draw(293)
    limits = b"CLSN" + struct.pack("<III", 0xB0001, 0, 0)
    begin_all(limits)
    tell("limits " + limits.hex())
    # Of 14 each: one that goes on where it was does so at the next such sample, and the original isn't to come behind the end with that.
    ends = (308, 28672, 40012, 40012, 40012, 40012)
    lines = [f"file sounds/{name[:-4]}.bcwav {drawn(draw.rng, 2, 2 + i % 2, end, 900_000 if i % 2 else 400_000).hex()}" for i, (name, end) in enumerate(zip(FILES, ends))]
    lines += ["pieces " + draw.pieces().hex()]
    seen = {"begun": 0, "over": 0, "loops": 0, "waited": 0, "together": 0, "fights": 0, "dead": 0, "fights over": 0}
    before, was_state = [], None
    for count in range(CALLS):
        line = lines[count] if count < len(lines) else draw.call()
        said = tell(line)
        if line.startswith("mix"):
            played(said.pop(0))
        over.clear()
        answer = original(line.split())
        theirs = [f"over {name}" for name in over] + [f"answer {answer:x}"] + show()
        if line.startswith("pieces"):
            theirs = fights() + theirs
        if theirs != said:
            wrong = next(((a, b) for a, b in zip(theirs, said) if a != b), (theirs[-1], said[-1]))
            sys.exit(f"call {count}, {line[:200]}: the original\n  {wrong[0]}\nours\n  {wrong[1]}")
        streams = [each.split() for each in said if each.startswith("stream ")]
        goes = [each[1][0] == "1" for each in streams]
        seen["together"] = max(seen["together"], sum(goes))
        if before and line.startswith("frame"):
            seen["over"] += sum(was and not now for was, now in zip(before[0], goes))
            seen["loops"] += sum(int(now[9]) < int(was[9]) and now[2] == was[2] for was, now in zip(before[1], streams))
        seen["begun"] += line.startswith("begin") and said[0] == "answer 1"
        seen["waited"] += any(" waits" in each for each in said)
        states = next((each.split() for each in said if each.startswith("goes on")), None)
        now = states and int(states[6])
        plays = any(each.startswith("place") and each.split()[3] == "7" for each in said)
        seen["fights"] += now == 3 != was_state and plays
        seen["dead"] += now == 2 != was_state and plays
        seen["fights over"] += now == 1 != was_state and was_state is not None
        was_state = now
        before = [goes, streams]
    ours.stdin.close()
    if ours.wait():
        sys.exit("our program didn't end well")
    print(f"{CALLS} calls: " + ", ".join(f"{what} {n}" for what, n in seen.items()))
    if seen["together"] < 4 or seen["loops"] < 25 or min(seen["begun"], seen["over"], seen["waited"], seen["fights"], seen["dead"], seen["fights over"]) < 50:
        sys.exit("too little happened")


if __name__ == "__main__":
    main()
