// The light that the world begins with, on two of the player's models in the scene's world: made, switched on, found and told by the game's own code, nothing set by hand.
// Off, as the world begins, the renderer is told of no light. With MSR_PICTURES, a folder, the pictures of each are saved there, which asks the graphics card.
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/scene_layers.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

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

constexpr struct {
    const char *name, *pack, *file;
    float away;   // the camera, in radii
} kModels[] = {{"creature", "packs/maps/s020_area2/subareas/subarearp1.pkg", "actors/characters/arachnus/models/arachnus.bcmdl", 2.8f},
               {"shell", "packs/cutscenes/intrometroidlarvasurface.pkg", "actors/characters/metroid/models/metroid.bcmdl", 3.8f}};

void save(const std::vector<Told>& told, const std::string& to) {
    gfx::GraphicsCard::Failure failure;
    const auto card = gfx::GraphicsCard::open(&failure, true);
    CHECK(card);
    if (!card) return;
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
        for (size_t i = 0; i < renderer.left_out().size(); ++i)
            if (renderer.left_out()[i]) std::printf("left out for %s: %llu\n", gfx::message_key(gfx::Missing(i)), (unsigned long long)renderer.left_out()[i]);
    }
    gfx::Image out;
    CHECK(card->read(picture, &out));
    CHECK(out.upright().save_png(to));
}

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
    for (const auto& model : kModels) CHECK(files->manager->mount(StringId(model.pack)));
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
    Scene& scene = *drawing->m_scene;
    scene.m_passes[kPassWorld]->set_layer(new SceneLayer);
    auto camera = std::make_unique<CameraObject>();
    camera->m_object.m_view->make_matrices();
    show_through(camera.get(), kPassWorld);
    set_picture_color({1, 0, 0, 1});   // as the game's first fade in leaves it (0x001435D8)
    CHECK(scene.m_own_light && !scene.own_light_is_on());

    for (const auto& model : kModels) {
        auto* const loaded = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId(model.file), resource::Group::Graphics, resource::kPlain));
        CHECK(loaded && loaded->model());
        if (!loaded || !loaded->model()) return 1;
        auto thing = std::make_unique<ModelInPass>();
        uint32_t marks = kNoPass | 1;
        CHECK(put_in_pass(marks, *thing, kPassWorld));
        thing->show_file(loaded);
        thing->set_angles({0, 0.6f, 0});
        const Vector3 center = thing->m_item->m_bounds.m_center;
        const float far = model.away * thing->m_item->m_bounds.m_radius;
        camera->m_object.look_back({center.x, center.y, center.z + far}, far / 20, far * 4);
        camera->m_object.look_at(center);
        for (const bool on : {false, true}) {
            scene.set_own_light(on);
            CHECK(scene.own_light_is_on() == on);
            reset_drawing(*drawing->m_drawer);   // as the menus and the HUD leave it, which are drawn last in every frame of the game
            drawing->begin();
            drawing->prepare(1.0f / 30);
            keeper.told.clear();
            drawing->draw();
            CHECK(!keeper.told.empty());
            const auto lit = std::count_if(keeper.told.begin(), keeper.told.end(), [](const Told& one) {   // the first light is told without one too, black
                const gfx::Light& light = one.settings.lighting.lights[one.settings.lighting.order[0]];
                return one.settings.lighting.count == 1 && (light.place[0] != 0 || light.place[1] != 0 || light.place[2] != 0) && light.diffuse[0] + light.highlights[0][0] + light.highlights[1][0] != 0;
            });
            std::printf("%s, light %s: %zu draws, %td lit\n", model.name, on ? "on" : "off", keeper.told.size(), lit);
            CHECK(on ? lit > 0 : lit == 0);
            if (const char* const folder = std::getenv("MSR_PICTURES")) save(keeper.told, std::string(folder) + "/own_light_" + model.name + (on ? "_on.png" : "_off.png"));
        }
        take_from_pass(marks, *thing);
        thing->stop();
        thing.reset();
        resources->give_back(loaded);
    }
    show_through(nullptr, kPassWorld);
    camera.reset();
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("the world's own light");
}
