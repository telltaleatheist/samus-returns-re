// The game itself, without a window, in the first level, as a new game begins it. Samus loses her last energy to spikes, plays her end, the world stands still after half a second,
// and after four the pause menu asks whether to go on. The game waits until a made-up gamepad's A says so, and she stands at the beginning again, with what the new game gave her. Then the level's
// script makes a checkpoint further on, and she dies once more: she is back there with the energy, the items and what the blackboard had then, and what came after it is gone. That is a
// save station, where she stands up from its platform first. Both times she hears the stick again. The third time the answer is to leave: the menu asks once more, and the game goes back to the title.
// On the way of her first end: the picture gets darker, the camera goes in front of her, the level is hidden and she flashes, then the third player lies in her place in a fog that turns white,
// and it bursts from the third player in the color of the suit that the argument names (kDresses; none: the first).
// It prints what is so on the way. With MSR_PICTURES, a folder, pictures of that end are saved there, which asks the graphics card: dies_1 to dies_11 the level gets dark, dies_30 and dies_46 she
// flashes alone, dies_63 to dies_118 the third player and the fog, and dies_1000 the title after the third. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "title_as_first.h"
#include "game/camera/camera_component.h"
#include "game/camera/death_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/world_drawer.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/tunables/balance_file.h"
#include "game/world/blocks.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_music.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"
#include "platform/input/controls.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 1700, kThinks = 90, kTurns = 15;   // the last two: how long the first question waits for its answer, and she for her fall
int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

std::string actions_of(const CEntity& samus) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(samus); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

float far(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

const StringId kBall("ITEM_MORPH_BALL"), kLife("ITEM_CURRENT_LIFE"), kMark("ProbeWasHere");

void push_stick(CEntity& samus, float x) {
    for (const uint64_t key : {kInputStickX, kInputStickXFull}) dynamic_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener.take({key, InputEvent::kHeld, 0.0f, x});
}

void press(const char* control, bool down) {
    const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(each.name) == control; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), down);
}

const CIngameMenu* play_menu() { return static_cast<const CIngameMenu*>(static_cast<const IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }

// Of the menu's screen: how many widgets are seen, but for the cover of the upper screen.
int seen_of_menu(const CDisplayObject& widget) {
    if (!widget.m_own.m_enabled || !widget.m_own.m_visible || widget.m_name == StringId("TopScreenFade")) return 0;
    int seen = dynamic_cast<const CDisplayObjectContainer*>(&widget) == nullptr && widget.m_own.m_color.a != 0;
    if (const auto* const box = dynamic_cast<const CDisplayObjectContainer*>(&widget))
        for (const WidgetNode* n = box->m_children.m_first; n; n = n->m_next) seen += seen_of_menu(*n->m_widget);
    return seen;
}

// The suit in which she dies the first time, and what is to burst from the third player then, with the color of its third material.
struct Dress {
    const char *name, *item, *burst;
    float color[4];
    bool fusion = false;
};
constexpr Dress kDresses[] = {{"power", nullptr, "powerdeath", {0, 0, 0, 1}}, {"varia", "ITEM_VARIA_SUIT", "variadeath", {0, 0, 0, 1}}, {"gravity", "ITEM_GRAVITY_SUIT", "gravitydeath", {0, 0, 0, 1}},
                              {"fusion", nullptr, "fusiondeath", {0.1f, 0.1f, 0.1f, 1}, true}, {"fusion_varia", "ITEM_VARIA_SUIT", "fusiondeath", {0, 0.2f, 0, 1}, true},
                              {"fusion_gravity", "ITEM_GRAVITY_SUIT", "fusiondeath", {0.35f, 0, 0.22f, 1}, true}};
const Dress* dress = &kDresses[0];

const char* const pictures = std::getenv("MSR_PICTURES");

struct Told {
    std::optional<gfx::ScreenClear> clear;           // or a draw
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({{}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({what, {}, {}}); }
} keeper;

// The level, less the menus.
void save(uint32_t since) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/dies_" + std::to_string(since) + ".png")) check(false, "a picture is saved");
}

const ModelInPass& model_of(const CEntity& of) { return static_cast<const CModelUpdaterComponent*>(of.way(Way::kModelUpdater))->m_held->m_object; }

// What is seen of her end, by its parts.
struct Seen {
    int count = 0;                                   // steps of the part
    uint8_t part = 0;
    float darkest = 2, brightest = -1;
    bool darker = true, whiter = true;
    size_t most = 0;                                 // particles of the burst

    // The one that is to burst, and no other.
    void look_at_burst(const CEntity& third) {
        const auto* const effects = dynamic_cast<const CFXComponent*>(third.way(Way::kFX));
        for (const char* const name : {"powerdeath", "variadeath", "gravitydeath", "fusiondeath"}) {
            const auto at = std::ranges::find(effects->m_kept, StringId(name), &CFXComponent::Kept::m_name);
            const bool wanted = std::string(name) == dress->burst, there = at != effects->m_kept.end();
            check(there && (at->m_effect->m_object.m_on && !at->m_effect->m_object.m_left_out) == wanted, std::string(name) + (wanted ? " bursts from the third player" : " doesn't"));
            if (there && wanted) {
                const auto& its = at->m_effect->m_object.particles()->m_materials;
                check(its.size() > 2 && std::equal(dress->color, dress->color + 4, its[2].m_mix[0]), "in its color");
            }
        }
    }
    void count_particles(const CEntity& third) {
        size_t now = 0;
        if (HeldEffect* const its = dynamic_cast<CFXComponent*>(third.way(Way::kFX))->effect(StringId(dress->burst)))
            for (const ParticleSet& set : its->m_object.particles()->m_sets) now += set.m_alive;
        most = std::max(most, now);
    }

    void watch(uint32_t since, const CEntity& samus) {
        const uint8_t now = static_cast<const IngameMode*>(g_game->m_mode)->m_end;
        count = now == part ? count + 1 : 0, part = now;
        const CEntity& third = *game_entities().m_third_player.get();
        CCameraComponent& camera = *game_camera(game_entities());
        const WorldItemDrawer& world = *g_frame_drawing->m_scene->m_passes[kPassWorld]->m_kind->world_drawer();
        const float* const color = g_drawer->m_picture_colors[0];
        const Vector3 at = samus.place.place();
        const Vector3 angles = ObjectPlace(samus.place).angles();
        if (part == 1) {
            darker = darker && color[4] < darkest && color[1] == color[4] && color[2] == 0;
            darkest = color[4];
            if (count == 1) check(camera.first() && camera.first()->m_name == StringId("death") && camera.first()->m_wanted.direction.z == -1, "the camera is that of her end, and wants to look at her from the front");
            if (since % 5 == 1) save(since);
        } else if (part == 2) {
            uint32_t others = 0, all = 0;
            for (PassObject* const* each = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&all); others < all && (each[others]->m_left_out || each[others] == &model_of(samus) || each[others]->item()->m_kind == kCameraItem);) ++others;
            if (count == 0) {
                check(darker && color[4] == 0, "the picture got darker with every step, to black");
                check(all > 20 && others == all && !g_large_items->m_on && !model_of(samus).m_left_out, "the level is hidden, and she isn't");
                const Vector3& wanted = camera.first()->m_wanted.position;
                check(wanted.x == at.x && wanted.y == at.y && std::abs(wanted.z - at.z - 1665.8f) < 0.1f, "the camera wants to be straight in front of her");
            }
            if (count == 40) check(std::abs(angles.x) < 1e-3f && std::abs(angles.z) < 1e-3f, "she is upright");
            if (count % 16 == 15) save(since);
        } else if (part >= 3) {
            if (part == 3 && count == 0) {
                check(third.on && far(third.place.place(), at) == 0 && actions_of(third).find("death") != std::string::npos, "the third player lies in her place, and plays the same end");
                check(!model_of(samus).m_shown && model_of(third).m_shown && !model_of(third).m_left_out, "of the two only the third is seen");
                check(world.m_fog && world.m_fog_color[0] == 0 && color[4] == 1, "in black fog");
                look_at_burst(third);
            }
            count_particles(third);
            whiter = whiter && world.m_fog_color[0] >= brightest;
            brightest = world.m_fog_color[0];
            if (part == 4 && count == 0) check(whiter && brightest == 1, "which turned white");
            if ((part == 3 && count % 2 == 1) || (part >= 4 && count == 0) || (part == 5 && count % 20 == 19)) save(since);
        }
    }
    void after(const CEntity& samus) {
        std::printf("  at most %zu particles\n", most);
        check(most > 0, "particles flew");
        uint32_t left = 0, all = 0;
        for (PassObject* const* each = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&all); left < all && !each[left]->m_left_out;) ++left;
        check(left == all && g_large_items->m_on && model_of(samus).m_shown && !game_entities().m_third_player.get()->on, "the level and she are seen again, and the third player is off");
        check(game_camera(game_entities())->first()->m_name == StringId("METROID") && g_drawer->m_picture_colors[0][4] == 1, "the camera follows her again, and the picture is bright");
    }
} seen;

// One death and the way back from it.
struct Death {
    const char* name;
    uint32_t died = 0, asked = 0, back = 0, stood_up = 0, free = 0;
    Vector3 lies{0, 0, 0}, stands{0, 0, 0};
    bool moved_late = false;
    static const Death& watched();

    // True once she has shown that all is well again.
    bool watch(uint32_t frame, CEntity& samus, float wanted_life, bool has_ball, const char* wanted_start) {
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife));
        auto& moves = *dynamic_cast<CSamusMovement*>(samus.way(Way::kSamusMovement));
        const auto& items = *dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
        GameObject& game = *g_game;
        const std::string of = std::string(name) + ": ";
        const Vector3 at = samus.place.place();
        if (!died) {
            if (!hers.is_dead()) return false;
            died = frame;
            std::printf("%u: %s, she dies at %.1f %.1f, \"%s\"\n", frame, name, double(at.x), double(at.y), actions_of(samus).c_str());
            check((moves.m_wanted == MovesAs::kDead || moves.m_moves_as == MovesAs::kDead) && hers.m_cannot_be_hurt && hers.m_life == 0, of + "she has no energy, is to move as the dead do, and nothing hurts her");
            check(game.m_board.has_section(section_of_level()), of + "the blackboard has a section for the level");
        }
        const uint32_t since = frame - died;
        if (since == 1) check(moves.m_moves_as == MovesAs::kDead, of + "from her next step on she moves as the dead do");
        if (since == 2) std::printf("%u: \"%s\"\n", frame, actions_of(samus).c_str()), check(actions_of(samus).find(hers.m_death_action.c_str()) != std::string::npos && !hers.m_death_action.empty(), of + "she plays her end");
        if (!back && this == &watched()) seen.watch(since, samus);
        if (!back) {
            if (since == 20) lies = at;
            if (since > 20 && hers.is_dead() && far(at, lies) != 0) moved_late = true;
            const CIngameMenu& menu = *play_menu();
            if (!asked && menu.m_state == CIngameMenu::kAfterDeath && !menu.m_is_changing) {
                asked = frame;
                std::printf("%u: %u steps later the menu asks\n", frame, since);
                check(since >= 130 && since <= 160, of + "the question comes once the original's end is over");
                check(g_menus->m_focus.get() == &menu && menu.m_composition.get()->m_own.m_enabled && menu.m_middle.get()->m_own.m_color.a == 1, of + "it is seen, and has the buttons");
                check(seen_of_menu(*menu.m_composition.get()) > 10 && !menu.m_composition.get()->find(String("IngameMinimap"))->m_own.m_visible, of + "and no map that isn't there lies over it");
            }
            if (this == &watched() && asked) press("a", frame == asked + kThinks);
            else if (asked) press("a", frame == asked + 2);
            if (hers.is_dead()) {
                if (since > 400) check(false, of + "she comes back"), back = frame;
                return false;
            }
            back = frame;
            press("a", false);
            std::printf("%u: %u steps later she lives, at %.1f %.1f\n", frame, since, double(at.x), double(at.y));
            const uint32_t waited = asked + (this == &watched() ? kThinks : 2);
            check(asked && frame > waited && frame <= waited + 30, of + "she comes back as the answer says so, and not before");
            check(menu.m_next_state == CIngameMenu::kPlay && !static_cast<const IngameMode*>(game.m_mode)->m_end, of + "the question is gone, and her end is over");
            check(!moved_late, of + "from half a second on the world stood still");
        }
        // At a save station she comes back on its platform, and stands up from it first, as after a use of it.
        if (!free) {
            const bool stands_up = actions_of(samus).find("useplatform") != std::string::npos;
            const bool is_held = dynamic_cast<const CInputComponent*>(samus.way(Way::kInput))->is_input_ignored();
            if (stands_up) stood_up = frame;
            if ((stands_up || is_held) && frame - back < 200) return false;
            free = frame;
            std::printf("%u: she can move after %u steps\n", frame, frame - back);
            const bool at_station = std::string(wanted_start).starts_with("ST_SaveStation");
            check(!is_held && (at_station ? free - back > 20 && free - stood_up <= 2 : free == back), of + (at_station ? "the save station lets her go once she has stood up" : "nothing holds her"));
        }
        const uint32_t after = frame - free;
        if (after == 20) {
            const CEntity* const point = game_entities().m_scenario ? game_entities().m_scenario->find(StringId(wanted_start)) : nullptr;
            std::printf("%u: at %.1f %.1f, \"%s\", energy %.1f\n", frame, double(at.x), double(at.y), actions_of(samus).c_str(), double(hers.m_life));
            check(point && far(at, point->place.place()) < 60, of + "she is at the start point of the checkpoint, " + wanted_start);
            check(samus.group == game_entities().m_scenario && samus.on && game.m_mode->m_name == "INGAME", of + "in the level, and the game goes on");
            check(moves.m_moves_as == MovesAs::kUsual && !hers.m_cannot_be_hurt && (actions_of(samus).find("relax") != std::string::npos || actions_of(samus).find("waiting") != std::string::npos), of + "she stands and moves as usual, and can be hurt again");
            check(hers.m_life == wanted_life && items.amount(kLife) == wanted_life, of + "she has the energy that she had there");
            check(items.has(kBall) == has_ball, of + (has_ball ? "and the item that she had" : "and an item that she got later is gone"));
            const CIngameMenu& menu = *play_menu();
            const HudNumber& shown = menu.m_energy;
            check(menu.m_state == CIngameMenu::kPlay && !menu.m_is_changing && (shown.m_shown == wanted_life || (shown.m_phase == HudNumber::kComes && shown.m_wanted == wanted_life)), of + "the HUD is there, with her energy");
            const CDisplayObject* const aeion = menu.m_composition.get()->find(String("UpperComposition.StatusComposition.SpecialEnergyBarComponents"));
            const int of_aeion = aeion ? seen_of_menu(*aeion) : 0;
            // Her energy, the missiles and their icon, and the lower screen's three buttons for what she fires, with a picture in the first alone;
            // and below them the DNA and the Metroids, each a picture and a number.
            const bool counts = seen_of_menu(*menu.m_composition.get()) == 11 && menu.m_ammo[0].m_icon.get()->m_own.m_enabled && !menu.m_ammo[1].m_icon.get()->m_own.m_enabled;
            check(aeion && of_aeion == 0 && counts, of + "and of the menu nothing but her energy, the missiles and their icon, the buttons for what she fires, and the two counters is seen: no bar of Aeion, as she has no ability");
            const auto is_dark = [&menu](size_t i) {
                const BigMenuButton& its = menu.m_weapons[i];
                const game::Color &has = its.m_base->m_own.m_color, &dark = kSmallButtonColors[0];
                return !its.m_badge->m_own.m_enabled && has.r == dark.r && has.g == dark.g && has.b == dark.b;
            };
            check(menu.m_chosen == &menu.m_weapons[0] && menu.m_weapons[0].m_badge->m_own.m_enabled && is_dark(1) && is_dark(2), of + "of those buttons the main beam's is lit, and the two for what she hasn't are dark and empty");
            stands = at;
            seen.after(samus);
        }
        if (after > 25 && after < 60)
            push_stick(samus, 1);
        if (after == 60) check(at.x - stands.x > 100, of + "she runs as the stick says");
        if (after == 60) check(g_level_music.now && g_music->plays(StringId(g_level_music.now->m_music.c_str()), 1u << sound::kEnvironment), of + "the level's own music is back");
        return after >= 80;
    }
} first{"first death"}, second{"second death"};

std::string first_title;                             // before the game began

// The third: to the question whether to go on, no, and to the next, yes. Told by the menu's state, a button at a time.
struct Leaving {
    uint32_t died = 0, last = 0;
    int pressed = 0;

    void watch(uint32_t frame, const CEntity* samus) {
        const CIngameMenu* const menu = play_menu();
        if (!died) {
            if (samus && dynamic_cast<const CPlayerLifeComponent*>(samus->way(Way::kLife))->is_dead()) died = frame, std::printf("%u: third death, she dies\n", frame), g_game->m_volatile_board.set(kMark.hash(), StringId("LEFT"), true);
            return;
        }
        for (const char* const button : {"a", "up", "down"}) press(button, false);
        if (g_game->m_mode->m_name == "MAINMENU") {
            if (!left) {
                left = frame;
                std::printf("%u: back at the title\n", frame);
                check(pressed == 4, "third death: it takes both answers to leave");
                check(!menu && !g_tutorial_window, "third death: the level's menu is gone");
            }
            if (frame != left + 60) return;
            save(1000);
            const auto* const title = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->m_mode)->m_menu.get());
            check(title && title->m_came_from == CLowerScreenMenu::kFromAMode && title->m_own.m_enabled, "third death: the title's menu is there");
            check(title_now() == first_title, "third death: behind it is what was there at first, and no Samus: " + title_now() + "; at first " + first_title);
            bool left_there = false;
            check(!g_game->m_volatile_board.get(kMark.hash(), StringId("LEFT"), &left_there), "third death: what is kept of a fight until the level is left is forgotten");
            return;
        }
        if (!menu || menu->m_is_changing || frame < last + 10) return;
        const bool sure = menu->m_state == CIngameMenu::kSureToLeave;
        if (!sure && menu->m_state != CIngameMenu::kAfterDeath) return;
        static constexpr struct { bool sure; const char* button; int chosen; } kPresses[] = {{false, "down", 0}, {false, "a", 1}, {true, "up", 1}, {true, "a", 0}};
        if (pressed == 4 || kPresses[pressed].sure != sure) return;
        if (menu->m_chosen != &menu->m_big_buttons[size_t(kPresses[pressed].chosen)]) return check(false, "third death: the button that was to be chosen is"), void(pressed = 4);
        press(kPresses[pressed++].button, true);
        last = frame;
    }
    uint32_t left = 0;
} third;
const Death& Death::watched() { return first; }

// Between two walls with spikes of the first level, with so little energy that they end her. She steers to those of one side as she falls.
void fall_into_spikes(CEntity& samus, uint32_t step, float side = -1) {
    push_stick(samus, side);
    if (step) return;
    struct Open : CTriggerComponent {
        using CTriggerComponent::middle;
    };
    CEntity* const spikes = game_entities().m_scenario->find(StringId("TG_SP_Spikes_003"));
    auto* const trigger = spikes ? dynamic_cast<CTriggerComponent*>(spikes->way(Way::kTrigger)) : nullptr;
    if (!trigger) return check(false, "the spikes are there");
    dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife))->set_life(5, true);
    const Vector2 middle = (trigger->*(&Open::middle))();
    samus.put_at({middle.x, middle.y, samus.place.place().z});
}

// The start point that is the nearest to her but the first one.
std::string nearest_start(const CEntity& samus) {
    std::string name;
    float least = 1e30f;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (const CEntity* const one = each.get(); one && one->part(StringId("STARTPOINT")))
            if (const float away = far(one->place.place(), samus.place.place()); away < least) least = away, name = one->name.c_str();
    return name;
}

// A super missile's or power bomb's block of the level, which stays broken.
Block* block_for_good() {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& block : group->m_blocks)
            if (block.m_kind == BlockKind::kSuperMissile || block.m_kind == BlockKind::kPowerBomb) return &block;
    return nullptr;
}
void break_block() {
    if (Block* const block = block_for_good()) g_level_blocks->set_state(*block, BlockState::kBroken, false);
}
bool is_broken() { return block_for_good() && block_for_good()->m_state == BlockState::kBroken; }

// One made to come back: how long until then goes down as she lives, and stands still once she is dead. The blocks are read anew for her next life.
class Countdown {
 public:
    void begin() {
        for (const auto& group : g_level_blocks->m_groups)
            for (Block& block : group->m_blocks)
                if (group->m_on && &block != block_for_good() && block.m_state != BlockState::kBroken && !its()) {
                    block.m_back_after = kAfter;
                    g_level_blocks->set_state(block, BlockState::kBroken, true);
                }
        check(its(), "a group of blocks is on");
    }
    void watch(const CEntity& samus) {
        const bool dead = life_of(samus)->is_dead();
        const Block* const block = its();
        const float left = block ? block->m_back_in : 0;
        if (dead == was_dead_ && left > 0 && left <= left_) ++(left < left_ ? went_ : stood_)[dead];
        was_dead_ = dead, left_ = left;
    }
    void end() const {
        std::printf("a broken block's time went on in %u steps of her life and %u of her death, and stood still in %u and %u\n", went_[0], went_[1], stood_[0], stood_[1]);
        check(went_[0] > 10 && !went_[1] && stood_[1] > 30, "a broken block waits with coming back while she is dead");
    }

 private:
    static constexpr float kAfter = 101.5f;          // as no block of the level has it
    static const Block* its() {
        for (const auto& group : g_level_blocks->m_groups)
            for (const Block& block : group->m_blocks)
                if (block.m_back_after == kAfter) return &block;
        return nullptr;
    }
    float left_ = 0;
    bool was_dead_ = false;
    uint32_t went_[2]{}, stood_[2]{};
} countdown;

bool done = false;                                   // the first two deaths

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    // As Init.CreateNewGameData does, less the profile. That the level is asked for here, and not by the title's menu, is this test's own way.
    if (frame == kAsk) {
        first_title = title_now();
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.m_fusion_is_forced = dress->fusion;
        String start("");
        check(game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start) && start == "StartPoint0" && game.m_saved_board.has_section(StringId("PLAYER").hash()),
              "it is the first checkpoint, and the first save");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (done) third.watch(frame, samus);
    SDL_UpdateJoysticks();
    if (third.died || !samus || !samus->way(Way::kSamusMovement)) return;
    static uint32_t next = 0;                        // the frame of the second part
    static std::string start;
    if (frame == kPut) {
        script::call("Game.SetItemAmount", {"Samus", kBall.c_str(), 1.0f});
        if (dress->item) script::call("Game.SetItemAmount", {"Samus", dress->item, 1.0f});
        game.m_board.set(section_of_level(), kMark, true);
        break_block();
        check(is_broken(), "a block is broken for good");
        countdown.begin();
        start_action(*samus, "relax", kOnlyAfter);     // at this start the level's script has her wait as one who uses the ship, turned to the camera
    }
    if (!next && !first.died) frame < kPut + kTurns ? push_stick(*samus, -1) : fall_into_spikes(*samus, frame - kPut - kTurns);   // she falls to the side only as she looks there
    if (!next) countdown.watch(*samus);
    if (!next && first.watch(frame, *samus, 99, false, "StartPoint0")) {
        next = frame;
        countdown.end();
        bool mark = false;
        check(!game.m_board.get(section_of_level(), kMark, &mark), "what the level's section got after the checkpoint is gone");
        check(!is_broken(), "the block that she broke after the checkpoint is whole");
        break_block();
        script::call("Game.SetItemAmount", {"Samus", kBall.c_str(), 1.0f});
        game.m_board.set(section_of_level(), kMark, true);
        dynamic_cast<CPlayerLifeComponent*>(samus->way(Way::kLife))->set_life(40, true);
        const CEntity* const there = game_entities().m_scenario->find(StringId("ST_SaveStation_004"));
        if (!there) return check(false, "a save station of the level is there");
        samus->put_at(there->place.place());
        start = nearest_start(*samus);
        script::call("Game.SaveGame", {"checkpoint", "AProbe", "", true});
        String kept("");
        game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &kept);
        std::printf("%u: a checkpoint at %s\n", frame, kept.c_str());
        check(start == kept.c_str() && start != "StartPoint0", "a checkpoint without a start point takes the nearest one");
        script::call("Game.SaveGame", {"checkpoint", "AProbe", "StartPoint0", false});
        game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &kept);
        check(start == kept.c_str(), "one more of the same name changes nothing");
    }
    if (next && !second.died && frame >= next + 5) fall_into_spikes(*samus, frame - next - 5);
    if (next && !done && second.watch(frame, *samus, 40, true, start.c_str())) {
        bool mark = false;
        check(game.m_board.get(section_of_level(), kMark, &mark) && mark, "what the level's section had at the checkpoint is there");
        check(is_broken(), "so is the block that was broken then");
        done = true, next = frame;
    }
    if (done && !third.died && frame >= next + 5) fall_into_spikes(*samus, frame - next - 5, 1);   // to the left she would hang from an edge
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int count, char** given) {
    if (count > 1) dress = std::ranges::find(kDresses, std::string(given[1]), &Dress::name);
    if (dress == std::end(kDresses)) return 1;
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-samus-dies-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !input.start()) return std::fprintf(stderr, "SDL has no gamepads: %s\n", SDL_GetError()), 1;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        pad = id ? SDL_OpenJoystick(id) : nullptr;
        if (!pad) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(pad, trigger, SDL_JOYSTICK_AXIS_MIN);
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 78;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
