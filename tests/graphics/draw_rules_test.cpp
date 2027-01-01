// What becomes of the game's settings before a graphics card is asked: what is left out and why, and the numbers handed on.
#include "platform/gfx/draw_rules.h"
#include "platform/gfx/slow_card.h"

#include <cstring>
#include <functional>

#include "check.h"
#include "platform/gfx/graphics_card.h"
#include "platform/text/strings.h"

using namespace msr::gfx;

namespace {

const uint8_t kTexels[256] = {};
const Quad kQuad({1, 1, 1, 1});

// The menus' setup: five stages on one texture, and the kept color.
DrawSettings menu_settings() {
    DrawSettings s = plain_settings(240, 400);
    s.textures[0] = {0, kTexels, 8, 8, 0, 0, 0, false, 0, 0, 0, 0, {}};
    const auto stage = [&](int i, uint8_t how, std::array<uint8_t, 3> color, std::array<uint8_t, 3> alpha) {
        s.stages[i].combine[0] = s.stages[i].combine[1] = how;
        std::copy(color.begin(), color.end(), s.stages[i].color_sources);
        std::copy(alpha.begin(), alpha.end(), s.stages[i].alpha_sources);
    };
    stage(0, 1, {0, 3, 3}, {0, 3, 14});
    stage(1, 1, {15, 14, 3}, {15, 14, 14});
    stage(4, 4, {13, 15, 14}, {13, 15, 14});
    s.stages[4].color_operands[2] = 4;
    s.stages[4].alpha_operands[2] = 2;
    s.stage_buffer.keeps_color[1] = s.stage_buffer.keeps_alpha[1] = true;
    return s;
}

uint32_t missing_of(DrawSettings s) {
    const Draw d = kQuad.draw(s);
    return find_missing(s, d, Program::kFlat);
}

void left_out() {
    same("the menus' setup", missing_of(menu_settings()), 0);
    const struct {
        Missing what;
        std::function<void(DrawSettings&, Draw&)> change;
    } cases[] = {
        {Missing::kVertices, [](DrawSettings& s, Draw&) { s.inputs[0].count = 0; }},
        {Missing::kVertices, [](DrawSettings& s, Draw&) { s.inputs[2].count = 0; }},
        {Missing::kVertices, [](DrawSettings& s, Draw&) { s.inputs[1].count = 5; }},
        {Missing::kVertices, [](DrawSettings& s, Draw&) { s.inputs[1].type = 4; }},
        {Missing::kVertices, [](DrawSettings&, Draw& d) { d.count = 5; }},
        {Missing::kVertices, [](DrawSettings&, Draw& d) { d.indices = nullptr; }},
        {Missing::kTextureKind, [](DrawSettings& s, Draw&) { s.textures[0].kind = 1; }},
        {Missing::kTextureFormat, [](DrawSettings& s, Draw&) { s.textures[0].format = 2; }},
        {Missing::kTextureFormat, [](DrawSettings& s, Draw&) { s.textures[0].width = 9; }},
        {Missing::kNoTexture, [](DrawSettings& s, Draw&) { s.textures[0].texels = nullptr; }},
        {Missing::kSmallerSizes, [](DrawSettings& s, Draw&) { s.textures[0].minify = 4, s.textures[0].last_size = 1; }},
        {Missing::kSmallerSizes, [](DrawSettings& s, Draw&) { s.textures[0].width = s.textures[0].height = 32, s.textures[0].minify = 4, s.textures[0].last_size = 2, s.textures[0].first_size = 3; }},
        {Missing::kLightColors, [](DrawSettings& s, Draw&) { s.stages[0].alpha_sources[0] = 1; }},
        {Missing::kLightColors, [](DrawSettings& s, Draw&) { s.stages[4].color_sources[2] = 2; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].combine[0] = 6; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].combine[1] = 7; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].scale[1] = 3; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].color_sources[0] = 6; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].color_operands[0] = 6; }},
        {Missing::kMixing, [](DrawSettings& s, Draw&) { s.stages[3].alpha_operands[0] = 8; }},
        {Missing::kStencil, [](DrawSettings& s, Draw&) { s.stencil.on = true; }},
        {Missing::kBlending, [](DrawSettings& s, Draw&) { s.blend.alpha_equation = 3; }},
        {Missing::kBlending, [](DrawSettings& s, Draw&) { s.blend.color_target = 12; }},
        {Missing::kDepthWrites, [](DrawSettings& s, Draw&) { s.depth.write = true; }},
    };
    int number = 0;
    for (const auto& c : cases) {
        DrawSettings s = menu_settings();
        Draw d = kQuad.draw(s);
        c.change(s, d);
        const uint32_t wanted = 1u << unsigned(c.what);
        if (const uint32_t got = find_missing(s, d, Program::kFlat); got != wanted) {
            std::printf("case %d of what is left out: %X, not %X\n", number, got, wanted);
            ++failures;
        }
        ++number;
    }
    // An input that its operation doesn't use may name anything.
    DrawSettings s = menu_settings();
    s.stages[0].color_sources[2] = 1;
    s.stages[5].color_sources[1] = 5;
    same("inputs that aren't used", missing_of(s), 0);
    for (const uint8_t minify : std::array<uint8_t, 4>{1, 2, 4, 5}) {
        s.textures[0].minify = minify;
        same("smaller sizes of a texture that has none", missing_of(s), 0);
    }
    s.textures[0].width = s.textures[0].height = 32, s.textures[0].last_size = 2;
    same("smaller sizes", missing_of(s), 0);
    same("the textures read", textures_read(s), 1);
    s.stages[5].color_sources[0] = 4;
    same("one that is off", missing_of(s), 0);
    same("the textures read beside one that is off", textures_read(s), 1);
    s.textures[0].kind = 5;
    same("the first one off", missing_of(s), 0);
    same("the textures read with all off", textures_read(s), 0);
}

// What the lights may ask for that ours can't do, and only when a stage takes their colors.
void lights_left_out() {
    const struct {
        Missing what;
        std::function<void(Lighting&)> change;
    } cases[] = {
        {Missing::kTooManyLights, [](Lighting& l) { l.count = 9; }},
        {Missing::kSpotLights, [](Lighting& l) { l.lights[1].is_spot = true; }},
        {Missing::kLightShadows, [](Lighting& l) { l.lights[1].casts_shadow = true; }},
        {Missing::kGeometryFactors, [](Lighting& l) { l.lights[0].weakens_highlights[1] = true; }},
        {Missing::kBumps, [](Lighting& l) { l.bumps = true; }},
        {Missing::kLightTables, [](Lighting& l) { l.highlights[1].on = l.highlights[1].from_minus_one = true; }},
        {Missing::kLightTables, [](Lighting& l) { l.highlights[0].on = true, l.highlights[0].looked_up_by = 1; }},
        {Missing::kLightTables, [](Lighting& l) { l.fresnel.on = true, l.fresnel.scale = 4; }},
    };
    for (const auto& c : cases) {
        DrawSettings s = menu_settings();
        s.lighting.count = 2;
        c.change(s.lighting);
        const Draw d = kQuad.draw(s);
        same("lights that nothing takes", find_missing(s, d, Program::kTrial), 0);
        s.stages[3].alpha_sources[0] = 2;
        same("what the lights ask for", find_missing(s, d, Program::kTrial), 1ll << unsigned(c.what));
    }
    DrawSettings s = menu_settings();
    s.stages[3].color_sources[0] = 1;
    s.lighting.count = 8;
    s.lighting.lights[7].is_point = true;
    s.lighting.fresnel.from_minus_one = true;   // a table that is off may say anything
    const Draw d = kQuad.draw(s);
    same("eight lights", find_missing(s, d, Program::kTrial), 0);
    const ShaderDraw r = make_shader_draw(s, d, Program::kTrial, 400);
    CHECK(r.lights.uses[0] == 1 && r.lights.overall[3] == 8 && r.lights.places[7][3] == 1 && r.lights.places[6][3] == 0);
}

void programs_and_corners() {
    CHECK(find_program("shader_hud_ctr") == Program::kFlat && find_program("pp_mixer_ctr") == Program::kMixing && find_program("pp_maskedmixer_ctr") == Program::kMaskedMixing);
    CHECK(find_program("hud_ctr") == Program::kNone && find_program("") == Program::kNone && find_program(nullptr) == Program::kNone);
    DrawSettings s = menu_settings();
    Draw d = kQuad.draw(s);
    same("a program without one of ours", find_missing(s, d, Program::kNone), 1u << unsigned(Missing::kProgram));
    // The last corner ends exactly where the bytes do, though a whole stride wouldn't fit; one byte less and the draw is refused.
    const uint32_t vertices = 1u << unsigned(Missing::kVertices);
    static constexpr uint32_t kSizes[] = {1, 1, 2, 4};
    for (uint8_t type = 0; type < 4; ++type)
        for (uint8_t count = 1; count <= 4; ++count)
            for (const uint32_t stride : {0u, 20u}) {
                s.inputs[1] = {count, type, kTexels, stride, 3 * stride + count * kSizes[type], {}};
                same("corners that just fit", find_missing(s, d, Program::kFlat), 0);
                --s.inputs[1].bytes;
                same("corners one byte too far", find_missing(s, d, Program::kFlat), vertices);
            }
    s.inputs[1] = {4, 3, nullptr, 0, 0, {1, 1, 1, 1}};
    same("a constant needs no bytes", find_missing(s, d, Program::kFlat), 0);
    // So far that 32 bits can't count it; and a wide index's high byte counts.
    s.inputs[1] = {1, 1, kTexels, 0x55555556, 200, {}};
    same("a stride past 32 bits", find_missing(s, d, Program::kFlat), vertices);
    s.inputs[1] = {1, 1, kTexels, 1, 200, {}};
    const uint8_t wide[6] = {0, 0, 1, 0, 1, 1};
    d = {wide, 3, true};
    s.inputs[0].bytes = s.inputs[2].bytes = 0x10000;
    same("a wide index past the end", find_missing(s, d, Program::kFlat), vertices);
}

void named(const char* strings) {
    msr::Strings table;
    CHECK(table.load(strings));
    for (int i = 0; i < int(Missing::kCount); ++i)
        CHECK(table.text({message_key(Missing(i)), {{"count", "3"}}}).find("3") != std::string::npos);
}

void handed_on() {
    DrawSettings s = menu_settings();
    s.viewport = {10, 30, 100, 50};
    s.blend = {1, 2, 6, 6, 7, 1, {51, 102, 153, 204}};
    s.depth = {true, true, 4, 7};
    s.cull = 2;
    s.depth_range = {false, -1, 0.25f};
    const uint8_t wide[12] = {2, 0, 1, 0, 0, 1};
    std::vector<int16_t> places(2 * 257, 0);
    places[4] = -7, places[5] = 300, places[512] = 12;
    const Draw d = {wide, 3, true};
    s.inputs[0] = {2, 2, places.data(), 4, uint32_t(places.size() * 2), {}};
    s.inputs[1] = {1, 0, places.data(), 0, 1, {}};
    s.inputs[2] = {2, 3, nullptr, 0, 0, {5, 6, 7, 8}};
    ShaderDraw r = make_shader_draw(s, d, Program::kFlat, 400);
    CHECK(r.viewport.x == 10 && r.viewport.y == 320 && r.viewport.w == 100 && r.viewport.h == 50);
    CHECK(r.rules.blend.color_blend_op == SDL_GPU_BLENDOP_SUBTRACT && r.rules.blend.alpha_blend_op == SDL_GPU_BLENDOP_REVERSE_SUBTRACT);
    CHECK(r.rules.blend.src_color_blendfactor == SDL_GPU_BLENDFACTOR_SRC_ALPHA && r.rules.blend.dst_color_blendfactor == SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
    CHECK(r.rules.blend.src_alpha_blendfactor == SDL_GPU_BLENDFACTOR_SRC_ALPHA && r.rules.blend.dst_alpha_blendfactor == SDL_GPU_BLENDFACTOR_ONE);
    CHECK(r.rules.blend.color_write_mask == 7 && r.blend_color[0] == 0.2f && r.blend_color[3] == 0.8f);
    CHECK(r.rules.depth_stencil.enable_depth_test && r.rules.depth_stencil.enable_depth_write);
    CHECK(r.rules.depth_stencil.compare_op == SDL_GPU_COMPAREOP_LESS && r.rules.cull == SDL_GPU_CULLMODE_BACK && r.vertex.depth[0] == 0.25f);
    CHECK(r.vertices.size() == 3 && r.vertices[0].inputs[0][0] == -7 && r.vertices[0].inputs[0][1] == 300 && r.vertices[2].inputs[0][0] == 12);
    CHECK(r.vertices[1].inputs[0][2] == 0 && r.vertices[1].inputs[0][3] == 1 && r.vertices[0].inputs[2][0] == 5 && r.vertices[2].inputs[2][3] == 8);
    s.target_writes = {false, false, false};
    s.cull = 1;
    r = make_shader_draw(s, d, Program::kFlat, 400);
    CHECK(r.rules.blend.color_write_mask == 0 && !r.rules.depth_stencil.enable_depth_write && r.rules.cull == SDL_GPU_CULLMODE_FRONT);
}

// A material's program: other inputs, a depth of its own, and normals.
void materials() {
    CHECK(find_program("mp_texmtl00_ctr") == Program::kTextured && find_program("mp_texadditivemtl00_ctr") == Program::kTextured);
    CHECK(find_program("mp_samusmtl00_ctr") == Program::kReflecting && find_program("mp_waterwavesmtl00_ctr") == Program::kFlowing);
    for (const char* const unknown : {"mp_texmtl00", "_ctr", "", "mp_texmtl00_ctr_ctr"}) CHECK(find_program(unknown) == Program::kNone);
    CHECK(find_program(nullptr) == Program::kNone);
    DrawSettings s = menu_settings();
    const Draw d = kQuad.draw(s);
    for (const int input : {0, 1, 3, 4, 5, 6, 7}) s.inputs[input] = {4, 3, nullptr, 0, 0, {float(input), 0, 0, 1}};
    s.inputs[2].count = 0;   // the program has no 2
    s.stages[0].color_sources[0] = 1;
    same("a material", find_missing(s, d, Program::kTextured), 0);
    for (const int input : {0, 1, 3, 4, 5, 6, 7}) {
        DrawSettings less = s;
        less.inputs[input].count = 0;
        same("a material that lacks an input", find_missing(less, d, Program::kTextured), 1u << unsigned(Missing::kVertices));
    }
    same("one with colors that has none", find_missing(s, d, Program::kFlowing), 1u << unsigned(Missing::kVertices));
    s.depth_range = {false, -0.5f, 0.75f};
    s.numbers.switches = 0x118;
    for (uint8_t i = 0; i < 3; ++i) s.numbers.loops[0][i] = uint8_t(i + 4);
    const ShaderDraw r = make_shader_draw(s, d, Program::kTextured, 400);
    CHECK(r.vertex.depth[1] == -0.5f && r.vertex.depth[2] == 0.75f && r.vertex.switches[0] == 0x118);
    CHECK(r.vertex.switches[1] == 4 && r.vertex.switches[2] == 5 && r.vertex.switches[3] == 6);
    CHECK(r.vertices[0].inputs[7][0] == 7 && r.vertices[5].inputs[3][0] == 3);
    CHECK(!r.by_distance && r.vertex.depth[3] == 0);
    s.depth_range.by_w = true;
    same("depth by distance", find_missing(s, d, Program::kTextured), 0);
    const ShaderDraw far = make_shader_draw(s, d, Program::kTextured, 400);
    CHECK(far.by_distance && far.vertex.depth[3] == 1);
    s.stages[0].color_sources[0] = 0;
    s.inputs[2] = s.inputs[1];
    same("depth by distance of something flat", find_missing(s, d, Program::kFlat), 0);
    CHECK(!make_shader_draw(s, d, Program::kFlat, 400).by_distance);
}

// The same rules whatever lies between their fields; other rules when any one field differs.
void rules_compared() {
    PixelRules a = {}, b = {};
    fill_padding(a, 0);
    fill_padding(b, 0xA5);
    CHECK(a == b);
    int field = 0;
    const auto differs = [&](auto change) {
        PixelRules c = a;
        change(c);
        ++field;
        if (c == a) {
            std::printf("field %d of the rules isn't compared\n", field);
            ++failures;
        }
    };
    differs([](PixelRules& r) { r.cull = SDL_GPU_CULLMODE_BACK; });
    differs([](PixelRules& r) { r.blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE; });
    differs([](PixelRules& r) { r.blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE; });
    differs([](PixelRules& r) { r.blend.color_blend_op = SDL_GPU_BLENDOP_ADD; });
    differs([](PixelRules& r) { r.blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE; });
    differs([](PixelRules& r) { r.blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE; });
    differs([](PixelRules& r) { r.blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD; });
    differs([](PixelRules& r) { r.blend.color_write_mask = 1; });
    differs([](PixelRules& r) { r.blend.enable_blend = true; });
    differs([](PixelRules& r) { r.blend.enable_color_write_mask = true; });
    differs([](PixelRules& r) { r.depth_stencil.compare_op = SDL_GPU_COMPAREOP_LESS; });
    differs([](PixelRules& r) { r.depth_stencil.compare_mask = 1; });
    differs([](PixelRules& r) { r.depth_stencil.write_mask = 1; });
    differs([](PixelRules& r) { r.depth_stencil.enable_depth_test = true; });
    differs([](PixelRules& r) { r.depth_stencil.enable_depth_write = true; });
    differs([](PixelRules& r) { r.depth_stencil.enable_stencil_test = true; });
    for (SDL_GPUStencilOpState SDL_GPUDepthStencilState::* side : {&SDL_GPUDepthStencilState::front_stencil_state, &SDL_GPUDepthStencilState::back_stencil_state}) {
        differs([=](PixelRules& r) { (r.depth_stencil.*side).fail_op = SDL_GPU_STENCILOP_ZERO; });
        differs([=](PixelRules& r) { (r.depth_stencil.*side).pass_op = SDL_GPU_STENCILOP_ZERO; });
        differs([=](PixelRules& r) { (r.depth_stencil.*side).depth_fail_op = SDL_GPU_STENCILOP_ZERO; });
        differs([=](PixelRules& r) { (r.depth_stencil.*side).compare_op = SDL_GPU_COMPAREOP_LESS; });
    }
}

// 2 wide and 3 high lying down: each row runs up the screen, the first row at the left.
void stood_up() {
    Image lying{2, 3, {}};
    for (uint8_t i = 0; i < 6; ++i)
        lying.rgba.insert(lying.rgba.end(), {i, i, i, i});
    const Image up = lying.upright();
    CHECK(up.width == 3 && up.height == 2);
    const uint8_t wanted[6] = {1, 3, 5, 0, 2, 4};
    for (size_t i = 0; i < 6; ++i)
        same("a picture stood up", up.rgba[i * 4], wanted[i]);
}

}  // namespace

// A picture keeps its proportions in any window.
void fits() {
    const struct { int width, height; Rect wanted; } cases[] = {
        {400, 480, {0, 0, 400, 480}}, {1200, 960, {200, 0, 800, 960}}, {800, 2000, {0, 520, 800, 960}}, {401, 480, {0, 0, 400, 480}}, {10, 0, {5, 0, 0, 0}}, {100000, 48000, {30000, 0, 40000, 48000}}};
    for (const auto& c : cases) {
        const Rect got = fitted(400, 480, c.width, c.height);
        same("the left of a fitted picture", got.x, c.wanted.x);
        same("its top", got.y, c.wanted.y);
        same("its width", got.width, c.wanted.width);
        same("its height", got.height, c.wanted.height);
    }
}

// A card that falls behind for seconds is told of once for each time; one that does so now and then isn't, nor is a program that stood still.
void slow_cards() {
    constexpr uint64_t kMs = 1'000'000;
    const auto told_at = [](uint64_t each, int late_in, int of, int pictures) {   // the picture at which it is first told of; 0: never
        SlowCard card;
        for (int i = 1; i <= pictures; ++i)
            if (card.see(uint64_t(i) * each * kMs, i % of < late_in)) return i;
        return 0;
    };
    same("always late", told_at(40, 1, 1, 200), 126);
    same("late each other time, as each picture is shown twice", told_at(20, 1, 2, 1000), 416);
    same("late one time in six", told_at(33, 1, 6, 20000), 0);
    same("never late", told_at(33, 0, 1, 20000), 0);
    same("a long stop", told_at(10'000, 1, 1, 19), 0);
    SlowCard card;
    int told = 0;
    for (uint64_t i = 1; i <= 226; ++i) told += card.see(i * 40 * kMs, true);
    same("told of again once it goes on", told, 3);
    card.begin_anew();
    told = 0;
    for (uint64_t i = 1; i <= 125; ++i) told += card.see((1000 + i) * 40 * kMs, true);
    same("nothing counts while the window settles", told, 0);
    same("but after that", card.see(1126 * 40 * kMs, true), true);
    card.begin_anew();
    told = 0;
    for (uint64_t i = 1; i <= 500; ++i) told += card.see((2000 + i) * 40 * kMs, true, true);
    same("nothing counts while programs of their own are made", told, 0);
    for (uint64_t i = 1; i <= 125; ++i) told += card.see((2500 + i) * 40 * kMs, true);
    same("and then the time to settle comes first", told, 0);
    for (uint64_t i = 126; i <= 150; ++i) told += card.see((2500 + i) * 40 * kMs, true, true);
    same("nor while more are made later", told, 0);
    same("what was late before still counts after that", card.see(2651 * 40 * kMs, true), true);
}

// How much finer a card could draw: by what most of its pictures took, as far as all fit, and seldom asked again once none does.
void time_to_spare() {
    constexpr uint64_t kSecond = 1'000'000'000, kTen = 10'000;
    const auto fits = [&](SpareTime& spare, uint64_t now, int long_ones, uint64_t us, int times, int most) {
        int got = times;
        for (int i = 0; i < SpareTime::kPictures && got == times; ++i) got = spare.see(now, i < long_ones ? 20 * kTen * 1000 : us * 1000, times, most);
        return got;
    };
    const auto at_first = [&](int long_ones, uint64_t us, int times = 4, int most = 9) { SpareTime spare; return fits(spare, kSecond, long_ones, us, times, most); };
    same("a fast card", at_first(0, 2190), 9);
    same("one a little slower", at_first(0, 2200), 8);
    same("no further than fills the window", at_first(0, 500, 4, 6), 6);
    same("one that has room for one more", at_first(0, 7110), 5);
    same("and one that hasn't", at_first(0, 7112), 4);
    same("from 8 to 9", at_first(0, 8770, 8), 9);
    same("a few that took long", at_first(SpareTime::kOver, 2000), 9);
    same("more of them", at_first(SpareTime::kOver + 1, 2000), 4);
    SpareTime spare;
    same("not at once", spare.wants(kSecond), false);
    same("nor before the window has settled", spare.wants(4 * kSecond - 1), false);
    same("but then", spare.wants(4 * kSecond), true);
    for (int i = 0; i <= SpareTime::kOver; ++i) same("too slow", spare.see(4 * kSecond, kSecond, 4, 9), 4);   // it is seen after so few
    same("then it rests", spare.wants(14 * kSecond - 1), false);
    same("for ten seconds", spare.wants(14 * kSecond), true);
    for (int i = 0; i <= SpareTime::kOver; ++i) spare.see(14 * kSecond, kSecond, 4, 9);
    same("and twice as long the next time", spare.wants(34 * kSecond - 1), false);
    same("no longer", spare.wants(34 * kSecond), true);
    same("finer", fits(spare, 34 * kSecond, 0, 2190, 4, 7), 7);
    same("and then it settles first", spare.wants(35 * kSecond), false);
    same("and is timed again", spare.wants(38 * kSecond), true);
    for (int i = 0; i < SpareTime::kPictures - 1; ++i) spare.see(38 * kSecond, kSecond / 1000, 7, 9);
    spare.begin_anew();
    same("another window", spare.see(38 * kSecond, kSecond / 1000, 7, 9), 7);
}

// How many stages are worked out, and which textures are read: what comes after only hands on the color.
void what_a_pixel_takes() {
    DrawSettings s = menu_settings();
    const Draw d = kQuad.draw(s);
    const auto stages = [&] { return make_shader_draw(s, d, Program::kFlat, 400).pixel.alpha_test[3]; };
    same("stages of the menus' setup", stages(), 5);
    same("the textures it reads", make_shader_draw(s, d, Program::kFlat, 400).pixel.linear_looks[3], 1);
    for (Stage& each : s.stages) each = {}, each.color_sources[0] = each.alpha_sources[0] = 15;
    same("no stage does anything", stages(), 0);
    same("no texture is read", make_shader_draw(s, d, Program::kFlat, 400).pixel.linear_looks[3], 0);
    const std::function<void(Stage&)> changes[] = {[](Stage& g) { g.combine[0] = 1; }, [](Stage& g) { g.combine[1] = 1; }, [](Stage& g) { g.scale[0] = 1; }, [](Stage& g) { g.scale[1] = 1; },
                                                   [](Stage& g) { g.color_sources[0] = 0; }, [](Stage& g) { g.alpha_sources[0] = 14; }, [](Stage& g) { g.color_operands[0] = 1; }, [](Stage& g) { g.alpha_operands[0] = 1; }};
    int number = 0;
    for (const auto& change : changes) {
        const Stage before = s.stages[3];
        change(s.stages[3]);
        same(("a fourth stage that does something, " + std::to_string(number++)).c_str(), stages(), 4);
        s.stages[3] = before;
    }
}

// What a card is asked to make before the first picture: every program, and every mixing that the game's flat drawing and our own window ask for.
void ready_at_start() {
    const std::vector<Way> made = ways_at_start();
    const auto asked = [](Program program, std::array<uint8_t, 4> factors, bool seen_through = false) {
        DrawSettings s = plain_settings(8, 8);
        s.blend.color_source = factors[0], s.blend.color_target = factors[1], s.blend.alpha_source = factors[2], s.blend.alpha_target = factors[3];
        s.depth = {true, true, 6, 15}, s.cull = 2, s.depth_range.by_w = true;
        Way way = {program, false, {}};
        const ShaderDraw draw = make_shader_draw(s, {}, program, 8);
        way.by_distance = draw.by_distance, way.rules = draw.rules;
        way.rules.depth_stencil.enable_depth_write = draw.by_distance;   // nothing flat does
        if (seen_through) keep_what_is_hidden(way.rules.blend);
        return way;
    };
    for (int i = 1; i < int(Program::kCount); ++i)
        if (!is_ready(made, asked(Program(i), {1, 0, 1, 0}))) std::printf("program %d isn't ready\n", i), ++failures;
    for (const auto& factors : {std::array<uint8_t, 4>{1, 0, 1, 0}, {6, 7, 6, 7}, {6, 1, 6, 1}})
        for (const bool seen_through : {false, true}) CHECK(is_ready(made, asked(Program::kFlat, factors, seen_through)));
    CHECK(is_ready(made, asked(Program::kFlat, {1, 7, 1, 7})) && is_ready(made, asked(Program::kFlat, {6, 7, 0, 1})));   // GameWindow's
    Way whole = asked(Program::kProp, {1, 1, 1, 1});
    whole.rules.depth_stencil.enable_depth_write = false;
    CHECK(!is_ready(made, asked(Program::kFlat, {1, 1, 1, 1})) && is_ready(made, whole));   // each pixel program has its own
    CHECK(is_ready(made, asked(Program::kProp, {6, 7, 6, 7})) && is_ready(made, asked(Program::kProp, {6, 1, 6, 1})));
    Way keeps_depth = asked(Program::kProp, {1, 0, 1, 0}), flat = asked(Program::kFlat, {6, 7, 6, 7});
    CHECK(keeps_depth.rules.depth_stencil.enable_depth_write && !is_ready({made.begin(), made.begin() + 26}, keeps_depth));   // one for each program alone
    flat.rules.depth_stencil.enable_depth_write = true;
    CHECK(!is_ready(made, flat));
    CHECK(!is_ready({asked(Program::kFlat, {1, 0, 1, 0})}, asked(Program::kMixing, {1, 0, 1, 0})));
    for (size_t i = 0; i < made.size(); ++i)
        CHECK(!is_ready({made.begin(), made.begin() + ptrdiff_t(i)}, made[i]));   // none in vain
}

int main(int, char** arguments) {
    left_out();
    lights_left_out();
    programs_and_corners();
    named(arguments[1]);
    handed_on();
    materials();
    rules_compared();
    stood_up();
    fits();
    slow_cards();
    time_to_spare();
    what_a_pixel_takes();
    ready_at_start();
    return finish("what is left out, and what is handed on");
}
