// The game itself, without a window: the cutscenes that need nothing but Samus, a camera and what is there anyway. Each begins by its level's own script, plays from its beginning to its end, and leaves things as they were: she stands
// where her actor ended, is seen and can be moved, has the energy and the missiles that she had, and the level's camera has her again. Where they end was worked out as in scene_ends_in_play_probe.cpp.
#include "used_in_play.h"

#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/effect_in_pass.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/math/matrix.h"
#include "game/world/callbacks_component.h"
#include "game/world/cutscene.h"

namespace {

struct Scene {
    const char *level, *name, *function;             // of the level's script
    float x, y;                                      // of her middle joint at the end
    uint32_t frames;                                 // of all its takes
    uint32_t actor_from;                             // until then she is seen herself; from the tag "Cutscene Actor" of the actor's action
    uint32_t back;                                   // steps in which the camera comes back, and a few more
    float side;                                      // where there is room to walk to
};
constexpr Scene kScenes[] = {
    {"s000_surface", "the first Chozo statue", "LaunchFirstTimeChozoStatuePresentation", 9782.9f, -3990.2f, 395, 0, 65, -1},
    {"s000_surface", "the statue after it", "LaunchFirstTimeBestowalStatuePresentation", 1022.5f, -5090.3f, 360, 30, 65, 1},
    {"s000_surface", "the first Teleport Station", "LaunchIntroTeleporterCutscene", 8022.2f, -8083.2f, 400, 130, 50, 1},
    {"s028_area2c", "the view of Area 2", "LaunchAreaPresentation", 18810.2f, -4389.9f, 270, 0, 35, -1},
    {"s030_area3", "the view of Area 3", "LaunchAreaPresentation", -20191.6f, 3003.4f, 280, 0, 65, 1},
    {"s050_area5", "the broken Chozo statue", "LaunchFirstTimeBrokenChozoStatuePresentation", -1559.4f, -3390.2f, 425, 0, 65, -1},
};

bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }
CEntity* actor() {
    const Take& take = g_cutscenes.take();
    return take.has_cast() ? take.m_actors.front().m_plays->m_entity : nullptr;
}
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
bool camera_plays() { const auto* const first = game_camera(game_entities())->first(); return !first || first->m_name == StringId("ANIMATED"); }

// What an actor's animation can set off, by the actor of the scene that plays: hiding and showing by name (81, 80), a script (79) and a picture that goes to a color (56). It comes back at once (57).
void try_events() {
    CEntity& its = *actor();
    auto& tells = *static_cast<CCallbacksComponent*>(its.way(Way::kCallbacks));
    CAnimatedNode& node = *animation_of(its)->m_tree->m_animated[0];
    const auto happens = [&](int16_t kind, std::initializer_list<std::pair<const char*, const char*>> texts, std::initializer_list<std::pair<const char*, float>> numbers = {}) {
        NamedValues with;
        for (const auto& [name, text] : texts) with.set(StringId(name), text);
        for (const auto& [name, number] : numbers) with.set(StringId(name), number);
        tells.happened(kind, &with, node);
    };
    const auto after = [&](int16_t kind, const char* name) { happens(kind, {{"Actor Name Like", name}}); return is_seen(its); };
    check(after(81, "nobody") && after(81, "CUTSCENE") && !after(81, "samus") && !after(80, "CUTSCENE") && after(80, "samu"), "an actor is hidden and shown by a part of its name, but not by what follows the first _");
    check(!after(81, "") && after(80, ""), "and without a name it is the one whose animation it is");
    lua_State* const L = lua::g_state;
    const bool made = !luaL_loadstring(L, "TestTold = {n = 0, Tell = function() TestTold.n = TestTold.n + 1 end}") && !lua_pcall(L, 0, 0, 0);
    happens(79, {{"LUA Function", "TestTold.Tell"}});
    const bool told = made && !luaL_loadstring(L, "assert(TestTold.n == 1) TestTold = nil") && !lua_pcall(L, 0, 0, 0);
    check(told, "a script's function is called, once");
    const ScreenFade& fade = g_game->m_first_fade;
    happens(56, {}, {{"Time", 0.5f}, {"R", 1.0f}, {"G", 0.5f}});
    check(fade.m_is_out && fade.m_rectangle->m_to.r == 1 && fade.m_rectangle->m_to.g == 0.5f && fade.m_rectangle->m_to.b == 0, "the picture goes to a color");
    happens(57, {}, {{"Time", 0.0f}});
}

template <size_t kWhich> bool scene(uint32_t since) {
    constexpr Scene its = kScenes[kWhich];
    const std::string name = its.name;
    static uint32_t came = 0, began = 0, over = 0, seen_wrong = 0, darkest_at = 0;
    static float energy = 0, missiles = 0, from = 0, played = 0;
    static bool counts = false;                       // it can't be skipped
    if (!came) {
        if (!since && !is_in(its.level)) g_game->ask_for_scenario(String("c10_samus"), String(its.level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 5 || !is_in(its.level)) return false;
        came = since;
        put({its.x, its.y + 60, 0});
        // Its poison is there until the seal is full. A player meets the Station only after that.
        if (CEntity* const pool = one_called("LE_HazarousPool")) pool->turn(false);
        return false;
    }
    if (!began) {
        if (since < came + 110) return false;
        energy = life().m_life, missiles = has("ITEM_WEAPON_MISSILE_CURRENT");
        check(script::call((std::string("CurrentScenario.") + its.function).c_str()) && g_cutscenes.plays() && actor(), name + ": it begins, and has its cast");
        began = since, played = g_game->m_time_played, counts = !g_cutscenes.take().m_can_be_skipped;
        return !actor();
    }
    const uint32_t now = since - began;
    if (!over && g_cutscenes.plays()) {
        const bool acts = now >= its.actor_from;
        if (now == 1) std::printf("  %s: her actor from %d\n", its.name, g_cutscenes.take().m_actors.front().m_from);
        if (actor() && now != its.actor_from) seen_wrong += is_seen(who()) == acts || is_seen(*actor()) != acts;
        if (kWhich == 0 && now == 60) try_events();
        const FadeRectangle& dark = *g_game->m_first_fade.m_rectangle;
        if (dark.m_shown && dark.m_is_fading && now < 60) darkest_at = now;
        return false;
    }
    if (!over) {
        over = since;
        const float went = g_game->m_time_played - played;
        std::printf("  %s: the time played went on by %.2f seconds\n", its.name, double(went));
        check(counts ? went > float(now) / 30 - 1 && went < float(now) / 30 + 1 : went < 0.1f, name + (counts ? ": it can't be skipped, and the time played goes on" : ": it can be skipped, and the time played stands still"));
        const Action* const does = animation_of(who())->action_in("FullBody");
        Matrix joint = scale_matrix(1, 1, 1);
        const bool has_joint = does && animation_of(who())->joint_in(0, does, StringId("C01_Master_SKN"), &joint);
        std::printf("  %s: over after %u steps, %u of them with someone wrongly seen or not; she does %s, her middle is at %.1f %.1f; the last fade was in step %u\n", its.name, now, seen_wrong, actions_of(who()).c_str(), double(joint.rows[0][3]), double(joint.rows[1][3]), darkest_at);
        check(now + 3 >= its.frames && now <= its.frames + 1, name + ": it takes its " + std::to_string(its.frames) + " frames");
        check(seen_wrong == 0, name + ": her actor is there from step " + std::to_string(its.actor_from) + " on, and she isn't; before that it is the other way round");
        check(has_joint && std::fabs(joint.rows[0][3] - its.x) < 1 && joint.rows[1][3] > its.y - 1 && joint.rows[1][3] < its.y + 20 && is_seen(who()) && !actor(), name + ": she stands where it ends, on the floor that is there");
        if (kWhich == 0) check(darkest_at >= 8 && darkest_at <= 16, name + ": it comes out of the dark in a third of a second");
        return false;
    }
    if (since < over + its.back) return false;
    if (since == over + its.back) {
        check(!camera_plays() && !g_drawer->m_in_cutscene, name + ": the level's camera has her again");
        check(life().m_life == energy && has("ITEM_WEAPON_MISSILE_CURRENT") == missiles, name + ": she has what she had");
        from = at().x;
    }
    push(its.side, 0);
    if (since < over + its.back + 20) return false;
    check((at().x - from) * its.side > 100, name + ": and she can be moved: " + std::to_string(at().x - from));
    return true;
}

// The Scan Pulse: the ball in the statue's mouth, then she herself. She and the statue stand for the game's own, the ball for nobody; she and the ball are each seen for a part of it (event 85). What frame 70 shows once is read only then,
// from the scene's own files.
uint32_t shown_once() {
    uint32_t count = 0, shown = 0;
    PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
    for (uint32_t i = 0; i < count; ++i)
        if (auto* const its = dynamic_cast<EffectObject*>(all[i])) shown += its->m_on && its->is_alive();
    return shown;
}
bool scan_pulse(uint32_t since) {
    constexpr float kX = -867.7f, kY = -5090.3f;
    constexpr uint32_t kFrames = 117, kSheComes = 29, kOnce = 70;
    static uint32_t came = 0, began = 0, over = 0, seen_wrong = 0, before = 0, after = 0;
    const auto acts = [](const char* who) -> const CEntity* {
        for (const TakeActor& each : g_cutscenes.take().m_actors)
            if (std::string_view(each.m_plays->m_entity->name.c_str()).starts_with(who)) return each.m_plays->m_entity;
        return nullptr;
    };
    if (!came) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 5 || !is_in("s000_surface")) return false;
        came = since;
        return put({kX, kY + 60, 0}), false;
    }
    if (!began) {
        if (since < came + 110) return false;
        began = since;
        check(script::call("CurrentScenario.LaunchSpecialEnergyCutscene") && g_cutscenes.plays() && acts("samus_") && acts("morphball_") && acts("statue_"), "the Scan Pulse: it begins, and has its cast");
        return !g_cutscenes.plays();
    }
    const uint32_t now = since - began;
    if (!over && g_cutscenes.plays()) {
        const CEntity *const her = acts("samus_"), *const ball = acts("morphball_"), *const statue = acts("statue_");
        if (now > 1 && now + 2 < kFrames && (now + 1 < kSheComes || now > kSheComes + 1))
            seen_wrong += is_seen(*her) != (now > kSheComes) || is_seen(*ball) != (now < kSheComes) || !is_seen(*statue) || is_seen(who()) || is_seen(*one_called("LE_SpecialEnergy_Statue"));
        if (now == kOnce - 2) before = shown_once();
        if (now == kOnce + 2) after = shown_once();
        return false;
    }
    if (!over) {
        over = since;
        const Action* const does = animation_of(who())->action_in("FullBody");
        Matrix joint = scale_matrix(1, 1, 1);
        const bool has_joint = does && animation_of(who())->joint_in(0, does, StringId("C01_Master_SKN"), &joint);
        std::printf("  the Scan Pulse: over after %u steps, %u of them with someone wrongly seen or not; effects before frame 70 and after: %u, %u; her middle is at %.1f %.1f\n", now, seen_wrong, before, after, double(joint.rows[0][3]), double(joint.rows[1][3]));
        check(now + 3 >= kFrames && now <= kFrames + 1, "the Scan Pulse: it takes its 117 frames");
        check(!seen_wrong, "the Scan Pulse: first the ball is seen, then she, and the statue all the while; of the game's own none");
        check(after == before + 2, "the Scan Pulse: the two effects of its own files are there");
        check(has_joint && std::fabs(joint.rows[0][3] - kX) < 1 && joint.rows[1][3] > kY - 1 && joint.rows[1][3] < kY + 20 && is_seen(who()) && is_seen(*one_called("LE_SpecialEnergy_Statue")), "the Scan Pulse: she stands where it ends, and she and the statue are seen again");
        return false;
    }
    if (since < over + 60) return false;
    return check(!camera_plays() && !g_drawer->m_in_cutscene, "the Scan Pulse: the level's camera has her again"), true;
}

const std::vector<Part> kParts = {{"first statue", 1100, scene<0>}, {"energy statue", 1100, scene<1>}, {"teleporter", 1100, scene<2>}, {"area 2", 1100, scene<3>}, {"area 3", 1100, scene<4>}, {"broken statue", 1100, scene<5>}, {"scan pulse", 1100, scan_pulse}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("simple-scenes-in-play", 4900, 1 + 6 * 8 + 1 + 4 + 6); }
