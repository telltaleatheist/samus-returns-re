"""The game's allocator, answered for a test: `additions=[Heap()]`.

The original allocates through the object 0x18F964 returns (new is 0x19E928, delete 0x30490C); ours with new and delete, which
the test's library takes over. Neither side's addresses, nor the order it allocates and frees in, mean anything to the game,
so what is compared is what the call leaves: the blocks that the case's objects and the returned pointer lead to, by size and
content; which of the case's own blocks were freed; how many blocks nothing leads to any more.

A new block holds 0xA5 bytes and a freed one 0xDD, on both sides. Freeing twice, freeing what was never allocated, and writing
to a freed or beside a live block fail the test."""
import ctypes

from harness import memory as cases
from harness.additions import Addition
from harness.memory import FILL, FREED, Global, ProgramText
from harness.original import DATA, RODATA

STAND_IN = 0x07100000             # the allocator of the original's side: the object, its vtable, and where its slots lead
SLOTS = 32
HEAP, HEAP_SIZE = 0x08800000, 0x800000   # its blocks; in the test's own memory, past the case's
GUARD = 32
FOUND = 0x20000000                # where a block that both sides reached is said to be
DEFAULT_ALLOCATOR, TEXT_RANGE = 0x00704A38, 0x00704A44
ALLOCATE, FREE = 0x20 // 4, 0x24 // 4


class _Block(ctypes.Structure):
    _fields_ = [("at", ctypes.c_void_p), ("size", ctypes.c_uint64), ("freed", ctypes.c_bool), ("given", ctypes.c_bool)]


class Heap(Addition):
    glue = r"""
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
// Only this library's: another test's must not come to use them.
#ifdef __APPLE__
#define HARNESS_OWN(name) __asm__(".private_extern _" name);
#else
#define HARNESS_OWN(name) __asm__(".hidden " name);
#endif
HARNESS_OWN("_Znwm") HARNESS_OWN("_Znam") HARNESS_OWN("_ZdlPv") HARNESS_OWN("_ZdaPv") HARNESS_OWN("_ZdlPvm") HARNESS_OWN("_ZdaPvm")
namespace {
template <class T> struct HarnessPlain {   // the C library's memory, for the list itself
    using value_type = T;
    HarnessPlain() = default;
    template <class U> HarnessPlain(const HarnessPlain<U>&) {}
    T* allocate(size_t n) { return static_cast<T*>(std::malloc(n * sizeof(T))); }
    void deallocate(T* p, size_t) { std::free(p); }
    template <class U> bool operator==(const HarnessPlain<U>&) const { return true; }
};
struct HarnessBlock { void* at; uint64_t size; bool freed, given; };
using HarnessBlocks = std::map<uintptr_t, HarnessBlock, std::less<uintptr_t>, HarnessPlain<std::pair<const uintptr_t, HarnessBlock>>>;
constexpr size_t kHarnessGuard = 64;
bool harness_counting;
const char* harness_trouble;
HarnessBlocks& harness_blocks() {   // this call's
    static HarnessBlocks* const blocks = new (std::malloc(sizeof(HarnessBlocks))) HarnessBlocks;
    return *blocks;
}
HarnessBlocks& harness_older() {   // still held from before it, by a static of ours
    static HarnessBlocks* const blocks = new (std::malloc(sizeof(HarnessBlocks))) HarnessBlocks;
    return *blocks;
}
unsigned char* harness_whole(void* at) { return static_cast<unsigned char*>(at) - kHarnessGuard; }
void* harness_new(size_t size) {
    if (!harness_counting) return std::malloc(size ? size : 1);
    auto* const whole = static_cast<unsigned char*>(std::malloc(size + 2 * kHarnessGuard));
    std::memset(whole, 0xA5, size + 2 * kHarnessGuard);
    void* const at = whole + kHarnessGuard;
    harness_blocks()[reinterpret_cast<uintptr_t>(at)] = {at, size, false, false};
    return at;
}
void harness_delete(void* at) {
    if (!at) return;
    auto& blocks = harness_blocks();
    auto next = blocks.upper_bound(reinterpret_cast<uintptr_t>(at));
    if (next != blocks.begin()) {
        HarnessBlock& block = (--next)->second;
        if (block.at == at) {
            if (block.freed) harness_trouble = "ours freed a block twice";
            else std::memset(at, 0xDD, block.size);
            block.freed = true;
            return;
        }
        if (static_cast<char*>(at) < static_cast<char*>(block.at) + block.size) {
            harness_trouble = "ours freed a pointer into the middle of a block";
            return;
        }
    }
    if (harness_older().erase(reinterpret_cast<uintptr_t>(at))) std::free(harness_whole(at));
    else std::free(at);
}
}  // namespace
void* operator new(size_t size) { return harness_new(size); }
void* operator new[](size_t size) { return harness_new(size); }
void operator delete(void* at) noexcept { harness_delete(at); }
void operator delete[](void* at) noexcept { harness_delete(at); }
void operator delete(void* at, size_t) noexcept { harness_delete(at); }
void operator delete[](void* at, size_t) noexcept { harness_delete(at); }
extern "C" void harness_heap_start() {
    for (const auto& [key, block] : harness_blocks()) {
        if (block.given) continue;
        if (block.freed) std::free(harness_whole(block.at));
        else harness_older()[key] = block;
    }
    harness_blocks().clear();
    harness_trouble = nullptr;
    harness_counting = true;
}
extern "C" void harness_heap_given(void* at, uint64_t size) { harness_blocks()[reinterpret_cast<uintptr_t>(at)] = {at, size, false, true}; }
extern "C" const char* harness_heap_stop() { harness_counting = false; return harness_trouble; }
extern "C" uint64_t harness_heap_read(HarnessBlock* out, uint64_t room) {
    uint64_t n = 0;
    for (const auto& [key, block] : harness_blocks()) if (n++ < room) out[n - 1] = block;
    return n;
}
"""

    def __init__(self, keeps_text=False):
        """keeps_text: 0x1510B4 says yes to text in the program's read-only data, so the original's strings point to it
        instead of copying it. The range it asks for (0x00704A44, 0x00704A48) is empty in code.bin."""
        self._keeps_text = keeps_text

    # --- ours ---
    def before_ours(self, library, case):
        library.harness_heap_start()
        for item in self._given(case):
            library.harness_heap_given(ctypes.c_void_p(item.here), ctypes.c_uint64(item.native_size))

    def read_ours(self, library, case, value):
        library.harness_heap_stop.restype = ctypes.c_char_p
        library.harness_heap_read.restype = ctypes.c_uint64
        trouble = library.harness_heap_stop()
        if trouble:
            raise RuntimeError(trouble.decode())
        rows = (_Block * library.harness_heap_read(None, ctypes.c_uint64(0)))()
        library.harness_heap_read(rows, ctypes.c_uint64(len(rows)))
        freed = {row.at for row in rows if row.freed}
        blocks = {row.at: row.size for row in rows if not row.given and not row.freed}
        for at, size in blocks.items():
            for side in (at - GUARD, at + size):
                if ctypes.string_at(side, GUARD) != bytes([FILL]) * GUARD:
                    raise RuntimeError(f"ours wrote beside a block of {size} bytes that it allocated")
        for item in self._given(case):
            item.freed = item.here in freed
        memory = case.memory
        side = _Side(memory, blocks, ctypes.string_at, native=True)
        side.walk(value)
        memory.items, memory.texts = side.items, side.texts
        self._ours = self._result(case, side)

    def after_ours(self, library, case):
        return self._ours

    def key(self, case):
        """The classes, whose 3DS side is what the original's memory is read by."""
        return self._keeps_text, sorted({(i.type.name, i.type.size, *((label, there, kind, size) for label, there, _, kind, size, *_ in i.leaves)) for i in case.memory.items if i.type})

    @staticmethod
    def _given(case):
        return [i for i in case.memory.items if i.source and not isinstance(i.source, (Global, ProgramText))]

    @staticmethod
    def _result(case, side):
        return {"freed": [i.label for i in Heap._given(case) if i.freed], "blocks that nothing leads to": len(side.blocks) - side.reached}

    # --- the original ---
    def attach(self, original):
        import unicorn
        uc, arm_return = original.uc, 0xE12FFF1E
        uc.mem_map(STAND_IN, 0x1000)
        words = [STAND_IN + 0x100] + [0] * 63 + [STAND_IN + 0x200 + 4 * i for i in range(SLOTS)] + [0] * (64 - SLOTS) + [arm_return] * SLOTS
        uc.mem_write(STAND_IN, b"".join(w.to_bytes(4, "little") for w in words))
        uc.hook_add(unicorn.UC_HOOK_CODE, self._answer, begin=STAND_IN + 0x200, end=STAND_IN + 0x200 + 4 * SLOTS - 1)
        uc.mem_write(DEFAULT_ALLOCATOR, STAND_IN.to_bytes(4, "little"))
        if self._keeps_text:
            uc.mem_write(TEXT_RANGE, RODATA.to_bytes(4, "little") + DATA.to_bytes(4, "little"))

    def before_original(self, original, case):
        self._top, self._blocks, self._freed, self._trouble = HEAP + GUARD, {}, set(), None
        self._items = {i.there: i.size for i in self._given(case)}

    def _answer(self, uc, at, _size, _data):
        from unicorn import arm_const as arm
        slot, r1 = (at - STAND_IN - 0x200) // 4, uc.reg_read(arm.UC_ARM_REG_R1)
        if slot == ALLOCATE:
            block, r2 = 0, uc.reg_read(arm.UC_ARM_REG_R2)
            if r1 and self._top + r1 + 4096 > HEAP + HEAP_SIZE:
                self._trouble = f"the original asked for {r1} bytes, more than the test's heap has left"
            elif r1:                       # nothing asked, nothing given: 0x51BD74
                block = cases._aligned(self._top, max(r2, 16))
                uc.mem_write(block - GUARD, bytes([FILL]) * (r1 + 2 * GUARD))
                self._blocks[block], self._top = r1, block + r1 + 2 * GUARD
            uc.reg_write(arm.UC_ARM_REG_R0, block)
        elif slot == FREE:
            size = self._blocks.pop(r1, None) or (self._items.get(r1) if r1 not in self._freed else None)
            if size:
                uc.mem_write(r1, bytes([FREED]) * size)
                self._freed.add(r1)
            elif r1:                       # null is let pass: 0x51BCE8
                self._trouble = f"the original freed 0x{r1:08X}, which is no block, or freed already"
        else:
            self._trouble = f"the original called the allocator's vtable +0x{4 * slot:X}, which the harness doesn't answer"

    def read_original(self, original, case, value, after):
        if self._trouble:
            raise RuntimeError(self._trouble)
        uc, memory = original.uc, case.memory
        for at, size in self._blocks.items():
            for side in (at - GUARD, at + size):
                if uc.mem_read(side, GUARD) != bytes([FILL]) * GUARD:
                    raise RuntimeError(f"the original wrote beside a block of {size} bytes that it allocated")

        def read(at, size):
            for start, data in after.items():
                if start <= at and at + size <= start + len(data):
                    return data[at - start:at - start + size]
            return bytes(uc.mem_read(at, size))
        ours_freed = [i.freed for i in memory.items]
        for item in self._given(case):
            item.freed = item.there in self._freed
        side = _Side(memory, self._blocks, read, native=False)
        side.walk(value)
        self._theirs = self._result(case, side)
        out = side.images(after)
        for item, freed in zip(memory.items, ours_freed):
            item.freed = freed
        return side.place(value) if value else value, out

    def after_original(self, original, case):
        return self._theirs


class _Side:
    """One side's memory after the call: the case's items, and the blocks they lead to, found in the same order on both."""

    def __init__(self, memory, blocks, read, native):
        self.items = [i for i in memory.items if i.source]
        self.blocks, self.read, self.native, self.memory = blocks, read, native, memory
        self.found, self.texts, self.reached, self._next = {}, {}, 0, FOUND
        self._starts = sorted(blocks)
        self._by_vtable = {c.native_vtable if native else c.vtable: c for c in memory._classes if c.vtable and c.native_vtable}

    def _at(self, item):
        return item.here if self.native or item.source is None else item.there

    def _pointers(self, item):
        """Each pointer in an item: (row, leaf, where it is there, its value, the class it points to, its kind)."""
        if item.freed or not item.leaves:
            return
        stride, width = (item.native_stride, 8) if self.native else (item.stride, 4)
        data = self.read(self._at(item), item.native_size if self.native else item.size)
        for row in range(len(data) // stride):
            for n, (_, there, here, kind, _, _, target) in enumerate(item.leaves):
                if kind in "pt":
                    at = row * stride + (here if self.native else there)
                    yield row, n, row * item.stride + there, int.from_bytes(data[at:at + width], "little"), target, kind

    def walk(self, returned):
        for item in self.items:            # grows as blocks are found
            for row, n, _, value, target, kind in self._pointers(item):
                text = self._program_text(value) if kind == "t" else None
                label = f"{item.label}::{item.leaves[n][0]}'s"
                if text is not None:
                    self.texts[item, row, n] = self._add(f"{label} text", value, len(text), None)
                else:
                    self._follow(value, target, label)
            if returned and item is self.items[-1]:
                self._follow(returned, None, "the returned")
                returned = None

    def _program_text(self, value):
        """Text in the program's read-only data: the original may point to it where ours has a copy."""
        for item in self.items:
            if isinstance(item.source, ProgramText) and self._at(item) == value:
                return item.source.data
        return cases.original.code_bin.string(value) if not self.native and RODATA <= value < DATA else None

    def _block(self, value):
        import bisect
        i = bisect.bisect_right(self._starts, value) - 1
        at = self._starts[i] if i >= 0 else None
        return at if at is not None and value <= at + self.blocks[at] else None

    def _follow(self, value, target, label):
        at = self._block(value) if value else None
        if at is None or at in self.found:
            return
        size, width = self.blocks[at], 8 if self.native else 4
        c = self._by_vtable.get(int.from_bytes(self.read(at, width), "little")) if size >= width else None
        c = c or target
        if c:
            stride = c.native_size if self.native else c.size
            if size % stride:
                raise RuntimeError(f"{label} block has {size} bytes {'here' if self.native else 'on the 3DS'}, no whole number of {c.name}, which has {stride} (k3dsSize)")
        self.found[at] = self._add(f"{label} block", at, size, c)
        self.reached += 1

    def _add(self, label, at, size, c):
        rows = size // (c.native_size if self.native else c.size) if c else 0
        there, here = (rows * c.size, rows * c.native_size) if c else (size, size)
        item = cases._Item(None, label, self._next, there, at, here, c, c.leaves if c else None, c.size if c else 0, c.native_size if c else 0)
        item.image, item.before = bytes([FILL]) * there, bytes([FILL]) * here
        self._next += cases._aligned(there + 1, 0x1000)
        self.items.append(item)
        return item

    # --- the original's memory, as Memory.after gives ours ---
    def place(self, value):
        at = self._block(value)
        return value if at is None else self.found[at].there + value - at

    def images(self, after):
        out = {at: bytearray(data) for at, data in after.items()}
        for item in self.items:
            if item.source is None:
                out[item.there] = bytearray(self.read(item.here, item.size))
            start = next((at for at, data in out.items() if at <= item.there < at + max(len(data), 1)), None)
            for row, n, there, value, _, _ in self._pointers(item):
                text = self.texts.get((item, row, n))
                there += item.there - start
                out[start][there:there + 4] = (text.there if text else self.place(value)).to_bytes(4, "little")
        return {at: bytes(data) for at, data in out.items()}
