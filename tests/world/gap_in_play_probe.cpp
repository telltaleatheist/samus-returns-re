// The game itself, without a window, in Area 1, with the Morph Ball in Samus's bag. From an edge she climbs into a narrow gap as the ball.
// On the last part of the way her collider is a box not half as high: a trigger at her legs doesn't meet her. A creature there hurts her all the same, since its touch is looked for with other colliders.
#include <SDL3/SDL.h>

#include "game/world/ai_component.h"
#include "game/world/trigger_component.h"
#include "used_in_play.h"

namespace {

bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
Bounds2 bounds(Collider& of) { return of.find_bounds(), of.m_bounds; }

int low_steps = 0;                                   // in which the box was the low one
// From `from` with a run to the right and B; `meanwhile` is called in each step that it is low.
bool climbs(uint32_t since, Vector3 from, void (*meanwhile)() = nullptr) {
    if (!since) low_steps = 0, put(from), life().m_life = 99;
    if (since >= 20 && since < 23 && is_ball()) push(0, 1);
    if (since >= 60 && since < 80) push(1, 0);
    if (since == 74 || since == 77) press_b(since == 74);
    auto& hers = *dynamic_cast<CCharacterMovement*>(who().way(Way::kPlayerMovement));
    const auto high = [](Collider* its) { const Bounds2 box = bounds(*its); return std::round(box.most.y - box.least.y); };
    if (const std::string does = actions_of(who()); !is_ball() && does.starts_with("climb") && high(hers.collider()) == 84 && high(hers.usual_collider()) == 194) {
        ++low_steps;
        if (meanwhile) meanwhile();
    }
    if (since == 89) save("in_the_gap");
    if (since == 84) save("on_the_way");
    return since > 100;
}
bool lies_at(float x, float y) { return is_ball() && low_steps == 6 && std::abs(at().x - x) < 1 && std::abs(at().y - y) < 1; }

template <class T>
T* nearest(Way way, bool (*fits)(T&)) {
    T* found = nullptr;
    float least = 1e9f;
    for (CEntity* const each : game_entities().m_stepped.m_entities) {
        T* const its = each && each->on ? dynamic_cast<T*>(each->way(way)) : nullptr;
        if (!its || !fits(*its)) continue;
        if (const float far = std::hypot(each->place.place().x - at().x, each->place.place().y - at().y); far < least) least = far, found = its;
    }
    return found;
}
struct Asks : CColliderTriggerComponent { static constexpr auto kTouches = &Asks::touches; };
CColliderTriggerComponent* trigger = nullptr;
CAIComponent* creature = nullptr;
int apart = 0;
CCharacterMovement& moves() { return *dynamic_cast<CCharacterMovement*>(who().way(Way::kPlayerMovement)); }

// Whether the trigger meets her with its upper end 80 above her usual collider's lower one.
bool meets_at_legs() {
    Collider& its = *trigger->m_collider;
    const Matrix kept = its.m_place;
    const Bounds2 now = bounds(its), usual = bounds(*moves().usual_collider());
    its.m_place.rows[0][3] += (usual.least.x + usual.most.x - now.least.x - now.most.x) / 2;
    its.m_place.rows[1][3] += usual.least.y + 80 - now.most.y;
    its.find_bounds();
    const bool meets = (trigger->*Asks::kTouches)(StringId(), nullptr);
    its.m_place = kept, its.find_bounds();
    return meets;
}
void creature_at_legs() { creature->entity->put_at({at().x, at().y - 100, 0}); }

const std::vector<Part> kParts = {
    {"Area 1", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || !is_in("s010_area1") || since < 130) return false;
        script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
        return true;
    }},
    {"two up", 200, [](uint32_t since) {
        if (!climbs(since, {5130, 5927, 0})) return false;
        check(lies_at(5245, 6042), "into a gap two tiles up she goes as the ball, and for its last six steps her collider is the low box");
        return true;
    }},
    {"one up", 200, [](uint32_t since) {
        if (!climbs(since, {14230, 5227, 0})) return false;
        check(lies_at(14345, 5242), "and into one that is one tile up");
        return true;
    }},
    {"a trigger", 200, [](uint32_t since) {
        if (!since) trigger = nearest<CColliderTriggerComponent>(Way::kTrigger, [](CColliderTriggerComponent& each) { return each.m_collider && each.m_collider->m_shape; });
        if (!trigger) return check(false, "there is a trigger"), true;
        if (since == 50) check(meets_at_legs(), "a trigger at the legs of Samus meets her as she stands");
        if (!climbs(since, {5130, 5927, 0}, [] { apart += !meets_at_legs(); })) return false;
        check(apart == 6, "but not in those six steps");
        return true;
    }},
    {"a creature", 200, [](uint32_t since) {
        if (!since) creature = nearest<CAIComponent>(Way::kAI, [](CAIComponent&) { return true; });
        if (!creature) return check(false, "there is a creature"), true;
        if (!climbs(since, {5130, 5927, 0}, creature_at_legs)) return false;
        check(lies_at(5245, 6042) && life().m_life < 99, "a creature there hurts her, and she is the ball in the gap after it");
        return true;
    }},
};

const std::vector<Part>& parts() { return kParts; }
void each_step() {}
}  // namespace

int main() { return play("gap-in-play", 1500, 6); }
