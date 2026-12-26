// The game itself, without a window, in the first level with the player, and an effect of the level's own files, which nothing of the game starts yet: this places it. It is looked at in what the
// renderer is told: that it comes after all that is solid, among see-through things and a shot's pictures by the numbers in its file, and only then by how far away it is, that it is drawn too where rock hides it, and isn't where the
// camera doesn't look. With MSR_PICTURES, a folder, pictures are saved there, and compared where rock hides it, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder
// made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/combat/shots.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene_steps.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/world_entries.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/input_component.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kStarts = kPut + 60, kLooks = kStarts + 20, kFires = kLooks + 21, kHidden = kFires + 40, kBack = kHidden + 60, kEnds = kBack + 40;
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

// The level alone. Then g_world_entries has its see-through things in the order in which they were drawn.
void draw_level() {
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
}

// What `keeper` was told.
gfx::Image save_told(const std::string& name) {
    gfx::Image out;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens"), out;
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) {
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    if (!card->read(picture, &out) || !(out = out.upright()).save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
    return out;
}

HeldEffect *held = nullptr, *other = nullptr;

bool is_of(const HeldEffect* its, const ObjectNode* node) {
    return its && std::ranges::any_of(its->m_object.m_item->effect()->m_nodes, [node](const ObjectNode& each) { return &each == node; });
}

void save(const std::string& name) {
    if (pictures) draw_level(), save_told(name);
}

// What was drawn: m a model's, e the effect's, o the other's, p small pictures.
std::string order() {
    std::string all;
    for (uint32_t i = 0; i < g_world_entries.m_order_count; ++i) {
        const WorldEntry& one = *g_world_entries.m_order[i];
        all += one.m_kind == 8 ? 'p' : is_of(held, one.m_node) ? 'e' : is_of(other, one.m_node) ? 'o' : 'm';
    }
    return all;
}

// Who makes an effect in the original names these folders first, for its textures (0x0017C6B0).
HeldEffect* hold(const std::string& folder, const char* name) {
    auto& resources = g_shader_list->resources();
    for (const std::string& each : {std::string("system/fx/textures/"), std::string("system/fx/textures/additional/"), folder + "textures/"}) resources.push_folder(StringId(each.c_str()));
    HeldEffect* const made = hold_effect(StringId((folder + name).c_str()), kPassWorld);
    for (int i = 0; i < 3; ++i) resources.pop_folder();
    return made;
}

// Where the effect is in what the renderer is told, by telling it once without.
struct Place {
    size_t before = 0, its = 0;                // draws before it, and its own
    std::vector<gfx::DrawSettings> settings;
};
Place place_of(HeldEffect& held) {
    const auto same = [](const Told& a, const Told& b) { return a.draw.indices == b.draw.indices && a.draw.count == b.draw.count && a.settings.program == b.settings.program; };
    uint16_t& part = held.m_object.item()->m_part;
    const uint16_t had = std::exchange(part, uint16_t(0));
    draw_level();
    const std::vector<Told> without = keeper.told;
    part = had;
    draw_level();
    Place its;
    its.its = keeper.told.size() - without.size();
    while (its.before < without.size() && same(without[its.before], keeper.told[its.before])) ++its.before;
    for (size_t i = its.before; i < its.before + its.its; ++i) its.settings.push_back(keeper.told[i].settings);
    return its;
}

size_t different_points(const gfx::Image& a, const gfx::Image& b) {
    size_t all = 0;
    for (size_t i = 0; i + 4 <= std::min(a.rgba.size(), b.rgba.size()); i += 4) all += !std::equal(&a.rgba[i], &a.rgba[i] + 3, &b.rgba[i]);
    return all;
}

size_t alive(const ParticleSystem& effect) {
    size_t all = 0;
    for (const ParticleSet& set : effect.m_sets) all += set.m_alive;
    return all;
}

// How many points of the picture are the effect's; and how many would be if nothing hid it.
std::pair<size_t, size_t> points_of(HeldEffect& held, const std::string& name) {
    const Place its = place_of(held);
    const std::vector<Told> all = keeper.told;
    const auto from = all.begin() + ptrdiff_t(its.before), to = from + ptrdiff_t(its.its);
    const gfx::Image with = save_told(name);
    for (size_t i = its.before; i < its.before + its.its; ++i) keeper.told[i].settings.depth.test = false;
    const gfx::Image over_all = save_told(name + "_over_all");
    keeper.told.assign(all.begin(), from), keeper.told.insert(keeper.told.end(), to, all.end());
    const gfx::Image without = save_told(name + "_without");
    return {different_points(with, without), different_points(over_all, without)};
}

void at_step(uint32_t frame) {
    static Vector3 at;
    static uint32_t flies = 0;
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper;
    if (frame == kStarts) {
        at = samus->place.place();
        held = hold("actors/props/door/fx/", "doorchargecharge_heatopenfx.bcptl");
        check(held, "the level's files have the effect");
        if (held) held->m_object.set_place({at.x + 250, at.y + 150, at.z});
    }
    if (!held) return;
    ParticleSystem& effect = *held->m_object.m_item->effect();
    if (frame == kLooks) {
        const Place its = place_of(*held);
        std::printf("%zu draws, the effect's %zu after %zu; see-through: %s\n", keeper.told.size(), its.its, its.before, order().c_str());
        check(held->m_object.m_seen && effect.m_seen && alive(effect) > 0, "the camera sees it, and its particles are there");
        check(its.its > 1 && its.before > 0 && its.before + its.its < keeper.told.size() && its.before >= g_world_entries.m_solid_count, "it is drawn after all that is solid, and among what is see-through");
        check(order().find("me") != std::string::npos && order().find("em") != std::string::npos, "between models of the level that are farther away and nearer");
        if (pictures) {
            const auto [points, all] = points_of(*held, "seen");
            std::printf("%zu points of the picture are its, of %zu\n", points, all);
            check(points > 5000 && points * 10 > all * 9, "the picture has it");
        }
        other = hold("actors/props/door/fx/", "doorchargecharge_heatopenfx.bcptl");
        if (other) other->m_object.set_place({at.x + 250, at.y + 150, at.z - 2500});
    }
    if (frame == kLooks + 10 || frame == kLooks + 20) {
        const bool farther = frame == kLooks + 10;
        draw_level();
        const std::string all = order();
        std::printf("with another, %s: %s\n", farther ? "farther away" : "nearer", all.c_str());
        check(all.find('o') != std::string::npos && (farther ? all.rfind('o') < all.find('e') : all.find('o') > all.rfind('e')), farther ? "another farther away is drawn before it" : "and nearer, after it");
        save(farther ? "other_behind" : "other_before");
        if (farther) other->m_object.set_place({at.x + 100, at.y + 50, at.z + 900});
        else delete other, other = hold("system/fx/hits/", "lightningarmorhit.bcptl"), other ? other->m_object.set_place({at.x - 150, at.y + 100, at.z}) : void();
    }
    auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
    if (input && frame >= kFires && frame < kFires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(frame - kFires + 1), 0.0f, 1.0f});
    if (!flies && frame > kFires && g_shots.m_shots[0].m_flies) flies = frame, held->m_object.set_place({at.x, at.y + 50, at.z + 900});
    if (flies && frame == flies + 3) {
        draw_level();
        const std::string all = order();
        std::printf("with a shot, and another effect: %s\n", all.c_str());
        const size_t shot = all.find('p');
        check(g_shots.m_shots[0].m_flies && shot != std::string::npos && all.rfind('e') < shot, "though nearer than a shot it is drawn before the shot's pictures, as its file says 0, and they have 1");
        check(all.find('o') < all.find('e') && all.rfind('o') > all.rfind('e') && all.rfind('o') < shot, "another effect is farther away: what its materials' groups put last is drawn after the first effect all the same, the rest before it");
        save("shot");
        delete other, other = nullptr;
        held->m_object.set_place({at.x + 60, at.y - 520, at.z - 100});
    }
    if (frame == kHidden) {
        const Place its = place_of(*held);
        check(flies && held->m_object.m_seen && effect.m_seen && alive(effect) > 0 && its.its > 1, "behind her ship's hull it is seen as before, and drawn: only the camera's view counts");
        check(!its.settings.empty() && std::ranges::all_of(its.settings, [](const gfx::DrawSettings& each) { return each.depth.test && !each.depth.write; }), "and each draw is hidden by what is nearer, and hides nothing");
        if (pictures) {
            const auto [points, all] = points_of(*held, "hidden");
            std::printf("%zu points of the picture are its, of %zu\n", points, all);
            check(all > 5000 && points * 4 < all, "the picture has only what rises above the hull");
        }
        samus->put_at({-750, 2100, at.z});
    }
    if (frame == kBack - 1) {
        const Place its = place_of(*held);
        check(!held->m_object.m_seen && !effect.m_seen && its.its == 0 && order().find('e') == std::string::npos, "when the camera looks away it isn't seen, and not drawn");
        check(effect.m_alive && alive(effect) == 0, "nothing of it is born then, but it goes on");
        samus->put_at(at);
        held->m_object.set_place({at.x + 250, at.y + 150, at.z});
    }
    if (frame == kEnds) {
        check(held->m_object.m_seen && effect.m_seen && alive(effect) > 0 && place_of(*held).its > 1, "when it looks there again the effect is back");
        save("back_again");
        const PassObject* const object = &held->m_object;
        delete std::exchange(held, nullptr);
        draw_level();
        uint32_t count = 0;
        PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
        check(order().find('e') == std::string::npos && std::find(all, all + count, object) == all + count, "taken away it is out of the level's pass");
    }
    keeper.told.clear();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-effect-in-level-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kEnds + 1, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    const int wanted = pictures ? 17 : 15;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != wanted || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == wanted && !wrong ? 0 : 1;
}
