// The renderer on the computer's own graphics card, without a window: made-up settings drawn, read back, and compared with values worked out here
// from the rules in docs/renderer.md.
#include "platform/gfx/game_window.h"
#include "platform/gfx/settings_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <random>

#ifdef __APPLE__
#include <mach/mach.h>
#endif

#include "check.h"
#include "platform/gfx/draw_rules.h"
#include "platform/gfx/texture_decoder.h"

using namespace msr::gfx;
using Float4 = std::array<double, 4>;

namespace {

GraphicsCard* card;
std::mt19937 rng(46);
int any(int count) { return int(rng() % unsigned(count)); }

Color to_bytes(const Float4& c) {
    Color out;
    for (size_t i = 0; i < 4; ++i)
        out[i] = uint8_t(std::lround(std::clamp(c[i], 0.0, 1.0) * 255));
    return out;
}
Float4 to_parts(const uint8_t* c) { return {c[0] / 255.0, c[1] / 255.0, c[2] / 255.0, c[3] / 255.0}; }

void expect(const char* what, int number, const Image& picture, int x, int y, Color wanted, int apart = 1) {
    const uint8_t* const got = &picture.rgba[size_t((y * picture.width + x) * 4)];
    for (size_t c = 0; c < 4; ++c)
        if (std::abs(got[c] - wanted[c]) > apart) {
            if (++failures < 12)
                std::printf("%s %d at %d, %d: %d %d %d %d, not %d %d %d %d\n", what, number, x, y, got[0], got[1], got[2], got[3], wanted[0], wanted[1],
                            wanted[2], wanted[3]);
            return;
        }
}

Image read(GraphicsCard::Picture picture) {
    Image out;
    if (!card->read(picture, &out)) {
        std::printf("%s\n", card->problem().c_str());
        std::exit(1);
    }
    return out;
}

// A texture of one color, as the console keeps it.
std::vector<uint8_t> one_color(Color c) {
    std::vector<uint8_t> out;
    for (int i = 0; i < 64; ++i)
        out.insert(out.end(), {c[3], c[2], c[1], c[0]});
    return out;
}

// 8 by 8, every pixel another gray.
std::vector<uint8_t> grays() {
    std::vector<uint8_t> out(64);
    for (size_t i = 0; i < 64; ++i)
        out[i] = uint8_t(i * 4);
    return out;
}

TextureUnit flat_texture(const std::vector<uint8_t>& texels, uint8_t format, uint8_t kind) {
    TextureUnit t = {};
    t.kind = kind;
    t.texels = texels.data();
    t.width = t.height = 8;
    t.format = format;
    return t;
}

void no_texture_is_refused(const RefusedTexture& texture) {
    same("a window's texture refused, its width", texture.width, 0);
    same("a window's texture refused, its height", texture.height, 0);
}

// The mixing's rules, one part of a color at a time.
double part_of(const Float4& c, int part, bool for_alpha, int channel) {
    static constexpr int kAlphaParts[4] = {3, 0, 1, 2};
    double v;
    if (for_alpha)
        v = c[size_t(kAlphaParts[part / 2])];
    else
        v = part < 2 ? c[size_t(channel)] : part < 4 ? c[3] : part < 6 ? c[0] : part < 10 ? c[1] : c[2];
    return part % 2 ? 1 - v : v;
}

double operate(int how, double a, double b, double c) {
    switch (how) {
        case 0: return a;
        case 1: return a * b;
        case 2: return a + b;
        case 3: return a + b - 0.5;
        case 4: return a * c + b * (1 - c);
        case 5: return a - b;
        case 8: return a * b + c;
        default: return std::min(a + b, 1.0) * c;
    }
}

Float4 mix(const DrawSettings& s, const Float4& vertex, const std::array<Float4, 3>& textures) {
    std::array<Float4, 7> results;   // what each stage leaves; the first is what comes in
    std::array<Float4, 7> kept;      // what is kept once each stage is done
    results[0] = vertex;
    kept[0] = to_parts(s.stage_buffer.start);
    for (size_t i = 0; i < 6; ++i) {
        const Stage& stage = s.stages[i];
        const auto source = [&](int from) -> Float4 {
            if (from == 0)
                return vertex;
            if (from <= 5)
                return textures[size_t(from - 3)];
            return from == 13 ? kept[i ? i - 1 : 0] : from == 14 ? to_parts(stage.color) : results[i];
        };
        for (int channel = 0; channel < 4; ++channel) {
            const bool alpha = channel == 3;
            double in[3];
            for (int k = 0; k < 3; ++k)
                in[k] = part_of(source(alpha ? stage.alpha_sources[k] : stage.color_sources[k]), alpha ? stage.alpha_operands[k] : stage.color_operands[k], alpha,
                                channel);
            results[i + 1][size_t(channel)] = std::min(std::floor(std::clamp(operate(stage.combine[alpha], in[0], in[1], in[2]), 0.0, 1.0) * 255 + 1e-6) / 255 * (1 << stage.scale[alpha]), 1.0);
        }
        kept[i + 1] = kept[i];
        for (size_t channel = 0; i < 4 && channel < 4; ++channel)
            if (channel < 3 ? s.stage_buffer.keeps_color[i] : s.stage_buffer.keeps_alpha[i])
                kept[i + 1][channel] = results[i + 1][channel];
    }
    return results[6];
}

Color random_color() { return {uint8_t(any(256)), uint8_t(any(256)), uint8_t(any(256)), uint8_t(any(256))}; }

void colors_mixed() {
    static constexpr uint8_t kSources[] = {0, 3, 4, 5, 13, 14, 15}, kOperations[] = {0, 1, 2, 3, 4, 5, 8, 9}, kColorParts[] = {0, 1, 2, 3, 4, 5, 8, 9, 12, 13};
    SettingsRenderer renderer(card);
    const GraphicsCard::Picture picture = card->make_picture(64, 64);
    renderer.draw_in(picture);
    std::vector<Color> wanted;
    std::vector<std::vector<uint8_t>> kept;
    kept.reserve(768);
    for (int i = 0; i < 256; ++i) {
        DrawSettings s = plain_settings(64, 64);
        s.viewport = {uint32_t(i % 16 * 4), uint32_t(60 - i / 16 * 4), 4, 4};
        std::array<Float4, 3> textures;
        for (size_t unit = 0; unit < 3; ++unit) {
            const Color c = random_color();
            textures[unit] = to_parts(c.data());
            kept.push_back(one_color(c));
            s.textures[unit] = flat_texture(kept.back(), kRgba8, unit ? 1 : 0);
            if (any(6) == 0) textures[unit] = {}, s.textures[unit] = {}, s.textures[unit].kind = unit ? 0 : 5;   // off
        }
        for (int k = 0; k < 6; ++k) {
            Stage& stage = s.stages[k];
            if (k && any(3) == 0)
                continue;   // hands on what it was given
            for (int kind = 0; kind < 2; ++kind) {
                stage.combine[kind] = kOperations[any(8)];
                stage.scale[kind] = uint8_t(any(4) ? 0 : any(3));
            }
            for (int input = 0; input < 3; ++input) {
                stage.color_sources[input] = kSources[any(7)], stage.alpha_sources[input] = kSources[any(7)];
                stage.color_operands[input] = kColorParts[any(10)], stage.alpha_operands[input] = uint8_t(any(8));
            }
            const Color c = random_color();
            std::copy(c.begin(), c.end(), stage.color);
        }
        for (int k = 0; k < 4; ++k)
            s.stage_buffer.keeps_color[k] = any(2), s.stage_buffer.keeps_alpha[k] = any(2);
        const Color start = random_color(), vertex = random_color();
        std::copy(start.begin(), start.end(), s.stage_buffer.start);
        const Float4 v = to_parts(vertex.data());
        const Quad quad({float(v[0]), float(v[1]), float(v[2]), float(v[3])});
        renderer.draw(s, quad.draw(s));
        wanted.push_back(to_bytes(mix(s, v, textures)));
    }
    same("mixing: failed", (long long)renderer.failed(), 0);
    for (const uint64_t left_out : renderer.left_out())
        same("mixing: left out", (long long)left_out, 0);
    const Image got = read(picture);
    for (int i = 0; i < 256; ++i)
        for (const int at : {0, 3})
            expect("mixing", i, got, i % 16 * 4 + at, i / 16 * 4 + at, wanted[size_t(i)], 0);
}

int wrapped(int at, int wrap) {   // -1: the border
    switch (wrap) {
        case 0: return std::clamp(at, 0, 7);
        case 1: return at < 0 || at > 7 ? -1 : at;
        case 2: return at & 7;
        default: return (at & 15) < 8 ? at & 7 : 7 - (at & 7);
    }
}

// An 8 by 8 texture over 32 by 32 pixels, uv from -1 to 3: each way of going on past its sides, sharp and smooth.
// A texture whose three sizes are red, green and blue, drawn smaller and smaller.
void smaller_sizes() {
    std::vector<uint8_t> texels;
    for (int size = 0; size < 3; ++size)
        for (int i = 0; i < (32 >> size) * (32 >> size); ++i)
            for (int part = 0; part < 4; ++part)
                texels.push_back(part == 0 || part == 3 - size ? 255 : 0);   // alpha, blue, green, red
    const GraphicsCard::Picture picture = card->make_picture(32, 32);
    const Color red = {255, 0, 0, 255}, green = {0, 255, 0, 255}, blue = {0, 0, 255, 255};
    const double share = std::log2(32.0 / 20);
    const Color between = {uint8_t((1 - share) * 255), uint8_t(share * 255), 0, 255};
    const Color a_fifth = {204, 51, 0, 255};
    const struct {
        uint32_t across;
        uint8_t minify, first, last;
        Color wanted;
        float bias = 0;
    } cases[] = {{32, 4, 0, 2, red}, {16, 4, 0, 2, green}, {8, 4, 0, 2, blue}, {8, 1, 0, 2, blue}, {4, 4, 0, 2, blue}, {8, 4, 0, 1, green}, {32, 4, 1, 2, green},
                 {8, 3, 0, 0, red}, {8, 0, 0, 0, red}, {20, 4, 0, 2, green}, {20, 5, 0, 2, between}, {20, 2, 0, 2, between},
                 {16, 4, 0, 2, red, -0.8f}, {16, 4, 0, 2, blue, 0.8f}, {8, 4, 0, 2, green, -0.8f}, {8, 4, 1, 2, green, -16}, {16, 5, 0, 2, a_fifth, -0.8f}, {8, 3, 0, 0, red, 1}};
    int number = 0;
    for (const auto& c : cases) {
        SettingsRenderer renderer(card);
        renderer.draw_in(picture);
        DrawSettings s = plain_settings(c.across, c.across);
        TextureUnit& t = s.textures[0] = flat_texture(texels, kRgba8, 0);
        t.width = t.height = 32;
        t.minify = c.minify, t.first_size = c.first, t.last_size = c.last, t.size_bias = c.bias;
        s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = 3;
        const Quad quad({1, 1, 1, 1});
        renderer.draw(s, quad.draw(s));
        const Image got = read(picture);
        for (int i = 0; i < int(c.across); ++i)
            expect("a texture's smaller sizes", number, got, i, 31 - i, c.wanted, 4);
        ++number;
    }
}

void textures_looked_up() {
    const std::vector<uint8_t> texels = grays();
    const std::vector<uint8_t> plain = decode_texture(kGray8, 8, 8, texels.data());
    const GraphicsCard::Picture small = card->make_picture(32, 32), large = card->make_picture(64, 64);
    int number = 0;
    for (const bool smooth : {false, true})
        for (uint8_t s_wrap = 0; s_wrap < 4; ++s_wrap)
            for (uint8_t t_wrap = 0; t_wrap < 4; ++t_wrap, ++number) {
                SettingsRenderer renderer(card);
                const int size = smooth ? 64 : 32;
                const GraphicsCard::Picture picture = smooth ? large : small;
                renderer.draw_in(picture);
                DrawSettings s = plain_settings(uint32_t(size), uint32_t(size));
                s.textures[0] = flat_texture(texels, kGray8, 0);
                s.textures[0].wrap_s = s_wrap, s.textures[0].wrap_t = t_wrap;
                s.textures[0].magnify_linear = smooth;
                const Color border = {200, 100, 50, 25};
                std::copy(border.begin(), border.end(), s.textures[0].border);
                s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = 3;
                Quad quad({1, 1, 1, 1});
                for (Corner& c : quad.corners)
                    c.uv[0] = c.uv[0] * 4 - 1, c.uv[1] = c.uv[1] * 4 - 1;
                renderer.draw(s, quad.draw(s));
                const auto texel = [&](int x, int y) {
                    // t runs up on the console: row 0 of the picture is t's 7.
                    const int at_x = wrapped(x, s_wrap), at_y = wrapped(y, t_wrap);
                    return at_x < 0 || at_y < 0 ? to_parts(border.data()) : to_parts(&plain[size_t((at_y * 8 + at_x) * 4)]);
                };
                const Image got = read(picture);
                for (int y = 0; y < size; ++y)
                    for (int x = 0; x < size; ++x) {
                        if (!smooth) {
                            expect("a sharp texture", number, got, x, y, to_bytes(texel(x - 8, y - 8)), 0);
                            continue;
                        }
                        const double u = (x + 0.5) / 2 - 8 - 0.5, v = (y + 0.5) / 2 - 8 - 0.5;
                        const int left = int(std::floor(u)), top = int(std::floor(v));
                        const double right_share = u - left, low_share = v - top;
                        Float4 mixed = {};
                        for (int k = 0; k < 4; ++k) {
                            const Float4 t = texel(left + (k & 1), top + (k >> 1));
                            for (size_t c = 0; c < 4; ++c)
                                mixed[c] += t[c] * (k & 1 ? right_share : 1 - right_share) * (k >> 1 ? low_share : 1 - low_share);
                        }
                        expect("a smooth texture", number, got, x, y, to_bytes(mixed), 1);
                    }
            }
}

void blended() {
    const GraphicsCard::Picture picture = card->make_picture(8, 8);
    const Color below = {40, 200, 90, 180};
    const Float4 d = to_parts(below.data());
    for (int i = 0; i < 200; ++i) {
        SettingsRenderer renderer(card);
        renderer.draw_in(picture);
        Clear clear;
        clear.color = clear.depth = true;
        for (size_t c = 0; c < 4; ++c)
            clear.rgba[c] = float(d[c]);
        card->clear(picture, clear);
        DrawSettings s = plain_settings(8, 8);
        const Color constant = random_color(), over = random_color();
        s.blend = {uint8_t(any(3)), uint8_t(any(3)), uint8_t(any(12)), uint8_t(any(12)), uint8_t(any(12)), uint8_t(any(12)), {}};
        if (i < 3)   // the game's three
            s.blend = {0, 0, uint8_t(i ? 6 : 1), uint8_t(i ? 6 : 1), uint8_t(i == 1 ? 7 : i == 2 ? 1 : 0), uint8_t(i == 1 ? 7 : i == 2 ? 1 : 0), {}};
        std::copy(constant.begin(), constant.end(), s.blend.color);
        s.depth.color_mask = uint8_t(i % 5 ? 15 : any(16));
        const Float4 o = to_parts(over.data()), k = to_parts(constant.data());
        const Quad quad({float(o[0]), float(o[1]), float(o[2]), float(o[3])});
        renderer.draw(s, quad.draw(s));
        const auto factor = [&](int f, size_t c) {
            const double v[6] = {0, o[c], d[c], o[3], d[3], k[c]};
            return f == 0 ? 0.0 : f == 1 ? 1.0 : f % 2 ? 1 - v[f / 2] : v[f / 2];
        };
        Float4 wanted;
        for (size_t c = 0; c < 4; ++c) {
            const bool a = c == 3;
            const double from = o[c] * factor(a ? s.blend.alpha_source : s.blend.color_source, c), to = d[c] * factor(a ? s.blend.alpha_target : s.blend.color_target, c);
            const int how = a ? s.blend.alpha_equation : s.blend.color_equation;
            wanted[c] = s.depth.color_mask >> c & 1 ? how == 0 ? from + to : how == 1 ? from - to : to - from : d[c];
        }
        same("blending: failed", (long long)renderer.failed(), 0);
        expect("blending", i, read(picture), 4, 4, to_bytes(wanted), 1);
    }
}

// Every pixel is looked at, over more than one of the blocks a graphics card draws in.
constexpr int kSide = 80;

// A draw over a green picture whose depth is a half: whether it shows, by what is tested.
void shown_or_not() {
    const GraphicsCard::Picture picture = card->make_picture(kSide, kSide);
    const auto shows = [&](const char* what, int number, bool wanted, const std::function<void(DrawSettings&, Draw&)>& change, int rows = kSide) {
        SettingsRenderer renderer(card);
        renderer.draw_in(picture);
        Clear clear;
        clear.color = clear.depth = true;
        clear.rgba[1] = clear.rgba[3] = 1;
        clear.to_depth = 0.5f;
        card->clear(picture, clear);
        DrawSettings s = plain_settings(kSide, kSide);
        s.blend.color_target = s.blend.alpha_target = 0;
        const Quad quad({1, 0, 0, 100 / 255.0f});
        Draw d = quad.draw(s);
        change(s, d);
        renderer.draw(s, d);
        same("drawing: failed", (long long)renderer.failed(), 0);
        const Image got = read(picture);
        const int earlier = failures;
        for (int i = 0; i < rows * kSide && failures == earlier; ++i)
            expect(what, number, got, i % kSide, i / kSide, wanted ? Color{255, 0, 0, 100} : Color{0, 255, 0, 255}, 0);
    };
    const auto holds = [](int compare, double value, double with) {
        const bool all[8] = {false, true, value == with, value != with, value < with, value <= with, value > with, value >= with};
        return all[compare];
    };
    for (uint8_t compare = 0; compare < 8; ++compare)
        for (int step = -1; step <= 1; ++step) {
            shows("the alpha test", compare * 10 + step, holds(compare, 100, 100 + step), [&](DrawSettings& s, Draw&) { s.alpha_test = {true, uint8_t(100 + step), compare}; });
            shows("the depth test", compare * 10 + step, holds(compare, 0.5 + step * 0.25, 0.5), [&](DrawSettings& s, Draw&) {
                s.depth.test = true, s.depth.compare = compare;
                s.depth_range.offset = 0.5f + float(step) * 0.25f;
            });
        }
    const uint8_t other_way[6] = {0, 2, 1, 2, 3, 1};
    for (uint8_t cull = 0; cull < 3; ++cull) {
        shows("culling", cull, cull != 1, [&](DrawSettings& s, Draw&) { s.cull = cull; });
        shows("culling, turned the other way", cull, cull != 2, [&](DrawSettings& s, Draw& d) { s.cull = cull, d.indices = other_way; });
    }
    shows("the target's colors shut", 0, false, [](DrawSettings& s, Draw&) { s.target_writes.color = false; });
    shows("a viewport beside it", 0, false, [](DrawSettings& s, Draw&) { s.viewport = {0, 0, kSide, 30}; }, 50);   // rows count up: the lower part
    shows("a viewport on it", 0, true, [](DrawSettings& s, Draw&) { s.viewport = {0, 30, kSide, 50}; }, 50);
    shows("moved off by the eye's shift", 0, false, [](DrawSettings& s, Draw&) { s.numbers.rows[27][3] = 4, s.numbers.rows[29][0] = 0.5f; });
    SettingsRenderer renderer(card);
    renderer.draw_in(picture);
    Clear black;
    black.color = true;
    card->clear(picture, black);
    DrawSettings half = plain_settings(kSide, kSide);
    half.numbers.rows[27][3] = 2, half.numbers.rows[29][0] = 0.5f;
    renderer.draw(half, Quad({1, 0, 0, 1}).draw(half));
    expect("moved half off, what is left", 0, read(picture), 38, 40, {255, 0, 0, 255}, 0);
    expect("moved half off, what isn't", 0, read(picture), 42, 40, {0, 0, 0, 0}, 0);
    // Depth written, then tested against.
    for (const bool writes : {false, true}) {
        Clear clear;
        clear.color = clear.depth = true;
        card->clear(picture, clear);
        DrawSettings s = plain_settings(kSide, kSide);
        s.depth = {true, writes, 4, 15};
        s.depth_range.offset = 0.25f;
        renderer.draw(s, Quad({1, 0, 0, 1}).draw(s));
        s.depth_range.offset = 0.75f;
        renderer.draw(s, Quad({0, 0, 1, 1}).draw(s));
        expect("depth kept", writes, read(picture), 40, 40, writes ? Color{255, 0, 0, 255} : Color{0, 0, 255, 255}, 0);
    }
}

// The mixing program: a picture of ours read as a texture, moved, turned and scaled about a point.
void effects_laid_over() {
    const std::vector<uint8_t> texels = grays();
    const std::vector<uint8_t> plain = decode_texture(kGray8, 8, 8, texels.data());
    const GraphicsCard::Picture drawn = card->make_picture(8, 8), picture = card->make_picture(8, 8);
    SettingsRenderer renderer(card);
    DrawSettings s = plain_settings(8, 8);
    s.textures[0] = flat_texture(texels, kGray8, 0);
    s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = 3;
    const Quad quad({1, 1, 1, 1});
    renderer.draw_in(drawn);
    renderer.draw(s, quad.draw(s));
    // Its place comes out turned half round from the flat program's.
    for (const int row : {25, 26})
        for (float& v : s.numbers.rows[row])
            v = -v;
    renderer.draw_in(picture);
    const int here = 0;
    renderer.read_as_picture(&here, drawn);
    for (int unit = 0; unit < 3; ++unit) {
        s.textures[unit] = {};
        s.textures[unit].kind = unit ? 1 : 0;
        s.textures[unit].texels = &here;
        s.textures[unit].width = s.textures[unit].height = 8;
        s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = uint8_t(3 + unit);
        auto& rows = s.numbers.rows;
        // The first turns a quarter about the middle, the second moves by a quarter to the right.
        const float middle[2] = {0.5f, 0.5f}, turn[2][4] = {{0, 1, 0, 9}, {-1, 0, 0, 9}}, move[2][4] = {{1, 0, 0.25f, 9}, {0, 1, 0, 9}};
        std::copy(middle, middle + 2, rows[17]);
        std::copy(middle, middle + 2, rows[18]);
        for (int i = 0; i < 2; ++i)
            std::copy(turn[i], turn[i] + 4, rows[13 + i]), std::copy(move[i], move[i] + 4, rows[15 + i]);
        renderer.draw(s, quad.draw(s, "pp_mixer_ctr"));
        const Image got = read(picture);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                const int from_x = unit == 0 ? y : unit == 1 ? std::min(x + 2, 7) : x, from_y = unit == 0 ? 7 - x : y;
                expect("the mixing program", unit, got, x, y, to_bytes(to_parts(&plain[size_t((from_y * 8 + from_x) * 4)])), 0);
            }
    }
    same("the mixing program: failed", (long long)renderer.failed(), 0);
}

// The finished picture copied, made smaller three times by half, and laid over itself: what the original does for things that glow.
void copies_of_the_picture() {
    constexpr int kLength = 426, kWidths = 256, kHeights = 512;
    const GraphicsCard::Picture drawn = card->make_picture(SettingsRenderer::kAcross, kLength);
    std::vector<uint8_t> texels(64);
    for (uint8_t& each : texels) each = uint8_t(any(256));
    SettingsRenderer renderer(card);
    renderer.draw_in(drawn);
    DrawSettings s = plain_settings(SettingsRenderer::kAcross, kLength);
    s.textures[0] = flat_texture(texels, kGray8, 0);
    s.stages[0].color_sources[0] = 3;
    const Quad quad({1, 1, 1, 1});
    renderer.draw(s, quad.draw(s));

    // Read back, not worked out: the middle of row 106 lies just between two texels, and a graphics card may take either.
    const Image first = read(drawn);
    const std::vector<uint8_t> plain = decode_texture(kGray8, 8, 8, texels.data());
    for (int i = 0; i < 64; ++i) {
        const uint8_t* const texel = &plain[size_t(i * 4)];
        expect("a picture to be copied", i, first, i % 8 * 30 + 15, int((i / 8 + 0.5) * kLength / 8), {texel[0], texel[1], texel[2], 255}, 0);
    }
    std::vector<double> full(size_t(kWidths * kHeights));
    for (int y = 0; y < kLength; ++y)
        for (int x = 0; x < SettingsRenderer::kAcross; ++x) full[size_t(y * kWidths + x)] = first.rgba[size_t((y * first.width + x) * 4)];
    std::vector<double> small = full;   // the averages, each kept as a whole number as a picture does
    int width = kWidths, height = kHeights;
    for (int half = 0; half < 3; ++half) {
        std::vector<double> next(size_t(width / 2 * height / 2));
        for (int y = 0; y < height / 2; ++y)
            for (int x = 0; x < width / 2; ++x) {
                double sum = 0;
                for (const int at : {0, 1, width, width + 1}) sum += small[size_t(2 * y * width + 2 * x + at)];
                next[size_t(y * width / 2 + x)] = std::round(sum / 4);
            }
        small = next, width /= 2, height /= 2;
    }

    static const char names[4] = {};
    CHECK(!renderer.copy_picture({&names[0], &names[1], 128, 256}));   // of a copy that there isn't
    CHECK(renderer.copy_picture({nullptr, &names[0], kWidths, kHeights}));
    for (int half = 1; half < 4; ++half) CHECK(renderer.copy_picture({&names[half - 1], &names[half], uint16_t(kWidths >> half), uint16_t(kHeights >> half)}));
    for (const int row : {25, 26})
        for (float& v : s.numbers.rows[row]) v = -v;
    for (const int row : {13, 15}) s.numbers.rows[row][0] = s.numbers.rows[row + 1][1] = 1;
    // The corner of the copies that the picture lies in: the texture's rows run down from its first one.
    Quad part({1, 1, 1, 1});
    for (Corner& corner : part.corners) corner.uv[0] *= 240.0f / kWidths, corner.uv[1] *= float(kLength) / kHeights;
    for (int unit = 0; unit < 2; ++unit) {
        s.textures[unit] = {};
        s.textures[unit].texels = &names[unit ? 3 : 0];
        s.textures[unit].width = uint16_t(unit ? kWidths / 8 : kWidths), s.textures[unit].height = uint16_t(unit ? kHeights / 8 : kHeights);
        s.textures[unit].kind = uint8_t(unit);
    }
    s.textures[1].wrap_s = s.textures[1].wrap_t = 1;
    s.textures[1].magnify_linear = true, s.textures[1].minify = 3;
    s.stages[0].combine[0] = 8;   // the small one times a color, and the picture itself
    s.stages[0].color_sources[0] = 4, s.stages[0].color_sources[1] = 14, s.stages[0].color_sources[2] = 3;
    s.stages[0].color[0] = s.stages[0].color[1] = s.stages[0].color[2] = 102;
    renderer.draw(s, part.draw(s, "pp_mixer_ctr"));
    const Image got = read(drawn);
    const auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= width || y >= height ? 0.0 : small[size_t(y * width + x)]; };
    for (int y = 0; y < kLength; y += 3)
        for (int x = 0; x < SettingsRenderer::kAcross; ++x) {
            const double sx = (x + 0.5) / 8 - 0.5, sy = (y + 0.5) / 8 - 0.5;
            const int left = int(std::floor(sx)), top = int(std::floor(sy));
            const double right = sx - left, down = sy - top;
            const double glow = (at(left, top) * (1 - right) + at(left + 1, top) * right) * (1 - down) + (at(left, top + 1) * (1 - right) + at(left + 1, top + 1) * right) * down;
            const uint8_t wanted = uint8_t(std::lround(std::min(255.0, full[size_t(y * kWidths + x)] + glow * 0.4)));
            const uint8_t* const pixel = &got.rgba[size_t((y * got.width + x) * 4)];
            expect("a copy laid over the picture", x, got, x, y, {wanted, wanted, wanted, pixel[3]}, 1);
        }

    // The other program moves all three. Each in turn is turned by half about the picture's middle, the others lie as they are.
    CHECK(renderer.copy_picture({nullptr, &names[0], kWidths, kHeights}));
    for (int turned = 0; turned < 3; ++turned) {
        for (int unit = 0; unit < 3; ++unit) {
            s.textures[unit] = {};
            s.textures[unit].texels = &names[0];
            s.textures[unit].width = kWidths, s.textures[unit].height = kHeights;
            s.textures[unit].kind = uint8_t(unit);
            const float way = unit == turned ? -1.0f : 1.0f;
            auto& across = s.numbers.rows[13 + 2 * unit], &down = s.numbers.rows[14 + 2 * unit], &middle = s.numbers.rows[19 + unit];
            across[0] = down[1] = way, across[1] = across[2] = across[3] = down[0] = down[2] = down[3] = 0;
            middle[0] = 120.0f / kWidths, middle[1] = float(kLength) / 2 / kHeights;
        }
        s.stages[0].combine[0] = 0, s.stages[0].color_sources[0] = uint8_t(3 + turned);
        s.changed = ~0u;
        renderer.draw(s, part.draw(s, "pp_maskedmixer_ctr"));
        const Image now = read(drawn);
        for (int y = 0; y < kLength; y += 5)
            for (int x = 0; x < SettingsRenderer::kAcross; ++x) {
                const uint8_t* const from = &got.rgba[size_t(((kLength - 1 - y) * got.width + SettingsRenderer::kAcross - 1 - x) * 4)];
                expect("a picture turned by half, by unit", turned, now, x, y, {from[0], from[1], from[2], now.rgba[size_t((y * now.width + x) * 4) + 3]}, 1);
            }
    }
    CHECK(renderer.failed() == 0);
}

// Drawn so many times as fine it is the same picture: each point's pixels are that point's color at once, and the glow around it is as wide.
// On a card opened anew: while no window is open, SDL moves pictures in memory at a submit, and draws recorded before it miss them under Vulkan (docs/renderer.md, "On other graphics cards").
void as_fine_as_asked() {
    GraphicsCard::Failure failure;
    const auto own = GraphicsCard::open(&failure, true);
    CHECK(own != nullptr);
    if (!own) return;
    GraphicsCard* const card = own.get();
    const auto read = [card](GraphicsCard::Picture picture) {
        Image out;
        CHECK(card->read(picture, &out));
        return out;
    };
    constexpr int kLength = 400, kAcross = SettingsRenderer::kAcross;
    std::vector<uint8_t> texels(64);
    for (uint8_t& each : texels) each = uint8_t(any(8) == 0 ? 160 : any(64));
    static const char names[4] = {};
    Image base;
    for (const int times : {1, 2, 3, 4, 9}) {
        const GraphicsCard::Picture drawn = card->make_picture(kAcross * times, kLength * times);
        SettingsRenderer renderer(card);
        renderer.draw_in(drawn);
        renderer.draw_finer(times);
        DrawSettings s = plain_settings(kAcross, kLength);
        s.textures[0] = flat_texture(texels, kGray8, 0);
        s.stages[0].color_sources[0] = 3;
        renderer.draw(s, Quad({1, 1, 1, 1}).draw(s));
        CHECK(renderer.copy_picture({nullptr, &names[0], 256, 512}));
        for (int half = 1; half < 4; ++half) CHECK(renderer.copy_picture({&names[half - 1], &names[half], uint16_t(256 >> half), uint16_t(512 >> half)}));
        for (const int row : {25, 26})
            for (float& v : s.numbers.rows[row]) v = -v;
        for (const int row : {13, 15}) s.numbers.rows[row][0] = s.numbers.rows[row + 1][1] = 1;
        Quad part({1, 1, 1, 1});
        for (Corner& corner : part.corners) corner.uv[0] *= float(kAcross) / 256, corner.uv[1] *= float(kLength) / 512;
        for (int unit = 0; unit < 2; ++unit) {
            s.textures[unit] = {};
            s.textures[unit].texels = &names[unit ? 3 : 0];
            s.textures[unit].width = unit ? 32 : 256, s.textures[unit].height = unit ? 64 : 512;
            s.textures[unit].kind = uint8_t(unit);
        }
        s.textures[1].magnify_linear = true, s.textures[1].minify = 3;
        s.stages[0].combine[0] = 8;   // half the picture, and the small copy
        s.stages[0].color_sources[0] = 3, s.stages[0].color_sources[1] = 14, s.stages[0].color_sources[2] = 4;
        s.stages[0].color[0] = s.stages[0].color[1] = s.stages[0].color[2] = 128;
        renderer.draw(s, part.draw(s, "pp_mixer_ctr"));
        CHECK(renderer.failed() == 0 && renderer.drawn() == 2);
        const Image got = read(drawn);
        if (times == 1) base = got;
        for (int y = 0; y < kLength; y += 3)
            for (int x = 0; x < kAcross; ++x) {
                int sum = 0;
                for (int i = 0; i < times * times; ++i) sum += got.rgba[size_t(((y * times + i / times) * got.width + x * times + i % times) * 4)];
                const int wanted = base.rgba[size_t((y * base.width + x) * 4)];
                if (std::abs(double(sum) / (times * times) - wanted) > 1.5) return same(("a point drawn " + std::to_string(times) + " times as fine, at " + std::to_string(x) + ", " + std::to_string(y)).c_str(), sum / (times * times), wanted);
            }
        card->forget_picture(drawn);
    }
    // One column of pixels in eight is bright: none is passed over on the way to a copy.
    constexpr int kTimes = 8;
    const GraphicsCard::Picture drawn = card->make_picture(kAcross * kTimes, kLength * kTimes);
    SettingsRenderer renderer(card);
    renderer.draw_in(drawn);
    renderer.draw_finer(kTimes);
    std::vector<uint8_t> stripes(64 * 4);
    for (int i = 0; i < 64; ++i) stripes[size_t(i * 4)] = 255, stripes[size_t(i * 4 + 3)] = ((i & 1) | (i >> 1 & 2) | (i >> 2 & 4)) == 3 ? 240 : 0;
    DrawSettings s = plain_settings(kAcross, kLength);
    s.textures[0] = flat_texture(stripes, kRgba8, 0);
    s.textures[0].wrap_s = s.textures[0].wrap_t = 2;
    s.stages[0].color_sources[0] = 3;
    Quad all({1, 1, 1, 1});
    for (Corner& corner : all.corners) corner.uv[0] *= kAcross, corner.uv[1] *= kLength;
    renderer.draw(s, all.draw(s));
    for (int half = 0; half < 4; ++half) CHECK(renderer.copy_picture({half ? &names[half - 1] : nullptr, &names[half], uint16_t(256 >> half), uint16_t(512 >> half)}));
    s.textures[0] = {};
    s.textures[0].texels = &names[3], s.textures[0].width = 32, s.textures[0].height = 64;
    for (Corner& corner : all.corners) corner.uv[0] /= 256, corner.uv[1] /= 512;
    s.changed = ~0u;
    renderer.draw(s, all.draw(s));
    const Image got = read(drawn);
    for (const int x : {9, 500, 1000, 1700}) expect("the share of a bright column", x, got, x, 1200, {30, 0, 0, 255}, 1);
}

void kept_and_counted() {
    std::vector<uint8_t> texels = one_color({10, 20, 30, 255});
    const GraphicsCard::Picture picture = card->make_picture(8, 8);
    SettingsRenderer renderer(card);
    renderer.draw_in(picture);
    DrawSettings s = plain_settings(8, 8);
    s.textures[0] = flat_texture(texels, kRgba8, 0);
    s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = 3;
    const Quad quad({1, 1, 1, 1});
    renderer.draw(s, quad.draw(s));
    const std::vector<uint8_t> other = one_color({90, 80, 70, 255});
    std::copy(other.begin(), other.end(), texels.begin());
    renderer.draw(s, quad.draw(s));
    expect("a texture that wasn't told as changed", 0, read(picture), 4, 4, {10, 20, 30, 255}, 0);
    renderer.texture_changed(texels.data());
    renderer.draw(s, quad.draw(s));
    expect("a texture told as changed", 0, read(picture), 4, 4, {90, 80, 70, 255}, 0);
    s.stencil.on = true;
    Clear clear;
    clear.color = true;
    card->clear(picture, clear);
    renderer.draw(s, quad.draw(s));
    renderer.draw(s, quad.draw(s));
    expect("a draw left out", 0, read(picture), 4, 4, {0, 0, 0, 0}, 0);
    same("draws left out for a stencil", (long long)renderer.left_out()[size_t(Missing::kStencil)], 2);
    s.stencil.on = false;
    const Draw other_program = quad.draw(s, "ground_ctr");
    renderer.draw(s, other_program);
    s.changed = 0;   // the name isn't looked at again until it is told
    s.program = "shader_hud_ctr";
    renderer.draw(s, other_program);
    expect("a draw with a program of the game's alone", 0, read(picture), 4, 4, {0, 0, 0, 0}, 0);
    same("draws left out for their program", (long long)renderer.left_out()[size_t(Missing::kProgram)], 2);
    CHECK(renderer.unknown_programs().count("ground_ctr") == 1);
    s.changed = kProgram;
    renderer.draw(s, other_program);
    expect("a draw whose program is told again", 0, read(picture), 4, 4, {90, 80, 70, 255}, 0);
    same("draws left out for blending", (long long)renderer.left_out()[size_t(Missing::kBlending)], 0);
}

void a_refused_texture() {
    const GraphicsCard::Picture picture = card->make_picture(8, 8);
    SettingsRenderer renderer(card);
    renderer.draw_in(picture);
    std::vector<RefusedTexture> told;
    renderer.on_refused_texture = [&](const RefusedTexture& texture) { told.push_back(texture); };
    const std::vector<uint8_t> texels(16 * 16 * 4, 255);
    DrawSettings s = plain_settings(8, 8);
    s.stages[0].color_sources[0] = 3;
    TextureUnit& unit = s.textures[0] = flat_texture(texels, kGray8, 0);
    unit.height = 12;
    const Quad quad({1, 1, 1, 1});
    for (int i = 0; i < 2; ++i) renderer.draw(s, quad.draw(s));
    unit.format = 2, unit.height = 8;
    for (int i = 0; i < 2; ++i) renderer.draw(s, quad.draw(s));
    unit.format = kGray8;
    renderer.draw(s, quad.draw(s));
    const std::vector<RefusedTexture> wanted = {{8, 12, kGray8, true}, {8, 8, 2, false}};
    CHECK(told == wanted);
    same("draws left out for a texture", (long long)renderer.refused(), 4);
}

// One pipeline for the same rules, whatever lies between their fields; another for other rules.
void pipelines_kept() {
    const GraphicsCard::Picture picture = card->make_picture(8, 8);
    const Quad quad({1, 1, 1, 1});
    DrawSettings s = plain_settings(8, 8);
    s.depth = {true, false, 6, 5};
    const Draw d = quad.draw(s);
    ShaderDraw what = make_shader_draw(s, d, Program::kFlat, 8);
    const size_t before = card->pipelines();
    int late = 0;   // its mixing leaves colors out, which no way made at the start does
    card->on_late_way = [&late](const Way&) { ++late; };
    for (int bytes : {0, 0xA5, 0x5A}) {
        fill_padding(what.rules, bytes);
        CHECK(card->draw(picture, what, {}));
    }
    same("pipelines made for one set of rules", (long long)(card->pipelines() - before), 1);
    what.rules.cull = SDL_GPU_CULLMODE_BACK;
    CHECK(card->draw(picture, what, {}));
    same("pipelines made for two", (long long)(card->pipelines() - before), 2);
    same("ways told of as late", late, 1);   // other rules for the sides take no time
    card->on_late_way = nullptr;
}

// Both screens at the console's sizes, one part copied from the other's buffer; saved when a folder is given.
void two_screens(const char* folder) {
    const int across = SettingsRenderer::kAcross, top_length = SettingsRenderer::kTopLength, low_length = SettingsRenderer::kBottomLength;
    const GraphicsCard::Picture top = card->make_picture(across, top_length), bottom = card->make_picture(across, low_length);
    SettingsRenderer renderer(card);
    renderer.draw_in(top);
    DrawSettings s = plain_settings(uint32_t(across), uint32_t(top_length));
    renderer.draw(s, Quad({1, 0, 0, 1}, 0.5f, 0, 1, 0.5f).draw(s));   // lying down: right and low, so standing up it is at the top right
    CHECK(card->copy(top, {0, 80, across, low_length}, bottom, {0, 0, across, low_length}));
    const Image a = read(top).upright(), b = read(bottom).upright();
    CHECK(a.width == 400 && a.height == 240 && b.width == 320 && b.height == 240);
    expect("the top screen", 0, a, 300, 20, {255, 0, 0, 255}, 0);
    expect("the top screen", 1, a, 100, 20, {0, 0, 0, 0}, 0);
    expect("the top screen", 2, a, 300, 200, {0, 0, 0, 0}, 0);
    expect("the bottom screen", 0, b, 125, 20, {255, 0, 0, 255}, 0);
    expect("the bottom screen", 1, b, 115, 20, {0, 0, 0, 0}, 0);
    if (folder) {
        CHECK(a.save_png(std::string(folder) + "/top.png"));
        CHECK(b.save_png(std::string(folder) + "/bottom.png"));
    }
}

// The two screens as the window shows them, on a card of their own.
void one_above_the_other() {
    std::string why;
    ScreenLayout layout;
    layout.width = 500, layout.height = 600;
    layout.top = {10, 20, 400, 240}, layout.touch = {60, 300, 160, 120};
    const auto window = GameWindow::open(false, false, "", &why, layout);
    CHECK(window != nullptr);
    if (!window)
        return;
    window->on_refused_texture(no_texture_is_refused);
    window->show();   // there is no window to show it in
    CHECK(window->refreshes_a_second() == 0);
    SettingsRenderer& game = window->renderer();
    game.clear({false, true, true, {0, 0, 1, 1}, 1});
    game.clear({true, true, true, {0, 1, 0, 1}, 1});
    // Lying down: right and low, so standing up it is at the top right.
    DrawSettings s = plain_settings(240, 400);
    game.draw(s, Quad({1, 0, 0, 1}, 0.5f, 0, 1, 0.5f).draw(s));
    s.viewport = {0, 0, 240, 320};
    s.touch_screen = true;
    game.draw(s, Quad({1, 1, 1, 0}, 0.5f, 0, 1, 0.5f).draw(s));   // see-through, which a screen isn't
    CHECK(game.drawn() == 2 && game.refused() == 0 && game.failed() == 0);
    Image got;
    CHECK(window->read(&got) && got.width == 500 && got.height == 600);
    const Color black = {0, 0, 0, 255}, blue = {0, 0, 255, 255}, green = {0, 255, 0, 255}, red = {255, 0, 0, 255}, white = {255, 255, 255, 255};
    const struct { int x, y; Color wanted; } points[] = {
        {9, 100, black}, {10, 100, blue}, {100, 19, black}, {100, 20, blue}, {209, 30, blue}, {210, 30, red}, {409, 139, red}, {409, 140, blue}, {410, 30, black}, {100, 259, blue}, {100, 260, black},
        {59, 350, black}, {60, 350, green}, {139, 300, green}, {140, 300, white}, {219, 359, white}, {219, 360, green}, {220, 310, black}, {100, 299, black}, {100, 419, green}, {100, 420, black}};
    int number = 0;
    for (const auto& p : points)
        expect("the screens together", number++, got, p.x, p.y, p.wanted, 0);
    // In a window twice as wide as that and three times as high: all twice as large, and what is drawn over it knows where the top screen is.
    window->draw_over = [](Renderer& renderer, const Rect& top, int height) {
        CHECK(top.x == 20 && top.y == 40 && top.width == 800 && top.height == 480 && height == 1200);
        renderer.clear({false, true, false, {0, 0, 0, 1}, 1});
    };
    window->fit(1000, 1800);
    CHECK(window->read(&got) && got.width == 1000 && got.height == 1200);
    window->draw_over = nullptr;
    CHECK(window->read(&got) && got.width == 1000 && got.height == 1200);
    number = 0;
    for (const auto& p : points)
        if (p.x != 209 && p.x != 210 && p.x != 139 && p.x != 140 && p.y != 139 && p.y != 140 && p.y != 359 && p.y != 360)   // where colors run together
            expect("the screens together, larger", number++, got, p.x * 2, p.y * 2, p.wanted, 0);
    window->fit(0, 0);
    CHECK(window->read(&got) && got.width == 1000);
}

// The touch screen over the top one: what the game drew there hides as much of the view as it says, light is added, and where nothing is drawn the view is seen.
void one_over_the_other() {
    std::string why;
    const auto window = GameWindow::open(false, false, "", &why, kOneView);
    CHECK(window != nullptr);
    if (!window) return;
    window->on_refused_texture(no_texture_is_refused);
    window->fit(800, 600);
    SettingsRenderer& game = window->renderer();
    game.clear({false, true, true, {0, 0, 1, 1}, 1});
    game.clear({true, true, true, {0, 0, 0, 1}, 1});              // the game's own black
    DrawSettings s = plain_settings(240, 320);
    s.touch_screen = true;
    s.blend = {0, 0, 6, 6, 7, 7, {}};                             // by its alpha, and that by itself, as the game's menus do
    // Standing up: the right half, down to half a point above the middle.
    game.draw(s, Quad({1, 1, 1, 0.5f}, 0.5f + 0.5f / 240, 0, 1, 0.5f).draw(s));
    s.blend = {0, 0, 6, 6, 1, 1, {}};
    game.draw(s, Quad({0.2f, 0, 0, 1}, 0.75f, 0, 1, 0.5f).draw(s));   // light, on its upper half
    s.blend = {0, 0, 6, 6, 7, 7, {}};
    game.draw(s, Quad({0, 1, 0, 1}, 0, 0.5f, 0.25f, 1).draw(s));  // at the bottom left, and hides all
    CHECK(game.drawn() == 3 && game.refused() == 0 && game.failed() == 0);
    window->draw_over = [&window](Renderer&, const Rect& top, int height) {
        CHECK(top.x == 0 && top.y == 0 && top.width == 800 && top.height == 480 && height == 480);
        window->draw_touch({160, 0, 160, 120}, {100, 50, 320, 240});
        window->draw_touch({0, 0, 160, 240}, {500, 0, 160, 240});
        window->draw_touch({0, 120, 80, 120}, {700, 0, 50, 100}, 0.5f);
        window->draw_touch({0, 120, 80, 120}, {750, 0, 50, 100}, 0);
    };
    Image got;
    CHECK(window->read(&got) && got.width == 800 && got.height == 480);
    const Color blue = {0, 0, 255, 255}, half = {128, 128, 255, 255}, lit = {179, 128, 255, 255}, green = {0, 255, 0, 255}, faded = {0, 128, 128, 255};
    const struct { int x, y; Color wanted; } points[] = {{720, 50, faded}, {720, 101, blue}, {770, 50, blue}, {99, 60, blue}, {101, 60, lit}, {418, 60, lit}, {420, 60, blue}, {200, 49, blue}, {200, 168, lit}, {200, 171, half}, {200, 288, half}, {200, 289, blue},
                                                         {510, 60, blue}, {600, 170, blue}, {600, 190, green}, {600, 239, green}, {600, 240, blue}};
    int number = 0;
    for (const auto& p : points) expect("one screen over the other", number++, got, p.x, p.y, p.wanted, 2);
}

// The wider view: the game's picture is 426 points long, which no texture could be, and all of it is seen, in any size.
void the_wider_view() {
    std::string why;
    const auto window = GameWindow::open(false, false, "", &why, wide_view(13));
    CHECK(window != nullptr);
    if (!window) return;
    window->on_refused_texture(no_texture_is_refused);
    SettingsRenderer& game = window->renderer();
    game.clear({false, true, true, {0, 0, 1, 1}, 1});
    DrawSettings s = plain_settings(240, 426);
    game.draw(s, Quad({1, 0, 0, 1}, 0.5f, 0, 1, 0.5f).draw(s));
    const Color blue = {0, 0, 255, 255}, red = {255, 0, 0, 255};
    int number = 0;
    for (const int larger : {1, 3}) {
        window->fit(426 * larger, 240 * larger);
        Image got;
        CHECK(window->read(&got) && got.width == 426 * larger && got.height == 240 * larger);
        const struct { int x, y; Color wanted; } points[] = {{0, 0, blue}, {200, 100, blue}, {216, 100, red}, {425, 0, red}, {425, 110, red}, {425, 130, blue}, {0, 239, blue}};
        for (const auto& p : points) expect("the wider view", number++, got, p.x * larger, p.y * larger, p.wanted, 0);
    }
}

// The game's screens are as fine as the window has room for, or as is asked for, and what was drawn stays as that changes.
void as_fine_as_the_window() {
    std::string why;
    const auto window = GameWindow::open(false, false, "", &why, kOneView);
    CHECK(window != nullptr);
    if (!window) return;
    window->on_refused_texture(no_texture_is_refused);
    window->fit(1200, 720);
    CHECK(window->times() == 1);   // not asked for
    window->draw_finer(0);
    CHECK(window->times() == 3);
    SettingsRenderer& game = window->renderer();
    game.clear({false, true, true, {0, 0, 1, 1}, 1});
    DrawSettings s = plain_settings(240, 400);
    game.draw(s, Quad({1, 0, 0, 1}, 0.5f, 0, 1, 0.5f + 1.0f / 1200).draw(s));   // to a third of a point past the middle
    s.viewport = {0, 0, 240, 320};
    s.touch_screen = true;
    game.draw(s, Quad({0, 1, 0, 1}, 0.5f, 0, 1, 0.5f).draw(s));
    window->draw_over = [&window](Renderer&, const Rect& top, int) { window->draw_touch({160, 0, 160, 120}, {0, 0, top.width / 4, top.height / 4}); };
    Image got;
    CHECK(window->read(&got) && got.width == 1200);
    const Color blue = {0, 0, 255, 255}, red = {255, 0, 0, 255}, green = {0, 255, 0, 255};
    expect("a third of a point", 0, got, 598, 100, blue, 0);
    expect("a third of a point", 1, got, 599, 100, red, 0);
    const struct { int width, height, wanted, times; } sizes[] = {{1202, 721, 0, 4}, {400, 240, 0, 1}, {400, 240, 5, 5}, {800, 480, 0, 2}, {100, 60, 0, 1}, {4000, 2400, 0, GameWindow::kMostAtFirst}};
    int number = 0;
    for (const auto& size : sizes) {
        window->draw_finer(size.wanted);
        window->fit(size.width, size.height);
        same("how fine", window->times(), size.times);
        CHECK(window->read(&got));
        expect("what stays in another size, left", number, got, got.width * 3 / 8, got.height / 4, blue, 0);
        expect("what stays in another size, right", number, got, got.width * 3 / 4, got.height / 4, red, 0);
        expect("what stays in another size, below", number, got, got.width * 3 / 4, got.height * 3 / 4, blue, 0);
        expect("what stays of the touch screen", number++, got, got.width / 8, got.height / 8, green, 0);
    }
}

// A picture as large as a window with bars at its sides, over all: only its middle is seen, by its alpha, and it is taken anew when its number is another.
void a_picture_over_all() {
    std::string why;
    const auto window = GameWindow::open(false, false, "", &why, kOneView);
    CHECK(window != nullptr);
    if (!window) return;
    window->on_refused_texture(no_texture_is_refused);
    window->fit(100, 60);
    window->renderer().clear({false, true, true, {0, 0, 1, 1}, 1});
    constexpr int kWide = 120, kHigh = 60, kPitch = kWide * 4 + 16;
    std::vector<uint8_t> pixels(size_t(kPitch) * kHigh);
    const auto fill = [&](Color color) {   // clear but for the bar at the left, and a part from 20 to 40 across and 0 to 15 down
        for (int y = 0; y < kHigh; ++y)
            for (int x = 0; x < kWide; ++x) {
                const Color c = x < 10 ? Color{0, 255, 0, 255} : x >= 20 && x < 40 && y < 15 ? color : Color{255, 255, 255, 0};
                std::copy(c.begin(), c.end(), &pixels[size_t(y) * kPitch + size_t(x) * 4]);
            }
    };
    uint64_t serial = 0;
    window->draw_over = [&](Renderer&, const Rect&, int) { window->draw_picture({pixels.data(), kWide, kHigh, kPitch, serial}); };
    const Color blue = {0, 0, 255, 255};
    int number = 0;
    const auto look = [&](Color part) {
        Image got;
        CHECK(window->read(&got) && got.width == 100 && got.height == 60);
        const struct { int x, y; Color wanted; } points[] = {{0, 5, blue}, {9, 5, blue}, {10, 0, part}, {29, 14, part}, {30, 5, blue}, {20, 15, blue}, {20, 50, blue}, {99, 59, blue}};
        for (const auto& p : points) expect("a picture over all", number++, got, p.x, p.y, p.wanted, 2);
    };
    fill({255, 0, 0, 128});
    look({128, 0, 127, 255});
    fill({255, 255, 0, 255});
    look({128, 0, 127, 255});   // not known to be another
    ++serial;
    look({255, 255, 0, 255});
}

// A finer texture in the place of the letters': read smoothly and in the size that fits, by the game's draws and by those over the view. What else is lent isn't read so, and without it all is as it was, bit by bit.
void finer_letters() {
    std::string why;
    const auto window = GameWindow::open(false, false, "", &why, kOneView);
    CHECK(window != nullptr);
    if (!window) return;
    window->on_refused_texture(no_texture_is_refused);
    const struct { int height, times; } heights[] = {{100, 1}, {240, 1}, {720, 3}, {721, 4}, {1080, 5}, {2160, 9}, {4000, GameWindow::kMostTimes}};
    for (const auto& each : heights) {
        window->fit(each.height * 2, each.height);
        same("how fine the letters are to be", window->letter_times(), each.times);
    }
    window->fit(800, 480);
    window->draw_finer(2);
    // All white. The finer one is black up to its 12th pixel of 32 and white from there on. In its half that part is red, in the next one green.
    const std::vector<uint8_t> coarse(8 * 8 * 4, 255);
    std::vector<uint8_t> finer;
    for (const auto& [across, color] : {std::pair{32, Color{255, 255, 255, 255}}, {16, Color{255, 0, 0, 255}}, {8, Color{0, 255, 0, 255}}})
        for (int i = 0; i < across * across; ++i) {
            const Color its = i % across < across * 3 / 8 ? Color{0, 0, 0, 255} : color;
            finer.insert(finer.end(), its.begin(), its.end());
        }
    SettingsRenderer& game = window->renderer();
    DrawSettings s = plain_settings(240, 400);
    s.textures[0] = flat_texture(coarse, kRgba8, 0);
    s.textures[0].magnify_linear = false;
    s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = 3;
    const auto look = [&](int length, Image* top) {   // the same texture over a part of the top screen, and over the view
        s.viewport = {0, 0, 240, uint32_t(length)};
        game.clear({false, true, true, {0, 0, 1, 1}, 1});
        game.draw(s, Quad({1, 1, 1, 1}).draw(s));
        window->draw_over = [&](Renderer& renderer, const Rect&, int) {
            DrawSettings over = s;
            over.viewport = {600, 0, uint32_t(length), 480};
            renderer.draw(over, Quad({1, 1, 1, 1}).draw(over));
        };
        CHECK(window->read(top) && top->width == 800);
    };
    Image before, lent, after;
    look(200, &before);
    CHECK(window->lend_letters(coarse.data(), {finer.data(), 32, 32, 3}));
    look(200, &lent);
    int black = 0, white = 0, between = 0, colored = 0, black_over = 0;
    const auto count = [&](const Image& of) {
        black = white = between = colored = black_over = 0;
        for (int y = 0; y < of.height; ++y)
            for (int x = 0; x < of.width; ++x) {
                const uint8_t* const p = &of.rgba[(size_t(y) * size_t(of.width) + size_t(x)) * 4];
                const bool is_gray = p[0] == p[1] && p[1] == p[2];
                black += is_gray && !p[0], white += is_gray && p[0] == 255, between += is_gray && p[0] && p[0] != 255, colored += !is_gray && (p[0] || p[1]);
                black_over += x >= 600 && is_gray && !p[0];
            }
    };
    count(lent);
    CHECK(black > 0 && white > black && between > 0 && colored == 0);   // smooth where the draw says nearest
    CHECK(black_over > 0 && black_over < black);                         // both by the game's renderer and by the other
    look(8, &lent);                                                       // 16 pixels for its 32: the half of it
    count(lent);
    CHECK(colored > 0);
    CHECK(window->lend_letters(coarse.data(), {}));
    look(200, &after);
    CHECK(after.rgba == before.rgba);

    // What keep_texture lends is read as its draw says.
    std::vector<uint8_t> halves(8 * 8 * 4);
    for (size_t i = 0; i < 64; ++i) std::fill_n(&halves[i * 4], 4, uint8_t(i % 8 < 4 ? 0 : 255));
    window->draw_over = [&](Renderer& renderer, const Rect&, int) {
        DrawSettings over = s;
        over.textures[0].texels = window->keep_texture({halves.data(), 8, 8, 32, 1});
        over.viewport = {0, 0, 800, 480};
        renderer.draw(over, Quad({1, 1, 1, 1}).draw(over));
    };
    CHECK(window->read(&after));
    count(after);
    CHECK(between == 0 && white > 0);
}

// Many frames that are neither shown nor read: the card gets its work all the same, and what was drawn before and after stays.
void never_shown() {
    SettingsRenderer renderer(card);
    const GraphicsCard::Picture picture = card->make_picture(64, 64);
    renderer.draw_in(picture);
    DrawSettings s = plain_settings(64, 64);
    renderer.draw(s, Quad({1, 0, 0, 1}).draw(s));
    DrawSettings corner = s;
    corner.viewport = {0, 0, 32, 32};
    uint32_t most = 0;
    for (uint32_t i = 0; i < GraphicsCard::kMostWaiting * 2 + 10; ++i) {
        renderer.draw(corner, Quad({0, 1, 0, 1}).draw(corner));
        most = std::max(most, card->waiting());
    }
    same("never shown: the most that waited", (long long)most, (long long)GraphicsCard::kMostWaiting);
    same("never shown: failed", (long long)renderer.failed(), 0);
    const Image got = read(picture);
    expect("never shown", 0, got, 8, 56, {0, 255, 0, 255}, 0);
    expect("never shown", 1, got, 56, 8, {255, 0, 0, 255}, 0);
    same("never shown: waiting after a picture was read", (long long)card->waiting(), 0);
}

// What the system counts as this program's memory, that on the graphics card too, in MB. 0 where it can't be asked.
long long footprint() {
#ifdef __APPLE__
    task_vm_info_data_t info;
    mach_msg_type_number_t size = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &size) == KERN_SUCCESS) return (long long)(info.phys_footprint >> 20);
#endif
    return 0;
}

// Draws of many vertices, more together than the buffer they share holds: each column of the picture keeps its own color, and picture after picture is
// drawn and read in no more memory than the first few took. Each is one piece of work for the card, as a level's picture is.
void many_vertices() {
    constexpr int kColumns = 64, kPictures = 30, kSettled = 6;
    const GraphicsCard::Picture picture = card->make_picture(kColumns, 8);
    long long settled = 0;
    for (int n = 0; n < kPictures; ++n) {
        SettingsRenderer renderer(card);
        renderer.draw_in(picture);
        const auto shade = [n](int column) { return uint8_t(3 * column + n); };
        for (int column = 0; column < kColumns; ++column) {
            DrawSettings s = plain_settings(kColumns, 8);
            s.viewport = {uint32_t(column), 0, 1, 8};
            const float gray = float(shade(column)) / 255;
            Quad quad({gray, gray, gray, 1});
            const Draw once = quad.draw(s);
            std::vector<uint8_t> again;
            for (int i = 0; i < 400; ++i) again.insert(again.end(), static_cast<const uint8_t*>(once.indices), static_cast<const uint8_t*>(once.indices) + once.count);
            renderer.draw(s, {again.data(), uint32_t(again.size()), false});
        }
        same("many vertices: failed", (long long)renderer.failed(), 0);
        const Image got = read(picture);
        for (int column = 0; column < kColumns; ++column) expect("many vertices", n, got, column, 4, {shade(column), shade(column), shade(column), 255}, 0);
        if (n + 1 == kSettled) settled = footprint();
    }
    const long long more = footprint() - settled;
    std::printf("many vertices: %lld MB after %d pictures, %lld more after %d\n", settled, kSettled, more, kPictures);
    CHECK(more < 100);
}

// Each pixel's depth looks up the share of its own color that it keeps; the rest is the fog's. The alpha stays.
void fogged() {
    SettingsRenderer renderer(card);
    const GraphicsCard::Picture picture = card->make_picture(64, 64);
    renderer.draw_in(picture);
    DrawSettings s = plain_settings(64, 64);
    s.fog.on = true;
    const uint8_t fog[3] = {200, 100, 0};
    std::copy(fog, fog + 3, s.fog.color);
    // Up and down between any two values, so that a wrong entry or a step left out shows.
    double values[129];
    for (double& v : values)
        v = any(2048);
    for (int i = 0; i < 128; ++i)
        s.fog.table[i] = {uint16_t(values[i]), int16_t(values[i + 1] - values[i])};
    s.fog.table[5] = {2000, 1000}, s.fog.table[6] = {40, -1000};   // past both ends
    const Float4 own = {0.2, 0.6, 1, 0.4};
    const Quad quad({0.2f, 0.6f, 1, 0.4f});
    std::vector<Color> wanted;
    for (int i = 0; i < 256; ++i) {
        s.viewport = {uint32_t(i % 16 * 4), uint32_t(60 - i / 16 * 4), 4, 4};
        s.fog.flipped = i >= 160;
        // Exactly on an entry, between two, and both ends.
        const double depth = i == 0 || i == 160 ? 0 : i == 1 || i == 161 ? 1 : i == 2 ? 5.75 / 128 : i == 3 ? 6.75 / 128 : any(512) / 512.0;
        s.depth_range.offset = float(depth);
        renderer.draw(s, quad.draw(s));
        const double at = (s.fog.flipped ? 1 - depth : depth) * 128;
        const int entry = std::min(int(at), 127);
        const double keeps = std::clamp((s.fog.table[entry].value + s.fog.table[entry].step * (at - entry)) / 2048, 0.0, 1.0);
        Float4 color = own;
        for (size_t c = 0; c < 3; ++c)
            color[c] = own[c] * keeps + fog[c] / 255.0 * (1 - keeps);
        wanted.push_back(to_bytes(color));
    }
    same("fog: failed", (long long)renderer.failed(), 0);
    same("fog: drawn", (long long)renderer.drawn(), 256);
    const Image got = read(picture);
    for (int i = 0; i < 256; ++i)
        expect("fog", i, got, i % 16 * 4 + 1, i / 16 * 4 + 1, wanted[size_t(i)], 1);
}

using Way = std::array<double, 3>;
double dot(const Way& a, const Way& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Way plus(const Way& a, const Way& b, double times = 1) { return {a[0] + b[0] * times, a[1] + b[1] * times, a[2] + b[2] * times}; }
Way unit(const Way& a) { return plus({0, 0, 0}, a, 1 / std::sqrt(dot(a, a))); }
double part(double low, double high) { return low + (high - low) * any(10001) / 10000; }

double looked_up(const LightStep (&steps)[256], double by) {
    const double at = std::clamp(by, 0.0, 1.0) * 256;
    const int step = std::min(int(at), 255);
    return steps[step].value / 4096.0 + steps[step].step / 2048.0 * (at - step);
}

// The two colors by the rules in docs/renderer.md, "Lights".
std::array<Float4, 2> light_on(const Lighting& l, const Way& normal, const Way& view) {
    static constexpr double kScales[8] = {1, 2, 4, 8, 0, 0, 0.25, 0.5};
    std::array<Float4, 2> sum = {Float4{l.overall[0] / 255.0, l.overall[1] / 255.0, l.overall[2] / 255.0, 1}, Float4{0, 0, 0, 1}};
    for (int i = 0; i < l.count; ++i) {
        const Light& light = l.lights[i];
        const Way place = {light.place[0], light.place[1], light.place[2]}, way = light.is_point ? plus(place, view) : place;
        const Way to_light = unit(way), to_eye = unit(view), half = unit(plus(to_light, to_eye));
        const auto gives = [&](const LightTable& t) {
            const double by = t.looked_up_by == 0 ? dot(normal, half) : t.looked_up_by == 2 ? dot(normal, to_eye) : dot(to_light, normal);
            return t.on ? looked_up(t.steps, std::fabs(by)) * kScales[t.scale] : 1.0;
        };
        const double strength = light.falls_off ? looked_up(l.falloff, std::sqrt(dot(way, way)) * light.falloff_scale + light.falloff_offset) : 1;
        for (size_t c = 0; c < 3; ++c) {
            sum[0][c] += strength * light.diffuse[c] / 255.0 * std::max(dot(to_light, normal), 0.0);
            sum[1][c] += strength * (light.highlights[0][c] / 255.0 * gives(l.highlights[0]) + light.highlights[1][c] / 255.0 * gives(l.highlights[1]));
        }
        for (size_t which = 0; which < 2; ++which)
            if (l.fresnel_alpha[which])
                sum[which][3] = gives(l.fresnel);
    }
    for (Float4& color : sum)
        for (double& v : color)
            v = std::clamp(v, 0.0, 1.0);
    return sum;
}

void fill(LightStep (&steps)[256]) {
    int values[257];
    for (int& v : values)
        v = any(2048) * 2;
    for (int i = 0; i < 256; ++i)
        steps[i] = {uint16_t(values[i]), int16_t((values[i + 1] - values[i]) / 2)};
}

// Made-up lights on flat pieces, each with one normal; the eye is somewhere else for each pixel.
void lit() {
    constexpr int kPieces = 192, kSize = 8;
    const GraphicsCard::Picture picture = card->make_picture(16 * kSize, 16 * kSize);
    std::vector<std::function<Color(int, int)>> wanted;
    for (int i = 0; i < kPieces; ++i) {
        DrawSettings s = plain_settings(kSize, kSize);
        s.viewport = {uint32_t(i % 16 * kSize), uint32_t((15 - i / 16) * kSize), kSize, kSize};
        const size_t for_color = size_t(any(2)), for_alpha = size_t(any(2));
        s.stages[0].color_sources[0] = uint8_t(1 + for_color), s.stages[0].alpha_sources[0] = uint8_t(1 + for_alpha);
        Lighting& l = s.lighting;
        l.count = uint8_t(i < 100 ? 1 : i < 120 ? 0 : 2 + any(7));
        const int most = 200 / std::max<int>(l.count, 1);   // so that few sums reach 1
        for (uint8_t& c : l.overall)
            c = uint8_t(any(60));
        for (LightTable* t : {&l.highlights[0], &l.highlights[1], &l.fresnel}) {
            static constexpr uint8_t kWays[3] = {0, 2, 3}, kScales[4] = {0, 1, 6, 7};
            *t = {any(3) != 0, false, kWays[any(3)], kScales[any(4)], {}};
            fill(t->steps);
        }
        fill(l.falloff);
        l.fresnel_alpha[0] = any(2), l.fresnel_alpha[1] = any(2);
        for (int k = 0; k < l.count; ++k) {
            Light& light = l.lights[k];
            light.is_point = any(3), light.falls_off = any(2);
            for (int c = 0; c < 3; ++c) {
                light.place[c] = float(part(-5, 5));
                light.diffuse[c] = uint8_t(any(most)), light.highlights[0][c] = uint8_t(any(most)), light.highlights[1][c] = uint8_t(any(most));
            }
            light.falloff_scale = float(part(0.02, 0.15)), light.falloff_offset = float(part(-0.3, 0.3));
        }
        // A turn of any length by `angle` about `about` takes 0, 0, 1 to the normal (Rodrigues' formula).
        const Way about = unit({part(-1, 1), part(-1, 1), part(0.1, 1)});
        const double angle = part(0, 6.28), length = part(0.5, 2);
        const Way normal = {about[1] * std::sin(angle) + about[0] * about[2] * (1 - std::cos(angle)),
                            -about[0] * std::sin(angle) + about[1] * about[2] * (1 - std::cos(angle)), std::cos(angle) + about[2] * about[2] * (1 - std::cos(angle))};
        const Way low = {part(-2, 2), part(-2, 2), part(3, 6)}, across = {part(-1, 1), part(-1, 1), part(-1, 1)}, up = {part(-1, 1), part(-1, 1), part(-1, 1)};
        struct { float place[2], turn[4], view[4]; } corners[4];
        for (int k = 0; k < 4; ++k) {
            const Way view = plus(plus(low, across, k & 1), up, k >> 1);
            const double turn = std::sin(angle / 2) * length;
            corners[k] = {{float(k & 1), float(k >> 1)}, {float(about[0] * turn), float(about[1] * turn), float(about[2] * turn), float(std::cos(angle / 2) * length)},
                          {float(view[0]), float(view[1]), float(view[2]), 0}};
        }
        const Quad quad({});
        const Draw d = quad.draw(s);
        s.inputs[0] = {2, 3, corners[0].place, sizeof corners[0], sizeof corners, {}};
        s.inputs[1] = {4, 3, corners[0].turn, sizeof corners[0], sizeof corners - sizeof corners[0].place, {}};
        s.inputs[2] = {4, 3, corners[0].view, sizeof corners[0], sizeof corners[0] * 3 + sizeof corners[0].view, {}};
        same("lights: left out", find_missing(s, d, Program::kTrial), 0);
        CHECK(card->draw(picture, make_shader_draw(s, d, Program::kTrial, 16 * kSize), {}));
        wanted.push_back([=, lighting = s.lighting](int x, int y) {
            const auto both = light_on(lighting, normal, plus(plus(low, across, (x + 0.5) / kSize), up, 1 - (y + 0.5) / kSize));
            return to_bytes({both[for_color][0], both[for_color][1], both[for_color][2], both[for_alpha][3]});
        });
    }
    const Image got = read(picture);
    for (int i = 0; i < kPieces; ++i)
        for (int at = 0; at < kSize * kSize; ++at)
            expect("lights", i, got, i % 16 * kSize + at % kSize, i / 16 * kSize + at / kSize, wanted[size_t(i)](at % kSize, at / kSize), 1);
}

// The game says which screen a draw and a clear are for.
void each_screen() {
    const GraphicsCard::Picture pictures[2] = {card->make_picture(8, 8), card->make_picture(8, 8)};
    SettingsRenderer renderer(card);
    renderer.draw_in(pictures[0], pictures[1]);
    renderer.clear({false, true, true, {1, 0, 0, 1}, 0});
    renderer.clear({true, true, true, {0, 0, 1, 1}, 1});
    expect("the top screen cleared", 0, read(pictures[0]), 4, 4, {255, 0, 0, 255}, 0);
    expect("the touch screen cleared", 0, read(pictures[1]), 4, 4, {0, 0, 255, 255}, 0);
    DrawSettings s = plain_settings(8, 8);
    s.depth = {true, false, 4, 15};
    s.depth_range.offset = 0.5f;
    const Quad green({0, 1, 0, 1});
    for (const bool touch : {false, true}) {
        s.touch_screen = touch;
        renderer.draw(s, green.draw(s));
    }
    expect("behind a depth cleared to 0", 0, read(pictures[0]), 4, 4, {255, 0, 0, 255}, 0);
    expect("before a depth cleared to 1", 0, read(pictures[1]), 4, 4, {0, 255, 0, 255}, 0);
    renderer.clear({true, false, true, {1, 1, 1, 1}, 0});
    renderer.draw(s, Quad({1, 0, 0, 1}).draw(s));
    expect("the depth cleared alone", 0, read(pictures[1]), 4, 4, {0, 255, 0, 255}, 0);
    same("each screen: failed", (long long)renderer.failed(), 0);
}

}  // namespace

int main(int count, char** arguments) {
    if (!start_unseen()) return 1;
    GraphicsCard::Failure failure;
    const auto opened = GraphicsCard::open(&failure, true);
    if (!opened) {
        std::printf("%s\n", failure.why.c_str());
        return 1;
    }
    card = opened.get();
    many_vertices();   // first: what the others leave would hide its own
    colors_mixed();
    textures_looked_up();
    smaller_sizes();
    blended();
    fogged();
    lit();
    shown_or_not();
    effects_laid_over();
    copies_of_the_picture();
    as_fine_as_asked();
    kept_and_counted();
    a_refused_texture();
    pipelines_kept();
    each_screen();
    one_above_the_other();
    one_over_the_other();
    the_wider_view();
    as_fine_as_the_window();
    a_picture_over_all();
    finer_letters();
    never_shown();
    two_screens(count > 1 ? arguments[1] : nullptr);
    return finish(card->api());
}
