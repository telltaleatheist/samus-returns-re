#!/usr/bin/env python3
"""The pause menu's two questions after Samus's death, ours against the original's: the menu made by its script from your own dump (MSR_DUMP),
the ways into and out of the states 25 and 6, and all that they show, step by step.

The original runs in Unicorn with what menu_scripts.py sets up for it. Run by the test ledger (docs/testing.md)."""
import struct

import menu_scripts as ms
from menu_scripts import GAME, MENUS, allocate, arg, call, out, put, sc, signed, text_at, uc, word

ms.WIDGETS = (*ms.WIDGETS, 0x6A1490, 0x5F4704)   # the static initializers of CHUD and CIngameMenu
INGAME = allocate(0x100)
AFTER_DEATH, ROWS = 25, (0xFE8, 0x1048, 0x10A8, 0x1108)

# The HUD's own work, which reads the whole game: its container's is done in its place.
for own, base in (0x4FB1E8, 0x4F07EC), (0x4FC894, 0x4F1150), (0x4F6D5C, 0x4F0098), (0x4FC7AC, 0x4A8408):
    uc.hook_add(sc.UC_HOOK_CODE, lambda *a: uc.reg_write(sc.PC, a[-1]), user_data=base, begin=own, end=own)


def fades_out():
    seconds, alpha = (uc.reg_read(sc.S0 + i) for i in range(2))
    if alpha != 0x3F800000:
        raise SystemExit("the picture doesn't fade out whole")
    out.append(f"fades out {seconds:08x} {word(arg(1)):08x} {word(arg(1) + 4):08x} {word(arg(1) + 8):08x}\n")
    return 0


def sound():
    out.append(f"not ported 16c948 {ms.sound_told(None)}\n")
    return 0


# The map's marks, and the end that is over are what ours leaves out or does elsewhere.
sc.CALLED[0x16C948] = sound   # which menu_scripts.py has hooked
for address, does in {0x14369C: fades_out, **dict.fromkeys((0x4966CC, 0x250980), lambda: 0)}.items():
    sc.CALLED[address] = does
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def menu():
    return word(word(INGAME + 0x60) + 8)


def make():
    uc.mem_write(INGAME, bytes(0x100))
    call(0x250CAC, INGAME)


def go(state, by_a, at_once, waits_longer):
    call(0x49E630, menu(), state, by_a, at_once, waits_longer)


def came_from(state):
    put(menu() + 0x138, state)


def row(number, at_once, accepted, down):
    call(0x474468, menu(), menu() + ROWS[number], at_once, accepted, down)


# Whole: what the two states move, color and write. The others: whether they are there.
SCREEN = "CircleBackground", "BackgroundLogo", "TopScreenFade", "TopComposition", "BotComposition", "MidComposition"
TOP, INFO = "TopComposition.", "TopComposition.UpperButtonlessInfoComposition"
BOTTOM = [f"BotComposition.{name}" for name in ("ButtonOrnament", "StandardOrnamentBL", "StandardOrnamentBR", *(
    f"ButtonSelect{button}{part}" for button in ("Back", "Accept") for part in ("Base", "IconA", "IconB")))]
MIDDLE = [f"MidComposition.{name}" for name in ("LabelInfo", "SelectionHighlightTop", "SelectionHighlightBot", *(
    f"ButtonMenuBig{i}{part}" for i in range(1, 5) for part in ("Base", "Label")))]
WHOLE = (*SCREEN, INFO, f"{INFO}.LabelTitle", f"{INFO}.TopButtonlessLeftComposition", f"{INFO}.TopButtonlessRightComposition", *BOTTOM, *MIDDLE)
OTHERS = ("UpperComposition", "LowerComposition", "SideComposition", "PercentComposition", "PopUpBotComposition", "AmiiboReader",
          *(TOP + name for name in ("LabelTitleAlt", "OrnamentRight", "OrnamentLeft", "StatusData", "StandardOrnamentTL", "StandardOrnamentTR", "AmiiboTitle", *(
              f"ButtonSelect{button}{part}" for button in ("Abilities", "Status", "MapRight", "MapLeft", "AmiiboHelpLeft", "AmiiboHelpRight")
              for part in ("Base", "IconA", "IconB")))),
          *(f"BotComposition.{name}" for name in ("LabelInfoBig", "MenuTextIndicator", "LabelTuto", "TeleporterSelectButtons", "DescriptionOrnament01",
                                                  "DescriptionOrnament02",
                                                  "NumMarkers", "NumMarkersFlare", "MarkersComposition", "MarkerComposition", "MarkerCell", "DeleteComposition", *(
              f"{button}{part}" for button in ("ButtonSelectMarkers", "ButtonWorldMap", "ButtonAmiibo", "ButtonPreferences", "ButtonMarkersEditor", "ButtonLegend")
              for part in ("Base", "Icon")), *(f"ButtonSelect{way}{part}" for way in ("Up", "Down") for part in ("Base", "IconA", "IconB")))),
          *(f"MidComposition.{name}" for name in ("AbilitiesCore", "WorldMapComposition", "StatusCore", "ControlsComposition")))


def part(path):
    found = ms.find_path(f"IngameMenuRoot.IngameMenuComposition.{path}")
    if not found:
        raise SystemExit(f"the original has no {path}")
    return found


def look(*paths):
    for path in paths:
        at = part(path)
        kind, on = text_at(word(ms.slot(at, 8))), uc.mem_read(at + 0x84, 1)[0]
        said = f"{path} {on} {word(at + 0x48)} {word(at + 0x4C)} {signed(word(at + 0x80))}"
        said += "".join(f" {word(at + o):08x}" for o in (0x50, 0x54, 0x58, 0x5C, 0x60, 0x70, 0x74, 0x78, 0x7C))
        if kind == "CSprite":
            flags = uc.mem_read(at + 0x15D, 5)
            said += f" '{text_at(word(at + 0x140))}' {flags[0]}{flags[1]}{flags[4]} {signed(word(at + 0xDC))}"
        elif kind == "CLabel":
            said += f" {ms.swapped(ms.wide(at + 0x108))} {uc.mem_read(at + 0x198, 1)[0]}"
        out.append(said + "\n")


def others(*paths):
    out.append("there " + "".join(str(uc.mem_read(part(path) + 0x84, 1)[0]) for path in paths) + "\n")


def kept():
    at = menu()
    chosen = word(at + 0x2488)
    out.append("menu " + " ".join(str(signed(word(at + o))) for o in (0x134, 0x138, 0x13C, 0x148)) + " "
               + "".join(str(uc.mem_read(at + o, 1)[0]) for o in (0x140, 0x141, 0x142, 0x150, 0x2400))
               + "".join(f" {word(at + o):08x}" for o in (0x144, 0x23FC, 0x2498, 0x249C))
               + f" {ROWS.index(chosen - at) if chosen else -1} {int(word(word(MENUS) + 0x270) and word(word(word(MENUS) + 0x270) + 8) == at)}\n")
    for hint in 0x964, 0x9FC:
        out.append(f"hint {word(at + hint + 0xC) & 0xFFFF:x} {word(at + hint + 0x10):08x}\n")


def steps(count):
    for _ in range(count):
        call(0x49DFDC, menu(), floats=struct.unpack("<I", struct.pack("<f", 0.0625)))   # which it doesn't go by
        kept()
        look(*WHOLE)


ms.COMMANDS.update({"ingame": make, "ingame_go": go, "ingame_from": came_from, "ingame_row": row, "ingame_look": look, "ingame_others": others,
                    "ingame_kept": kept, "ingame_steps": steps})


def commands():
    everything = ("ingame_look", *WHOLE), ("ingame_others", *OTHERS)
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "ingame",
    yield "ingame_kept",
    yield from everything
    # Shown once play is over, with a moment to rest in, and another row chosen, back and forth and then accepted.
    yield "ingame_go", AFTER_DEATH, 1, 0, 1
    yield "ingame_steps", 60
    yield from everything
    for number, accepted, down, then in (1, 0, 1, 3), (0, 0, 0, 6), (1, 0, 1, 12), (1, 1, 0, 0):
        yield "ingame_row", number, 0, accepted, down
        yield "ingame_steps", then
    # Is the player sure, no; and again, yes.
    yield "ingame_go", 6, 1, 0, 1
    yield "ingame_steps", 40
    yield from everything
    yield "ingame_go", AFTER_DEATH, 0, 0, 1
    yield "ingame_steps", 30
    yield from everything
    yield "ingame_go", 6, 1, 0, 0
    yield "ingame_steps", 24
    yield "ingame_row", 0, 0, 1, 0
    yield "ingame_go", 1, 0, 0, 1
    yield "ingame_steps", 17   # until play is there, whose own step isn't compared here
    yield from everything
    # On with the game, at once and by a change; and the second question by another way than the first.
    yield "ingame_go", AFTER_DEATH, 0, 1, 0
    yield "ingame_steps", 5
    yield "ingame_go", 1, 1, 0, 0
    yield "ingame_steps", 9
    yield from everything
    yield "ingame_go", 6, 0, 1, 0
    yield "ingame_steps", 3
    yield "ingame_go", 1, 0, 0, 1
    yield "ingame_steps", 16
    yield "ingame_from", 3   # as after a state that isn't one of these: all that play shows comes back
    yield "ingame_go", 1, 0, 1, 0
    yield "ingame_kept",
    yield from everything


if __name__ == "__main__":
    ms.compare(commands(), True)
