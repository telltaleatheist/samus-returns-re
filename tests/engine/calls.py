"""What a function calls that isn't ported: replaced on both sides by a note of the call and its arguments, and an answer the
case gives. The notes of the two sides are compared, so the order of the calls is.

    calls = {0x00126DE4: ("void step_menus(float)", "s0"), 0x00126AEC: ("bool menus_hide_pause_text()", "")}
    ... additions=[Calls(calls)] ... Case(..., answers={"menus_hide_pause_text": [1]})

Each row makes the C++ function of ours and says where the original's arguments are: a register, "r1:string" for the text of
a String, "r1:text" for a C string. "r1=5" is what the original must pass and ours has no argument for. None in place of the
declaration: nothing is noted, and 0 comes back. A function in place of the pair does as it likes with the Calls, and gives
what goes to r0, or Calls.RUN to let the original go on into it.

An answer is a number, a float's bits for a float; the last one repeats, and without any it is 0.
during={"IngameMode::leave": "CREDITS"}: in that call, the mode of that name is asked for."""
import ctypes
import inspect
import re
import zlib

from harness import registry
from harness.additions import Addition
from harness.memory import NO_NAME

PAGE, PAGE_SIZE = 0x07600000, 0x20000     # what a test puts beside the case's memory; functions at its start
ASK_FOR_MODE = 0x0012F7C8
EMPTY_ID = 0x00708230                      # the program's own empty id, made by its static constructors

SUPPORT = r"""
#include <bit>
#include <cinttypes>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "game/base/string.h"
namespace {
char calls_notes[1 << 16];
size_t calls_length;
const char* calls_given;   // a line for each: the name, then the answers
struct { char name[64]; unsigned times; } calls_asked[128];
[[maybe_unused]] void note(const char* form, ...) {
    va_list arguments;
    va_start(arguments, form);
    calls_length += std::vsnprintf(calls_notes + calls_length, sizeof calls_notes - calls_length - 1, form, arguments);
    va_end(arguments);
    calls_notes[calls_length++] = '\n';
    calls_notes[calls_length] = 0;
}
const char* calls_line(const char* name) {
    const size_t length = std::strlen(name);
    for (const char* line = calls_given; line && *line; line = std::strchr(line, '\n') + 1)
        if (!std::strncmp(line, name, length) && line[length] == ' ') return line + length + 1;
    return nullptr;
}
[[maybe_unused]] uint32_t given(const char* name) {
    const char* line = calls_line(name);
    if (!line) return 0;
    auto* row = calls_asked;
    while (row->name[0] && std::strcmp(row->name, name)) ++row;
    std::snprintf(row->name, sizeof row->name, "%s", name);
    char* next;
    uint32_t value = std::strtoul(line, &next, 16);
    for (unsigned i = row->times++; i && *next == ' '; --i) value = std::strtoul(next, &next, 16);
    return value;
}
[[maybe_unused]] uint32_t shown(float x) { return std::bit_cast<uint32_t>(x); }
[[maybe_unused]] uint32_t shown(uint32_t x) { return x; }
[[maybe_unused]] uint32_t shown(int32_t x) { return uint32_t(x); }
[[maybe_unused]] uint32_t shown(bool x) { return x; }
[[maybe_unused]] const char* shown(const msr::String& x) { return x.c_str(); }
}  // namespace
void calls_during(const char* text);   // the test's own, for what a case has done in a call
static void calls_done(const char* name) {
    char key[80];
    std::snprintf(key, sizeof key, "during.%s", name);
    if (const char* line = calls_line(key)) {
        char text[64];
        std::snprintf(text, sizeof text, "%.*s", int(std::strcspn(line, "\n")), line);
        calls_during(text);
    }
}
extern "C" void calls_start(const char* answers) {
    calls_given = answers;
    calls_length = 0;
    calls_notes[0] = 0;
    std::memset(calls_asked, 0, sizeof calls_asked);
}
extern "C" const char* calls_read() { return calls_notes; }
"""
FORMS = {"float": "%08X", "bool": "%08X", "unsigned": "%08X", "int32_t": "%08X", "const String&": "%s"}


def definition(declaration):
    """C++ for one row's function."""
    returns, name, types, const = re.fullmatch(r"(\w+) ([\w:]+)\((.*?)\)( const)?", declaration).groups()
    types = [t.strip() for t in types.split(",")] if types else []
    parameters = ", ".join(f"{t} a{i}" for i, t in enumerate(types))
    note = f'note("{" ".join([name, *(FORMS[t] for t in types)])}"{"".join(f", shown(a{i})" for i in range(len(types)))});'
    value = {"void": "", "bool": f' return given("{name}") != 0;',
             "float": f' return std::bit_cast<float>(given("{name}"));'}[returns]
    return f'{returns} {name}({parameters}){const or ""} {{ {note} calls_done("{name}");{value} }}'


class Calls(Addition):
    RUN = object()

    def __init__(self, calls, at=None, before=None, after=None):
        """before, after: called with this and the case as the original's function, at `at`, begins and when it is back.
        definitions: the C++ of ours, for the test's glue to hold after what it includes."""
        self.calls, self.at, self.before, self.after = calls, at, before, after
        self.seen, self._key = set(), None
        rows = [row[0] for row in calls.values() if isinstance(row, tuple) and row[0]]
        self.glue = SUPPORT
        self.definitions = "namespace msr::game {\n" + "\n".join(definition(row) for row in dict.fromkeys(rows)) + "\n}\n"

    def key(self, case):
        if self._key is None:              # what a function in place of a pair does is in its file
            files = {inspect.getsourcefile(f) for f in (*self.calls.values(), self.before, self.after) if callable(f)}
            rows = sorted((a, row) for a, row in self.calls.items() if isinstance(row, tuple))
            self._key = rows, sorted(registry.python_text(f) for f in files)
        return self._key

    # --- ours ---
    def before_ours(self, library, case):
        lines = [f"{name} {' '.join(f'{v:X}' for v in values)}\n" for name, values in case.given.get("answers", {}).items()]
        lines += [f"during.{name} {text}\n" for name, text in case.given.get("during", {}).items()]
        self._answers = ctypes.create_string_buffer("".join(lines).encode())
        library.calls_start(self._answers)

    def after_ours(self, library, case):
        library.calls_read.restype = ctypes.c_char_p
        return library.calls_read().decode("latin-1").splitlines()

    # --- the original ---
    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        self._arm, self.uc = arm, original.uc
        uc = self.uc
        uc.mem_map(PAGE, PAGE_SIZE)
        uc.mem_write(PAGE, (0xE12FFF1E).to_bytes(4, "little") * 0x400)
        self.write(EMPTY_ID, NO_NAME)
        for address in self.calls:
            uc.hook_add(unicorn.UC_HOOK_CODE, self._called, begin=address, end=address)
        if self.before:                    # the case's memory is only there once the call has begun
            uc.hook_add(unicorn.UC_HOOK_CODE, self._begin, begin=self.at, end=self.at)

    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False
        self.object = case.memory._of[case.arguments[0]].there

    def _begin(self, _uc, _address, _size, _data):
        if not self._ready:
            self._ready = True
            self.before(self, self.case)

    def read_original(self, original, case, value, after):
        if self.after:
            self.after(self, case)
        return value, after

    def after_original(self, original, case):
        if case.given.get("last") and self.calls.keys() - self.seen:
            raise RuntimeError("the original never called " + ", ".join(f"0x{a:08X}" for a in sorted(self.calls.keys() - self.seen)))
        return self.notes

    # --- for the functions of a test ---
    def reg(self, name):
        return self.uc.reg_read(getattr(self._arm, f"UC_ARM_REG_{name.upper()}"))

    def set(self, name, value):
        self.uc.reg_write(getattr(self._arm, f"UC_ARM_REG_{name.upper()}"), value)

    def word(self, at):
        return int.from_bytes(self.uc.mem_read(at, 4), "little")

    def byte(self, at):
        return self.uc.mem_read(at, 1)[0]

    def write(self, at, *words):
        self.uc.mem_write(at, b"".join((w & 0xFFFFFFFF).to_bytes(4, "little") for w in words))

    def text(self, at):
        out = bytearray()
        while at and (byte := self.byte(at + len(out))):
            out.append(byte)
        return out.decode("latin-1")

    def string(self, at):
        return self.text(self.word(at))

    def note(self, text):
        self.notes.append(text)

    def given(self, name):
        values, at = self.case.given.get("answers", {}).get(name, [0]), self._asked.get(name, 0)
        self._asked[name] = at + 1
        return values[min(at, len(values) - 1)]

    def there(self, thing):
        """Where a block or object of the case is."""
        return self.case.memory._of[thing].there

    def expect(self, what, got, want):
        if got != want:
            raise RuntimeError(f"the original's {what} is {got}, not {want}: the test is wrong about it")

    def row(self, declaration, places):
        """Does what a row says."""
        shown = []
        for place in places.split():
            register, _, rest = place.partition("=")
            if rest:
                self.expect(f"{register} at 0x{self.reg('pc'):08X}", self.reg(register), int(rest, 0))
                continue
            register, _, kind = place.partition(":")
            value = self.reg(register)
            shown.append(self.string(value) if kind == "string" else self.text(value) if kind == "text" else f"{value:08X}")
        if not declaration:
            return 0
        returns, name = re.match(r"(\w+) ([\w:]+)\(", declaration).groups()
        self.note(" ".join([name, *shown]))
        value = self.given(name) if returns != "void" else 0
        if returns == "float":
            self.set("s0", value)
        return self.RUN if self.done_in(name) else value

    def done_in(self, name):
        """Has the original do what the case wants in a call; the function that is called must then return RUN."""
        asked_for = self.case.given.get("during", {}).get(name)
        if not asked_for:
            return False
        text = PAGE + PAGE_SIZE - 0x100
        self.uc.mem_write(text, asked_for.encode() + b"\0")
        self.write(text - 0x20, text, len(asked_for), 0, 0, zlib.crc32(asked_for.encode()) ^ 0xFFFFFFFF)
        self.set("r0", self.object)
        self.set("r1", text - 0x20)
        self.set("pc", ASK_FOR_MODE)
        return True

    def _called(self, _uc, address, _size, _data):
        self.seen.add(address)
        row = self.calls[address]
        value = self.row(*row) if isinstance(row, tuple) else row(self)
        if value is not self.RUN:
            self.set("r0", value or 0)
            self.set("pc", self.reg("lr"))
