// The game itself, without a window, with the credits of its end: the script of the surface asks for them, all the names go by from below to above in their order, with the script's small scenes behind them one after the other, whose actors turn with the stick, START does nothing. In the last scene
// Samus runs, her time comes letter by letter, she is seen as she earned it, and a button brings back the surface, without a player. For a file that was finished before, START once shows how to skip the names, and twice within two seconds goes to the picture; so each of the nine is seen.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "by_keys.h"

#include <set>
#include <utility>

#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/credits_scenes.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/surroundings.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/menus/stage.h"
#include "game/text/texts.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_actions.h"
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

// What is seen of Samus at the end, for one picture after the other.
struct Ending {
    std::vector<std::string> did;                    // the actions, in their order
    std::vector<std::string> filmed;
    int32_t letters = 0;
    bool one_by_one = true, camera_moves = false, alone = true;
    std::map<int, uint32_t> since;                   // each of its steps
    Vector3 eye;
} ending;

void look_at_ending(uint32_t since) {
    const CreditsMode& mode = credits();
    if (!mode.m_picture_step) return;
    ending.since.emplace(mode.m_picture_step, since);
    const CEntity* const samus = mode.m_scenes.m_alone;
    if (!samus) return;
    const auto* const plays = dynamic_cast<const CAnimationComponent*>(samus->way(Way::kAnimation));
    const Action* const action = plays ? plays->action_in("FullBody") : nullptr;
    if (action && (ending.did.empty() || ending.did.back() != action->name.c_str())) ending.did.push_back(action->name.c_str());
    const CCameraComponent& camera = *game_camera(game_entities());
    for (const auto* const each : camera.m_controllers)
        if (const auto* const film = dynamic_cast<const CAnimatedCameraCtrl*>(each); film && !film->m_file.empty())
            if (const std::string file = film->m_file.c_str(); ending.filmed.empty() || ending.filmed.back() != file) ending.filmed.push_back(file);
    const Vector3 eye = camera.m_camera->m_object.place();
    ending.camera_moves |= ending.since.size() > 1 && std::fabs(eye.x - ending.eye.x) + std::fabs(eye.y - ending.eye.y) + std::fabs(eye.z - ending.eye.z) > 0.01f;
    ending.eye = eye;
    ending.one_by_one &= mode.m_letters == ending.letters || mode.m_letters == ending.letters + 1;
    ending.letters = mode.m_letters;
    for (const auto& [name, entity] : mode.m_scenes.m_made)
        if (const CModelUpdaterComponent* const looks = looks_of(*entity); looks && looks->m_held && looks->is_enabled) ending.alone &= looks->m_held->m_object.m_shown == (entity == samus);
}

bool part_is_shown(const CModelUpdaterComponent& looks, const char* name) {
    const auto& model = *looks.m_held->m_object.m_item->model();
    for (const ObjectMeshId& each : model.m_ids)
        if (each.m_name == StringId(name)) return each.m_shown;
    return false;
}

// Three modes with three times each: the model's name in the actor's file, and whether it has a helmet to take off.
struct Picture {
    const char* mode;
    const char* action;
    const char* model;
    int time;                                        // 0 a slow one, 1 without the helmet, 2 in the Zero Suit
};
const Picture kPictures[] = {
    {"", "rewardnormal01", "Gravity", 0}, {"", "rewardnormal02", "Gravity", 1}, {"", "rewardnormal03", "Zero", 2},
    {"HARD", "rewardhard01", "Justin", 0}, {"HARD", "rewardhard02", "Justin", 1}, {"HARD", "rewardhard03", "JustinBailey", 2},
    {"FUSION", "rewardfusion01", "Fusion", 0}, {"FUSION", "rewardfusion02", "Fusion", 1}, {"FUSION", "rewardfusion03", "Fusion", 2},
};

uint32_t unlocked() {
    uint32_t all = 0;
    g_game->m_profile_board.get_bits(StringId("SETTINGS").hash(), StringId("SuitsUnlocked"), &all);
    return all;
}

// All of what is right for that picture once "see you next mission" is there.
bool is_picture(size_t number, float time) {
    const Picture& wanted = kPictures[number];
    const CreditsMode& mode = credits();
    const std::string action = wanted.action;
    const auto* const looks = dynamic_cast<const CMultiModelUpdaterComponent*>(looks_of(*mode.m_scenes.m_alone));
    bool right = true;
    const auto is = [&right, number](bool it, const char* what) {
        if (!it) std::printf("  picture %zu: not right: %s\n", number, what);
        right &= it;
    };
    is(ending.did == std::vector<std::string>{"creditsruninit", "creditsrun", "creditsrunend", action + "init", action + "loop"}, "what she does");
    const std::string runs = "actors/characters/samuscredits/cameras/creditsrun";
    is(ending.filmed == std::vector<std::string>{runs + "init.bccam", runs + ".bccam", runs + "end.bccam", "actors/characters/samusrewards/cameras/" + action + ".bccam"}, "what films her");
    is(ending.camera_moves, "the camera goes with her");
    is(ending.alone, "she is alone");
    is(ending.one_by_one && ending.letters == mode.m_clear_time->m_glyphs + 1 && ending.letters > 5, "the letters come one by one");
    is(looks && std::string(looks->alias()) == wanted.model, "her model");
    if (looks && wanted.time < 2) is(part_is_shown(*looks, "C01_BodyHelmet_Ch") == (wanted.time == 0) && part_is_shown(*looks, "C01_Head_Ch") == (wanted.time == 1), "her helmet");
    char text[32];
    const int whole = int(time);
    std::snprintf(text, sizeof text, "%d:%02d:%02d", whole / 3600, whole / 60 % 60, whole % 60);
    std::string shown;
    for (const char16_t c : mode.m_time_text->m_text) shown += char(c);
    is(mode.m_time_text->m_own.m_visible && shown == text, "her time");
    is(unlocked() >> number & 1, "it is kept for the gallery");
    is(mode.m_see_you->m_own.m_visible && mode.m_see_you->m_own.m_color.a >= 1, "the last line");
    return right;
}

bool names_are_hidden() {
    for (const CreditsMode::Line& line : credits().m_lines)
        if (line.m_text && line.m_text->m_own.m_visible) return false;
    return true;
}

float asked_time = 0;
void save_ending(const char* which) {
    if (credits().m_picture < 9) save_both("ending_" + std::to_string(credits().m_picture) + which);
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
         if (!is_mode("CREDITS")) return check(false, "Samus comes at their end"), true;
         if (credits().m_picture_step) {
             check(credits().m_names_are_over && credits().m_cover->m_own.m_color.a < 0.001f, "the last scene is seen once the names are over");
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
    {"Samus runs, and is seen as she earned it", 3000,
     [](uint32_t since) {
         look_at_ending(since);
         press_start(since % 100 == 50 && credits().m_picture_step < 5);
         if (credits().m_picture_step < 5 || since < ending.since[5] + 60) return false;
         check(is_picture(2, credits().m_time) && unlocked() == 1u << 2, "for a short game of the normal mode it is the one in the Zero Suit, with the time, and no other is kept");
         return true;
     }},
    {"a button", 200,
     [](uint32_t since) {
         push(kJumps, since == 0);
         if (is_mode("CREDITS")) return false;
         check(is_mode("INGAME") && since > 55 && since < 70, "any button ends it, two seconds later");
         return true;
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
         if (since == 30) check(credits().m_goes_to_picture && credits().m_seconds_left < 0 && g_game->m_first_fade.m_is_out, "START twice passes over the names, and the view goes dark");
         if (!credits().m_picture_step) return false;
         check(credits().m_names_are_over && credits().m_scene == credits().m_scenes.count() - 1 && names_are_hidden(), "Samus runs there without the names");
         return true;
     }},
    {"each of the nine pictures", 60000,
     [](uint32_t) {
         static size_t number = 0;
         static uint32_t steps = 0;
         static bool asked = true, right = true;     // the first is the one just come to
         const CTunableCredits& settings = CTunableCredits::s_tunable;
         ++steps;
         if (!asked) {
             if (!is_mode("INGAME") || !is_level(kSurface)) return false;
             const Picture& wanted = kPictures[number - 1];
             asked_time = wanted.time == 0 ? settings.no_shield_suit_time + 4000 : wanted.time == 1 ? settings.no_shield_suit_time - 1 : settings.zero_suit_time - 1;
             script::call("Game.ShowEndGameCredits", {true, asked_time, wanted.mode});
             ending = {}, asked = true, steps = 0;
             return false;
         }
         if (!is_mode("CREDITS") || !is_level(kCredits)) return false;
         const float at = credits().m_seconds;
         press_start(at > 3.2f && at < 4 && !credits().m_goes_to_picture && !credits().m_picture_step && steps % 10 < 2);
         look_at_ending(steps);
         const int32_t now = credits().m_picture_step;
         if (number && now) {
             if (now == 1 && credits().m_letters == 10) save_ending("_a");
             if (now == 2 && steps == ending.since[2] + 10) save_ending("_b");
         }
         if (now < 5 || steps < ending.since[5] + 60) return false;
         if (number) {
             right &= is_picture(number - 1, asked_time);
             save_ending("_c");
         }
         static uint32_t pressed = 0;
         push(kJumps, pressed++ % 2 == 0);
         if (credits().m_shows_picture) return false;
         push(kJumps, false);
         asked = false;
         if (++number <= std::size(kPictures)) return false;
         check(right && unlocked() == 0x1FF, "each by its mode and its time, and all are kept for the gallery");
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
    return play(40000, 24);
}
