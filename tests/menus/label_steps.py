#!/usr/bin/env python3
"""The menus' two widgets of text, ours (CLabel in src/game/menus/label.h, CText in menu_text.h) against the original's: text, font, page and place are
changed, directly and by name, and after each step both say what they told the scene's items, in order, and what the widget holds.

The scene's items aren't ported: what stands for them notes what it is told, on both sides. So are the fonts' measures, the keys' texts (all empty) and the
pictures made up. Run by the test ledger, which sets MSR_PROGRAM."""
import itertools
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "text"))
import label_requests as layout  # noqa: E402
from label_requests import allocate, bits, call, files, put, uc, word  # noqa: E402

THE_MANAGER, HEFTY = 0x76F32C, 0x708EC0
IDS = dict(Outline=0x708A60, IgnoreTextWidthAutosize=0x7085E0, Text=0x708E78, MinCharWidth=0x7088D0, CurrentPage=0x708118, MaxVisibleLines=0x70887C,
           MaxLinesPerPage=0x708860, MaxTextWidth=0x708874, Font=0x708318, EmbeddedSpritesSuffix=0x70822C, TextAlignment=0x708E7C, X=0x708FA4,
           Visible=0x708F68, FocusIdx=0x70830C)
ALL_IDS = (0x707C8C, 0x708FC4)   # those of every property
FONTS = {"digital_medium": ("", 1), "digital_hefty": ("_end", 2), "digital_big": ("", 7), "other": ("", 0)}
PICTURES = {"A": (0.0, 0.25, 0.125, 0.0625, 0.0, 128, 256), "A_end": (0.5, 0.0, 0.25, 0.125, 0.5, 128, 64), "none": (0.0, 0.0, 1.0, 1.0, 0.0, 0, 64)}
UP, DOWN = (2, 400.0, 240.0), (1, 320.0, 240.0)
out, handles, sheets, frames = files.out, {}, {}, {}


def real(at):
    return struct.unpack("<f", uc.mem_read(at, 4))[0]


def hexes(at, count):
    return " ".join(f"{word(at + 4 * i):08x}" for i in range(count))


def text(at, given):
    """A string of the game's, written where nothing is freed."""
    chars = allocate(len(given) + 1)
    uc.mem_write(chars, given.encode() + b"\0")
    call(0x1912A8, at, chars)
    return at


def wide(at, given):
    chars = allocate(2 * len(given) + 2)
    uc.mem_write(chars, given.encode("utf-16-le") + b"\0\0")
    call(0x1522DC, at, chars)
    return at


# --- what stands for the parts that aren't ported ---
def make_line():
    item = allocate(0x600)
    uc.mem_write(item, bytes(0x600))
    put(item + 4, files.arg(2) << 12)
    put(item + 0xF0, item + 0x100)
    put(item + 0x100 + 0x44, item + 0x300)
    put(item + 0x170, 0x6E6D58)   # an empty string's class
    handles[item] = len(handles)
    put(files.arg(1), item)
    out.append(f"make_line {handles[item]} on {files.arg(2)}")


def make_picture():
    item = allocate(0x600)
    uc.mem_write(item, bytes(0x600))
    put(item + 0x138, item + 0x200)
    put(item + 0x244, item + 0x400)
    handles[item] = len(handles)
    put(files.arg(2), item)
    out.append(f"make_picture {handles[item]} on {files.arg(3)} from {files.text_at(word(word(files.arg(1))))}")


def picture_item():
    return sheets.get(files.text_at(word(files.arg(1))), 0)


def number(inside=0):
    return handles[files.arg(0) - inside]


def set_frame():
    """Asked for twice: once with the place, then with the size too."""
    frames[files.arg(0)] = frames.get(files.arg(0), 0) + 1
    if frames[files.arg(0)] % 2 == 0:
        out.append(f"frame {number(0x200)} {hexes(files.arg(1), 2)} {hexes(files.arg(2), 2)}")


def blending():
    item = files.arg(0) - 0x100
    if the["kind"] == "label":   # it was set right before
        out.append(f"look {handles[item]} {uc.mem_read(item + 0x300 + 0xE8, 1)[0]}")
    out.append(f"blending {handles[item]} {files.arg(1)}")


def place():
    item = files.arg(0) - 0x14
    out.append(f"place {handles[item]} {hexes(files.arg(1), 3)} {hexes(item + 0x100 + 0x58, 2)}")


def noted(what, inside, floats=0, skip=0):
    def answer():
        out.append(f"{what} {number(inside)} " + (hexes(files.arg(1) + 4 * skip, floats) if floats else str(files.arg(1))))
    return answer


def deleted():
    if files.arg(1):
        out.append(f"delete {handles[files.arg(1)]} on {files.arg(2)}")


def font_on_stage():
    name = files.text_at(word(files.arg(2)))
    return the["font"] if name in FONTS else 0


def font_named():
    name = files.text_at(word(files.arg(1)))
    return names[name] if name in FONTS else 0


def advance():
    """Of the glyph that a character has: the number of the one is the other's."""
    put(files.arg(2), bits(float(3 + files.arg(1) % 9)))


def answer():
    out.append(f"gives {files.arg(2)}")
    return 1


def no_text():
    put(files.arg(0), 0x6E6D58, 0, 0, 0, 0)
    return files.arg(0)


CALLED = {0x449774: make_line, 0x449AD0: deleted, 0x57ED20: noted("shown", 0x14), 0x57ED8C: noted("order", 0x14), 0x556004: noted("glyphs", 0x300),
          0x5850E8: blending, 0x57EDD4: place, 0x555E54: noted("color", 0x300, 4), 0x449964: make_picture, 0x1F451C: deleted, 0x586E40: set_frame,
          0x57F244: noted("shown", 0x10), 0x57F2B0: noted("order", 0x10), 0x1D56A8: noted("blending", 0x200), 0x57F458: noted("place", 0x10, 3),
          0x57F2F4: noted("angle", 0x10, 1, 2), 0x57F608: noted("size", 0x10, 2), 0x554638: noted("color", 0x400, 4),
          0x1C9F5C: picture_item, 0x5E0358: lambda: 3 + files.arg(1) % 9, 0x5E0394: lambda: 11 + files.arg(1) % 3, 0x104978: layout.number_read,
          0x5E08AC: lambda: files.arg(1), 0x5E08B4: advance,
          0x44A53C: lambda: 0, 0x227890: answer, 0x1D0E40: lambda: uc.mem_write(files.arg(2), bytes([the["given"]])), 0x44C79C: font_on_stage, 0x449C40: font_named, 0x183F70: no_text, 0x1C9F88: lambda: 0, 0x1C9F7C: lambda: 0}
names, the = {}, {}


def at_call(uc_, address, _size, _data):
    uc_.reg_write(files.R[0], (CALLED[address]() or 0) & 0xFFFFFFFF)
    uc_.reg_write(files.PC, uc_.reg_read(files.LR))


def text_given(_uc, _address, _size, _data):
    """0x5855F4, which goes on to count the glyphs."""
    chars, at = [], files.arg(1)
    while c := struct.unpack("<H", uc.mem_read(at, 2))[0]:
        chars.append(f"{c:04x}")
        at += 2
    out.append(f"text {number(0x100)} {''.join(chars)}")


# --- the steps, on the original's side ---
def new(kind):
    files.new()
    handles.clear()
    frames.clear()
    call(0x6A3988)   # the empty names that code compares with
    call(0x5ECD24)
    hefty = allocate(16)
    uc.mem_write(hefty, b"digital_hefty\0")
    call(0x1B2D94, HEFTY, hefty)
    unknown = allocate(0x20)
    uc.mem_write(unknown, bytes(0x20))
    for at in range(ALL_IDS[0], ALL_IDS[1] + 4, 4):
        if at != HEFTY:
            put(at, unknown)
    for name, at in IDS.items():
        chars = allocate(len(name) + 1)
        uc.mem_write(chars, name.encode() + b"\0")
        call(0x1B2D94, at, chars)
    the["font"] = allocate(0x100)
    uc.mem_write(the["font"] + 0x10 + 0x58, struct.pack("<H", 13))
    manager = allocate(0xF00)
    uc.mem_write(manager, bytes(0xF00))
    put(THE_MANAGER, manager)
    put(manager, manager + 0x100, 0, 2)
    for i, (stage, across, down) in enumerate((UP, DOWN)):
        shape = across / down
        numbers = [across, 1 / across, down, 1 / down, shape, 1 / shape, 2 / shape, (2 - 2 / shape) / 2]
        put(manager + 0x100 + 0x3C * i + 4, stage)
        put(manager + 0x100 + 0x3C * i + 0x1C, *map(bits, numbers))
        out.append("stage " + hexes(manager + 0x100 + 0x3C * i + 0x1C, 8))
    put(manager + 0xE90, bits(1.0), bits(1.5))
    names.clear()
    for name, (end, value) in FONTS.items():
        names[name] = allocate(0x40)
        text(names[name] + 0x14, end)
        put(names[name] + 0x28, value)
    sheets.clear()
    for name, (u, v, width, height, angle, across, down) in PICTURES.items():
        item = sheets[name] = allocate(0x100)
        put(item + 0x14, item + 0x40)
        put(item + 0x40, *map(bits, (u, v, width, height, angle)))
        put(item + 0x2C, item + 0x80)
        text(item + 0x80, "sheet_" + name)
        put(item + 0x94, across, down)
    the["label"], the["kind"] = call({"label": 0x502000, "text": 0x4FFC68}[kind], *([1] if kind == "text" else [])), kind
    the["virtual"] = lambda slot: word(word(the["label"]) + slot)
    call(the["virtual"](0x14), the["label"])


def own(across, down, angle, width, height, scale_x, scale_y, depth, r, g, b, a, stage, enabled, visible, in_tree, autosize):
    label = the["label"]
    put(label + 0x50, *map(bits, (across, down, angle, width, height, scale_x, scale_y, depth, r, g, b, a)), stage)
    uc.mem_write(label + 0x84, bytes((enabled, visible, in_tree)))
    uc.mem_write(label + 0xED, bytes([autosize]))
    call(0x1E3734, label, -1)


def settings(widest, per_page, height, shown, least, keeps, blend, centered, end):
    label = the["label"]
    put(label + 0x150, bits(widest), per_page, height)
    put(label + 0x188, shown, least)
    uc.mem_write(label + 0x14C, bytes([keeps]))
    put(label + 0x160, blend)
    call(0x5034E4, label, centered)
    text(label + 0x134, end)
    call(the["virtual"](0x5C), label)


def event(slot):
    at = allocate(0x20)
    uc.mem_write(at, bytes(0x20))
    put(at + 0x10, 2, 0)
    call(the["virtual"](slot), the["label"], at)


def given_order(order):
    call(0x4A8040, the["label"], order, 0)
    call(the["virtual"](0x30), the["label"])


def hashed(name):
    return zlib.crc32(name.encode()) ^ 0xFFFFFFFF


def named(kind, name, value):
    at = allocate(0x14)
    if kind == "s":
        text(at, value)
    else:
        uc.mem_write(at, struct.pack({"b": "<B", "i": "<i", "f": "<f"}[kind], value))
    out.append(f"knows {call(the['virtual']({'b': 0x44, 'i': 0x48, 'f': 0x4C, 's': 0x50}[kind]), the['label'], hashed(name), at) & 0xFF}")


def called(name, letters, value):
    """`letters`: the kinds of the values it is given, "none" without any, "null" for no values at all."""
    at, the["given"] = allocate(0x100), value
    uc.mem_write(at, bytes(0x100))
    uc.mem_write(at, letters.replace("none", "").encode())
    out.append(f"answers {call(the['virtual'](0x54), the['label'], hashed(name), 0 if letters == 'null' else at, 0)}")


def method(address):
    return lambda *values: call(address, the["label"], *values)


STEPS = {"new": new, "named": named, "called": called, "own": own, "settings": settings, "text": lambda t: call(0x503A9C, the["label"], wide(allocate(0x14), t)),
         "narrow": lambda t: call(0x503A44, the["label"], text(allocate(0x14), t)), "font": lambda t: call(0x503920, the["label"], text(allocate(0x14), t)),
         "page": method(0x502DF4), "glyphs": method(0x5033E4), "look": method(0x50060C), "align": method(0x503398), "centered": method(0x5034E4),
         "marks": method(0x503514), "show_now": method(0x5021C8), "redraw": lambda: call(the["virtual"](0x2C), the["label"]),
         "again": lambda: call(the["virtual"](0x3C), the["label"], 0), "order": given_order, "entered": lambda: event(0xE0), "left": lambda: event(0xE4),
         "apart": lambda: call(the["virtual"](0x1C), the["label"])}


def held():
    label = the["label"]
    byte = lambda at: uc.mem_read(label + at, 1)[0]   # noqa: E731
    common = f"size {hexes(label + 0x5C, 2)} redraw {byte(0xEC)} changes {word(label + 0xE0):x} order_new {byte(0xEE)}"
    if the["kind"] == "text":
        out.append(f"holds {layout.text_shown(label + 0x13C).hex()} {layout.text_shown(label + 0x128).hex()} item {byte(0x150)} {int(word(label + 0xF4) != 0)} "
                   f"text_size {hexes(label + 0xF8, 2)} shift {hexes(label + 0x100, 2)} align {word(label + 0x120)} font {int(word(label + 0x11C) != 0)} {common}")
        return
    call(0x5033BC, label)
    size = [uc.reg_read(getattr(layout.arm, f"UC_ARM_REG_S{i}")) for i in (0, 1)]
    out.append(f"holds {layout.text_shown(label + 0xF4).hex()} {layout.text_shown(label + 0x108).hex()} layout {byte(0x11C)} page {word(label + 0x17C)} glyphs "
               f"{word(label + 0x190)} {word(label + 0x194)} {common} "
               f"font {int(word(label + 0x148) != 0)} height {word(label + 0x158)} first {size[0]:08x} {size[1]:08x} {call(0x503420, label)}")


# --- the steps themselves ---
TEXT = "one two three four five six seven@|eight @[A]nine @[A:0.5] ten\neleven @[gone] twelve\3x @[none] thirteen"
OWN = dict(across=0.1, down=0.2, angle=0.0, width=0.5, height=0.3, scale_x=1.0, scale_y=1.0, depth=0.5, r=1.0, g=0.5, b=0.25, a=1.0, stage=2, enabled=1, visible=1,
           in_tree=1, autosize=1)
SETTINGS = dict(widest=0.3, per_page=1000, height=-1, shown=-1, least=-1, keeps=0, blend=0, centered=0, end="")


def text_runs(own_, redraw):
    """A CText's."""
    start = ("new", "text")
    yield [start, own_(), redraw, ("named", "s", "Text", "one @[A] two|"), redraw, ("order", 7), ("again",), redraw, ("left",), ("entered",), redraw, ("apart",), ("left",)]
    yield [start, own_(width=0.9, scale_x=0.5, angle=0.3, stage=1), ("named", "s", "Text", "a\tQb\2\3cd\t"), ("named", "s", "TextAlignment", "Right"), redraw,
           ("named", "s", "TextAlignment", "Left"), redraw, ("named", "s", "TextAlignment", "Centered"), redraw, ("named", "s", "TextAlignment", "Middle"), redraw]
    yield [start, own_(), ("named", "s", "Text", "long " * 25), redraw, ("named", "i", "Text", 2048), ("named", "i", "Text", 2048), redraw, ("named", "s", "Font", "digital_big"), redraw,
           ("named", "s", "Font", "digital_big"), ("named", "s", "Font", ""), redraw, ("named", "f", "X", 0.4), ("named", "b", "Visible", 0), ("named", "i", "FocusIdx", 4), redraw,
           own_(a=0.0), redraw, own_(enabled=0), redraw, own_(autosize=0), redraw]


def runs():
    """A few by hand, each about one thing, then some drawn."""
    def own_(**other):
        return ("own", *{**OWN, **other}.values())

    def settings_(**other):
        return ("settings", *{**SETTINGS, **other}.values())
    redraw = ("redraw",)
    yield [redraw, own_(), ("text", TEXT), redraw, redraw, ("page", 1), redraw, ("page", 5), ("page", -1), ("glyphs", 3), redraw, ("glyphs", 0), redraw,
           ("glyphs", 900), ("order", 7), ("again",), redraw, ("left",), ("entered",), redraw, ("apart",), redraw]
    yield [own_(stage=1, angle=0.3, scale_x=2.0, scale_y=0.5), settings_(shown=2, blend=1, end="_end"), ("text", TEXT), ("look", 1), ("align", 2), redraw, ("page", 1), redraw]
    yield [own_(autosize=0, width=0.2, height=0.9), settings_(widest=0.9, centered=1, height=9), ("text", TEXT), ("align", 0), ("font", "digital_medium"),
           ("look", 1), redraw, ("page", 1), redraw, ("centered", 0), redraw]
    yield [own_(), settings_(keeps=1, per_page=2, least=9), ("text", "a #key# b"), ("marks", 0), redraw, ("text", "a #key# b"), ("text", "@#x"), redraw, ("marks", 1),
           ("text", "a #key# b"), redraw, ("text", "a  b"), ("narrow", "plain"), ("narrow", "plain"), redraw, ("narrow", ""), redraw]
    yield [own_(enabled=0), ("text", TEXT), redraw, ("show_now", 1), ("show_now", 0), own_(visible=0), redraw, own_(a=0.0), redraw, own_(in_tree=0), redraw,
           ("show_now", 0), own_(stage=0x7FFFFFFF), redraw, ("font", "digital_big"), redraw]
    yield [own_(), ("text", TEXT), ("font", "nobody"), redraw, ("font", "digital_hefty"), redraw, ("font", "digital_hefty"), ("font", "digital_big"), redraw, ("font", "other"),
           ("look", 1), redraw]
    yield [own_(), *[("named", *p) for p in (
        ("s", "Text", TEXT), ("b", "Outline", 1), ("b", "Outline", 1), ("s", "EmbeddedSpritesSuffix", "_end"), ("s", "TextAlignment", "Right"))], redraw, *[
        ("named", *p) for p in (
            ("s", "TextAlignment", "right"), ("b", "IgnoreTextWidthAutosize", 1), ("i", "MinCharWidth", 9), ("i", "MaxLinesPerPage", 2), ("i", "MaxVisibleLines", 1),
            ("i", "LineHeightOverride", 20), ("f", "MaxTextWidth", 0.3))], redraw, ("named", "i", "CurrentPage", 1), redraw, ("called", "GetCurrentPage", "none", 0),
           ("called", "GetNumPages", "none", 0), ("called", "GetNumPages", "b", 1), ("called", "GetNumPages", "null", 0), ("called", "SetParseSpecialCharacters", "b", 0), redraw,
           ("called", "SetParseSpecialCharacters", "none", 0), ("called", "SetParseSpecialCharacters", "null", 0), ("called", "Nothing", "none", 0),
           ("named", "s", "Font", "digital_big"), ("named", "s", "Font", "digital_big"), redraw, ("named", "i", "Text", -12), redraw, ("named", "f", "X", 0.4),
           ("named", "b", "Visible", 0), ("named", "i", "FocusIdx", 4), ("named", "f", "Text", 1.0), ("named", "b", "Font", 1), redraw]
    yield from text_runs(own_, redraw)
    rng = random.Random("label_steps")
    for _ in range(14):
        steps = [own_(), ("text", TEXT)]
        for _ in range(14):
            steps.append(rng.choice([
                lambda: own_(across=rng.random(), down=rng.random(), angle=rng.choice((0.0, 1.0)), width=rng.random(), height=rng.random(), scale_x=rng.uniform(0.3, 2),
                             scale_y=rng.uniform(0.3, 2), depth=rng.random(), r=rng.uniform(-1, 5), a=rng.random(), stage=rng.choice((1, 2)), autosize=rng.getrandbits(1)),
                lambda: settings_(widest=rng.uniform(0.05, 1), per_page=rng.choice((1, 2, 3, 1000)), height=rng.choice((-1, 0, 8, 20)), shown=rng.choice((-1, -1, 0, 1, 3)),
                                  least=rng.choice((-1, 10)), centered=rng.getrandbits(1), end=rng.choice(("", "_end"))),
                lambda: ("text", "".join(rng.choices(["word ", "@[A]", "@[A_end:2]", "\n", "@|", "@@", "longer_word", "\2z"], k=rng.randrange(20)))),
                lambda: ("page", rng.randrange(3)), lambda: ("glyphs", rng.randrange(12)), lambda: ("align", rng.randrange(4)),
                lambda: ("order", rng.choice((3, 0x7FFFFFFF)))])())
            steps.append(redraw)
        yield steps


def on_a_line(step):
    """Numbers as they lie in memory, texts in hex."""
    return " ".join([step[0], *(str(bits(v)) if isinstance(v, float) else str(v) if isinstance(v, int) else (v.encode("utf-16-le").hex() if step[0] == "text" or step[0] == "named" and step[1] == "s" and v is step[3] else v) or "-"
                                for v in step[1:])])


if __name__ == "__main__":
    for address in CALLED:
        uc.hook_add(files.UC_HOOK_CODE, at_call, begin=address, end=address)
    uc.hook_add(files.UC_HOOK_CODE, text_given, begin=0x5855F4, end=0x5855F4)
    asked, wanted = [], []
    for number_, steps in enumerate(runs()):
        for step in itertools.chain([] if steps[0][0] == "new" else [("new", "label")], steps):
            out.clear()
            STEPS[step[0]](*step[1:])
            held()
            asked.append(on_a_line(step))
            wanted.append((number_, step, list(out)))
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(asked) + "\n", stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()
    at = 0
    for number_, step, lines in wanted:
        for line in lines:
            got = ours[at] if at < len(ours) else "nothing"
            if got.strip() != line.strip():
                raise SystemExit(f"run {number_}, {step}:\n  the original: {line}\n  ours:         {got}")
            at += 1
    if at != len(ours):
        raise SystemExit(f"ours says more: {ours[at]}")
    print(f"{len(wanted)} steps as in the original, {at} lines")
