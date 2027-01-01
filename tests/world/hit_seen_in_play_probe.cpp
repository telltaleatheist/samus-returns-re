// The game itself, without a window, in the first level: what the HUD shows as Samus is hurt. A hornoad jumps at her: her energy's number and her tanks turn red, shake, and are as before half a second later; the
// light that the code makes red with them has nothing in it. Then she stands in the poison, which takes some every half second: each time they turn red anew, and neither shakes. With MSR_PICTURES, a folder, each step of both is
// saved there, in the wide view; that asks the graphics card. The dump is MSR_DUMP's.
#include "by_keys.h"

#include "game/graphics/beside_view.h"
#include "game/menus/hud.h"
#include "game/menus/ingame_menu.h"
#include "upgrades/one_view.h"

namespace {

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
CDisplayObject& shown(const char* name) { return *menu().m_composition.get()->find(String((std::string("UpperComposition.StatusComposition.") + name).c_str())); }

// The view with what lies over it, as the game's window puts them together.
void save_view(const std::string& name) {
    if (!pictures) return;
    constexpr int kTimes = 3;
    const int beside = std::exchange(g_points_beside, kWideBeside);
    keeper.told.clear();
    keeper.for_picture = true;
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop, kPassTouch}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before, keeper.for_picture = false, g_points_beside = beside;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture view = card->make_picture(kAcross, kLength + 2 * kWideBeside), touch = card->make_picture(kAcross * kTimes, gfx::SettingsRenderer::kBottomLength * kTimes);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(view, touch);
        renderer.see_through_touch(true);
        renderer.clear({false, true, true, {0, 0, 0, 1}, 1}), renderer.clear({true, true, true, {0, 0, 0, 0}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
            } else if (one.copy) {
                if (!renderer.copy_picture(*one.copy)) check(false, "a picture is copied");
            } else {
                one.settings.changed = ~0u;
                renderer.draw(one.settings, one.draw);
            }
        }
    }
    gfx::Image whole, parts;
    if (!card->read(view, &whole) || !card->read(touch, &parts)) return check(false, "the pictures are read");
    whole = whole.upright(), parts = parts.upright();
    gfx::Image out{whole.width * kTimes, whole.height * kTimes, {}};
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x) out.rgba.insert(out.rgba.end(), &whole.rgba[size_t((y / kTimes * whole.width + x / kTimes) * 4)], &whole.rgba[size_t((y / kTimes * whole.width + x / kTimes) * 4)] + 4);
    for (const TouchPart& each : g_one_view->parts({0, 0, out.width, out.height}))
        for (int y = 0; y < each.to.height; ++y)
            for (int x = 0; x < each.to.width; ++x) {
                const uint8_t* const from = &parts.rgba[size_t(((each.part.y * kTimes + y * each.part.height * kTimes / each.to.height) * parts.width + each.part.x * kTimes + x * each.part.width * kTimes / each.to.width) * 4)];
                uint8_t* const to = &out.rgba[size_t(((each.to.y + y) * out.width + each.to.x + x) * 4)];
                for (int i = 0; i < 3; ++i) to[i] = uint8_t(std::min(255, from[i] + to[i] * (255 - from[3]) / 255));
            }
    if (!out.save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

// What is seen of a hit in this step.
struct Seen {
    game::Color number, tanks, light;
    Vector2 at;                                      // the number
    bool is_lit = false;
};
Seen seen() {
    const CDisplayObject &number = shown("EnergyCounter"), &light = shown("UpperScreenHighlight");
    return {number.m_own.m_color, shown("EnergyTanksContainerComposition").m_own.m_color, light.m_own.m_color, number.m_own.m_position, light.m_own.m_enabled};
}
bool is_white(const game::Color& c) { return c.r == 1 && c.g == 1 && c.b == 1; }
bool is_dark(const game::Color& c) { return c.r == 0 && c.g == 0 && c.b == 0; }
bool is_same(const game::Color& a, const game::Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
bool is_redder(const game::Color& a, const game::Color& b) { return a.r > b.r && a.g < b.g; }

void say(uint32_t since, const Seen& now) {
    std::printf("  %u: energy %.2f, number %.3f %.3f %.3f at %.4f %.4f, light %d %.3f %.3f\n", since, double(energy()), double(now.number.r), double(now.number.g), double(now.number.b), double(now.at.x), double(now.at.y),
                now.is_lit, double(now.light.r), double(now.light.g));
}

const Part kParts[] = {
    {"a creature", 400, [](uint32_t since) {
        constexpr uint32_t kCounted = 120;
        static float before = 0;
        static uint32_t hit_at = 0, over = 0;
        static Seen rest, last;
        static bool fades = true, shakes = false, dims = true;
        press({});
        if (since == 0) life_of(her())->m_most = 299, script::call("Game.SetItemAmount", {"Samus", "ITEM_MAX_LIFE", 299.0f}), life_of(her())->set_life(250, false), g_game->m_life_listeners.tell();
        if (since == 0) stands_at(her(), -750, 2100);                          // it is awake only once it was in the picture
        if (since == 10) stands_at(her(), -1234, 2100);                        // past the end of its path, until her energy is counted
        if (since < kCounted) return false;
        CEntity* hornoad = nullptr;
        for (const CSpawnGroupComponent* const group : groups())
            for (const CSpawnPointComponent* const each : group->m_points)
                if (CEntity* const one = each->m_last.get(); one && each->entity->name == StringId("Hornoad_003")) hornoad = one;
        if (since == kCounted) {
            save_view("rest");
            check(hornoad, "there is a hornoad");
            if (hornoad) stands_at(her(), hornoad->place.place().x - 400, hornoad->place.place().y + 60);
            before = energy(), rest = seen();
            check(is_white(rest.number) && is_white(rest.tanks) && is_dark(rest.light), "at rest her energy is white, and the light is black");
            return false;
        }
        const Seen now = seen();
        if (!hit_at) {
            if (!(energy() < before)) return false;
            hit_at = since;
            check(is_redder(now.number, {2, 0.6f, 0.6f, 1}) && is_same(now.number, now.tanks) && now.light.r > 0.7f, "as it hurts her, the number and the tanks are red, and so is what the light would be");
        } else if (!over) {
            fades &= is_redder(last.number, now.number) && is_same(now.number, now.tanks), dims &= now.light.r < last.light.r;
            shakes |= now.at.x != rest.at.x || now.at.y != rest.at.y;
            if (is_white(now.number)) over = since;
        }
        last = now;
        say(since - hit_at, now);
        save_view("hit_" + std::to_string(100 + since - hit_at));
        if (since < hit_at + 18) return false;
        check(over >= hit_at + 14 && over <= hit_at + 16 && fades && dims, "both fade for half a second");
        check(shakes && now.at.x == rest.at.x && now.at.y == rest.at.y && is_dark(now.light), "the number shakes meanwhile, and is at its place again");
        return true;
    }},
    {"the poison", 300, [](uint32_t since) {
        static float before = 0;
        static std::vector<uint32_t> hits;
        static Seen rest;
        static bool red_each_time = true, stays = true, dark = true;
        press({});
        if (since == 0) return stands_at(her(), 7600, -5600), false;
        if (since == 1) before = energy(), rest = seen();
        const Seen now = seen();
        if (energy() < before) hits.push_back(since), red_each_time &= is_redder(now.number, {2, 0.6f, 0.6f, 1}) && is_same(now.number, now.tanks);
        before = energy();
        stays &= now.at.x == rest.at.x && now.at.y == rest.at.y, dark &= is_dark(now.light);
        if (hits.empty()) return false;
        say(since - hits[0], now);
        save_view("poison_" + std::to_string(100 + since - hits[0]));
        if (hits.size() < 4) return false;
        check(hits[1] - hits[0] >= 15 && hits[1] - hits[0] <= 17 && hits[2] - hits[1] == hits[3] - hits[2], "the poison takes some every half second");
        check(red_each_time && stays && dark, "her energy turns red each time, without shaking and without the light");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(900, 8);
}
