// Models of the player's, at rest, in the scene's world by the game's own way: things in a pass, seen by its camera, put in order and drawn. What the renderer is
// told is what it is told of the same model at the same place by itself (model_at_rest_test.cpp has that against the original), the see-through ones
// last and from the farthest on. With MSR_PICTURES, a folder, the picture is saved there, which asks the graphics card.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kPacks[] = {"packs/cutscenes/postcredits.pkg", "packs/cutscenes/planetarrival.pkg"};
constexpr const char* kCreature = "actors/characters/hornoad/models/hornoad.bcmdl";
constexpr const char* kClouds = "cutscenes/planetarrival/models/cloudssurface/cloudsurface.bcmdl";   // a see-through part and a solid one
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

// What a draw doesn't use is left from the one before, so that is passed over: `rows` are the joints' that this mesh has.
bool is_same(const Told& a, const Told& b, size_t rows) {
    const gfx::DrawSettings &s = a.settings, &t = b.settings;
    bool same = a.draw.indices == b.draw.indices && a.draw.count == b.draw.count && std::strcmp(s.program, t.program) == 0;
    same = same && std::memcmp(s.numbers.rows, t.numbers.rows, 13 * sizeof s.numbers.rows[0]) == 0 && std::memcmp(s.numbers.rows[19], t.numbers.rows[19], rows * sizeof s.numbers.rows[0]) == 0 && s.numbers.switches == t.numbers.switches;
    for (int i = 0; i < 12; ++i)
        same = same && !s.inputs[i].data == !t.inputs[i].data && (!s.inputs[i].data || (s.inputs[i].data == t.inputs[i].data && s.inputs[i].stride == t.inputs[i].stride));
    for (uint8_t i = 0; i < 3; ++i) {
        const auto takes = [&](const gfx::Stage& stage) { return std::count(stage.color_sources, stage.color_sources + 3, uint8_t(3 + i)) > 0; };
        if (std::any_of(std::begin(s.stages), std::end(s.stages), takes)) same = same && s.textures[i].texels == t.textures[i].texels;
    }
    return same && s.blend.color_source == t.blend.color_source && s.blend.color_target == t.blend.color_target && s.depth.test == t.depth.test &&
           s.depth.write == t.depth.write && s.cull == t.cull && s.viewport.width == t.viewport.width && s.depth_range.scale == t.depth_range.scale;
}

struct Standing {
    const char* file;
    Vector3 place, angles;
    float scale;
    resource::GraphicsResource* loaded;
    std::unique_ptr<ModelInPass> thing;
    uint32_t marks;
};

}  // namespace

int main() {
    if (!start_unseen()) return 1;
    crt::set_game_float_mode();
    std::string why;
    const char* const dump = std::getenv("MSR_DUMP");
    const auto rom = open_dump_files(dump ? dump : "", &why);
    if (!rom) {
        std::printf("%s\n", why.c_str());
        return 1;
    }
    NoSaves saves;
    const auto files = file::start_files(rom.get(), &saves);
    for (const char* const pack : kPacks) CHECK(files->manager->mount(StringId(pack)));
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    const auto resources = resource::start_resources(&files->devices);
    Keeper keeper;
    g_renderer = &keeper;
    auto drawing = std::make_unique<FrameDrawing>();
    g_frame_drawing = drawing.get();
    drawing->start(files->devices, *resources);
    drawing->m_on = true;

    // The world's own kind of layer, which its level makes, isn't ported: this is the flat passes'. The camera still looks for what it sees.
    ScenePass& world = *drawing->m_scene->m_passes[kPassWorld];
    world.set_layer(new SceneLayer);
    auto camera = std::make_unique<CameraObject>();
    camera->m_object.m_view->make_matrices();
    show_through(camera.get(), kPassWorld);
    camera->m_object.look_back({0, 150, 1100}, 30, 5000);
    camera->m_object.look_at({0, 60, 0});

    std::vector<Standing> all;
    all.push_back({kClouds, {-60, 60, 250}, {1.2f, 0, 0}, 0.08f, nullptr, nullptr, kNoPass | 1});
    all.push_back({kCreature, {-140, 0, 0}, {0, 0.7f, 0}, 1, nullptr, nullptr, kNoPass | 1});
    all.push_back({kClouds, {60, 90, -200}, {1.2f, 0, 0}, 0.08f, nullptr, nullptr, kNoPass | 1});
    all.push_back({kCreature, {130, 0, -100}, {0, -0.6f, 0}, 1, nullptr, nullptr, kNoPass | 1});
    all.push_back({kCreature, {5000, 0, 0}, {0, 0, 0}, 1, nullptr, nullptr, kNoPass | 1});   // out of sight
    for (Standing& one : all) {
        one.loaded = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId(one.file), resource::Group::Graphics, resource::kPlain));
        if (!one.loaded || !one.loaded->model()) {
            std::printf("no %s\n", one.file);
            return 1;
        }
        one.thing = std::make_unique<ModelInPass>();
        CHECK(put_in_pass(one.marks, *one.thing, kPassWorld));
        one.thing->show_file(one.loaded);
        CHECK(one.thing->m_item->model() && one.thing->m_bounds.m_radius > 1);
        one.thing->set_place(one.place);
        one.thing->set_angles(one.angles);
        one.thing->set_scale({one.scale, one.scale, one.scale});
    }
    drawing->begin();
    drawing->prepare(1.0f / 30);
    keeper.told.clear();
    drawing->draw();
    const std::vector<Told> told = keeper.told;

    CHECK(all[0].thing->m_seen && all[1].thing->m_seen && all[2].thing->m_seen && all[3].thing->m_seen && !all[4].thing->m_seen);

    // Each by itself. In the scene the four solid parts come first, then the see-through ones, the farthest first.
    Drawer& drawer = *drawing->m_drawer;
    struct Alone {
        Told told;
        size_t rows;
        bool solid;
    };
    std::vector<std::vector<Alone>> alone;
    for (const size_t i : {1, 3, 2, 0}) {
        const Standing& one = all[i];
        ModelObject object;
        object.set_resource(one.loaded);
        ObjectPlace place;
        place.move_to(one.place);
        place.turn_to(one.angles);
        place.scale_to({one.scale, one.scale, one.scale});
        object.m40 = place.matrix();
        drawer.tell_frame();
        begin_view(drawer, {0, 0, 400, 240, 0, 1});
        set_camera(drawer, *camera->m_object.m_view);
        drawer.m_drawn_flags = 0xF;
        alone.emplace_back();
        for (const ObjectNode& node : object.m_nodes) {
            keeper.told.clear();
            draw_object(drawer, object, &node);
            CHECK(keeper.told.size() == 1);
            if (keeper.told.size() == 1) alone.back().push_back({keeper.told[0], 3 * node.m_mesh->m_parts.at(0).m_rows.size(), (node.m_material->m_state.flags & 1) != 0});
        }
        end_view(drawer);
        std::stable_partition(alone.back().begin(), alone.back().end(), [](const Alone& part) { return part.solid; });
    }
    CHECK(alone[0].size() == 1 && alone[1].size() == 1 && alone[2].size() == 2 && alone[3].size() == 2);
    same("draws", (long long)told.size(), 6);
    if (failures) std::_Exit(finish("models in the scene"));
    for (const auto& one : alone)
        CHECK(std::count_if(told.begin(), told.begin() + 4, [&](const Told& t) { return is_same(t, one[0].told, one[0].rows); }) == 1);
    CHECK(is_same(told[4], alone[2][1].told, alone[2][1].rows) && is_same(told[5], alone[3][1].told, alone[3][1].rows) && !is_same(told[4], told[5], 0));

    if (const char* const folder = std::getenv("MSR_PICTURES")) {
        gfx::GraphicsCard::Failure failure;
        const auto card = gfx::GraphicsCard::open(&failure, true);
        if (!card) return 1;
        gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
        {
            gfx::SettingsRenderer renderer(card.get());
            renderer.draw_in(picture);
            renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
            for (Told one : told) {
                one.settings.changed = ~0u;
                renderer.draw(one.settings, one.draw);
            }
            same("draws left out of the picture", (long long)renderer.refused(), 0);
        }
        gfx::Image out;
        CHECK(card->read(picture, &out));
        CHECK(out.upright().save_png(std::string(folder) + "/models_in_scene.png"));
    }

    // Taken away, nothing of them is left.
    for (Standing& one : all) {
        take_from_pass(one.marks, *one.thing);
        const int uses = one.loaded->uses();
        one.thing->stop();
        same("uses given back", uses - one.loaded->uses(), 1);
        one.thing.reset();
        resources->give_back(one.loaded);
    }
    show_through(nullptr, kPassWorld);
    camera.reset();
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("models in the scene");
}
