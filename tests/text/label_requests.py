#!/usr/bin/env python3
"""How a label's text is laid out, ours (src/game/text/label_layout.h) against the original's (0x50098C, then 0x503524 and 0x50343C): every page, line and
picture, bit for bit. The font's widths and the pictures' sizes are given to both sides.

`label_requests.py made_up` lays out a few made-up texts. `label_requests.py real` lays out every text of the language files of the player's own dump
(MSR_DUMP) with the widths of its own fonts, its keys as they stand; the labels' and pictures' sizes are made up. A difference there shows only a text's number. Run by
the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
import font_requests as fonts  # noqa: E402
from font_requests import SCRATCH, allocate, call, files, packs, put, uc, word  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

THE_MANAGER, STAGE = 0x76F32C, 2
NOTHING, FONT = files.RETURN + 0x304, 1
uc.mem_write(0x5CDAAC, struct.pack("<I", 0xE1A02086))   # FIX (A), done to the original: the whole number is copied, not half its bytes (mov r2, r6, lsl #1)
characters, pictures, WORK_AT = {}, {}, 0


def bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def picture():
    name = files.text_at(word(files.arg(1)))
    return WORK_AT + 0x100 * (1 + list(pictures).index(name)) if name in pictures else 0


def number_read():
    """The C library's sscanf of one number: its own asks the thread for its language."""
    wide = lambda at: bytes(uc.mem_read(at, 128)).decode("utf-16-le", "replace").split("\0")[0]   # noqa: E731
    form = {"%x": r"\s*([+-]?(?:0[xX])?[0-9a-fA-F]+)", "%f": r"\s*([+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)"}[wide(files.arg(1))]
    if found := re.match(form, wide(files.arg(0))):
        put(files.arg(2), int(found[1], 16) if "a-f" in form else bits(float(found[1])))
        return 1
    if "a-f" in form:   # FIX (A), done to the original: no number is 0, not what was on its stack
        put(files.arg(2), 0)
    return 0


# What the layout asks others for, and what it tells the drawing.
CALLED = {0x18CDE0: lambda: WORK_AT, 0x5038C8: lambda: FONT, 0x5E0358: lambda: characters[files.arg(1)][0], 0x5E0394: lambda: characters[files.arg(1)][1],
          0x1C9F5C: picture, 0x449774: None, 0x104978: number_read, 0x44BE8C: lambda: put(files.arg(0), 0, 0, 0, 0, 0), 0x50062C: lambda: 0, 0x1E3788: lambda: 0}


def at_call(uc_, address, _size, _data):
    uc_.reg_write(files.R[0], (CALLED[address]() or 0) & 0xFFFFFFFF)
    uc_.reg_write(files.PC, uc_.reg_read(files.LR))


def text_shown(at):
    return bytes(uc.mem_read(word(at + 4), 2 * word(at + 8))) if word(at + 4) and word(at + 8) else b""


def nodes(at):
    while at:
        yield word(at)
        at = word(at + 4)


def theirs(case):
    global WORK_AT
    stage, limit, per_page, height, align, marks, shown, least, end, size, scale, text = case
    files.new()
    WORK_AT = allocate(0x100 * (len(pictures) + 1))
    uc.mem_write(WORK_AT, bytes(0x100 * (len(pictures) + 1)))
    put(WORK_AT + 0x14, bits(size[0]), bits(size[1]), bits(scale))
    put(WORK_AT + 0x38, STAGE)
    put(WORK_AT + 0x3C, 0x010101)
    for i, (width, tall) in enumerate(pictures.values()):
        at = WORK_AT + 0x100 * (i + 1)
        put(at + 0x2C, at + 0x40)
        put(at + 0x14, at + 0x80)
        put(at + 0x54, width, tall)
        put(at + 0x88, bits(1.0), bits(1.0))
    drawn = allocate(0x200)
    uc.mem_write(drawn, bytes(0x200))
    put(drawn + 0xF0, drawn + 0x100)
    CALLED[0x449774] = lambda: put(files.arg(1), drawn)
    manager, label, given = allocate(0xF00), allocate(0x200), allocate(2 * len(text) + 2)
    uc.mem_write(manager, bytes(0xF00))
    uc.mem_write(label, bytes(0x200))
    put(THE_MANAGER, manager)
    put(manager, manager + 0x100, 0, 1)
    put(manager + 0x104, STAGE)
    put(manager + 0x11C, *map(bits, stage[:4]))
    put(manager + 0xE90, *map(bits, stage[4:]))
    uc.mem_write(given, struct.pack(f"<{len(text) + 1}H", *text, 0))
    call(0x1522DC, label + 0xF4, given)
    ends = allocate(len(end) + 1)
    uc.mem_write(ends, end.encode() + b"\0")
    call(0x1912A8, label + 0x134, ends)
    uc.mem_write(label + 0xEC, b"\1\1")
    put(label, files.VTABLE + 0x80)
    put(files.VTABLE + 0x80 + 0x64, NOTHING)
    put(label + 0x150, bits(limit), per_page, height, align)
    put(label + 0x174, files.ALLOCATOR)
    uc.mem_write(label + 0x181, bytes([marks]))
    put(label + 0x188, shown, least)
    call(0x50098C, label, 0)
    call(0x503524, label)
    line = f"shown {call(0x50343C, label)}"
    for page in nodes(word(label + 0x16C)):
        line += f" | page {word(page):08x} {word(page + 4):08x}"
        for one in nodes(word(page + 0x10)):
            line += " / " + " ".join(f"{word(one + at):08x}" for at in (0x18, 0x1C, 0x20, 0x24)) + " "
            data = text_shown(one + 4)
            line += "".join(f"{c:04x}" for c in struct.unpack(f"<{len(data) // 2}H", data))
            for i in range(word(one + 0x30)):
                at = word(one + 0x2C) + 0x34 * i
                line += (f" @{word(at)} [{files.text_at(word(at + 4))}] {fonts.graphics.u8(at + 0x18)} {fonts.u16(at + 0x1A)} "
                         + " ".join(f"{word(at + o):08x}" for o in (0x1C, 0x20, 0x24, 0x28)))
    return line


def request(case):
    stage, limit, per_page, height, align, marks, shown, least, end, size, scale, text = case
    used = sorted({32, *text})
    return " ".join(map(str, (*map(bits, (*stage, limit)), per_page, height, align, marks, shown, least, end or "-", *map(bits, (*size, scale)),
                              len(used), *(n for c in used for n in (c, *characters[c])), len(pictures), *(x for n, s in pictures.items() for x in (n, *s)),
                              len(text), *text)))


LARGE, SMALL = (400.0, 1 / 400, 240.0, 1 / 240, 1.0, 1.0), (1.0, 1 / 320, 1.0, 1 / 240, 1 / 1.25, 1.5)
# Texts, and what is unlike the usual label: 0.2 of the screen wide, 4 lines to a page, the font's height, marks read, no least width.
WORDS = "one two three four five six seven eight nine ten eleven twelve"
TEXTS = [
    (WORDS, {}), (WORDS, {"per_page": 0}), (WORDS, {"per_page": 1, "align": 1}), (WORDS, {"align": 2, "height": 9, "scale": 2.0}), (WORDS, {"limit": 0.01}),
    ("a line|another\nand more|", {}), ("no|marks @here", {"marks": 0}), ("one page@|the next @|", {"align": 1}), ("a@@b", {}), ("@", {}), (" ", {}),
    ("press @[A]@ now @B@ or @[stick:0.5]@.", {"align": 2}), ("press @[A] now", {"end": "_big"}), ("go @[nothing] on @[1f3] and @[7zz]", {}),
    ("wwwwwwwwwwwwwwwww@[A]", {}), ("ww wwwwwwwwwwwwww@[wide]@[wide]xx", {}), ("@[wide]@[wide]@[wide]", {"limit": 0.1}), ("a @[A] b@[A] wwwwwwwwwwwwwwwwwww", {}),
    ("wwwwwwwwwwwwwwwww@[]@[:3]w", {}), ("iiiii ililil iiii iiii", {"least": 9}), ("iii\3i ww iw", {"least": 14}), ("wwwwwwwww\2w\3wwwwwwwwwwwwww", {"limit": 0.15}),
    ("\1|\2@\3\n\4", {}), ("w", {"limit": 0.0}), ("ends in a space   and   more ", {"limit": 0.1}), ("shown", {"shown": 3}), ("shown", {"height": 0}),
    ("shown", {"size": (0.5, 0.001)}),
]


def made_up():
    pictures.update({"A": (16, 12), "A_big": (30, 20), "stick": (21, 9), "wide": (300, 40)})
    for i in range(256):
        characters[i] = (0 if i < 32 else 3 + zlib.crc32(bytes([i])) % 9, 11 + i % 3)
    characters.update({ord("w"): (13, 12), ord("i"): (3, 12), 32: (5, 14)})
    for text, other in TEXTS:
        for stage in (LARGE, SMALL):
            usual = {"limit": 0.2, "per_page": 4, "height": -1, "align": 0, "marks": 1, "shown": -1, "least": -1, "end": "", "size": (0.5, 0.25), "scale": 1.0}
            yield stage, *{**usual, **other}.values(), [ord(c) for c in text]


def real():
    import text_requests as texts
    list(map(lambda one: files.COMMANDS[one[0]](*one[1:]), fonts.real(None)))
    everything = []
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    for name in texts.NAMES:
        data = rom.read(name)
        at = 8
        while at < len(data):
            first = at = data.index(0, at) + 1
            while data[at:at + 2] != b"\0\0":
                at += 2
            everything.append(list(struct.unpack(f"<{(at - first) // 2}H", data[first:at])))
            at += 2
    used = {32, *(c for text in everything for c in text)}
    tables = [{c: (call(0x5E0358, font, c), call(0x5E0394, font, c)) for c in used} for font in fonts.seen]
    for text in everything:
        for mark in re.findall(r"@\[?([^@\[\]:|]*)[^@|\]]*\]", "".join(map(chr, text))):
            name = "".join(chr(ord(c) & 0xFF) for c in mark)
            if name and name.isascii() and " " not in name and "\n" not in name:
                pictures[name] = (8 + zlib.crc32(name.encode()) % 20, 14)
    print(f"{len(everything)} texts, {len(tables)} fonts, {len(pictures)} pictures")
    for i, text in enumerate(everything):
        if text:
            characters.update(tables[i % len(tables)])
            yield (LARGE, SMALL)[i % 2], (0.9, 0.5, 0.25)[i % 3], 1 + i % 5, -1, i % 3, 1, -1, -1, "", (0.9, 0.5), 1.0, text


if __name__ == "__main__":
    hidden = sys.argv[1] == "real"
    cases = real() if hidden else made_up()
    asked, wanted = [], []
    first = next(cases)
    for address in CALLED:   # after the fonts' widths were asked for
        uc.hook_add(files.UC_HOOK_CODE, at_call, begin=address, end=address)
    while first:
        asked.append(request(first))
        wanted.append(theirs(first))
        first = next(cases, None)
    done = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(asked) + "\n", stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()
    for i, (ours, original) in enumerate(zip(done, wanted, strict=True)):
        if ours != original:
            raise SystemExit(f"text {i} is laid out differently" + ("" if hidden else f":\n  the original: {original}\n  ours:         {ours}"))
    print(f"{len(wanted)} texts laid out as the original does, {sum(w.count(' / ') for w in wanted)} lines, {sum(w.count(' @0') for w in wanted)} pictures "
          f"by name, {sum(w.count(' @1') for w in wanted)} by number")
