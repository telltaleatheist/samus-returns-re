#include "platform/gfx/draw_rules.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string_view>

#include "platform/gfx/texture_decoder.h"

namespace msr::gfx {
namespace {

// A stage's sources (libctru, GPU_TEVSRC).
enum Source : uint8_t { kVertexColor = 0, kFirstLight = 1, kSecondLight = 2, kTextureSource = 3, kKept = 13, kConstant = 14, kPrevious = 15 };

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

// What a light's table can be looked up by, and its scales (libctru, GPU_LIGHTLUTINPUT and GPU_LIGHTLUTSCALER); 0: there is none.
bool known_way_in(uint8_t by) { return by == 0 || by == 2 || by == 3; }
constexpr float kTableScales[8] = {1, 2, 4, 8, 0, 0, 0.25f, 0.5f};

// The material programs' inputs, without and with a color.
constexpr uint32_t kNoColor = 0b011111011, kWithColor = 0b111111011;

// In the order of Program.
constexpr ProgramFacts kPrograms[] = {
    {nullptr, 0b111, false, false},
    {"flat_vertex", 0b111, false, false},
    {"mixing_vertex", 0b111, false, false},
    {"masked_mixing_vertex", 0b111, false, false},
    {"textured_vertex", kNoColor, true, true},
    {"standard_vertex", kNoColor, true, true},
    {"prop_vertex", kNoColor, true, true},
    {"reflecting_vertex", kNoColor, true, true},
    {"plain_vertex", kWithColor, true, true},
    {"flowing_vertex", kWithColor, true, true},
    {"effect_vertex", kWithColor, true, true},
    {"colored_vertex", kWithColor, true, true},
    {"skylit_vertex", kNoColor, true, true},
    {"shell_vertex", kNoColor, true, true},
    {"core_vertex", kWithColor, true, true},
    {"effect_pair_vertex", kWithColor, true, true},
    {"still_vertex", kWithColor, true, true},
    {"character_vertex", kNoColor, true, true},
    {"mirror_vertex", kNoColor, true, true},
    {"shield_vertex", kNoColor, true, true},
    {"screened_vertex", kWithColor, true, true},
    {"streaming_vertex", kWithColor, true, true},
    {"orb_vertex", kNoColor, true, true},
    {"effect_three_vertex", kWithColor, true, true},
    {"bubble_vertex", kNoColor, true, true},
    {"billboard_vertex", kWithColor, true, true},
    {"trial_vertex", 0b111, true, false},
};
static_assert(std::size(kPrograms) == size_t(Program::kCount));

// The programs of one line's names are the same, instruction for instruction. How many materials use each: docs/renderer.md.
constexpr struct {
    Program program;
    const char* names[14];   // the rest null. Not an initializer_list: with MSVC its names are gone before the first draw
} kNames[] = {
    {Program::kFlat, {"shader_hud"}},
    {Program::kMixing, {"pp_mixer"}},
    {Program::kMaskedMixing, {"pp_maskedmixer"}},
    {Program::kTextured, {"mp_texmtl00", "mp_texadditivemtl00"}},
    {Program::kStandard, {"mp_standardmtl00", "mp_standardemmtl00", "mp_standardtelemtl00"}},
    {Program::kProp, {"mp_standardpropmtl00"}},
    {Program::kReflecting, {"mp_samusmtl00", "mp_manicmtl00", "mp_ridleymtl00"}},
    {Program::kPlain, {"mp_vignettemtl00"}},
    {Program::kFlowing, {"mp_fluidsmtl00", "mp_fxmodelmtl00", "mp_fxmodelmtl01", "mp_fxmodelmtl02", "mp_dissolvebasemtl00", "mp_lightshaftmtl00", "mp_queenroarmtl00",
                         "mp_metroidcoreveinsmtl00", "mp_warprmtl00", "mp_fxashesmtl00", "mp_waterwavesmtl00", "mp_causticsmtl00", "mp_fxgradientmtl00",
                         "mp_watersplashmtl00"}},
    {Program::kEffect, {"mp_fxmeshmtl00"}},
    {Program::kColored, {"mp_texalphamtl00", "mp_fxspecialenergymtl00"}},
    {Program::kSkylit, {"mp_omegamtl00"}},
    {Program::kShell, {"mp_transcubemtl00"}},
    {Program::kCore, {"mp_metroidcoremtl00", "mp_dnabubblemtl00"}},
    {Program::kEffectPair, {"mp_fxmeshxt1mtl00"}},
    {Program::kStill, {"mp_dissolvemtl00", "mp_fxadditivefresnelmtl00", "mp_fxadditivefresnelmtl01", "mp_fxhighdamagemtl00", "mp_fxdamagemtl00", "mp_fxdamagemtl01",
                       "mp_addblendmtl00"}},
    {Program::kCharacter, {"mp_charactermtl00"}},
    {Program::kMirror, {"mp_standardrefmtl00"}},
    {Program::kShield, {"mp_energyshieldmtl00"}},
    {Program::kScreened, {"mp_fxmodelxt1mtl00"}},
    {Program::kStreaming, {"mp_flowadditivealphaclipmtl00"}},
    {Program::kOrb, {"mp_orbmtl00"}},
    {Program::kEffectThree, {"mp_fxmtl00"}},
    {Program::kBubble, {"mp_hazbubblemtl00"}},
    {Program::kBillboard, {"mp_billboardmtl00"}},
};

bool hands_on_normals(Program program) { return facts_of(program).hands_on_normals; }
uint32_t inputs_read(Program program) { return facts_of(program).inputs; }

uint32_t index_at(const Draw& draw, uint32_t i) {
    const uint8_t* const from = static_cast<const uint8_t*>(draw.indices);
    return draw.wide ? uint32_t(from[i * 2] | from[i * 2 + 1] << 8) : from[i];
}

// Whether every corner the indices name lies inside the bytes each input has. The last corner needs its own numbers, not a whole stride.
bool corners_known(const DrawSettings& s, const Draw& draw, Program program) {
    if (!draw.indices || draw.count % 3 != 0)
        return false;
    uint32_t last = 0;
    for (uint32_t i = 0; i < draw.count; ++i)
        last = std::max(last, index_at(draw, i));
    for (int k = 0; k < kProgramInputs; ++k) {
        if (!(inputs_read(program) >> k & 1))
            continue;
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

// The chip takes it with a sign and in 1/256, from -16 up. The part below that is cut off, downward. @ 0x005C73B4
float chip_size_bias(float bias) { return std::floor(std::clamp(bias, -16.0f, 16.0f - 1.0f / 256) * 256) / 256; }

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

// Whether all that a stage gives is what the one before it gave.
bool hands_on(const Stage& stage) {
    return stage.combine[0] == 0 && stage.combine[1] == 0 && stage.scale[0] == 0 && stage.scale[1] == 0 && stage.color_sources[0] == kPrevious && stage.alpha_sources[0] == kPrevious &&
           stage.color_operands[0] == 0 && stage.alpha_operands[0] == 0;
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
    int stages = 6;
    while (stages > 0 && hands_on(s.stages[stages - 1])) --stages;
    p.alpha_test[3] = stages;
    p.linear_looks[3] = int(textures_read(s));
    for (int i = 0; i < 3; ++i) {
        const TextureUnit& t = s.textures[i];
        if (!on(s, i)) continue;   // it gives 0, 0, 0, 0, as GraphicsCard's unread texture does
        to_floats(t.border, p.borders[i]);
        p.looks[i][0] = float(t.width);
        p.looks[i][1] = float(t.height);
        p.looks[i][2] = t.wrap_s == 1 ? 1.0f : 0.0f;
        p.looks[i][3] = t.wrap_t == 1 ? 1.0f : 0.0f;
        p.linear_looks[i] = int(t.magnify_linear) | int(t.minify >= 3) << 1;
        p.size_biases[i] = uses_sizes(t) ? chip_size_bias(t.size_bias) : 0.0f;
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

void set_lights(const Lighting& l, LightTables& tables, LightNumbers& n) {
    const auto to_parts = [](const uint8_t (&from)[3], float (&to)[4], float last) {
        for (int i = 0; i < 3; ++i)
            to[i] = float(from[i]) / 255;
        to[3] = last;
    };
    const LightTable* const from[3] = {&l.highlights[0], &l.highlights[1], &l.fresnel};
    for (int i = 0; i < 3; ++i) {
        std::copy(std::begin(from[i]->steps), std::end(from[i]->steps), tables.steps[i]);
        n.table_uses[i][0] = from[i]->on;
        n.table_uses[i][1] = from[i]->looked_up_by;
        n.table_uses[i][2] = kTableScales[from[i]->scale & 7];
    }
    std::copy(std::begin(l.falloff), std::end(l.falloff), tables.steps[3]);
    to_parts(l.overall, n.overall, l.count);
    n.uses[0] = 1;
    n.uses[1] = l.fresnel_alpha[0];
    n.uses[2] = l.fresnel_alpha[1];
    for (int i = 0; i < l.count; ++i) {
        const Light& light = l.lights[l.order[i] & 7];
        std::copy(light.place, light.place + 3, n.places[i]);
        n.places[i][3] = light.is_point;
        to_parts(light.diffuse, n.diffuse[i], light.falls_off);
        to_parts(light.highlights[0], n.first[i], light.falloff_offset);
        to_parts(light.highlights[1], n.second[i], light.falloff_scale);
    }
}

}  // namespace

const char* message_key(Missing missing) {
    static constexpr const char* kKeys[] = {
        "not_drawn.program", "not_drawn.vertices", "not_drawn.texture_kind", "not_drawn.texture_format", "not_drawn.no_texture",
        "not_drawn.smaller_sizes", "not_drawn.light_colors", "not_drawn.mixing",
        "not_drawn.too_many_lights", "not_drawn.spot_lights", "not_drawn.light_shadows", "not_drawn.bumps", "not_drawn.geometry_factors", "not_drawn.light_tables",
        "not_drawn.stencil", "not_drawn.blending", "not_drawn.depth_writes"};
    static_assert(std::size(kKeys) == size_t(Missing::kCount));
    return kKeys[size_t(missing)];
}

bool takes_light(const DrawSettings& settings) {
    bool takes = false;
    for (const Stage& stage : settings.stages)
        each_input(stage, [&](uint8_t source, bool) { takes |= source == kFirstLight || source == kSecondLight; });
    return takes;
}

uint32_t textures_read(const DrawSettings& settings) {
    uint32_t read = 0;
    for (const Stage& stage : settings.stages)
        each_input(stage, [&](uint8_t source, bool) {
            if (source >= kTextureSource && source < kTextureSource + 3)
                read |= uint32_t(on(settings, source - kTextureSource)) << (source - kTextureSource);
        });
    return read;
}

Program find_program(const char* name) {
    const std::string_view whole = name ? name : "", end = "_ctr";
    if (!whole.ends_with(end))
        return Program::kNone;
    for (const auto& one : kNames)
        for (const char* const known : one.names)
            if (known && whole.substr(0, whole.size() - end.size()) == known)
                return one.program;
    return Program::kNone;
}

const ProgramFacts& facts_of(Program program) { return kPrograms[size_t(program)]; }

int unreadable_size(const DrawSettings& s, int unit) {
    const TextureUnit& t = s.textures[unit];
    if (!on(s, unit)) return -1;
    for (int size = 0; size <= (uses_sizes(t) ? t.last_size : 0); ++size)
        if (!can_decode(t.format, uint32_t(t.width) >> size, uint32_t(t.height) >> size)) return size;
    return -1;
}

uint32_t find_missing(const DrawSettings& s, const Draw& draw, Program program) {
    uint32_t found = 0;
    const auto miss = [&](Missing m, bool when) { found |= uint32_t(when) << unsigned(m); };
    miss(Missing::kProgram, program == Program::kNone);
    miss(Missing::kVertices, !corners_known(s, draw, program));
    for (int i = 0; i < 3; ++i) {
        if (!(textures_read(s) >> i & 1))
            continue;
        const TextureUnit& t = s.textures[i];
        miss(Missing::kNoTexture, !t.texels);
        miss(Missing::kTextureKind, i == 0 && t.kind != 0);
        const int unreadable = unreadable_size(s, i);
        miss(Missing::kTextureFormat, unreadable == 0);
        miss(Missing::kSmallerSizes, unreadable > 0 || (uses_sizes(t) && t.first_size > t.last_size));
    }
    for (int i = 0; i < 6; ++i) {
        const Stage& stage = s.stages[i];
        miss(Missing::kMixing, !known_operation(stage.combine[0]) || !known_operation(stage.combine[1]) || stage.scale[0] > 2 || stage.scale[1] > 2);
        for (int k = 0; k < inputs_of(stage.combine[0]); ++k)
            miss(Missing::kMixing, !known_color_part(stage.color_operands[k]));
        for (int k = 0; k < inputs_of(stage.combine[1]); ++k)
            miss(Missing::kMixing, stage.alpha_operands[k] > 7);
        each_input(stage, [&](uint8_t source, bool) {
            miss(Missing::kMixing, source > 5 && source < kKept);
        });
    }
    if (takes_light(s)) {
        const Lighting& l = s.lighting;
        miss(Missing::kLightColors, program != Program::kNone && !hands_on_normals(program));
        miss(Missing::kTooManyLights, l.count > std::size(l.lights));
        miss(Missing::kBumps, l.bumps);
        for (const LightTable* table : {&l.highlights[0], &l.highlights[1], &l.fresnel})
            miss(Missing::kLightTables, table->on && (table->from_minus_one || !known_way_in(table->looked_up_by) || kTableScales[table->scale & 7] == 0 || table->scale > 7));
        for (size_t i = 0; i < std::min<size_t>(l.count, std::size(l.lights)); ++i) {
            const Light& light = l.lights[l.order[i] & 7];
            miss(Missing::kSpotLights, light.is_spot);
            miss(Missing::kLightShadows, light.casts_shadow);
            miss(Missing::kGeometryFactors, light.weakens_highlights[0] || light.weakens_highlights[1]);
        }
    }
    miss(Missing::kStencil, s.stencil.on);
    const Blend& b = s.blend;
    miss(Missing::kBlending, b.color_equation > 2 || b.alpha_equation > 2 || std::max({b.color_source, b.alpha_source, b.color_target, b.alpha_target}) > 11);
    miss(Missing::kDepthWrites, !s.depth.test && s.depth.write && s.target_writes.depth);
    return found;
}

void keep_what_is_hidden(SDL_GPUColorTargetBlendState& blend) {
    const SDL_GPUBlendFactor below = blend.dst_color_blendfactor;
    if (below == SDL_GPU_BLENDFACTOR_ZERO) return;   // all of it: the drawn one's own
    const bool hides = below == SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = hides ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ZERO;   // light that is added hides nothing
    blend.dst_alpha_blendfactor = hides ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
}

std::vector<Way> ways_at_start() {
    const auto mixed = [](uint8_t from, uint8_t below, int alpha_from = -1, int alpha_below = -1) {
        DrawSettings s = {};
        s.blend.color_source = from, s.blend.color_target = below;
        s.blend.alpha_source = alpha_from < 0 ? from : uint8_t(alpha_from), s.blend.alpha_target = alpha_below < 0 ? below : uint8_t(alpha_below);
        s.depth.color_mask = 15, s.target_writes.color = true;
        return make_rules(s);
    };
    std::vector<Way> out;
    const auto ready = [&out](const Way& way) {
        if (!is_ready(out, way)) out.push_back(way);
    };
    for (size_t i = 0; i < size_t(Program::kCount); ++i)
        if (const ProgramFacts& facts = facts_of(Program(i)); facts.entry) ready({Program(i), facts.is_material, mixed(1, 0)});
    // By the console's numbers (kFactors): over what is there, added to it, and both with colors that have their alpha in them already.
    const PixelRules over = mixed(6, 7), added = mixed(6, 1), over_whole = mixed(1, 7), added_whole = mixed(1, 1);
    for (const PixelRules& each : {over, added, over_whole, added_whole}) ready({Program::kStandard, true, each});
    for (PixelRules each : {mixed(1, 0), over, added}) {   // a pixel that keeps its depth too is another to NVIDIA's Vulkan driver
        each.depth_stencil.enable_depth_test = each.depth_stencil.enable_depth_write = true;
        ready({Program::kStandard, true, each});
    }
    for (const PixelRules& each : {over, added}) {
        ready({Program::kFlat, false, each});
        PixelRules seen_through = each;   // the touch screen's, when it lies over the game's picture
        keep_what_is_hidden(seen_through.blend);
        ready({Program::kFlat, false, seen_through});
    }
    ready({Program::kFlat, false, over_whole});           // GameWindow::draw_touch
    ready({Program::kFlat, false, mixed(6, 7, 0, 1)});    // GameWindow::draw_picture
    return out;
}

bool is_ready(const std::vector<Way>& made, const Way& asked) {
    bool has_program = false, has_mixing = false;
    PixelRules mixing = {}, other = {};
    mixing.blend = asked.rules.blend, mixing.depth_stencil.enable_depth_write = asked.rules.depth_stencil.enable_depth_write;
    for (const Way& each : made) {
        other.blend = each.rules.blend, other.depth_stencil.enable_depth_write = each.rules.depth_stencil.enable_depth_write;
        has_program = has_program || each.program == asked.program;
        has_mixing = has_mixing || (each.by_distance == asked.by_distance && other == mixing);
    }
    return has_program && has_mixing;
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
    out.vertex.depth[1] = s.depth_range.scale;
    out.vertex.depth[2] = s.depth_range.offset;
    out.by_distance = facts_of(program).is_material && s.depth_range.by_w;   // what is flat has the same depth either way: its w is 1
    out.vertex.depth[3] = out.by_distance;
    out.vertex.switches[0] = s.numbers.switches;
    std::copy(std::begin(s.numbers.loops[0]), std::end(s.numbers.loops[0]), out.vertex.switches + 1);
    out.pixel = make_pixel_numbers(s);
    if (takes_light(s))
        set_lights(s.lighting, out.light_tables, out.lights);
    out.vertices.resize(draw.count);
    for (uint32_t i = 0; i < draw.count; ++i) {
        const uint32_t index = index_at(draw, i);
        for (int k = 0; k < kProgramInputs; ++k) {
            if (!(inputs_read(program) >> k & 1))
                continue;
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
