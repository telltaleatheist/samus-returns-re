#include "upgrades/behind_map.h"

#include <algorithm>
#include <optional>

#include "game/collision/collider.h"
#include "game/engine/game_steps.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/world/ai_component.h"
#include "game/world/ai_states.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"

namespace msr {

using namespace game;

namespace {

constexpr float kNear = 0.02f;                       // a creature that comes counts from so far beside the map, in shares of the view
constexpr float kFar = 0.05f;                        // and one that leaves until it is so far
constexpr int kWaits = 15;                           // steps, and for so long after that
constexpr float kGoes = 1.0f / 8, kComes = 1.0f / 24;   // of the whole way in a step

bool fights_her(const CEntity& its) {
    if (!its.on || its.is_going || is_dead(&its)) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(its.way(Way::kAI));
    if (!ai || ai->shown_placeholder()) return false;
    const auto* const boss = dynamic_cast<const CBossAIComponent*>(ai);
    return boss ? boss->m_fights : ai->m_target_there;
}

// Where a place of the world is seen, also a little outside of the view.
std::optional<Vector2> seen_at(const Vector3& place) {
    ScreenPoint point;
    if (!find_on_screen(place, kPassWorld, point)) return std::nullopt;
    const PassView& pass = g_frame_drawing->m_scene->m_passes.begin()[kPassWorld]->m_view;   // on its side
    const float up = float(point.x) / float(pass.m_width), across = 1 - float(point.y) / float(pass.m_height);
    return Vector2{0.5f + (across - 0.5f) / beside_factor(), 1 - up};
}

// Where it can be hit, which is nearly all that one sees of it. Its own size is often much less, and serves for one that can't be hit now.
Bounds2 box_of(const CEntity& its) {
    Bounds2 box;
    if (const auto* const colliders = dynamic_cast<const CCollisionComponent*>(its.way(Way::kCollision)))
        for (const ColliderRow& each : colliders->m_rows)
            if (const Collider* const one = each.m_collider.get(); one && one->m_layers & (kHittableEnemy | kHittableEnemyNoAutoaim) && one->m_bounds.least.x <= one->m_bounds.most.x)
                box = around(box, one->m_bounds);
    if (box.least.x <= box.most.x) return box;
    const Vector3 at = its.place.place();
    return {{at.x - its.mCC.x / 2, at.y + its.mD8 - its.mCC.y / 2}, {at.x + its.mCC.x / 2, at.y + its.mD8 + its.mCC.y / 2}};
}

std::optional<ViewPart> seen_at(const CEntity& its) {
    const Bounds2 box = box_of(its);
    ViewPart part{1e9f, 1e9f, -1e9f, -1e9f};
    for (const float x : {box.least.x, box.most.x})
        for (const float y : {box.least.y, box.most.y}) {
            const auto corner = seen_at(Vector3{x, y, its.place.place().z});
            if (!corner) return std::nullopt;
            part = {std::min(part.left, corner->x), std::min(part.top, corner->y), std::max(part.right, corner->x), std::max(part.bottom, corner->y)};
        }
    return part;
}

bool is_at(const CEntity& its, const ViewPart& part) {
    const auto seen = seen_at(its);
    return seen && seen->left < part.right && seen->right > part.left && seen->top < part.bottom && seen->bottom > part.top;
}

}  // namespace

bool is_fighter_at(const ViewPart& part) {
    return std::ranges::any_of(game_entities().m_stepped.m_entities, [&](const CEntity* each) { return each && fights_her(*each) && is_at(*each, part); });
}

bool is_samus_at(const ViewPart& part) {
    const CEntity* const her = game_entities().m_player.get();   // the ball too
    return her && her->on && is_at(*her, part);
}

void GivesWay::step(const ViewPart& place, const Behind& who) {
    if (!who.samus && !who.fighters) is_behind_ = false;
    const float around = is_behind_ ? kFar : kNear;
    const ViewPart near{place.left - around, place.top - around, place.right + around, place.bottom + around};
    if ((who.fighters && is_fighter_at(near)) || (who.samus && is_samus_at(near)))
        is_behind_ = true, far_ = 0;
    else if (is_behind_ && ++far_ > kWaits)
        is_behind_ = false;
    share_ = is_behind_ ? std::min(1.0f, share_ + kGoes) : std::max(0.0f, share_ - kComes);
}

}  // namespace msr
