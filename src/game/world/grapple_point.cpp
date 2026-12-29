#include "game/world/grapple_point.h"

#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/contact.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr Choices<GrappleKind>::Choice kKindNames[] = {
    {"Swing", GrappleKind::kSwing}, {"Hang", GrappleKind::kHang}, {"Movable", GrappleKind::kMovable}, {"PullOff", GrappleKind::kPullOff}, {"AI", GrappleKind::kEnemy}};
constexpr Choices<GrappleKind> kKinds{kKindNames, GrappleKind::kNone};   // @ 0x005E80EC, 0x005E8148

const StringId& kDust() { static const StringId its("dust"); return its; }

// The collider of a movable block that she takes hold of from the side `to`, -1 or 1. @ 0x005BBED4
const StringId& side_of(const CGrapplePointComponent& block, float to) {
    static const StringId kLeft("CollisionHitLeft"), kRight("CollisionHitRight");
    return turned(Vector2{to, 0}, block.entity->place.angles().y).x < 0 ? kLeft : kRight;
}

constexpr float kTile = 100;
float side_from(float at, float to) { const float way = canonical(to - at); return float((way > 0) - (way < 0)); }

// All but who asks. vtable 0x006E76F8
class OthersTouched : public FourTouches {
 public:
    explicit OthersTouched(const CCollisionComponent* own) : m_own(own) {}
    uint32_t touched(const Touch& touch) override { return touch.m_collider && touch.m_collider->m_part == m_own ? 0 : FourTouches::touched(touch); }   // @ 0x006BAF3C
    const CCollisionComponent* m_own;                // +0x40
};

}  // namespace

constinit CClass CCharClassGrapplePointComponent::s_class = a_class<CCharClassGrapplePointComponent, CCharClassComponent>("CCharClassGrapplePointComponent");
constinit CClass CGrapplePointComponent::s_class = a_class<CGrapplePointComponent, CComponent>("CGrapplePointComponent");

void CCharClassGrapplePointComponent::declare(Declare<CCharClassGrapplePointComponent>& d) {
    using C = CCharClassGrapplePointComponent;
    d.choice<&C::m_kind, kKinds>("m_eType", "Type");
    d.property<&C::m_glows>("m_bAutoEnableGlow", true);
    d.field<&C::m_drag_action>("m_sGrappleDragWide", "");
}

void CGrapplePointComponent::declare(Declare<CGrapplePointComponent>& d) {
    using C = CGrapplePointComponent;
    d.property<&C::kind_name, &C::set_kind_name>("m_eType", "");
}

GrappleKind CGrapplePointComponent::kind() const {
    const auto* const its = dynamic_cast<const CCharClassGrapplePointComponent*>(settings);
    return its ? its->m_kind : GrappleKind::kNone;   // FIX (A): the original reads through null without settings
}

const char* CGrapplePointComponent::kind_name() const {
    for (const auto& each : kKindNames)
        if (each.value == kind()) return each.name;
    return "";
}

// The model of one to hang from stays upright, however its entity is turned: that says from where she can take hold of it.
void CGrapplePointComponent::begin_play() {
    static const StringId kGlow("glow");
    if (kind() == GrappleKind::kHang)
        if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) {
            const Vector3 angles = entity->place.angles();
            model->m_angle_offset = {-angles.x, -angles.y, -angles.z};
        }
    const auto* const its = dynamic_cast<const CCharClassGrapplePointComponent*>(settings);
    auto* const effects = its && its->m_glows ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr;
    if (effects) effects->enable(kGlow, true, false);
    if (const auto* const body = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision))) {   // @ 0x005B5468
        m_bottom = 0x1.fffffep127f;
        for (const ColliderRow& each : body->m_rows) {
            Collider& one = *each.m_collider;
            if (!one.m8A || !one.m_layers) continue;
            if (one.m_bounds_are_old) one.find_bounds();
            if (one.m_bounds.least.y <= m_bottom) m_bottom = one.m_bounds.least.y;
        }
    }
    if (g_game) player_is_reset(g_game->m_board);
}

void CGrapplePointComponent::pre_begin_play() {
    m_at_first = entity->place.place();
    m_used_name = StringId((std::string("entity_") + entity->name.c_str() + "_used").c_str());
}

void CGrapplePointComponent::player_is_reset(Blackboard& kept) {
    if (!kept.get(section_of_level(), m_used_name, &m_used)) return;
    if (m_used == 0) return;
    if (kind() == GrappleKind::kMovable) {
        const Vector3 at = entity->place.place();
        entity->place.put_at({canonical(at.x + canonical(float(m_used) * kTile)), canonical(at.y + 0.0f), canonical(at.z + 0.0f)});
        entity->was_placed = true;
    }
    if (kind() == GrappleKind::kPullOff) game_entities().delete_later(*entity);
}

void CGrapplePointComponent::keep_used(int32_t used) {
    if (g_game) g_game->m_board.set(section_of_level(), m_used_name, used);
    m_used = used;
}

CBossAIComponent* CGrapplePointComponent::creature() const { return kind() == GrappleKind::kEnemy ? dynamic_cast<CBossAIComponent*>(entity->way(Way::kAI)) : nullptr; }

void CGrapplePointComponent::pull_begins(CEntity& samus) {
    if (CBossAIComponent* const its = creature()) its->pull_begins(samus);
}

void CGrapplePointComponent::pulled_at(CEntity& samus, int32_t stage, int32_t before) {
    const int32_t side = canonical(samus.place.place().x - entity->place.place().x) > 0 ? 1 : -1;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) {
        const bool dusts = stage == 1 && m_used != side;
        effects->activate(kDust(), dusts, !dusts);
    }
    if (CBossAIComponent* const its = creature()) its->pulled(samus, stage, before);
}

// The box of the side that she pulls at must fit there, but for a hundredth of it, and is moved from a little behind.
bool CGrapplePointComponent::has_room(float side) const {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    const Collider* const its = colliders ? colliders->find(side_of(*this, side)) : nullptr;
    const auto* const box = its ? dynamic_cast<const BoxShape*>(its->m_shape.get()) : nullptr;
    if (!box || !g_level_shapes) return false;       // FIX (A): the original reads through null without a level
    BoxShape moved = *box;
    const auto shrink = [](float& least, float& most) {
        const float middle = canonical(canonical(least + most) * 0.5f);
        least = canonical(canonical(canonical(least - middle) * 0.99f) + middle), most = canonical(canonical(canonical(most - middle) * 0.99f) + middle);
    };
    shrink(moved.m_least.x, moved.m_most.x), shrink(moved.m_least.y, moved.m_most.y);
    const Vector3 at = entity->place.place();
    OthersTouched others(colliders);
    return !g_level_shapes->m_space.test_way(kGeneric, moved, place_and_scale({canonical(at.x - canonical(side * 5.0f)), at.y, at.z}, {1, 1, 1}), {canonical(side * kTile), 0}, &others);
}

Vector3 CGrapplePointComponent::grabbed_at(const Vector3& from, float side) const {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const its = colliders ? colliders->find(side_of(*this, side)) : nullptr;
    if (!its) return {0, 0, 0};
    if (its->m_bounds_are_old) its->find_bounds();
    return {canonical(canonical(canonical(its->m_bounds.most.x + its->m_bounds.least.x) * 0.5f) - from.x), canonical(m_bottom - from.y), 200};
}

float CGrapplePointComponent::grabbed_turn(float angle, float side) { return side < 0 ? canonical(angle + 0x1.921fb6p+1f) : angle; }

// It is there at once, but is seen to glide there.
void CGrapplePointComponent::move_toward(const CEntity& samus) {
    static const StringId kGrabbed("actors/props/grapplemovable4x1right/fx/grappleblockgrab.bcptl"), kJoint("DC_FX");
    const Vector3 from = entity->place.place();
    const float side = side_from(from.x, samus.place.place().x);
    if (!has_room(side)) return;
    const float x = canonical(from.x + canonical(side * kTile));
    entity->place.put_at({x, canonical(from.y + 0.0f), canonical(from.z + 0.0f)});
    entity->was_placed = true;
    if (CInterpolationComponent* const its = interpolation_of(*entity)) its->ease_place_for(0.8f, 15.0f);
    CComponent* const model = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (drawn && effects) {
        Matrix joint = scale_matrix(1, 1, 1);
        drawn->joint_place(kJoint, joint);
        if (HeldEffect* const dust = shared_effects().fire(kGrabbed, {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]}, {0, 0, 0}, entity->drift_factor, {1, 1, 1})) {
            const Vector3 angles = angles_of(joint);
            effects->go_with_entity(*dust, grabbed_at(from, side), {angles.x, grabbed_turn(angles.y, side), angles.z});
        }
    }
    keep_used(int32_t(side_from(m_at_first.x, x)));
}

void CGrapplePointComponent::pull_ends(CEntity& samus, bool finished) {
    static const StringId kBreaks("actors/props/grapplepulloffpoint/fx/grapplebreak.bcptl");
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnGrapplePullFinished", {finished});
    if (finished && kind() == GrappleKind::kMovable) move_toward(samus);
    if (finished && kind() == GrappleKind::kPullOff) {
        keep_used(1);
        entity->turn(false);
        shared_effects().fire(kBreaks, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
    }
    if (CBossAIComponent* const its = creature()) its->pull_ends(samus, finished);
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->activate(kDust(), false, true);
}

CGrapplePointComponent* grapple_point_of(const CEntity& entity) {
    static const StringId kPart("GRAPPLEPOINT");
    return dynamic_cast<CGrapplePointComponent*>(entity.part(kPart));
}

void CGrapplePointComponent::taken_by(CGrappleBeamComponent& beam) {
    m_holder = ObjectRef(&beam);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnGrappleBeamAttached");
}

void CGrapplePointComponent::let_go() {
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnGrappleBeamDetached");
    m_holder.clear();
}

// A block that she pulls along in the middle of the side that faces the beam's start, a creature at its collider for it, and the others at their place.
Vector3 CGrapplePointComponent::hangs_at() const {
    static const StringId kHangPoint("HangPoint");
    float wide = 50;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (const Collider* const its = colliders ? colliders->find(kHangPoint) : nullptr) {
        const Bounds3 box = its->m_shape->box(its->m_shape->m_place);
        wide = canonical(canonical(box.most.x - box.least.x) * 0.5f);
    }
    const Vector3 at = entity->place.place(), out = msr::turned(Vector3{0, 0, canonical(wide + 50.0f)}, entity->place.angles());
    return {canonical(at.x + out.x), canonical(at.y + out.y), canonical(at.z + out.z)};
}

Vector3 CGrapplePointComponent::where_held() const {
    static const StringId kOfEnemy("GrapplePoint");
    const Vector3 at = entity->place.place();
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!colliders) return at;                       // FIX (A): for a creature the original reads through null
    if (kind() == GrappleKind::kEnemy) {
        const Collider* const its = colliders->find(kOfEnemy);
        return its ? Vector3{its->m_place.rows[0][3], its->m_place.rows[1][3], its->m_place.rows[2][3]} : at;
    }
    const auto* const beam = kind() == GrappleKind::kMovable ? static_cast<const CGrappleBeamComponent*>(m_holder.get()) : nullptr;
    if (!beam) return at;
    const float way = canonical(beam->entity->place.place().x - at.x);
    Collider* const side = colliders->find(side_of(*this, float((way > 0) - (way < 0))));
    if (!side) return at;
    if (side->m_bounds_are_old) side->find_bounds();
    const Bounds2& box = side->m_bounds;
    return {canonical(canonical(box.least.x + box.most.x) * 0.5f), canonical(canonical(box.least.y + box.most.y) * 0.5f), 0};
}

bool can_take_hold(const Vector3& from, const Touch& touch, const CGrapplePointComponent& point, uint32_t kinds) {
    static const StringId kHit("Hit"), kOfEnemy("GrapplePoint");
    constexpr int32_t kLevel = 0x3F75C28F, kLevelToPull = 0x3F7AE148;   // 0.96 and 0.98
    constexpr uint32_t kFacesDown = 0xBF000000;      // -0.5
    const GrappleKind kind = point.kind();
    if (!(kinds >> static_cast<uint32_t>(kind) & 1)) return false;
    const Collider* const struck = touch.m_collider.get();
    const int32_t level = std::bit_cast<int32_t>(std::fabs(touch.m_contact.m_toward.x));
    switch (kind) {
        case GrappleKind::kSwing: return std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) > kFacesDown;
        case GrappleKind::kHang: return level >= kLevel;
        case GrappleKind::kMovable: {
            if (level < kLevel) return false;
            const float way = canonical(from.x - point.where_held().x);
            return struck && struck->m_name == side_of(point, float((way > 0) - (way < 0)));   // FIX (A), here and below: the original reads through null without one
        }
        case GrappleKind::kPullOff: return struck && struck->m_name == kHit && level >= kLevelToPull;
        case GrappleKind::kEnemy: return struck && struck->m_name == kOfEnemy;
        default: return false;
    }
}

bool grapple_reaches(const CEntity& samus, const Vector3& at) {
    static const StringId kMuzzle("DC_FXMuzzle");
    Vector3 from = samus.place.place();
    place_of_joint(samus, kMuzzle, &from);
    const Vector3 way{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    const float most = CTunableGrappleBeamComponent::s_tunable.max_length;
    const float squared = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
    return squared <= canonical(most * most);
}

}  // namespace msr::game
