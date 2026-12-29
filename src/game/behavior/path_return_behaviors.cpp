#include "game/behavior/path_return_behaviors.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/ai_navigation.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CReturnToPathAction::s_class = a_class<CReturnToPathAction, CGotoAction>("CReturnToPathAction");
constinit CClass CGotoEndOfPathAction::s_class = a_class<CGotoEndOfPathAction, CReturnToPathAction>("CGotoEndOfPathAction");
constinit CClass CGotoMiddleOfPathAction::s_class = a_class<CGotoMiddleOfPathAction, CReturnToPathAction>("CGotoMiddleOfPathAction");

namespace {
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float squared(const Vector3& way) { return canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z)); }
float length(const Vector3& way) { return canonical(std::sqrt(squared(way))); }
int side(float x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }

struct Corner {
    Vector3 place;
    float far;                                       // the square of it
};
Corner farthest(const std::vector<Vector3>& line, const Vector3& from) {
    Corner its{line[0], squared(minus(from, line[0]))};
    for (const Vector3& each : line)
        if (const float far = squared(minus(from, each)); its.far < far) its = {each, far};
    return its;
}
}  // namespace

void CGotoMiddleOfPathAction::declare(Declare<CGotoMiddleOfPathAction>& d) { d.field<&CGotoMiddleOfPathAction::m_to_far_end>("m_bGotoFarEnd", true); }

const LevelPath* CReturnToPathAction::choose_path() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai ? ai->choose_path() : nullptr;
}

// FIX (A): in a level without a file of its polygons there is no way; the original reads through null.
void CReturnToPathAction::begin() {
    m_goes = kFailed;
    const CAIComponent* const ai = ai_of(m_entity);
    CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr;
    const LevelPath* const path = navigation ? choose_path() : nullptr;
    float far;
    if (!path || !find_goal(*path, &m_goal, &far) || !g_nav_mesh) return;
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    const float half = moves ? canonical(moves->half_side() * 1.5f) : 0;
    const std::vector<Vector2> found = find_way(*g_nav_mesh, half, plane::xy(m_entity->place.place()), plane::xy(m_goal), ai->own() && ai->own()->m_through_blocks);
    if (found.empty()) return;
    m_way.lines.assign(1, {});
    for (const Vector2& each : found) m_way.lines[0].push_back(plane::flat(each));
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.how_much = 1.0f;
    order.follow.path = &m_way;
    order.follow.type = PathOrder::Type::kOnce;
    navigation->order(order, false);
    m_goes = kRunning;
}

BehaviorStatus CReturnToPathAction::run(float) {
    constexpr int32_t kNear = 0x451C4000;            // 50, squared, compared as whole numbers
    return plane::whole(squared(minus(m_entity->place.place(), m_goal))) < kNear ? kSuccess : m_goes;
}

void CReturnToPathAction::ends(BehaviorStatus) {
    CAINavigationComponent* const navigation = ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{m_entity->place.angles().y > 0 ? 1.0f : -1.0f, 0, 0};
    order.how_much = 0.0f;
    order.place = m_entity->place.place();
    navigation->order(order, true);
}

// As the original compares them: how far a corner is counts as the square, how far the line is above or below as it is.
bool CReturnToPathAction::find_goal(const LevelPath& path, Vector3* goal, float* far) const {
    *far = 0x1.fffffep127f;
    bool found = false;
    for (size_t i = 0; i < path.lines.size(); ++i) {
        Vector3 there{0, 0, 0};
        float its;
        if (!nearest_on(path, i, &there, &its)) continue;
        found = true;
        if (*far > its) *far = its, *goal = there;
    }
    return found;
}

bool CReturnToPathAction::nearest_on(const LevelPath& path, size_t number, Vector3* goal, float* far) const {
    const std::vector<Vector3>& line = path.lines[number];
    if (line.empty()) return false;
    const Vector3 here = m_entity->place.place();
    const Bounds3 its = path.bounds(number);
    if (crt::gt_or_nan(its.least.x, here.x) || crt::gt_or_nan(here.x, its.most.x)) {
        *goal = line[0], *far = squared(minus(here, line[0]));
        for (const Vector3& each : line)
            if (const float away = squared(minus(here, each)); *far > away) *far = away, *goal = each;
        return true;
    }
    const auto over = [&](const Vector3& there) {
        *goal = there, *far = std::fabs(canonical(there.y - here.y));
        return true;
    };
    if (line.size() == 1) return over(line[0]);
    float before = canonical(here.x - line[0].x);
    for (size_t i = 1; i < line.size(); ++i) {
        const float after = canonical(here.x - line[i].x);
        if (before == 0) return over(line[i - 1]);
        if (side(before) != side(after)) {
            const Vector3 &a = line[i], &b = line[i - 1];
            const float up = canonical(canonical(canonical(here.x - a.x) * canonical(b.y - a.y)) / canonical(b.x - a.x));
            return over({here.x, canonical(up + a.y), here.z});
        }
        before = after;
    }
    return false;
}

// Where every corner is as near as can be, the goal stays the last one.
bool CGotoEndOfPathAction::find_goal(const LevelPath& path, Vector3* goal, float* far) const {
    const CEntity* const target = target_of(*m_entity);
    const Vector3 from = (target ? target : m_entity)->place.place();
    *far = 0;
    bool found = false;
    for (const std::vector<Vector3>& line : path.lines) {
        if (line.empty()) continue;
        found = true;
        if (const Corner its = farthest(line, from); *far < its.far) *far = its.far, *goal = its.place;
    }
    return found;
}

bool CGotoMiddleOfPathAction::find_goal(const LevelPath& path, Vector3* goal, float* far) const {
    *far = 0;
    if (path.lines.empty() || path.lines[0].empty()) return false;
    const std::vector<Vector3>& line = path.lines[0];
    if (line.size() > 1) return m_to_far_end ? far_end_of(line, goal, far) : middle_of(line, goal, far);
    *goal = line[0];
    *far = length(minus(line[0], m_entity->place.place()));
    return true;
}

// As in the original each part's length is measured from the first corner, so on a path of several parts it isn't the middle. None when it falls right on a corner.
// FIX (A): none either past the last corner, where the original reads on.
bool CGotoMiddleOfPathAction::middle_of(const std::vector<Vector3>& line, Vector3* goal, float* far) {
    float left = 0;
    for (size_t i = 1; i < line.size(); ++i) left = canonical(length(minus(line[i], line[i - 1])) + left);
    *far = left = canonical(left * 0.5f);
    for (size_t i = 1; left > 0 && i < line.size(); ++i) {
        const Vector3 way = minus(line[i], line[0]);
        const float its = length(way), rest = canonical(left - its);
        if (!(rest < 0)) {
            left = rest;
            continue;
        }
        const float share = canonical(1.0f / its);
        const auto at = [&](float from, float along) { return canonical(from + canonical(canonical(along * share) * left)); };
        *goal = {at(line[0].x, way.x), at(line[0].y, way.y), at(line[0].z, way.z)};
        return true;
    }
    return false;
}

bool CGotoMiddleOfPathAction::far_end_of(const std::vector<Vector3>& line, Vector3* goal, float* far) const {
    const CEntity* const target = target_of(*m_entity);
    if (!target) return false;
    const Corner its = farthest(line, target->place.place());
    *goal = its.place;
    *far = canonical(std::sqrt(its.far));
    return true;
}

}  // namespace msr::game
