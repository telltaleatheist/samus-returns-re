// Where a drop comes from. docs/drops.md, "It flies out".
#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/vector2.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/flying_drops.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

namespace {

void add(Vector3& to, const Vector3& more) { to = {canonical(to.x + more.x), canonical(to.y + more.y), canonical(to.z + more.z)}; }

// By what its settings say of all that it drops. FIX (A): nothing for a part without settings, which the original reads through null.
void add_offset_of_all(Vector3& to, const CEntity& from, const Vector3& angles) {
    const CDropComponent* const part = drop_of(from);
    if (const auto* const its = part ? static_cast<const CCharClassDropComponent*>(part->settings) : nullptr) add(to, turned(its->m_drop_offset, angles));
}

// Of the point that made it. @ 0x005468AC
CSpawnGroupComponent* group_of(const CEntity& creature) {
    const CSpawnPointComponent* const point = point_of(creature);
    return point ? point->spawn_group() : nullptr;
}

}  // namespace

void fly_out(const DropAsked& asked) {
    if (asked.kind == DropKind::kDna) return log_once("Metroid DNA that a creature drops isn't ported");
    const CEntity& from = *asked.from;
    ObjectPlace its = from.place;
    Vector3 at = its.place(), angles = its.angles();
    if (const CEntity* const target = target_of(from)) at.z = target->place.place().z;
    if (asked.joint == StringId("")) {
        if (auto* const moves = static_cast<CEnemyMovement*>(from.way(Way::kEnemyMovement))) {
            Collider* collider = moves->collider();
            if (!collider) collider = moves->usual_collider();
            if (collider) {
                const Matrix whole = collider->m_shape ? product(collider->m_place, collider->m_shape->m_place) : collider->m_place;   // 0x001FDFD0
                at = {whole.rows[0][3], whole.rows[1][3], whole.rows[2][3]};
            }
        }
        add(at, asked.offset);
    } else if (CComponent* const model = from.way(Way::kModelUpdater)) {
        DrawnModel* const drawn = model->drawn_model();
        if (Matrix joint; drawn && drawn->joint_place(asked.joint, joint)) {   // @ 0x0019DFBC
            at = placed(joint, {0, 0, 0});
            angles = angles_of(joint);
            add(at, turned(asked.offset, angles));
        }
    }
    add(at, asked.raw_offset);
    add_offset_of_all(at, from, angles);
    flying_drops().start(asked, at, group_of(from));
}

void fly_out_from(const DropAsked& asked, const Vector3& place, const Vector3& angles) {
    Vector3 at = place;
    add_offset_of_all(at, *asked.from, angles);
    DropAsked how = asked;
    how.raw_offset = {0, 0, 0}, how.attracted = false;
    how.taken_at_once = asked.fades, how.fades = false;   // the original's slip
    flying_drops().start(how, at, group_of(*asked.from));
}

DropDirections open_directions(const CEntity&, const Drops&) { return {}; }

}  // namespace msr::game
