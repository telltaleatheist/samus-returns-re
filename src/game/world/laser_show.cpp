#include "game/world/laser_show.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"

namespace msr::game::laser_show {

using crt::canonical;

CFXComponent* effects_of(const CEntity* entity) { return entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr; }

HeldEffect* model_effect(CFXComponent& effects, const StringId& name) {
    HeldEffect* const its = effects.effect(name);
    return its && its->m_object.is_model() ? its : nullptr;
}
HeldEffect* of_particles(CFXComponent& effects, const StringId& name) {
    HeldEffect* const its = effects.effect(name);
    return its && its->m_marks >> 24 == HeldEffect::kOfParticles >> 24 ? its : nullptr;
}

Vector3 plus(const Vector3& a, const Vector3& b, float times) { return {canonical(a.x + canonical(b.x * times)), canonical(a.y + canonical(b.y * times)), canonical(a.z + canonical(b.z * times))}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float length(const Vector3& v) { return canonical(std::sqrt(canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z)))); }
Vector3 hardly_one_long(const Vector3& v) { return scaled(v, canonical(1.0f / canonical(length(v) + 0.0001f))); }

bool find_joint(const CEntity& own, const StringId& name, Matrix& out) {
    CComponent* const model = own.way(Way::kModelUpdater);
    if (!model) return false;
    out = scale_matrix(1, 1, 1);
    if (DrawnModel* const drawn = model->drawn_model()) drawn->joint_place(name, out);
    return true;
}
const StringId& ring() { static const StringId its("C02_HeadRing_SKN"); return its; }

Vector3 angles_along(const Vector3& way) {
    constexpr float kHardlyOne = 0x1.fff2e4p-1f;
    const float by = canonical(1.0f / canonical(length(way) + 0.0001f));
    float share = canonical(kHardlyOne * canonical(way.x * by));
    if (plane::whole(share) > plane::kOne) share = 1.0f;
    else if (std::bit_cast<uint32_t>(share) > 0xBF800000u) share = -1.0f;
    const Vector3 about{canonical(0.0f * way.z - 0.0f * way.y), canonical(0.0f * way.x - way.z), canonical(way.y - 0.0f * way.x)};   // whole, for the sign of a zero
    return angles_of(turn_about(about, crt::f32_acos(share)));
}

void lay(HeldEffect& laser, const Vector3& from, const Vector3& to) {
    const Vector3 along = minus(to, from);
    laser.set_place(from);
    laser.set_angles(angles_along(hardly_one_long(along)));
    laser.m_object.set_scale({length(along), kThick, kThick});
}

}  // namespace msr::game::laser_show
