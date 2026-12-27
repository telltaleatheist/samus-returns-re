#include "game/world/ai_within_path.h"

#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

namespace {
template <class T>
void take_one(std::optional<T>& kept, const std::optional<T>& given, bool all) {
    if (all || given) kept = given;
}

int side(float way) { return way > 0 ? 1 : way < 0 ? -1 : 0; }
}  // namespace

void WithinMode::take(const NavigationOrder& order, bool all) {
    NavigationMode::take(order, all);
    if (order.kind != Kind::kWithinPath) return;
    take_one(m_wanted, order.how_much, all);
    take_one(m_within.path, order.within.path, all);
    take_one(m_within.along, order.within.along, all);
    take_one(m_within.to_place, order.within.to_place, all);
    take_one(m_within.place, order.within.place, all);
}

// Near the place it slows down. FIX (A): without a path, on one of a single place, and without Samus the original reads through null; here it stays as it was.
void WithinMode::find_place() {
    constexpr int32_t kNear = 0x471C4000;            // 40000, compared as whole numbers; from 0x0042BE20
    constexpr float kShareByDistance = 0.005f;       // so all of its speed from 200 on
    const LevelPath* const path = m_within.path.value_or(nullptr);
    if (!path || path->lines.empty() || path->lines[0].size() < 2) return;
    const std::vector<Vector3>& line = path->lines[0];
    const auto along = m_within.along.value_or(WithinOrder::Along::kAsItLies);
    bool across = along == WithinOrder::Along::kAcross;
    if (!across && along != WithinOrder::Along::kUpAndDown) {
        const Bounds3 box = path->bounds(0);
        across = crt::gt_or_nan(canonical(box.most.x - box.least.x), canonical(box.most.y - box.least.y));
    }
    const auto its = across ? &Vector3::x : &Vector3::y, other = across ? &Vector3::y : &Vector3::x;
    const Vector3 here = m_entity->place.place();

    // The first two places that it is between, or else the last two.
    const Vector3 *low = &line[0], *high = nullptr;
    const int first = side(canonical(line[0].*its - here.*its));
    for (size_t i = 1; i < line.size(); ++i) {
        high = &line[i];
        if (side(canonical(high->*its - here.*its)) != first) break;
        if (i + 1 != line.size()) low = high;
    }
    if (low->*its > high->*its) std::swap(low, high);

    m_how_much = m_wanted.value_or(1.0f);
    Vector3 toward;
    if (m_within.to_place.value_or(false) && m_within.place) toward = *m_within.place;
    else if (const CEntity* const player = game_entities().m_player.get()) toward = player->place.place();
    else return;
    const float to = toward.*its;
    if (to >= high->*its) {
        m_place = *high;
        return;
    }
    if (to <= low->*its) {
        m_place = *low;
        return;
    }
    const float rises = canonical(canonical(low->*other - high->*other) / canonical(low->*its - high->*its));
    m_place.*other = canonical(high->*other + canonical(rises * canonical(to - high->*its)));
    m_place.*its = to;
    m_place.z = here.z;
    const Vector3 way{canonical(m_place.x - here.x), canonical(m_place.y - here.y), canonical(m_place.z - here.z)};
    const float far = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
    if (plane::whole(far) < kNear) m_how_much = canonical(canonical(std::sqrt(far)) * kShareByDistance);
}

}  // namespace msr::game
