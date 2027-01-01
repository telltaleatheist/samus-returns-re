// A model of the player's drawn twice, for the tests: by ours on the graphics card, and pixel by pixel from what the original's own vertex program (the
// player's shader file, run by original_program.h) makes of the same corners.
#pragma once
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

using namespace msr;
using namespace msr::game;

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
enum Output { kPlaceOut, kTurnOut, kViewOut, kUvOut0, kUvOut1, kUvOut2, kColorOut, kOutputs };

struct Pixel {
    bool drawn = false, unsure = false;   // unsure: so near an edge, or two surfaces so near each other, that rounding decides
    double depth = 1, second = 1;         // of what is seen, and of the nearest thing it hides
    double off = 0;                       // how much the depth changes over 1/128 of a pixel: the graphics card moves corners by up to half of that
    double values[kOutputs][4] = {};
    double uv_off[3] = {};                // the same for the texture places
};
using Seen = std::vector<Pixel>;

// One corner's input as the settings have it.
inline Number4 input_of(const gfx::VertexInput& in, uint32_t corner) {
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

inline void tell(OriginalProgram& program, const gfx::DrawSettings& s) {
    for (size_t i = 0; i < 96; ++i) std::copy(s.numbers.rows[i], s.numbers.rows[i] + 4, program.rows[i].begin());
    program.switches = s.numbers.switches;
    for (size_t i = 0; i < 4; ++i) std::copy(s.numbers.loops[i], s.numbers.loops[i] + 3, program.loops[i].begin());
}

inline void run_corner(OriginalProgram& program, const gfx::DrawSettings& s, uint32_t corner) {
    for (size_t n = 0; n < 12; ++n)
        if (s.inputs[n].count) program.inputs[n] = input_of(s.inputs[n], corner);
    program.run();
}

inline Seen seen_by_the_original(OriginalProgram& program, const Told& told) {
    const gfx::DrawSettings& s = told.settings;
    tell(program, s);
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
                run_corner(program, s, index);
                at->second = program.outputs;
            }
            out[k] = &at->second;
            const Number4& place = (*out[k])[kPlaceOut];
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
        const double longest = std::max({std::hypot(x[1] - x[0], y[1] - y[0]), std::hypot(x[2] - x[1], y[2] - y[1]), std::hypot(x[0] - x[2], y[0] - y[2])});
        const bool thin = std::abs(area) < 1.5 * longest;   // so few pixels across, what moves a corner a little moves its share a lot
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
                p.unsure |= thin;
                p.depth = depth;
                const auto change = [&](double a, double b, double c) {
                    return (std::abs((b - a) * (y[2] - y[0]) - (c - a) * (y[1] - y[0])) + std::abs((c - a) * (x[1] - x[0]) - (b - a) * (x[2] - x[0]))) / std::abs(area) / 128;
                };
                p.off = change(at_corner[0], at_corner[1], at_corner[2]);
                for (size_t n = 0; n < 3; ++n) {
                    const auto uv = [&](size_t k, size_t part) { return double((*out[k])[kUvOut0 + n][part]); };
                    p.uv_off[n] = std::max(change(uv(0, 0), uv(1, 0), uv(2, 0)), change(uv(0, 1), uv(1, 1), uv(2, 1)));
                }
                for (size_t n = 0; n < kOutputs; ++n)
                    for (size_t part = 0; part < 4; ++part) {
                        p.values[n][part] = 0;
                        for (size_t k = 0; k < 3; ++k) p.values[n][part] += double((*out[k])[n][part]) * share[k] / w[k] / by_w;
                    }
            }
    }
    for (Pixel& p : seen) p.unsure |= p.drawn && p.second - p.depth < 1e-5 + p.off;
    return seen;
}

inline std::unique_ptr<gfx::GraphicsCard> card;
inline gfx::GraphicsCard::Picture picture;

// Black where nothing is.
inline gfx::Image drawn_by_ours(Told told, const Told* after = nullptr) {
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

// The color a pixel of the model should have; false: can't be told. A part of it that can't be is kUntold.
constexpr double kUntold = -1;
using Wanted = std::function<bool(const Pixel&, double (&)[4])>;

inline void compare(const std::string& what, const Seen& seen, const gfx::Image& got, double apart, const Wanted& wanted) {
    long long model = 0, compared = 0, around = 0, wrong = 0;
    double worst = 0;
    for (size_t i = 0; i < seen.size(); ++i) {
        const Pixel& p = seen[i];
        model += p.drawn;
        double want[4] = {0, 0, 0, 1};
        if (p.unsure || (p.drawn && !wanted(p, want))) continue;
        ++(p.drawn ? compared : around);
        double off = 0;
        for (size_t c = 0; c < 4; ++c)
            if (want[c] != kUntold) {   // the mixing stages cut down, by less than one
                const double over = got.rgba[i * 4 + c] - std::clamp(want[c], 0.0, 1.0) * 255;
                off = std::max({off, over, -1 - over});
            }
        worst = std::max(worst, off);
        if (off > apart) {
            if (++wrong <= 3)
                std::printf("%s at %zu, %zu: %d %d %d %d, not %.1f %.1f %.1f %.1f\n", what.c_str(), i % kAcross, i / kAcross, got.rgba[i * 4], got.rgba[i * 4 + 1],
                            got.rgba[i * 4 + 2], got.rgba[i * 4 + 3], want[0] * 255, want[1] * 255, want[2] * 255, want[3] * 255);
        }
    }
    std::printf("%s: %lld of the model's %lld pixels compared and %lld around it, %lld wrong, at most %.2f of 255 apart\n", what.c_str(), compared, model, around, wrong,
                worst);
    CHECK(compared > 2000 && compared > model / 4 && around > 20000);
    failures += wrong > 0;
}

// Every stage hands on one source.
inline void only(gfx::DrawSettings& s, uint8_t source) {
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

inline bool is_the_same(const Seen& seen, size_t output) {
    const Pixel* some = nullptr;
    for (const Pixel& p : seen) {
        if (!p.drawn) continue;
        if (!some) some = &p;
        if (std::abs(p.values[output][0] - some->values[output][0]) + std::abs(p.values[output][1] - some->values[output][1]) > 1e-6) return false;
    }
    return true;
}

// Each value the program hands on, made visible: ours beside the original's.
inline void compare_values(const std::string& what, OriginalProgram& program, const Told& told) {
    const Seen seen = seen_by_the_original(program, told);

    // Depth: a fog whose table begins again with each of its 128 steps, so one step of color is 1/32640.
    Told one = told;
    only(one.settings, 14);
    one.settings.fog.on = true;
    for (gfx::FogStep& step : one.settings.fog.table) step = {0, 2048};
    compare(what + ", depth", seen, drawn_by_ours(one), 1, [](const Pixel& p, double (&want)[4]) {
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
        if (is_the_same(seen, kUvOut0 + unit)) continue;   // mostly 0, 0, where four texels meet
        one = told;
        only(one.settings, uint8_t(3 + unit));
        // A part that is one value all over can lie on a texel's edge everywhere, as 0.5 does. The other part is compared then.
        bool level[2];
        for (size_t i = 0; i < 2; ++i) {
            double least = 1e9, most = -1e9;
            for (const Pixel& p : seen)
                if (p.drawn) least = std::min(least, p.values[kUvOut0 + unit][i]), most = std::max(most, p.values[kUvOut0 + unit][i]);
            level[i] = (most - least) * 256 < 0.05;
        }
        gfx::TextureUnit& t = one.settings.textures[unit] = {};
        t.kind = unit ? 1 : 0;
        t.texels = texels.data();
        t.width = t.height = 256;
        t.wrap_s = t.wrap_t = 2;
        compare(what + ", texture place " + std::to_string(unit), seen, drawn_by_ours(one), 0.1, [unit, level](const Pixel& p, double (&want)[4]) {
            // The console's coordinates run up; a texture's first row is its highest.
            const double at[2] = {p.values[kUvOut0 + unit][0] * 256, (1 - p.values[kUvOut0 + unit][1]) * 256};
            bool sure = true;
            for (int i = 0; i < 2; ++i) {
                const double in_texel = at[i] - std::floor(at[i]);
                const bool inside = std::abs(in_texel - 0.5) < 0.44 - p.uv_off[unit] * 256;
                sure &= inside || level[i];
                want[i] = inside ? (int64_t(std::floor(at[i])) & 255) / 255.0 : kUntold;
            }
            return sure && (want[0] != kUntold || want[1] != kUntold);
        });
    }

    one = told;
    only(one.settings, 0);
    compare(what + ", color", seen, drawn_by_ours(one), 0.25, [](const Pixel& p, double (&want)[4]) {
        std::copy(p.values[kColorOut], p.values[kColorOut] + 4, want);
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
        compare(what + (side > 0 ? ", normal" : ", normal, the other side"), seen, drawn_by_ours(one), 2.5, [side](const Pixel& p, double (&want)[4]) {
            const double* const q = p.values[kTurnOut];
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
        for (int i = 0; i < 3 && p.drawn; ++i) least[i] = std::min(least[i], -p.values[kViewOut][i]), most[i] = std::max(most[i], -p.values[kViewOut][i]);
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
    compare(what + ", view", seen, drawn_by_ours(one), 0.5, [&](const Pixel& p, double (&want)[4]) {
        for (int i = 0; i < 3; ++i) {
            const float (&at)[3] = lighting.lights[i].place;
            want[i] = std::hypot(p.values[kViewOut][0] + at[0], p.values[kViewOut][1] + at[1], p.values[kViewOut][2] + at[2]) * lighting.lights[i].falloff_scale;
        }
        return true;
    });
}

// The settings with one switch on of the three for joints, and with the others as they are.
inline Told with_joints(Told told, int which) {
    uint16_t& switches = told.settings.numbers.switches;
    switches = uint16_t((switches & ~0b1110u) | 1u << which);
    return told;
}

inline std::vector<uint8_t> bytes_of(file::Registry& devices, const std::string& path) {
    file::FilePtr file;
    if (!devices.open_file(path, &file)) {
        std::printf("no %s\n", path.c_str());
        std::exit(1);
    }
    const file::Bytes bytes = file->bytes();
    return {bytes.begin(), bytes.end()};
}

// The player's models, loaded and drawn by the game's own code. What it tells the renderer is kept.
struct DrawnModels {
    std::unique_ptr<file::Storage> rom;
    NoSaves saves;
    std::unique_ptr<file::Files> files;
    GameClock clock;
    std::unique_ptr<resource::ResourceManager> resources;
    Keeper keeper;
    std::unique_ptr<FrameDrawing> drawing;

    bool start() {
        std::string why;
        const char* const dump = std::getenv("MSR_DUMP");
        rom = open_dump_files(dump ? dump : "", &why);
        gfx::GraphicsCard::Failure failure;
        card = rom ? gfx::GraphicsCard::open(&failure, true) : nullptr;
        if (!card) {
            std::printf("%s%s\n", why.c_str(), failure.why.c_str());
            return false;
        }
        picture = card->make_picture(kAcross, kLength);
        files = file::start_files(rom.get(), &saves);
        g_clock = &clock;
        clock.restart();
        resources = resource::start_resources(&files->devices);
        g_renderer = &keeper;
        drawing = std::make_unique<FrameDrawing>();
        g_frame_drawing = drawing.get();
        drawing->start(files->devices, *resources);
        return true;
    }
    ~DrawnModels() {
        drawing.reset();
        g_frame_drawing = nullptr;
        g_renderer = nullptr;
    }
    resource::GraphicsResource* load(const char* model) {
        auto* const loaded = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId(model), resource::Group::Graphics, resource::kPlain));
        if (loaded && loaded->model()) return loaded;
        std::printf("no %s\n", model);
        return nullptr;
    }
};

// Seen from a way off that is 4 times the radius; what is nearer than 2.5 or farther than 5.5 isn't seen.
inline void look_at_model(CameraView& camera, const Vector3& middle, float radius, const Vector3& from) {
    camera.make_matrices();
    CameraMatrices& matrices = *camera.m_matrices;
    camera.m_target = middle;
    const float away = 4 * radius;
    camera.m_eye = {middle.x + from.x * away, middle.y + from.y * away, middle.z + from.z * away};
    matrices.m_view = look_at(camera.m_eye, middle, camera.m_up);
    const float up = 5.5f, nearest = away - 1.5f * radius, farthest = away + 1.5f * radius;
    matrices.m_projection = {{{up, 0, 0, 0}, {0, up / (400.0f / 240.0f), 0, 0}, {0, 0, farthest / (farthest - nearest), -1}, {0, 0, nearest * farthest / (farthest - nearest), 0}}};
}
