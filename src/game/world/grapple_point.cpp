#include "game/world/grapple_point.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/contact.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr Choices<GrappleKind>::Choice kKindNames[] = {
    {"Swing", GrappleKind::kSwing}, {"Hang", GrappleKind::kHang}, {"Movable", GrappleKind::kMovable}, {"PullOff", GrappleKind::kPullOff}, {"AI", GrappleKind::kEnemy}};
constexpr Choices<GrappleKind> kKinds{kKindNames, GrappleKind::kNone};   // @ 0x005E80EC, 0x005E8148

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
}

CGrapplePointComponent* grapple_point_of(const CEntity& entity) {
    static const StringId kPart("GRAPPLEPOINT");
    return dynamic_cast<CGrapplePointComponent*>(entity.part(kPart));
}

// Left out: where a movable block is that someone holds, the middle of the side's collider (0x005BBDAC).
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
            const float way = canonical(from.x - point.entity->place.place().x);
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
