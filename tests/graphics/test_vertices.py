"""Vertices in memory and the inputs a program reads from them (src/game/graphics/vertex_format.cpp)."""
import struct

from harness.differential import Block, Case, Global, Object, differential
from graphics.inputs import Inputs, Moved, scratch
from graphics.pools import FORMAT_CHOICE, FORMATS, INDEX_CHOICE, INDICES, Made, Returned, pools

SOURCES = [f"src/game/graphics/{name}.cpp" for name in ("vertex_format", "vertex_numbers")]
HEADERS = '#include "game/graphics/vertex_format.h"\n#include "game/graphics/vertex_numbers.h"\nusing namespace msr::game;\n'
SIZES = (1, 1, 2, 4)


class Ends:
    """Where each attribute's data ends: {address: end}. The ledger's fingerprint is of its text."""

    def __init__(self, block, interleaved, parts):
        self.block, self.interleaved, self.parts = block, interleaved, parts

    def __repr__(self):
        return f"{self.interleaved} {self.parts}"

    def __call__(self, at, memory):
        place = at - memory.pointer(self.block)[0]
        return self.parts - place if self.interleaved else self.parts[place]


def program(rng, order=None):
    """A program that takes some of the nine, as inputs in any order."""
    name = Block(b"aName\0")
    places = rng.sample(range(12), 9) if order is None else order
    takes = [rng.random() < 0.8 for _ in range(9)] if order is None else [True] * 9
    return Object("VertexProgram", m_shader=Object("VertexShader", **{f"m_inputs[{i}]": dict(m_place=place, m_name=(name, 0) if take else None)
                                                                      for i, (place, take) in enumerate(zip(places, takes))}))


def formats(rng, uses, interleaved, data, **more):
    """A format with these uses; its attributes' data lie in `data`, each with a size of its own."""
    attributes, parts = {}, {}
    for use in uses:
        numbers = rng.choice((3, 7, 11, 15)) if rng.random() < 0.5 else rng.randrange(16)
        at, size = use * 64 + rng.randrange(0, 64, 4), rng.randrange(1, 300)
        attributes[f"m_attributes[{use}]"] = Object("VertexAttribute", m_use=use, m_data=(data, at), m_bytes=size, m_numbers=numbers)
        parts[at] = size
    size = rng.randrange(400, 600)
    given = dict(m_data=(data, 0), m_count=len(uses), m_bytes=size, m_flags=4 if interleaved else 0, m_uses=sum(1 << use for use in uses), m_moved=rng.getrandbits(1), m_kept=None)
    others = {f"m_attributes[{use}]": None for use in range(9) if use not in uses}
    return Object("VertexFormat", **{**given, **others, **attributes, "m_program": None, **more}), Ends(data, interleaved, size if interleaved else parts)


def some_uses(rng):
    return sorted(rng.sample(range(9), rng.randrange(1, 10)))


@differential(0x001B49C4, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[Inputs()],
              glue=HEADERS + 'extern "C" void ours(VertexFormat* f, VertexFormat* watched) { set_vertex_format(f); harness_keep(watched); }')
def set_vertex_format_001B49C4(rng):
    data = Block(bytes(1024))
    for i in range(1500):
        made = program(rng) if rng.random() < 0.95 else None
        uses = some_uses(rng) if i % 3 else [0, 2, 5]          # a third as the menus have them
        format, ends = formats(rng, uses, rng.getrandbits(1), data, m_program=made if rng.random() < 0.1 else None)
        other = rng.choice((None, None, format, Object("VertexFormat", m_uses=rng.choice((sum(1 << use for use in uses), 1)))))
        yield Case(format if rng.random() < 0.95 else None, format, format=format, ends=ends, uses=[
            data, *scratch(), Global("g_program_choice", m_current=made),
            Global("g_vertex_format", m_changed=rng.getrandbits(1), m_current=other, m_last_drawn=rng.choice((None, format)), m_last_indices=Object("IndexBuffer"))])


@differential(0x00193768, takes=["pointer", "u32", "u32", "u32", "u32", "pointer", "u32"], returns="void", sources=SOURCES,
              glue=HEADERS + 'extern "C" void ours(VertexFormat* f, uint32_t use, uint32_t, uint32_t offset, uint32_t numbers, const void* data, uint32_t bytes) { set_attribute(f, VertexUse(use), offset, numbers, data, bytes); }')
def set_attribute_00193768(rng):
    for i in range(600):
        data, new = Block(rng.randbytes(1024)), Block(rng.randbytes(1024))
        format, _ = formats(rng, [0, *range(1, 9)], False, data, m_flags=rng.choice((0, 1, 2, 3, 4, 5, 6, 7)))
        start = rng.choice(((new, 0), (data, 0), (data, 64))) if i % 20 else None
        flags = format.rows[0]["m_flags"]
        if flags & 2 or start is None and not flags & 4:      # it copies, so from elsewhere
            start = (new, 0)
        yield Case(format, rng.randrange(9), rng.randrange(64), rng.randrange(0, 700), rng.randrange(6) << 16 | rng.randrange(4), start, rng.randrange(1, 200), uses=[data, new])


@differential(0x0019366C, takes=["pointer", "pointer", "pointer"], returns="void", sources=SOURCES, additions=[Moved()],
              glue=HEADERS + '''
extern "C" void ours(VertexFormat* f, const uint8_t* from, const uint8_t* to) {
    const auto before = g_vertex_format;
    set_vertex_format(f);
    g_vertex_format = before;
    f->m_data = const_cast<uint8_t*>(to + (f->m_data - from));
    for (VertexAttribute* a : f->m_attributes)
        if (a) a->m_data = to + (a->m_data - from);
    f->m_moved = true;
    settle_vertices(f);
    harness_keep(f);
}''')
def settle_vertices_0019366C(rng):
    data, new = Block(bytes(1024)), Block(bytes(1024))
    for i in range(800):
        made = program(rng, rng.sample(range(12), 9))              # takes every use
        # One attribute alone when they lie one after another: for more, the original writes over its own commands.
        interleaved = i % 2
        format, ends = formats(rng, [rng.randrange(9)] if interleaved else some_uses(rng), interleaved, data, m_moved=1)
        yield Case(format, data, new, format=format, ends=Ends(new, interleaved, ends.parts),
                   uses=[*scratch(), Global("g_program_choice", m_current=made), Global("g_vertex_format")])


# --- indices ---
def buffer(rng, data, **more):
    return Object("IndexBuffer", **{**dict(m_indices=data, m_bytes=64, m_count=3, m_narrow=1, m_kind=3, m_flags=rng.randrange(4), m_held=9, m_limit=rng.choice((-1, -1, 0, 6))), **more})


@differential(0x001B493C, takes=["pointer", "u32", "u32", "u32", "pointer"], returns="void", sources=SOURCES,
              glue=HEADERS + 'extern "C" void ours(IndexBuffer* b, uint32_t count, uint32_t, uint32_t numbers, const void* data) { set_indices(b, count, numbers, data); }')
def set_indices_001B493C(rng):
    for _ in range(200):
        own, new = Block(rng.randbytes(64)), Block(rng.randbytes(64))
        yield Case(buffer(rng, own), rng.randrange(33), 0, rng.randrange(6) << 16 | rng.randrange(4), new, uses=[own, new])
    yield Case(None, 1, 0, 0, None)


# --- made and freed ---
def made_cases(rng):
    for flags in range(8):
        for size in (0, 1, 2, 64, 301):
            for data in (Block(rng.randbytes(304)), None):
                yield Case(Block(bytes(4)), size, data, flags, uses=[Global("g_vertex_format"), Global("g_index_buffer")])


@differential(0x001B4AD0, takes=["pointer", "u32", "pointer", "u32"], returns="void", sources=SOURCES,
              additions=[Made(0x001B4AD0, FORMATS, FORMAT_CHOICE + 8, [(4, 4), (8, 4), (0x10, 4), (0x14, 4), (0x18, 4), (0x38, 4), (0x3C, 4), (0x40, 4)])], glue=HEADERS + '''
extern "C" void ours(void*, uint32_t bytes, const void* data, uint32_t flags) {
    static VertexFormat* made;
    free_vertices(made);
    made = make_vertices(bytes, data, flags);
    harness_data = made->m_data;
    harness_values = {made->m_count, made->m_bytes, made->m_flags, made->m_uses, made->m_attributes[0] != nullptr, made->m_attributes[8] != nullptr, made->m_program != nullptr, made->m_kept != nullptr};
}''')
def make_vertices_001B4AD0(rng):
    yield from made_cases(rng)


@differential(0x001B488C, takes=["pointer", "u32", "pointer", "u32"], returns="void", sources=SOURCES,
              additions=[Made(0x001B488C, INDICES, INDEX_CHOICE, [(4, 4), (0xC, 4), (0x10, 1), (0x14, 1), (0x18, 4), (0x20, 4), (0x24, 4)])], glue=HEADERS + '''
extern "C" void ours(void*, uint32_t bytes, const void* data, uint32_t flags) {
    static IndexBuffer* made;
    free_indices(made);
    made = make_indices(bytes, data, flags);
    harness_data = made->m_indices;
    harness_values = {made->m_bytes, made->m_count, made->m_narrow, made->m_kind, made->m_flags, made->m_held, static_cast<uint32_t>(made->m_limit)};
}''')
def make_indices_001B488C(rng):
    yield from made_cases(rng)


@differential(0x00193518, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=[Returned(0x00193518, FORMATS, FORMAT_CHOICE + 8, 0xC)], glue=HEADERS + '''
extern "C" void ours(const VertexFormat* like, bool kept) {   // one of ours like the case's, in its place
    if (!like) return free_vertices(nullptr);
    VertexFormat* const format = make_vertices(like->m_bytes, like->m_data, like->m_flags);
    for (int use = 0; use < kVertexUses; ++use)
        if (like->m_attributes[use]) format->m_attributes[use] = new VertexAttribute(*like->m_attributes[use]);
    if (kept) format->m_kept = new KeptInputs{};
    const bool current = g_vertex_format.m_current == like;
    if (current) g_vertex_format.m_current = format;
    free_vertices(format);
}''')
def free_vertices_00193518(rng):
    for i in range(300):
        data = Block(bytes(640))
        uses = some_uses(rng)
        format, _ = formats(rng, uses, rng.getrandbits(1), data)
        format.rows[0]["m_flags"] |= rng.choice((0, 2))
        owns, kept, other = format.rows[0]["m_flags"] & 2, rng.getrandbits(1), Object("VertexFormat")
        if i % 20 == 0:
            format = None
            uses, owns = [], 0
        yield Case(format, kept, parts=[format.rows[0][f"m_attributes[{use}]"] for use in uses], frees=[data] if owns else [], kept=kept if format else 0,
                   uses=[*pools(), Global("g_vertex_format", m_changed=0, m_current=rng.choice((format, other, None)), m_last_drawn=other, m_last_indices=Object("IndexBuffer"))])


@differential(0x00193478, takes=["pointer"], returns="void", sources=SOURCES, additions=[Returned(0x00193478, INDICES, INDEX_CHOICE, 0x1C)], glue=HEADERS + '''
extern "C" void ours(const IndexBuffer* like) { free_indices(like ? make_indices(like->m_bytes, like->m_indices, like->m_flags) : nullptr); }''')
def free_indices_00193478(rng):
    for i in range(40):
        data = Block(bytes(64))
        made = buffer(rng, data)
        frees = [data] if i % 10 and made.rows[0]["m_flags"] & 2 else []
        yield Case(made if i % 10 else None, parts=[], frees=frees, uses=[*pools(), Global("g_index_buffer"), Global("g_vertex_format")])
