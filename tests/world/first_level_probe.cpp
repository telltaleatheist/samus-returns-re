// The first level played as a player plays it, without a window: a made-up gamepad's buttons alone lead from the title through the level to the elevator down. Which they are is in the file that is named (first_level.buttons, whose head says
// how it is written); nothing is given to her, moved or switched. It runs as fast as the machine can.
// With MSR_PICTURES, a folder, a picture is saved at each `mark`, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
// With "-" in place of the file the lines are read as they come, and some more words help to find the way: docs/testing.md, "The first level in one go".
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "new_item_page.h"
#include "game/collision/find_contact.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class.h"
#include "game/minimap/minimap.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/ability_component.h"
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/ball_movement.h"
#include "game/world/scanning_pulse.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/system/close_request.h"
#include "upgrades/map_view.h"
#include "upgrades/one_view.h"

using namespace msr;
using namespace msr::game;

namespace {

SDL_Joystick* pad = nullptr;
const char* const pictures = std::getenv("MSR_PICTURES");
int wrong = 0;
uint32_t step_now = 0;
bool asks = false;                                   // the lines are read as they come

void fail(const std::string& what) {
    std::printf("WRONG: %s\n", what.c_str());
    ++wrong;
}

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

// The level with the menus over it.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return fail("the graphics card opens");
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
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) fail("a picture is saved");
}

CEntity* who() {
    const GameObject& game = *g_game;
    return game.m_mode && game.m_mode->m_name == "INGAME" && !game.m_scenario_is_loading ? game_entities().m_player.get() : nullptr;
}
Vector3 at() { return who() ? who()->place.place() : Vector3{0, 0, 0}; }
const CIngameMenu* play_menu() { return static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
bool is_ball() { return who() && who() == game_entities().m_second_player.get(); }
bool message_is_open() { return play_menu() && play_menu()->m_message.m_is_open; }
bool on_ground() {
    const auto* const moves = who() ? dynamic_cast<const CCharacterMovement*>(who()->way(Way::kMovement)) : nullptr;
    return moves && moves->on_ground;
}
bool is_free() {
    const auto* const input = who() ? dynamic_cast<const CInputComponent*>(who()->way(Way::kInput)) : nullptr;
    return input && !input->m_ignores_all && !input->m_is_deaf && !cutscene_is_playing() && !message_is_open();
}
float amount(const char* item) {
    const auto* const items = who() ? items_of_player() : nullptr;
    return items ? items->amount(StringId(item)) : 0;
}
float squares_seen() {
    size_t all = 0;
    if (g_minimap)
        for (const MinimapScenario& each : g_minimap->m_maps) all += size_t(std::ranges::count_if(each.m_cells, &MinimapCell::been_there));
    return float(all);
}
size_t squares_lit() { return g_minimap && g_minimap->m_shown ? g_minimap->m_shown->m_lit.size() : 0; }
size_t blocks_shown() {
    const CAbilityComponent* const abilities = who() ? abilities_of(*who()) : nullptr;
    const auto* const pulse = abilities ? dynamic_cast<const CAbilityScanningPulse*>(abilities->ability(StringId("ScanningPulse"))) : nullptr;
    return pulse && pulse->m_shows_for > 0 ? pulse->m_blocks.size() - size_t(std::ranges::count(pulse->m_blocks, nullptr)) : 0;
}
float energy() { return who() && life_of(*who()) ? life_of(*who())->life() : 0; }

std::string actions_of(const CEntity& one) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(one); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

// A rock icicle, which never comes to her: it is no creature that she waits for.
bool only_hangs(const CEntity& who) { return who.actor_class && who.actor_class->name == StringId("rockicicle"); }

// Whether no creature that lives is as near as that, to the side or up and down.
bool is_clear(float across, float up) {
    if (!who()) return false;
    for (const CEntity* const each : game_entities().m_stepped.m_entities) {
        if (!each || !each->on || each->is_going || !each->way(Way::kAI) || only_hangs(*each)) continue;
        const CLifeComponent* const life = life_of(*each);
        const Vector3 place = each->place.place();
        if (life && !life->is_dead() && std::fabs(place.x - at().x) < across && std::fabs(place.y - at().y) < up) return false;
    }
    return true;
}

// The creature that lives and is nearest, and at which angle from her shoulder.
const CEntity* find_nearest(float* angle) {
    const CEntity* near = nullptr;
    float best = 2500;
    for (const CEntity* const each : game_entities().m_stepped.m_entities) {
        if (!each || !each->on || each->is_going || !each->way(Way::kAI) || only_hangs(*each)) continue;
        const CLifeComponent* const life = life_of(*each);
        const Vector3 place = each->place.place();
        const float far = std::hypot(place.x - at().x, place.y - at().y);
        if (life && !life->is_dead() && far < best) near = each, best = far, *angle = std::atan2(place.y - at().y - 40, place.x - at().x) * 57.29578f;
    }
    return near;
}

bool sees_it(const CEntity& its) {
    const Vector3 place = its.place.place();
    for (const float up : {0.0f, 60.0f})
        if (!wall_between(g_level_shapes->m_space, {at().x, at().y + 40}, {place.x, place.y + up})) return true;
    return false;
}
// The nearest creature that lives and that she sees, if one is as near as that.
const CEntity* find_foe(float within) {
    const CEntity* near = nullptr;
    for (const CEntity* const each : game_entities().m_stepped.m_entities) {
        if (!each || !each->on || each->is_going || !each->way(Way::kAI) || only_hangs(*each)) continue;
        const CLifeComponent* const life = life_of(*each);
        const Vector3 place = each->place.place();
        const float far = std::hypot(place.x - at().x, place.y - at().y);
        if (life && !life->is_dead() && far < within && sees_it(*each)) near = each, within = far;
    }
    return near;
}
// What she holds in this step to beat it: she strikes one that attacks near her, and else shoots at it, with missiles as long as there are any, or with the beam, charged or not.
std::string beats_foe(const std::string& with, float within, uint32_t since) {
    static uint32_t blow = 0, charging = 0;
    const CEntity* const foe = who() ? find_foe(within) : nullptr;
    if (!foe) return "none";
    const Vector3 place = foe->place.place();
    const float x = place.x - at().x, y = place.y - at().y, far = std::hypot(x, y);
    if (actions_of(*foe).find("attack") != std::string::npos && far < 260 && step_now > blow + 26) blow = step_now;
    if (blow && step_now - blow < 4) return x < 0 ? "left+x" : "right+x";
    const std::string aims = "l+@" + std::to_string(std::atan2(y - 40, x) * 57.29578f);
    const bool has_missiles = with == "missiles" && amount("ITEM_WEAPON_MISSILE_CURRENT") > 0;
    if (has_missiles || with == "shoots") return charging = 0, aims + (has_missiles ? "+r" : "") + (since % 8 < 4 ? "+y" : "");
    if (++charging > 45 && far < 700) charging = 0;
    return aims + (charging ? "+y" : "");
}

void tell_state() {
    if (!who()) return std::printf("step %u: no Samus, mode %s\n", step_now, g_game->m_mode ? g_game->m_mode->m_name.c_str() : "none"), void();
    std::printf("step %u %s: %.0f %.0f%s%s%s%s energy %.0f missiles %.0f/%.0f  %s\n", step_now, g_game->m_scenario.c_str(), double(at().x), double(at().y), on_ground() ? "" : " in the air", is_ball() ? " ball" : "", is_free() ? "" : " NOT FREE",
                message_is_open() ? " MESSAGE" : "", double(energy()), double(amount("ITEM_WEAPON_MISSILE_CURRENT")), double(amount("ITEM_WEAPON_MISSILE_MAX")), actions_of(*who()).c_str());
    float angle = 0;
    if (const CEntity* const near = asks ? find_nearest(&angle) : nullptr)
        std::printf("    %s %.0f %.0f at %.0f degrees, life %.0f: %s\n", near->name.c_str(), double(near->place.place().x), double(near->place.place().y), double(angle), double(life_of(*near)->life()), actions_of(*near).c_str());
}

// The walls around her, '#', with the blocks by what breaks them, and what is there. A sign is `wide` across and twice that high.
void draw_map(float across, float up, float wide) {
    if (!who() || !g_level_shapes) return;
    const float high = wide * 2;
    const int columns = int(across / wide), rows = int(up / high);
    const Vector3 her = at();
    std::map<std::pair<int, int>, char> marks;
    std::string names;
    char letter = 'a';
    const auto cell = [&](float x, float y) { return std::pair{int(std::floor((x - her.x) / wide + 0.5f)), int(std::floor((y - her.y + 1) / high))}; };
    const auto look_at = [&](CEntity* each) {
        if (!each || each == who() || !each->on || each->is_going) return;
        const std::string name = each->name.c_str();
        for (const char* const less : {"collision_camera", "TG_", "SG_", "SP_", "Generic", "LS_", "ST_", "MainCamera", "Positional", "Samus", "PP_"})
            if (name.rfind(less, 0) == 0 && !(name.rfind("TG_", 0) == 0 && std::getenv("MSR_TRIGGERS"))) return;
        const Vector3 place = each->place.place();
        const auto where = cell(place.x, place.y);
        if (std::abs(where.first) > columns || std::abs(where.second) > rows) return;
        marks[where] = letter;
        const CLifeComponent* const life = life_of(*each);
        names += "  " + std::string(1, letter) + " " + name + " " + std::to_string(int(place.x)) + " " + std::to_string(int(place.y)) + (life ? " life " + std::to_string(int(life->life())) : "") + "\n";
        letter = letter == 'z' ? '0' : letter == '9' ? 'a' : char(letter + 1);
    };
    for (CEntity* const each : game_entities().m_stepped.m_entities) look_at(each);
    std::map<std::pair<int, int>, char> blocks;
    if (g_level_blocks)
        for (const auto& group : g_level_blocks->m_groups)
            for (const Block& each : group->m_blocks)
                if (each.m_state != BlockState::kBroken)
                    for (float x = 25; x < 100; x += 50) blocks[cell(each.m_at.x + x, each.m_at.y + 50)] = "?PBMSUCWY"[size_t(each.m_kind)];
    std::map<int, std::string> picture;
    Space& space = g_level_shapes->m_space;
    for (const int way : {1, -1}) {
        bool rock = false;
        for (int r = way > 0 ? 0 : -1; std::abs(r) <= rows; r += way) {
            const auto height = [&](int row) { return her.y + high * 0.5f + float(row) * high; };
            rock ^= wall_between(space, r == 0 ? Vector2{her.x, her.y + 60} : Vector2{her.x, height(r - way)}, {her.x, height(r)});
            if (r == 0 && way > 0) rock = false;
            std::string line(size_t(columns) * 2 + 1, '.');
            for (const int side : {1, -1}) {
                bool here = rock;
                for (int c = 0; std::abs(c) <= columns; c += side) {
                    const float x = her.x + float(c) * wide;
                    if (c) here ^= wall_between(space, {x - float(side) * wide, height(r)}, {x, height(r)});
                    char what = here ? '#' : '.';
                    if (const auto block = blocks.find({c, r}); block != blocks.end()) what = block->second;
                    if (const auto mark = marks.find({c, r}); mark != marks.end()) what = mark->second;
                    line[size_t(c + columns)] = c == 0 && r == 0 ? '@' : what;
                }
            }
            picture[-r] = line;
        }
    }
    for (const auto& [row, line] : picture) std::printf("%6.0f %s\n", double(her.y - float(row) * high), line.c_str());
    std::printf("       %.0f to %.0f\n%s", double(her.x - float(columns) * wide), double(her.x + float(columns) * wide), names.c_str());
}

}  // namespace
#include "ridley_player.h"                           // with the helpers above
namespace {

struct Command {
    std::string text;
    std::string (*player)() = nullptr;               // says in each step what is held (ridley_player.h)
    std::string beats;                               // missiles, charges or shoots: at the nearest creature that she sees
    float within = 0;                                // and how near it has to be
    float x = 0, y = 0;                              // the stick
    bool at_nearest = false;                         // it follows the nearest creature
    bool taps = false;                               // the stick up or down, again and again
    float along = 0;                                 // the Spider Ball, along what it holds on to: 1 is to the right on a floor
    std::vector<std::pair<int, bool>> buttons;       // each held, or pressed again and again
    std::string until;                               // empty: for `most` steps
    char than = 0;
    float bound = 0;
    uint32_t most = 1;
};
std::optional<Command> now;
uint32_t since = 0;
std::vector<std::string> done;                       // the lines, to be written into a file

constexpr const char* kBeats[] = {"missiles", "charges", "shoots"};
bool read_controls(const std::string& text, Command& to) {
    std::istringstream words(text);
    for (std::string one; std::getline(words, one, '+');) {
        const bool again = one.back() == '*';
        if (again) one.pop_back();
        if (one == "none") continue;
        if (one == "left" || one == "right") to.x = one == "left" ? -1 : 1;
        else if (one == "up" || one == "down") to.y = one == "down" ? -1 : 1, to.taps = again;
        else if (one == "@near") to.at_nearest = true;
        else if (one == "goes_to_ridley") to.player = goes_to_ridley;
        else if (one == "fights_ridley") to.player = plays_ridley;
        else if (const auto of = std::ranges::find_if(kBeats, [&](const char* each) { return one.rfind(each, 0) == 0 && one.size() > std::strlen(each); }); of != std::end(kBeats)) to.beats = *of, to.within = std::strtof(one.c_str() + to.beats.size(), nullptr);
        else if (one == "along" || one == "back") to.along = one == "along" ? 1 : -1;
        else if (one[0] == '@') {
            const float angle = std::strtof(one.c_str() + 1, nullptr) * 0.017453292f;
            to.x = std::cos(angle), to.y = std::sin(angle);
        } else if (one == "map") {
            to.buttons.push_back({gamepad_source(kControls[kMap].button), again});
        } else {
            const auto its = std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return one == each.name || one == "d" + std::string(each.name); });
            if (its == kControls.end() || !*its->button) return false;
            to.buttons.push_back({gamepad_source(its->button), again});
        }
    }
    return true;
}

bool holds(const Command& command) {
    if (command.until == "x" || command.until == "y") {
        const float value = command.until == "x" ? at().x : at().y;
        return who() && (command.than == '>' ? value > command.bound : value < command.bound);
    }
    if (command.until == "energy" || command.until == "missiles") {
        const float value = command.until == "energy" ? energy() : amount("ITEM_WEAPON_MISSILE_CURRENT");
        return who() && (command.than == '>' ? value > command.bound : value < command.bound);
    }
    if (command.until == "eaten") {                  // no block that only the Baby breaks is left that near
        if (g_level_blocks)
            for (const auto& group : g_level_blocks->m_groups)
                for (const Block& each : group->m_blocks)
                    if (group->m_on && each.m_kind == BlockKind::kBaby && each.m_state != BlockState::kBroken && std::hypot(each.m_at.x + 50 - at().x, each.m_at.y + 50 - at().y) < command.bound) return false;
        return true;
    }
    if (command.until == "ground") return on_ground();
    if (command.until == "air") return who() && !on_ground();
    if (command.until == "free") return is_free();
    if (command.until == "ball") return is_ball();
    if (command.until == "stands") return who() && !is_ball();
    if (command.until == "message") return message_is_open();
    if (command.until == "read") return play_menu() && new_page_is_read(*play_menu());
    if (command.until == "alone") return is_clear(command.bound, command.bound);
    if (command.until == "clear") return is_clear(command.bound > 0 ? command.bound : 1000, 350);
    if (command.until == "scene") return cutscene_is_playing();
    if (command.until.rfind("mode:", 0) == 0) return g_game->m_mode && g_game->m_mode->m_name == command.until.c_str() + 5;
    if (command.until == "won") return eyes.life && eyes.life->is_dead();
    if (command.until == "area") return who() && !(g_game->m_scenario == StringId("s000_surface"));
    return false;
}

// "right+b x>1200 90": the controls, until when, and how many steps at most, 300 if it doesn't say; or "right 20", for so many.
bool read_command(const std::string& line, Command& to) {
    std::istringstream words(line);
    std::string controls, until, most;
    words >> controls >> until >> most;
    to.text = line;
    if (!read_controls(controls, to) || until.empty()) return false;
    if (std::isdigit(static_cast<unsigned char>(until[0]))) return to.most = uint32_t(std::stoul(until)), true;
    to.most = most.empty() ? 300 : uint32_t(std::stoul(most));
    if (const size_t than = until.find_first_of("<>"); than != std::string::npos) to.than = until[than], to.bound = std::strtof(until.c_str() + than + 1, nullptr), until.resize(than);
    to.until = until;
    return true;
}

std::ifstream lines;
std::string waits = "1";                             // what the file writes as $: a number of steps from the command line
std::string goes_on_in, goes_on_after;               // another file, and the mark that it is read from

void expect(std::istringstream& words) {
    std::string what, name;
    float least = 0;
    words >> what;
    if (what == "off") {                             // a thing of the level
        words >> name;
        const CEntity* const its = game_entities().find(StringId(name.c_str()), 0xFF);
        return its && !its->on ? void(std::printf("ok: step %u: %s is off\n", step_now, name.c_str())) : fail("step " + std::to_string(step_now) + ": " + name + " isn't off");
    }
    if (what == "no-hud") {                          // of the scripts, so that their calls for it do nothing
        const auto& loaded = script::g_script_host->scripts();
        const bool is_none = std::ranges::none_of(loaded, [](const auto& each) { return each.name == "hud"; });
        return is_none ? void(std::printf("ok: step %u: the scripts have no HUD\n", step_now)) : fail("step " + std::to_string(step_now) + ": the scripts still have the HUD");
    }
    if (what == "level") {                           // that one, and she can move there
        words >> name;
        return is_free() && g_game->m_scenario == StringId(name.c_str()) ? void(std::printf("ok: step %u: she is in %s\n", step_now, name.c_str())) : fail("step " + std::to_string(step_now) + ": she isn't in " + name);
    }
    words >> least;
    if (what == "gone") return blocks_shown() ? fail("step " + std::to_string(step_now) + ": hidden blocks are still shown") : void(std::printf("ok: step %u: no hidden blocks are shown\n", step_now));
    const bool is_light = !g_game->m_first_fade.m_is_out && !g_game->m_first_fade.m_fade_in_waits;
    const bool good = what == "light" ? is_light : what == "area" ? !(g_game->m_scenario == StringId("s000_surface")) : what == "energy" ? energy() >= least : what == "seen" ? squares_seen() >= least : what == "lit" ? float(squares_lit()) >= least : what == "shown" ? float(blocks_shown()) >= least : amount(what.c_str()) >= least;
    if (!good && what == "light") return fail("step " + std::to_string(step_now) + ": the picture is dark");
    if (!good) return fail("step " + std::to_string(step_now) + ": there isn't as much " + what);
    what == "area" || what == "light" ? std::printf("ok: step %u: %s\n", step_now, what == "area" ? "another level" : "the picture isn't dark") : std::printf("ok: step %u: at least %.0f of %s\n", step_now, double(least), what.c_str());
}

const char* map_seen() { return !g_map_view ? "nothing" : g_map_view->is_open() ? "whole" : g_map_view->shows_small() ? "small" : "nothing"; }

// Which of the maps is over the view.
void sees(const std::string& which) {
    if (which != map_seen()) return fail("step " + std::to_string(step_now) + ": of the map " + map_seen() + " is seen, not " + which);
    std::printf("ok: step %u: of the map %s is seen\n", step_now, which.c_str());
}

// What of the lower screen lies over the view, and where in one of 1800 by 1080 that begins at 60: worked out by hand from the settings' defaults.
struct Lies {
    const char* name;
    ViewRect part, to;
    float ground;                                    // how dark the view gets under it
};
constexpr Lies kLies[] = {{"nothing", {}, {}, 0}, {"hud", {52, 0, 198, 64}, {78, 22, 668, 216}, 0}, {"title", {0, 100, 320, 40}, {240, 796, 1440, 180}, 0},
                          {"menu", {0, 0, 320, 240}, {240, 0, 1440, 1080}, 0.7f},
                          {"image", {}, {}, 0.7f},   // of the gallery, where no way of buttons here leads
                          {"ride", {0, 0, 320, 240}, {1176, 32, 648, 486}, 0.55f}, {"loading", {0, 0, 320, 240}, {240, 0, 1440, 1080}, 0}};
constexpr ViewRect kRideAsked{1349, 32, 475, 356};    // smaller, so that it is clear of the elevator's question, from there to the ride's end
bool is_new_game = true;                             // else the HUD has more parts than the first level's
std::string came;                                    // which came one after another since it was last asked for

void look_at_view() {
    static int before = -1;
    static uint32_t since_then = 0;
    if (!g_one_view || !is_new_game) return;
    const int now_shown = int(g_one_view->shown());
    Lies wanted = kLies[now_shown];
    static bool asked = false;
    asked = wanted.name == std::string("ride") && (asked || message_is_open());
    if (asked) wanted.to = kRideAsked;
    if (now_shown != before) came += (came.empty() ? "" : " ") + std::string(wanted.name), before = now_shown, since_then = 0;
    const auto parts = g_one_view->parts({60, 0, 1800, 1080});
    const auto same = [](const ViewRect& a, const ViewRect& b) { return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height; };
    // Below the HUD's panel are the counters of DNA and of Metroids, and with an ability its cross at their left.
    constexpr ViewRect kCross{0, 0, 55, 60}, kCrossTo{78, 238, 186, 203}, kDna{52, 211, 142, 29}, kMetroids{183, 211, 67, 29};
    const bool is_hud = wanted.name == std::string("hud"), has_cross = is_hud && parts.size() == 4 && same(parts[3].part, kCross) && same(parts[3].to, kCrossTo);
    const int left = has_cross ? 264 : 78;
    const bool counts = is_hud && (parts.size() == 3 || has_cross) && same(parts[1].part, kDna) && same(parts[1].to, {left, 238, 479, 98}) && same(parts[2].part, kMetroids) && same(parts[2].to, {left, 336, 226, 98});
    if (now_shown == 0 ? !parts.empty() : (is_hud ? !counts : parts.size() != 1) || !same(parts[0].part, wanted.part) || !same(parts[0].to, wanted.to)) fail("step " + std::to_string(step_now) + ": " + wanted.name + " lies in another place");
    if (++since_then == 10 && std::fabs(g_one_view->ground() - wanted.ground) > 1e-4f) fail("step " + std::to_string(step_now) + ": the view under " + wanted.name + " isn't as dark");
}

// The words after it are what came since the last time.
void expect_came(std::istringstream& words) {
    std::string all;
    for (std::string one; words >> one;) all += (all.empty() ? "" : " ") + one;
    if (all != came) return fail("step " + std::to_string(step_now) + ": over the view came: " + came);
    std::printf("ok: step %u: over the view came: %s\n", step_now, came.c_str());
    came.clear();
}

// In place of the title and a new game: that level from that starting point, with these items.
void begin_in(std::istringstream& words) {
    std::string level, start;
    words >> level >> start;
    is_new_game = false;
    GameObject& game = *g_game;
    game.begin_profile(String("profile0"));
    if (!script::call("Init.InitGameBlackboard") || !script::call("Game.SaveNewGame")) fail("the game's scripts begin a new game");
    game.m_board.set(String("GAME").hash(), StringId("DNAMechIntroDone"), true);   // the first seal of all has been seen
    for (std::string one; words >> one;) {
        const size_t is = one.find('=');
        if (one.rfind("beaten:", 0) == 0) {          // how many of a kind of creature she has beaten
            game.m_board.set(String("DEFEATED_ENEMIES").hash(), StringId(one.substr(7, is - 7).c_str()), std::atoi(one.c_str() + is + 1));
            continue;
        }
        game.m_board.set(String("PLAYER_INVENTORY").hash(), StringId(one.substr(0, is).c_str()), is == std::string::npos ? 1.0f : std::strtof(one.c_str() + is + 1, nullptr));
    }
    game.ask_for_mode(String("INGAME"));
    game.ask_for_scenario(String("c10_samus"), String(level.c_str()), String(start.c_str()), StringId("samus"), 0, String(""), String(""));
    game.m_skip_recovery_once = true;                // the game would restart first
}

// Words that take no step. False for one that isn't known.
bool obeys(const std::string& line) {
    std::istringstream words(line);
    std::string what, name;
    words >> what;
    if (what == "mark") {
        words >> name;
        std::printf("-- %s: ", name.c_str()), tell_state(), save(name), done.push_back(line);
        if (!goes_on_in.empty() && name == goes_on_after) lines.close(), lines.open(goes_on_in), goes_on_in.clear();
        return true;
    }
    if (what == "sees") return words >> name, sees(name), done.push_back(line), true;
    if (what == "came") return expect_came(words), done.push_back(line), true;
    if (what == "expect") return expect(words), done.push_back(line), true;
    if (what == "begin") return who() ? void() : begin_in(words), done.push_back(line), true;   // passed over as she comes from another file's end
    if (!asks) return false;
    float across = 2000, up = 900, wide = 50;
    if (what == "map") words >> across >> up >> wide, draw_map(across, up, wide);
    else if (what == "where") {
        words >> name;
        const CEntity* const its = game_entities().find(StringId(name.c_str()), 0xFF);
        its ? std::printf("  %s %.0f %.0f%s\n", name.c_str(), double(its->place.place().x), double(its->place.place().y), its->on ? "" : ", off") : std::printf("  no %s\n", name.c_str());
    } else if (what == "write") {
        words >> name;
        std::ofstream to(name);
        for (const std::string& each : done) to << each << "\n";
    } else if (what == "state") tell_state();
    else return false;
    return true;
}

bool next_command() {
    for (std::string line;;) {
        if (asks) std::printf("<ready>\n"), std::fflush(stdout);
        if (!std::getline(asks ? std::cin : lines, line)) return false;
        if (const size_t end = line.find('#'); end != std::string::npos) line.resize(end);
        while (!line.empty() && line.back() == ' ') line.pop_back();
        if (const size_t open = line.find('$'); open != std::string::npos) line.replace(open, 1, waits);
        if (line.empty() || obeys(line)) continue;
        if (float angle = 0; asks && line.rfind("aim ", 0) == 0) line = "@" + std::to_string(who() && find_nearest(&angle) ? int(std::lround(angle)) : 0) + "+" + line.substr(4);   // kept with the angle that it is now
        Command command;
        if (!read_command(line, command)) {
            fail("a line isn't known: " + line);
            continue;
        }
        now = command, since = 0;
        return true;
    }
}

void at_step(uint32_t frame) {
    step_now = frame;
    look_at_view();
    static float energy_before = 0;
    if (who() && energy() < energy_before && asks) std::printf("  step %u: energy %.0f\n", frame, double(energy()));
    energy_before = energy();
    if (now && (now->until.empty() ? since >= now->most : holds(*now) || since >= now->most)) {
        if (!now->until.empty() && !holds(*now)) asks ? void(std::printf("!! after %u steps still not: %s\n", since, now->text.c_str())) : fail("step " + std::to_string(frame) + ": after " + std::to_string(since) + " steps still not: " + now->text);
        done.push_back(now->text);
        now.reset();
        if (asks) tell_state();
        if (wrong && !asks) return tell_state(), draw_map(2000, 900, 50), request_close();
    }
    if (!now && !next_command()) return request_close();
    if (now->player) {
        now->x = now->y = 0, now->buttons.clear();
        if (const std::string held = now->player(); !read_controls(held, *now)) fail("the player's controls aren't known: " + held);
    }
    if (!now->beats.empty()) now->x = now->y = 0, now->buttons.clear(), read_controls(beats_foe(now->beats, now->within, since), *now);
    if (now->along != 0) {
        const auto* const ball = who() ? dynamic_cast<const CMorphBallMovement*>(who()->way(Way::kMovement)) : nullptr;
        now->x = now->along, now->y = 0;
        if (ball && ball->moves_as != BallWay::kRolls) now->x = now->along * ball->m_normal.y, now->y = -now->along * ball->m_normal.x;
    }
    if (float angle = 0; now->at_nearest) {
        const bool there = who() && find_nearest(&angle);
        now->x = there ? std::cos(angle * 0.017453292f) : 0, now->y = there ? std::sin(angle * 0.017453292f) : 0;
    }
    const auto axis = [](float value) { return Sint16(std::lround(value * 32767)); };
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, axis(now->x));
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, axis(now->taps && since % 12 >= 5 ? 0 : -now->y));
    std::vector<int> down;
    for (const auto& [button, again] : now->buttons)
        if (!again || since % 8 < 4) down.push_back(button);
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(pad, i, std::ranges::count(down, i) > 0);
    for (const auto& [axis_of, name] : {std::pair{SDL_GAMEPAD_AXIS_LEFT_TRIGGER, "lefttrigger"}, {SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, "righttrigger"}})
        SDL_SetJoystickVirtualAxis(pad, axis_of, std::ranges::count(down, gamepad_source(name)) ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    SDL_UpdateJoysticks();
    ++since;
}

}  // namespace

// The run asks this one each step what is pressed.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (argc < 2) return std::fprintf(stderr, "which buttons?\n"), 1;
    asks = std::string(argv[1]) == "-";
    if (!asks) lines.open(argv[1]);
    if (!asks && !lines) return std::fprintf(stderr, "%s can't be read\n", argv[1]), 1;
    if (argc == 3) waits = argv[2];
    if (argc > 3) goes_on_in = argv[2], goes_on_after = argv[3];
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-first-level-" + std::to_string(std::random_device()()));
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
        script::on_report = [](const script::Report& report) {
            if (report.kind == script::Report::kCallFailed || report.kind == script::Report::kBadArguments) std::printf("  a script failed: %s %s\n", report.name.c_str(), report.detail.c_str());
        };
        MadeUpInput presses{{}};
        run_game(0, input, *files, nullptr, &presses);
        script::on_report = {};
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    std::printf("%u steps, %d wrong\n", step_now, wrong);
    return wrong ? 1 : 0;
}
