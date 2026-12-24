"""What a case gives a function: numbers, bytes and the game's objects, made once for both sides.

    owner = Object("CEntity", m70=1.5)
    yield Case(Object("CThing", owner=owner, at=[1, 2, 3]), 0.5)

A case is laid out as the 3DS has it. Ours is made from the same values in this machine's own layout (layout.py), and what
our function leaves is written back into the 3DS's, so that one comparison of bytes covers everything: a member we don't
declare must be left alone by the original too.

What is wrong here shows in the inputs or in our answers, so this file counts for no test by itself."""
import binascii
import ctypes

from harness import floats, original
from harness.layout import Plain

MEMORY = 0x08000000        # a case's blocks and objects, on the original's side
FILL = 0xA5                # what surrounds everything, and what a test left unsaid holds: reading it is never by chance
ZONE = 64
UNSAID = 0xA5A5A5A5
ALLOCATOR = 0x07100000     # the stand-in for the game's allocator (heap.py)
NAMES, NO_NAME = 0x40000000, 0x07300004   # where names.py has the original find a name's entry, and the empty id's
FREED = 0xDD               # what freed memory holds, on both sides


class Block:
    """Plain bytes, `at` bytes past a 32-byte boundary. Passing the block passes its address."""

    def __init__(self, data, at=0):
        self.data, self.at = bytes(data), at


class ProgramText(Block):
    """Text in the original's own read-only data, by its address. Ours gets a copy."""

    def __init__(self, address):
        super().__init__(original.code_bin.string(address))
        self.address = address


class Object:
    """An object of one of the game's classes, by name (as short as it stays clear), with the members the test sets. A
    member that isn't set holds 0xA5 bytes, on both sides (a bool: true). A list sets an array or a small class such as
    a vector; a dict sets the members of a class inside."""

    def __init__(self, type, **members):
        self.type, self.rows = type, [members]


class Array(Object):
    """Objects one after another: a dict of members for each."""

    def __init__(self, type, rows):
        self.type, self.rows = type, list(rows)


class Pointers(Array):
    """Pointers one after another. of: the class they point to, for a test whose function puts a new object among them."""

    def __init__(self, values, of=None):
        self.type, self.of, self.rows = Plain("pointers", "p"), of, [{"": value} for value in values]


class Name(Object):
    """A name's handle (StringId) by itself, passed by its address. As everywhere, a name is given by its text; "" is the
    empty id and None a released one."""

    def __init__(self, text=""):
        self.type, self.rows = Plain("name", "n"), [{"": text}]


class Global(Object):
    """A variable of the game's own data that the case sets, by the name ours has: its members, or `value`. What isn't
    set is 0. The function may write it, and both sides' are compared; writing one the case doesn't list fails the test."""

    def __init__(self, name, **members):
        self.name, self.rows = name, [members]


class Case:
    """One call. Each argument is a number, a block, an object, a (block, offset) or (object, "member") pair for a pointer
    into one, or None for a null pointer. uses: globals and objects the function reaches by itself. What else is named goes
    to the test's additions (additions.py)."""

    def __init__(self, *arguments, uses=(), **given):
        self.arguments, self.uses, self.given = arguments, list(uses), given


class _Item:
    """A block, an object, a global or an allocation in its places: `there` on the 3DS, `here` in this process."""

    def __init__(self, source, label, there, size, here, native_size, type=None, leaves=None, stride=0, native_stride=0):
        self.source, self.label, self.there, self.size, self.here, self.native_size = source, label, there, size, here, native_size
        self.type, self.leaves, self.stride, self.native_stride = type, leaves, stride, native_stride   # leaves: None for plain bytes
        self.freed = False
        self.image = self.before = None   # what it starts as, there and here


def _aligned(value, to):
    return -(-value // to) * to


def filled(size):
    return bytes([FILL]) * size


def name_place(hashed):
    """Where a name's entry is on the original's side, which its hash alone decides."""
    return NAMES + (hashed >> 7 << 5)


def needs_layouts(cases):
    """Whether any case has an object or a global."""
    return any(isinstance(v[0] if isinstance(v, tuple) else v, Object) for case in cases for v in (*case.arguments, *case.uses))


class Memory:
    def __init__(self, case, layouts=None):
        self.layouts, self.items, self._of, self._buffers = layouts, [], {}, []
        self.names = []            # (item, where in ours, text) of each name's handle: names.py makes ours before the call
        self.read_name = None      # its reader of one of ours: the handle's bytes, what it is -> its entry's place
        self.texts = {}            # (item, row, leaf) -> the item of the text it points to, when heap.py compares it as text
        self._classes = list(layouts.classes.values()) if layouts else []
        self._variables = list(layouts.globals.values()) if layouts else []
        self._vtables = {here: there for c in self._classes for there, here in c.vtables.values() if here}
        self._kept = [(g, ctypes.string_at(g.native, g.native_size)) for g in self._variables]
        self._top = MEMORY + ZONE
        for source in [*case.arguments, *case.uses]:
            self._add(source[0] if isinstance(source, tuple) else source)
        for item in self.items:           # every address is known now
            self._fill(item)
        self._arena, self.start = bytearray(filled(self._top - MEMORY)), {}
        for item in self.items:           # start: the original's memory before the call, {address: bytes}
            if isinstance(item.source, Global):
                self.start[item.there] = item.image
            elif not isinstance(item.source, ProgramText):
                self._put(self._arena, item, item.image)
        self.start[MEMORY] = bytes(self._arena)

    @staticmethod
    def _put(arena, item, image, beside=0):
        at = item.there - MEMORY - beside
        arena[at:at + len(image)] = image

    # --- making it ---
    def _add(self, source):
        if not isinstance(source, (Block, Object)) or source in self._of:
            return
        if isinstance(source, Global):
            g = self.layouts.find_global(source.name)
            item = _Item(source, g.name, g.address, g.size, g.native, g.native_size, g.type, g.leaves, g.size, g.native_size)
        elif isinstance(source, Object):
            c = source.type if isinstance(source.type, Plain) else self.layouts.find(source.type)
            if getattr(source, "of", None):
                c = Plain("pointers", "p", self.layouts.find(source.of))
            size, native = c.size * len(source.rows), c.native_size * len(source.rows)
            item = _Item(source, c.name, _aligned(self._top, 32), size, self._room(native), native, c, c.leaves, c.size, c.native_size)
        else:
            size = len(source.data)
            item = _Item(source, f"block {sum(isinstance(i.source, Block) for i in self.items)}",
                         getattr(source, "address", _aligned(self._top, 32) + source.at), size, self._room(size, source.at), size)
        if not isinstance(source, (Global, ProgramText)):
            self._top = item.there + item.size + ZONE
        self.items.append(item)
        self._of[source] = item
        for row in getattr(source, "rows", ()):
            self._reach(row)

    def _reach(self, value):
        for v in value.values() if isinstance(value, dict) else value:
            self._reach(v) if isinstance(v, (dict, list, tuple)) else self._add(v)

    def _room(self, size, at=0):
        """Memory of this process with ZONE filled bytes to each side, `at` past a 64-byte boundary."""
        buffer = ctypes.create_string_buffer(filled(size + 4 * ZONE), size + 4 * ZONE)
        self._buffers.append(buffer)
        return _aligned(ctypes.addressof(buffer) + ZONE, 64) + at

    def _fill(self, item):
        image, native = (item.source.data,) * 2 if item.leaves is None else self._filled(item)
        ctypes.memmove(item.here, bytes(native), item.native_size)
        item.image, item.before = bytes(image), bytes(native)

    def _filled(self, item):
        is_global = isinstance(item.source, Global)
        make = bytes if is_global else filled
        image, native = bytearray(make(item.size)), bytearray(make(item.native_size))
        for i, row in enumerate(item.source.rows):
            values = {}
            for name, value in row.items():
                self._spread(item, "" if is_global and not item.type and name == "value" else name, value, values)
            for label, there, here, kind, size, native_size, target in item.leaves:
                if kind == "vtable":
                    c, place = target
                    a, b = c.vtables[place]
                    if not a:
                        raise RuntimeError(f"{c.line}: {c.name}'s vtable{f' for its base at +0x{place:X}' if place else ''} isn't said above it (// vtable 0x006CC7A8{f', +0x{place:X} 0x...' if place else ''})")
                    if not b:
                        raise RuntimeError(f"{c.name}'s virtual functions aren't in the test: add their source to sources")
                elif kind == "n":
                    text = values.pop(label, "")
                    if text is not None and not isinstance(text, (str, bytes)):
                        raise RuntimeError(f"{item.label}::{label} is a name: give its text, or None for a released one")
                    data = text.encode() if isinstance(text, str) else text
                    a, b = 0 if data is None else name_place(binascii.crc32(data) ^ 0xFFFFFFFF) if data else NO_NAME, 0
                    self.names.append((item, here + i * item.native_stride, data))
                elif label in values:
                    a, b = self._both(item, label, kind, size, values.pop(label))
                elif kind == "-":
                    a, b = ALLOCATOR if target else 0, 0
                elif kind == "b" and not is_global:
                    a = b = 1             # any other byte isn't a bool to C++
                else:
                    continue
                there, here = there + i * item.stride, here + i * item.native_stride
                image[there:there + size] = a.to_bytes(size, "little")
                native[here:here + native_size] = b.to_bytes(native_size, "little")
            if values:
                raise RuntimeError(f"{item.label} has no member {next(iter(values))!r} with a 3DS offset")
        return image, native

    def _spread(self, item, name, value, out):
        """A member's value as the values of its leaves, by their names."""
        if isinstance(value, dict):
            for inner, v in value.items():
                self._spread(item, f"{name}.{inner}", v, out)
        elif isinstance(value, list):
            inside = [leaf[0] for leaf in item.leaves if leaf[3] != "-" and leaf[0].startswith((name + "[", name + "."))]
            if len(inside) != len(value):
                raise RuntimeError(f"{item.label}::{name} takes {len(inside)} values, not {len(value)}")
            out.update(zip(inside, value))
        else:
            out[name] = value

    def _both(self, item, label, kind, size, value):
        if kind in "pt":
            return self.pointer(value)
        if kind == "f":
            return (floats.of(value, size),) * 2
        if not isinstance(value, int):
            raise RuntimeError(f"{item.label}::{label} takes a whole number, not {value!r}")
        return (int(value) & (1 << 8 * size) - 1,) * 2

    def pointer(self, value):
        """A pointer a test gave, on each side."""
        if value is None:
            return 0, 0
        source, offset = value if isinstance(value, tuple) else (value, 0)
        item = self._of.get(source) if isinstance(source, (Block, Object)) else None
        if not item:
            raise RuntimeError(f"{value!r} isn't a pointer: a block, an object, a pair with a place in one, or None")
        if isinstance(offset, str):
            for label, there, here, *_ in item.leaves:
                if label == offset or label.startswith((offset + "[", offset + ".")):
                    return item.there + there, item.here + here
            raise RuntimeError(f"{item.label} has no member {offset!r}")
        if item.leaves is not None:       # a number steps over whole objects
            return item.there + offset * item.stride, item.here + offset * item.native_stride
        return item.there + offset, item.here + offset

    # --- reading back what ours left ---
    def there(self, pointer, target=None):
        """The 3DS address of what a pointer of ours points at. target: the class it is declared to point to."""
        if pointer == 0:
            return 0
        if pointer == UNSAID << 32 | UNSAID:
            return UNSAID
        for item in self.items:
            if not item.here <= pointer <= item.here + item.native_size:
                continue
            offset = pointer - item.here
            if item.leaves is None:
                return item.there + offset
            row, inside = divmod(offset, item.native_stride)
            if inside == 0:
                return item.there + row * item.stride
            for _, there, here, *_ in item.leaves:
                if here == inside:
                    return item.there + row * item.stride + there
            raise RuntimeError(f"ours points {offset} bytes into {item.label}, where no member starts")
        for g in self._variables:
            if g.native == pointer:
                return g.address
        raise RuntimeError("ours left a pointer to something that isn't the case's, nor a global with its address beside it")

    def after(self):
        """The original's memory as it would be had it done what ours did: {address: bytes}. Blocks that ours allocated are
        among the items by now (heap.py), each at a made-up address."""
        arena, out, listed = bytearray(self._arena), {}, set()
        for item in self.items:
            image = self._read(item)
            if isinstance(item.source, ProgramText):
                if image != item.source.data:
                    raise RuntimeError("ours wrote to the program's own text")
                continue
            if item.source is None:
                out[item.there] = image
                continue
            if isinstance(item.source, Global):
                out[item.there] = image
                listed.add(item.here)
                continue
            near = ZONE // 2 if item.leaves is None else 0   # a write just beside a block shows as a difference
            before, after = ctypes.string_at(item.here - near, near), ctypes.string_at(item.here + item.native_size, near)
            self._put(arena, item, before + image + after, near)
            for side in (item.here - ZONE, item.here + item.native_size + near):
                if ctypes.string_at(side, ZONE - near) != filled(ZONE - near):
                    raise RuntimeError(f"ours wrote outside {item.label}")
        for g, was in self._kept:
            if g.native not in listed and ctypes.string_at(g.native, g.native_size) != was:
                raise RuntimeError(f"ours wrote {g.name}, which the case doesn't list (uses=[Global(...)])")
        return {**out, MEMORY: bytes(arena)}

    def unkept(self, after):
        """The original's memory with what ours says it doesn't keep as it was before the call."""
        out = {at: bytearray(data) for at, data in after.items()}
        for item in self.items:
            for i in range(item.size // item.stride if item.leaves and not item.freed else 0):
                for _, there, _, kind, size, _, _ in item.leaves:
                    for at, data in out.items() if kind == "-" else ():
                        place = item.there + i * item.stride + there - at
                        if 0 <= place < len(data):
                            data[place:place + size] = item.image[place + at - item.there:][:size]
        return {at: bytes(data) for at, data in out.items()}

    def restore(self):
        """Our globals as they were before the case."""
        for g, was in self._kept:
            ctypes.memmove(g.native, was, g.native_size)

    def _read(self, item):
        native = ctypes.string_at(item.here, item.native_size)
        if item.freed:
            if native != bytes([FREED]) * item.native_size:
                raise RuntimeError(f"ours wrote to {item.label} after freeing it")
            return bytes([FREED]) * item.size
        if item.leaves is None:
            return native
        image = bytearray(item.image)
        for i in range(item.native_size // item.native_stride):
            for n, (label, there, here, kind, size, native_size, target) in enumerate(item.leaves):
                there, here = there + i * item.stride, here + i * item.native_stride
                if (item, i, n) in self.texts:
                    image[there:there + size] = self.texts[item, i, n].there.to_bytes(4, "little")
                    continue
                value = native[here:here + native_size]
                if kind == "n":
                    if not self.read_name:
                        raise RuntimeError(f"{item.label}::{label} is a name, which takes additions=[Names()] (harness.names)")
                    image[there:there + size] = self.read_name(value, f"{item.label}::{label}").to_bytes(4, "little")
                    continue
                if value == item.before[here:here + native_size]:
                    continue
                if kind == "vtable":
                    address = self._vtables.get(int.from_bytes(value, "little"))
                    if not address:
                        raise RuntimeError(f"ours left {item.label} with a vtable whose 3DS address isn't said above its class")
                    value = address.to_bytes(4, "little")
                elif kind in "pt":
                    try:
                        value = self.there(int.from_bytes(value, "little"), target).to_bytes(4, "little")
                    except RuntimeError as why:
                        raise RuntimeError(f"{item.label}::{label}: {why}") from None
                image[there:there + size] = value
        return bytes(image)

    def where(self, address):
        """What the case has at an address of the original's memory, for a message."""
        for item in self.items:
            if not item.there <= address < item.there + item.size:
                continue
            offset = address - item.there
            if item.leaves is None:
                return f"{item.label} at {offset}"
            row, inside = divmod(offset, item.stride)
            row = f"[{row}]" if item.size > item.stride else ""
            for label, there, _, _, size, _, _ in item.leaves:
                if there <= inside < there + size:
                    return f"{item.label}{row}{'::' + label if label else ''} (+0x{there:X})"
            return f"{item.label}{row} at +0x{inside:X}, where ours has no member"
        beside = min(self.items, key=lambda i: min(abs(address - i.there), abs(address - i.there - i.size)), default=None)
        return f"0x{address:08X}" + (f", beside {beside.label}" if beside else "")
