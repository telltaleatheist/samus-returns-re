// The game itself, without a window: Samus in a level, with keys that are drawn from a fixed row of numbers. `wide_view_probe <level> <points>`: that many more points of the world are drawn at each side (beside_view.h).
// After each step it says what the state of the game is, as one number for each part of it; what was drawn comes last. wide_view.py runs it with either view and holds the lines against each other. The dump is MSR_DUMP's.
#include "by_keys.h"

#include <bit>

#include "crt/random.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/flat_items.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/scene.h"
#include "game/world/animation_component.h"
#include "game/world/fx_component.h"

namespace { uint64_t now_ns = 0; }
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

constexpr uint32_t kSteps = 3000, kFade = 900;
const char* level_name = "";
uint64_t draws = 0, beside = 0, fades = 0, short_fades = 0;

bool is_fade(const gfx::DrawSettings& settings) { return !settings.touch_screen && settings.textures[0].texels == g_game->m_first_fade.m_rectangle->m_shape->m_picture->m_texture->m_texels; }

struct Number {
    uint64_t is = 0xCBF29CE484222325;
    void take(uint32_t x) { is = (is ^ x) * 0x100000001B3; }
    void take(int32_t x) { take(uint32_t(x)); }
    void take(float x) { take(std::bit_cast<uint32_t>(x)); }
    void take(bool x) { take(uint32_t(x)); }
    void take(const Vector3& v) { take(v.x), take(v.y), take(v.z); }
};

void take(Number& to, CEntity& one) {
    to.take(one.name.hash()), to.take(one.place.place()), to.take(one.place.angles());
    for (const bool each : {bool(one.on), bool(one.is_going), bool(one.sleeps), bool(one.steps_always), one.is_out_of_view()}) to.take(each);
    to.take(uint32_t(one.steps_taken)), to.take(uint32_t(one.steps_out_of_view)), to.take(one.owed);
    if (const CLifeComponent* const life = life_of(one)) to.take(life->life());
    if (const CAnimationComponent* const its = animation_of(one); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated) to.take(node->m_runs), to.take(node->m_playing.m28 ? node->m_playing.m28->name.hash() : 0);
    if (const auto* const ai = dynamic_cast<const CAIComponent*>(one.way(Way::kAI))) to.take(ai->m_on_screen_for), to.take(ai->m_off_screen_for);
}

void say_state(uint32_t frame) {
    Number things, scene, camera;
    const EntityLists& lists = game_entities();
    if (const auto* const level = static_cast<const Scenario*>(lists.m_scenario))
        for (const EntityHandle& each : level->m_actors)
            if (CEntity* const one = each.get()) take(things, *one);
    for (CEntity* const one : lists.m_stepped.m_entities) take(things, *one);
    for (const List<CEntity*>& group : lists.m_enemy_groups) things.take(group.size());
    const ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    if (world.m_layer) {
        uint32_t count = 0;
        PassObject* const* const all = world.m_layer->m_objects->all(&count);
        scene.take(count);
        for (uint32_t i = 0; i < count; ++i) {
            PassObject& one = *all[i];
            scene.take(one.m_seen), scene.take(one.m_on), scene.take(one.m_shown), scene.take(int32_t(one.m_bounds.m_hid_by)), scene.take(one.m_bounds.m_center);
            const DrawnItem* const item = one.item();
            if (item->m_kind != kModelItem || !item->m_part) continue;
            const auto& model = *reinterpret_cast<const DrawnModel*>(item->m_holder);
            scene.take(model.m_shown), scene.take(model.m_settled), scene.take(model.m_seen_in_step);
            beside += !one.m_seen && !one.m_left_out && one.m_can_be_unseen && !one.m_bounds.m_has_none && g_points_beside && is_seen_beside(one.m_bounds, *world.m_camera->m_view);
        }
    }
    if (world.m_camera) camera.take(world.m_camera->m_view->m_eye), camera.take(world.m_camera->m_view->m_target), camera.take(world.m_camera->m_view->m_field);
    const uint32_t random = uint32_t(crt::random());         // of the one row that all of the game draws from; every word of it comes up in 55 steps
    std::printf("%u things %016llx scene %016llx camera %016llx random %u\n", frame, (unsigned long long)things.is, (unsigned long long)scene.is, (unsigned long long)camera.is, random);
}

std::vector<Told> drawn_with(int32_t points) {
    keeper.told.clear();
    g_points_beside = points;
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
    return std::move(keeper.told);
}

// What the 3DS's view has is drawn in the wider one too, in the same order, and its projection's row along the screen's long side is smaller by as much as the viewport is longer: all of it stays as many points from the middle.
void compare_drawing() {
    const int32_t points = g_points_beside;
    const std::vector<Told> narrow = drawn_with(0), wide = drawn_with(points);
    const auto is_same = [&](const Told& one, const Told& other) {
        const gfx::DrawSettings &a = one.settings, &b = other.settings;
        if (one.draw.indices != other.draw.indices || one.draw.count != other.draw.count || a.viewport.height != 400 || b.viewport.height != uint32_t(400 + 2 * points)) return false;
        if (a.viewport.y || b.viewport.y || a.viewport.x != b.viewport.x || a.viewport.width != b.viewport.width) return false;
        for (int row = 0; row < 4; ++row)
            for (int n = 0; n < 4; ++n) {
                const float from = a.numbers.rows[row][n], to = b.numbers.rows[row][n];
                if (row == 1 ? std::fabs(to * float(400 + 2 * points) / 400.0f - from) > 1e-5f * std::fabs(from) : to != from) return false;
            }
        return true;
    };
    size_t at = 0;
    for (const Told& each : wide)
        if (at < narrow.size() && is_same(narrow[at], each)) ++at;
    if (narrow.empty() || at != narrow.size()) check(false, "what the 3DS shows is at the same place in the wider view, " + std::to_string(at) + " of " + std::to_string(narrow.size()));
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(level_name), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    g_renderer = &keeper;
    for (const Told& each : keeper.told)
        if (!each.settings.touch_screen) {
            ++draws;
            if (is_fade(each.settings)) ++fades, short_fades += each.settings.viewport.y != 0 || each.settings.viewport.height != uint32_t(kTopLength + 2 * g_points_beside);
        }
    keeper.told.clear();
    say_state(frame);

    if (g_points_beside && frame % 500 == 0) compare_drawing();
    static const float black[3] = {};
    if (frame == kFade) g_game->m_first_fade.fade_out(0.5f, 1.0f, black, false);
    if (frame == kFade + 40) g_game->m_first_fade.fade_in(0.0f, 0.5f, 1.0f, black);

    static std::minstd_rand drawn(7);
    static std::vector<SDL_Scancode> keys;
    static uint32_t until = 0;
    const auto one_of = [](uint32_t n) { return uint32_t(drawn() / 16) % n; };
    if (frame >= until) {
        keys = {one_of(4) ? kRight : kLeft};
        if (one_of(2)) keys.push_back(kFires);
        if (one_of(5) == 0) keys.push_back(kUp);
        if (one_of(8) == 0) keys.push_back(kDown);
        if (one_of(8) == 0) keys.push_back(kStrikes);
        if (one_of(2)) keys.push_back(kJumps);
        until = frame + 6 + one_of(34);
    }
    press(keys);
    if (CLifeComponent* const life = life_of(her()); life && frame % 60 == 0) life->set_life(99, true);
}

}  // namespace

int main(int count, char** arguments) {
    if (count != 3) return 2;
    level_name = arguments[1], g_points_beside = std::atoi(arguments[2]);
    const int bad = play(kPut + kSteps, 1);
    std::printf("drawn: %llu, models only at the sides %llu, fades %llu, not over all of the view %llu\n", (unsigned long long)draws, (unsigned long long)beside, (unsigned long long)fades, (unsigned long long)short_fades);
    return bad;
}
