// Where a player appears in a level: an entity of the level's list that has this part. docs/level-loading.md, "The start point".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr::game {

class Collider;
class ScenarioEntities;
class Space;

// vtable 0x006D5418
class CStartPointComponent : public CComponent {     // @ 0x0038BC24, 0x0038BA68
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0079B2B8
    static void declare(Declare<CStartPointComponent>&) {}           // @ 0x0038BADC
    const CClass* get_class() const override { return &s_class; }

    void set_scenario_params(MemoryStream& given) override;          // @ 0x0038BAE0
    int32_t call(FunctionCall& given) override;                      // @ 0x0038BBAC
    void arrived(CEntity& player);                                   // someone was put there. @ 0x0014C0C0

    String on_teleport;                              // +0x30, a script's function
    String camera;                                   // +0x44, the level's, that looks from then on
    bool camera_at_once = true;                      // +0x58
    bool to_ground = false;                          // +0x59, the player is put on the ground below it
    bool m5A = false;                                // +0x5A, not known
};

// The place itself, or that on the ground when some is less than 1,000 below, higher by how far the entity's model reaches down. @ 0x001F923C, which
// takes the entity's own place when it is given none
Vector3 ground_under(const CEntity& entity, const Vector3& place);

// Puts it at that landmark of the level, turned as that is. False when the level has none of the name. In 0x0023EF34
struct AtLandmark {
    Vector3 offset{0, 0, 0};
    bool to_ground = false;                          // with its collider down to what is less than 1,000 below
    bool stops = false;
    bool camera_too = false;                         // that is there at once
};
bool put_at_landmark(CEntity& entity, const char* landmark, const AtLandmark& how);

// While the level is loaded: there with its colliders, and nobody else is told. The shape of the camera's that holds the place, or null.
Collider* put_at_start(CEntity& player, const CEntity& start, Space& cameras);   // 0x00131C94 to 0x00131CEC
// Once it is loaded: put there, turned as the start point is, and stopped.
void start_at(CEntity& player, CEntity& start);      // 0x0012FB94 to 0x0012FEE8

// The nearest in the level to there, without those whose name begins with "ST_DEBUG_"; null without any. @ 0x001BB25C
const CEntity* nearest_start_point(const ScenarioEntities& level, const Vector3& to);

}  // namespace msr::game
