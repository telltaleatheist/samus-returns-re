#!/usr/bin/env python3
"""Name what the original does and ours may lack, by holding the two codes side by side without running either.

    MSR_CODE_BIN=path/to/code.bin python3 tools/find_misses.py            what wasn't judged before, by net
    python3 tools/find_misses.py --net tables                             one net; --all: what was judged, too
    python3 tools/find_misses.py --root DIR                               the sources and the inventory of another checkout
    python3 tools/find_misses.py --judge WORD [KEY ...]                   keep rows as judged, all new ones without a key

Six nets (docs/unported.md, "How misses are found by machine"): tables, deeds, addresses, names, lengths and stored. A row is no
proof of a miss, and none no proof that all is there: it says what to read. tools/judged_misses.tsv has the rows that were
judged, as addresses and a word. --judge also drops the ones that don't turn up any more, so that they are named if they
come back.

Takes some 20 seconds, needs Python 3.9+. The tables' net needs the class list of tools/reflection.py, which it makes when
it isn't there (unicorn 2). Exit status: 0 with nothing new, 1 with new rows, 2 when the tool can't run.
"""
import argparse
import bisect
import collections
import csv
import functools
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib

HERE = Path(__file__).resolve().parents[1]
JUDGED = HERE / "tools/judged_misses.tsv"
CLASSES = HERE / "analysis-output/reflection/classes.tsv"
BASE, TEXT_END = 0x100000, 0x6C4848
NETS = ("tables", "deeds", "addresses", "names", "lengths", "stored")
LIBRARIES = ("sdk", "crt")
WORD = 0xFFFFFFFF


def turned(word):
    """The number in an instruction that has one of 8 bits, turned right."""
    by, number = (word >> 8 & 15) * 2, word & 0xFF
    return (number >> by | number << (32 - by)) & WORD


def hash_of(text):
    return zlib.crc32(text.encode("latin1")) ^ WORD


class Original:
    """The game's code and the inventory of its functions."""
    NAME_MAKERS = (0x1B2D94, 0x1B2FE0)                 # StringId(text), into r0

    def __init__(self, root, code):
        self.code = code
        self.words = struct.unpack_from(f"<{len(code) // 4}I", code)
        with open(root / "docs/port-inventory.tsv", encoding="utf-8", newline="") as file:
            self.functions = {int(row["address"], 16): row for row in csv.DictReader(file, delimiter="\t")}
        self.starts = sorted(self.functions)
        self.calls = {a: [] for a in self.starts}     # function -> what it calls or goes on with, in order
        for a in self.starts:
            for at in range(a, a + self.size(a), 4):
                to = self.branch(at)
                if to in self.functions and to != a: self.calls[a].append(to)

    def word(self, at):
        i = (at - BASE) // 4
        return self.words[i] if 0 <= i < len(self.words) else 0

    def size(self, a): return int(self.functions[a]["size"])
    def own_size(self, a): return self.size(a) - int(self.functions[a]["inline_data"] or 0)
    def ported(self, a): return self.functions[a]["ported_where"]

    def is_ours(self, a):
        """Counted as ported in the game's own part, and no registration."""
        return self.ported(a).startswith("src/game") and not self.functions[a]["kind"]

    def branch(self, at):
        word = self.word(at)
        if word >> 25 & 7 != 5 or word >> 28 == 15: return None
        return at + 8 + (((word & 0xFFFFFF) ^ 0x800000) - 0x800000) * 4

    def text(self, at):
        """The text that begins there, or None."""
        i = at - BASE
        if not 0 < i < len(self.code) or self.code[i - 1] and i % 4: return None
        end = self.code.find(b"\0", i, i + 120)
        text = self.code[i:end] if end > i else b""
        return text.decode() if len(text) > 1 and all(0x20 <= c < 0x7F for c in text) and re.search(rb"[A-Za-z]{2}", text) else None

    @functools.lru_cache(None)
    def shape(self, a):
        """Its instructions, with branches by where they lead: the same for two copies of one function."""
        out = []
        for at in range(a, a + self.own_size(a), 4):
            to = self.branch(at)
            out.append(self.word(at) if to is None else (self.word(at) >> 24, to if not a <= to < a + self.size(a) else to - a, "in" if a <= to < a + self.size(a) else ""))
        return tuple(out)

    def followed(self, a, calls=None):
        """Each address that the function comes to hold, by following constants through its registers."""
        known, held, skip = {}, set(), set()
        for at in range(a, a + self.size(a), 4):
            if at in skip: continue
            word = self.word(at)
            if word >> 28 == 15: continue
            kind, n, d, value = word >> 20 & 0xFF, word >> 16 & 15, word >> 12 & 15, None
            if word >> 25 & 7 == 5:
                if word >> 24 & 1:
                    if calls: calls(self.branch(at), known)
                    kept = known.get(0) if self.branch(at) in self.NAME_MAKERS else None
                    for r in (0, 1, 2, 3, 12): known.pop(r, None)
                    if kept: known[0] = kept
                continue
            if kind & 0xE1 == 0x81:                                                # a load of several words
                for r in range(16):
                    if word >> r & 1: known.pop(r, None)
                continue
            if kind & 0xC0 == 0x40 and not word >> 25 & 1:                       # a load or store of a word or byte
                offset = word & 0xFFF if kind & 8 else -(word & 0xFFF)
                if not kind & 1: continue
                if n == 15: value = self.word(at + 8 + offset); skip.add(at + 8 + offset)
                elif n in known: held.add(known[n] + offset)
            elif kind & 0xE0 == 0x20 and kind >> 1 & 15 in (2, 4) and not kind & 1:   # sub and add of a number
                from_ = at + 8 if n == 15 else known.get(n)
                if from_ is not None: value = from_ + (turned(word) if kind & 8 else -turned(word))
            elif kind == 0x3A: value = turned(word)                                # mov of a number
            elif kind == 0x1A and not word & 0xFF0: value = known.get(word & 15)   # mov of a register
            elif kind & 0xC0 or kind & 0xF9 in (0x11, 0x31, 0x15, 0x35): continue  # others that write no register we follow: compares, floats, blocks
            if value is None: known.pop(d, None)
            else: known[d] = value & WORD; held.add(value & WORD)
        return held


DEFINES = re.compile(r"^(?P<before>[^=(]*?)(?P<of>(?:\w+::)*)(?P<name>~?\w+|operator\S+)\((?!\*)")
NO_NAMES = set("if for while switch return sizeof catch static_cast dynamic_cast const_cast reinterpret_cast alignof decltype noexcept operator constexpr".split())
ADDRESS = re.compile(r"0x0*([0-9A-Fa-f]{5,6})\b")
Definition = collections.namedtuple("Definition", "of name file words text")


def without_comments(text): return re.sub(r'(?<![:"])//[^\n]*', "", text)


class Ours:
    """Our sources: each function's body, and the original's addresses that comments give to it. By lines, not by a parser."""
    def __init__(self, root):
        self.texts = {str(path.relative_to(root)): path.read_text(encoding="utf-8") for path in sorted((root / "src").rglob("*")) if path.suffix in (".h", ".cpp")}
        self.codes = {file: without_comments(text) for file, text in self.texts.items()}
        self.definitions, self.addresses, self.named = [], collections.defaultdict(set), collections.defaultdict(set)
        for file, text in self.texts.items(): self.read(file, text.split("\n"))
        self.by_name = collections.defaultdict(list)
        for i, each in enumerate(self.definitions): self.by_name[each.name].append(i)
        self.bases, self.classes = {}, set()
        for code in self.codes.values():
            for m in re.finditer(r"(?:class|struct)\s+(\w+)(?:\s+final)?\s*:\s*(?:public\s+)?([\w:]+)", code): self.bases[m[1]] = m[2].split("::")[-1]
            self.classes |= set(re.findall(r"\bclass (?:\w+ )?(C\w+)", code)) | set(re.findall(r'"(C[A-Z]\w+)"', code))
        self.literals = {text for code in self.codes.values() for text in re.findall(r'"((?:[^"\\\n]|\\.)*)"', code)}

    def read(self, file, lines):
        classes, depth, waiting, now, now_depth, head = [], 0, set(), None, 0, ""
        for line in lines:
            code = re.sub(r'"(?:[^"\\]|\\.)*"', '""', re.sub(r'(?<![:"])//.*', "", line))
            comment = re.search(r"//(.*)", line)
            given = {int(x, 16) for x in ADDRESS.findall(comment[1])} if comment else set()
            for a in given: self.named[a].add(file)
            if now is None:
                whole = head + code                   # of a class whose bases take several lines
                head = whole + " " if re.match(r"\s*(?:template.*>\s*)?(?:class|struct)\s+\w", whole) and not re.search(r"[;{(]", whole) else ""
                a_class = re.match(r"\s*(?:template.*>\s*)?(?:class|struct)\s+(?:\w+\s+)?(\w+)(?:\s+final)?\s*(?::[^;{]*)?\{", whole)
                if a_class: classes.append((a_class[1], depth))
                found = None if a_class or head or re.match(r"\s*(#|namespace|enum|using|typedef)", code) else DEFINES.match(code)
                if found and (found["name"] in NO_NAMES or not found["before"].strip() and not found["of"] and not (classes and found["name"].lstrip("~") == classes[-1][0])): found = None
                if found:
                    of = found["of"].split("::")[-2] if found["of"] else classes[-1][0] if classes else ""
                    for a in given | waiting: self.addresses[a].add((of, found["name"], file))
                    if "{" in code or not code.rstrip().endswith((";", "= 0;")): now, now_depth = (of, found["name"], file, set(), []), depth
                    waiting = set()
                elif not code.strip() and comment: waiting |= given
                elif code.strip(): waiting = set()
            if now is not None:
                now[3].update(re.findall(r"[A-Za-z_]\w*", code))
                now[4].append(line)
            depth += code.count("{") - code.count("}")
            if now is not None and depth <= now_depth and ("}" in code or code.rstrip().endswith(";")):
                self.definitions.append(Definition(*now[:4], "\n".join(now[4])))
                now = None
            while classes and depth <= classes[-1][1] and "}" in code: classes.pop()

    def of(self, a, ported_where):
        """Our definitions of the original's function at `a`: by a comment's address or the inventory's row."""
        names, row = set(self.addresses.get(a, ())), ported_where.split()
        if len(row) > 1:
            parts = row[-1].split("::")
            names.add((parts[-2] if len(parts) > 1 else "", parts[-1], row[0]))
        stem = lambda file: file.rsplit(".", 1)[0]
        return {i for of, name, file in names for i in self.by_name.get(name, ()) if self.definitions[i].of == of and (of or stem(self.definitions[i].file) == stem(file))}

    def family(self, name):
        out = []
        while name and name not in out: out.append(name); name = self.bases.get(name)
        return out

    def reached(self, first, steps):
        """The text of these and of what they call, and so on, without comments."""
        seen, edge, out = set(first), list(first), []
        for _ in range(steps):
            following = []
            for i in edge:
                here = self.definitions[i]
                out.append(here.text)
                for word in here.words:
                    them = self.by_name.get(word, ())
                    if len(them) > 1:
                        family, file = self.family(here.of), here.file.rsplit(".", 1)[0]
                        near = [j for j in them if self.definitions[j].of and self.definitions[j].of in family] or [j for j in them if self.definitions[j].file.rsplit(".", 1)[0] == file]
                        them = near or (them if len(them) <= 3 else ())
                    for j in them:
                        if j not in seen: seen.add(j); following.append(j)
            edge = following
        return without_comments("\n".join(out))


def where(original, a): return original.ported(a).replace("src/game/", "") or "not ported"


# Each net gives the number of things held against each other, and for each row a key and what to show.

def tables(original, ours):
    """Functions in a class's table that differ from its base's, and that no class of ours has."""
    if not CLASSES.exists():
        subprocess.run([sys.executable, str(HERE / "tools/reflection.py"), "--out", str(CLASSES.parent)], check=True, stdout=subprocess.DEVNULL)
    with open(CLASSES, encoding="utf-8", newline="") as file: classes = {row["name"]: row for row in csv.DictReader(file, delimiter="\t")}
    at = {name: int(row["vtable"], 16) for name, row in classes.items() if re.fullmatch("[0-9A-F]{8}", row["vtable"])}
    starts, slots = sorted(set(at.values())), {}
    for name, table in at.items():
        i, end = 0, next(iter(starts[bisect.bisect_right(starts, table):]), WORD)
        while table + 4 * i < end and (original.word(table + 4 * i) in original.functions or not original.word(table + 4 * i)): i += 1
        slots[name] = [original.word(table + 4 * k) for k in range(i)]

    def of_base(name, i):
        name = classes[name]["parent"]
        while name in classes:
            if i < len(slots.get(name, ())) and slots[name][i]: return name, slots[name][i]
            name = classes[name]["parent"]
        return None, None

    def end_of(a):
        """What a function ends up in that only goes on with another one."""
        for _ in range(9):
            if a not in original.functions or original.own_size(a) > 16: break
            if original.word(a) == 0xE1A00000: a += original.size(a)
            elif original.word(a) >> 24 == 0xEA: a = original.branch(a)
            else: break
        return a

    pairs, all_, own = [], collections.Counter(), collections.Counter()
    for name in slots:
        for i, a in enumerate(slots[name]):
            base, its = of_base(name, i)
            if not a or its is None: continue
            all_[i] += 1
            if a != its: own[i] += 1; pairs.append((name, i, a, base, its))
    of_all = {i for i in own if i < 12 and all_[i] >= 5 and own[i] / all_[i] > .8}    # which nearly every class has: what its class is, the destructor
    rows = []
    for name, i, a, base, its in pairs:
        if name not in ours.classes or i in of_all: continue
        a, its = end_of(a), end_of(its)
        if a == its or a in original.functions and its in original.functions and original.shape(a) == original.shape(its): continue
        has = ours.addresses.get(a, ())
        if any(of == name for of, _, _ in has): continue
        now = ("at " + ", ".join(sorted(f"{of}::{n}" for of, n, _ in has)) if has else "the inventory: " + where(original, a) if a in original.functions and original.ported(a)
               else "in a note" if a in ours.named else "nowhere")
        rows.append((f"{at[name]:08X}+{4 * i:X}", f"{name} has 0x{a:X} where {base} has 0x{its:X} ({where(original, its) if its in original.functions else '?'}). Ours: {now}"))
    return len(pairs), rows


DEEDS = {   # the original's functions that do it, and how ours is called that does
    "script": ({0x18406C, 0x20F0F0, 0x203D84}, r"script::call|call_own|call_any|call_script|carry_out|tells?\w*\(|call\("),
    "sound": ({0x593378, 0x16C948, 0x1B1CA8, 0x19BBAC, 0x19BB40}, r"sound|music|hum|play\w*\(|loop"),
    "action": ({0x1E1FF8, 0x353AF8, 0x1D846C}, r"start_\w+\(|play\w*\(|begin_ball|start\("),
    "effect": ({0x1C534C, 0x1C5C40, 0x17FF4C, 0x1A058C, 0x2657FC, 0x269F7C, 0x266208}, r"effect|fire|enable|activate|show|particles|fx|let_fly|begin_once"),
    "shake": ({0x26EFC0, 0x1C6B84}, r"shake|play\w*\("),
    "flash": ({0x26694C, 0x5860A4, 0x586308, 0x5E0D98, 0x1E07F0}, r"struck|hurt|color|flash|weak|tint|mix"),
    "time": ({0x26DB9C}, r"ease_speed|slow"),
    "hit": ({0x2C1EE0, 0x35ECA0}, r"hit|lose|life|space|collid"),
}


def deeds(original, ours):
    """Calls that are seen, heard or told to a script, which ours doesn't reach in three steps."""
    count, rows = 0, []
    for a in original.starts:
        if not original.is_ours(a) or not original.calls[a]: continue
        does = {deed: sum(to in those for to in original.calls[a]) for deed, (those, _) in DEEDS.items()}
        if not any(does.values()): continue
        them = ours.of(a, original.ported(a))
        text = ours.reached(them, 3)
        for deed, times in does.items():
            if not times: continue
            count += 1
            if not re.search(DEEDS[deed][1], text): rows.append((f"{a:08X} {deed}", f"{times} time{'s' * (times > 1)}. Ours: {where(original, a)}{'' if them else ', no body found'}"))
    return count, rows


ACTS = re.compile(r"call_own|script::call|push|begin_sound|sound_of|start_action|start_it|play_named|shake|set_shown|set_on|begin|stop|end_|take_life|heal|give|switch_on|deafen|ignore|ask|show|flash|tint|color|fade|teach|tell|"
                  r"set_mix|send|kill|strike|hurt|drop|make")


def addresses(original, ours):
    """Ported functions whose address stands at none of our definitions, and that call one which does something."""
    count, rows = 0, []
    for a in original.starts:
        if not original.is_ours(a) or a in ours.addresses or ours.of(a, original.ported(a)): continue
        count += 1
        does = []
        for to in original.calls[a]:
            if original.functions[to]["subsystem"] in LIBRARIES or not original.ported(to) or original.ported(to).startswith(("src/game/base", "src/game/math")): continue
            name = ",".join(sorted({name for _, name, _ in ours.addresses.get(to, ())})) or original.ported(to).split()[-1].split("::")[-1]
            if ACTS.search(name): does.append(f"0x{to:X} {name}")
        if does: rows.append((f"{a:08X}", f"{where(original, a)} calls {'; '.join(dict.fromkeys(does))[:200]}"))
    return count, rows


def names(original, ours):
    """Texts that a ported function asks by, which aren't in the files of ours that stand for it."""
    made = {}                                         # the place of each name -> its text

    def note(to, known):
        if to in original.NAME_MAKERS and known.get(0, 0) >= TEXT_END and original.text(known.get(1, 0)): made[known[0]] = original.text(known[1])

    for a in original.starts:
        if original.functions[a]["kind"] == "initializer": original.followed(a, note)
    texts = {original.text(at) for at in range(TEXT_END, BASE + len(original.code), 4)} - {None}
    hashes = {hash_of(text): text for text in texts | ours.literals if len(text) > 2 and text.isascii()}
    everything = "\n".join(ours.codes.values())
    near = collections.defaultdict(set)
    for file in ours.codes:
        near[file.rsplit(".", 1)[0].split("_")[0]].add(file)
    count, rows = 0, []
    for a in original.starts:
        home = original.ported(a)
        if not original.is_ours(a) or "/script/" in home or "reflection" in home: continue
        asks = {made.get(held) or hashes.get(held) or original.text(held) for held in original.followed(a) if held > 0xFFFF} - {None}
        asks = {text for text in asks if len(text) > 3 and re.match(r"^[\w ./()]+$", text) and not re.fullmatch("[bfis]+", text)}   # no patterns: of a text, or of a script's arguments
        if not asks: continue
        stem = home.split()[0].rsplit(".", 1)[0]
        folder, _, file = stem.rpartition("/")
        files = near[f"{folder}/{file.split('_')[0]}"] | ours.named.get(a, set())
        code = "\n".join(ours.codes[each] for each in sorted(files))
        count += len(asks)
        for text in sorted(asks):
            if text not in code: rows.append((f"{a:08X} {hash_of(text):08X}", f'"{text}" {"is elsewhere in ours" if text in everything else "is nowhere in ours"}: {where(original, a)}'))
    return count, rows


def lengths(original, ours):
    """Ported functions of which ours is empty, or far shorter than the original lets one expect."""
    count, rows = 0, []
    for a in original.starts:
        size = original.own_size(a)
        if not original.is_ours(a) or size < 24: continue
        them = ours.of(a, original.ported(a))
        if not them: continue
        count += 1
        text = without_comments("".join(ours.definitions[i].text for i in sorted(them)))
        head, brace, body = text.partition("{")
        body = re.sub(r"\s", "", brace + body) or re.sub(r"\s", "", head)
        makes = any(ours.definitions[i].name.lstrip("~") == ours.definitions[i].of for i in them)
        if re.fullmatch(r"\{\};?|\{return[\w:.*&]*;\}", body) and not makes: rows.append((f"{a:08X}", f"{size} bytes, ours is empty or a value: {where(original, a)}"))
        elif size >= 150 and len(body) < .12 * size: rows.append((f"{a:08X}", f"{size} bytes, ours has {len(body)} letters: {where(original, a)}"))
    return count, rows


def stored(original, ours):
    """Functions that the game only keeps, to call them later: one that hears of something, a step of a state."""
    kept = collections.defaultdict(list)              # function -> who keeps it: a function, or the place of a pair in the data
    for i, a in enumerate(original.words):
        at = BASE + 4 * i
        if a not in original.functions: continue
        if at >= TEXT_END:                            # {function, 0}; in a class's table the next one is a function, too
            if not original.word(at + 4) and original.word(at - 4) not in original.functions: kept[a].append(at)
            continue
        by = original.starts[bisect.bisect_right(original.starts, at) - 1]
        if by != a and original.functions[by]["kind"] not in ("fields", "create") and original.functions[by]["subsystem"] not in LIBRARIES: kept[a].append(by)
    count, rows = 0, []
    for a in sorted(kept):
        its = original.functions[a]
        if its["subsystem"] in (*LIBRARIES, "lua") or its["kind"] in ("fields", "create") or original.own_size(a) < 12: continue
        count += 1
        if original.ported(a): continue
        does = [f"0x{to:X}" + (f" ({where(original, to)})" if original.ported(to) else "") for to in dict.fromkeys(original.calls[a]) if original.functions[to]["subsystem"] not in LIBRARIES]
        rows.append((f"{a:08X}", f"{original.own_size(a)} bytes, kept by {', '.join(f'0x{by:X}' for by in dict.fromkeys(kept[a]))[:60]}; calls {', '.join(does)[:160] or 'nothing by its name'}"))
    return count, rows


def read_judged():
    if not JUDGED.exists(): return {}
    with open(JUDGED, encoding="utf-8", newline="") as file: return {(row["net"], row["key"]): row["word"] for row in csv.DictReader(file, delimiter="\t")}


def write_judged(judged):
    with open(JUDGED, "w", encoding="utf-8", newline="") as file:
        file.write("net\tkey\tword\n")
        file.writelines(f"{net}\t{key}\t{word}\n" for (net, key), word in sorted(judged.items(), key=lambda row: (NETS.index(row[0][0]), row[0][1])))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--net", choices=NETS, action="append")
    parser.add_argument("--all", action="store_true", help="show the judged rows as well, with their word")
    parser.add_argument("--root", type=Path, default=HERE, metavar="DIR")
    parser.add_argument("--judge", nargs="+", metavar=("WORD", "KEY"))
    given = parser.parse_args()
    path = os.environ.get("MSR_CODE_BIN")
    if not path or not os.path.exists(path): return print("MSR_CODE_BIN must name the game's code.bin", file=sys.stderr) or 2
    original, ours, judged, new = Original(given.root, Path(path).read_bytes()), Ours(given.root), read_judged(), 0
    for net in given.net or NETS:
        count, rows = globals()[net](original, ours)
        keys = {key for key, _ in rows}
        gone = {key for of, key in judged if of == net} - keys
        fresh = [row for row in rows if (net, row[0]) not in judged]
        print(f"{net}: {count} held against ours, {len(rows)} to look at, {len(fresh)} of them new; {len(gone)} judged ones are gone")
        for key, text in rows if given.all else fresh: print(f"  {key}  {text}" + (f"  [{judged[net, key]}]" if (net, key) in judged else ""))
        if given.judge:
            word, *those = given.judge
            for key in gone: del judged[net, key]
            judged.update({(net, key): word for key, _ in (rows if those else fresh) if not those or key in those})
        new += len(fresh)
    if given.judge: write_judged(judged)
    return int(new > 0 and not given.judge)


if __name__ == "__main__":
    sys.exit(main())
