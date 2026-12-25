// A model of the player's, at rest, from its file to a picture, without a window: loaded, put before a camera placed by hand and drawn by the game's
// own code. What the renderer is told is then drawn twice: by ours on the graphics card, and here, pixel by pixel, from what the original's own
// vertex program (the player's shader file, run by original_program.h) makes of the same corners. The model, its texture and the program are from
// the player's copy (MSR_DUMP). With MSR_PICTURES, a folder, the picture is saved there.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "drawn_beside.h"
#include "platform/gfx/texture_decoder.h"

namespace {

// One of the game's enemies, a mesh in one material without light.
constexpr const char* kPack = "packs/cutscenes/postcredits.pkg";
constexpr const char* kModel = "actors/characters/hornoad/models/hornoad.bcmdl";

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
        const double at[2] = {p.values[kUvOut0][0] * t.width, (1 - p.values[kUvOut0][1]) * t.height};
        for (const double a : at)
            if (a - std::floor(a) < 0.02 || a - std::floor(a) > 0.98) return false;
        const uint8_t* const texel = &texels[size_t((int(std::floor(at[1])) & (t.height - 1)) * t.width + (int(std::floor(at[0])) & (t.width - 1))) * 4];
        double before[4], now[4];
        for (int c = 0; c < 4; ++c) before[c] = p.values[kColorOut][c];
        for (const gfx::Stage& stage : s.stages) {
            for (int c = 0; c < 4; ++c) {
                double in[3];
                for (int k = 0; k < 3; ++k) {
                    const uint8_t from = c < 3 ? stage.color_sources[k] : stage.alpha_sources[k], part = c < 3 ? stage.color_operands[k] : stage.alpha_operands[k];
                    CHECK(part == 0 || (c < 3 && (part == 2 || part == 3)));   // as it is, its alpha, 1 less its alpha
                    const int of = part ? 3 : c;
                    in[k] = from == 0 ? p.values[kColorOut][of] : from == 1 ? (of < 3 ? s.lighting.overall[of] / 255.0 : 1) : from == 3 ? texel[of] / 255.0 : from == 14 ? stage.color[of] / 255.0 : before[of];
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

}  // namespace

int main() {
    if (!start_unseen()) return 1;
    crt::set_game_float_mode();
    DrawnModels models;
    if (!models.start()) return 1;
    CHECK(models.files->manager->mount(StringId(kPack)));
    auto* const loaded = models.load(kModel);
    if (!loaded) return 1;
    Keeper& keeper = models.keeper;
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
    const float away = 4 * radius, farthest = away + 1.5f * radius;
    look_at_model(camera, middle, radius, {0.42f, 0.18f, 0.889f});

    Drawer& drawer = *models.drawing->m_drawer;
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

    OriginalProgram program(bytes_of(models.files->devices, "system/shd/mp_texmtl00_ctr.bshdat"));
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
    models.resources->give_back(loaded);
    return finish("a model at rest");
}
