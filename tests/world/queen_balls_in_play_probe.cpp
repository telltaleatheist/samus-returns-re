// The game itself, without a window, with the Queen of Area 10 and her balls of plasma: eight that fly out of her mouth and then go round the room. They are tried on Samus standing in their way and on one who stands where none
// comes, once with missiles through them, and with a time of their own that is over before the combo is. The argument is what the random numbers begin with, and moves where Samus stands.
#include "queen_in_play.h"

#include <array>

#include "game/graphics/model_in_pass.h"
#include "game/sound/game_sounds.h"
#include "game/world/attack_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/queen_plasma_balls.h"

namespace {

using Places = std::array<Vector2, 8>;

// A combo of her balls, after which she stands for a while.
struct Flight {
    const CTypedObject* balls = nullptr;
    int32_t number = 0;
    uint32_t came = 0, gone = 0, over = 0, hits = 0, hit_first = 0;   // steps since she was asked to
    bool thrown = false, other_harm = false, two = false;
    float before = 0, camera = 0;
    std::vector<Places> ways;                        // at each step
    std::string actions;

    void asks(float lasts, float stands_for) {
        const Queen it = queen();
        QueenCombos& all = it.ai->m_combos;
        *this = {}, no_attacks(it), keeps_her_well();
        all.create(0, "test")->m_can_repeat = true;
        CQueenComboAttack* const first = all.add(0, "test", &it.ai->m_plasma_balls, nullptr);
        first->m_seconds = lasts, first->m_abort_when_hit = true;
        CQueenComboAttack* const then = all.add(0, "test", &it.ai->m_nothing, first);
        then->m_seconds = stands_for, then->m_abort_when_hit = true;
        before = energy(), camera = it.ai->m_camera_ahead;
    }
    bool goes_on(uint32_t since, const char* picture) {
        const Queen it = queen();
        if (energy() < before) {
            ++hits, thrown |= is_thrown();
            if (!hit_first) hit_first = since;
            other_harm |= before - energy() != attack_damage("fDamageQueenPlasmaBalls") / 2;   // for her suit
        }
        keeps_her_well(), before = energy();
        if (const CTypedObject* const its = it.ai->m_balls.get()) {
            two |= balls && balls != its;
            if (!balls) balls = its, came = since, number = it.ai->m_combos.m_count;
            auto& actor = *static_cast<const CEntity*>(its);
            if (const std::string now = plays(actor); !actions.ends_with(now)) actions += (actions.empty() ? "" : " ") + now;
            Places at{};
            for (size_t i = 0; i < at.size(); ++i)
                if (Matrix joint; actor.way(Way::kModelUpdater)->drawn_model()->joint_place(StringId(("C0" + std::to_string(i + 1) + "_Ball_SKN").c_str()), joint)) at[i] = {joint.rows[0][3], joint.rows[1][3]};
            ways.push_back(at);
        } else if (balls && !gone) {
            gone = since;
        }
        if (balls && !over && (it.ai->m_combos.m_count != number || !it.ai->m_combos.m_combo)) over = since, no_attacks(it);
        if (balls && since % 10 == 0) save(std::string(picture) + "_" + std::to_string(1000 + since));
        return over && gone;
    }
    void tell() const { std::printf("  there from %u to %u, %s, the combo over at %u, %u hits from %u on\n", came, gone, actions.c_str(), over, hits, hit_first); }
};
Flight flight;
uint32_t sounds = 0, loud = 0;                       // of hits, and those at full volume where the balls' actor is
std::vector<Places> first_ways;

bool hits_her(uint32_t since) {
    if (since == 0) flight.asks(0, 14), stands_at(her(), 1000 + shifted(), 11330);
    press(kNone);
    if (!flight.goes_on(since, "balls_hit")) return false;
    flight.tell();
    std::printf("  %u sounds of hits, %u of them as they should be\n", sounds, loud);
    check(sounds == flight.hits && loud == sounds, "each hit is heard, once");
    check(flight.hits > 1 && flight.thrown && !flight.other_harm, "they hurt who stands in their way, and throw, again and again");
    check(flight.over > flight.hit_first + 200 && flight.over > flight.came + 14 * 30, "her combo goes on all the same, and they with it");
    check(flight.gone > flight.over && flight.gone < flight.over + 20 && flight.actions == "spawn relax", "and with the combo they go");
    check(queen().ai->m_camera_ahead == flight.camera && !flight.two, "the camera stays as it was");
    first_ways = flight.ways;
    return true;
}
constexpr float kSafe = 390;
bool misses_her(uint32_t since) {
    if (since == 0) flight.asks(0, 14), stands_at(her(), kSafe + shifted() / 3, 11330);
    press(kNone);
    if (!flight.goes_on(since, "balls_miss")) return false;
    flight.tell();
    check(flight.hits == 0, "who stands where none comes isn't hurt");
    float most = 0;
    for (size_t i = 0; i < std::min(first_ways.size(), flight.ways.size()); ++i)
        for (size_t k = 0; k < 8; ++k) most = std::max(most, std::hypot(first_ways[i][k].x - flight.ways[i][k].x, first_ways[i][k].y - flight.ways[i][k].y));
    std::printf("  at most %.2f from where they were the first time\n", double(most));
    check(most < 1, "they fly the same way each time");
    return true;
}
// Missiles from where none comes, level and slantwise, through the balls.
bool shot_at(uint32_t since) {
    struct Shot { bool in_ball = false; Vector3 last{0, 0, 0}; };
    static std::map<const CMissileMovement*, Shot> shots;   // those that fly
    static uint32_t met = 0, stopped = 0;
    if (since == 0) flight.asks(0, 14), stands_at(her(), kSafe + shifted() / 3, 11330), shots.clear(), met = stopped = 0;
    std::vector<SDL_Scancode> keys{kFreely, kRight, kMissiles};
    if (since / 40 % 2) keys.push_back(kUp);
    if (since % 10 < 4) keys.push_back(kFires);
    press(keys);
    const std::vector<CMissileMovement*>& all = game_entities().m_scenario->m_missiles;
    std::erase_if(shots, [&](const auto& each) {
        const auto& [which, shot] = each;
        if (std::ranges::find(all, which) != all.end() && which->entity->in_play()) return false;
        // A step takes it some 130 on, so the last place seen is up to that far from where it burst.
        const bool at_edge = shot.last.x > 1300 || shot.last.y > 11950 || shot.last.y < 11300;
        met += shot.in_ball, stopped += shot.in_ball && !at_edge;
        return true;
    });
    for (const CMissileMovement* const each : all) {
        if (!each->entity->in_play()) continue;
        Shot& shot = shots[each];
        shot.last = each->entity->place.place();
        for (const Vector2& ball : flight.ways.empty() ? Places{} : flight.ways.back()) shot.in_ball |= std::hypot(ball.x - shot.last.x, ball.y - shot.last.y) < 40;
    }
    if (!flight.goes_on(since, "balls_shot")) return false;
    flight.tell();
    std::printf("  %u missiles flew through a ball, %u of them ended before the edge of the room\n", met, stopped);
    check(met > 1 && !stopped, "missiles fly through them");
    return true;
}
bool has_a_time(uint32_t since) {
    if (since == 0) flight.asks(6, 10), stands_at(her(), kSafe + shifted() / 3, 11330);
    press(kNone);
    if (!flight.goes_on(since, "balls_time")) return false;
    flight.tell();
    check(std::abs(int(flight.gone - flight.came) - 195) < 4 && flight.over > flight.gone + 60, "those with a time of their own go before the combo is over");
    return true;
}

#define RESTS {"she rests", 900, goes_back}
const Part kParts[] = {
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    RESTS, {"in their way", 900, hits_her},
    RESTS, {"where none comes", 900, misses_her},
    RESTS, {"shot at", 900, shot_at},
    RESTS, {"for six seconds", 900, has_a_time},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    on_sound_asked = [](const sound::Effect& what, const Vector3* at, float near, float far) {
        if (!std::string(what.file.c_str()).starts_with("actors/queen/queen_greenballs_hit_0")) return;
        const auto* const balls = static_cast<const CEntity*>(queen().ai->m_balls.get());
        ++sounds, loud += balls && at && at->x == balls->place.place().x && at->y == balls->place.place().y && what.volume == 1 && near == 500 && far == 1750;
    };
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(6000, 10);
}
