// The game itself, without a window, with an Alpha whose arena has two layers, Alpha_001 or Alpha_004: it fights Samus in the lower one and follows her to the upper one, stays in that with its attacks when she has
// left it for a moment only, and with half of its energy it leaves her for the other one and attacks her no more until she comes there too.
#include "by_keys.h"

#include <string>

#include "game/graphics/shared_effects.h"
#include "game/world/ai_attack_component.h"
#include "game/world/electric_mine_movement.h"

namespace {
uint64_t now_ns = 0;
}  // namespace
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

struct Arena {
    const char* alpha;
    Vector2 comes, low, high;                        // where she stands: at its trigger, and in each of its layers
};
constexpr Arena kArenas[] = {{"Alpha_001", {-7291, 6550}, {-8500, 6500}, {-10000, 7600}}, {"Alpha_004", {-21653, -7740}, {-23500, -7700}, {-23500, -6400}}};
const Arena* arena = kArenas;

Alpha it() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(arena->alpha))
                if (CEntity* const one = each->m_last.get()) return {one, dynamic_cast<CAlphaAIComponent*>(one->way(Way::kAI)), life_of(*one)};
    return {};
}

void puts_her(const Vector2& at) { stands_at(her(), at.x, at.y); }

// Each ends once it is so, and is a fault when that takes longer than its frames.
struct Stage {
    const char* says;
    uint32_t frames;
    void (*begins)();
    bool (*is_so)(const Alpha&);
};
bool attacks(const Alpha& a) {
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(a.own->way(Way::kAIAttack));
    return part && part->m_attacks && part->m_attack;
}
bool attacks_in(const Alpha& a, int32_t layer) { return a.ai->m_layers.m_own == layer && a.ai->m_layers.m_hers == layer && attacks(a); }
int waited = 0;
EntityHandle mine;
float before = 0;
const Stage kStages[] = {
    {"it comes, and has its two layers with paths of its own in each", 600, [] { puts_her(arena->comes); },
     [](const Alpha& a) {
         const ArenaLayers& its = a.ai->m_layers;
         return its.m_shapes.size() == 2 && its.m_paths.size() == 2 && its.m_mine_paths.size() == 2 && its.m_idle_paths.size() == 2 && its.m_own == 0;
     }},
    {"it attacks her in the lower layer", 900, [] { puts_her(arena->low); }, [](const Alpha& a) { return attacks_in(a, 0); }},
    {"it follows her to the upper one and attacks her there", 1800, [] { puts_her(arena->high); }, [](const Alpha& a) { return attacks_in(a, 1); }},
    {"with half of its energy it goes to the other one by itself", 900, [] { it().life->set_life(it().life->most() * 0.5f, true); },
     [](const Alpha& a) { return a.ai->m_preset == 1 && a.ai->m_layers.m_next == 0 && a.ai->m_layers.m_own == 0; }},
    {"and waits there without an attack as long as she stays away", 400, [] {},
     [](const Alpha& a) {
         waited = attacks(a) || a.ai->m_layers.m_next != 0 || a.ai->m_layers.m_own != 0 ? 0 : waited + 1;
         return waited > 300;
     }},
    {"until she comes there too", 900, [] { puts_her(arena->low); }, [](const Alpha& a) { return a.ai->m_layers.m_next == -1 && attacks_in(a, 0); }},
    {"it leaves its giant mine above her", 1500, [] { it().ai->m_forced_attack = StringId("GIANTMINE"); }, [](const Alpha& a) { mine = a.ai->m_giant_mine; return mine.get() != nullptr; }},
    {"which falls as far as the ground and electrifies it, and the camera follows it down", 200, [] { before = energy(); },
     [](const Alpha& a) {
         const auto* const falls = mine.get() ? dynamic_cast<const CAlphaGiantElectricMineMovement*>(mine.get()->way(Way::kMovement)) : nullptr;
         const auto& ground = shared_effects().m_electric_ground;
         return falls && falls->m_is_down && mine.get()->place.place().y == falls->m_floor && ground.m_count > 10 && a.ai->camera_floor() == falls->m_floor;
     }},
    {"she who stands there is hurt", 30, [] {}, [](const Alpha&) { return energy() < before; }},
    {"and soon the ground is as before", 60, [] {},
     [](const Alpha& a) { return !a.ai->m_giant_mine.get() && !shared_effects().m_electric_ground.m_taken && !shared_effects().m_electric_ground.m_count; }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        script::call("Init.InitGameBlackboard"), script::call("Game.SaveNewGame");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s020_area2"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;
    }
    if (frame == kPut) g_renderer = &keeper;
    keeper.told.clear();
    if (frame <= kPut || !game_entities().m_player.get()) return;
    static size_t now = 0;
    static uint32_t began = 0;
    if (now == std::size(kStages)) return;
    const Stage& stage = kStages[now];
    if (!began) began = frame, stage.begins();
    if (before == 0) life_of(her())->set_life(99, true);
    const Alpha a = it();
    const bool is_so = a && a.ai && stage.is_so(a);
    if (!is_so && frame - began < stage.frames) return;
    check(is_so, stage.says);
    std::printf("-- %u steps, by %u\n", frame - began, frame);
    began = 0, ++now;
}

}  // namespace

int main(int count, char** arguments) {
    if (count > 1 && std::string(arguments[1]) == "Alpha_004") arena = &kArenas[1];
    return play(1500, int(std::size(kStages)));
}
