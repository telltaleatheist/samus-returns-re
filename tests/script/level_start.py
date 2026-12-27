#!/usr/bin/env python3
"""What a level's script does as Samus arrives, ours against the original's. Two parts, each called by made-up scripts:

A thing that is used by standing in the right place (src/game/world/smart_object.h), of the plain class (0x39F6DC) and of the platform's (0x518CCC): given its values (0x39FB0C), begun (0x39FEB8), its
functions called by scripts with and without values (0x234FD0, 0x39F660, 0x39F524, 0x518A80, 0x39FEA8), its own script (0x39F540, 0x3A03CC), while the entity it names is there, going or not there.
Cutscenes (src/game/world/cutscene.h) of one to four takes: launched (0x22C964, 0x162A1C, 0x182740, 0x1BA3F4) and passed over (0x2ECAD4, 0x59CAC0, 0x2ECE90, 0x2ED96C), as the original does with one
that the player skips. Each of their scripts prints whether a cutscene plays (0x232AF8) and which takes are marked as played (0x242DE0). And whether the player's input is on (0x23AF9C, 0x145164).

Stood in for in the original: everything that a take does but its scripts, the marks and the next take, that is each call out of those functions that isn't in RUNS; reading a take (0x163250); its run to
the end (0x1BAB74), which here only says what comes next. So what the player's parts are told (0x1B9C24, 0x592EBC) isn't compared. The takes can all be skipped, as the original's skip stops at one that
can't be. And what follows from the player's input being off (0x1451E8), which is input_part's. On the script host of script_calls.py and the entity of script_items.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_calls as host  # noqa: E402
import script_items as items  # noqa: E402
from script_calls import CALLED, GAME, GLOBALS, GOES, R, SCRATCH, STATE, UC_HOOK_CODE, allocate, arm, at_call, bits, call, out, put, slot, string_of, text_at, text_id, text_in, uc, word  # noqa: E402

MANAGER, PLAYED = 0x76F320, 0x706EB0
MAKES = {"plain": 0x39F6DC, "platform": 0x518CCC}
PARTS_OF_A_TAKE = {0x162A1C: 400, 0x182740: 700, 0x1BA3F4: 1920, 0x2ECAD4: 872, 0x2ECE90: 1040, 0x2ED96C: 356, 0x59CAC0: 520, 0x22C964: 156}
# What they call that is run: themselves, scripts, texts and names, streams, the blackboard, the player, and whether a take can be skipped.
RUNS = {*PARTS_OF_A_TAKE, 0x18406C, 0x2251B8, 0x16E660, 0x1912A8, 0x1913C0, 0x1B28E8, 0x1D0180, 0x1B2EBC, 0x1B3180, 0x1C5428, 0x6A4F40, 0x1A5654, 0x59C40C, 0x19E928, 0x1BAB74, 0x1D13D4}
its, takes, found = {}, {}, {}


def hears(what):
    found[what] = found.get(what, 0) + 1


def finds_take():
    return takes.get(text_at(word(host.arg(1))) if word(host.arg(1)) else "", 0)


def runs_to_its_end(*_):
    """0x1BAB74, called by the skip (0x59CAC0) for a take that is over then: it no longer plays, and the manager has the next one's name (0x1C715C)."""
    take = uc.reg_read(R[0])
    if not 0x59CAC0 < uc.reg_read(arm.UC_ARM_REG_LR) < 0x59CCC8:
        return uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))
    uc.mem_write(take + 0xF4, b"\0\1")
    uc.reg_write(R[0], word(MANAGER) + 4)
    uc.reg_write(R[1], take + 0x68)
    uc.reg_write(arm.UC_ARM_REG_PC, 0x1D0180)


def stand_in():
    calls = set()
    for start, size in PARTS_OF_A_TAKE.items():
        for i, one in enumerate(struct.unpack(f"<{size // 4}I", uc.mem_read(start, size // 4 * 4))):
            if one & 0x0F000000 == 0x0B000000 and one >> 28 != 0xF:
                offset = (one & 0xFFFFFF) - ((one & 0x800000) << 1)
                calls.add(start + 4 * i + 8 + 4 * offset)
    for at in [*sorted(calls - RUNS - set(CALLED)), 0x19E1E8, 0x1451E8]:            # these ask the console for its time, and find out whether the input is heard
        CALLED[at] = {0x163250: finds_take, 0x1802CC: lambda: its["camera"], 0x18267C: lambda: its["controller"]}.get(at, lambda: 0)
        uc.hook_add(UC_HOOK_CODE, at_call, begin=at, end=at)
    uc.hook_add(UC_HOOK_CODE, runs_to_its_end, begin=0x1BAB74, end=0x1BAB74)


def made_global(name, thing):
    call(0x20D9EC, word(STATE), thing)
    call(0x14234C, word(STATE), GLOBALS, text_in(SCRATCH, name.encode()))


def room(size):
    at = allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def an_entity(name):
    entity = room(0x1C8)
    put(entity, 0x6E0750)
    call(0x1B2D94, entity + 0x3C, text_in(SCRATCH + 0x900, name.encode()))
    return entity


def handle_of(entity):
    if not word(entity + 0x124):
        handle = room(0xC)
        put(handle, 0x6D3A50, 1, entity)
        put(entity + 0x124, handle)
    return word(entity + 0x124)


def show():
    part, linked = its["part"], 0
    if word(part + 0x94):
        linked = word(word(part + 0x94) + 8)
    texts = " ".join(f"'{text_at(word(part + at)) if word(part + at) else ''}'" for at in (0x34, 0x48, 0x5C))
    names = " ".join(f"'{text_at(word(word(part + at)))}'" for at in range(0x70, 0x8C, 4))
    out.append(f"thing {uc.mem_read(part + 0x18, 1)[0]} {word(part + 0x30):08x} {texts} {names} uses '{text_at(word(word(linked + 0x3C))) if linked else '-'}'\n")
    hears("linked" if linked else "not linked")


def smart(kind, *others):
    """The ship, with its part, in a level with others. Samus has a movement that can be stopped, and input."""
    samus, movement, table = word(items.there["part"] + 8), room(0x300), room(0x200)
    put(table, *[GOES] * 0x80)
    put(movement, table)
    put(samus + 0x14C, movement)
    level, ship = room(0x520), an_entity("ship")
    there = {"ship": ship, **{name: an_entity(name) for name in others}}
    table = room(4 * len(there))
    put(table, *(handle_of(each) for each in there.values()))
    put(level + 0x514, table, len(there))
    put(ship + 0x60, level)
    its.update(part=call(MAKES[kind], 6), there=there)
    put(its["part"] + 8, ship)
    made_global("ship", ship)
    made_global("samus", samus)
    made_global("part", its["part"])
    show()


def params(data):
    slot(its["part"], 0x24, items.stream(SCRATCH + 0xB80, data))
    show()


def begins():
    call(0x39FEB8, its["part"])
    show()


def tells_all():
    call(0x3A03CC, its["part"])
    show()


def going(name):
    uc.mem_write(its["there"][name] + 0x40, b"\1")


def has_input(on):
    samus = word(items.there["part"] + 8)
    part = 0
    if on:
        part = room(0xCC0)
        put(part + 8, samus)
        its["input"] = part
    put(samus + 0x13C, part)


def input_says():
    out.append(f"input {uc.mem_read(its['input'] + 0xC32, 1)[0]} {word(its['input'] + 0xC2C):08x}\n")


def life(amount):
    part = room(0x100)
    put(part + 0x38, amount)
    put(word(items.there["part"] + 8) + 0x12C, part)


def take(name, following, starts, ends, skips, last):
    one = room(0x210)
    for at, text in ((0x190, name), (0x68, following), (0x7C, ""), (0x90, ""), (0xA4, starts), (0xB8, ends), (0xCC, skips), (0xE0, last)):
        string_of(text, one + at)
    uc.mem_write(one + 0x109, b"\1")
    actor = room(0x1C8)                                  # its camera, which says how long it is
    put(actor + 0x15C, room(0x40))
    put(one + 0x100, room(4))
    put(word(one + 0x100), actor)
    takes[name] = one


def begins_cutscenes():
    manager = room(0xC80)
    for at in (4, 0x18, 0xC48):
        string_of("", manager + at)
    put(MANAGER, manager)
    put(PLAYED, word(text_id("PlayedCutscenes")))
    its["camera"], its["controller"], table = room(0x1C8), room(0x100), room(0x100)      # the camera's part and what steers it
    put(table, *[GOES] * 0x40)
    put(its["controller"], table)
    put(word(0x1BAB70), room(0x40))                       # the clock, which begins anew
    put(word(0x59CCBC), room(0x1C8))                      # who hears the sounds


def passes():
    """0x2EDC8C while the player skips, once the picture is dark: the last of the seconds that takes ends now."""
    manager = word(MANAGER)
    if word(manager):
        put(manager + 0xC3C, bits(0.01))
        call(0x2ECAD4, manager, floats=(bits(1 / 30),))
        hears("passed over")
    out.append(f"plays {int(word(manager) != 0)}\n")


def new():
    host.new()
    takes.clear()
    its.clear()


COMMANDS = {"new": new, "file": host.file, "run": host.run, "inventory": items.inventory, "board": host.board, "smart": smart, "values": params, "starts": begins, "tellall": tells_all, "going": going,
            "hasinput": has_input, "input": input_says, "life": life, "take": take, "cutscenes": begins_cutscenes, "passes": passes}


def on_our_line(command):
    what, *parts = command
    if what == "values":
        parts = [parts[0].hex()]
    elif what == "take":
        parts = [each.encode().hex() + "." for each in parts]
    elif what == "life":
        parts = [f"{parts[0]:08x}"]
    elif what in ("file", "run", "new"):
        return host.on_our_line(command)
    return "\t".join([what, *(str(int(each)) if isinstance(each, bool) else str(each) for each in parts)])


NAMES = ["take/one10.x", "take/one20.x", "take/one30.x", "take/one31.x"]
SAYS = """
function name(o) return o == nil and 'nothing' or o == ship and 'ship' or o == samus and 'samus' or 'another' end
one = {}
function one.Used(...) print('used', select('#', ...), name((...)), name((select(2, ...))), select('#', ...) > 2 and name((select(3, ...))) or '') end
function one.Fails() error('it fails') end
"""


def a_text(rng, *some):
    return rng.choice(some).encode() + b"\0"


def a_thing(rng):
    yield ("new",)
    yield "file", "s.lc", SAYS.encode()
    yield "inventory", rng.random() < 0.85
    yield "smart", rng.choice(("plain", "platform")), "door", "other"
    yield "run", "s.lua"
    for step in range(rng.randrange(6, 16)):
        kind = rng.random()
        if step == 0 or kind < 0.2:
            data = bytes([rng.random() < 0.6]) + a_text(rng, "", "one.Used", "one.Used", "one.Fails", "one.None", "none.Used") + a_text(rng, "", "b") + a_text(rng, "", "c")
            data += a_text(rng, "", "ship", "ship", "door", "nobody") + a_text(rng, "", "useinit", "a") + a_text(rng, "", "useabort", "b")
            yield "values", data + rng.choice((b"", b"\1", b"\1\xff\xff\xff\xff"))
        elif kind < 0.35:
            yield ("starts",)
        elif kind < 0.85:
            line = rng.choice(("part:OnStartUse()", "part:OnStartUse('x')", "part:SetUseState('go')", "part:SetUseState('go')", "part:SetUseState('')", "part:SetUseState('go', true, 2)", "part:RefreshUsableEntity()",
                               "part:OnUseAccepted()", "part:OnUseDeclined()", "part:OnUseContinued()"))
            yield "file", "t.lc", line.encode()
            yield "run", "t.lua"
            yield ("starts",)
            hears("called by a script")
        elif kind < 0.92:
            yield "going", rng.choice(("ship", "door"))
        else:
            yield "tellall?",


def a_cutscene(rng):
    count = rng.choice((1, 1, 2, 3, 4))
    say = "print({!r}, Game.IsCutscenePlaying(), " + ", ".join(f"Game.GetFromGameBlackboardSection('PlayedCutscenes', '{each}')" for each in NAMES) + ")"
    script = "guicallbacks = {} " + " ".join(f"function guicallbacks.{each}(...) print(...) {say.format(each)} end" for each in ("OnCutsceneStarted", "OnCutsceneFinished")) + " cut = {} "
    script += " ".join(f"function cut.{kind}{i}() {say.format(kind + str(i))} {rng.choice(('', '', '', 'error(1)'))} end" for kind in ("Start", "End", "Skip", "Last") for i in range(4))
    yield ("new",)
    yield "file", "s.lc", script.encode()
    yield "inventory", rng.random() < 0.9
    yield ("cutscenes",)
    yield "run", "s.lua"
    if rng.random() < 0.4:
        yield "life", rng.choice((0, bits(0.0), bits(-1.0), bits(99.0), bits(99.0)))
    for i in range(count):
        texts = [f"cut.{kind}{i}" if rng.random() < 0.7 else rng.choice(("", "", "cut.None")) for kind in ("Start", "End", "Skip", "Last")]
        yield "take", NAMES[i], NAMES[i + 1] if i + 1 < count else "", *texts
    for _ in range(rng.choice((1, 1, 2))):
        yield "file", "t.lc", f"Game.LaunchCutscene('{NAMES[0] if rng.random() < 0.9 else 'take/none.x'}') print(Game.IsCutscenePlaying())".encode()
        yield "run", "t.lua"
        for _ in range(rng.choice((1, 1, 2))):
            yield ("passes",)
            for which in ("now", "checkpoint"):
                yield "board", which, "PlayedCutscenes"


def an_input(rng):
    yield ("new",)
    yield "inventory", rng.random() < 0.85
    yield "smart", "plain"
    yield "hasinput", True
    for _ in range(4):
        there = rng.random() < 0.9
        yield "hasinput", there
        yield "file", "t.lc", f"Game.SetPlayerInputEnabled({rng.choice(('true', 'false'))}, {rng.choice(('true', 'false'))})".encode()
        yield "run", "t.lua"
        if there:
            yield ("input",)
            hears("input set")


def main():
    rng = random.Random("level_start")
    runs, commands, theirs, lines = 400, [], [], []
    for number in range(runs):
        for command in (a_thing, a_cutscene, a_cutscene, an_input)[number % 4](rng):
            if command[0] == "tellall?":                  # the original reads through null without the entity
                if not (word(its["part"] + 0x94) and word(word(its["part"] + 0x94) + 8)):
                    continue
                command = ("tellall",)
            out.clear()
            COMMANDS[command[0]](*command[1:])
            lines.append(on_our_line(command))
            commands.append((number, command))
            theirs.append("".join(out))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    ours = [line for line in program.stdout.decode("latin-1").splitlines() if not line.startswith("stack ")]
    at = 0
    for i, ((number, command), wanted) in enumerate(zip(commands, theirs)):
        for line in wanted.splitlines():
            if at >= len(ours) or ours[at] != line:
                raise SystemExit(f"run {number}, {command}, after {[c for _, c in commands[max(0, i - 4):i]]}:\n  the original: {line}\n  ours:         "
                                 f"{ours[at] if at < len(ours) else 'nothing'} (stopped with {program.returncode})")
            at += 1
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} lines more: {program.stderr.decode()[-300:]}")
    for what in ("linked", "not linked", "called by a script", "passed over", "input set"):
        if found.get(what, 0) < 40:
            raise SystemExit(f"hardly any case of {what}: {found}")
    print(f"{runs} runs, {len(commands)} commands, {', '.join(f'{n} {what}' for what, n in found.items())}")


for initializer in (0x5F1278, 0x652E74, 0x69FF78):       # the classes CComponent, CSmartObjectComponent and the platform's
    call(initializer)
for record in (0x799BBC, 0x791F08, 0x79211C):            # and their tables
    call(0x13CACC, record)
call(0x1B2D94, 0x708F3C, text_in(SCRATCH, b"USABLE"))
stand_in()
host.START = host.keep()
if __name__ == "__main__":
    main()
