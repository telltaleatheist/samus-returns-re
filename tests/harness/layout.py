"""Where each member of a game class is, on the 3DS and here.

The 3DS's side is written in the game's code, beside each member, and nowhere else:

    // vtable 0x006CC7A8
    class CTypedObject {
        int32_t m4;              // +0x04
        static CClass s_class;   // @ 0x007994B0
    };

The classes themselves are read by clang, from its own syntax tree, so what a class holds is what the compiler says it
holds; only the comments are read as text, from the lines the compiler names. This side is asked of the compiler that builds
the test, in a table that goes into the test's library. A member without its offset, an overlap, or a type the harness
can't lay out stops the test and names the line.

What is wrong here shows in our answers, so this file counts for no test by itself."""
import ctypes
import json
import os
import re
import subprocess

from harness import native, registry
from harness.native import ROOT


MOST_SLOTS = 2048          # in all the vtables of one class: the search for a further one goes no further


class Class:
    def __init__(self, row):
        self.name, self.line, self.vtable, self.size = row["name"], row["line"], row["vtable"], row["size"]
        self.bases, self.members = row["bases"], row["members"]   # [(name, 3DS offset)], [(name, 3DS offset, line)]
        self.further = {int(k): v for k, v in row["further"].items()}   # its bases' further vtables: {3DS offset: address}
        self.vtables = {}                  # every one of them, at last: {3DS offset: (address there, address here)}
        self.unkept = row["unkept"]        # [(3DS offset, bytes, whether the allocator)]: what the original has there and ours says it doesn't
        self.leaves = None                 # see _open
        self.native_size = self.native_vtable = None


class Plain:
    """What stands alone where a class could: a pointer in an array of them, a name's handle."""

    def __init__(self, name, kind, target=None):
        self.name, self.line, self.size, self.native_size = name, "", 4, 8
        self.vtable = self.native_vtable = None
        self.leaves = [("", 0, 0, kind, 4, 8, target)]


class Global:
    def __init__(self, row):
        self.name, self.address, self.line = row["name"], row["address"], row["line"]
        self.leaves = self.size = self.native = self.native_size = self.type = None   # type: the Class it is, if it is one


# --- reading the classes ---
def clang():
    """The clang that reads them: MSR_CLANG names it where the game is compiled by another compiler."""
    return os.environ.get("MSR_CLANG", "clang++")


class _Tree:
    """Clang's syntax tree of a test's glue and all it includes, of what lies in namespace msr."""

    def __init__(self, glue_file):
        command = [clang(), *(f for f in native.compiler()[1:] if not f.startswith("-f")), "-fsyntax-only", "-Xclang", "-ast-dump=json", "-Xclang", "-ast-dump-filter=msr", str(glue_file)]
        try:
            done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        except FileNotFoundError:
            raise registry.CannotRun(f"{clang()} isn't here: tests on the game's objects read its classes with clang (docs/testing.md)") from None
        if done.returncode:
            raise RuntimeError(f"the test's glue doesn't compile:\n{native.from_first_error(done.stderr)}")
        self._file = self._line = None
        self._texts, self.classes, self.globals = {}, {}, {}
        self._templates, self._claimed = set(), set()      # (file, first line, last line); (file, line) of what a class says it doesn't keep
        text, at, decoder = done.stdout, 0, json.JSONDecoder()
        while (at := text.find("{", at)) >= 0:
            node, at = decoder.raw_decode(text, at)
            self._walk(node, [])
        for row in self.classes.values():
            self._finish(row)
        self._check_unkept()

    def _check_unkept(self):
        """Every line that says what ours doesn't keep belongs to a class that was read, or to a template nothing here uses."""
        used = {(row["file"], row["at"], row["end"]) for row in self.classes.values()}
        unused = self._templates - used
        for file in sorted({row["file"] for row in self.classes.values()}):
            self._text(file, 1)
            for line, text in enumerate(self._texts[file], 1):
                if re.match(r"\s*// \+0x[0-9A-Fa-f]+ not kept\b", text) and (file, line) not in self._claimed and not any(f == file and a <= line <= b for f, a, b in unused):
                    raise RuntimeError(f"{file}:{line}: this belongs to no class that says where its members are")

    def _at(self, place):
        """(file, line) of a place in the tree, which names either only when it changes."""
        if "expansionLoc" in place:
            self._at(place["spellingLoc"])
            return self._at(place["expansionLoc"])
        self._file, self._line = place.get("file", self._file), place.get("line", self._line)
        return self._file, self._line

    def _text(self, file, line):
        if file not in self._texts:
            self._texts[file] = (ROOT / file).read_text().splitlines()
        lines = self._texts[file]
        return lines[line - 1] if 0 < line <= len(lines) else ""

    def _comment(self, place):
        return self._text(*place).partition("//")[2]

    def _walk(self, node, scope, owner=None):
        here = self._at(node["loc"]) if node.get("loc") else (self._file, self._line)
        begin = self._at(node["range"]["begin"]) if node.get("range", {}).get("begin") else here
        end = self._at(node["range"]["end"]) if node.get("range", {}).get("end") else here
        kind, name, inside, mine = node.get("kind"), node.get("name"), scope, owner
        if kind == "NamespaceDecl":
            inside = scope + [name] if name else scope
        elif kind in ("CXXRecordDecl", "ClassTemplateSpecializationDecl", "ClassTemplatePartialSpecializationDecl"):
            if name and kind == "ClassTemplateSpecializationDecl":
                given = [p for p in node.get("inner", []) if p.get("kind") == "TemplateArgument"]
                name += f"<{', '.join(str(p['value']) if 'value' in p else p.get('type', {}).get('qualType', '') for p in given)}>"
            inside, mine = scope + [name or ""], None
            if node.get("completeDefinition") and not node.get("isImplicit"):
                mine = {"name": "::".join(inside), "file": here[0], "line": f"{here[0]}:{here[1]}", "at": here[1], "begin": begin[1], "end": end[1], "fields": [],
                        "bases": [(b["type"].get("desugaredQualType") or b["type"]["qualType"], b.get("isVirtual", False)) for b in node.get("bases", [])],
                        "template": kind == "ClassTemplatePartialSpecializationDecl", "size": None}
                self.classes[mine["name"] if name and not mine["template"] else (*here, len(self.classes))] = mine
        elif kind == "ClassTemplateDecl":
            self._templates.add((here[0], here[1], end[1]))
            for part in node.get("inner", []):          # the pattern itself is no class; what is made from it is
                self._walk(part, scope) if part.get("kind") == "ClassTemplateSpecializationDecl" else self._pass(part)
            return
        elif kind == "FieldDecl" and owner is not None:
            owner["fields"].append((name, here, "a bit-field" if node.get("isBitfield") else "a reference" if node["type"]["qualType"].endswith("&") else None))
        elif kind == "VarDecl" and not node.get("constexpr"):
            address = re.search(r"@ 0x([0-9A-Fa-f]{8})\b", self._comment(here))
            if address:
                full = "::".join(scope + [name])
                self.globals[full] = {"name": full, "address": int(address[1], 16), "line": f"{here[0]}:{here[1]}"}
        elif kind in ("FunctionDecl", "CXXMethodDecl", "CXXConstructorDecl", "CXXDestructorDecl", "FunctionTemplateDecl"):
            return self._pass(node, inside_only=True)
        if kind == "VarDecl" and name == "k3dsSize" and owner is not None:
            size = re.search(r"k3dsSize\s*=\s*(0x[0-9A-Fa-f]+|\d+)\s*;", self._text(*here))
            if not size:
                raise RuntimeError(f"{here[0]}:{here[1]}: k3dsSize is a plain number on its own line")
            owner["size"] = int(size[1], 0)
        for part in node.get("inner", []):
            self._walk(part, inside, mine)

    def _pass(self, node, inside_only=False):
        """Goes through what holds nothing of ours, for the files and lines it names."""
        if not inside_only:
            if node.get("loc"):
                self._at(node["loc"])
            for end in ("begin", "end"):
                if node.get("range", {}).get(end):
                    self._at(node["range"][end])
        for part in node.get("inner", []):
            self._pass(part)

    def _placed(self, name):
        return self.classes.get(name.removeprefix("class ").removeprefix("struct "), {}).get("placed", False)

    def _finish(self, row):
        """The comments of a class: its vtable's, its bases' and its members'."""
        above, line = [], row["begin"]
        while self._text(row["file"], line - 1).lstrip().startswith("//"):
            line -= 1
            above.append(self._text(row["file"], line))
        vtable = re.search(r"\bvtable 0x([0-9A-Fa-f]{8})\b((?:, \+0x[0-9A-Fa-f]+ 0x[0-9A-Fa-f]{8}\b)*)", " ".join(reversed(above)))
        row["further"] = {int(at, 16): int(address, 16) for at, address in re.findall(r"\+0x(\w+) 0x(\w+)", vtable[2])} if vtable else {}
        row["vtable"] = int(vtable[1], 16) if vtable else None
        row["fields"] = [f for f in row["fields"] if not re.match(r" ours alone: \S", self._comment(f[1]))]
        offsets = [re.search(r"\+0x([0-9A-Fa-f]+)\b", self._comment(place)) for _, place, _ in row["fields"]]
        row["placed"] = bool(vtable or row["size"] is not None or any(offsets) or any(self._placed(base) for base, _ in row["bases"]))
        row["members"], row["unkept"] = [], []
        if not row["placed"]:
            return
        if row["template"]:
            raise RuntimeError(f"{row['line']}: {row['name']} is a special case of a template, which the harness can't lay out")
        used = {}
        for (name, place, odd), offset in zip(row["fields"], offsets):
            where = f"{place[0]}:{place[1]}"
            if odd or not name:
                raise RuntimeError(f"{where}: {row['name']} has {odd or 'a member without a name'}, which the harness can't lay out")
            if not offset:
                raise RuntimeError(f"{where}: {row['name']}::{name} has no 3DS offset beside it (// +0x..)")
            if place in used:
                raise RuntimeError(f"{where}: {used[place]} and {name} share a line and so an offset: one member to a line")
            used[place] = name
            row["members"].append((name, int(offset[1], 16), where))
        inner = [r for r in self.classes.values() if r["file"] == row["file"] and row["at"] <= r["at"] and r["end"] <= row["end"]
                 and (r["at"], r["end"]) != (row["at"], row["end"])]      # the same lines: another instance of its template
        for line in range(row["at"], row["end"] + 1):
            text = self._text(row["file"], line).strip()
            if text.startswith("//") and "not kept" in text and not any(r["at"] <= line <= r["end"] for r in inner):
                said = re.match(r"// \+0x([0-9A-Fa-f]+) not kept, (\d+) bytes?(, the allocator)?: \S", text)
                if not said:
                    raise RuntimeError(f"{row['file']}:{line}: what ours doesn't keep is said as `// +0x08 not kept, 4 bytes: why`")
                self._claimed.add((row["file"], line))
                row["unkept"].append((int(said[1], 16), int(said[2]), bool(said[3])))
        if len(row["bases"]) > 1:
            head, line = "", row["at"]
            while "{" not in head:
                text = self._text(row["file"], line)
                head, line = head + text.partition("//")[0] + "".join(re.findall(r"//.*?(\+0x[0-9A-Fa-f]+)", text)) + "\n", line + 1
            places = re.findall(r"\+0x([0-9A-Fa-f]+)", head)
            if len(places) != len(row["bases"]):
                raise RuntimeError(f"{row['line']}: {row['name']} has {len(row['bases'])} bases: each goes on a line of its own with its 3DS offset beside it")
        else:
            places = ["0"] * len(row["bases"])
        if any(virtual for _, virtual in row["bases"]):
            raise RuntimeError(f"{row['line']}: {row['name']} has a virtual base, which the harness can't lay out")
        row["bases"] = [(name, int(place, 16)) for (name, _), place in zip(row["bases"], places)]


def _read(glue_file, folder):
    """The rows of _Tree, kept in the test's build folder until a file they came from changes."""
    record = folder / "classes.json"
    try:
        was = json.loads(record.read_text())
        if was["stamp"] == native.stamp([clang()], [__file__, *was["files"]]):
            return was["classes"], was["globals"]
    except (OSError, ValueError, KeyError):
        pass
    tree = _Tree(glue_file)
    done = subprocess.run([*native.compiler(), "-MM", str(glue_file)], cwd=ROOT, capture_output=True, text=True)
    files = done.stdout.replace("\\\n", " ").split(": ", 1)[1].split()
    classes = [{k: row[k] for k in ("name", "line", "vtable", "size", "bases", "members", "unkept", "further")} for row in tree.classes.values() if row["placed"]]
    record.write_text(json.dumps({"stamp": native.stamp([clang()], [__file__, *files]), "files": files, "classes": classes, "globals": list(tree.globals.values())}))
    return classes, list(tree.globals.values())


# --- both sides ---
class Layouts:
    """The classes and globals that a test's glue can see and that say where they are on the 3DS."""

    def __init__(self, name, glue):
        folder = native.BUILD / name
        folder.mkdir(parents=True, exist_ok=True)
        file = folder / "classes.cpp"
        if not file.exists() or file.read_text() != glue:
            file.write_text(glue)
        classes, variables = _read(file.relative_to(ROOT), folder)
        self.classes = {row["name"]: Class(row) for row in classes}
        self.globals = {row["name"]: Global(row) for row in variables}
        self._order = list(self.classes.values())
        for c in self._order:
            c.bases = [(self._base(c, base), there) for base, there in c.bases]

    def _base(self, c, name):
        found = self.classes.get(name.removeprefix("class ").removeprefix("struct "))
        if not found:
            raise RuntimeError(f"{c.line}: {c.name}'s base {name} says nothing of where it is on the 3DS: its members' offsets, its vtable or a k3dsSize")
        return found

    @staticmethod
    def _named(kind, name, rows):
        found = [r for r in rows.values() if r.name == name or r.name.endswith("::" + name)]
        if len(found) != 1:
            raise RuntimeError(f"{len(found) or 'no'} {kind} called {name} with 3DS places beside them are in what the test's glue includes (in namespace msr)")
        return found[0]

    def find(self, name):
        return self._named("classes", name, self.classes)

    def find_global(self, name):
        return self._named("globals", name, self.globals)

    def table(self):
        """C++ that tells Python, from inside the library, what the compiler made of every class and global."""
        lines = [TABLE]
        for i, c in enumerate(self._order):
            lines.append(f"template <> inline constexpr int harness_id<::{c.name}> = {i};")
        lines.append("static const HarnessClass harness_class_list[] = {")
        lines += [f"    {{sizeof(::{c.name}), std::is_polymorphic_v<::{c.name}>}}," for c in self._order]
        lines += ["    {}};", "static const uint32_t harness_base_list[] = {"]
        lines += [f"    harness_base<::{c.name}, ::{base.name}>()," for c in self._order for base, _ in c.bases]
        lines += ["    0};", "static const HarnessMember harness_member_list[] = {"]
        lines += [f"    harness_member<decltype(::{c.name}::{name})>(__builtin_offsetof(::{c.name}, {name}))," for c in self._order for name, _, _ in c.members]
        lines += ["    {}};", "static const HarnessGlobal harness_global_list[] = {"]
        lines += [f"    {{harness_member<decltype(::{g.name})>(0), &::{g.name}}}," for g in self.globals.values()]
        lines += ["    {}};"]
        # The vtable of a class of the test's own, whose virtual functions are all inline, is no symbol of the library: it is
        # read from an object.
        lines += [f'extern "C" const void* harness_vtable_{i}() {{ return harness_vtable<::{c.name}>(); }}' for i, c in enumerate(self._order) if "/classes.cpp:" in c.line]
        return "\n".join(lines + [*(f'extern "C" const void* harness_{what}() {{ return harness_{one}_list; }}' for what, one in
                                                 (("classes", "class"), ("bases", "base"), ("members", "member"), ("globals", "global"))), ""])

    def load(self, path):
        """Fills in this machine's side from the library the table was built into."""
        library = ctypes.CDLL(str(path))

        def rows(what, kind):
            function = getattr(library, f"harness_{what}")
            function.restype = ctypes.POINTER(kind)
            return iter(function())
        members, bases, raw = rows("members", _Member), rows("bases", ctypes.c_uint32), {}
        for i, (c, row) in enumerate(zip(self._order, rows("classes", _Class))):
            c.native_size, c.polymorphic = row.size, row.polymorphic
            symbol = "_ZTVN" + "".join(f"{len(part)}{part}" for part in c.name.split("::")) + "E"
            if c.polymorphic and "/classes.cpp:" in c.line:
                function = getattr(library, f"harness_vtable_{i}")
                function.restype = ctypes.c_void_p
                c.native_vtable = function()
            elif c.polymorphic:
                try:
                    c.native_vtable = ctypes.addressof(ctypes.c_char.in_dll(library, symbol)) + 16
                except ValueError:
                    pass          # its source isn't in the library; whoever needs it says so
        for c in self._order:
            c.bases = [(base, there, next(bases)) for base, there in c.bases]
        for c in self._order:
            raw[c.name] = [(name, there, line, _Member.from_buffer_copy(next(members))) for name, there, line in c.members]
        for c in self._order:
            self._open(c, raw)
        for g, row in zip(self.globals.values(), rows("globals", _Global)):
            g.native, g.leaves, g.native_size = row.address, [], row.member.size * row.member.count
            g.size = self._leaves(g.name, "", 0, g.line, row.member, raw, g.leaves)
            if row.member.kind == b"c":
                g.type = self._order[row.member.target]

    def _open(self, c, raw):
        """A class's leaves, those of its bases and of the classes and arrays in it included: (name, 3DS offset, offset here,
        kind, size there, size here, the class a pointer points to; a vtable's: whose, and where in it). Of kind "-": bytes only the original has, and may use."""
        if c.leaves is not None:
            return
        if c.name == "msr::StringId":      # by itself, as in a list of names
            c.leaves, c.size = [("", 0, 0, "n", 4, 8, None)], 4
            return
        c.leaves, parts = [], []           # parts: (3DS offset, end, what), to find overlaps
        for base, there, here in c.bases:
            self._open(base, raw)
            if c.polymorphic and not base.polymorphic and there == 0:
                raise RuntimeError(f"{c.line}: {c.name} has virtual functions and its base {base.name} at +0x0 has none")
            for name, at, native, kind, *rest, of in base.leaves:      # a base's own vtables give way to this class's
                c.leaves.append((name, at + there, native + here, kind, *rest, (c, at + there) if kind == "vtable" and of[0] is base else of))
            parts.append((there, there + max((at + size for _, at, _, _, size, _, _ in base.leaves), default=0), base.name))
        if c.polymorphic and not any(leaf[3] == "vtable" for leaf in c.leaves):
            c.leaves.insert(0, ("vtable", 0, 0, "vtable", 4, 8, (c, 0)))
            parts.append((0, 4, "its vtable"))
        for _, there, here, kind, *_ in c.leaves:
            if kind == "vtable" and there not in c.vtables:
                c.vtables[there] = c.further.get(there) if there else c.vtable, _vtable_at(c, here)
        for there in c.further.keys() - c.vtables.keys():
            raise RuntimeError(f"{c.line}: {c.name} has no base with virtual functions at +0x{there:X}, where a vtable is said to be")
        for name, there, line, member in raw[c.name]:
            size = self._leaves(f"{c.name}::{name}", name, there, line, member, raw, c.leaves)
            parts.append((there, there + size, name))
        for there, size, allocator in c.unkept:
            c.leaves.append((f"what isn't kept at +0x{there:X}", there, 0, "-", size, 0, allocator))
            parts.append((there, there + size, "what isn't kept"))
        parts.sort()
        for (_, end, before), (there, _, name) in zip(parts, parts[1:]):
            if there < end:
                raise RuntimeError(f"{c.line}: in {c.name}, {name} at +0x{there:X} overlaps {before}, which ends at +0x{end:X}")
        end = parts[-1][1] if parts else 0
        if c.size is None:
            widest = max((size for _, _, _, kind, size, _, _ in c.leaves if kind != "-"), default=1)
            c.size = max(-(-end // widest) * widest, 1)
        elif end > c.size:
            raise RuntimeError(f"{c.line}: {c.name}'s members end at +0x{end:X}, past its k3dsSize 0x{c.size:X}")

    def _leaves(self, what, name, there, line, member, raw, out):
        """Adds a member's leaves to `out`; returns the bytes it takes on the 3DS."""
        kind, here, stride = member.kind.decode(), member.offset, member.size
        inner = self._order[member.target] if member.target >= 0 else None
        if kind == "?" or kind == "c" and inner is None:
            raise RuntimeError(f"{line}: {what} is of a type the harness can't lay out: a class that says nothing of where its members are, or no plain value")
        if kind == "c":
            self._open(inner, raw)
        if kind in "PT":               # a pointer to pointers
            inner, kind = Plain("pointers", kind.lower(), inner), "p"
        size = 4 if kind in "ptn" else inner.size if kind == "c" else stride
        if there % (size if kind != "c" else max((s for _, _, _, k, s, _, _ in inner.leaves if k != "-"), default=1)):
            raise RuntimeError(f"{line}: {what} at +0x{there:X} isn't aligned as the 3DS would have it")
        for i in range(member.count):
            label = f"{name}[{i}]" if member.count > 1 else name
            if kind == "c":
                out += [(".".join(filter(None, (label, n))), there + i * size + t, here + i * stride + h, *rest) for n, t, h, *rest in inner.leaves]
            else:
                out.append((label, there + i * size, here + i * stride, kind, size, stride, inner))
        return size * member.count


def _vtable_at(c, here):
    """The vtable of a class's part at `here`: a class's vtables lie one after another, each after the offset back to the
    object, negative but for the first, and the pointer to the class's type information. No word among them is 0 but that
    first offset, so a 0 is their end."""
    if not here or not c.native_vtable:
        return c.native_vtable
    words = ctypes.cast(c.native_vtable - 16, ctypes.POINTER(ctypes.c_int64))
    for i in range(1, MOST_SLOTS):
        if words[i] == -here and words[i + 1] == words[1]:
            return c.native_vtable + 8 * i
        if words[i] == 0:
            break
    raise RuntimeError(f"{c.line}: {c.name}'s vtable for its part {here} bytes in isn't after its first, where this compiler should have put it")


class _Member(ctypes.Structure):
    _fields_ = [("offset", ctypes.c_uint32), ("count", ctypes.c_uint32), ("size", ctypes.c_uint32), ("kind", ctypes.c_char), ("target", ctypes.c_int32)]


class _Class(ctypes.Structure):
    _fields_ = [("size", ctypes.c_uint32), ("polymorphic", ctypes.c_bool)]


class _Global(ctypes.Structure):
    _fields_ = [("member", _Member), ("address", ctypes.c_void_p)]


TABLE = """
#include <cstddef>
#include <cstdint>
#include <type_traits>
struct HarnessMember { uint32_t offset, count, size; char kind; int32_t target; };
struct HarnessClass { uint32_t size; bool polymorphic; };
struct HarnessGlobal { HarnessMember member; const volatile void* address; };
namespace msr { class StringId; }
template <class T> inline constexpr int harness_id = -1;
template <class D, class B> uint32_t harness_base() {
    D* const at = reinterpret_cast<D*>(uintptr_t{4096});
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(static_cast<B*>(at)) - 4096);
}
template <class T> const void* harness_vtable() {
    if constexpr (std::is_polymorphic_v<T> && std::is_default_constructible_v<T>) {
        static T object;
        return *reinterpret_cast<const void* const volatile*>(&object);
    }
    return nullptr;
}
// The kinds: f float or double, b bool, i integer or enum, p pointer to data, t pointer to text, P and T pointer to such pointers,
// n a name's handle, c class.
template <class M> constexpr HarnessMember harness_member(size_t offset) {
    using E = std::remove_cv_t<std::remove_all_extents_t<M>>;
    using P = std::remove_cv_t<std::remove_pointer_t<E>>;
    using Q = std::remove_cv_t<std::remove_pointer_t<P>>;
    constexpr char kind = std::is_same_v<E, msr::StringId> ? 'n' : std::is_pointer_v<E> && std::is_pointer_v<P>
                              ? (std::is_same_v<Q, char> ? 'T' : std::is_function_v<Q> || std::is_pointer_v<Q> ? '?' : 'P') : std::is_same_v<E, float> || std::is_same_v<E, double> ? 'f' : std::is_same_v<E, bool> ? 'b'
                          : std::is_integral_v<E> || std::is_enum_v<E> ? 'i'
                          : std::is_pointer_v<E> && std::is_same_v<P, char> ? 't'
                          : std::is_pointer_v<E> && !std::is_function_v<P> ? 'p' : std::is_class_v<E> ? 'c' : '?';
    return {static_cast<uint32_t>(offset), static_cast<uint32_t>(sizeof(M) / sizeof(E)), static_cast<uint32_t>(sizeof(E)), kind, harness_id<std::conditional_t<std::is_pointer_v<P>, Q, P>>};
}
"""
