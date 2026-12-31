#!/usr/bin/env python3
"""The sign for a Metroid nearby, ours (src/game/menus/metroid_radar.h) against the original's: which Metroid is near and how near (0x1F4978 with 0x204BF0, 0x20A3AC, 0x1F2398), what it shows and asks to be heard at each step (0x4A4138), as it
meets one and leaves it (0x4A3B90, 0x4A3A9C with 0x1E359C), a Metroid's death (0x4A3878), the begin (0x4A35D4), and which Metroid answers the Scan Pulse, and when (0x4A48E0). Groups with and without an arena, their points and creatures, the
places, the map's squares, the camera, what the blackboard has and the random numbers are drawn.

Stood in for: whose class something is (0x1EB828 and the seven that name a class), the parts and the entity of a name (0x1E9878, 0x1C5E0C), the player and the camera (0x1A5654, 0x1802CC, 0x1826E8), the menu and its map (0x1A4D30, 0x1AE62C), the
map's grid (0x1EDF40), which files are Metroids (0x59DB00), that a widget's color (0x1CA2E8) has changed (0x1E3734), the map as it hears of a Metroid (0x1F58B0, 0x1F6750: noted), sounds (noted), which of the blackboard's sections is the level's. What scripts set
(0x243CF8, 0x240D48, 0x23DA24) is written into the original's fields here.
Never asked, as the original reads through null: a point without a shape, while there is a map.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arenas  # noqa: E402
import sounds_noted  # noqa: E402
import spawns  # noqa: E402
from spawns import byte, guest, handle_of, room, signed, uc, word  # noqa: E402

BOSS_CAMERA, ANIMATED, MELEE, GRAPPLE, SYNCHRONIZED, BOSS_AI, POINT, GROUP = CLASSES = (0x1C68B8, 0x185948, 0x1C84B0, 0x1C8F40, 0x1C9004, 0x1C6B04, 0x188A38, 0x1F3370)
METROIDS = ("alpha", "gammaevolved", "zeta", "omega", "queen", "metroid")
NAMES = {0x708C40: "s100_area10", 0x708C38: "s070_area7", 0x755C94: "MetroidDiscovered", 0x755C98: "QueenDiscovered", 0x755C9C: "OmegaDiscovered", 0x708B40: "queen", 0x7088BC: "metroid", 0x7089BC: "omega",
         0x707998: "SG_Omega_001", 0x70799C: "SG_Queen", 0x755C8C: "generic/metroid_alarm.wav", 0x755C90: "generic/metroid_alarm_end.wav", 0x708170: "DEFAULT", 0x707F2C: "BOSS_DISCOVER", 0x708230: "",
         0x707C44: "entity_", 0x707C30: "_discovered"}
PICTURES = (0x134, 0x138, 0x13C, 0x140)
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]          # noqa: E731
found = collections.Counter()


def map_hears(entity):
    if word(now.minimap + 0x1D8) and now.has_map:
        now.on_map.add(guest.said(entity + 0x3C))
        now.marked = "" if now.marked == guest.said(entity + 0x3C) else now.marked      # the Metroid finder's
    return 0


for at, its in {0x1EB828: lambda: guest.arg(0) if guest.arg(1) in now.kinds.get(guest.arg(0), ()) else 0, 0x1E9878: lambda: now.parts.get(guest.arg(0), 0),
                0x1C5E0C: lambda: now.points.get(guest.said(guest.arg(1)), 0), 0x1A5654: lambda: now.player, 0x1802CC: lambda: now.eye, 0x1826E8: lambda: now.camera,
                0x1A4D30: lambda: 1, 0x1AE62C: lambda: now.has_map and now.minimap, 0x1AE614: lambda: now.has_map and now.minimap, 0x1EDF40: lambda: now.cells + 8 * guest.arg(1), 0x59DB00: lambda: guest.said(guest.arg(1)) in METROIDS,
                0x1E3734: lambda: 0, 0x1F58B0: lambda: map_hears(word(guest.arg(1) + 8)), 0x1F6750: lambda: now.on_map.add(guest.texts[guest.arg(1)].decode()) or 0,
                0x1D9F34: lambda: guest.put(guest.arg(0), word(guest.SCENARIO + 0xC)) or 0, **{each: lambda each=each: each for each in CLASSES}}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_del(guest.HOOKS.pop(0x1F4978))
sounds_noted.listen(0x103580)


class Original:
    kept = arenas.Original.kept

    def new(self, seed, level):
        global now
        now = arenas.now = self
        guest.begin()
        spawns.handles.clear()
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        guest.new_name(guest.SCENARIO + 0xC, level.encode())
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        uc.mem_write(guest.SECTION, bytes(0x60))
        for its_list in (4, 0x1C):
            guest.put(guest.SECTION + its_list + 0xC, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, guest.SECTION + 0x34)
        guest.put(guest.SCENARIO + 0x290, 0)
        guest.put(guest.SCENARIO + 0x54, guest.SCENARIO, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.put(0x7049FC, 1)
        guest.put(0x76F32C, menus := room(0x1000))
        guest.put(0x76F340, room(0x100))
        self.menus, self.kinds, self.parts, self.points, self.on_map, self.groups, self.marked = menus, {}, {}, {}, set(), [], ""
        self.samus = self.player = room(0x1C8)
        self.eye, self.camera, self.minimap, self.has_map, self.cells = room(0x100), 0, room(0x200), False, room(8 * 16)
        self.cameras = [0] + [room(0x200) for _ in range(5)]
        for its, *of in zip(self.cameras[1:5], (BOSS_CAMERA, ANIMATED, MELEE, SYNCHRONIZED)):
            self.kinds[its] = of
        self.kinds[self.cameras[3]] = [MELEE, SYNCHRONIZED]
        self.radar = room(0x18C)
        for each in PICTURES:
            guest.put(self.radar + each, picture := room(0x80))
            guest.put(picture + 0x70, *[0x3F800000] * 4)
        reach = 2400.0
        guest.put(self.radar + 0x170, bits(-1))
        guest.put(self.radar + 0x17C, bits(reach), bits(1 / reach))
        guest.call(SEED | 1, seed)
        guest.call(0x4A35D4, self.radar)

    def entity(self, name):
        its = room(0x1C8)
        guest.new_name(its + 0x3C, name.encode())
        guest.put(its + 0x60, guest.SCENARIO)
        guest.new_name(its + 0xE0, b"")
        return its

    def add_to(self, at, value):                                                     # a list, with room for eight
        first, count = guest.words(at, 2)
        if not first:
            guest.put(at, first := room(32))
        guest.put(first + 4 * count, value)
        guest.put(at + 4, count + 1)

    def flag(self, name, kind, value):
        guest.put(its := room(4), value)
        guest.put(section := room(4), guest.SECTION_ID)
        guest.call(kind, guest.GAME + 0x4A8, section, guest.new_name(room(4), name.encode()), its)

    def arena(self, name):
        return next(at for at in guest.rows(guest.SCENARIO + 0x58, 0x38) if guest.said(at) == name)

    def do(self, what, *given):
        screams = None
        if what == "new":
            self.new(*given)
        elif what == "map":
            self.has_map = True
            its, data = room(0x210), room(0xA4)
            self.shown = its
            guest.put(self.minimap + 0x1D8, its)
            guest.put(self.minimap + 0x188, 0xFFFFFFFF, 0xFFFFFFFF)
            guest.put(its + 0x134, data)
            guest.put(its + 0x20C, given[2])
            guest.put(data + 0x64, *given[:2])
            guest.put(data + 0x6C, 8, 2)
            guest.put(data + 0x14 + 8 * given[2], *given[3:5])
            for i in range(2):
                guest.put(self.cells + 8 * i, square := room(0x1C))
                guest.put(square, *given[5 + 4 * i:9 + 4 * i])
        elif what == "square":
            guest.put(self.minimap + 0x188, *given)
        elif what == "shown":
            guest.put(self.minimap + 0x1D8, given[0] and self.shown)
        elif what == "group":
            name, arena = given
            entity, part = self.entity(name), room(0x1D8)
            guest.put(part + 8, entity)
            guest.new_name(part + 0xC8, arena.encode() if arena != "-" else b"")
            guest.new_name(part + 0x1D4, f"entity_{name}_deaths".encode())
            self.parts[entity], self.kinds[part] = part, [GROUP]
            self.groups.append((name, part, []))
        elif what == "point":
            group = self.groups[given[0]][1]
            entity, part = self.entity(given[1]), room(0x9C)
            guest.put(part + 8, entity)
            guest.new_name(part + 0x30, given[2].encode())
            guest.put(part + 0x38, handle_of(word(group + 8)))
            guest.put(entity + 0x70, given[3]), guest.put(entity + 0x80, given[4])
            if given[5]:
                guest.put(part + 0x74, area := room(0x90))
                guest.put(area + 0x78, *given[6:10])
            self.parts[entity], self.kinds[part], self.points[given[1]] = part, [POINT], entity
            self.add_to(group + 0x30, part)
        elif what == "creature":
            _, group, creatures = self.groups[given[0]]
            entity, kind, ai = self.entity("creature"), room(0x40), room(0xB00)
            guest.new_name(kind + 0x38, given[1].encode())
            guest.put(entity + 0x5C, kind)
            if given[2] != "-":
                guest.new_name(entity + 0xE0, given[2].encode())
            if given[3]:
                guest.put(entity + 0x16C, ai)
                self.kinds[ai] = [BOSS_AI]
            creatures.append((entity, ai))
            self.add_to(group + 0x48, handle_of(entity))
        elif what == "add":
            last, at = guest.SCENARIO + 0x290, 0
            while word(last):
                last = word(last) + 4
            at = room(8)
            guest.put(at, part := self.groups[given[0]][1])
            guest.put(last, at)
            guest.call(0x2A3D44, guest.SCENARIO + 0x54, part)
        elif what == "select":
            guest.put(self.arena(given[0]) + 0x20, handle_of(self.groups[given[1]][1]))
        elif what == "over":
            uc.mem_write(self.arena(given[0]) + 0x24, bytes([given[1]]))
        elif what == "deaths":
            self.flag(f"entity_{given[0]}_deaths", 0x1DB444, given[1])
        elif what == "flag":
            self.flag(given[0], 0x1DB19C, given[1])
        elif what == "her":
            guest.put(self.samus + 0x70, given[0]), guest.put(self.samus + 0x80, given[1])
        elif what == "player":
            self.player = given[0] and self.samus
        elif what == "inside":
            uc.mem_write(self.groups[given[0]][1] + 0xC4, bytes([given[1]]))
        elif what == "fights":
            uc.mem_write(self.groups[given[0]][2][given[1]][1] + 0x974, bytes([given[2]]))
        elif what == "camera":
            self.camera = self.cameras[given[0]]
        elif what == "boss":
            guest.put(self.cameras[1] + 0x154, handle_of(self.groups[given[0]][2][given[1]][0]))
        elif what == "larvae":
            guest.put(guest.GAME + 0x148, given[0])
        elif what == "later":
            guest.put(0x7049FC, word(0x7049FC) + 1)
        elif what == "look":
            guest.call(0x1F4978, self.radar, given[0])
        elif what == "step":
            uc.mem_write(self.menus + 0xEE0, bytes([given[1]]))
            uc.reg_write(spawns.S0, given[0])
            guest.call(0x4A4138, self.radar, self.minimap)
        elif what == "dies":
            guest.call(0x4A3878, self.radar, self.groups[given[0]][2][given[1]][0])
        elif what in ("force", "go"):
            finds, near, heard, fight = given or (0xFFFFFFFF, bits(-1), 0, 0)
            guest.put(self.radar + 0x16C, finds, near)
            uc.mem_write(self.radar + 0x174, bytes([heard])), uc.mem_write(self.radar + 0x150, bytes([fight]))
        elif what == "mark":
            self.marked = given[0]
        elif what == "silent":
            uc.mem_write(self.radar + 0x160, bytes(given))
        elif what == "scream":
            guest.call(0x4A48E0, self.radar)
            screams = uc.reg_read(spawns.S0)
        elif what == "reset":
            guest.call(0x4A35D4, self.radar)
        its, group = self.radar, word(self.radar + 0x154)
        said = [] if screams is None else [f"screams in {screams:x}"]
        said.append(f"radar {byte(its + 0x144)} {signed(its + 0x148)} {signed(its + 0x14C)} {byte(its + 0x150)} {guest.said(word(word(group + 8) + 8) + 0x3C) if group else '-'} {word(its + 0x158):x} {word(its + 0x15C):x}"
                    f" forced {signed(its + 0x16C)} {word(its + 0x170):x} {byte(its + 0x174)} {byte(its + 0x160)} at {word(its + 0x188)}")
        said.append("colors" + "".join(f" {part:x}" for each in PICTURES for part in guest.words(word(its + each) + 0x70, 4)))
        said += sorted(each for each in self.kept() if "_deaths" not in each)
        said += [f"map {name}" for name, *_ in self.groups if name in self.on_map]
        self.on_map.clear()
        said += [f"marked {self.marked}"] if self.marked else []
        return said + sounds_noted.said()


SEED = arenas.SEED


def requests(rng):
    a = rng.choice
    level = a(("s010_area1", "s070_area7", "s100_area10"))
    yield "new", rng.randrange(1 << 31), level
    place = lambda: bits(a((rng.uniform(-6000, 6000), rng.uniform(-1500, 1500), 0, 1200)))        # noqa: E731
    names = {"s070_area7": ["SG_Omega_001"], "s100_area10": ["SG_Queen"]}.get(level, []) + ["SG_one", "SG_two", "SG_three"]
    groups, arena_groups = [], collections.defaultdict(list)
    for i, name in enumerate(names[:rng.randrange(1, 5)]):
        arena = a(("-", "-", "Cave"))
        yield "group", name, arena
        points = []
        for j in range(a((1, 1, 2, 3))):
            points.append(f"SP_{name[3:]}_{j}")
            low = [real(place()), real(place())]
            yield ("point", i, points[-1], a(METROIDS), place(), place(), 1, *map(bits, low), bits(low[0] + a((0, 800, 2400))), bits(low[1] + a((0, 700, 1500))))
        creatures = a((0, 1, 1, 2))
        for _ in range(creatures):
            yield "creature", i, a((*METROIDS, *METROIDS, "drivel")), a((*points, *points, "-")), a((0, 1, 1, 1))
        groups.append((name, arena, creatures))
        if arena != "-":
            arena_groups[arena].append(i)
    order = list(range(len(groups)))
    rng.shuffle(order)
    for i in order:
        yield "add", i
    for arena, its in arena_groups.items():
        if rng.random() < 0.9:
            yield "select", arena, a(its)
    if rng.random() < 0.85:
        yield ("map", bits(a((800.0, 1000.0))), bits(a((700.0, 850.0))), a((0, 1, 2)), bits(a((0.0, 3.0, -2.5))), bits(a((0.0, 4.0, 1.5))), *(place() for _ in range(8)))
        yield "square", a((0, 1)), 0
        has_map = True
    else:
        has_map = False
    made = [(i, j) for i, (*_, count) in enumerate(groups) for j in range(count)]
    yield "her", place(), place()
    yield "mark", a(groups)[0]
    for _ in range(45):
        i = rng.randrange(len(groups))
        what = a(("look",) * 8 + ("step",) * 14 + ("her",) * 3 + ("inside", "inside", "fights", "fights", "camera", "camera", "boss", "deaths", "flag", "flag", "dies", "dies", "later", "later", "scream", "scream", "square", "force", "go", "silent",
                                                             "player", "larvae", "over", "select", "reset", "shown"))
        if what == "look":
            yield what, a((0, 1, 1))
        elif what == "step":
            seconds, is_open = bits(a((1 / 30, 1 / 60, 0.1, 0.25))), a((0, 0, 0, 0, 1))
            for _ in range(a((1, 1, 6, 12))):
                yield what, seconds, is_open
        elif what == "her":
            yield what, place(), place()
        elif what == "inside":
            yield what, i, a((0, 1, 1))
        elif what in ("fights", "boss", "dies") and made:
            yield (what, *a(made), *((a((0, 1, 1)),) if what == "fights" else ()))
        elif what == "camera":
            yield what, rng.randrange(6)
        elif what == "deaths":
            yield what, groups[i][0], a((0, 0, 0, 1, 2))
        elif what == "flag":
            yield what, a(("MetroidDiscovered", "QueenDiscovered", "OmegaDiscovered", f"entity_{groups[i][0]}_discovered")), a((0, 1, 1))
            yield "mark", groups[i][0]
        elif what in ("later", "scream", "go", "reset"):
            yield (what,)
        elif what == "square" and has_map:
            yield what, a((0, 0, 1, 1, 5, 0xFFFFFFFF)), a((0, 0, 0, 9))
        elif what == "shown" and has_map:
            yield what, a((0, 1, 1))
        elif what == "force":
            yield what, a((0, 1, 2, 2)), bits(a((-1.0, 0.0, 0.4, 1.0))), a((0, 1)), a((0, 0, 1, 1))
        elif what == "silent":
            yield what, a((0, 0, 1))
        elif what == "player":
            yield what, a((0, 1, 1, 1))
        elif what == "larvae":
            yield what, a((0, 0, 0, 1))
        elif what in ("over", "select") and arena_groups:
            arena = a(list(arena_groups))
            yield what, arena, a((0, 0, 1)) if what == "over" else a(arena_groups[arena])


def main():
    rng = random.Random("metroid radar")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count, before, was_marked = Original(), 0, None, False
    for _ in range(700):
        asked = []
        for line in requests(rng):
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            state = next(each for each in wanted if each.startswith("radar")).split()
            if line[0] == "look":
                found["finds " + state[3]] += 1
                found["keeps one"] += state[5] != "-"
                found["partly near"] += 0 < real(int(state[6], 16)) < 1
            if line[0] == "step":
                found["shows " + state[2]] += 1
            found["screams"] += wanted[0].startswith("screams") and wanted[0] != "screams in bf800000"
            found["beeps"] += any("alarm.wav" in each for each in wanted)
            found["beeps at the end"] += any("alarm_end" in each for each in wanted)
            found["map hears"] += any(each.startswith("map ") for each in wanted)
            found["fight at hand"] += line[0] == "look" and before == "1" and state[4] == "0"
            before = state[4]
            is_marked = any(each.startswith("marked ") for each in wanted)
            found["mark goes"] += was_marked and not is_marked and line[0] != "new"
            was_marked = is_marked
            if wanted != got:
                raise SystemExit(f"request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for case, least in {"finds 0": 300, "finds 1": 300, "finds 2": 200, "keeps one": 100, "partly near": 300, "shows 0": 1000, "shows 1": 1000, "shows 2": 500, "screams": 50, "beeps": 200, "beeps at the end": 50, "map hears": 50,
                        "fight at hand": 5, "mark goes": 30}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['keeps one']} times one that she has met")


if __name__ == "__main__":
    main()
