// The game itself, without a window, with the credits of its end: the script of the surface asks for them, all the names go by from below to above in their order, START does nothing, and at the end the surface is there again,
// without a player. For a file that was finished before, START once shows how to skip them, and twice within two seconds ends them.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "by_keys.h"

#include <set>
#include <utility>

#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/menus/stage.h"
#include "game/text/texts.h"
#include "upgrades/one_view.h"

namespace {

const char *const kSurface = "s110_surfaceb", *const kCredits = "s020_credits";

CreditsMode& credits() { return static_cast<CreditsMode&>(*g_game->find_mode(String("CREDITS"))); }
bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
bool is_level(const char* name) { return g_game->m_scenario == StringId(name) && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked; }
void press_start(bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = SDL_SCANCODE_RETURN, event.key.down = down;
    keyboard->handle_event(event);
}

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
    bool in_step = true, apart = true, black_behind = true, shadowed = true;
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
    names.black_behind &= !credits().m_cover || credits().m_cover->m_own.m_color.a >= 1;
    names.were_at = std::move(now_at);
}

// The names that the player's copy has, without those of which only the one for another language is shown.
std::vector<std::u16string> all_names() {
    std::vector<std::u16string> all;
    for (const auto& each : text::g_texts->credits())
        if (!each.after_end && each.text.find(u"Nintendo et Mercury Steam") == std::u16string::npos) all.push_back(each.text);
    return all;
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
             check(names.black_behind, "on black");
             return true;
         }
         if (since % 200 == 150) press_start(true);
         if (since % 200 == 152) press_start(false);
         if (skip_line() && credits().m_shows_skip) check(false, "START shows nothing"), credits().m_shows_skip = false;
         if (credits().m_seconds_left < 0) look_at_names();
         if (since < 2400 ? since % 400 == 100 : since % 6000 == 0) save_both("names_" + std::to_string(100000 + since));
         return false;
     }},
    {"the surface again", 900,
     [](uint32_t since) {
         if (since < 60 || !is_level(kSurface)) return false;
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
    return play(16000, 15);
}
