// The game itself, without a window, with the credits of its end: the script of the surface asks for them, all the names go by from below to above in their order, with the script's small scenes behind them one after the other, whose actors turn with the stick, START does nothing, and at the end the surface is there again,
// without a player. For a file that was finished before, START once shows how to skip them, and twice within two seconds ends them.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "by_keys.h"

#include <set>
#include <utility>

#include "game/engine/credits_scenes.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/surroundings.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/menus/stage.h"
#include "game/text/texts.h"
#include "game/world/animation_component.h"
#include "game/world/samus_model.h"
#include "upgrades/one_view.h"

namespace {

const char *const kSurface = "s110_surfaceb", *const kCredits = "s020_credits";

CreditsMode& credits() { return static_cast<CreditsMode&>(*g_game->find_mode(String("CREDITS"))); }
bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
bool is_level(const char* name) { return g_game->m_scenario == StringId(name) && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked; }
void push(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
void press_start(bool down) { push(SDL_SCANCODE_RETURN, down); }

struct DrawnMenus : gfx::Renderer {
    struct Told {
        bool clears = false;
        gfx::ScreenClear clear;
        gfx::DrawSettings settings;
        gfx::Draw draw;
    };
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({false, {}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({true, what, {}, {}}); }
};

// The level with what lies over it, and the lower screen.
void save_both(const std::string& name) {
    if (!pictures) return;
    DrawnMenus drawn;
    gfx::Renderer* const before = std::exchange(g_renderer, &drawn);
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop, kPassTouch}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength), touch = card->make_picture(kAcross, gfx::SettingsRenderer::kBottomLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture, touch);
        for (const bool below : {false, true}) renderer.clear({below, true, true, {0, 0, 0, 1}, 1});
        for (DrawnMenus::Told& one : drawn.told) {
            one.settings.changed = ~0u;
            one.clears ? renderer.clear(one.clear) : renderer.draw(one.settings, one.draw);
        }
    }
    for (const auto& [from, which] : {std::pair{picture, ""}, std::pair{touch, "_touch"}}) {
        gfx::Image out;
        if (!card->read(from, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + which + ".png")) check(false, "a picture is saved");
    }
}

// What is seen of the names from step to step.
struct Names {
    std::vector<std::u16string> seen;                // each as it comes in from below
    std::map<const CLabel*, float> were_at;
    bool in_step = true, apart = true, shadowed = true;
    int most = 0;
} names;

void look_at_names() {
    std::map<const CLabel*, float> now_at;
    std::vector<std::pair<float, float>> taken;      // from above to below
    std::multimap<float, const CLabel*> come;
    for (const CreditsMode::Line& line : credits().m_lines) {
        if (!line.m_text || !line.m_text->m_own.m_visible || line.m_text->m_text.empty()) continue;
        const Placement& own = line.m_text->m_own;
        const float above = own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y;
        if (above >= 1 || above + own.m_size.y <= 0) continue;
        now_at[line.m_text] = above;
        taken.emplace_back(above, above + own.m_size.y);
        const auto before = names.were_at.find(line.m_text);
        if (before == names.were_at.end()) come.emplace(above, line.m_text);
        else names.in_step &= std::fabs(before->second - above - 1 / 240.0f) < 1e-5f;
        const Placement& shadow = line.m_shadow->m_own;
        names.shadowed &= shadow.m_visible && line.m_shadow->m_text == line.m_text->m_text && std::fabs(shadow.place_of_edge(Edge::kOrigin, Edge::kOrigin).y - above - 1 / 120.0f) < 1e-5f;
    }
    for (const auto& [above, label] : come) names.seen.push_back(label->m_text);
    std::sort(taken.begin(), taken.end());
    for (size_t i = 1; i < taken.size(); ++i) names.apart &= taken[i].first > taken[i - 1].second;
    names.most = std::max(names.most, int(taken.size()));
    names.were_at = std::move(now_at);
}

// The names that the player's copy has, without those of which only the one for another language is shown.
std::vector<std::u16string> all_names() {
    std::vector<std::u16string> all;
    for (const auto& each : text::g_texts->credits())
        if (!each.after_end && each.text.find(u"Nintendo et Mercury Steam") == std::u16string::npos) all.push_back(each.text);
    return all;
}

// What is seen of the scenes from step to step.
struct Scenes {
    int32_t now = -1;
    int come = 0, turned = 0;
    size_t actors = 0;
    bool in_order = true, under_black = true, seen_well = true, only_theirs = true, as_said = true, framed = true, turn_back = true;
    bool clear = false, stick = false;
} scenes;

float off(const Matrix& a, const Matrix& b) {
    float most = 0;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column) most = std::max(most, std::fabs(a.rows[row][column] - b.rows[row][column]));
    return most;
}

const CModelUpdaterComponent* looks_of(const CEntity& entity) { return dynamic_cast<const CModelUpdaterComponent*>(entity.way(Way::kModelUpdater)); }

// Each actor has the model that the script says and does what it says; its cannon shows what is loaded.
bool is_as_said(const CreditsScenes::Actor& said, const CEntity& entity) {
    const auto* const many = dynamic_cast<const CMultiModelUpdaterComponent*>(looks_of(entity));
    if (!said.m_model.empty() && (!many || std::string(said.m_model.c_str()) != many->alias())) return false;
    const auto* const plays = dynamic_cast<const CAnimationComponent*>(entity.way(Way::kAnimation));
    const Action* const action = plays ? plays->action_in("FullBody") : nullptr;
    return said.m_action.empty() ? !action : action && action->name == said.m_action;
}

void look_at_scenes() {
    const CreditsScenes& all = credits().m_scenes;
    const int32_t number = credits().m_scene;
    const float cover = credits().m_cover->m_own.m_color.a;
    if (number < 0 || number >= all.count()) return;
    const CreditsScenes::Scene& scene = all.m_scenes[size_t(number)];
    if (number != scenes.now) {
        scenes.in_order &= number == scenes.now + 1;
        scenes.under_black &= cover >= 1;
        scenes.seen_well &= scenes.now < 0 || scenes.clear;
        scenes.now = number, scenes.clear = false, ++scenes.come;
        scenes.actors = all.m_made.size();
        bool right = all.m_shown.size() == scene.m_actors.size() && g_surroundings->m_name == scene.m_look;
        for (size_t i = 0; right && i < all.m_shown.size(); ++i) right = is_as_said(scene.m_actors[i], *all.m_shown[i]);
        if (!right) std::printf("  scene %d isn't as the script says\n", number);
        scenes.as_said &= right;
    }
    scenes.clear |= cover < 0.001f;
    for (const auto& [name, entity] : all.m_made) {
        const bool here = std::find(all.m_shown.begin(), all.m_shown.end(), entity) != all.m_shown.end();
        const CModelUpdaterComponent* const looks = looks_of(*entity);
        scenes.only_theirs &= !looks || !looks->m_held || (looks->is_enabled && looks->m_held->m_object.m_shown) == here;
        if (here) scenes.turn_back &= off(entity->place.m_matrix, all.m_turned) < 1e-6f;
    }
    const Vector3 eye = game_camera(game_entities())->m_camera->m_object.place();
    scenes.framed &= std::fabs(eye.x - scene.m_eye.x) + std::fabs(eye.y - scene.m_eye.y) + std::fabs(eye.z - scene.m_eye.z) < 0.01f;
    // In every other one the stick is pushed to the right for a while, and let go.
    const float seconds = credits().m_scene_seconds;
    const bool wants = number % 2 && seconds > 1 && seconds < 3;
    if (wants != scenes.stick) push(kRight, scenes.stick = wants);
    const float turned = off(all.m_turned, scale_matrix(1, 1, 1));
    if (number % 2 == 0 && turned > 0) scenes.turn_back = false;
    if (number % 2 && scene.m_most_aside > 0) {
        static int32_t last = -1;
        if (wants && seconds > 2.8f && turned > scene.m_most_aside / 2 && last != number) last = number, ++scenes.turned;
        if (seconds > 6 && turned > scene.m_most_aside / 5) scenes.turn_back = false;
    }
}

const CDisplayObject* skip_line() { return static_cast<const CDisplayObject*>(credits().m_skip_text.get()); }
size_t parts_over_view() { return g_one_view->parts({0, 0, 1920, 1080}).size(); }

const Part kParts[] = {
    {"to the surface", 900,
     [](uint32_t since) {
         if (since == 0) script::call("Game.LoadScenario", {"c10_samus", kSurface, "ST_SaveStation_004", "", 1.0f});
         return since > 100 && is_level(kSurface) && game_entities().m_player.get();
     }},
    {"the script asks for the credits", 60,
     [](uint32_t since) {
         if (since == 0) check(script::call("s110_surfaceb.LaunchCredits"), "the surface's script asks for the credits");
         if (!is_mode("CREDITS") || !is_level(kCredits)) return false;
         check(!game_entities().m_player.get() && !g_game->m_menu_of_play.get(), "nobody plays in them, and there is no HUD");
         return true;
     }},
    {"the names", 60000,
     [](uint32_t since) {
         if (!is_mode("CREDITS")) {
             check(is_mode("INGAME"), "they end by themselves");
             const auto all = all_names();
             std::printf("  %zu names in %u steps, %zu came in, at most %d at a time\n", all.size(), since, names.seen.size(), names.most);
             check(all.size() > 100 && names.seen == all, "each name of the copy went by once, in the copy's order");
             check(names.in_step, "each goes up by a pixel in every step");
             check(names.apart, "none lies over another");
             check(names.shadowed, "each has its shadow under it");
             std::printf("  %d scenes with %zu actors, in %d of them they were turned\n", scenes.come, scenes.actors, scenes.turned);
             check(scenes.come == 13 && scenes.in_order, "the script's 13 scenes came one after the other");
             check(scenes.under_black && scenes.seen_well, "each comes under black, which goes and comes again");
             check(scenes.as_said, "each with the lights and the actors that the script says, their models and what they do");
             check(scenes.only_theirs, "and no other actor is seen");
             check(scenes.framed, "the camera stands where the scene's file has it");
             check(scenes.turned == 6 && scenes.turn_back, "the actors turn with the stick, and back as it is let go");
             return true;
         }
         if (since % 200 == 150) press_start(true);
         if (since % 200 == 152) press_start(false);
         if (skip_line() && credits().m_shows_skip) check(false, "START shows nothing"), credits().m_shows_skip = false;
         if (credits().m_seconds_left < 0) look_at_names();
         look_at_scenes();
         if (const int32_t its = credits().m_scene; its >= 0 && its < credits().m_scenes.count()) {
             const float part = credits().m_scene_seconds / credits().m_scenes.seconds_of(its);
             static int saved = -1;
             if (saved / 2 != its) saved = its * 2 - 1 > saved ? its * 2 - 1 : saved;
             if (part > (saved % 2 ? 0.2f : 0.7f) && saved < its * 2 + 1) ++saved, save_both("scene_" + std::to_string(10 + its) + (saved % 2 ? "b" : "a"));   // of each scene two
         }
         if (since == 150 || since == 7000) save_both("names_" + std::to_string(100000 + since));
         return false;
     }},
    {"the surface again", 900,
     [](uint32_t since) {
         if (since < 60 || !is_level(kSurface)) return false;
         check(credits().m_scenes.m_made.empty() && credits().m_scenes.m_shown.empty() && !game_entities().find(StringId("samuscredits"), EntityLists::kAsScripts), "the scenes' actors are gone");
         check(!game_entities().m_player.get() && !credits().m_cover && !credits().m_lines[0].m_text && !skip_line(), "the surface is there again, without a player, and nothing is left of the credits");
         save_both("after");
         return true;
     }},
    {"once more, for a file that was finished before", 120,
     [](uint32_t since) {
         if (since == 0) g_game->m_was_finished_before = true, script::call("s110_surfaceb.LaunchCredits");
         return is_mode("CREDITS") && is_level(kCredits) && credits().m_seconds > 2;
     }},
    {"START too early", 60,
     [](uint32_t since) {
         press_start(since == 0);
         if (credits().m_seconds < 3.5f) return false;
         check(!credits().m_shows_skip && parts_over_view() == 0, "within the first three seconds START does nothing");
         return true;
     }},
    {"START once", 200,
     [](uint32_t since) {
         press_start(since == 0);
         if (since == 30) {
             check(skip_line()->m_own.m_enabled && skip_line()->m_own.m_color.a >= 1 && parts_over_view() == 1, "START shows the line about it, over the view");
             save_both("skip");
         }
         if (since < 40 || credits().m_shows_skip || skip_line()->m_own.m_enabled) return false;
         check(since > 60 && since < 120 && parts_over_view() == 0 && credits().m_seconds_left < 0, "which goes again after two seconds, and the names go on");
         return true;
     }},
    {"START twice", 400,
     [](uint32_t since) {
         press_start(since == 0 || since == 20);
         if (since == 30) check(credits().m_seconds_left > 0 && g_game->m_first_fade.m_is_out, "START twice ends them, and the view goes dark");
         if (!is_mode("INGAME") || !is_level(kSurface)) return false;
         check(since < 120, "two seconds later the surface is there");
         return true;
     }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s100_area10"), String("ST_Queen_001_Checkpoint"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    if (frame < kPut || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&press);  // of the first Metroid's
    return play(16000, 21);
}
