// What the Diggernaut's attacks with lasers have in common: where these begin, and how one is laid from there to a place. docs/diggernaut.md, "Its lasers".
#pragma once
#include "game/base/string_id.h"
#include "game/math/matrix.h"
#include "game/math/vector3.h"

namespace msr::game {

class CEntity;
class CFXComponent;
struct HeldEffect;

namespace laser_show {

constexpr float kThick = 5.0f, kSeen = 0.25f;        // of a laser that doesn't burn yet: its size across, and how much is seen of it

CFXComponent* effects_of(const CEntity* entity);
// Of that kind, or null. FIX (A): the original writes through null in most places.
HeldEffect* model_effect(CFXComponent& effects, const StringId& name);
HeldEffect* of_particles(CFXComponent& effects, const StringId& name);

Vector3 plus(const Vector3& a, const Vector3& b, float times);
Vector3 minus(const Vector3& a, const Vector3& b);
float length(const Vector3& v);
Vector3 hardly_one_long(const Vector3& v);

// The joint; all zeros and ones without it. False without a model. 0x0019DFBC
bool find_joint(const CEntity& own, const StringId& name, Matrix& out);
const StringId& ring();                              // the joint of its head where all of them begin

Vector3 angles_along(const Vector3& way);            // of what points along x at rest. In 0x00517630, 0x00433D94
void lay(HeldEffect& laser, const Vector3& from, const Vector3& to);   // one that doesn't burn. The same

}  // namespace laser_show
}  // namespace msr::game
