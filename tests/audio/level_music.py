#!/usr/bin/env python3
"""The music that a level has by itself (src/game/world/level_music.h) and the sounds of its surroundings (surrounding_sounds.h) against the original's: from drawn .bmsem files it is chosen by sub-area and setup, held, begun
again and ended on the dark way to another area, between a boss's fights and as levels load, and the kinds of bosses are told;
from drawn .bmses files a sound is chosen, held, begun again, ended and turned off and on. In between actions of
scenes come that begin and end music and long files, or hold and begin again what is the level's (67, 68, 82, 233, 237, 244, 245). After each call everything
that is kept of it is compared, and all that music.py compares.

The original runs whole: 0x164B60, 0x1646B0, 0x365BCC, 0x145B90 (as a level's loading ends), 0x365CF4, 0x26DAE0, the part of 0x15E008 that is the music's, 0x1657E0, 0x16477C, 0x1BCEF0, 0x1BCF10, 0x365CA4,
0x357854 for those actions (what they are given is told to it: `callbacks` has how that is read), and what music.py runs. Stood in for as in music.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from audio import music  # noqa: E402
from audio.sound_player import MEMORY_OBJECT, STREAM_TABLE, allocate, call, callable_at, get, name_at, put, read, stand_in, text, uc  # noqa: E402

CALLS = 7000
LEVEL_MUSIC, PART, WAY, ENTERED = allocate(0x1F8), allocate(0x80), allocate(0x140), allocate(8)
AREAS, SETUPS = ["a_one", "a_two", "a_three", "default"], ["q_one", "q_two", "Default"]
SOUNDS = ["w_one", "w_two", "w_three", "w_four", "w_silent"]
KINDS = ["alphanewborn", "gammaevolved", "bigzeta", "omega_1", "queen"]

stand_in(0x191854, lambda stream, to, size, count: read(stream, to, size * count))
put("I", STREAM_TABLE + 0x28, callable_at(read))


VALUES, ENTRIES, TEXTS, EVENT, CALLBACKS, CUTSCENES = (allocate(size) for size in (0x60, 0x100, 0x200, 0x10, 0x30, 0xC64))
SUB_AREAS = allocate(0x1C8)                                  # without the switch that has all their scenery at once
stand_in(0x15C8F8, lambda *_: 0)                              # the picture comes back
given_now = {}


def told(letter, size):
    """0x1D988C, 0x1BE080 and 0x6C0B78: a number or a yes by its name, where it is given."""
    def get_it(_values, name, to, _):
        its = given_now.get((get("I", get("I", name) + 0x10), letter))
        if its is None:
            return 0
        uc.mem_write(to, its[:size])
        return 1
    return get_it


stand_in(0x1D988C, told("f", 4))
for each in (0x1BE080, 0x6C0B78):
    stand_in(each, told("b", 1))


def happens(kind, given):
    """0x357854 with what the action's file would say."""
    where, texts = 4, b""
    count = struct.unpack_from("<I", given)[0]
    given_now.clear()
    for i in range(count):
        name, letter = struct.unpack_from("<IB", given, where)
        letter, where = chr(letter), where + 5
        size = {"b": 1, "f": 4}.get(letter) or given.index(b"\0", where) + 1 - where
        given_now[name, letter] = given[where:where + size]
        put("3I", ENTRIES + 0xC * i, name, len(texts), ord(letter))
        texts, where = texts + given[where:where + size], where + size
    uc.mem_write(TEXTS, texts + b"\0")
    put("2I", VALUES, ENTRIES, count), put("I", VALUES + 0x44, TEXTS)
    put("h", EVENT + 4, kind), put("I", EVENT + 8, VALUES)
    call(0x357854, CALLBACKS, EVENT, 0)


def forget():
    """0x14B4CC, and the level's part anew."""
    put("I", LEVEL_MUSIC, PART), put("I", LEVEL_MUSIC + 0x1D8, 0)
    put("B", LEVEL_MUSIC + 0x1E5, 0), put("I", LEVEL_MUSIC + 0x1F0, 0)
    put("4I", PART + 0x30, 0, 0, 0, 10), put("B", PART + 0x40, 1), put("I", PART + 0x44, MEMORY_OBJECT)


def forget_sounds():
    """The rest of 0x14B4CC."""
    call(0x1CFFCC, music.GAME, 5, 0, floats=(music.bits(1), 0))
    put("I", LEVEL_MUSIC + 0x1D4, 0), put("B", LEVEL_MUSIC + 0x1E6, 0), put("I", LEVEL_MUSIC + 0x1EC, 0)
    put("4I", PART + 0x18, 0, 0, 0, 10), put("B", PART + 0x28, 1), put("I", PART + 0x2C, MEMORY_OBJECT)


def how_heard(at):
    return "".join(f" {each:x}" for each in get("4I", at)) + f" {get('i', at + 0x10)}"


def surroundings():
    word, first, out = lambda at: text(get("I", get("I", at))) or "-", get("I", PART + 0x18), []  # noqa: E731
    for at in range(first, first + 0x38 * get("I", PART + 0x1C), 0x38):
        after = "".join(f" after {word(get('I', at + 0x20) + 4 * i)}{how_heard(get('I', at + 0x1C) + 0x14 * i)}" for i in range(get("I", at + 0x24)))
        out.append(f"surroundings {word(at)} {word(at + 4)}{how_heard(at + 8)}{after}")
    return out


def original(words):
    what, rest = words[0], words[1:]
    if what == "level":
        forget()
        music.base.reading[:] = [bytes.fromhex(rest[0]), 8]
        call(0x164B60, 0, 0, PART)
    elif what == "area":
        call(0x1646B0, LEVEL_MUSIC, name_at(rest[0]), name_at(rest[1]), int(rest[2]))
    elif what == "hold":
        call(0x365BCC, LEVEL_MUSIC, 0, get("B", LEVEL_MUSIC + 0x1E6), int(rest[0]))
    elif what == "scenery":
        call(0x145B90, SUB_AREAS)
    elif what == "again":
        call(0x365CF4, LEVEL_MUSIC)
    elif what == "dark":
        put("2I", ENTERED, name_at(rest[0]), music.entry_of(rest[1])), put("I", WAY + 0x138, ENTERED)
        call(0x15E008, WAY, until=0x15E184)
    elif what == "surroundings":
        forget_sounds()
        music.base.reading[:] = [bytes.fromhex(rest[0]), 8]
        call(0x1657E0, 0, 0, PART)
    elif what == "sound":
        call(0x16477C, LEVEL_MUSIC, name_at(rest[0]), int(rest[1]))
    elif what == "hold_sound":
        call(0x365BCC, LEVEL_MUSIC, 0, int(rest[0]), get("B", LEVEL_MUSIC + 0x1E5))
    elif what == "sound_again":
        call(0x1BCEF0, LEVEL_MUSIC)
    elif what == "end_sound":
        call(0x1BCF10, LEVEL_MUSIC, int(rest[0]))
    elif what == "sounds_on":
        call(0x365CA4, LEVEL_MUSIC, int(rest[0]))
    elif what == "happens":
        happens(int(rest[0]), bytes.fromhex(rest[1]))
    elif what == "kind":
        call(0x26DAE0, music.GAME_OBJECT, name_at(rest[0]))
    else:
        return music.original(words)
    return 0


def level():
    entry = lambda at: f" {text(get('I', get('I', at)))} {text(get('I', get('I', at + 4)))} {text(get('I', at + 8)) or '-'}" if at else " none"  # noqa: E731
    kind = text(get("I", get("I", music.GAME_OBJECT + 0x17F8))) or "-"
    return f"level{entry(get('I', LEVEL_MUSIC + 0x1D8))} held {get('B', LEVEL_MUSIC + 0x1E5)}{entry(get('I', LEVEL_MUSIC + 0x1F0))} fights {kind}"


def sound():
    named = lambda at: text(get("I", get("I", at))) if at else "none"  # noqa: E731
    return f"sound {named(get('I', LEVEL_MUSIC + 0x1D4))} on {get('B', LEVEL_MUSIC + 0x1E2)} held {get('B', LEVEL_MUSIC + 0x1E6)} {named(get('I', LEVEL_MUSIC + 0x1EC))}"


seen_kinds = {}


class Draw(music.Draw):
    SHARE_OF_WHAT_GOES_ON = 0.4

    def level(self):
        rng = self.rng
        kinds = rng.choice((["default"], ["default"], ["other", "default"], ["other"]))
        out = b"MSEM" + struct.pack("<II", 1, len(kinds))
        for kind in kinds:
            setups = rng.sample(SETUPS, rng.randrange(1, 4))
            out += kind.encode() + b"\0" + struct.pack("<I", len(setups))
            for setup in setups:
                areas = rng.sample(AREAS, rng.randrange(1, 5))
                out += setup.encode() + b"\0" + struct.pack("<I", len(areas))
                for area in areas:
                    others = rng.sample(AREAS, rng.randrange(3))
                    out += area.encode() + b"\0" + (rng.choice(music.PIECES) if rng.random() < 0.8 else "").encode() + b"\0" + struct.pack("<3f", -1, -1, 0)
                    out += struct.pack("<I", len(others)) + b"".join(each.encode() + b"\0" + struct.pack("<3f", 0, 1, 2) for each in others)
        return out

    def surroundings(self):
        rng = self.rng
        number = lambda given: rng.choice((-1, given))  # noqa: E731
        names = rng.sample(SOUNDS, rng.randrange(2, 6))
        out = b"MSES" + struct.pack("<II", 1, len(names))
        for name in names:
            others = rng.sample(SOUNDS, rng.randrange(4))
            out += name.encode() + b"\0" + ("" if name == "w_silent" else rng.choice(music.FILES[2:])).encode() + b"\0"
            out += struct.pack("<4fiI", rng.choice((0, 0.1, 0.4)), rng.choice((0, 0.1, 0.4)), rng.choice((0, 0, 0.2)), rng.choice((0.3, 0.7, 1)), rng.randrange(-1, 5), len(others))
            for other in others:
                out += other.encode() + b"\0" + struct.pack("<4fi", number(0.3), number(0.2), number(0.1), number(0.5), rng.randrange(-3, 5))
        return out

    def of_surroundings(self):
        rng, kind = self.rng, self.rng.random()
        if kind < 0.12:
            return "scenery"
        if kind < 0.65:
            return f"sound {rng.choice(SOUNDS + ['w_none'])} {int(rng.random() < 0.2)}"
        if kind < 0.75:
            return f"hold_sound {int(rng.random() < 0.5)}"
        if kind < 0.82:
            return "sound_again"
        if kind < 0.89:
            return f"end_sound {rng.randrange(2)}"
        if kind < 0.96:
            return f"sounds_on {int(rng.random() < 0.6)}"
        return "surroundings " + self.surroundings().hex()

    def of_scenes(self):
        rng = self.rng
        kind = rng.choice((67, 67, 67, 68, 82, 233, 237, 244, 245, 245))
        time, a_file = ("Time", "f", rng.choice((0.0, 0.1, 0.4))), rng.choice(music.FILES[2:])
        rows = {67: [("Path (stream/xxx.wav)", "s", rng.choice((a_file, a_file, rng.choice(music.PIECES), "m_none", "")))], 245: [("Path (stream/xxx.wav)", "s", a_file)],
                82: [time], 244: [time], 233: [(each, "b", rng.random() < 0.4) for each in rng.sample(("Music", "Sound"), rng.randrange(3))]}.get(kind, [])
        if kind in (67, 245):
            rows += rng.sample([("Volume", "f", rng.choice((0.4, 1.0))), ("Loop", "b", rng.random() < 0.5), ("Fade In Time", "f", rng.choice((0.0, 0.1, 0.3)))], rng.randrange(4))
        seen_kinds[kind] = seen_kinds.get(kind, 0) + 1
        out = struct.pack("<I", len(rows))
        for name, letter, value in rows:
            out += struct.pack("<I", music.base.crc(name)) + letter.encode() + (value.encode() + b"\0" if letter == "s" else struct.pack("<" + letter, value))
        return f"happens {kind} {out.hex()}"

    def goes_on(self):
        rng = self.rng
        if rng.random() < 0.25:
            return self.of_scenes()
        if rng.random() < 0.4:
            return self.of_surroundings()
        kind = rng.random()
        area, setup = rng.choice(AREAS + ["a_none"]), rng.choice(SETUPS + ["q_none"])
        if kind < 0.45:
            return f"area {area} {setup} {int(rng.random() < 0.2)}"
        if kind < 0.55:
            return f"hold {int(rng.random() < 0.5)}"
        if kind < 0.65:
            return "again"
        if kind < 0.75:
            return f"dark {area} {setup}"
        if kind < 0.8:
            return f"kind {rng.choice(KINDS)}"
        if kind < 0.81:
            return "scenery"
        if kind < 0.85:
            return "level " + self.level().hex()
        return super().goes_on()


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

    draw = Draw(294)
    limits = b"CLSN" + struct.pack("<III", 0xB0001, 0, 0)
    music.begin_all(limits)
    put("I", 0x76F28C, LEVEL_MUSIC)
    for at, name in ((0x708168, "Default"), (0x7083AC, "gamma"), (0x708FC4, "zeta"), (0x7089BC, "omega"), (0x708230, "")):
        put("I", at, get("I", name_at(name)))
    for at, name in ((0x708298, "Fade In Time"), (0x708808, "Loop"), (0x708A78, "Path (stream/xxx.wav)"), (0x708A8C, "Pitch"), (0x7085D8, "IgnorePlayInViewerMode"), (0x708E94, "Time"),
                     (0x708F70, "Volume"), (0x708920, "Music"), (0x708268, "Environment"), (0x708D50, "Sound")):
        put("I", at, get("I", name_at(name)))
    put("I", 0x76F320, CUTSCENES), put("I", 0x76FFB8, 1), put("I", 0x76FFC0, 1), put("I", 0x76FFBC, 0x3FF)
    forget(), forget_sounds()
    put("2B", LEVEL_MUSIC + 0x1E2, 1, 0)
    tell("limits " + limits.hex())
    lines = [f"file sounds/{name[:-4]}.bcwav {music.drawn(draw.rng, 2, 2, 40012, 400_000).hex()}" for name in music.FILES]
    lines += ["pieces " + draw.pieces().hex(), "level " + draw.level().hex(), "surroundings " + draw.surroundings().hex()]
    seen = {"chosen": 0, "silent": 0, "waited": 0, "ended in the dark": 0, "sounds changed": 0, "sounds together": 0, "after another": 0, "sounds waited": 0, "music's holds dropped": 0, "sounds' holds dropped": 0}
    before = None
    for count in range(CALLS):
        line = lines[count] if count < len(lines) else draw.call()
        said = tell(line)
        if line.startswith("mix"):
            music.played(said.pop(0))
        music.over.clear()
        answer = original(line.split())
        now, *rest = level(), sound(), *music.show()
        theirs = (music.fights() if line.startswith("pieces") else surroundings() if line.startswith("surroundings") else []) + [f"over {name}" for name in music.over] + [f"answer {answer:x}", now] + rest
        if theirs != said:
            wrong = next(((a, b) for a, b in zip(theirs, said) if a != b), (theirs[-1], said[-1]))
            sys.exit(f"call {count}, {line[:200]}: the original\n  {wrong[0]}\nours\n  {wrong[1]}")
        places = [each for each in said if each.startswith("place")]
        if before and line.startswith(("area", "again", "hold")):
            chosen = now.split(" held")[0]
            seen["chosen"] += chosen != before[0].split(" held")[0]
            seen["silent"] += chosen.endswith(" -")
            seen["waited"] += now != before[0] and " held 1" in now
        seen["ended in the dark"] += line.startswith("dark") and places != before[1]
        its = rest[0].split()
        if before and line == "scenery":
            seen["music's holds dropped"] += " held 1" in before[0]
            seen["sounds' holds dropped"] += before[2][5] == "1"
        if line.startswith("surroundings"):
            entries = {each.split()[1]: each.split() for each in said if each.startswith("surroundings")}
        if before and line.startswith("sound ") and its[1] != before[2][1]:
            seen["sounds changed"] += 1
            seen["after another"] += its[1] in entries and before[2][1] in entries[its[1]][8:]
        seen["sounds waited"] += its[5] == "1" and its[6] != "none"
        seen["sounds together"] += sum(each.startswith("stream 1") and each.split()[3] == "5" for each in said) == 2
        before = now, places, its
    ours.stdin.close()
    if ours.wait():
        sys.exit("our program didn't end well")
    print(f"{CALLS} calls: " + ", ".join(f"{what} {n}" for what, n in seen.items()))
    print("of scenes: " + ", ".join(f"{kind} {n}" for kind, n in sorted(seen_kinds.items())))
    if min(seen_kinds.values()) < 20 or min(seen.values()) < 5 or seen["chosen"] < 50:
        sys.exit("too little happened")


if __name__ == "__main__":
    main()
