#!/usr/bin/env python3
"""Every class we registered against the original's registrations, read from code.bin by running them (tools/reflection.py).

    MSR_CODE_BIN=/path/to/code.bin MSR_PROGRAM=build/registrations_probe python3 tests/reflection/registrations.py [--missing]

Fails when a class or a field differs, and when a class in src/ is missing from the list in classes.cpp or out of order.
Classes nobody ported yet are counted; --missing names them. Says where a constructor leaves something other than the
default: that is no fault, but it can matter in play.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools")]

import reflection  # noqa: E402
from harness import native  # noqa: E402
from harness.layout import Layouts  # noqa: E402

LIST = "src/game/reflection/classes.cpp"
UNKNOWN = "no such name"
CURRENT_SCENES = 0x0076F314
faults, untried = [], []


def fault(text):
    faults.append(text)


def plain(name):
    return name.removeprefix("m_")


def source_classes():
    """The record of every class in src/, by the address beside it: every `static CClass s_class;` in a header."""
    found = {}
    for file in sorted((ROOT / "src").rglob("*.h")):
        for number, line in enumerate(file.read_text().splitlines(), 1):
            if re.search(r"\bstatic\s+CClass\s+s_class\b", line):
                where = f"{file.relative_to(ROOT)}:{number}"
                address = re.search(r"@ 0x([0-9A-Fa-f]{8})\b", line)
                if address:
                    found[int(address[1], 16)] = where
                else:
                    fault(f"{where}: s_class has no address beside it (// @ 0x...)")
    return found


class Seen(Layouts):
    """A class with members that have no one place on the 3DS (a standard string or vector) keeps its record, vtable, k3dsSize
    and the offsets of its other members. One that registers such a member fails where its fields are compared."""

    def _open(self, c, raw):
        try:
            super()._open(c, raw)
        except RuntimeError:
            c.leaves, c.size = [(*leaf[:1], leaf[1] + there, leaf[2] + here, *leaf[3:]) for base, there, here in c.bases for leaf in base.leaves or []], c.size or 0
            for name, there, line, member in raw[c.name]:
                try:
                    self._leaves(f"{c.name}::{name}", name, there, line, member, raw, c.leaves)
                except RuntimeError:
                    pass


def layouts():
    """Where the members are, on the 3DS and here, of every class the list's headers bring."""
    glue = "\n".join(re.findall(r'^#include ".*"$', (ROOT / LIST).read_text(), re.M)) + "\n"
    known = Seen("registrations", glue)
    records = {g.address: g for g in known.globals.values()}
    known.globals = {}                       # their addresses here would need the whole game linked in
    known.load(native.library("registrations", [], glue, known.table()))
    return known, records


class Program:
    def __init__(self):
        self.run = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.rows = {"class": [], "field": [], "function": [], "wrong": [], "after": [], "tunable": []}
        for line in self.run.stdout:
            kind, *rest = line.rstrip("\n").split("\t")
            if kind == "end":
                return
            self.rows[kind].append(rest)
        sys.exit("our program stopped before its end")

    def stores(self, name, field, text):
        self.run.stdin.write(f"{name}\t{field}\t{text}\n")
        self.run.stdin.flush()
        answer = self.run.stdout.readline().strip()
        if not answer:
            sys.exit(f"our program stopped at {name}.{field}")
        return None if answer == "-" else int(answer, 16)


def their_default(f):
    if f["kind"] == reflection.READ_ONLY:
        return None
    return f["default"] if f["type"] == "s" else f["default_bits"]


def check_choices(reader, program, name, f):
    """Each name the original's setter knows, one it doesn't, and null: the number that ends up in the object."""
    m = reader.machine
    for text in [*(v.rpartition(":")[0] for v in f["values"].split(" ")), UNKNOWN, None]:
        raw = (text or "").encode() + b"\0"
        at = m.allocate(len(raw)) if text is not None else 0
        if at:
            m.uc.mem_write(at, raw)
        finished, reads, _ = reader.probe(f["setter"], (at,), fill={f["offset"]: b"\x55"})
        theirs = m.uc.mem_read(reader.object + f["offset"], 1)[0] if finished else None
        if theirs is None and text is None:
            theirs = 0x55                    # it crashes on null; ours leaves the field: FIX (A) in docs/fixes.md
        ours = program.stores(name, plain(f["name"]), "(null)" if text is None else text)
        if ours is None:
            untried.append(f"{name}.{f['name']}")
            return
        if ours != theirs:
            fault(f"{name}.{f['name']}: {text!r} stores {ours}, the original's stores {theirs}")


def original_defaults(reader, names):
    """What 0x1337E8 (set_defaults), or a node's own, leaves in an object of each class, its tables built by 0x13CACC."""
    m = reader.machine
    m.restore(reader.after_init)
    left = {}
    for c in reversed(reader.classes):
        if c["name"] in names and not m.run(0x0013CACC, (c["record"],)):
            fault(f"{c['name']}: the original's tables weren't built: {m.fault}")
    game = m.allocate(0x1C00)                  # nothing runs: the credits' colors look for a running "CREDITS", and nobody hears of Samus's life
    m.uc.mem_write(game, bytes(0x1C00))
    m.put(CURRENT_SCENES, game)
    nobody = m.allocate(0x1C8)
    m.uc.mem_write(nobody, bytes(0x1C8))
    for c in reader.classes:
        if c["name"] not in names or not c["vtable"]:
            continue
        line = [a["name"] for a in reader.ancestors(c)]
        fields = [f for f in reader.fields if f["class"] in line]
        at = c["instance"]                     # a tunable's one object, as its constructor left it
        if not at:
            size = max(c["size"] or 0, 0x400)
            at = m.allocate(size)
            through = any(f["offset"] is None and f["getter"] for f in fields)   # a value that asks other objects: none is there
            m.uc.mem_write(at, (b"\0" if through else b"\xA5") * size)
            m.put(at, c["vtable"])
            if "CComponent" in line:           # a part, of an entity without others
                m.put(at + 8, nobody)
        for f in fields:                       # setting a text or an id lets go of the old one, so that has to be valid
            if f["offset"] is None or f["kind"] == reflection.READ_ONLY:     # set_defaults doesn't write these
                continue
            if text_object(f):
                m.uc.mem_write(at + f["offset"], bytes(0x14))
            elif id_object(f):
                m.put(at + f["offset"], m.pool + 4)
            else:                              # so that a field nobody writes shows
                m.uc.mem_write(at + f["offset"], b"\xA5" * {"v": 12, "b": 1, "s": 1}.get(f["type"], 4))
        if c["name"] == "CPlayerLifeComponent":     # it keeps a life that is as good as the new one: the -1 of its constructor
            m.put(at + 0x38, 0xBF800000)
        if c["name"] == "CSpecialEnergyComponent":  # none, as the -1 of its constructor becomes: to change it asks for her reserve tank
            m.put(at + 0x34, 0)
        if not m.run(c["defaults_fn"] if "CBehavior" in line or c["name"] in ("CCharClassGunzooAIComponent", "CCharClassBabyHatchlingAIComponent") else 0x001337E8, (at,)):   # a node of a behavior tree may write more, and so does a gunzoo's settings class
            fault(f"{c['name']}: the original's set_defaults didn't finish: {m.fault}")
            continue
        for f in fields:
            if f["kind"] == reflection.READ_ONLY and f["offset"] is not None:
                continue
            if "getter converts" in (f["note"] or "") and f["type"] == "f":
                m.run(f["getter"], (at,))
                left[c["name"], plain(f["name"])] = f"{m.uc.reg_read(m.arm.UC_ARM_REG_S0):08X}"
            elif f["offset"] is None or f["kind"] == reflection.PROPERTY and f["type"] == "i" or nameless(m, at, f):   # some getters convert
                m.run(f["getter"], (at,))
                left[c["name"], plain(f["name"])] = (in_registers(m) if f["kind"] == reflection.PROPERTY_REF else value_left(m, m.reg(0), f) if f["type"] == "v" else
                                                     f'"{m.text(m.reg(0)) or ""}"' if f["type"] == "s" else
                                                     f"{m.reg(0):0{8 if f['type'] == 'i' else 2}X}")
            else:
                left[c["name"], plain(f["name"])] = value_left(m, at + f["offset"], f)
    return left


def text_object(f):
    return f["type"] == "s" and (f["kind"] == reflection.MEMBER or "held as a string object" in (f["note"] or ""))


def id_object(f):
    return f["kind"] == reflection.STRING_ID or "held as a string id" in (f["note"] or "")


def nameless(m, at, f):
    """An enum's number that has no name: its getter says something for it."""
    return f.get("values") and f["getter"] and not any(v.endswith(f":{m.uc.mem_read(at + f['offset'], 1)[0]}") for v in f["values"].split(" "))


def in_registers(m):
    return " ".join(f"{m.uc.reg_read(m.arm.UC_ARM_REG_S0 + i):08X}" for i in range(3))


def value_left(m, at, f):
    if f.get("values"):
        number = m.uc.mem_read(at, 1)[0]
        return next((f'"{v.rpartition(":")[0]}"' for v in f["values"].split(" ") if v.endswith(f":{number}")), number)
    if f["type"] == "s":
        text = m.get(at)                                           # a string object's text, or an id's entry
        return f'"{m.text(m.get(text) if id_object(f) else text) or ""}"'
    if f["type"] == "b":
        return f"{m.uc.mem_read(at, 1)[0]:02X}"
    return " ".join(f"{m.get(at + 4 * i):08X}" for i in range(3 if f["type"] == "v" else 1))


def main():
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.read()
    program, (places, records) = Program(), layouts()
    theirs = {c["name"]: c for c in reader.classes}
    order = {c["name"]: i for i, c in enumerate(reader.classes)}
    fields, functions = {}, {}
    for f in reader.fields:
        fields.setdefault(f["class"], []).append(f)
    for f in reader.functions:
        functions.setdefault(f["class"], []).append(f)

    listed = [row[0] for row in program.rows["class"]]
    for a, b in zip(listed, listed[1:]):
        if a in order and b in order and order[a] >= order[b]:
            fault(f"{LIST}: {b} comes before {a} in the original's order")
    by_record = {c["record"]: c["name"] for c in reader.classes}
    for record, where in source_classes().items():
        if record not in by_record:
            fault(f"{where}: no class has its record at 0x{record:08X}")
        elif by_record[record] not in listed:
            fault(f"{where}: {by_record[record]} isn't in the list in {LIST}")

    ours_of, functions_of = {}, {}
    for name, *rest in program.rows["field"]:
        ours_of.setdefault(name, []).append(rest)
    for name, *rest in program.rows["function"]:
        functions_of.setdefault(name, []).append(rest)
    count, differs = 0, []
    for name, parent, makes in program.rows["class"]:
        c = theirs.get(name)
        if not c:
            fault(f"{name}: the original has no such class")
            continue
        line = [a for a in reader.ancestors(c)]
        layout = places.find(name)
        record = next((a for a, g in records.items() if g.name == f"{layout.name}::s_class"), None)
        expected = [("parent", parent, c["parent"]), ("record", record, c["record"]), ("vtable", layout.vtable, c["vtable"] or None),
                    ("object made", makes, "abstract" if not c["create"] else "null" if c["parent"] == "CTunable" else "object")]
        if c["size"]:
            expected.append(("size", layout.size, c["size"]))
        for what, ours, original in expected:
            if ours != original:
                fault(f"{name}: its {what} is {ours}, the original's {original}")
        wanted = [(a["name"], f) for a in line for f in fields.get(a["name"], [])]
        got = ours_of.get(name, [])
        for missing in [f["name"] for _, f in wanted if plain(f["name"]) not in [g[0] for g in got]]:
            fault(f"{name}: the field {missing} is missing")
        for extra in [g[0] for g in got if g[0] not in [plain(f["name"]) for _, f in wanted]]:
            fault(f"{name}: the original has no field {extra}")
        if [g[0] for g in got] != [plain(f["name"]) for _, f in wanted]:
            fault(f"{name}: its fields aren't in the original's order")
            continue
        for (owner, f), (field, kind, letter, default, native_at, constructed) in zip(wanted, got):
            count += 1
            for what, ours, original in (("kind", int(kind), f["kind"]), ("type", letter, f["type"]),
                                         ("default", default if their_default(f) is not None else None, their_default(f))):
                if ours != original:
                    fault(f"{name}.{f['name']}: its {what} is {ours}, the original's {original}")
            at = next((there for _, there, here, *_ in layout.leaves if here == int(native_at)), None)
            if int(native_at) >= 0 and f["offset"] is not None and at != f["offset"]:
                fault(f"{name}.{f['name']}: it is at +0x{at or 0:X}, the original's at +0x{f['offset']:X}")
            if f.get("values") and owner == name:
                check_choices(reader, program, name, f)
            if constructed != "-" and constructed != default:
                differs.append(f"{name}.{field}: " + ("not written" if constructed == "unset" else constructed) +
                               f", then the default {default}")
        seen, wanted = set(), []
        for a in line:
            for f in functions.get(a["name"], []):
                if f["name"] not in seen:
                    seen.add(f["name"])
                    wanted.append([f["name"], f["signature"]])
        if functions_of.get(name, []) != wanted:
            fault(f"{name}: its functions are {functions_of.get(name, [])}, the original's {wanted}")
    left = original_defaults(reader, listed)
    # what nothing but the constructor writes: set_defaults leaves these as they are
    untold = {(a, plain(f["name"])) for a in listed for b in reader.ancestors(theirs[a]) for f in fields.get(b["name"], [])
              if f["kind"] == reflection.READ_ONLY and f["offset"] is not None}
    for name, field, ours in program.rows["after"]:
        if ours != left.get((name, field), ours if (name, field) in untold else None):
            fault(f"{name}.{field}: set_defaults leaves {ours}, the original's {left.get((name, field))}")
    for row in program.rows["wrong"]:
        fault(" ".join(row))
    paths = {name: path for name, path in program.rows["tunable"]}
    for name in listed:
        c = theirs.get(name, {})
        if c.get("tunable_path") and paths.get(name) != c["tunable_path"]:
            fault(f"{name}: its path is {paths.get(name)}, the original's {c['tunable_path']}")
        if c.get("instance"):
            own = next((a for a, g in records.items() if g.name.endswith(f"::{name}::s_tunable")), None)
            if own != c["instance"]:
                fault(f"{name}: s_tunable's address isn't 0x{c['instance']:08X}")

    for text in differs:
        print("constructor:", text)
    for text in untried:
        print("names not tried, no ported class that has it can be made:", text)
    if "--missing" in sys.argv:
        for c in reader.classes:
            if c["name"] not in listed:
                print(f"not ported: {c['name']}: {c['create_kind'] or 'abstract'}" + (f" ({c['work']})" if c["work"] else ""))
    for text in faults:
        print("FAIL:", text)
    print(f"{len(listed)} of {len(theirs)} classes registered, {count} fields and "
          f"{len(program.rows['after'])} defaults written compared, "
          f"{len(differs)} that the constructor leaves otherwise, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
