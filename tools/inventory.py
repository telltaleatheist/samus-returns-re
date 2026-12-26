#!/usr/bin/env python3
"""List every function in the game's code: where it is, how big, what part of the game it is and why we say so.

    MSR_CODE_BIN=path/to/code.bin python3 tools/inventory.py    write the tables and docs/inventory.md
    python3 tools/inventory.py --function 0x40352C [...]        one function (any address inside it)
    python3 tools/inventory.py --file 35                        a source file's functions in order (by number or class)
    python3 tools/inventory.py --files [engine]                 the source files in link order, with sizes

Writing needs code.bin, unicorn 2 and capstone 5, and takes a minute or two. It writes docs/port-inventory.tsv and
docs/inventory.md, which hold only addresses, sizes and our own labels, and analysis-output/inventory/ (git-ignored),
which adds the game's class names. The lookups only read the tables. docs/inventory.md explains the columns and rules.

The columns ported_where and reaching_tests are kept from the existing table: fill them in there.
"""
import argparse
import bisect
import collections
import csv
import os
import random
import re
import sys
import textwrap

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, 'docs', 'port-inventory.tsv')
SUMMARY = os.path.join(ROOT, 'docs', 'inventory.md')
LIBRARY = os.path.join(ROOT, 'tools', 'library_matches.tsv')
LOCAL = os.path.join(ROOT, 'analysis-output', 'inventory')

COLUMNS = ['address', 'size', 'inline_data', 'kind', 'file', 'subsystem', 'confidence', 'evidence', 'ported_where',
           'reaching_tests', 'falls_into']
LOCAL_COLUMNS = ['address', 'class', 'role']
FILE_COLUMNS = ['file', 'initializer', 'subsystem', 'confidence', 'evidence', 'functions', 'size', 'classes']

SUBSYSTEMS = ['engine', 'lua', 'graphics-engine', 'collision', 'samus', 'enemies', 'bosses', 'world', 'gui',
              'game-sound', 'sdk', 'crt']
LIBRARIES = ('sdk', 'crt', 'lua')
HIGH, LIKELY, WEAK, NONE = 'high', 'likely', 'weak', 'none'

DATA, DATA_END, BSS_END = 0x700000, 0x770178, 0x7CDF88
CONSTANTS = 0x6C5000

# What a class is, from its name; the first match wins.
CLASS_RULES = [(subsystem, re.compile(pattern)) for subsystem, pattern in (
    ('enemies', r'BabyHatchling'),
    ('bosses', r'Arachnus|Diggernaut|ManicMiner|Ridley|Queen|Omega|Zeta|Gamma|Alpha|LarvaMetroid|^C(CharClass)?Boss|'
               r'CMetroidAI|CharClassMetroidAI|CCanMetroidAttack|CMetroidCameraCtrl'),
    ('enemies', r'Hornoad|Gullugg|Autoad|Fleech|Wallfire|Gravitt|Ramulken|Blob|Chute|Moheek|Gunzoo|Halzyn|Tsumuri|'
                r'Glow|Gawron|RockIcicle|Drivel|Autrack|Moto|BlockingPlant|Swarm|FruitFly|AcidDrool|Spittle|'
                r'ContinuousDrool|Trail'),
    ('game-sound', r'Sound|Audio|Reverb|MusicVolume|AreaMusic'),
    ('world', r'Droppable|Tutorial'),
    ('samus', r'Gun\b|GunComponent|Beam|Ability|Bomb|MissileMovement|CTunableMissile|SuperMissile|PlayerMovement|Samus|'
              r'MorphBall|Grapple|PhaseDisp|Aim|PlayerLife|PlayerInter|ReserveTank|SpecialEnergy|Inventory|ADNScanner|'
              r'EnergyWave|InputComponent|CPlayerInfo|CharacterMovement|WeaponMovement|HomingMovement'),
    ('graphics-engine', r'Camera'),
    ('gui', r'^C(DisplayObject|Scene3D|Text$|Label|Model3D|Sprite|IngameMenu|LowerScreen|MetroidRadar|Minimap|Button|'
            r'HUD|List|.*ItemRenderer|.*DataSet|LegendMenu|MenuEntry)|^IDataSet|TunableMetroidRadar|TunableMinimap|'
            r'TunableCredits'),
    ('graphics-engine', r'AnimTree|^C(AnimatedNode|Pose|Switch|Blend|BoneFilter|NodeFilter|AnimationPlayer|SimpleSkel|'
                        r'Skeletal|BoneControl|LookAt)|ModelUpdater|AnimationComponent|Billboard|CFXComponent|'
                        r'CharClassFX|MenuAnimationChange|FireComponent|InterpolationComponent'),
    ('collision', r'NavMesh|Navigation|Collision|Collider|FakePhysics|Steering'),
    ('world', r'Door|Scenario|Elevator|Spawn|StartPoint|Trigger|SmartObject|Usable|Pickable|Drop|Recharge|'
              r'BreakableTile|SubArea|Cutscene|Persistence|Hazarous|PowerUp|ADNMovement|ItemLife|ShockWave|TeamManager|'
              r'ArenaManager|Husks'),
    ('engine', r'^(CTunable|CTypedObject|CEntity|CComponent|CCharClass|CCharClassComponent|CGameMessageDispatcher|'
               r'CTimerComponent|CScriptComponent|CCallbacksComponent|CShapeEditorTunables|CMovementComponent|'
               r'CCharClassMovementComponent|CTargetComponent|CFactionComponent|CDummyMovement|'
               r'CCharClassDummyMovement)$'),
    ('enemies', r''),  # the shared AI: attacks, behavior tree nodes, damage and life
)]

# Source files no class names, labeled by reading: (first, last, subsystem, what was seen).
FILES_BY_HAND = [
    (0, 0, 'engine', 'start-up'), (6, 6, 'engine', 'the game object'), (8, 8, 'engine', 'start-up and shutdown'),
    (18, 18, 'engine', 'the main loop'), (33, 34, 'engine', 'type names; the class registry'),
    (44, 44, 'engine', 'called by the shutdown path'),
    (46, 46, 'engine', 'a list of names every part of the game uses'),
    (59, 59, 'engine', 'save slots and profile files'),
    (857, 857, 'engine', 'loads character classes'), (865, 865, 'engine', 'used by the character class loader'),
    (20, 20, 'graphics-engine', 'switches render settings'),
    (50, 50, 'graphics-engine', 'sets up render state for file 83'),
    (82, 102, 'graphics-engine', 'render manager, loading screen drawing, fog and lights'),
    (937, 937, 'graphics-engine', 'effect models'),
    (967, 1043, 'graphics-engine', 'the block of rendering files around the GPU state setters'),
    (1045, 1060, 'graphics-engine', 'the same block'), (1149, 1182, 'graphics-engine', 'post-processing and shaders'),
    (24, 24, 'world', 'the elevator scene and its lights'), (39, 39, 'world', 'cutscene playback'),
    (829, 830, 'world', 'breakable tiles'), (1044, 1044, 'world', 'loads level geometry'),
    (1093, 1093, 'world', 'breaks tiles'), (27, 27, 'samus', 'beam and missile effects'),
    (847, 847, 'samus', 'called from the guns'), (1077, 1082, 'samus', 'player movement states'),
    (106, 106, 'collision', 'between and called by the navmesh files'),
    (1095, 1095, 'collision', 'geometry used by movement and attacks'),
    (1061, 1061, 'enemies', 'sits among enemy attacks'), (1062, 1062, 'bosses', 'called by five boss functions'),
    (1064, 1064, 'bosses', 'called by six boss functions'),
    (933, 933, 'gui', 'the localized text files'), (949, 949, 'gui', 'between the display object files'),
    (1086, 1087, 'gui', 'the HUD and map'),
    (958, 966, 'sdk', 'service names'), (1134, 1148, 'sdk', 'the DSP and service names'),
    (1183, 1203, 'sdk', 'the sound library and services'),
]

# Single functions, labeled by reading: address -> (subsystem, what was seen).
FUNCTIONS_BY_HAND = {
    0x120C4C: ('graphics-engine', "steps what a place's surroundings do to the picture"),
    0x1D092C: ('graphics-engine', "applies a preset of a level's surroundings"),
    0x120964: ('graphics-engine', 'steps the light that follows the player'),
    0x1355BC: ('graphics-engine', 'colors the light that follows the player'),
    0x1357C4: ('graphics-engine', 'sets the range of the light that follows the player'),
    0x523B74: ('engine', 'one list of 1,427 names turned into string ids'),
    0x109E74: ('engine', 'registers every class'),
    0x10C688: ('engine', "the frame's game update"),
    0x10D6B8: ('engine', "loads the engine's own scripts"),
    0x126DE4: ('engine', 'the input devices, once per frame'),
    0x1381B0: ('engine', 'reads the input devices'),
    0x133C60: ('engine', 'loads the tunables file'),
    0x13CACC: ('engine', "builds a class's field table"),
    0x19E928: ('engine', 'allocates memory'), 0x18F964: ('engine', 'the default allocator'),
    0x1912A8: ('engine', 'makes a string'), 0x1B2D94: ('engine', 'makes a string id'),
    0x1B3180: ('engine', 'releases a string id'), 0x1B28E8: ('engine', 'frees a string'),
    0x1D0DD4: ('engine', 'copies a string'), 0x1B3278: ('engine', 'joins strings'),
    0x2E13EC: ('engine', 'reads config.ini'),
    0x1A7B38: ('engine', 'finds the file of a character class'),
    0x509054: ('world', 'called only by the hazard pool component'),
    0x1761BC: ('world', 'loads cutscenes'), 0x19C5C8: ('world', 'loads cutscene packs'),
    0x134AE8: ('world', 'starts and ends cutscenes'), 0x149C54: ('world', 'called by the cutscene start'),
    0x195EA4: ('world', "reads a level's scenery and lights"), 0x18A560: ('world', 'reads one actor of a level'),
    0x1573BC: ('collision', "reads a level's collision"), 0x157C80: ('collision', "reads a level's camera regions"),
    0x145920: ('world', 'goes into a sub-area'), 0x147FAC: ('world', 'turns one part of a sub-area on or off'),
    0x15FEA4: ('world', "loads and drops the sub-areas' packs"), 0x1A8290: ('engine', 'makes an entity from its actor file'),
    0x1C471C: ('engine', 'reads an actor file'),
    0x130790: ('world', "loads a scenario's files"), 0x116450: ('world', 'loads a scenario'),
    0x12F9F0: ('world', 'starts a scenario'), 0x1465BC: ('world', 'loads the sub-areas'),
    0x12BD58: ('world', 'the list of areas'), 0x168444: ('world', "reads a level's sounds in places"),
    0x189EEC: ('world', 'makes one sound in a place'), 0x3AC77C: ('world', 'picking up an ability'),
    0x1668C8: ('world', "reads a level's actors"),
    0x157910: ('world', "reads a level's actors"),
    0x1644F4: ('graphics-engine', "reads a level's environment visuals"),
    0x1872EC: ('graphics-engine', "reads a level's environment visuals"),
    0x54FBB4: ('graphics-engine', 'names a pixel shader'),
    0x5579C4: ('graphics-engine', 'picks one of the 96 particle functions'),
    0x1657E0: ('game-sound', "reads a level's environment sounds"),
    0x164B60: ('game-sound', "reads a level's environment music"),
    0x11B3CC: ('samus', 'loads the beam and missile effects'),
    0x1FBB34: ('collision', 'tests a pair of shapes by their kinds'),
    0x1B3F1C: ('collision', 'the names of the collision layers'),
    0x5D8F74: ('collision', 'called by the navmesh generator'),
    0x53C2AC: ('collision', 'the navmesh generator'),
    0x1CBC24: ('gui', 'marks areas and items on the map'),
    0x260F18: ('gui', 'ammunition text'), 0x261B14: ('gui', 'the credits and rewards scenes'),
    0x2DA9D4: ('gui', 'the splash screens'), 0x250CAC: ('gui', 'the in-game menu'),
    0x5CB1F0: ('gui', 'the teleport stations on the map'),
}

# Of those, the ones that do a single job: what only they call does the same job.
SINGLE_PURPOSE = (0x1FBB34, 0x53C2AC, 0x5D8F74, 0x5579C4, 0x1668C8, 0x1657E0, 0x164B60, 0x1761BC, 0x1CBC24)

# The C library: roots found by their strings or by what they do. What only they call joins them.
C_LIBRARY = {
    0x303DD8: 'the printf engine', 0x104470: 'scanf numbers', 0x104D98: 'scanf numbers', 0x10418C: 'the scanf engine',
    0x1047A8: 'scanf floats', 0x1036D8: 'the errno messages', 0x106E44: 'the C++ runtime error output',
    0x1073EC: 'the locale names', 0x30874C: 'the C library errors', 0x2FFF94: 'memset to zero',
}

# Tables of (name, function) in the constant data. The first are Lua's own libraries, the rest what the game adds.
LUA_LIBRARIES = {0x6C8128, 0x6C8200, 0x6C827C, 0x6C8688, 0x6C8878, 0x6C890C}
LUA_ROOTS = (0x1DE6C4, 0x219F98, 0x21609C)  # the interpreter loop, the parser and the collector

GUI_BLOCK = (0x456000, 0x509000)

# A function that uses more than this many others is a list or a dispatcher, and says nothing about them.
HUB = 100
LIST = 300  # the same for one that reads this many constants and variables

# How often firm votes may build on earlier ones. Without a limit, mistakes spread.
ROUNDS = 2

# Bands of the vote: label, share of the votes, strength.
BANDS = ((LIKELY, .85, 2.0), (WEAK, .75, 1.0), (WEAK, .6, .7))


def class_subsystem(name):
    return next(s for s, pattern in CLASS_RULES if pattern.search(name))


def kb(size):
    return size / 1024.0


class Labels:
    """Which file, class and subsystem each function belongs to. `label` holds address -> (subsystem, confidence,
    evidence, rule)."""

    def __init__(self, image, reader, finder, library):
        self.image, self.reader, self.functions, self.order = image, reader, finder.functions, finder.order
        self.index = {a: i for i, a in enumerate(self.order)}
        self.library = library
        self.link()
        self.classify()
        self.find_files()
        self.seed()

    def holder(self, address):
        """The function an address is in."""
        i = bisect.bisect_right(self.order, address & ~1) - 1
        return self.order[i] if i >= 0 else None

    def text(self, address):
        if 0x100000 <= address < self.image.end:
            raw = self.image.data[address - 0x100000:address - 0x100000 + 256].partition(b'\0')[0]
            if len(raw) > 2 and all(9 <= c < 127 for c in raw):
                return raw.decode()
        return ''

    def link(self):
        """Who calls whom, or takes whose address; and who reads which constant."""
        self.callers, self.callees = collections.defaultdict(set), collections.defaultdict(set)
        self.readers = collections.defaultdict(list)
        for f in self.functions.values():
            targets = {self.holder(t) for _, t, _ in f.calls if 0x100000 <= t < 0x6C4848}
            targets |= {v & ~1 for v in f.reads if v > 0x100100 and v & ~1 in self.functions
                        and len(self.text(v)) < 5}
            for t in targets - {f.address}:
                self.callers[t].add(f.address)
                self.callees[f.address].add(t)
            for v in f.reads if len(f.reads) <= LIST else ():
                if CONSTANTS <= v < BSS_END:
                    self.readers[v].append(f.address)

    # Classes

    def slots(self, vtable):
        """The functions of the vtable at an address. It ends at the next one, or at the first word that is neither
        a function nor a dropped one (0)."""
        out, a, word = [], vtable, self.image.word
        while a < DATA and (a == vtable or a not in self.vtables):
            f = word(a) & ~1
            if f not in self.functions and (f or word(a + 4) & ~1 not in self.functions):
                break
            out.append(f)
            a += 4
        return out

    def classify(self):
        """Function -> (class, how), for what only one class can own. An inherited method belongs to the ancestor."""
        r = self.reader
        by_name = {c['name']: c for c in r.classes}
        self.class_vtables = {c['vtable']: c for c in r.classes if c['vtable']}
        self.vtables = set(self.class_vtables)
        for f in self.functions.values():
            self.vtables |= {v for v in f.reads if CONSTANTS <= v < DATA and v & 3 == 0
                             and self.image.word(v) & ~1 in self.functions}
        owners, slots = collections.defaultdict(list), {c['record']: set(self.slots(c['vtable'])) - {0}
                                                        for c in r.classes if c['vtable']}
        for c in r.classes:
            inherited = set().union(*(slots.get(a['record'], ()) for a in r.ancestors(c) if a is not c), ())
            for s in slots.get(c['record'], set()) - inherited:
                owners[s].append(c)
        self.classes = {s: (o[0], 'vtable') for s, o in owners.items() if len(o) == 1}
        for c in r.classes:
            for key, how in (('create', 'create'), ('constructor', 'constructor'), ('fields_fn', 'fields')):
                if c.get(key):
                    self.classes.setdefault(c[key], (c, how))
            parent = r.by_record.get(c['parent_record'])
            if c.get('base_constructor') and parent:
                self.classes.setdefault(c['base_constructor'], (parent, 'constructor'))
        for row in r.fields + r.functions:
            for key in ('getter', 'setter', 'function'):
                if isinstance(row.get(key), int) and row[key]:
                    self.classes.setdefault(row[key] & ~1, (by_name[row['class']], 'accessor'))
        for f in self.functions.values():
            loaded = [v for v in f.reads if v in self.class_vtables]
            if len(loaded) == 1:
                self.classes.setdefault(f.address, (self.class_vtables[loaded[0]], 'sets its vtable'))
        self.classes = {a: v for a, v in self.classes.items() if a in self.functions}

    # Source files

    def variable_ranges(self):
        """Where each file's private variables sit. They follow link order in both data segments, so keep the longest
        run of ranges that rises in both address and file number."""
        writers = collections.Counter(a for written in self.reader.written for a in written)
        self.ranges = []
        for low, high in ((DATA, DATA_END), (DATA_END, BSS_END)):
            points = []
            for number, written in enumerate(self.reader.written):
                own = [a for a in written if writers[a] == 1 and low <= a < high]
                if own:
                    points.append((min(own), max(own) + 3, number))
            points.sort()
            tails, ends, before = [], [], [None] * len(points)
            for j, (_, _, number) in enumerate(points):
                k = bisect.bisect_left(tails, number)
                tails[k:k + 1], ends[k:k + 1] = [number], [j]
                before[j] = ends[k - 1] if k else None
            run, j = [], ends[-1]
            while j is not None:
                run.append(points[j])
                j = before[j]
            self.ranges += run[::-1]
        self.range_starts = [r[0] for r in self.ranges]

    def variable_file(self, address):
        i = bisect.bisect_right(self.range_starts, address) - 1
        return self.ranges[i][2] if i >= 0 and address <= self.ranges[i][1] else None

    def find_files(self):
        """Function -> (file number, how, detail)."""
        self.variable_ranges()
        self.initializers = {}
        for c in range(len(self.reader.initializers)):
            self.initializers[self.reader.initializers[c] & ~1] = c
        reads = {}
        for f in self.functions.values():
            reads[f.address] = {n: v for v in sorted(f.reads) for n in (self.variable_file(v),) if n is not None}
        self.files = {a: (n, 'initializer', '') for a, n in self.initializers.items()}
        for a, (c, how) in self.classes.items():
            self.files.setdefault(a, (c['file'], 'class', ''))
        # Some files' variables are read from everywhere. The classes show which: those say nothing about a reader.
        right, wrong = collections.Counter(), collections.Counter()
        for a, (n, how, _) in self.files.items():
            if how == 'class':
                for seen in reads[a]:
                    (right if seen == n else wrong)[seen] += 1
        self.shared = {n for n in wrong if wrong[n] >= 2 and wrong[n] >= .1 * (right[n] + wrong[n])}
        self.variable_check = [0, 0]  # of the class functions that read one file's variables: agree, all
        for a, seen in reads.items():
            own = [n for n in seen if n not in self.shared]
            if len(own) == 1:
                if a not in self.files:
                    self.files[a] = (own[0], 'variable', '%08X' % seen[own[0]])
                elif self.files[a][1] == 'class':
                    self.variable_check[0] += own[0] == self.files[a][0]
                    self.variable_check[1] += 1
        self.files.update(self.between(self.files))

    def between(self, files):
        """What lies between two functions of one file belongs to it."""
        known, out = [a for a in self.order if a in files and files[a][1] != 'initializer'], {}
        for a, b in zip(known, known[1:]):
            i, j = self.index[a], self.index[b]
            if files[a][0] == files[b][0] and 1 < j - i <= 40 and b - a < 0x6000:
                for x in self.order[i + 1:j]:
                    if x not in files:
                        out[x] = (files[a][0], 'between', '%08X and %08X' % (a, b))
        return out

    # Labels that rest on the function itself or its source file

    def seed(self):
        self.file_label, classes = {}, collections.defaultdict(list)
        for c in self.reader.classes:
            classes[c['file']].append(c['name'])
        self.file_classes = classes
        for first, last, subsystem, why in FILES_BY_HAND:
            for n in range(first, last + 1):
                self.file_label[n] = (subsystem, HIGH, 'read: ' + why, 'file by hand')
        for n, names in classes.items():
            self.file_label.setdefault(n, (class_subsystem(names[0]), HIGH, 'its class', 'class'))
        self.file_label.update(self.files_between(self.file_label))

        label = self.label = {}
        for a, (subsystem, why) in FUNCTIONS_BY_HAND.items():
            if a not in self.functions:
                raise SystemExit('inventory: no function starts at %08X, labeled by hand' % a)
            label[a] = (subsystem, HIGH, 'read: ' + why, 'by hand')
        for a, (c, how) in self.classes.items():
            label.setdefault(a, (class_subsystem(c['name']), HIGH, 'class %08X: %s' % (c['record'], how), 'class'))
        for a, source in self.library.items():
            if a in self.functions:
                label.setdefault(a, ('sdk', HIGH, 'same code as A Link Between Worlds %s' % source, 'library match'))
        self.seed_c_library(label)
        for f in self.functions.values():
            if f.thumb:
                label.setdefault(f.address, ('sdk', HIGH, 'Thumb code: only the libraries have any', 'thumb'))
            elif self.calls_kernel(f):
                label.setdefault(f.address, ('sdk', HIGH, 'makes a system call', 'system call'))
        self.seed_lua(label)
        for a, (n, how, detail) in self.files.items():
            if n in self.file_label:
                subsystem, confidence, why, rule = self.file_label[n]
                text = {'initializer': 'initializer of file %d' % n, 'class': '',
                        'variable': "file %d: reads its variable %s" % (n, detail),
                        'between': 'file %d: between %s' % (n, detail)}[how]
                label.setdefault(a, (subsystem, confidence, text, how if rule == 'class' else rule))

        for root in SINGLE_PURPOSE:
            for a in self.only_called_by({root}):
                label.setdefault(a, (label[root][0], LIKELY, 'called only by %08X and what it calls' % root,
                                     'private helper'))

    def files_between(self, known):
        """A file whose nearest labeled files on both sides agree: files are linked folder by folder."""
        numbers, out = sorted(known), {}
        for n in range(len(self.reader.initializers)):
            if n not in known:
                i = bisect.bisect(numbers, n)
                if 0 < i < len(numbers) and known[numbers[i - 1]][0] == known[numbers[i]][0]:
                    out[n] = (known[numbers[i]][0], LIKELY, 'between files %d and %d' % (numbers[i - 1], numbers[i]),
                              'file order')
        return out

    def calls_kernel(self, f):
        return f.size < 0x800 and any(self.image.word(a) & 0xFFFFFF80 == 0xEF000000 and self.kinds[a - 0x100000] == 1
                                      for a in range(f.address, f.address + f.size - 3, 4))

    @property
    def kinds(self):
        return self.reader.kinds

    def only_called_by(self, group, blocked=()):
        """Add to a group every function that nothing outside it uses."""
        group, todo = set(group), list(group)
        while todo:
            for t in self.callees[todo.pop()]:
                if t not in group and t not in blocked and self.callers[t] <= group:
                    group.add(t)
                    todo.append(t)
        return group

    def seed_c_library(self, label):
        for a in self.only_called_by(set(C_LIBRARY) & set(self.functions), label):
            why = 'read: ' + C_LIBRARY[a] if a in C_LIBRARY else 'called only by the C library'
            label[a] = ('crt', HIGH, why, 'C library')

    def seed_lua(self, label):
        tables, a, word = [], CONSTANTS, self.image.word
        while a < DATA_END - 8:
            b, rows = a, []
            while self.text(word(b)) and word(b + 4) & ~1 in self.functions:
                rows.append((self.text(word(b)), word(b + 4) & ~1))
                b += 8
            if len(rows) >= 3:
                tables.append((a, rows))
            a = max(b, a + 4)
        todo = [a for a in LUA_ROOTS if a in self.functions]
        for a, rows in tables:
            for name, f in rows:
                if a not in LUA_LIBRARIES:
                    label.setdefault(f, ('lua', HIGH, 'in the script function table %08X' % a, 'script table'))
                elif name not in ('print', 'dofile', 'loadfile'):  # the game's own versions
                    todo.append(f)
        # What Lua's libraries call is Lua, until something the game's own code calls directly: a shared helper.
        game = set(SUBSYSTEMS) - set(LIBRARIES) - {'engine'}
        while todo:
            a = todo.pop()
            if a in label or a in self.files or \
                    sum(self.file_subsystem(c, label) in game for c in self.callers[a]) >= 2:
                continue
            label[a] = ('lua', HIGH, "Lua's libraries or interpreter, or called by them", 'lua library')
            todo += self.callees[a]

    def file_subsystem(self, a, label):
        if a in label:
            return label[a][0]
        return self.file_label.get(self.files[a][0], ('',))[0] if a in self.files else ''

    # Labels from related code

    def votes(self, a, known):
        """What the code around a function says: (subsystem -> votes, kind of evidence -> votes for each)."""
        votes, kinds = collections.Counter(), collections.defaultdict(collections.Counter)

        def vote(subsystem, weight, kind):
            votes[subsystem] += weight
            kinds[kind][subsystem] += weight

        i = self.index[a]
        for step in (1, -1):  # the nearest labeled function on each side, within 6 functions and 8 KB
            for n in range(1, 7):
                j = i + step * n
                if not 0 <= j < len(self.order) or abs(self.order[j] - a) > 0x2000:
                    break
                if self.order[j] in known and self.order[j] not in self.initializers:
                    vote(known[self.order[j]], 1.0 / n, 'neighbors')
                    break
        callers = [c for c in self.callers[a] if len(self.callees[c]) <= HUB]
        for c in callers:
            if c in known:
                vote(known[c], 1.5 / len(callers) ** .7, 'callers')
            else:
                vote('', .45 / len(callers) ** .7, 'callers')
        for c in self.callees[a]:  # a helper few others use
            if c in known and known[c] not in LIBRARIES and len(self.callers[c]) <= 8:
                vote(known[c], 1.0 / len(self.callers[c]), 'callees')
        for v in self.functions[a].reads:  # a constant or variable few others read
            others = self.readers.get(v, ())
            if 2 <= len(others) <= 12:
                for o in others:
                    if o != a and o in known:
                        vote(known[o], 1.0 / (len(others) - 1), 'shared data')
        for v in self.in_vtable.get(a, ()):  # a vtable of an unregistered class
            mates = [known[m] for m in self.other_vtables[v] if m != a and m in known and len(self.in_vtable[m]) <= 2]
            for m in mates:
                vote(m, 1.5 / len(mates), 'vtable')
            for o in self.readers.get(v, ()):
                if o in known:
                    vote(known[o], 1.0 / len(self.readers[v]), 'vtable')
        return votes, kinds

    def decide(self, a, known):
        """(subsystem, confidence, evidence) from the votes, or None."""
        votes, kinds = self.votes(a, known)
        total = sum(votes.values())
        votes.pop('', None)
        if votes:
            subsystem, strength = votes.most_common(1)[0]
            for confidence, share, least in BANDS:
                if strength >= share * total and strength >= least:
                    if subsystem == 'engine':  # the hidden files held too few of these to trust them
                        confidence = WEAK
                    reasons = sorted(((k[subsystem], name) for name, k in kinds.items() if k[subsystem]), reverse=True)
                    return subsystem, confidence, 'related code %.2f, strength %.1f: %s' % (
                        strength / total, strength, ', '.join(name for _, name in reasons[:3]))
        return None

    def infer(self, label):
        """Labels for the rest: firm votes in rounds, each building on the last, then the block and the weak ones."""
        self.other_vtables, self.in_vtable = {}, collections.defaultdict(list)
        for v in sorted(self.vtables - set(self.class_vtables)):
            slots = [s for s in dict.fromkeys(self.slots(v)) if s]
            if len(slots) > 1:
                self.other_vtables[v] = slots
                for s in slots:
                    self.in_vtable[s].append(v)
        known, out = {a: x[0] for a, x in label.items()}, {}
        for _ in range(ROUNDS):
            new = {}
            for a in self.order:
                if a not in known:
                    x = self.decide(a, known)
                    if x and x[1] == LIKELY:
                        new[a] = x + ('related code',)
            if not new:
                break
            out.update(new)
            known.update((a, x[0]) for a, x in new.items())
        for a in self.order:
            if a not in known:
                x = self.decide(a, known)
                if GUI_BLOCK[0] <= a < GUI_BLOCK[1]:
                    out[a] = ('gui', LIKELY, 'inside the block of GUI code', 'gui block')
                elif x:
                    out[a] = x + ('related code, weak',)
        return out

    def held_out(self, folds=8):
        """Hide whole source files in turn, label them from the rest, and count. Yields (address, true label's rule,
        what the rules said) for every hidden function."""
        def group(a):
            return self.files[a][0] if a in self.files else -a
        groups = sorted({group(a) for a in self.label})
        random.Random(1).shuffle(groups)
        fold = {g: i % folds for i, g in enumerate(groups)}
        for k in range(folds):
            guess = self.infer({a: x for a, x in self.label.items() if fold[group(a)] != k})
            for a, x in self.label.items():
                if fold[group(a)] == k and a not in self.initializers:
                    yield a, x, guess.get(a)

    def check_between(self, folds=5):
        """Hide single functions of known file, and ask `between` for them: (right, all, KB right, KB all)."""
        known = [a for a, x in self.files.items() if x[1] in ('class', 'variable')]
        random.Random(1).shuffle(known)
        n, size = [0, 0], [0, 0]
        for k in range(folds):
            hidden = set(known[k::folds])
            guess = self.between({a: x for a, x in self.files.items() if x[1] != 'between' and a not in hidden})
            for a in hidden & set(guess):
                ok = guess[a][0] == self.files[a][0]
                n[0], n[1] = n[0] + ok, n[1] + 1
                size[0], size[1] = size[0] + ok * self.functions[a].size, size[1] + self.functions[a].size
        return n[0], n[1], kb(size[0]), kb(size[1])

    def check_file_order(self):
        """Hide each file named by a class, and ask its neighbors: (right, all)."""
        known, right, n = {k: v for k, v in self.file_label.items() if v[3] == 'class'}, 0, 0
        for f in known:
            guess = self.files_between({k: v for k, v in known.items() if k != f}).get(f)
            if guess:
                right, n = right + (guess[0] == known[f][0]), n + 1
        return right, n


# Writing

def read_code(path):
    """Run the finders: a Labels for this code.bin."""
    import functions
    import reflection

    class Reader(reflection.Reader):
        """Also notes the variables each file's initializer writes."""

        def read_classes(self):
            m = self.machine
            run, put, self.written, self.initializers = m.run, m.put, [], []

            def note(address):
                if self.written and DATA <= address < BSS_END:
                    self.written[-1].add(address & ~3)

            def start(address, *rest):
                self.written.append(set())
                self.initializers.append(address)
                return run(address, *rest)

            def write(address, value):
                note(address)
                put(address, value)

            m.run, m.put = start, write
            hook = m.uc.hook_add(m.uc_module.UC_HOOK_MEM_WRITE, lambda uc, kind, address, *rest: note(address),
                                 begin=DATA, end=BSS_END - 1)
            super().read_classes()
            m.uc.hook_del(hook)
            m.run, m.put = run, put

    image = reflection.Image(path)
    reader = Reader(image, log)
    reader.read()
    starts = [(reflection.BASE, 'entry')] + [(a, 'initializer') for a in reader.initializers]
    for c in reader.classes:
        starts += [(c[k], 'class') for k in ('create', 'constructor', 'base_constructor', 'fields_fn', 'defaults_fn')
                   if c.get(k)]
    for row in reader.fields + reader.functions:
        starts += [(row[k], 'class') for k in ('getter', 'setter', 'function')
                   if isinstance(row.get(k), int) and row[k]]
    for vtables in reader.vtables.values():
        for a in vtables:
            while a < DATA - 4 and (image.is_code(image.word(a)) or
                                    not image.word(a) and image.is_code(image.word(a + 4))):
                if image.word(a):
                    starts.append((image.word(a), 'vtable'))
                a += 4
    log('finding functions')
    finder = functions.find(image, starts)
    reader.kinds = finder.kinds
    log('labeling %d functions' % len(finder.order))
    with open(LIBRARY, encoding='utf-8') as f:
        library = {int(r['address'], 16): r['albw_address'] for r in csv.DictReader(f, delimiter='\t')}
    return Labels(image, reader, finder, library)


def log(text):
    print('inventory: ' + text, file=sys.stderr)


def read_table(path):
    with open(path, encoding='utf-8', newline='') as f:
        return list(csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE))


def write_table(path, columns, rows):
    with open(path, 'w', encoding='utf-8', newline='') as f:
        out = csv.writer(f, delimiter='\t', lineterminator='\n', quoting=csv.QUOTE_NONE, quotechar=None)
        out.writerow(columns)
        out.writerows([[row.get(c, '') for c in columns] for row in rows])


def function_kind(labels, a):
    f, word = labels.functions[a], labels.image.word
    if a in labels.initializers:
        return 'initializer'
    if a in labels.classes and labels.classes[a][1] in ('fields', 'create'):
        return labels.classes[a][1]
    if not f.thumb and f.size <= 12 and word(a) & 0xFFFFF000 == 0xE59F0000 and word(a + 4) == 0xE12FFF1E:
        return 'returns constant'
    return ''


def names_it(text, name):
    """Whether a source file has that name: as it stands, or for `Class::name` in the class's own body too."""
    if re.search(r'(?<!\w)%s(?!\w)' % re.escape(name), text):
        return True
    owner, _, own = name.rpartition('::')
    if not owner:
        return False
    text = re.sub(r'//[^\n]*', '', text)
    for head in re.finditer(r'\b(?:class|struct)\s+%s\b[^;{}()]*\{' % re.escape(owner), text):
        depth, end = 1, head.end()
        while depth and end < len(text):
            depth += {'{': 1, '}': -1}.get(text[end], 0)
            end += 1
        if re.search(r'(?<![\w.>])%s\s*\(' % re.escape(own), text[head.end():end]):
            return True
    return False


def check_ported(rows):
    """Refuse a ported_where that names a file or a function that isn't in the tree. It reads
    `src/a/b.cpp`, or `src/a/b.cpp Class::name` to say which."""
    wrong = []
    for r in rows:
        if r['ported_where']:
            path, _, name = r['ported_where'].partition(' ')
            file = os.path.join(ROOT, path)
            if not os.path.isfile(file):
                wrong.append('%s: %s' % (r['address'], r['ported_where']))
                continue
            with open(file, encoding='utf-8') as f:
                if name and not names_it(f.read(), name):
                    wrong.append('%s: %s' % (r['address'], r['ported_where']))
    if wrong:
        raise SystemExit('inventory: ported_where names what is not in the tree (a file, or a file, a space and a function):\n  ' +
                         '\n  '.join(wrong))


def make_rows(labels, label, old):
    rows = []
    for a in labels.order:
        f = labels.functions[a]
        subsystem, confidence, evidence = label[a][:3] if a in label else ('unknown', NONE, 'no evidence')
        kept = old.pop('%08X' % a, {})
        rows.append({
            'address': '%08X' % a, 'size': f.size, 'inline_data': f.size - f.code or '',
            'kind': function_kind(labels, a), 'file': labels.files[a][0] if a in labels.files else '',
            'subsystem': subsystem, 'confidence': confidence, 'evidence': evidence,
            'ported_where': kept.get('ported_where', ''), 'reaching_tests': kept.get('reaching_tests', ''),
            'falls_into': '%08X' % f.falls_into if f.falls_into else ''})
    lost = [a for a, r in old.items() if r['ported_where'] or r['reaching_tests']]
    if lost:
        raise SystemExit('inventory: the table has notes on functions that are no longer in it: %s' % ' '.join(lost))
    return rows


def make_files(labels, rows):
    size, count = collections.Counter(), collections.Counter()
    for r in rows:
        if r['file'] != '':
            size[r['file']] += r['size']
            count[r['file']] += 1
    out = []
    for n, a in enumerate(labels.reader.initializers):
        subsystem, confidence, evidence = labels.file_label.get(n, ('unknown', NONE, 'no evidence'))[:3]
        out.append({'file': n, 'initializer': '%08X' % a, 'subsystem': subsystem, 'confidence': confidence,
                    'evidence': evidence, 'functions': count[n], 'size': size[n],
                    'classes': ' '.join(labels.file_classes.get(n, ()))})
    return out


def write(code):
    if os.path.exists(TABLE):
        check_ported(read_table(TABLE))
    labels = read_code(code)
    label = dict(labels.label)
    label.update(labels.infer(labels.label))
    rows = make_rows(labels, label, {r['address']: r for r in read_table(TABLE)} if os.path.exists(TABLE) else {})
    log('checking the rules on hidden files')
    text = summary(labels, label, rows)
    os.makedirs(LOCAL, exist_ok=True)
    write_table(TABLE, COLUMNS, rows)
    write_table(os.path.join(LOCAL, 'names.tsv'), LOCAL_COLUMNS, [
        {'address': '%08X' % a, 'class': labels.classes[a][0]['name'], 'role': labels.classes[a][1]}
        for a in labels.order if a in labels.classes])
    write_table(os.path.join(LOCAL, 'files.tsv'), FILE_COLUMNS, make_files(labels, rows))
    with open(SUMMARY, 'w', encoding='utf-8') as f:
        f.write(text)
    print('%d functions, %.0f KB; %.0f KB unknown' % (
        len(rows), kb(sum(r['size'] for r in rows)), kb(sum(r['size'] for r in rows if r['subsystem'] == 'unknown'))))


RULES = [
    ('class', "it is a registered class's own method, constructor, accessor or field list (`docs/reflection.md`)"),
    ('library match', 'its code is the same as a library function in A Link Between Worlds (`tools/sdkmatch.py`)'),
    ('system call', 'it makes a system call'),
    ('thumb', 'it is Thumb code (see below)'),
    ('C library', 'a C library function known by reading, or called only by those'),
    ('script table', 'it is in a table of functions the game gives to its scripts'),
    ('lua library', "it is in one of Lua's own library tables, in the interpreter, or called by those"),
    ('initializer', 'it is the static initializer of a source file whose class is known'),
    ('variable', "it reads a variable that only one source file's initializer sets, and that file's class is known"),
    ('between', 'it lies between two functions of the same source file'),
    ('file by hand', 'its source file registers no class and was labeled by reading (`FILES_BY_HAND` in the tool)'),
    ('by hand', 'it was labeled by reading (`FUNCTIONS_BY_HAND` in the tool)'),
    ('file order', 'its source file lies between two files of that subsystem in link order'),
    ('private helper', 'only one single-purpose function, labeled by reading, leads to it'),
    ('related code', 'its callers, callees, neighbors, shared data and vtable agree'),
    ('gui block', 'it lies in the block of GUI code, 0x456000 to 0x509000'),
    ('related code, weak', 'the same evidence, with less agreement or less of it'),
]


def percent(part, whole):
    return '%.1f%%' % (100.0 * part / whole) if whole else '-'


def table(head, rows):
    out = ['| ' + ' | '.join(head) + ' |', '|---|' + '---:|' * (len(head) - 1)]
    return out + ['| ' + ' | '.join(str(c) for c in row) + ' |' for row in rows] + ['']


def wrap(lines):
    """Refill the paragraphs and list items to 120 columns; tables, headings and commands stay as they are."""
    out, text = [], ''
    for each in lines + ['']:
        if text and (not each or each.startswith('- ')):
            out += textwrap.wrap(text, 120, subsequent_indent='  ' if text.startswith('- ') else '',
                                 break_long_words=False, break_on_hyphens=False)
            text = ''
        if not each or each[0] in '|#' or each.startswith('    '):
            out.append(each)
        else:
            text = (text + ' ' + each.strip()).strip()
    return out[:-1]


def summary(labels, label, rows):
    """docs/inventory.md."""
    count, size = collections.Counter(), collections.Counter()
    for r in rows:
        for key in (r['subsystem'], (r['subsystem'], r['confidence']), 'all'):
            count[key] += 1
            size[key] += r['size']
        size['data', r['subsystem']] += r['inline_data'] or 0
        size['ported', r['subsystem']] += r['size'] if r['ported_where'] else 0
    for a, x in label.items():
        count['rule', x[3]] += 1
        size['rule', x[3]] += labels.functions[a].size
    total = size['all']

    def row(name, title):
        return [title, '{:,}'.format(count[name]), '%.0f' % kb(size[name])] + [
            '%.0f' % kb(size[name, c]) for c in (HIGH, LIKELY, WEAK)] + [
            '%.0f' % kb(size['data', name]), '%.0f' % kb(size['ported', name]), percent(size[name], total)]

    names = sorted(SUBSYSTEMS, key=lambda s: -size[s])
    score = collections.defaultdict(lambda: [0, 0, 0, 0])
    for a, x, guess in labels.held_out():
        if guess and x[3] != 'private helper':  # those are not independent evidence
            where = 'class code' if 0x240000 <= a < 0x450000 else 'the rest'
            right, z = guess[0] == x[0], labels.functions[a].size
            for key in ((guess[1], where), (guess[1], guess[0])):
                for i, n in enumerate((right, 1, right * z, z)):
                    score[key][i] += n
    helper = [0, 0]
    for root, x in labels.label.items():
        if x[0] not in LIBRARIES and x[3] != 'private helper':
            for a in labels.only_called_by({root}) - {root}:
                if a in labels.label and labels.label[a][3] in ('class', 'variable', 'file by hand'):
                    helper[0] += labels.label[a][0] == x[0]
                    helper[1] += 1
    right, n, right_kb, n_kb = labels.check_between()
    order_right, order_n = labels.check_file_order()
    thumb = [f for f in labels.functions.values() if f.thumb]
    unknown_init = [a for a in labels.initializers if a not in label]
    known_file = [r for r in rows if r['file'] != '']

    out = ['# Function inventory', '',
           'Written by `tools/inventory.py` with `docs/port-inventory.tsv`, which has one row for each of the',
           '{:,} functions in the game\'s code. Sizes are in KB of the original code; the total is the whole '
            'text segment.'
           .format(len(rows)), '']
    out += table(['Subsystem', 'Functions', 'KB', 'high', 'likely', 'weak', 'inline data', 'ported', 'Share'],
                 [row(s, s) for s in names] + [row('unknown', 'unknown')] +
                 [['**total**', '{:,}'.format(len(rows)), '%.0f' % kb(total)] +
                  ['%.0f' % kb(sum(size[s, c] for s in SUBSYSTEMS)) for c in (HIGH, LIKELY, WEAK)] +
                  ['%.0f' % kb(sum(size['data', s] for s in SUBSYSTEMS + ['unknown'])),
                   '%.0f' % kb(sum(size['ported', s] for s in SUBSYSTEMS + ['unknown'])), '100%']])
    out += ['Unknown means that no evidence below reached the function. %.0f KB of it is the initializers of %d '
            'source files'
            % (kb(sum(labels.functions[a].size for a in unknown_init)), len(unknown_init)),
            'that nothing names. Treat a weak label as a hint: about a third of them are wrong.', '',
            'Cameras and animation count as graphics-engine, the functions scripts call as lua, and the AI, '
            'attacks and',
            'damage code that enemies share as enemies.', '',
            '## Looking things up', '',
            '    python3 tools/inventory.py --function 0x40352C     one function; any address inside it will do',
            "    python3 tools/inventory.py --file 35               a source file's functions in order, with sizes",
            '    python3 tools/inventory.py --files collision       the source files of a subsystem, in link order', '',
            'The last one, and the class names in the other two, need the local tables that the tool writes to',
            '`analysis-output/inventory/` when it is run on `code.bin`. Those names are the game\'s own, so '
            'they stay out of',
            'git. `--file` also takes a class name.', '',
            '## The columns', '',
            '- **size**: bytes to the next function, so the sizes add up to the text segment. **inline_data** '
            'is the part that',
            '  is not code: constants, text, jump tables and padding.',
            '- **kind**: `initializer` (a source file\'s static initializer), `create` and `fields` (a class\'s '
            'create function',
            '  and field list), `returns constant` (two instructions).',
            '- **file**: the original source file, as its number in link order (0 to %d). Known for %s '
            'functions, %.0f KB. The'
            % (len(labels.initializers) - 1, '{:,}'.format(len(known_file)), kb(sum(r['size'] for r in known_file))),
            '  names of the files are not in the game.',
            '- **confidence**: `high`, `likely`, `weak` or `none`, scored below. **evidence** says what the '
            'label rests on.',
            '- **ported_where**, **reaching_tests**: filled in by hand as functions are ported; the tool keeps them. Of a',
            '  registered class, `fields`, `create`, and the getters and setters its `declare` replaces count as ported with',
            '  that class. A source file\'s `initializer` counts once every class and variable in it is ported.',
            '- **falls_into**: the function runs on into the next one, because the linker dropped a jump to it. '
            'Port the two',
            '  together.', '',
            '## How functions were found', '',
            '`tools/functions.py` starts from the entry point, the initializers and the functions the class '
            'tables name,',
            'follows the code, and adds what is called, jumped to or pointed at. Of the segment, %s bytes were '
            'read as code'
            % '{:,}'.format(sum(f.code for f in labels.functions.values())),
            'and %s as data; %s were reached by neither and are counted with the function before them.'
            % ('{:,}'.format(sum(f.data for f in labels.functions.values())),
               '{:,}'.format(sum(f.unread for f in labels.functions.values()))), '',
            '**The Thumb code is library code.** %d functions, %.0f KB, are Thumb. What they hold is the SDK '
            'and the C and C++'
            % (len(thumb), kb(sum(f.size for f in thumb))),
            'runtimes: service names, error and locale text, number formatting. No registered class has a Thumb '
            'method.' if
            not any(labels.functions[a].thumb for a in labels.classes) else
            'runtimes, though some registered classes have Thumb methods.', '',
            '## How labels were decided', '', 'Strongest first. The first rule that applies decides.', '']
    out += table(['Rule', 'Functions', 'KB', 'Why'],
                 [[name, '{:,}'.format(count['rule', name]), '%.0f' % kb(size['rule', name]), why]
                  for name, why in RULES])
    out += ['## How far to trust them', '',
            '**Source files.** %s of the %s class methods that read one file\'s variables read those of their '
            'own class\'s'
            % tuple('{:,}'.format(n) for n in labels.variable_check),
            'file. %d files, whose variables are read from everywhere, are left out of that rule. For "between", known'
            % len(labels.shared),
            'functions were hidden and asked for again: %s of %s right (%s; %s by KB). For "file order", %d of '
            '%d named files'
            % ('{:,}'.format(right), '{:,}'.format(n), percent(right, n), percent(right_kb, n_kb),
               order_right, order_n),
            'were right (%s).' % percent(order_right, order_n), '',
            '**Private helpers.** Over every labeled function, what only it leads to has its label in %s of %s '
            'cases (%s). The'
            % ('{:,}'.format(helper[0]), '{:,}'.format(helper[1]), percent(*helper)),
            'rule is used only for %d functions that do a single job.' % len(SINGLE_PURPOSE), '',
            '**Related code.** Whole source files were hidden, an eighth of them at a time, and labeled from '
            'the rest. Class',
            'code is 0x240000 to 0x450000, where each file\'s functions sit together; elsewhere files are mixed.', '']
    shown = [(c, w) for c in (LIKELY, WEAK) for w in ('the rest', 'class code')]
    out += table(['Label', 'Right', 'Share', 'Share of KB'],
                 [['%s, %s' % k, '{:,} of {:,}'.format(score[k][0], score[k][1]), percent(*score[k][:2]),
                   percent(*score[k][2:])] for k in shown])
    out += ['By subsystem, the "likely" ones:', '']
    out += table(['Said', 'Right', 'Share'],
                 [[s, '{:,} of {:,}'.format(*score[LIKELY, s][:2]), percent(*score[LIKELY, s][:2])]
                  for s in SUBSYSTEMS if score[LIKELY, s][1]])
    out += ['Engine votes are always marked weak: too few engine functions could be tested.', '',
            '**Labels by reading** have no independent score. Each row says what was seen. The first survey of '
            'this code',
            'also labeled 115 functions, 364 KB, by reading: one is not a function, and 113 of the other 114 '
            'have the same',
            'label here. That is agreement between two readings, the second made with the first at hand, so it '
            'is not proof.', '',
            '**Rules that were dropped** for scoring badly: "called by one subsystem only" (43% right) and '
            '"used by six subsystems or more,',
            'so engine" (21 of 42).', '']
    return '\n'.join(wrap(out))


# Looking up

def names():
    path = os.path.join(LOCAL, 'names.tsv')
    return {r['address']: r for r in read_table(path)} if os.path.exists(path) else {}


def line(r, name):
    return '%s %6s  %-15s %-6s %-16s %-28s %s' % (
        r['address'], r['size'], r['subsystem'], r['confidence'], r['kind'],
        ('%s (%s)' % (name['class'], name['role'])) if name else '', r['ported_where'] or '-')


def show_function(rows, wanted):
    starts = [int(r['address'], 16) for r in rows]
    try:
        a = int(wanted, 16)
    except ValueError:
        raise SystemExit('inventory: %s is not an address' % wanted)
    i = bisect.bisect_right(starts, a) - 1
    if i < 0 or a >= starts[i] + int(rows[i]['size']):
        raise SystemExit('inventory: %s is not in the game\'s code' % wanted)
    r, name = rows[i], names().get(rows[i]['address'])
    for c in COLUMNS:
        print('%-16s%s' % (c, r[c]))
    if name:
        print('%-16s%s (%s)' % ('class', name['class'], name['role']))


def show_file(rows, wanted):
    path = os.path.join(LOCAL, 'files.tsv')
    files = read_table(path) if os.path.exists(path) else []
    if not wanted.isdigit():
        match = [f['file'] for f in files if wanted in f['classes'].split()]
        if not match:
            raise SystemExit('inventory: no source file registers %s%s' % (
                wanted, '' if files else ' (no local table: run the tool on code.bin first)'))
        wanted = match[0]
    mine = [r for r in rows if r['file'] == str(int(wanted))]
    if not mine:
        raise SystemExit('inventory: no function is known to come from file %s' % wanted)
    known = names()
    total, ported = sum(int(r['size']) for r in mine), sum(int(r['size']) for r in mine if r['ported_where'])
    print('file %s: %d functions, %.1f KB, %.1f KB ported  %s' % (
        wanted, len(mine), kb(total), kb(ported), next((f['classes'] for f in files if f['file'] == wanted), '')))
    for r in mine:
        print(line(r, known.get(r['address'])))


def show_files(rows, subsystem):
    path = os.path.join(LOCAL, 'files.tsv')
    if not os.path.exists(path):
        raise SystemExit('inventory: no local table: run the tool on code.bin first')
    ported = collections.Counter()
    for r in rows:
        if r['ported_where']:
            ported[r['file']] += int(r['size'])
    print(' file  functions     KB  ported  subsystem        classes')
    for f in read_table(path):
        if not subsystem or f['subsystem'] == subsystem:
            print('%5s %10s %6.1f %7.1f  %-16s %s' % (
                f['file'], f['functions'], kb(int(f['size'])), kb(ported[f['file']]), f['subsystem'], f['classes']))


def main():
    parser = argparse.ArgumentParser(description="List the game's functions, their sizes and what they belong to.")
    parser.add_argument('code', nargs='?', default=os.environ.get('MSR_CODE_BIN'),
                        help='the decompressed code.bin (default: MSR_CODE_BIN)')
    look = parser.add_mutually_exclusive_group()
    look.add_argument('--function', nargs='+', metavar='ADDRESS', help='show the function at each address')
    look.add_argument('--file', metavar='FILE', help="list a source file's functions: its number, or a class in it")
    look.add_argument('--files', nargs='?', const='', metavar='SUBSYSTEM', help='list the source files in link order')
    args = parser.parse_args()
    if args.function or args.file or args.files is not None:
        rows = read_table(TABLE)
        if args.function:
            for i, a in enumerate(args.function):
                if i:
                    print()
                show_function(rows, a)
        elif args.file:
            show_file(rows, args.file)
        else:
            show_files(rows, args.files)
        return 0
    if not args.code:
        parser.error('give the path to code.bin, or set MSR_CODE_BIN')
    write(args.code)
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ImportError) as error:
        sys.exit('inventory: %s' % error)
