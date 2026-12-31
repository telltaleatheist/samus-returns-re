// The actors of the player's first level, made from its own list and files (src/game/world/scenario.h), show their models by the model part
// (src/game/world/model_component.h): each whose file names a model has it in the world's pass, where it stands, and those that a camera sees are drawn;
// a group that is turned off takes its own out again, and nothing is left at the end. Then the level's scenery with them (src/game/world/scenery.h): all its
// groups on, and off again. The camera is the game's own (src/game/camera/camera_component.h), but the
// test says where it goes: nothing follows Samus yet. With MSR_PICTURES, a folder, the pictures are saved there, which asks the graphics card.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_object.h"
#include "game/graphics/surroundings.h"
#include "game/graphics/surroundings_file.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/script/script_host.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/pickable_component.h"
#include "game/world/scenario.h"
#include "game/world/scenery.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"


extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kPacks[] = {"packs/maps/s000_surface/s000_surface.pkg", "packs/maps/s000_surface/s000_surface_discardables.pkg",
                                  "packs/maps/s000_surface/subareas/subarearp0.pkg", "packs/maps/s000_surface/subareas/subarearp0_discardables.pkg",
                                  "packs/maps/s000_surface/subareas/subarearp1.pkg", "packs/maps/s000_surface/subareas/subarearp1_discardables.pkg"};
constexpr const char* kList = "maps/levels/c10_samus/s000_surface/s000_surface.bmsld";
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

bool names_a_model(const CEntity& entity) {
    for (const auto& part : entity.actor_class->parts)
        if (part->component == StringId("CModelUpdaterComponent"))
            for (const PartCall& call : part->calls)
                if (call.name == StringId("LoadModel")) return true;
    return false;
}

struct View {
    const char* name;
    const char* actor;   // of which one is in it
    Vector3 from, to;
    float field;
};
constexpr View kViews[] = {{"statue", "spenergybestowalstatue", {500, -4600, 2300}, {50, -4850, 0}, 30},
                           {"ship", "samusship", {-8300, 2700, 3300}, {-9350, 2050, 0}, 30},
                           {"ship_from_the_front", "samusship", {-9350, 2050, 2000}, {-9350, 2050, 0}, 45}};   // as the game looks at a level
constexpr View kSurface = {"scenery", "", {-9000, 2600, 4200}, {-9000, 2300, 0}, 45};
constexpr View kByItsLight = {"scenery_by_its_light", "", {-7300, 2600, 3000}, {-7300, 2300, 0}, 45};
constexpr const char* kShipsLights = "lg_collision_camera_000";   // a level has the lights of one sub-area on at a time
constexpr const char* kShip = "actors/props/samusship/models/samusship.bcmdl";

void save(const View& view, const std::vector<Told>& told) {
    const char* const folder = std::getenv("MSR_PICTURES");
    if (!folder) return;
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
    }
    gfx::Image out;
    CHECK(card->read(picture, &out));
    CHECK(out.upright().save_png(std::string(folder) + "/actors_" + view.name + ".png"));
}

CModelUpdaterComponent* model_of(const CEntity& entity) { return dynamic_cast<CModelUpdaterComponent*>(entity.way(Way::kModelUpdater)); }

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
    build_classes();
    lua::g_state = luaL_newstate();   // which a new actor clears a little of
    script::ScriptHost no_scripts([](const std::string&, std::string*) { return false; });   // the actors' own aren't read
    script::g_script_host = &no_scripts;
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its lists and its blackboard, which doors ask
    new (&g_game->m_board) Blackboard;
    const auto resources = resource::start_resources(&files->devices);
    Keeper keeper;
    g_renderer = &keeper;
    auto drawing = std::make_unique<FrameDrawing>();
    g_frame_drawing = drawing.get();
    drawing->start(files->devices, *resources);
    drawing->m_on = true;
    const float game_time = 0;
    {
        ScenePass& world = *drawing->m_scene->m_passes[kPassWorld];
        world.new_layer();
        LevelShapes shapes;
        g_level_shapes = &shapes;
        ActorClasses classes(files->devices);
        EntityLists lists(game_time);
        g_game->m_entities = &lists;
        Scenario level(lists, StringId("c10_samus"), StringId("s000_surface"));
        file::FilePtr list;
        CHECK(files->devices.open_file(kList, &list));
        if (!list) return 1;
        CHECK(level.read_list(list->bytes(), classes));
        set_picture_color({1, 0, 0, 1});               // as the game's first fade in leaves it (0x001435D8)
        const auto turn_all = [&](bool on) {
            for (const auto& group : level.m_groups)
                while (!level.turn_group(group.first, on)) level.settle();
        };
        const auto step = [&] {
            ++g_step_count;
            lists.settle();
            level.settle();
            lists.step(1.0f / 30, true, true, [] { return false; }, [] {}, [](const CEntity&, const CEntity&) {});
            reset_drawing(*drawing->m_drawer);         // as the menus and the HUD leave it, which are drawn last in every frame of the game
            drawing->begin();
            drawing->prepare(1.0f / 30);
            keeper.told.clear();
            drawing->draw();
        };
        turn_all(true);
        drawing->m_scene->set_own_light(true);          // the level's own come with its scenery

        make_camera_entity(lists, "MainCamera");
        lists.settle();
        CCameraComponent* const camera = game_camera(lists);
        CHECK(camera && sees_through(camera->m_camera, kPassWorld));
        if (failures) return finish("actors in the scene");
        lists.m_scenario = &level;
        for (const CLogicCamera& one : level.m_cameras) CHECK(find_level_camera(lists, one.name) == &one && camera->controller(one.controller));

        const auto look_through = [&](const View& view) {
            CLogicCamera wanted;
            wanted.controller = StringId("FREECAMERA");   // whose own ways are not ported: it stays where it is put
            wanted.is_static = true;
            wanted.position = view.from;
            const float x = view.to.x - view.from.x, y = view.to.y - view.from.y, z = view.to.z - view.from.z, away = std::sqrt(x * x + y * y + z * z);
            wanted.direction = {x / away, y / away, z / away};
            wanted.fov_x = view.field;
            wanted.default_interpolation = 10;
            camera->show(wanted, true, true, true);
            camera->play(wanted.controller, true);     // it is there at once also when it was at play already
        };
        for (const View& view : kViews) {
            look_through(view);
            step();
            step();                                    // the part asks what the step before saw
            int shown = 0, in_view = 0, behind_blocks = 0;
            for (const EntityHandle& actor : level.m_actors) {
                const CEntity& one = *actor.get();
                CModelUpdaterComponent* const part = model_of(one);
                if (!names_a_model(one)) {
                    CHECK(!part || !part->m_held);
                    continue;
                }
                CHECK(part && part->m_held && part->drawn_model()->model());
                if (failures) return finish("actors in the scene");
                ++shown;
                in_view += !part->is_out_of_view();
                const auto& entity = one.place.m_matrix.rows;
                const auto& model = part->drawn_model()->m_place.m_matrix.rows;
                const Vector3& more = part->m_place_offset;
                if (std::ranges::any_of(level.m_hidden_items, [&](const CPickableItemComponent* item) { return item->entity == &one; })) {
                    CHECK(pass_of(part->m_held->m_marks) == pass_of(kNoPass));
                    ++behind_blocks;
                    continue;
                }
                CHECK(pass_of(part->m_held->m_marks) == kPassWorld);
                CHECK(entity[0][3] + more.x == model[0][3] && entity[1][3] + more.y == model[1][3] && entity[2][3] + more.z == model[2][3]);
                if (one.actor_class->name == StringId(view.actor)) CHECK(part->m_in_view);
            }
            CHECK(shown > 40 && in_view > 0 && in_view < shown / 4);
            CHECK(behind_blocks > 0 && behind_blocks == int(level.m_hidden_items.size()));   // seen once their block breaks
            CHECK(keeper.told.size() > size_t(in_view));
            save(view, keeper.told);
        }

        turn_all(false);
        step();
        step();
        for (const EntityHandle& actor : level.m_actors)
            if (names_a_model(*actor.get())) CHECK(pass_of(model_of(*actor.get())->m_held->m_marks) == pass_of(kNoPass));
        same("drawn with everything off", (long long)keeper.told.size(), 0);

        SceneryFile file;
        file::FilePtr its;
        CHECK(files->devices.open_file("maps/levels/c10_samus/s000_surface/s000_surface.bmssd", &its));
        if (!its) return 1;
        data::FileReader reader(its->bytes());
        CHECK(read_scenery_file(reader, file) && reader.left() == 0);
        auto* const scenery = new Scenery(*world.m_layer, file, "", "c10_samus", "s000_surface");
        world.m_layer->m_groups = scenery;
        size_t places = 0;
        for (const auto& one : file.repeated) places += one.places.size();
        same("places taken", g_large_items->m_taken, (long long)places);
        step();
        same("drawn with the scenery off", (long long)keeper.told.size(), 0);
        const auto turn_scenery = [&](bool on) {
            for (const auto& group : file.groups)
                if (!on || std::strncmp(group.name.c_str(), "lg_", 3) != 0 || group.name == StringId(kShipsLights))
                while (scenery->turn(group.name, on) == Scenery::Turned::kNotYet) {}
        };
        turn_scenery(true);
        turn_all(true);
        same("places on", g_large_items->m_used_count, (long long)places);
        uint32_t shown = 0;
        world.m_layer->m_objects->all(&shown);
        CHECK(shown > file.models.size());                                   // the actors too
        drawing->m_scene->set_own_light(false);
        file::FilePtr look;
        List<SurroundingsPreset> looks;
        CHECK(files->devices.open_file("maps/levels/c10_samus/s000_surface/s000_surface.bmsev", &look));
        if (!look) return 1;
        read_surroundings(look->bytes().data(), look->bytes().size(), &looks);
        Surroundings surroundings;                      // with the light of the sky and the ground
        g_surroundings = &surroundings;
        surroundings.start();
        for (const SurroundingsPreset& one : looks)
            if (one.m_name == StringId("exterior")) surroundings.apply(&one, true);
        surroundings.step(1.0f / 30, nullptr, 0.0f);
        look_through(kSurface);
        step();
        step();
        const size_t all_draws = keeper.told.size();
        save(kSurface, keeper.told);
        look_through(kByItsLight);
        step();
        step();
        CHECK(drawing->m_drawer->m_corner_lights > 0);                      // all the lights of the player's files fall on corners
        save(kByItsLight, keeper.told);
        while (scenery->turn(StringId(kShipsLights), false) == Scenery::Turned::kNotYet) {}
        step();
        same("lights with their group off", drawing->m_drawer->m_corner_lights, 0);
        look_through(kSurface);
        step();
        step();
        g_large_items->m_on = false;
        step();
        CHECK(keeper.told.size() > 0 && all_draws > keeper.told.size() + 100);   // what stands in many places, each drawn twice
        g_large_items->m_on = true;
        turn_scenery(false);
        turn_all(false);
        step();
        step();
        same("drawn with everything off again", (long long)keeper.told.size(), 0);
        g_surroundings = nullptr;
        world.delete_layer();
        same("places kept", g_large_items->m_taken, 0);
        g_level_shapes = nullptr;
        g_game->m_entities = nullptr;
    }
    CHECK(!resources->find(StringId(kShip).hash()));   // nobody has it any longer
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("actors in the scene");
}
