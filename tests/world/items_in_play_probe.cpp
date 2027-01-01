// The game itself, without a window, in the first level: what Samus finds on her way there. A shot breaks the sphere with the Morph Ball, she walks into the item and has it, the game keeps a checkpoint,
// and she rolls through the passage below. Missile and energy tanks give her more, which the HUD shows; one lies behind a block until a shot breaks that. With the Charge Beam from its sphere a held
// shot opens the door that a plain one doesn't. What was taken is gone as the level is entered again, after a checkpoint and in a save; what was taken after a checkpoint is there again.
// Each new thing is told in a window, which A closes, and an ability then has its page in the pause menu, which goes with B once it is read: play and its time stand still until then. So does the row of three for the Scan Pulse, which its item's script would ask for.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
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
#include "upgrades/gift_bags.h"
#include "check.h"
#include "new_item_page.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/engine/fades.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/widget_event.h"
#include "game/minimap/minimap.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/door_life.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_music.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/special_energy_component.h"
#include "game/world/start_point.h"
#include "game/world/sub_areas.h"
#include "game/world/scenario.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 5700;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

std::string actions_of(const CEntity& one) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(one); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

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

// The level, and the menus if they are asked for.
void save(const std::string& name, bool with_menus = false) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    if (with_menus) g_frame_drawing->m_scene->m_passes[kPassTop]->draw();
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
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/items_" + name + ".png")) check(false, "a picture is saved");
}

CEntity& who() { return *game_entities().m_player.get(); }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
Vector3 at() { return who().place.place(); }

// What a player does with the stick and the jump button. As the console's input tells it: pressed, held, and released once it is let go.
Vector2 stick{0, 0};
void push(float x, float y) { stick = {x, y}; }
void send_stick() {
    static Vector2 before{0, 0};
    auto& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    const auto send = [&to](std::initializer_list<uint64_t> keys, float now, float was) {
        for (const uint64_t key : keys) {
            if (now != 0 && was == 0) to.take({key, InputEvent::kPressed, 0.0f, now});
            if (now != 0) to.take({key, InputEvent::kHeld, 0.0f, now});
            if (now == 0 && was != 0) to.take({key, InputEvent::kReleased, 0.0f, 0.0f});
        }
    };
    send({kInputStickX, kInputStickXFull}, stick.x, before.x);
    send({kInputStickY, kInputStickYFull}, stick.y, before.y);
    before = std::exchange(stick, {0, 0});
}
// Pressed, held, and let go. After that nothing.
void fire(uint32_t since) {
    if (since < 3) dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputY, static_cast<InputEvent>(since + 1), 0.0f, 1.0f});
}
bool model_is_seen(const CEntity* of) { return of && static_cast<const CModelUpdaterComponent*>(of->way(Way::kModelUpdater))->m_held->m_object.m_on && static_cast<const CModelUpdaterComponent*>(of->way(Way::kModelUpdater))->m_held->m_object.m_shown; }

void hold_fire(uint32_t since, uint32_t last) {
    if (since <= last) dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputY, since == 0 ? InputEvent::kPressed : since == last ? InputEvent::kReleased : InputEvent::kHeld, 0.0f, 1.0f});
}

CEntity* one_called(const char* name) {
    CEntity* const its = game_entities().find(StringId(name), 0xFF);
    return its && !its->is_going ? its : nullptr;
}
bool is_on(const char* name) {
    const CEntity* const its = one_called(name);
    return its && its->on;
}
bool is_open(const char* door) {
    CEntity* const its = one_called(door);
    return its && static_cast<const CDoorLifeComponent*>(its->way(Way::kLife))->state() == CDoorLifeComponent::State::kOpen;
}
float has(const char* item) { return static_cast<const CInventoryComponent*>(who().way(Way::kInventory))->amount(StringId(item)); }
CLifeComponent& life() { return *dynamic_cast<CLifeComponent*>(who().way(Way::kLife)); }
void put(Vector3 to, float facing = 1) { who().put_at(ground_under(who(), to)), who().place.take_angles({0, facing * 1.5707964f, 0}); }

const char* const kSphere = "LE_PowerUP_Morphball";
const char* const kBall = "powerup_morphball";
const char* const kMissilesMost = "ITEM_WEAPON_MISSILE_MAX";
const char* const kMissilesNow = "ITEM_WEAPON_MISSILE_CURRENT";
const char* const kTank = "LE_Item_011";
const char* const kLater = "LE_Item_005";
const char* const kEnergyTank = "LE_Item_010";
const char* const kHidden = "HiddenPowerup001";
const char* const kChargeSphere = "LE_PowerUP_ChargeBeam";
const char* const kChargeItem = "powerup_chargebeam";
const char* const kCharge = "ITEM_WEAPON_CHARGE_BEAM";
const char* const kDoor = "Door004";

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
std::string kept_start() {
    String start("");
    g_game->m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
    return start.c_str();
}
void enter(const char* start) { g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String(start), StringId("samus"), 0, String(""), String("")); }

// The windows with messages. A is pressed over and over from the start, but has nothing to press until its button comes. Whether one is there now.
SDL_Joystick* pad = nullptr;
struct Told_of {
    MessageWindow::Kind kind = MessageWindow::Kind::kAsks;
    std::vector<std::u16string> texts;
    std::vector<float> waits;                        // for each text's button
};
std::vector<Told_of> windows;
std::vector<std::u16string> pages;                   // each page's text for what is new, by its key

int heard = 0;                                       // how often an item's sound began by the menu
void hear(uint32_t, const std::string& with) { heard += with == "generic/obtencion.wav"; }

// The page that an ability's window leads to: A turns its text, and B leads back to the game.
bool reads_page() {
    static bool was_there = false;
    static float played = 0;
    static int had_heard = 0;
    on_menu_call = hear;
    const bool is_there = is_on_new_page(menu()) || (was_there && (menu().m_is_changing || g_game->is_paused()));
    if (is_there && !was_there) pages.emplace_back(), played = g_game->m_time_played, had_heard = heard;
    if (is_on_new_page(menu()) && !menu().m_is_changing) pages.back() = menu().m_long_text.get()->m_given;
    if (!is_there && was_there) check(g_game->m_time_played - played < 0.1f && !g_game->m_menu_fades_sound, "then the page for what is new, which goes with B once it is read");
    if (!is_there && was_there) check(heard - had_heard == (windows.back().kind == MessageWindow::Kind::kAbility), "and the sound of an item taken is heard once as it has gone, but not after the Scan Pulse");
    static uint32_t steps = 0;
    ++steps;
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[1][0]), steps % 8 < 4 && is_there && new_page_is_read(menu()));
    if (is_there) SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), steps % 8 < 4 && !new_page_is_read(menu()));
    if (is_there || was_there) SDL_UpdateJoysticks();
    was_there = is_there;
    return is_there;
}
bool reads_message(uint32_t frame) {
    const MessageWindow& window = menu().m_message;
    static bool was_open = false, stood_still = true, had_text = true;
    static float played = 0;
    static Vector3 place;
    static uint32_t since = 0;
    if (window.m_is_open) {
        if (!was_open) windows.push_back({window.m_kind, {}, {}}), since = frame, played = g_game->m_time_played, place = at(), stood_still = had_text = true;
        Told_of& last = windows.back();
        if (size_t(window.m_part) >= last.texts.size() && window.m_comes) {
            const CLabel* const label = (window.m_item_text.get()->m_own.m_enabled ? window.m_item_text : window.m_text).get();
            last.texts.push_back(label->m_text), last.waits.push_back(0);
            had_text &= label->m_text.size() > 3 && label->m_text.find(u'#') == std::u16string::npos && label->first_page_lines() > 0;
        }
        if (!window.m_yes.m_is_on && last.waits.back() == 0) last.waits.back() = window.m_there_seconds;
        if (!window.m_yes.m_is_on && window.m_yes.m_seconds_left <= 0 && !window.m_is_moving && pictures) save("message_" + std::to_string(windows.size()) + "_" + std::to_string(last.texts.size()), true);
        stood_still &= frame == since || (g_game->is_paused() && g_game->m_time_played == played && at().x == place.x && at().y == place.y);
    } else if (was_open) {
        const Told_of& last = windows.back();
        std::printf("  a window of kind %d with %zu texts was there for %u steps, its buttons after", int(last.kind), last.texts.size(), frame - since);
        for (const float wait : last.waits) std::printf(" %.2f", double(wait));
        std::printf(" seconds; sounds are %s\n", g_game->m_menu_fades_sound ? "still faded" : "back");
        const auto waits = [&](size_t i, float wanted) { return i >= last.waits.size() || std::fabs(last.waits[i] - wanted) < 0.05f; };
        const bool is_long = last.kind == MessageWindow::Kind::kAbility || last.kind == MessageWindow::Kind::kScanPulse;
        const bool in_time = last.kind == MessageWindow::Kind::kAmiibo || (waits(0, is_long ? 6.42f : 3.02f) && waits(1, 3.02f) && waits(2, 3.02f));
        check(stood_still && had_text && in_time && (is_long ? is_on_new_page(menu()) : !g_game->m_menu_fades_sound), "a message is told, and play and its time stand still until it is answered");
    }
    was_open = window.m_is_open;
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), window.m_is_open && frame % 8 == 0 && (window.m_yes.m_is_on || window.m_yes.m_seconds_left <= 0));
    SDL_UpdateJoysticks();
    return window.m_is_open;
}
bool last_told(MessageWindow::Kind kind, size_t count) { return !windows.empty() && windows.back().kind == kind && windows.back().texts.size() == count; }

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};
constexpr float kFloor = -4100, kPassage = 10100, kEdge = 11500, kStands = 126.6f;

// She runs from one side into what lies there.
bool walks_into(uint32_t since, const char* what, Vector3 from, float to, uint32_t settles = 40) {
    if (since == 0) put(from, to);
    if (since == 20) check(is_on(what), std::string(what) + " is there");
    if (since > settles) push(to, 0);
    return since > settles + 5 && !one_called(what);
}

// From standing to the ball.
void roll_from(uint32_t since) {
    if (since < 4 || (since >= 12 && since < 16)) push(0, -1);
}

// What she took is gone where it was, and what she took later is there again. She is put near each, as they only begin to play then.
bool looks_around(uint32_t since, bool later_is_there, const std::string& when) {
    static const struct { const char* name; Vector3 near; } kTaken[] = {
        {kTank, {-1700, -4300, 0}}, {kEnergyTank, {950, -10200, 0}}, {kHidden, {-850, -7400, 0}}, {kSphere, {10600, -3600, 0}}, {kChargeSphere, {2400, -10100, 0}}, {kLater, {5450, -7900, 0}},
    };
    const uint32_t at = since / 50, part = since % 50;
    if (at == std::size(kTaken)) return true;
    if (part == 0) put(kTaken[at].near);
    if (part == 49) {
        const CEntity* const its = one_called(kTaken[at].name);
        const bool is_there = its && its->on && model_is_seen(its);
        if (kTaken[at].name == kLater) check(is_there == later_is_there, when + ": " + kLater + ", which was taken after the checkpoint, is there");
        else check(!is_there, when + ": " + kTaken[at].name + " is gone");
    }
    return false;
}
float kept_missiles = 0;

// What the map shows where the Morph Ball was.
std::string sign_of_ball() {
    const MinimapCell* const cell = g_minimap->m_shown->cell(68, 13);
    return cell && cell->m_square && cell->m_square->m_signs.size() ? cell->m_square->m_signs.begin()->m_shows.c_str() : "none";
}
// The statue's room, and what is played there. She is put before the statue; the music is chosen as the room is entered, or at once if she is in it.
std::string music_by_statue() {
    const SubAreaState* const room = g_sub_areas->find(StringId("collision_camera_011"));
    if (g_sub_areas->now() != room || !g_level_music.now) return "not in the room";
    return std::string(room->m_setup.c_str()) + " " + g_level_music.now->m_music.c_str();
}
bool hears(uint32_t since, const char* wanted, const std::string& when) {
    if (!since) put({-867.7f, -5030, 0});
    if (since < 90) return false;
    std::printf("  by the statue: %s\n", music_by_statue().c_str());
    check(music_by_statue() == wanted, when);
    return true;
}
const char* const kQuiet = "After_ScanningPulse m_allarea_a99";

const Part kParts[] = {
    {"the sphere", 120, [](uint32_t since) {
        if (!since) put({10600, -3600, 0});
        if (since == 58) check(is_on(kSphere) && one_called(kBall) && !is_on(kBall) && has("ITEM_MORPH_BALL") == 0, "a sphere is there, and in it an item that isn't on yet"), save("sphere");
        if (since >= 60) fire(since - 60);
        if (since > 60 && since < 90 && since % 3 == 0) save("sphere_" + std::to_string(since));
        if (since < 110) return false;
        check(!is_on(kSphere) && is_on(kBall), "a shot breaks it, and the item is seen");
        save("sphere_open");
        return true;
    }},
    {"the Morph Ball", 100, [](uint32_t since) {
        push(1, 0);
        if (one_called(kBall)) return false;
        check(has("ITEM_MORPH_BALL") == 1 && last_told(MessageWindow::Kind::kAbility, 1) && pages.back() == u"#GUI_STATUS_MORPHBALL_V2", "she walks into it, has the Morph Ball, and it is gone");
        std::printf("  taken after %u steps at %.0f %.0f, a checkpoint at %s\n", since, double(at().x), double(at().y), kept_start().c_str());
        const CEntity* const start = one_called(kept_start().c_str());
        check(start && std::hypot(start->place.place().x - at().x, start->place.place().y - at().y) < 400, "the game keeps a checkpoint at the nearest start point");
        return true;
    }},
    {"the passage", 260, [](uint32_t since) {
        if (!since) who().put_at({kPassage - 60, kFloor + kStands, at().z}), who().place.take_angles({0, 1.5707964f, 0});
        if (since >= 30 && since < 34) push(0, -1);
        if (since >= 40 && since < 120) fire((since - 40) % 10);
        if (since >= 125 && since < 129) push(0, -1);
        if (since > 140) push(1, 0);
        if (since == 140) check(is_ball(), "down makes her the ball");
        if (since > 140 && since % 4 == 0 && at().x < kEdge) save("rolls_" + std::to_string(since));
        if (at().x < kEdge) return false;
        check(is_ball(), "and she rolls through the passage behind the blocks");
        return true;
    }},
    {"up again", 200, [](uint32_t since) {
        if (since > 60) push(0, 1);
        return !is_ball() && since > 80;
    }},
    {"a missile tank", 200, [](uint32_t since) {
        static float most = 0, now = 0;
        if (!since) most = has(kMissilesMost), now = has(kMissilesNow);
        if (since == 38) save("tank");
        if (!walks_into(since, kTank, {-1400 - 300, -4300, 0}, 1)) return false;
        std::printf("  %.0f of %.0f missiles, before %.0f of %.0f\n", double(has(kMissilesNow)), double(has(kMissilesMost)), double(now), double(most));
        check(has(kMissilesMost) == most + 3 && has(kMissilesNow) == now + 3 && last_told(MessageWindow::Kind::kTank, 1), "a missile tank gives three missiles, and room for them");
        return true;
    }},
    {"the HUD", 60, [](uint32_t since) {
        if (since < 50) return false;
        check(menu().m_ammo[0].m_shown == has(kMissilesNow), "and the HUD shows them");
        return true;
    }},
    {"an energy tank", 200, [](uint32_t since) {
        static float most = 0;
        if (!since) most = life().m_most, life().set_life(40, true);
        if (since >= 25) roll_from(since - 25);
        if (!walks_into(since, kEnergyTank, {650 + 300, -10200, 0}, -1, 70)) return false;
        std::printf("  energy %.0f of %.0f, before 40 of %.0f\n", double(life().m_life), double(life().m_most), double(most));
        check(life().m_most == most + 100 && life().m_life == life().m_most, "an energy tank fills her up, and there is room for a hundred more");
        return true;
    }},
    {"the HUD's tank", 200, [](uint32_t since) {
        if (since < 60) return false;
        int seen = 0;
        for (const auto& each : menu().m_energy_tanks) seen += each.get() && each.get()->m_own.m_visible && each.get()->m_own.m_enabled;
        std::printf("  the HUD shows %d energy tanks and %.0f\n", seen, double(menu().m_energy.m_shown));
        check(seen == 1 && menu().m_energy.m_shown == 199, "the HUD shows one more tank, and all of her energy");
        return true;
    }},
    {"out of there", 200, [](uint32_t since) {
        if (!since) put({950, -10200, 0});
        if (since > 20) push(0, 1);
        return !is_ball() && since > 60;
    }},
    {"by the statue", 200, [](uint32_t since) { return hears(since, "Default surface_arr1", "by the statue of the Scan Pulse the level's music is played"); }},
    {"the Scan Pulse's row", 60, [](uint32_t since) {
        CSpecialEnergyComponent* const aeion = aeion_of_player();
        if (!since) check(sign_of_ball() == "itemdisabled", "where the Morph Ball was the map shows an item that is taken");
        if (!since) aeion->set_amount(300), check(script::call("guicallbacks.OnScanningPulsePickedUp"), "the script of the Scan Pulse's item asks for three messages");
        if (since < 20) return false;
        bool fills = false;
        g_game->m_board.get(StringId("s000_surface").hash(), StringId("AeionAdquired"), &fills);
        const auto& texts = windows.back().texts;
        check(last_told(MessageWindow::Kind::kScanPulse, 3) && texts[0] != texts[1] && texts[1] != texts[2] && fills && aeion->amount() == aeion->most(), "they come one after another, and her Aeion fills up");
        check(music_by_statue() == kQuiet, "and the statue's room has another piece from then on");
        check(sign_of_ball() == "spenergycloud", "and where the Morph Ball was the map shows a place to fill up Aeion");
        return true;
    }},
    {"a single one", 60, [](uint32_t since) {
        if (!since) script::call("GUI.LaunchMessageSequence", {1}), check(!menu().m_message.m_is_open, "the one about amiibo doesn't come without the gift bags in their place");
        if (!since) g_gift_bags->set(GiftSetting::kPlay), script::call("GUI.LaunchMessageSequence", {1});
        if (since < 20) return false;
        g_gift_bags->set(GiftSetting::kNone);
        check(last_told(MessageWindow::Kind::kAmiibo, 1), "with them it does, as the level's script asks for it");
        return true;
    }},
    {"behind a block", 260, [](uint32_t since) {
        static float most = 0;
        if (!since) put({-850, -7400, 0}), most = has(kMissilesMost);
        if (since >= 30 && since < 34) push(0, -1);
        if (since == 45) check(one_called(kHidden) && !model_is_seen(one_called(kHidden)), "a tank behind a block isn't seen"), save("hidden");
        if (since >= 50 && since < 70) fire((since - 50) % 10);
        if (since == 75) check(one_called(kHidden) && model_is_seen(one_called(kHidden)) && has(kMissilesMost) == most, "until a shot breaks the block"), save("uncovered");
        if (since >= 80 && since < 84) push(0, -1);
        if (since > 100) push(1, 0);
        if (has(kMissilesMost) == most) return false;
        check(is_ball() && has(kMissilesMost) == most + 3, "then she rolls in and has it");
        return true;
    }},
    {"up once more", 200, [](uint32_t since) {
        if (since < 30) push(-1, 0);
        if (since > 60) push(0, 1);
        return !is_ball() && since > 80;
    }},
    {"before the door", 200, [](uint32_t since) {
        if (!since) put({4600 - 400, -5300, 0});
        if (since >= 60) fire(since - 60);
        if (since < 100) return false;
        check(one_called(kDoor) && !is_open(kDoor), "a plain shot doesn't open the door for charged ones");
        return true;
    }},
    {"the Charge Beam", 260, [](uint32_t since) {
        if (!since) put({2400, -10100, 0});
        if (since == 58) check(is_on(kChargeSphere), "the next sphere is there");
        if (since >= 60) fire(since - 60);
        if (since > 100) push(1, 0);
        if (is_on(kChargeSphere) || one_called(kChargeItem)) return false;
        std::printf("  a checkpoint at %s\n", kept_start().c_str());
        check(has(kCharge) == 1 && last_told(MessageWindow::Kind::kAbility, 1) && pages.back() == u"#GUI_STATUS_CHARGEBEAM", "she has the Charge Beam from it");
        kept_missiles = has(kMissilesMost);
        return true;
    }},
    {"opens the door", 260, [](uint32_t since) {
        if (!since) put({4600 - 400, -5300, 0});
        if (since >= 60) hold_fire(since - 60, 60);
        if (since == 119) check(static_cast<CGunComponent*>(who().way(Way::kGun))->mC8, "a held shot charges now"), save("charges");
        if (since < 160) return false;
        check(is_open(kDoor), "and it opens the door");
        return true;
    }},
    {"by the statue once more", 200, [](uint32_t since) { return hears(since, kQuiet, "she comes back to the statue, and it is the same one"); }},
    {"a tank after the checkpoint", 200, [](uint32_t since) {
        if (!walks_into(since, kLater, {5250 + 200, -7900, 0}, -1)) return false;
        check(has(kMissilesMost) == kept_missiles + 3, "a tank gives three more missiles after the checkpoint");
        g_game->go_back_to_checkpoint();
        return true;
    }},
    {"back at the checkpoint", 200, [](uint32_t since) {
        if (since < 100) return false;
        const CEntity* const start = one_called(kept_start().c_str());
        std::printf("  she is at %.0f %.0f with room for %.0f missiles\n", double(at().x), double(at().y), double(has(kMissilesMost)));
        check(start && std::hypot(start->place.place().x - at().x, start->place.place().y - at().y) < 60 && kept_start() == "ST_CheckPoint_003", "back at the checkpoint she stands near where the Charge Beam was");
        check(has(kCharge) == 1 && has("ITEM_MORPH_BALL") == 1 && has(kMissilesMost) == kept_missiles && life().m_most == 199, "with what she had there, and not what came later");
        return true;
    }},
    {"what is gone then", 400, [](uint32_t since) { return looks_around(since, true, "after a checkpoint"); }},
    {"by the statue then", 200, [](uint32_t since) { return hears(since, kQuiet, "also after a checkpoint"); }},
    {"a save", 200, [](uint32_t since) {
        if (!since) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 200, [](uint32_t since) {
        if (since < 100) return false;
        check(has(kCharge) == 1 && has("ITEM_MORPH_BALL") == 1 && has(kMissilesMost) == kept_missiles && life().m_most == 199, "she has all of it");
        return true;
    }},
    {"what is gone then", 400, [](uint32_t since) { return looks_around(since, true, "after Continue"); }},
    {"by the statue at last", 200, [](uint32_t since) { return hears(since, kQuiet, "and after a save is loaded"); }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        enter("StartPoint0");
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    static size_t now = 0;
    static uint32_t began = kPut;
    if (now == std::size(kParts)) return;
    if (reads_message(frame) || reads_page()) return void(++began);
    const Part& part = kParts[now];
    if (std::getenv("MSR_TRACE") && (frame - began) % 5 == 0)
        std::printf("%u %s %u: %s %.1f %.1f %s energy %.0f\n", frame, part.name, frame - began, is_ball() ? "ball" : "samus", double(at().x), double(at().y), actions_of(who()).c_str(), double(life().m_life));
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    send_stick();
    if (!over) return;
    ++now, began = frame + 1;
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-items-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        saving().keep_in(saves.get());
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
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 65 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 65 && !wrong ? 0 : 1;
}
