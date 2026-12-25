#!/usr/bin/env python3
"""The menus' manager and the scripts that make its widgets, ours against the original's: the start, widgets made, set, asked and
called by scripts, and then the whole tree of them.

    menu_scripts.py made-up    scripts made up here
    menu_scripts.py dump       the scripts of your own dump (MSR_DUMP): what the program starts with, and the main menu

The original runs in Unicorn with what script_calls.py sets up for it. Run by the test ledger (docs/testing.md)."""
import os
from pathlib import Path
import struct
import subprocess
import sys

import script_calls as sc
from script_calls import CALLED, SCRATCH, STATE, allocate, arg, call, out, put, signed, slot, string_of, text_at, text_in, uc, word

ROOT = Path(__file__).resolve().parents[2]
# The static initializers of the widgets' classes, base first: the common base, container, sprite, label, text. And of the menus' names.
WIDGETS, NAMES = (0x61755C, 0x65D270, 0x5EB1E0, 0x6A2E9C, 0x6A2888), 0x603B8C
MENUS, TEXTS, DEVICES, QUEUE = 0x76F32C, 0x76F250, 0x76F300, 0x76F298
SIZES = [(400, 240), (320, 240), (400, 240), (400, 240), (320, 240)]   # of the scene's passes


def pass_size():
    width, height = SIZES[arg(3)]
    put(arg(1), width)
    put(arg(2), height)
    return 1


def names_font():
    texts = [text_at(word(arg(i))) for i in (1, 2, 3)]
    out.append(f"font {' '.join(texts)} {arg(4)} {arg(5) & 0xFF}\n")
    return 0


OUTSIDE = {**dict.fromkeys((0x175A28, 0x175B10, 0x150770, 0x15548C, 0x158FFC, 0x19B120), lambda: 0),   # layers and cameras
           0x122150: lambda: 0, 0x17AC0C: pass_size, 0x44C3A8: names_font, 0x44C79C: lambda: 0}
for address, does in OUTSIDE.items():
    CALLED[address] = does
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def set_up():
    for start in (NAMES, *WIDGETS):
        call(start)
    put(sc.CLASS_REGISTRY, call(0x1A5820, allocate(0x58)))
    call(0x11E3E0, word(sc.CLASS_REGISTRY))
    put(MENUS, call(0x111784, allocate(0xEE8)))
    put(TEXTS, call(0x149334, allocate(0x1044)))
    pad = allocate(0x20)
    put(DEVICES, allocate(0x20))
    put(word(DEVICES), pad)
    put(QUEUE, allocate(0x2010))
    sc.START = sc.keep()


def start():
    call(0x111428, word(MENUS))


def delete(path):
    root = word(word(MENUS) + 0x1C)
    call(0x18C774, word(MENUS), call(0x4F0458, root, string_of(path)))


def language(number):
    out.append(f"language {text_at(call(0x2F3EAC, number))}\n")


def wide(at):
    return bytes(uc.mem_read(word(at + 4), 2 * word(at + 8))).hex() if word(at + 8) else ""


def swapped(text):
    """Two bytes to a character, the higher one first."""
    return "".join(text[i + 2:i + 4] + text[i:i + 2] for i in range(0, len(text), 4))


def tree(at=None, depth=0):
    at = at or word(word(MENUS) + 0x1C)
    name, kind = text_at(word(word(at + 0xD0))), text_at(word(slot(at, 8)))
    look = struct.unpack("<15I", uc.mem_read(at + 0x48, 0x3C))
    b = uc.mem_read(at, 0x1A0)
    said = f"{' ' * depth}{name} {kind} {look[0]} {look[1]}" + "".join(f" {x:08x}" for x in look[2:14])
    said += f" {signed(look[14])} {b[0x84]}{b[0x85]}{b[0x86]} {signed(word(at + 0xD4))} {signed(word(at + 0xD8))} {signed(word(at + 0xDC))}"
    said += f" {b[0xE9]}{b[0xEA]}{b[0xED]}{b[0xEF]} {word(at + 0xB8)}"
    if kind == "CSprite":
        said += f" '{text_at(word(at + 0x104))}' '{text_at(word(at + 0x140))}'"
        said += "".join(f" {word(at + o):08x}" for o in (0x118, 0x11C, 0x120, 0x124, 0x128, 0x130))
        said += f" {word(at + 0x12C)} " + "".join(str(b[o]) for o in range(0x15C, 0x162))
    elif kind == "CLabel":
        said += f" {swapped(wide(at + 0xF4))} {swapped(wide(at + 0x108))} '{text_at(word(at + 0x120))}' {b[0x180]}{b[0x198]}"
    elif kind == "CText":
        said += f" {swapped(wide(at + 0x128))} '{text_at(word(at + 0x108))}' {word(at + 0x120)}"
    out.append(said + "\n")
    if kind == "CDisplayObjectContainer":
        node = word(at + 0xF4 + 8)
        while node:
            tree(word(node), depth + 1)
            node = word(node + 4)


COMMANDS = {"new": sc.new, "file": sc.file, "run": sc.run, "start": start, "delete": delete, "language": language, "tree": tree}

MANAGER = b"""
GUI.AddFont('small', 'a.bfont', 'x', 2, true) GUI.AddFont('odd', 'b.bfont', '', 3, false) GUI.AddFont('less', '', '', -1, false)
function GUIManager.main()
  root = GUI.GetDisplayObject('[Root]')
  print(type(root), root.ID, root == GUI.GetDisplayObject('[Root]'), Game.GetCurrentLanguage() == '')
end
"""
PRINTS = b"function show(...) local t = {...} for i = 1, select('#', ...) do local v = t[i] print(type(v) == 'userdata' and v.ID or type(v) == 'number' and string.format('%.9g', v) or v) end end "
SCRIPTS = (
    # Made on their own, in a container, in something that is none, under a name that is taken, of no class; with too much and too little.
    b"box = GUI.CreateDisplayObjectEx('Box', 'CDisplayObjectContainer', {X = 0.5, Y = 0.25, StageID = 'Up', Enabled = true, Depth = '0.05'}) show(box, root:AddChild(box))",
    b"one = GUI.CreateDisplayObject(box, 'One', 'CSprite', {SizeX = 0.5, SizeY = 0.25, SpriteSheetItem = 'face', ColorR = 0.5, Focusable = true, FocusIdx = 3})",
    b"text = GUI.CreateDisplayObject('Box', 'Text', 'CLabel', {Text = 'some #KEY text', Font = 'small', LeftX = '0.02', BottomY = '0.02', Outline = true})",
    b"line = GUI.CreateDisplayObject(box, 'Line', 'CText', {Text = 'a line', TextAlignment = 'Right', Visible = false})",
    b"show(GUI.CreateDisplayObject(one, 'Under', 'CSprite', {})) show(GUI.CreateDisplayObject(box, 'One', 'CLabel', {X = 1}))",
    b"print(GUI.CreateDisplayObject('Nobody', 'x', 'CSprite', {}), GUI.CreateDisplayObject(nil, 'x', 'CSprite', {}), select('#', GUI.CreateDisplayObject(box, 'x', 'CSprite', {}, 1)))",
    b"GUI.AddFont('few', 'c')", b"GUI.CreateDisplayObjectEx('x', 'CSprite')", b"GUI.CreateDisplayObject(box, 'x')", b"print(select('#', GUI.CreateDisplayObjectEx('x', 'CSprite', {}, 2)))",
    # Found by path.
    b"show(GUI.GetDisplayObject('Box.One'), GUI.GetDisplayObject('Box'), GUI.GetDisplayObject('')) print(GUI.GetDisplayObject('Box.Two'), GUI.GetDisplayObject('Root'), select('#', GUI.GetDisplayObject('a', 'b')))",
    # Set, by itself and by path; what isn't there, or no table.
    b"GUI.SetProperties(one, {X = 0.125, ScaleX = 2, Angle = 1.5, Autosize = false, BlendMode = 'Additive', FlipX = true}) GUI.SetHierarchyProperties('Box', {ColorA = 0.5, Y = 0.75})",
    b"GUI.SetProperties('Nobody', {X = 1}) GUI.SetProperties(one, {X = 9}, 1) GUI.SetProperties(3, {X = 9}) GUI.SetProperties(one, {Nothing = 1, X = 'x'})",
    b"GUI.SetProperties(one, 5)",
    b"GUI.SpriteSetUseColorModeDefault(one, false) GUI.SpriteSetFilterEnabled('Box.One', true) GUI.SpriteSetUseColorModeDefault(text, false) GUI.SpriteSetFilterEnabled('Nobody', true)",
    b"GUI.SpriteSetFilterEnabled(text)", b"GUI.SpriteSetFilterEnabled(one, false, 1)",
    b"GUI.SetLabelText(text, 'new \\200 #A#') GUI.SetLabelText('Box.Text', 'newer') GUI.SetLabelText(one, 'x') GUI.SetLabelText(one) GUI.SetLabelText(line, 'x') GUI.SetLabelText(text, 12)",
    b"GUI.SetLabelText(text)",
    # Set as fields: each kind of value, a name that isn't there, and what can't be one.
    b"one.X = 0.375 one.Enabled = true one.SpriteSheetItem = 'none' one.X = V3D(1, 2, 3) one.Nothing = 5 one[1] = 2 text.Text = 'by a field' one.FocusIdx = 4 one.Angle = '2'",
    b"one.X = one", b"one.X = nil", b"one.X = {}", b"one[true] = 1", b"__DisplayObjectType.__newindex(3, 'X', 1) __DisplayObjectType.__newindex(V3D(1, 2, 3), 'X', 1)",
    # Read: each kind of value, those worked out from the parents, and the paths. Not ScreenIdx (docs/fixes.md).
    b"show(one.ID, one.X, one.Enabled, one.StageID, one.Parent, one.Path, one.GlobalStageID, one.GlobalX, one.GlobalEnabled, one.InDisplayList, one.GlobalSizeX, box.Parent, root.Parent)",
    b"print(one.Nothing)", b"print(one[1])", b"print(one[true])", b"print(one.x)",
    # Called: found, not found, tables, nothing given back; wrong and too many arguments; a function kept, and used on another.
    b"show(box:FindChild('One'), root:FindDescendant('Box.Text'), box:GetNumChildren()) print(box:FindChild('Two'), select('#', box:FindChild('Two')), select('#', box:FindChild(1)))",
    b"local t = one:GetAABB() show(t.x0, t.y0, t.x1, t.y1) local n = 0 for _ in pairs(t) do n = n + 1 end print(n)",
    b"print(select('#', one:SetColor(1, 0.5, 0.25, 0.125)), select('#', one:SetColor(1, V3D(0.5, 0.75, 1)))) show(one.ColorR, one.ColorG)",
    b"print(select('#', one:SetEnabled(false, {}, nil)), one.Enabled, select('#', one:SetEnabled('x')), select('#', one:SetSortKeyOverride(-3, false)))",
    b"print(select('#', box:FindChild('One', 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)), select('#', box:FindChild('One', 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16)))",
    b"local f = box.FindChild show(f(root, 'Box')) print(pcall(f, 3)) print(pcall(f, V3D(1, 2, 3), 'x')) print(type(one.SetAutoRotateVelocity), box:AddChild(nil))",
    b"one:SetAutoRotateVelocity(-3) print(box:AddChild(one)) other = GUI.CreateDisplayObjectEx('Other', 'CSprite', {}) print(box:AddChild(other), other.Path)",
    # Whether two are the same.
    b"print(one == box:FindChild('One'), one == box, one ~= other, one == 3) print(getmetatable(one) == __DisplayObjectType, pcall(__DisplayObjectType.__eq, one, V3D(1, 2, 3)))",
    b"print(pcall(__DisplayObjectType.__index, V3D(1, 2, 3), 'X')) print(__DisplayObjectType.__index(3, 'X'))",
    # Screens.
    b"show(GUI.CreateCompInstanceEx('Top', 'Screen', {X = 0.5, StageID = 'LoadingDn'})) print(GUI.CreateCompInstanceEx('Top', 'Missing', {}), select('#', GUI.CreateCompInstanceEx('Top', 'Screen', {}, 1)))",
)
AFTER = (b"print(other == other) print(other == one)", b"other.X = 1", b"print(other.X, other.Nothing, GUI.SetProperties(other, {X = 1}), GUI.CreateDisplayObject(other, 'x', 'CSprite', {}))",
         b"local f = one.GetAABB print(select('#', f(other)), box:FindChild('Other'), box:AddChild(other))", b"one, other, box, text, line, root = nil collectgarbage()")


def made_up():
    yield ("new",)
    for number in (0, 5, 7, 8, 0x7FFFFFFF):
        yield "language", number
    yield "file", "gui/scripts/guimanager.lc", MANAGER
    yield "file", "gui/scripts/screen.lc", (b"function Screen.main() print('main') end function Screen.Create(name, given) local top = GUI.CreateDisplayObjectEx(name, "
                                            b"'CDisplayObjectContainer', given) GUI.CreateDisplayObject(top, 'In', 'CSprite', {}) root:AddChild(top) return top end")
    yield ("start",)
    yield "file", "t.lc", PRINTS + b"GUI.AddSpriteSheetItem('face', 'faces', {TextureWidth = 64, TextureHeight = 32, UPixelScale = 16, VPixelScale = 8})"
    yield "run", "t.lua"
    for text in SCRIPTS:
        yield "file", "t.lc", text
        yield "run", "t.lua"
        yield ("tree",)
    yield "delete", "Box.Other"
    for text in AFTER:
        yield "file", "t.lc", text
        yield "run", "t.lua"
        yield ("tree",)


def of_the_dump():
    sys.path.insert(0, str(ROOT / "tools"))
    import packs
    rom, wanted = packs.RomFs(os.environ["MSR_DUMP"]), {}
    yield ("new",)
    for path in rom.files:
        if path.endswith(".pkg"):
            data = rom.read(path)
            wanted.update({h: data[start:end] for h, start, end in packs.read_pack(data)})
    for path in rom.files:
        if path.startswith("gui/scripts/") and path.endswith(".lc"):
            yield "file", path, rom.read(path)
    for path in ("system/scripts/utils.lc", "system/scripts/logiccallbacks.lc"):
        yield "file", path, rom.read(path) if path in rom.files else wanted[packs.name_hash(path)]
    yield ("start",)
    yield ("tree",)
    yield "file", "t.lc", b"GUI.GetDisplayObject('[Root]'):AddChild(GUI.CreateCompInstanceEx('MainMenu', 'MainMenuComposition', {}))"
    yield "run", "t.lua"
    yield ("tree",)


def main():
    set_up()
    lines, theirs, commands = [], [], list({"made-up": made_up, "dump": of_the_dump}[sys.argv[1]]())
    for command in commands:
        out.clear()
        COMMANDS[command[0]](*command[1:])
        if command[0] != "file":
            out.append(f"stack {call(0x17E468, word(STATE))}\n")
        lines.append("\t".join(p.hex() if isinstance(p, bytes) else str(p) for p in command))
        theirs.append("".join(out).encode("latin-1"))
    if sys.argv[1] == "dump" and any(b"error: " in said for said in theirs):
        raise SystemExit("a script of the dump stops with an error, in the original as well")
    done = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours, at = done.stdout, 0
    for command, wanted in zip(commands, theirs):
        if ours[at:at + len(wanted)] != wanted:
            got, wanted = ours[at:at + len(wanted) + 300].split(b"\n"), wanted.split(b"\n")
            first = next(i for i in range(len(wanted)) if i >= len(got) or got[i] != wanted[i])
            raise SystemExit(f"{command}, line {first}:\n  the original: {wanted[first]}\n  ours:         {got[first] if first < len(got) else 'nothing'} "
                             f"(stopped with {done.returncode})")
        at += len(wanted)
    if done.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {done.returncode} and said {len(ours) - at} bytes more")
    widgets = theirs[-1].count(b"\n") - 1
    print(f"{len(commands)} commands answered as the original does, {widgets} widgets in the last tree")


if __name__ == "__main__":
    main()
