#!/usr/bin/env python3
"""The functions that a level's scripts call for who plays, for its entities and their sounds and for what the blackboard keeps of it, ours (src/game/script/level_functions.cpp) against the
original's: scripts call them for the "thing" of entity_scripts.py, for Samus and for one who isn't there, now and then with a wrong argument, and what they give back is printed; what the sounds
are told, what the entity and its fourth part keep and what the blackboard has are compared too. That part is a trigger with some in it, a spawn group, a spawn point, a pool or none of them, by the name that the script
looks for. The scripts are made up. Stood in for in the original: how a trigger turns on and off (0x3219A0, 0x321B64; triggers.py has it) and the classes of the parts; the player's info is without its
reserve tanks. What the functions of the
sub-areas and of the arenas hand on is checked in the original alone, as it is written here (0x2DF470, 0x2DF08C, 0x161E08's kin, 0x2A4104, 0x2A412C, 0x2A4234, 0x59166C, 0x1B7A8C; sub_area_parts.py, scenery.py and arenas.py have what they do), but for the preferred crossing.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entity_scripts as things  # noqa: E402
import script_calls as host  # noqa: E402
import script_items as items  # noqa: E402
from script_calls import GAME, GOES, SCRATCH, SUB_AREAS, UC_HOOK_CODE, allocate, arg, call, out, put, text_at, text_in, uc, word  # noqa: E402

KINDS = ("TRIGGER", "SPAWNGROUP", "SPAWNPOINT", "HAZAROUSPOOL")
CLASSES = dict(zip(KINDS, (0x1A88E8, 0x1F3370, 0x188A38, 0x122FDC)))
NUMBERS = ("0", "1", "0.3", "-1", "300", "1200.5")
NAMES, SECTION = ("'thing'", "'thing'", "'thing'", "'thing'", "'samus'", "'nobody'"), ""       # without a level it is the nameless one
handed, special, found = [], {}, things.found


def is_a():
    """0x1EB828: a part of a class, by its record."""
    return int(arg(0) == special.get("part") and arg(1) == RECORDS[special["kind"]])


def turns(on):
    def does():
        entity = word(arg(0) + 8)
        if not on and uc.mem_read(arg(0) + 0x18, 1)[0] and uc.mem_read(entity + 0x1C4, 1)[0] and (word(entity + 0x60) or not uc.mem_read(entity + 0x120, 1)[0]):
            put(arg(0) + 0x40, 0)                                      # it was on, and its entity is in play: all go out (0x17F5A0)
        uc.mem_write(arg(0) + 0x18, bytes([on]))
        things.hears("triggers turned")
        return 0
    return does


def hands(name, form):
    """What a sub-area function is given: names, and flags of which the fourth and on are on the stack."""
    def does():
        values = [arg(1 + i) for i in range(len(form))]
        handed.append((name, *(text_at(word(word(value))) if letter == "s" else value & 0xFF for letter, value in zip(form, values))))
        return 0
    return does


SECTION_ID = word(host.text_id(SECTION))
RECORDS = {kind: call(at) for kind, at in CLASSES.items()}
for address, answer in {0x1EB828: is_a, 0x3219A0: turns(1), 0x321B64: turns(0), 0x1ED424: lambda: SECTION_ID, 0x2DF470: hands("setup", "ssbb"), 0x2DF08C: hands("area", "s"),
                        0x2A4104: hands("first cave", "ss"), 0x2A412C: hands("cave", "ss"), 0x2A4234: hands("another cave", "s"),
                        0x59166C: lambda: handed.append(("hidden", arg(2), arg(1) & 0xFF, arg(4) & 0xFF)) or 0, 0x1B7A8C: lambda: handed.append(("item", arg(1), arg(2) & 0xFF)) or 0,
                        **{each: lambda: arg(0) for each in (0x135AA4, 0x1353F4, 0x136AD4, 0x1AE614)}}.items():
    host.CALLED[address] = answer
    uc.hook_add(UC_HOOK_CODE, host.at_call, begin=address, end=address)


def part(name, kind, on):
    """The thing's fourth part, of that name and class, or of another class; a spawn point made the thing itself last, or nothing."""
    entity, its, settings, parts = things.its["entity"], allocate(0x200), allocate(0x30), allocate(16)
    uc.mem_write(its, bytes(0x200))
    call(0x1B2D94, settings + 8, text_in(SCRATCH + 0x900, name.encode()))
    table = allocate(0x100)
    put(table, *[GOES] * 0x40)                                         # it is told things too, and says nothing
    put(its, table)
    put(its + 8, entity)
    put(its + 0x28, settings)
    uc.mem_write(its + 0x18, bytes([on]))
    uc.mem_write(its + 0x7D, bytes([on]))
    uc.mem_write(its + 0x78, bytes([on]))
    if kind == "SPAWNPOINT" and on:
        handle = allocate(12)
        put(handle, 0, 0, entity)
        put(its + 0x98, handle)
    turns = allocate(0x98)                                             # it is the last boss that came, or none did
    uc.mem_write(turns, bytes(0x98))
    if on:
        boss = allocate(12)
        put(boss, 0, 0, entity)
        put(turns + 0x90, boss)
    put(0x76F228, turns)
    put(parts, *things.its["parts"], its)
    put(entity + 0x44, parts, 4)
    special.update(part=its, kind=kind if kind in KINDS else None)
    RECORDS[None] = -1
    shows()


def inside(who):
    """Who is in the trigger: the thing, of a class or of none, Samus, one who is gone (no), or nobody (0)."""
    its, player = special["part"], items.there["part"]
    entries = []
    for each in who:
        handle = allocate(12)
        if each in "tn":
            put(things.its["entity"] + 0x5C, kind := allocate(0x40) if each == "t" else 0)
            if kind:
                call(0x1B2D94, kind + 0x38, text_in(SCRATCH + 0x900, b"crawler"))
        put(handle, 0, 0, {"t": things.its["entity"], "n": things.its["entity"], "s": word(player + 8), "g": 0, "0": 0}[each])
        entries += [0 if each == "0" else handle, 0, 0, 0]
    put(its + 0x40, len(who), *entries)


def shows():
    state = {"TRIGGER": 0x18, "SPAWNGROUP": 0x7D, "HAZAROUSPOOL": 0x78}.get(special.get("kind"))
    areas = word(SUB_AREAS)
    out.append(f"part {uc.mem_read(special['part'] + state, 1)[0] if state else '-'} crossing {word(areas) if areas else 0}\n")


def does(path):
    things.does(path)
    shows()
    host.show()
    host.board("now", SECTION, "GAME", "Legend", "other")


COMMANDS = {**things.COMMANDS, "part": part, "inside": inside, "does": does}


def on_our_line(command):
    return "\t".join((command[0], *(str(int(each)) if isinstance(each, bool) else each for each in command[1:]))) if command[0] in ("part", "inside") else things.on_our_line(command)


def a_line(rng, has_audio):
    a = rng.choice
    n, of, flag, sound = (lambda: a(NUMBERS)), a(NAMES), (lambda: a(("true", "false"))), a(("'a/one.wav'", "'a/two.wav'", "''"))
    four = ", ".join(n() for _ in range(4))
    key, section = a(("'one'", "'two'", "'THREE'")), a(("''", "'other'", "'GAME'"))
    line = a((
        f"print(Game.IsEntityInsideTrigger({of}, {a((*NAMES, repr('Thing'), repr('')))}))",
        f"local t = Game.GetEntitiesInsideTrigger({of}) if type(t) == 'table' then for _, n in ipairs({{'thing', 'samus', 'nobody'}}) do print(n, t[n]) end else print(t) end",
        f"local e = Game.{a(('GetPlayer', 'GetDefaultPlayer', 'GetSecondaryPlayer'))}() print(e and e.sName)", "local e = Game.GetBoss() print(e and e.sName)", f"print(Game.{a(('GetVariaSuitOn', 'GetGravitySuitOn'))}())", f"Game.SetItemAmount('samus', {a(('ITEM_VARIA_SUIT', 'ITEM_GRAVITY_SUIT'))!r}, {n()})",
        f"print(Game.EnableEntity({a(('thing', 'thing', 'samus', 'nobody'))!r}))", *(f"print(Game.{each}({of}))" for each in ("EnableTrigger", "DisableTrigger", "SaturateSpawnGroup", "DesaturateSpawnGroup", "IsPoolActivated")),
        f"local e = Game.GetEntityFromSpawnPoint({of}) print(e and e.sName)", f"print(Game.PlayEntitySound({sound}, {of}, {four}))", f"Game.PlayEntitySound({sound}, {of}, {four}, {a(('MUSIC', 'OTHER'))!r})",
        f"print(Game.PlayEntitySoundContinueOnDead({sound}, {of}, {four}))", f"Game.PlayEntityLoop({sound}, {of}, {four}, {flag()})", f"Game.PlayEntityGUISound({sound}, {of}, {n()}, {n()})",
        f"Game.PlayEntityGUILoop({sound}, {of}, {n()}, {n()}, {flag()})", f"Game.StopEntitySound({of if has_audio and 'samus' not in of else repr('nobody')}, {sound}, {n()})",
        f"print(Game.SetSafeFarPlaneFactor({n()}))", "print(Game.GetSafeFarPlaneFactor())", f"print(Game.GetFromGameBlackboard({key}))", f"Game.WriteToGameBlackboard({key}, {flag()})", f"Game.WriteToGameBlackboardSection({section}, {key}, {flag()})",
        f"print(Game.GetScenarioBlackboardSectionID({a(('level', 'Level', 'arena', 'nowhere', ''))!r}))", f"Game.SetScenarioBlackboardSectionID({a(('level', 'arena'))!r}, {a(('PART', 'other', ''))!r})",
        f"Game.{a(('UnlockAmiiboMenu', 'UpdateLegendSpecialEnergyCloud', 'UpdateLegendSpecialEnergyBestowalStatue'))}()",
        f"Game.SetSubAreasPreferredTransitionType({a(('Camera', 'Fade', 'None', 'camera'))!r})",
        "local i = Game.GetPlayerInfo() print(i.iHazardousCount, i.iHeatZoneCount, i.m_bIgnoreShellWithIceBeam, i.sInputPreset)",
        f"Game.GetPlayerInfo():{a(('Increment', 'Decrement', 'Reset'))}{a(('Hazardous', 'HeatZone'))}Count()", f"Game.GetPlayerInfo().m_bIgnoreShellWithIceBeam = {flag()}",
        f"Game.GetPlayerInfo():{a(('SwitchInputPreset()', *(f'SetInputPreset({each!r})' for each in ('DIGITAL', 'ANALOG', 'digital', 'OTHER'))))}"))
    return line if rng.random() > 0.05 else line.replace(", ", ", nil, ", 1)


def a_run(rng):
    yield ("new",)
    yield "inventory", rng.random() < 0.8
    has_audio = rng.random() < 0.9                                      # without, the original reads through null to stop a sound
    yield "entity", rng.random() < 0.5, rng.random() < 0.5, False, has_audio, rng.randrange(3), rng.random() < 0.5
    name = rng.choice(KINDS)
    yield "part", name, name if rng.random() < 0.8 else "none", rng.random() < 0.5
    if name == "TRIGGER":
        yield "inside", "".join(rng.choice("tnsg0") for _ in range(rng.choice((0, 1, 2, 4, 16))))
    for step in range(rng.randrange(10, 20)):
        yield "file", f"t{step}.lc", "\n".join(a_line(rng, has_audio) for _ in range(rng.randrange(1, 5))).encode()
        yield "does", f"t{step}.lua"
    yield "file", "last.lc", f"print(Game.DeleteEntity({rng.choice(('thing', 'nobody'))!r}))".encode()      # which isn't found any more then
    yield "does", "last.lua"


def hands_on():
    """The original alone: which argument is which."""
    host.new()
    items.there.clear()
    items.inventory(True)
    host.file("h.lc", b"Game.SetSubAreaCurrentSetup('a', 's', true) Game.SetSubAreaCurrentSetup('a', 's', false, true) Game.SetSubAreaEnabled('b', true, false)"
              b" Game.SetArenaDefaultSpawnGroup('a', 'g') Game.SetArenaSelectedSpawnGroup('a', 'h') Game.SetArenaNewRandomSelectedSpawnGroup('b')"
              b" Game.HideScenarioItemByName('i', true) Game.HideScenarioItemByName('i', false, false) Game.SetScenarioItemEnabledByName('i', false) Game.SetScenarioItemEnabledByName('i', true)")
    item = word(host.text_id("i"))
    put(word(GAME) + 0x318, allocate(0x100))
    out.clear()
    host.run("h.lua")
    if [each[:4] for each in handed] != [("setup", "a", "s", 1), ("setup", "a", "s", 0), ("area", "b"), ("first cave", "a", "g"), ("cave", "a", "h"), ("another cave", "b"), ("hidden", item, 1, 1),
                                          ("hidden", item, 0, 0), ("item", item, 0), ("item", item, 1)]:
        raise SystemExit(f"the original hands on {handed}: {out}")


def main():
    rng = random.Random("level_functions")
    runs, commands, theirs, lines = 120, [], [], []
    for run in range(runs):
        for command in a_run(rng):
            if command[0] == "new":
                items.there.clear()
            out.clear()
            COMMANDS[command[0]](*command[1:])
            if command[0] != "file":
                host.show()
            lines.append(on_our_line(command))
            if command[0] == "does":
                lines.append("\t".join(("board", "now", SECTION, "GAME", "Legend", "other")))
            commands.append((run, command))
            theirs.append("".join(out))
    hands_on()
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours, at = program.stdout.decode("latin-1").splitlines(), 0
    for i, ((run, command), wanted) in enumerate(zip(commands, theirs)):
        for line in wanted.splitlines():
            if at >= len(ours) or ours[at] != line:
                raise SystemExit(f"run {run}, {command}, after {[c for _, c in commands[max(0, i - 2):i]]}:\n  the original: {line}\n  ours:         "
                                 f"{ours[at] if at < len(ours) else 'nothing'} (stopped with {program.returncode})")
            at += 1
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} lines more")
    print(f"{runs} runs, {len(commands)} commands, {', '.join(f'{n} {what}' for what, n in found.items())}")


call(0x5F8BF8)                              # the class of the player's info, and its one, with its two button layouts
call(0x13CACC, 0x798F84)
call(0x115B40, word(GAME) + 0x100)
call(0x115674, word(GAME) + 0x100)
for at, name in {0x708708: b"ITEM_VARIA_SUIT", 0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708EC8: b"TRIGGER", 0x708D70: b"SPAWNGROUP", 0x708D7C: b"SPAWNPOINT", 0x7084D4: b"HAZAROUSPOOL", 0x70839C: b"GAME", 0x707A00: b"AMIIBO_MENU_UNLOCKED", 0x707C10: b"spenergycloud",
                 0x707C7C: b"spenergybestowalstatue", 0x707CD4: b"Legend"}.items():   # as its initializers do (0x603998, 0x603B8C)
    call(0x1B2D94, at, text_in(SCRATCH, name))
put(0x76F360, scene := allocate(0x240))
drawer = allocate(0x9010)                   # of which only the number for a view aslant is asked
put(scene + 0x230, drawer)
put(drawer + 0x9008, 0x3F800000)
host.START = host.keep()
if __name__ == "__main__":
    main()
