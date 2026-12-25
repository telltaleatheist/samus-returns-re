"""What the original writes for the 3DS's graphics chip, beside what ours tells the renderer.

The original leaves commands in memory: a value, then a register with a mask of the bytes that count. This reads them back
into {register: value}, and makes the same from what ours told, so any register the original writes that ours doesn't speak
of fails the test, and so does the reverse. Only the tests know of commands and registers. The register numbers are the chip's,
as libctru's gpu/registers.h (zlib) names them."""
import ctypes
import json
import struct

from graphics import light_registers
from harness.additions import Addition
from harness.memory import Global

COMMANDS, SIZE = 0x20000000, 0x10000
COMMANDS_END = 0x0076CA5C          # the game's pointer to where its next command goes
TO_PHYSICAL = 0x001C999C
COPY = 0x001C33E8

DRAW_STATE, TEXTURES, MIXING = 0x00777628, 0x007ADCE0, 0x0079FA68
STAGES = (0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8)
UNITS = (0x81, 0x91, 0x99)
FORMATS = (0x8E, 0x96, 0x9E)

# Written, but nothing a renderer is told: the blend mode beside logic operations (0x100, 0x102), one over the viewport's size
# (0x42, 0x44), the target's cache (0x110, 0x111) and whether it is read (0x112, 0x114).
UNTOLD = {0x42, 0x44, 0x100, 0x102, 0x110, 0x111, 0x112, 0x114}


def f24(bits):
    """A float's bits in the chip's 24: 7 of exponent, 16 of fraction, cut off."""
    sign, magnitude = bits >> 31, bits & 0x7FFFFFFF
    exponent = (magnitude >> 23) - 0x40
    if magnitude == 0:
        return sign << 23
    return sign << 23 if exponent < 0 else (sign << 23 | exponent << 16 | (bits & 0x7FFFFF) >> 7) & 0xFFFFFFFF


def single(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def size_bias(bits):
    """Signed, 1/256, in 13 bits."""
    value = struct.unpack("<f", struct.pack("<I", bits))[0]
    if value == 0 or bits >> 23 & 0xFF == 0xFF:
        return 0
    near = lambda x: struct.unpack("<f", struct.pack("<f", x))[0]     # as a float's arithmetic rounds
    moved = min(max(near(value + 16) * 256, 0), 8191)
    return int(near(moved + 4096 if moved < 4096 else moved - 4096)) & 0x1FFF


def read(words):
    """{register: (bits written, value)}, {("row", place): its four words} of the vertex program, the fog's table and the lights'."""
    registers, rows, fog, tables = {}, {}, [], {}
    at, place, pushed = 0, None, []
    while at < len(words):
        header, values = words[at + 1], [words[at]]
        more = header >> 20 & 0x7FF
        values += words[at + 2:at + 2 + more]
        at += 2 + more + (more & 1)
        for i, value in enumerate(values):
            register = (header & 0xFFFF) + (i if header >> 31 else 0)
            mask = sum(0xFF << 8 * b for b in range(4) if header >> 16 + b & 1)
            if register == 0x2C0:
                assert value >> 31, "rows as 24-bit numbers"
                place, pushed = value & 0xFF, []
            elif 0x2C1 <= register <= 0x2C8:
                pushed.append(value)
                if len(pushed) == 4:
                    if place < 96:
                        rows["row", place] = pushed[::-1]
                    place, pushed = place + 1, []
            elif register == 0xE6:
                assert value == 0
            elif 0xE8 <= register <= 0xEF:
                fog.append(value)
            elif register == 0x1C5:
                assert value & 0xFF == 0
                table = tables[value >> 8] = []
            elif 0x1C8 <= register <= 0x1CF:
                table.append(value)
            elif mask:
                was, old = registers.get(register, (0, 0))
                registers[register] = was | mask, old & ~mask | value & mask
    assert not pushed
    return registers, rows, fog, tables


def told_as_registers(told):
    """The same from ours, for the parts it told."""
    out, changed = {}, told["changed"]
    bit = iter(range(23))
    (viewport, blend, blend_color, alpha_test, stencil, depth, depth_range, cull, writes, *textures) = [changed >> next(bit) & 1 for _ in range(12)]
    stages = [changed >> next(bit) & 1 for _ in range(6)]
    colors, buffer, fog, fog_table, switches = [changed >> next(bit) & 1 for _ in range(5)]
    word = lambda b: b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24
    if viewport:
        x, y, width, height = told["viewport"]
        out |= {0x41: f24(single(width * 0.5)), 0x43: f24(single(height * 0.5)), 0x68: x | y << 16}
    if blend:
        ce, ae, cs, as_, ct, at = told["blend"]
        out[0x101] = ce | ae << 8 | cs << 16 | ct << 20 | as_ << 24 | at << 28
    if blend_color:
        out[0x103] = word(told["blend_color"])
    if alpha_test:
        on, reference, compare = told["alpha_test"]
        out[0x104] = on | compare << 4 | reference << 8
    if stencil:
        on, compare, write_mask, reference, mask, fail, depth_fail, good = told["stencil"]
        out |= {0x105: on | compare << 4 | write_mask << 8 | reference << 16 | mask << 24, 0x106: fail | depth_fail << 4 | good << 8}
    if depth:
        test, write, compare, mask = told["depth"]
        out[0x107] = test | compare << 4 | mask << 8 | write << 12
    if depth_range:
        by_w, scale, offset = told["depth_range"]
        out |= {0x6D: 0 if by_w else 1, 0x4D: f24(scale), 0x4E: f24(offset)}
    if cull:
        out[0x40] = told["cull"]
    if writes:
        color, depth, stencil = told["target_writes"]
        out |= {0x113: 15 * color, 0x115: depth * 2 | stencil}
    for unit, (is_told, t) in enumerate(zip(textures, told["textures"])):
        if not is_told:
            continue
        base = UNITS[unit]
        out |= {base: word(t["border"]), base + 1: t["height"] | t["width"] << 16,
                base + 2: t["magnify"] << 1 | (t["minify"] >= 3) << 2 | (2 if t["format"] == 12 else 0) << 4 | t["wrap_t"] << 8 | t["wrap_s"] << 12
                | (t["minify"] in (2, 5)) << 24 | (0 if unit else t["kind"] << 28 | (t["kind"] in (2, 4)) << 20),
                base + 3: size_bias(t["size_bias"]) | t["last_size"] << 16 | t["first_size"] << 24,
                FORMATS[unit]: t["format"]}
        if unit or t["kind"] in (0, 2, 3):
            out[base + 4] = t["texels"] >> 3
        out["on", unit] = int(t["kind"] != (0 if unit else 5))
    for i, (is_told, s) in enumerate(zip(stages, told["stages"])):
        if is_told:
            c, a = s["combine"], s["scale"]
            row = lambda color, alpha, shifts: sum(v << at for v, at in zip(color + alpha, shifts))
            out |= {STAGES[i]: row(s["color_sources"], s["alpha_sources"], (0, 4, 8, 16, 20, 24)),
                    STAGES[i] + 1: row(s["color_operands"], s["alpha_operands"], (0, 4, 8, 12, 16, 20)),
                    STAGES[i] + 2: c[0] | c[1] << 16, STAGES[i] + 4: a[0] | a[1] << 16}
        if colors:
            out[STAGES[i] + 3] = word(s["color"])
    if buffer:
        color, alpha, start = told["stage_buffer"]
        out |= {"kept": sum(v << 8 + i for i, v in enumerate(color + alpha)), 0xFD: word(start)}
    if fog:
        on, flipped, *color = told["fog"]
        out |= {"fog": (5 if on else 0) | flipped << 16, 0xE1: color[0] | color[1] << 8 | color[2] << 16}
    if switches:
        out[0x2B0] = told["switches"]
    out |= {0x2B1 + int(i): v[0] | v[1] << 8 | v[2] << 16 for i, v in told["loops"].items()}
    out |= {("row", int(i)): v for i, v in told["rows"].items()}
    if fog_table:
        out["fog table"] = [step & 0x1FFF | value << 13 for value, step in told["fog_table"]]
    lights = light_registers.from_told(told["lighting"])
    assert not lights or changed >> 25 & 1
    return out | lights


def commands_as_registers(words, units_told):
    registers, rows, fog, tables = read(words)
    assert registers.get(0x100, (0, 0x100))[1] == 0x100, "not blending but something else"
    out = light_registers.from_registers({r: value for r, (_, value) in registers.items() if light_registers.is_light(r)}, tables)
    for register, (mask, value) in registers.items():
        if register in UNTOLD or light_registers.is_light(register):
            continue
        if register == 0x80:      # which units are on: ours says it with each unit it tells
            assert value & 0x2700 == 0 and value & 0x1000
            out |= {("on", unit): value >> unit & 1 for unit in units_told}
        elif register == 0xE0:    # the stages' buffer has one byte of it, the fog two
            if mask & 0xFF00:
                out["kept"] = value & 0xFF00
            if mask & 0xFF:
                out["fog"] = value & 0xFF00FF
        else:
            out[register] = value & 0xFFFF if register == 0x2B0 else value
    out |= rows
    if fog:
        out["fog table"] = fog
    return out


class Blocks(list):
    """Blocks a case names again. The ledger's fingerprint is of the text, which must be the same in every run; their bytes are in it already."""

    def __repr__(self):
        return f"{[block is not None for block in self]}"


class Commands(Addition):
    """entry: the function under test, before whose first instruction the parts that ours doesn't keep are put in place.
    kept: for the materials' own settings, (the original's function that makes their commands, the global it makes them from,
    where their size is kept, and what else to put in place, from the object's bytes): Case(..., kept=[object, ...], one for each or None)."""

    glue = r"""
#include <bit>
#include <string>
#include <utility>
#include "game/graphics/draw.h"
namespace msr {
extern uint32_t g_commands_end;   // @ 0x0076CA5C
uint32_t g_commands_end;
}
static std::string harness_text;
static void harness_add(uint64_t v) { harness_text += std::to_string(v) + ","; }
static void harness_add(float v) { harness_text += std::to_string(std::bit_cast<uint32_t>(v)) + ","; }
template <class T, size_t n> static void harness_list(const T (&v)[n]) {
    harness_text += "[";
    for (const T& x : v) harness_add(static_cast<uint64_t>(x));
    harness_text.back() = ']';
    harness_text += ",";
}
template <class... T> static void harness_row(const char* name, T... v) {
    harness_text += "\"" + std::string(name) + "\":[";
    (harness_add(v), ...);
    harness_text.back() = ']';
    harness_text += ",";
}
template <class T> static void harness_one(const char* name, const T& v) {
    harness_text += "\"" + std::string(name) + "\":";
    if constexpr (std::is_array_v<T>) harness_list(v); else harness_add(v);
}
static void harness_end(char c) { harness_text.back() = c; harness_text += ","; }
extern "C" void harness_forget() { msr::game::g_told = {}; }
extern "C" const char* harness_told() {
    using u = uint64_t;
    const msr::gfx::DrawSettings& t = msr::game::g_told;
    harness_text = "{";
    harness_one("changed", u{t.changed});
    harness_row("viewport", u{t.viewport.x}, u{t.viewport.y}, u{t.viewport.width}, u{t.viewport.height});
    harness_row("blend", u{t.blend.color_equation}, u{t.blend.alpha_equation}, u{t.blend.color_source}, u{t.blend.alpha_source}, u{t.blend.color_target}, u{t.blend.alpha_target});
    harness_one("blend_color", t.blend.color);
    harness_row("alpha_test", u{t.alpha_test.on}, u{t.alpha_test.reference}, u{t.alpha_test.compare});
    harness_row("stencil", u{t.stencil.on}, u{t.stencil.compare}, u{t.stencil.write_mask}, u{t.stencil.reference}, u{t.stencil.mask}, u{t.stencil.fail}, u{t.stencil.depth_fail}, u{t.stencil.pass});
    harness_row("depth", u{t.depth.test}, u{t.depth.write}, u{t.depth.compare}, u{t.depth.color_mask});
    harness_row("depth_range", u{t.depth_range.by_w}, t.depth_range.scale, t.depth_range.offset);
    harness_one("cull", u{t.cull});
    harness_row("target_writes", u{t.target_writes.color}, u{t.target_writes.depth}, u{t.target_writes.stencil});
    harness_text += "\"textures\":[";
    for (const auto& x : t.textures) {
        harness_text += "{";
        harness_one("kind", u{x.kind});
        harness_one("texels", u{reinterpret_cast<uintptr_t>(x.texels)});
        harness_one("width", u{x.width}), harness_one("height", u{x.height}), harness_one("format", u{x.format});
        harness_one("wrap_s", u{x.wrap_s}), harness_one("wrap_t", u{x.wrap_t});
        harness_one("magnify", u{x.magnify_linear}), harness_one("minify", u{x.minify});
        harness_one("size_bias", x.size_bias), harness_one("first_size", u{x.first_size}), harness_one("last_size", u{x.last_size});
        harness_one("border", x.border);
        harness_end('}');
    }
    harness_end(']');
    harness_text += "\"stages\":[";
    for (const auto& s : t.stages) {
        harness_text += "{";
        harness_one("combine", s.combine), harness_one("scale", s.scale);
        harness_one("color_sources", s.color_sources), harness_one("color_operands", s.color_operands);
        harness_one("alpha_sources", s.alpha_sources), harness_one("alpha_operands", s.alpha_operands);
        harness_one("color", s.color);
        harness_end('}');
    }
    harness_end(']');
    harness_text += "\"stage_buffer\":[";
    harness_list(t.stage_buffer.keeps_color), harness_list(t.stage_buffer.keeps_alpha), harness_list(t.stage_buffer.start);
    harness_end(']');
    harness_row("fog", u{t.fog.on}, u{t.fog.flipped}, u{t.fog.color[0]}, u{t.fog.color[1]}, u{t.fog.color[2]});
    harness_text += "\"fog_table\":[";
    for (const auto& f : t.fog.table) {
        harness_text += "[" + std::to_string(f.value) + "," + std::to_string(f.step) + "],";
    }
    harness_end(']');
    const auto harness_steps = [](const char* name, const msr::gfx::LightStep (&steps)[256]) {
        harness_text += "\"" + std::string(name) + "\":[";
        for (const auto& s : steps) harness_text += "[" + std::to_string(s.value) + "," + std::to_string(s.step) + "],";
        harness_end(']');
    };
    const msr::gfx::Lighting& l = t.lighting;
    harness_text += "\"lighting\":{";
    harness_one("count", u{l.count}), harness_one("order", l.order), harness_one("overall", l.overall), harness_one("fresnel_alpha", l.fresnel_alpha), harness_one("bumps", u{l.bumps});
    harness_steps("falloff", l.falloff), harness_steps("spot", l.spot);
    for (const auto& [name, table] : {std::pair{"first", &l.highlights[0]}, {"second", &l.highlights[1]}, {"fresnel", &l.fresnel}}) {
        harness_text += "\"" + std::string(name) + "\":{";
        harness_row("use", u{table->on}, u{table->from_minus_one}, u{table->looked_up_by}, u{table->scale});
        harness_steps("steps", table->steps);
        harness_end('}');
    }
    harness_text += "\"lights\":[";
    for (const auto& x : l.lights) {
        harness_text += "{";
        harness_one("diffuse", x.diffuse), harness_one("first", x.highlights[0]), harness_one("second", x.highlights[1]);
        harness_row("place", x.place[0], x.place[1], x.place[2]);
        harness_row("spot_direction", x.spot_direction[0], x.spot_direction[1], x.spot_direction[2]);
        harness_row("falloff", x.falloff_offset, x.falloff_scale);
        harness_row("flags", u{x.is_point}, u{x.falls_off}, u{x.is_spot}, u{x.casts_shadow}, u{x.weakens_highlights[0]}, u{x.weakens_highlights[1]});
        harness_end('}');
    }
    harness_end(']');
    harness_end('}');
    harness_one("switches", u{t.numbers.switches});
    harness_text += "\"loops\":{ ";
    for (int i = 0; i < 4; ++i)
        if (t.numbers.loops_changed >> i & 1) harness_one(std::to_string(i).c_str(), t.numbers.loops[i]);
    harness_end('}');
    harness_text += "\"rows\":{ ";
    for (int i = 0; i < 96; ++i)
        if (t.numbers.rows_changed[i / 32] >> i % 32 & 1) {
            const float* r = t.numbers.rows[i];
            harness_row(std::to_string(i).c_str(), r[0], r[1], r[2], r[3]);
        }
    harness_end('}');
    harness_end('}');
    harness_text.pop_back();
    return harness_text.c_str();
}
"""

    def __init__(self, entry, kept=()):
        self.entry, self.kept = entry, kept

    # --- ours ---
    def before_ours(self, library, case):
        library.harness_forget()

    def after_ours(self, library, case):
        library.harness_told.restype = ctypes.c_char_p
        told = json.loads(library.harness_told())
        for unit, texture in enumerate(told["textures"]):
            if told["changed"] >> 9 + unit & 1:
                texture["texels"] = case.memory.there(texture["texels"])
        self._units(case, [unit for unit in range(3) if told["changed"] >> 9 + unit & 1])
        return self._sorted(told_as_registers(told))

    def _units(self, case, units):
        case.units_told = units

    @staticmethod
    def _sorted(values):
        return sorted(((str(k), v) for k, v in values.items()))

    # --- the original's ---
    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        uc = original.uc
        uc.mem_map(COMMANDS, SIZE)

        def physical(uc, *_):       # addresses as they are
            uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))

        def copy(uc, *_):           # a material's commands, made before the call, in place of our object
            words = self.made.get(uc.reg_read(arm.UC_ARM_REG_R1))
            if words is not None:
                uc.mem_write(uc.reg_read(arm.UC_ARM_REG_R0), words)
                uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))
        self.made, self.sizes = {}, {}
        for at, hook in ((self.entry, lambda uc, *_: self._place(uc)), (TO_PHYSICAL, physical), (COPY, copy)):
            uc.hook_add(unicorn.UC_HOOK_CODE, hook, begin=at, end=at)

    def _place(self, uc):
        put = lambda at, *words: uc.mem_write(at, struct.pack(f"<{len(words)}I", *words))
        put(COMMANDS_END, COMMANDS)
        for offset in (0x0C, 0x14, 0x2C, 0x34, 0x4C, 0x58, 0x60, 0x7C):
            put(DRAW_STATE + offset, DRAW_STATE)
        for offset in (0x38, 0x5C, 0x80):
            put(TEXTURES + offset, TEXTURES)
        for i, register in enumerate(STAGES):
            uc.mem_write(MIXING + i * 0x18 + 0x16, struct.pack("<H", register))
            put(MIXING + 0xE0 + i * 8 + 4, register + 3 | 0xF0000)
        for at, size in self.sizes.items():
            put(at, size, size // 4)

    def before_original(self, original, case):
        """Makes the materials' commands with the original's own functions, from the case's objects."""
        self.made, self.sizes = {}, {}
        for (maker, source, size_at, prepare), kept in zip(self.kept, case.given.get("kept", ())):
            if kept is None:
                continue
            item = case.memory._of[kept]
            image = bytes(item.image)
            memory = {source: image, **{at: data for at, data in (prepare(image) if prepare else {}).items()}}
            words = self._make(original, maker, memory)
            self.made[item.there] = words
            self.sizes[size_at] = len(words)

    def _make(self, original, maker, memory):
        from unicorn import arm_const as arm
        uc = original.uc
        before = {at: bytes(uc.mem_read(at, len(data))) for at, data in memory.items()}
        for at, data in memory.items():
            uc.mem_write(at, data)
        self._place(uc)
        for register, value in ((arm.UC_ARM_REG_R0, COMMANDS), (arm.UC_ARM_REG_SP, 0x0FFFFF00), (arm.UC_ARM_REG_LR, 0x07000000), (arm.UC_ARM_REG_FPSCR, 0x03000000)):
            uc.reg_write(register, value)
        uc.emu_start(maker, 0x07000000, count=1_000_000)
        words = bytes(uc.mem_read(COMMANDS, uc.reg_read(arm.UC_ARM_REG_R0) - COMMANDS))
        for at, data in before.items():
            uc.mem_write(at, data)
        return words

    def read_original(self, original, case, value, after):
        """The commands' end is what the function returned, or where it left the game's pointer. Neither is compared."""
        end = struct.unpack("<I", original.uc.mem_read(COMMANDS_END, 4))[0] if COMMANDS_END not in after else struct.unpack("<I", after[COMMANDS_END])[0]
        if COMMANDS <= value < COMMANDS + SIZE:
            end, value = value, 0
        self.words = struct.unpack(f"<{(end - COMMANDS) // 4}I", original.uc.mem_read(COMMANDS, end - COMMANDS))
        if COMMANDS_END in after:
            after = {**after, COMMANDS_END: bytes(4)}
        return value, after

    def after_original(self, original, case):
        return self._sorted(commands_as_registers(self.words, case.units_told))


def commands_end():
    return Global("g_commands_end", value=0)
