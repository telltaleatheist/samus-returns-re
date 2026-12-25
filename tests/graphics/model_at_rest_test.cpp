// A model of the player's, at rest, from its file to a picture, without a window: loaded, put before a camera placed by hand and drawn by the game's
// own code. What the renderer is told is then drawn twice: by ours on the graphics card, and here, pixel by pixel, from what the original's own
// vertex program (the player's shader file, run by original_program.h) makes of the same corners. The model, its texture and the program are from
// the player's copy (MSR_DUMP). With MSR_PICTURES, a folder, the picture is saved there.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "check.h"
#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_object.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "original_program.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/gfx/texture_decoder.h"

using namespace msr;
using namespace msr::game;

namespace {

// One of the game's enemies, a mesh in one material without light.
constexpr const char* kPack = "packs/cutscenes/postcredits.pkg";
constexpr const char* kModel = "actors/characters/hornoad/models/hornoad.bcmdl";
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;

struct NoSaves : file::Storage {
    file::Status read(const std::string&, std::vector<uint8_t>*) override { return file::Status::NotFound; }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
};

// What the original's program hands on, by its output registers. docs/renderer.md, "The game's vertex programs".
enum Output { kPlace, kTurn, kView, kUv0, kUv1, kUv2, kColor, kOutputs };

struct Pixel {
    bool drawn = false, unsure = false;   // unsure: so near an edge, or two surfaces so near each other, that rounding decides
    double depth = 1, second = 1;         // of what is seen, and of the nearest thing it hides
    double off = 0;                       // how much the depth changes over 1/128 of a pixel: the graphics card moves corners by up to half of that
    double values[kOutputs][4] = {};
};
using Seen = std::vector<Pixel>;

// One corner's input as the settings have it.
Number4 input_of(const gfx::VertexInput& in, uint32_t corner) {
    if (!in.data) return {in.constant[0], in.constant[1], in.constant[2], in.constant[3]};
    Number4 out{0, 0, 0, 1};
    const auto* const from = static_cast<const uint8_t*>(in.data) + size_t(corner) * in.stride;
    for (size_t i = 0; i < in.count; ++i) {
        if (in.type == 3) std::memcpy(&out[i], from + 4 * i, 4);
        else if (in.type == 1) out[i] = from[i];
        else CHECK(!"a kind of number that this test can't read");
    }
    return out;
}

Seen seen_by_the_original(OriginalProgram& program, const Told& told) {
    const gfx::DrawSettings& s = told.settings;
    for (size_t i = 0; i < 96; ++i) std::copy(s.numbers.rows[i], s.numbers.rows[i] + 4, program.rows[i].begin());
    program.switches = s.numbers.switches;
    std::map<uint32_t, std::array<Number4, 16>> corners;
    const auto* const indices = static_cast<const uint16_t*>(told.draw.indices);
    CHECK(told.draw.wide);
    Seen seen(size_t(kAcross * kLength));
    for (uint32_t i = 0; i + 2 < told.draw.count; i += 3) {
        const std::array<Number4, 16>* out[3];
        double x[3], y[3], z[3], w[3], at_corner[3];
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t index = indices[i + k];
            const auto [at, fresh] = corners.try_emplace(index);
            if (fresh) {
                for (size_t n = 0; n < 12; ++n)
                    if (s.inputs[n].count) program.inputs[n] = input_of(s.inputs[n], index);
                program.run();
                at->second = program.outputs;
            }
            out[k] = &at->second;
            const Number4& place = (*out[k])[kPlace];
            w[k] = place[3];
            if (w[k] <= 0 || place[2] > 0 || place[2] < -place[3]) {
                CHECK(!"a corner outside what the camera sees");   // nothing here cuts triangles
                return seen;
            }
            x[k] = s.viewport.x + (place[0] / w[k] + 1) / 2 * s.viewport.width;
            y[k] = s.viewport.y + (place[1] / w[k] + 1) / 2 * s.viewport.height;   // up from the lowest row
            z[k] = place[2] / w[k] * s.depth_range.scale + s.depth_range.offset;
            if (s.depth_range.by_w) at_corner[k] = z[k] * w[k];
            else at_corner[k] = z[k];
        }
        const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);   // more than 0: counterclockwise
        if (area == 0 || (s.cull == 1 && area > 0) || (s.cull == 2 && area < 0)) continue;
        const int left = std::max(0, int(*std::min_element(x, x + 3)) - 1), right = std::min(kAcross - 1, int(*std::max_element(x, x + 3)) + 1);
        const int low = std::max(0, int(*std::min_element(y, y + 3)) - 1), high = std::min(kLength - 1, int(*std::max_element(y, y + 3)) + 1);
        for (int row = low; row <= high; ++row)
            for (int column = left; column <= right; ++column) {
                double share[3];
                double inside = 1e9;
                for (int k = 0; k < 3; ++k) {
                    const int a = (k + 1) % 3, b = (k + 2) % 3;
                    const double to = (x[b] - x[a]) * (row + 0.5 - y[a]) - (column + 0.5 - x[a]) * (y[b] - y[a]);
                    share[k] = to / area;
                    inside = std::min(inside, (area > 0 ? to : -to) / std::hypot(x[b] - x[a], y[b] - y[a]));
                }
                Pixel& p = seen[size_t((kLength - 1 - row) * kAcross + column)];
                if (std::abs(inside) < 0.01) p.unsure = true;   // the graphics card counts in 1/256 pixels
                if (inside < 0) continue;
                const double by_w = share[0] / w[0] + share[1] / w[1] + share[2] / w[2];
                double depth = share[0] * z[0] + share[1] * z[1] + share[2] * z[2];
                if (s.depth_range.by_w) depth /= by_w;   // times w
                if (p.drawn && depth >= p.depth) {
                    p.second = std::min(p.second, depth);
                    continue;
                }
                if (p.drawn) p.second = p.depth;
                p.drawn = true;
                p.depth = depth;
                p.off = (std::abs((at_corner[1] - at_corner[0]) * (y[2] - y[0]) - (at_corner[2] - at_corner[0]) * (y[1] - y[0])) +
                         std::abs((at_corner[2] - at_corner[0]) * (x[1] - x[0]) - (at_corner[1] - at_corner[0]) * (x[2] - x[0]))) /
                        std::abs(area) / 128;
                for (size_t n = 0; n < kOutputs; ++n)
                    for (size_t part = 0; part < 4; ++part) {
                        p.values[n][part] = 0;
                        for (size_t k = 0; k < 3; ++k) p.values[n][part] += double((*out[k])[n][part]) * share[k] / w[k] / by_w;
                    }
            }
    }
    for (Pixel& p : seen) p.unsure |= p.drawn && p.second - p.depth < 1e-5;
    return seen;
}

std::unique_ptr<gfx::GraphicsCard> card;
gfx::GraphicsCard::Picture picture;

// Black where nothing is.
gfx::Image drawn_by_ours(Told told, const Told* after = nullptr) {
    gfx::SettingsRenderer renderer(card.get());
    renderer.draw_in(picture);
    renderer.clear({false, true, true, {0, 0, 0, 1}, 1});
    told.settings.changed = ~0u;
    renderer.draw(told.settings, told.draw);
    if (after) renderer.draw(after->settings, after->draw);
    same("draws of ours left out", (long long)renderer.refused(), 0);
    for (size_t i = 0; i < renderer.left_out().size(); ++i)
        if (renderer.left_out()[i]) std::printf("%s\n", gfx::message_key(gfx::Missing(i)));
    gfx::Image out;
    CHECK(card->read(picture, &out));
    return out;
}

// The color a pixel of the model should have; false: can't be told.
using Wanted = std::function<bool(const Pixel&, double (&)[4])>;

void compare(const std::string& what, const Seen& seen, const gfx::Image& got, double apart, const Wanted& wanted) {
    long long model = 0, compared = 0, around = 0, wrong = 0;
    double worst = 0;
    for (size_t i = 0; i < seen.size(); ++i) {
        const Pixel& p = seen[i];
        model += p.drawn;
        double want[4] = {0, 0, 0, 1};
        if (p.unsure || (p.drawn && !wanted(p, want))) continue;
        ++(p.drawn ? compared : around);
        double off = 0;
        for (size_t c = 0; c < 4; ++c) off = std::max(off, std::abs(got.rgba[i * 4 + c] - std::clamp(want[c], 0.0, 1.0) * 255));
        worst = std::max(worst, off);
        if (off > apart) {
            if (++wrong <= 3)
                std::printf("%s at %zu, %zu: %d %d %d %d, not %.1f %.1f %.1f %.1f\n", what.c_str(), i % kAcross, i / kAcross, got.rgba[i * 4], got.rgba[i * 4 + 1],
                            got.rgba[i * 4 + 2], got.rgba[i * 4 + 3], want[0] * 255, want[1] * 255, want[2] * 255, want[3] * 255);
        }
    }
    std::printf("%s: %lld of the model's %lld pixels compared and %lld around it, %lld wrong, at most %.2f of 255 apart\n", what.c_str(), compared, model, around, wrong,
                worst);
    CHECK(compared > 2000 && compared > model / 3 && around > 20000);
    failures += wrong > 0;
}

// Every stage hands on one source.
void only(gfx::DrawSettings& s, uint8_t source) {
    for (gfx::Stage& stage : s.stages) {
        stage = {};
        stage.color_sources[0] = stage.alpha_sources[0] = 15;
    }
    s.stages[0].color_sources[0] = s.stages[0].alpha_sources[0] = source;
    std::fill(std::begin(s.stages[0].color), std::end(s.stages[0].color), uint8_t(255));
    s.stage_buffer = {};
    s.fog = {};
    s.alpha_test.on = false;
    s.blend = {0, 0, 1, 1, 0, 0, {}};
}

// Each value the program hands on, made visible: ours beside the original's.
void compare_values(const std::string& what, OriginalProgram& program, const Told& told) {
    const Seen seen = seen_by_the_original(program, told);

    // Depth: a fog whose table begins again with each of its 128 steps, so one step of color is 1/32640.
    Told one = told;
    only(one.settings, 14);
    one.settings.fog.on = true;
    for (gfx::FogStep& step : one.settings.fog.table) step = {0, 2048};
    compare(what + ", depth", seen, drawn_by_ours(one), 1.5, [](const Pixel& p, double (&want)[4]) {
        const double step = p.depth * 128 - std::floor(p.depth * 128);
        want[0] = want[1] = want[2] = step;
        return step > 0.01 && step < 0.99 && p.off * 32640 < 1;
    });

    // Texture places: a texture whose every texel tells where it is.
    std::vector<uint8_t> texels(256 * 256 * 4);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x) {
            uint32_t at = (y / 8 * 32 + x / 8) * 64;
            for (uint32_t bit = 0; bit < 3; ++bit) at += (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
            const uint8_t texel[4] = {255, 0, uint8_t(y), uint8_t(x)};
            std::copy(texel, texel + 4, &texels[at * 4]);
        }
    for (uint8_t unit = 0; unit < 3; ++unit) {
        if (!told.settings.inputs[5 + unit].data) continue;   // 0, 0 at every corner, where four texels meet
        one = told;
        only(one.settings, uint8_t(3 + unit));
        gfx::TextureUnit& t = one.settings.textures[unit] = {};
        t.kind = unit ? 1 : 0;
        t.texels = texels.data();
        t.width = t.height = 256;
        t.wrap_s = t.wrap_t = 2;
        compare(what + ", texture place " + std::to_string(unit), seen, drawn_by_ours(one), 0.1, [unit](const Pixel& p, double (&want)[4]) {
            // The console's coordinates run up; a texture's first row is its highest.
            const double at[2] = {p.values[kUv0 + unit][0] * 256, (1 - p.values[kUv0 + unit][1]) * 256};
            bool sure = true;
            for (int i = 0; i < 2; ++i) {
                const double in_texel = at[i] - std::floor(at[i]);
                sure &= in_texel > 0.06 && in_texel < 0.94;
                want[i] = (int64_t(std::floor(at[i])) & 255) / 255.0;
            }
            return sure;
        });
    }

    one = told;
    only(one.settings, 0);
    compare(what + ", color", seen, drawn_by_ours(one), 0.1, [](const Pixel& p, double (&want)[4]) {
        std::copy(p.values[kColor], p.values[kColor] + 4, want);
        return true;
    });

    // The normal: three lights from the sides, one for each part of a color. docs/renderer.md, "Lights".
    for (const float side : {1.0f, -1.0f}) {
        one = told;
        only(one.settings, 1);
        one.settings.lighting = {};
        one.settings.lighting.count = 3;
        for (int i = 0; i < 3; ++i) {
            one.settings.lighting.lights[i].place[i] = side;
            one.settings.lighting.lights[i].diffuse[i] = 255;
        }
        compare(what + (side > 0 ? ", normal" : ", normal, the other side"), seen, drawn_by_ours(one), 3, [side](const Pixel& p, double (&want)[4]) {
            const double* const q = p.values[kTurn];
            const double square = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
            if (square < 0.01) return false;   // two turns that cancel out
            want[0] = side * 2 * (q[0] * q[2] + q[3] * q[1]) / square;
            want[1] = side * 2 * (q[1] * q[2] - q[3] * q[0]) / square;
            want[2] = side * (1 - 2 * (q[0] * q[0] + q[1] * q[1]) / square);
            return true;
        });
    }

    // The view: how far away three lights are, each growing weaker with the distance over the size of the model.
    double least[3] = {1e9, 1e9, 1e9}, most[3] = {-1e9, -1e9, -1e9};
    for (const Pixel& p : seen)
        for (int i = 0; i < 3 && p.drawn; ++i) least[i] = std::min(least[i], -p.values[kView][i]), most[i] = std::max(most[i], -p.values[kView][i]);
    const double size = std::hypot(most[0] - least[0], most[1] - least[1], most[2] - least[2]);
    one = told;
    only(one.settings, 2);
    one.settings.lighting = {};
    one.settings.lighting.count = 3;
    for (int i = 0; i < 256; ++i) one.settings.lighting.falloff[i] = {uint16_t(i * 16), 8};   // from 0 to 1
    for (int i = 0; i < 3; ++i) {
        gfx::Light& light = one.settings.lighting.lights[i];
        light.is_point = light.falls_off = true;
        for (int k = 0; k < 3; ++k) light.place[k] = float(k == i ? most[k] : least[k]);
        light.highlights[0][i] = 255;
        light.falloff_scale = float(0.99 / size);
    }
    const gfx::Lighting lighting = one.settings.lighting;
    compare(what + ", view", seen, drawn_by_ours(one), 1, [&](const Pixel& p, double (&want)[4]) {
        for (int i = 0; i < 3; ++i) {
            const float (&at)[3] = lighting.lights[i].place;
            want[i] = std::hypot(p.values[kView][0] + at[0], p.values[kView][1] + at[1], p.values[kView][2] + at[2]) * lighting.lights[i].falloff_scale;
        }
        return true;
    });
}

// The model's own colors: its texture, its largest size and one texel to a pixel, through the six stages as docs/renderer.md has them.
void compare_colors(const std::string& what, OriginalProgram& program, const Told& told) {
    Told one = told;
    gfx::DrawSettings& s = one.settings;
    gfx::TextureUnit& t = s.textures[0];
    t.magnify_linear = false;
    t.minify = t.first_size = t.last_size = 0;
    const std::vector<uint8_t> texels = gfx::decode_texture(t.format, t.width, t.height, static_cast<const uint8_t*>(t.texels));
    CHECK(t.wrap_s == 2 && t.wrap_t == 2 && s.lighting.count == 0);
    compare(what + ", the model's colors", seen_by_the_original(program, one), drawn_by_ours(one), 1.5, [&](const Pixel& p, double (&want)[4]) {
        const double at[2] = {p.values[kUv0][0] * t.width, (1 - p.values[kUv0][1]) * t.height};
        for (const double a : at)
            if (a - std::floor(a) < 0.02 || a - std::floor(a) > 0.98) return false;
        const uint8_t* const texel = &texels[size_t((int(std::floor(at[1])) & (t.height - 1)) * t.width + (int(std::floor(at[0])) & (t.width - 1))) * 4];
        double before[4], now[4];
        for (int c = 0; c < 4; ++c) before[c] = p.values[kColor][c];
        for (const gfx::Stage& stage : s.stages) {
            for (int c = 0; c < 4; ++c) {
                double in[3];
                for (int k = 0; k < 3; ++k) {
                    const uint8_t from = c < 3 ? stage.color_sources[k] : stage.alpha_sources[k], part = c < 3 ? stage.color_operands[k] : stage.alpha_operands[k];
                    CHECK(part == 0 || (c < 3 && (part == 2 || part == 3)));   // as it is, its alpha, 1 less its alpha
                    const int of = part ? 3 : c;
                    in[k] = from == 0 ? p.values[kColor][of] : from == 1 ? (of < 3 ? s.lighting.overall[of] / 255.0 : 1) : from == 3 ? texel[of] / 255.0 : from == 14 ? stage.color[of] / 255.0 : before[of];
                    if (part == 3) in[k] = 1 - in[k];
                }
                const uint8_t how = stage.combine[c == 3];
                CHECK(how <= 2 || how == 8);
                const double v = how == 0 ? in[0] : how == 1 ? in[0] * in[1] : how == 2 ? in[0] + in[1] : in[0] * in[1] + in[2];
                now[c] = std::clamp(v * (1 << stage.scale[c == 3]), 0.0, 1.0);
            }
            std::copy(now, now + 4, before);
        }
        std::copy(now, now + 4, want);
        if (s.fog.on) {
            CHECK(!s.fog.flipped);
            const double step = std::clamp(p.depth, 0.0, 1.0) * 128;
            const gfx::FogStep& from = s.fog.table[std::min(int(step), 127)];
            const double keeps = std::clamp((from.value + from.step * (step - std::floor(step))) / 2048, 0.0, 1.0);
            for (int c = 0; c < 3; ++c) want[c] = want[c] * keeps + s.fog.color[c] / 255.0 * (1 - keeps);
        }
        return true;
    });
}

// What depth the model leaves behind: something flat and red that lies between its nearest and its farthest shows wherever nothing is nearer.
void compare_kept_depth(const std::string& what, OriginalProgram& program, const Told& told) {
    const Seen seen = seen_by_the_original(program, told);
    double least = 1, most = 0;
    for (const Pixel& p : seen)
        if (p.drawn) least = std::min(least, p.depth), most = std::max(most, p.depth);
    const double middle = least + (most - least) * 0.4;
    std::printf("%s: depths from %.6f to %.6f\n", what.c_str(), least, most);
    Told one = told;
    only(one.settings, 14);
    const Quad quad({1, 0, 0, 1});
    Told flat{plain_settings(kAcross, kLength), {}};
    flat.draw = quad.draw(flat.settings);
    flat.settings.changed = ~0u;
    flat.settings.depth = {true, false, 4, 15};
    flat.settings.depth_range = {told.settings.depth_range.by_w, 0, float(middle)};
    long long before = 0, behind = 0, wrong = 0;
    const gfx::Image got = drawn_by_ours(one, &flat);
    for (size_t i = 0; i < seen.size(); ++i) {
        const Pixel& p = seen[i];
        if (p.unsure || (p.drawn && std::abs(p.depth - middle) < 1e-5 + p.off)) continue;
        const bool nearer = p.drawn && p.depth < middle;
        if (p.drawn) ++(nearer ? before : behind);
        wrong += got.rgba[i * 4 + 1] != (nearer ? 255 : 0);
    }
    std::printf("%s, the depth it leaves: %lld pixels before the flat thing, %lld behind it, %lld wrong\n", what.c_str(), before, behind, wrong);
    CHECK(before > 1000 && behind > 1000 && wrong == 0);
}

// The settings with one switch on of the three for joints, and with the others as they are.
Told with_joints(Told told, int which) {
    uint16_t& switches = told.settings.numbers.switches;
    switches = uint16_t((switches & ~0b1110u) | 1u << which);
    return told;
}

std::vector<uint8_t> bytes_of(file::Registry& devices, const std::string& path) {
    file::FilePtr file;
    if (!devices.open_file(path, &file)) {
        std::printf("no %s\n", path.c_str());
        std::exit(1);
    }
    const file::Bytes bytes = file->bytes();
    return {bytes.begin(), bytes.end()};
}

}  // namespace

int main() {
    if (!start_unseen()) return 1;
    crt::set_game_float_mode();
    std::string why;
    const char* const dump = std::getenv("MSR_DUMP");
    const auto rom = open_dump_files(dump ? dump : "", &why);
    gfx::GraphicsCard::Failure failure;
    card = rom ? gfx::GraphicsCard::open(&failure, true) : nullptr;
    if (!card) {
        std::printf("%s%s\n", why.c_str(), failure.why.c_str());
        return 1;
    }
    picture = card->make_picture(kAcross, kLength);
    NoSaves saves;
    const auto files = file::start_files(rom.get(), &saves);
    CHECK(files->manager->mount(StringId(kPack)));
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    const auto resources = resource::start_resources(&files->devices);
    Keeper keeper;
    g_renderer = &keeper;
    auto drawing = std::make_unique<FrameDrawing>();
    g_frame_drawing = drawing.get();
    drawing->start(files->devices, *resources);
    auto* const loaded = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId(kModel), resource::Group::Graphics, resource::kPlain));
    if (!loaded || !loaded->model()) {
        std::printf("the model isn't there\n");
        return 1;
    }
    auto object = std::make_unique<ModelObject>();
    object->set_resource(loaded);
    CHECK(!object->m_meshes.empty());

    // Seen from its front, to one side and from above. At rest its joints haven't moved, so it lies about its shift.
    const ObjectMesh& mesh = object->m_meshes.at(0);
    const Vector3 middle = mesh.m_shift, half = mesh.m_half_size;
    const float radius = std::sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
    std::printf("%s: middle %g %g %g, half its size %g %g %g, %zu joints, %u triangles\n", kModel, double(middle.x), double(middle.y), double(middle.z), double(half.x),
                double(half.y), double(half.z), object->m_skeleton->m_joints.size(), object->m_triangles);
    CameraView camera;
    camera.make_matrices();
    CameraMatrices& matrices = *camera.m_matrices;
    camera.m_target = middle;
    const float away = 4 * radius;
    const Vector3 from{0.42f, 0.18f, 0.889f};
    camera.m_eye = {middle.x + from.x * away, middle.y + from.y * away, middle.z + from.z * away};
    matrices.m_view = look_at(camera.m_eye, middle, camera.m_up);
    const float up = 5.5f, nearest = away - 1.5f * radius, farthest = away + 1.5f * radius;
    matrices.m_projection = {{{up, 0, 0, 0}, {0, up / (400.0f / 240.0f), 0, 0}, {0, 0, farthest / (farthest - nearest), -1}, {0, 0, nearest * farthest / (farthest - nearest), 0}}};

    Drawer& drawer = *drawing->m_drawer;
    drawer.tell_frame();
    begin_view(drawer, {0, 0, 400, 240, 0, 1});
    keeper.told.clear();
    set_camera(drawer, camera);
    draw_object(drawer, *object, nullptr);
    end_view(drawer);
    same("draws", (long long)keeper.told.size(), 1);
    if (keeper.told.empty()) return finish("a model at rest");
    const Told told = keeper.told[0];
    const gfx::DrawSettings& s = told.settings;
    std::printf("%s, %u corners, switches %X, viewport %u %u %u %u, depth test %d write %d compare %d, range %g %g, cull %d, blend %d %d, alpha test %d, texture %dx%d format %d sizes %d to %d minify %d wrap %d %d\n",
                s.program, told.draw.count, s.numbers.switches, s.viewport.x, s.viewport.y, s.viewport.width, s.viewport.height, s.depth.test, s.depth.write, s.depth.compare,
                double(s.depth_range.scale), double(s.depth_range.offset), s.cull, s.blend.color_source, s.blend.color_target, s.alpha_test.on, s.textures[0].width, s.textures[0].height,
                s.textures[0].format, s.textures[0].first_size, s.textures[0].last_size, s.textures[0].minify, s.textures[0].wrap_s, s.textures[0].wrap_t);

    const gfx::Image ours = drawn_by_ours(told);
    if (const char* const folder = std::getenv("MSR_PICTURES")) CHECK(ours.upright().save_png(std::string(folder) + "/model_at_rest.png"));

    OriginalProgram program(bytes_of(files->devices, "system/shd/mp_texmtl00_ctr.bshdat"));
    compare_colors("as told", program, told);
    compare_values("as told", program, told);
    compare_kept_depth("as told", program, told);

    // Once more in fog, which makes the depth count by distance (0x0058D224), then the same without the fog itself.
    CHECK(!s.depth_range.by_w);
    drawer.m_fog = true;
    drawer.m8C54 = farthest;
    drawer.m_fog_start = 0.4f, drawer.m_fog_end = 1.1f;
    drawer.m_fog_color[0] = 0.5f, drawer.m_fog_color[1] = 0.6f, drawer.m_fog_color[2] = 0.8f;
    drawer.tell_frame();
    begin_view(drawer, {0, 0, 400, 240, 0, 1});
    keeper.told.clear();
    set_camera(drawer, camera);
    draw_object(drawer, *object, nullptr);
    end_view(drawer);
    CHECK(keeper.told.size() == 1 && keeper.told[0].settings.depth_range.by_w && keeper.told[0].settings.fog.on);
    Told foggy = keeper.told[0];
    if (const char* const folder = std::getenv("MSR_PICTURES")) CHECK(drawn_by_ours(foggy).upright().save_png(std::string(folder) + "/model_in_fog.png"));
    compare_colors("in fog", program, foggy);
    foggy.settings.fog.on = false;
    compare_colors("by distance", program, foggy);
    compare_values("by distance", program, foggy);
    compare_kept_depth("by distance", program, foggy);
    foggy.settings.depth_range.offset = 0.01f / farthest;
    compare_values("by distance, moved", program, foggy);

    // What no draw of this model asks for: the joints turned and moved, then the program's other ways.
    Told bent = told;
    for (int joint = 0; joint < 20; ++joint) {
        const float to = 0.02f * float(joint % 7 - 3), c = std::cos(to), sn = std::sin(to);
        const float rows[3][4] = {{c, 0, sn, float(joint % 5) - 2}, {0, 1.02f, 0, float(joint % 3) * 2 - 2}, {-sn, 0, c, float(joint % 4)}};
        std::memcpy(bent.settings.numbers.rows[19 + 3 * joint], rows, sizeof rows);
    }
    compare_values("several joints", program, with_joints(bent, 3));
    compare_values("one joint", program, with_joints(bent, 2));
    compare_values("no joints", program, with_joints(bent, 1));
    Told other = told;
    std::vector<float> uvs;
    for (uint32_t i = 0; i < 0x4000; ++i) uvs.push_back(float(i % 97) / 2048);
    const auto bytes = uint32_t(uvs.size() * sizeof(float));
    other.settings.inputs[6] = {2, 3, uvs.data(), 8, bytes, {}};
    other.settings.inputs[7] = {2, 3, uvs.data() + 1, 12, bytes - 4, {}};
    const float moved[2][4] = {{0.8f, 0.3f, 0, 0.1f}, {-0.2f, 1.1f, 0.25f, 0}};
    std::memcpy(other.settings.numbers.rows[13], moved, sizeof moved);
    other.settings.numbers.rows[95][0] = 1;
    compare_values("the second texture place, moved", program, other);
    other.settings.numbers.rows[95][0] = 2;
    other.settings.numbers.switches &= uint16_t(~(1u << 4 | 1u << 8));
    compare_values("the third, without normals", program, other);

    object.reset();
    resources->give_back(loaded);
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("a model at rest");
}
