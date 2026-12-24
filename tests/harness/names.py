"""The game's names (docs/string-ids.md), answered for a test: `additions=[Names()]`.

A case gives a name by its text: `Object("CThing", name="Walk")`. On the original's side the five functions that make, copy
and release a name are answered here, with entries as the original's pool has them. On ours StringId is stood in for as well,
so the test doesn't list src/game/base/string_id.cpp. tests/base/test_string_ids.py tests the real one, and the harness's own
test holds this one against the original's pool.

Compared: each handle, by its name's hash, and how the count of uses of each name changed. Where an entry lies follows from the
hash alone, so the order in which names are made means nothing."""
import binascii
import ctypes

from harness.additions import Addition
from harness.memory import NO_NAME, UNSAID, name_place
from harness.original import BSS, BSS_SIZE, DATA

STAND_IN = 0x07200000              # where the replaced functions lead
POOL, POOL_POINTER = NO_NAME - 4, 0x007049EC
TEXTS, TEXTS_SIZE = 0x07400000, 0x100000
MAKE, MAKE_HASHED, EMPTY, ASSIGN, RELEASE, REMOVE = FUNCTIONS = 0x1B2D94, 0x1B2EBC, 0x1B2FE0, 0x1D0DD4, 0x1B3180, 0x16EC14
HASH, USES = 0x10, 0x14            # in an entry; its text is at +0x00 and the text's length at +0x04


class _Name(ctypes.Structure):
    _fields_ = [("text", ctypes.c_char_p), ("hash", ctypes.c_uint32), ("uses", ctypes.c_int32)]


class Names(Addition):
    answers_names = True
    glue = r"""
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include "game/base/string_id.h"
struct HarnessName {
    const char* text;
    uint32_t hash;
    int32_t uses;
    HarnessName* next;
};
struct msr::StringId::Entry : HarnessName {};
namespace {
HarnessName* harness_names_first;
HarnessName harness_no_name{"", ~0u, 1, nullptr};
const HarnessName* harness_name_of(const msr::StringId& id) {
    const HarnessName* entry;
    static_assert(sizeof entry == sizeof id);
    std::memcpy(&entry, &id, sizeof entry);
    return entry;
}
}  // namespace
uint32_t msr::name_hash(std::string_view name) {
    uint32_t c = ~0u;
    for (const char ch : name) {
        c ^= uint8_t(ch);
        for (int bit = 0; bit < 8; ++bit) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return c;
}
msr::StringId::Entry* msr::StringId::intern(std::string_view text, uint32_t hash) {
    if (text.empty()) return static_cast<Entry*>(&harness_no_name);
    HarnessName* at = harness_names_first;
    while (at && at->hash != hash) at = at->next;
    if (!at) at = harness_names_first = new (std::malloc(sizeof(HarnessName))) HarnessName{nullptr, hash, 0, harness_names_first};
    if (at->uses++ == 0) {   // the C library's memory: this isn't the game's to count
        char* const copy = static_cast<char*>(std::malloc(text.size() + 1));
        std::memcpy(copy, text.data(), text.size());
        copy[text.size()] = 0;
        at->text = copy;
    }
    return static_cast<Entry*>(at);
}
msr::StringId::StringId() : entry_(intern({}, 0)) {}
msr::StringId::StringId(const char* text) : entry_(intern(text ? text : "", name_hash(text ? text : ""))) {}
msr::StringId::StringId(std::string_view text, uint32_t hash) : entry_(intern(text, hash)) {}
msr::StringId::StringId(const StringId& other) : entry_(other.entry_) { if (entry_ && !empty()) ++entry_->uses; }
msr::StringId& msr::StringId::operator=(const StringId& other) {
    if (entry_ == other.entry_) return *this;
    Entry* const next = other.entry_;
    if (next && !other.empty()) ++next->uses;
    release();
    entry_ = next;
    return *this;
}
void msr::StringId::release() {
    if (entry_ && !empty()) --entry_->uses;
    entry_ = nullptr;
}
bool msr::StringId::empty() const { return entry_ == &harness_no_name; }
const char* msr::StringId::c_str() const { return entry_ ? entry_->text : ""; }
uint32_t msr::StringId::hash() const { return entry_ ? entry_->hash : ~0u; }
int msr::StringId::uses() const { return entry_ ? entry_->uses : 0; }
extern "C" void harness_name_make(void* at, const char* text) {   // null: a released one
    auto* const id = new (at) msr::StringId(text);
    if (!text) id->release();
}
extern "C" void harness_name_drop(msr::StringId* at) { at->release(); }
extern "C" int harness_name_read(const msr::StringId* at, uint32_t* hash) {   // 0 released, 1 empty, 2 a name, 3 none of these
    const HarnessName* const entry = harness_name_of(*at);
    if (!entry) return 0;
    if (entry == &harness_no_name) return 1;
    for (const HarnessName* row = harness_names_first; row; row = row->next)
        if (row == entry) return *hash = row->hash, 2;
    return 3;
}
extern "C" const HarnessName* harness_names() { return harness_names_first; }
"""

    # --- ours ---
    def before_ours(self, library, case):
        memory = case.memory
        for item, here, text in memory.names:
            library.harness_name_make(ctypes.c_void_p(item.here + here), text)
        for item in {id(i): i for i, _, _ in memory.names}.values():
            item.before = ctypes.string_at(item.here, item.native_size)
        memory.read_name = lambda value, what: self._read(library, value, what)
        self._before = self._uses(library)

    @staticmethod
    def _uses(library):
        library.harness_names.restype = ctypes.c_void_p
        out, at = {}, library.harness_names()
        while at:
            row = _Name.from_address(at)
            out[row.hash] = row.text, row.uses
            at = ctypes.c_void_p.from_address(at + ctypes.sizeof(_Name)).value
        return out

    @staticmethod
    def _read(library, value, what):
        if int.from_bytes(value, "little") == UNSAID << 32 | UNSAID:
            return UNSAID
        hashed = ctypes.c_uint32()
        kind = library.harness_name_read(ctypes.c_char_p(value), ctypes.byref(hashed))
        if kind == 3:
            raise RuntimeError(f"ours left {what} neither a name nor empty nor released")
        return (0, NO_NAME, name_place(hashed.value))[kind]

    @staticmethod
    def _changes(before, after):
        out = {}
        for hashed, (text, uses) in after.items():
            change = uses - before.get(hashed, (None, 0))[1]
            if change:
                out[text.decode("latin-1")] = change
        return dict(sorted(out.items()))

    def after_ours(self, library, case):
        changes = self._changes(self._before, self._uses(library))
        for item, here, _ in case.memory.names:
            if not item.freed:
                library.harness_name_drop(ctypes.c_void_p(item.here + here))
        return changes

    # --- the original ---
    def attach(self, original):
        import unicorn
        self._original, uc = original, original.uc
        self._pages, self._entries, self._text = set(), {}, TEXTS     # entries: {where: hash}
        uc.mem_map(STAND_IN, 0x1000)
        uc.mem_map(POOL, 0x1000)
        uc.mem_map(TEXTS, TEXTS_SIZE)
        self._write(POOL_POINTER, POOL)
        self._write(NO_NAME, 0, 0, 0, 0, 0xFFFFFFFF, 1)       # its text is null
        for i, function in enumerate(FUNCTIONS):
            self._write(function, 0xE51FF004, STAND_IN + 4 * i)       # ldr pc, [pc, #-4]
            self._write(STAND_IN + 4 * i, 0xE12FFF1E)                 # bx lr
        uc.hook_add(unicorn.UC_HOOK_CODE, self._answer, begin=STAND_IN, end=STAND_IN + 4 * len(FUNCTIONS) - 1)

    def before_original(self, original, case):
        self._trouble = None
        for at in self._entries:
            self._write(at + USES, 0)
        for _, _, text in case.memory.names:
            if text:
                self._make(text)
        self._before = self._counts()

    def after_original(self, original, case):
        if self._trouble:
            raise RuntimeError(self._trouble)
        return self._changes(self._before, self._counts())

    def _write(self, at, *words):
        self._original.uc.mem_write(at, b"".join(w.to_bytes(4, "little") for w in words))

    def _word(self, at):
        return int.from_bytes(self._original.uc.mem_read(at, 4), "little")

    def _string(self, at):
        out = bytearray()
        while at and (byte := self._original.uc.mem_read(at + len(out), 1)[0]):
            out.append(byte)
        return bytes(out)

    def _keep(self, text):
        at, self._text = self._text, self._text + len(text) + 1
        if self._text > TEXTS + TEXTS_SIZE:
            raise RuntimeError("the test's names fill the room for their texts")
        self._original.uc.mem_write(at, text + b"\0")
        return at

    def _make(self, text, hashed=None):
        """One more use of a name; returns its entry."""
        if not text:
            return NO_NAME
        hashed = binascii.crc32(text) ^ 0xFFFFFFFF if hashed is None else hashed
        at = name_place(hashed)
        if at & ~0xFFF not in self._pages:
            self._original.uc.mem_map(at & ~0xFFF, 0x1000)
            self._pages.add(at & ~0xFFF)
        if self._entries.setdefault(at, hashed) != hashed:
            self._trouble = "two of the test's names share a place: change one"
        uses = self._word(at + USES)
        if uses == 0:
            self._write(at, self._keep(text), len(text), 0, 0, hashed)
        self._write(at + USES, uses + 1)
        return at

    def _count(self, entry, by):
        if entry == NO_NAME:
            return
        if entry not in self._entries or not self._word(entry + USES):
            self._trouble = f"the original took 0x{entry:08X} for a name in use"
            return
        self._write(entry + USES, self._word(entry + USES) + by)

    def _answer(self, uc, at, _size, _data):
        from unicorn import arm_const as arm
        function = FUNCTIONS[(at - STAND_IN) // 4]
        r0, r1 = uc.reg_read(arm.UC_ARM_REG_R0), uc.reg_read(arm.UC_ARM_REG_R1)
        if function == REMOVE:             # the last use is gone, which its count says already
            return
        if function == MAKE:
            now = self._make(self._string(r1))
        elif function == MAKE_HASHED:      # of a string object: its text, and the hash it keeps
            now = self._make(self._string(self._word(r1)), self._word(r1 + HASH))
        elif function == EMPTY:
            now = NO_NAME
        elif function == ASSIGN:
            was, now = self._word(r0), self._word(r1)
            if was != now:
                self._count(now, 1)
                self._count(was, -1)
        else:
            self._count(self._word(r0), -1)
            now = 0
        self._write(r0, now)
        if DATA <= r0 < BSS + BSS_SIZE:
            self._original._written.append((r0, 4))   # so that a variable the case does not list is noticed

    def _counts(self):
        return {hashed: (self._string(self._word(at)), self._word(at + USES)) for at, hashed in self._entries.items()}
