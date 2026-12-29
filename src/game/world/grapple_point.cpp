#include "game/world/grapple_point.h"

#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/contact.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/level_loading.h"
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
    if (g_game) player_is_reset(g_game->m_board);
}

void CGrapplePointComponent::pre_begin_play() { m_used_name = StringId((std::string("entity_") + entity->name.c_str() + "_used").c_str()); }

void CGrapplePointComponent::player_is_reset(Blackboard& kept) {
    if (!kept.get(section_of_level(), m_used_name, &m_used)) return;
    if (m_used != 0 && kind() == GrappleKind::kPullOff) game_entities().delete_later(*entity);
}

void CGrapplePointComponent::keep_used(int32_t used) {
    if (g_game) g_game->m_board.set(section_of_level(), m_used_name, used);
    m_used = used;
}

void CGrapplePointComponent::pulled_at(const CEntity& samus, int32_t stage) {
    const int32_t side = canonical(samus.place.place().x - entity->place.place().x) > 0 ? 1 : -1;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) {
        const bool dusts = stage == 1 && m_used != side;
        effects->activate(kDust(), dusts, !dusts);
    }
}

void CGrapplePointComponent::pull_ends(bool finished) {
    static const StringId kBreaks("actors/props/grapplepulloffpoint/fx/grapplebreak.bcptl");
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnGrapplePullFinished", {finished});
    if (finished && kind() == GrappleKind::kPullOff) {
        keep_used(1);
        entity->turn(false);
        shared_effects().fire(kBreaks, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
    }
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
