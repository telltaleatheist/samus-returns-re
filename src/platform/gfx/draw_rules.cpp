#include "platform/gfx/draw_rules.h"

#include <algorithm>
#include <cstring>

#include "platform/gfx/texture_decoder.h"

namespace msr::gfx {
namespace {

// A stage's sources (libctru, GPU_TEVSRC).
enum Source : uint8_t { kVertexColor = 0, kTextureSource = 3, kKept = 13, kConstant = 14, kPrevious = 15 };

int inputs_of(uint8_t operation) { return operation == 0 ? 1 : operation == 4 || operation >= 8 ? 3 : 2; }

// Each input that a stage's operations use: f(source, true for the color's).
template <typename F>
void each_input(const Stage& stage, F f) {
    for (int i = 0; i < inputs_of(stage.combine[0]); ++i)
        f(stage.color_sources[i], true);
    for (int i = 0; i < inputs_of(stage.combine[1]); ++i)
        f(stage.alpha_sources[i], false);
}

bool on(const DrawSettings& s, int unit) { return unit == 0 ? s.textures[0].kind != 5 : s.textures[unit].kind != 0; }

bool uses_sizes(const TextureUnit& t) { return t.last_size != 0 && t.minify != 0 && t.minify != 3; }

bool known_operation(uint8_t how) { return how <= 5 || how == 8 || how == 9; }
bool known_color_part(uint8_t part) { return part <= 5 || part == 8 || part == 9 || part == 12 || part == 13; }

uint32_t index_at(const Draw& draw, uint32_t i) {
    const uint8_t* const from = static_cast<const uint8_t*>(draw.indices);
    return draw.wide ? uint32_t(from[i * 2] | from[i * 2 + 1] << 8) : from[i];
}

// Whether every corner the indices name lies inside the bytes each input has. The last corner needs its own numbers, not a whole stride.
bool corners_known(const DrawSettings& s, const Draw& draw) {
    if (!draw.indices || draw.count % 3 != 0)
        return false;
    uint32_t last = 0;
    for (uint32_t i = 0; i < draw.count; ++i)
        last = std::max(last, index_at(draw, i));
    for (int k = 0; k < kProgramInputs; ++k) {
        const VertexInput& in = s.inputs[k];
        if (in.count < 1 || in.count > 4 || in.type > 3)
            return false;
        static constexpr uint32_t kSizes[] = {1, 1, 2, 4};
        // FIX (A): the console's graphics chip reads whatever lies past the end.
        if (in.data && draw.count && uint64_t(last) * in.stride + in.count * kSizes[in.type] > in.bytes)
            return false;
    }
    return true;
}

float number_at(const uint8_t* from, uint8_t type, int i) {
    switch (type) {
        case 0: return float(reinterpret_cast<const int8_t*>(from)[i]);
        case 1: return float(from[i]);
        case 2: {
            int16_t v;
            std::memcpy(&v, from + i * 2, sizeof v);
            return float(v);
        }
        default: {
            float v;
            std::memcpy(&v, from + i * 4, sizeof v);
            return v;
        }
    }
}

// Blend factors (libctru, GPU_BLENDFACTOR). For alpha, a color's factor is that color's alpha.
constexpr SDL_GPUBlendFactor kFactors[2][12] = {
    {SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_SRC_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR,
     SDL_GPU_BLENDFACTOR_DST_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR, SDL_GPU_BLENDFACTOR_SRC_ALPHA,
     SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA,
     SDL_GPU_BLENDFACTOR_CONSTANT_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR},
    {SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
     SDL_GPU_BLENDFACTOR_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA, SDL_GPU_BLENDFACTOR_SRC_ALPHA,
     SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA,
     SDL_GPU_BLENDFACTOR_CONSTANT_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR}};
constexpr SDL_GPUBlendOp kEquations[] = {SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDOP_SUBTRACT, SDL_GPU_BLENDOP_REVERSE_SUBTRACT};
constexpr SDL_GPUCompareOp kCompares[] = {SDL_GPU_COMPAREOP_NEVER, SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_COMPAREOP_NOT_EQUAL,
                                          SDL_GPU_COMPAREOP_LESS, SDL_GPU_COMPAREOP_LESS_OR_EQUAL, SDL_GPU_COMPAREOP_GREATER,
                                          SDL_GPU_COMPAREOP_GREATER_OR_EQUAL};
constexpr SDL_GPUSamplerAddressMode kWraps[] = {SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                                SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT};

void to_floats(const uint8_t (&from)[4], float (&to)[4]) {
    for (int i = 0; i < 4; ++i)
        to[i] = float(from[i]) / 255;
}

PixelRules make_rules(const DrawSettings& s) {
    PixelRules r = {};
    const Blend& b = s.blend;
    r.blend.enable_blend = true;
    r.blend.src_color_blendfactor = kFactors[0][b.color_source];
    r.blend.dst_color_blendfactor = kFactors[0][b.color_target];
    r.blend.color_blend_op = kEquations[b.color_equation];
    r.blend.src_alpha_blendfactor = kFactors[1][b.alpha_source];
    r.blend.dst_alpha_blendfactor = kFactors[1][b.alpha_target];
    r.blend.alpha_blend_op = kEquations[b.alpha_equation];
    r.blend.enable_color_write_mask = true;
    r.blend.color_write_mask = s.target_writes.color ? SDL_GPUColorComponentFlags(s.depth.color_mask & 15) : SDL_GPUColorComponentFlags(0);
    r.depth_stencil.enable_depth_test = s.depth.test;
    r.depth_stencil.enable_depth_write = s.depth.test && s.depth.write && s.target_writes.depth;
    r.depth_stencil.compare_op = s.depth.test ? kCompares[s.depth.compare & 7] : SDL_GPU_COMPAREOP_ALWAYS;
    r.cull = s.cull == 1 ? SDL_GPU_CULLMODE_FRONT : s.cull == 2 ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    return r;
}

PixelNumbers make_pixel_numbers(const DrawSettings& s) {
    PixelNumbers p = {};
    for (int i = 0; i < 6; ++i) {
        const Stage& stage = s.stages[i];
        // An input its operation doesn't use may name something the shader hasn't got: it reads the constant.
        for (int k = 0; k < 3; ++k) {
            const bool color = k < inputs_of(stage.combine[0]), alpha = k < inputs_of(stage.combine[1]);
            p.color_from[i][k] = color ? stage.color_sources[k] : kConstant;
            p.color_part[i][k] = color ? stage.color_operands[k] : 0;
            p.alpha_from[i][k] = alpha ? stage.alpha_sources[k] : kConstant;
            p.alpha_part[i][k] = alpha ? stage.alpha_operands[k] : 0;
        }
        p.color_from[i][3] = stage.combine[0];
        p.color_part[i][3] = stage.scale[0];
        p.alpha_from[i][3] = stage.combine[1];
        p.alpha_part[i][3] = stage.scale[1];
        to_floats(stage.color, p.constants[i]);
    }
    for (int i = 0; i < 4; ++i) {
        p.keeps_color[i] = s.stage_buffer.keeps_color[i];
        p.keeps_alpha[i] = s.stage_buffer.keeps_alpha[i];
    }
    to_floats(s.stage_buffer.start, p.kept_at_first);
    p.alpha_test[0] = s.alpha_test.on;
    p.alpha_test[1] = s.alpha_test.compare;
    p.alpha_test[2] = s.alpha_test.reference;
    for (int i = 0; i < 3; ++i) {
        const TextureUnit& t = s.textures[i];
        to_floats(t.border, p.borders[i]);
        p.looks[i][0] = float(t.width);
        p.looks[i][1] = float(t.height);
        p.looks[i][2] = t.wrap_s == 1 ? 1.0f : 0.0f;
        p.looks[i][3] = t.wrap_t == 1 ? 1.0f : 0.0f;
        p.linear_looks[i] = int(t.magnify_linear) | int(t.minify >= 3) << 1;
    }
    if (s.fog.on) {
        for (int i = 0; i < 3; ++i)
            p.fog_color[i] = float(s.fog.color[i]) / 255;
        p.fog_color[3] = s.fog.flipped ? 2.0f : 1.0f;
        for (int i = 0; i < 128; ++i) {
            p.fog_table[i / 2][i % 2 * 2] = float(s.fog.table[i].value) / 2048;
            p.fog_table[i / 2][i % 2 * 2 + 1] = float(s.fog.table[i].step) / 2048;
        }
    }
    return p;
}

}  // namespace

const char* message_key(Missing missing) {
    static constexpr const char* kKeys[] = {
        "not_drawn.program", "not_drawn.vertices", "not_drawn.texture_kind", "not_drawn.texture_format", "not_drawn.texture_off",
        "not_drawn.smaller_sizes", "not_drawn.light_colors", "not_drawn.mixing",
        "not_drawn.stencil", "not_drawn.blending", "not_drawn.depth_writes"};
    static_assert(std::size(kKeys) == size_t(Missing::kCount));
    return kKeys[size_t(missing)];
}

uint32_t textures_read(const DrawSettings& settings) {
    uint32_t read = 0;
    for (const Stage& stage : settings.stages)
        each_input(stage, [&](uint8_t source, bool) {
            if (source >= kTextureSource && source < kTextureSource + 3)
                read |= 1u << (source - kTextureSource);
        });
    return read;
}

Program find_program(const char* name) {
    if (name && !std::strcmp(name, "shader_hud_ctr"))
        return Program::kFlat;
    if (name && !std::strcmp(name, "pp_mixer_ctr"))
        return Program::kMixing;
    return Program::kNone;
}

uint32_t find_missing(const DrawSettings& s, const Draw& draw, Program program) {
    uint32_t found = 0;
    const auto miss = [&](Missing m, bool when) { found |= uint32_t(when) << unsigned(m); };
    miss(Missing::kProgram, program == Program::kNone);
    miss(Missing::kVertices, !corners_known(s, draw));
    for (int i = 0; i < 3; ++i) {
        if (!(textures_read(s) >> i & 1))
            continue;
        const TextureUnit& t = s.textures[i];
        miss(Missing::kTextureOff, !on(s, i) || !t.texels);
        if (!on(s, i))
            continue;
        miss(Missing::kTextureKind, i == 0 && t.kind != 0);
        miss(Missing::kTextureFormat, !can_decode(t.format, t.width, t.height));
        if (uses_sizes(t)) {
            miss(Missing::kSmallerSizes, t.size_bias != 0 || t.first_size > t.last_size);
            for (int size = 1; size <= t.last_size; ++size)
                miss(Missing::kSmallerSizes, !can_decode(t.format, uint32_t(t.width) >> size, uint32_t(t.height) >> size));
        }
    }
    for (int i = 0; i < 6; ++i) {
        const Stage& stage = s.stages[i];
        miss(Missing::kMixing, !known_operation(stage.combine[0]) || !known_operation(stage.combine[1]) || stage.scale[0] > 2 || stage.scale[1] > 2);
        for (int k = 0; k < inputs_of(stage.combine[0]); ++k)
            miss(Missing::kMixing, !known_color_part(stage.color_operands[k]));
        for (int k = 0; k < inputs_of(stage.combine[1]); ++k)
            miss(Missing::kMixing, stage.alpha_operands[k] > 7);
        each_input(stage, [&](uint8_t source, bool) {
            miss(Missing::kLightColors, source == 1 || source == 2);
            miss(Missing::kMixing, source > 5 && source < kKept);
        });
    }
    miss(Missing::kStencil, s.stencil.on);
    const Blend& b = s.blend;
    miss(Missing::kBlending, b.color_equation > 2 || b.alpha_equation > 2 || std::max({b.color_source, b.alpha_source, b.color_target, b.alpha_target}) > 11);
    miss(Missing::kDepthWrites, !s.depth.test && s.depth.write && s.target_writes.depth);
    return found;
}

ShaderDraw make_shader_draw(const DrawSettings& s, const Draw& draw, Program program, uint32_t height) {
    ShaderDraw out = {};
    out.program = program;
    out.rules = make_rules(s);
    // The console counts rows up from the lowest.
    out.viewport = {float(s.viewport.x), float(height) - float(s.viewport.y) - float(s.viewport.height), float(s.viewport.width), float(s.viewport.height), 0, 1};
    to_floats(s.blend.color, out.blend_color);
    for (int i = 0; i < 3; ++i) {
        const TextureUnit& t = s.textures[i];
        out.looks[i] = {t.magnify_linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST, t.minify >= 3 ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST,
                        kWraps[t.wrap_s & 3], kWraps[t.wrap_t & 3]};
        if (uses_sizes(t))
            out.looks[i].between_sizes = t.minify == 2 || t.minify == 5, out.looks[i].first_size = t.first_size, out.looks[i].last_size = t.last_size;
    }
    std::memcpy(out.vertex.rows, s.numbers.rows, sizeof out.vertex.rows);
    out.vertex.depth[0] = std::clamp(s.depth_range.offset, 0.0f, 1.0f);   // everything flat is at z 0
    out.pixel = make_pixel_numbers(s);
    out.vertices.resize(draw.count);
    for (uint32_t i = 0; i < draw.count; ++i) {
        const uint32_t index = index_at(draw, i);
        for (int k = 0; k < kProgramInputs; ++k) {
            float* const to = out.vertices[i].inputs[k];
            const VertexInput& in = s.inputs[k];
            if (!in.data) {
                std::copy(in.constant, in.constant + 4, to);
                continue;
            }
            to[3] = 1;
            for (int part = 0; part < in.count; ++part)
                to[part] = number_at(static_cast<const uint8_t*>(in.data) + size_t(index) * in.stride, in.type, part);
        }
    }
    return out;
}

}  // namespace msr::gfx
