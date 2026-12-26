#include "game/world/flying_pieces.h"

#include <iterator>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_steps.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fake_physics_movement.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

namespace {
float share() { return canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f); }
}  // namespace

void fly_off_in_pieces(const CEntity& from, const StringId& actor, int count, const Vector3& least, const Vector3& most) {
    static const StringId kShapes[] = {StringId("OB_TrozoCarne01"), StringId("OB_TrozoCarne03"), StringId("OB_TrozoCarne05"), StringId("OB_TrozoCarne06")}, kJoint("DC_Ice");
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    for (int i = 0; i < count; ++i) {
        CEntity* const piece = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
        if (!piece) continue;
        Vector3 at = from.place.place();
        if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(piece->way(Way::kModelUpdater))) {
            place_of_joint(*piece, kJoint, &at);
            const float drawn = share();
            const size_t shape = drawn < 0.25f ? 0 : drawn < 0.5f ? 1 : drawn < 0.75f ? 2 : 3;
            for (size_t each = 0; each < std::size(kShapes); ++each) model->show_part(kShapes[each], each == shape);
        }
        piece->place.put_at(at), piece->was_placed = true;
        auto* const flies = dynamic_cast<CFakePhysicsMovement*>(piece->way(Way::kMovement));
        if (!flies) continue;
        const auto between = [](float a, float b) { return canonical(a + canonical(share() * canonical(b - a))); };
        const float x = between(least.x, most.x), y = between(least.y, most.y), z = between(least.z, most.z);
        flies->m_flies = {x, y, z};
        flies->m_lasts = 2.0f;
        flies->m_bounces = true;
        flies->m_most_meetings = 1;
        flies->m_presses = 0.6f;
        flies->m_turns = {5, 5, 0};
    }
}

}  // namespace msr::game
