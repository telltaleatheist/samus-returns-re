// Where creatures come from: an entity of the level's list that has this part makes one when its group (spawn_group.h) says so. docs/spawning.md.
#pragma once
#include <memory>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

class Collider;
class CSpawnGroupComponent;
class Shape;
class Space;

// Whether a pause is one: the original compares the bits with those of 1.2e-7.
bool is_any_time(float seconds);

// vtable 0x006D538C
class CSpawnPointComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0079A8A4
    static void declare(Declare<CSpawnPointComponent>& d);           // @ 0x0038A50C
    const CClass* get_class() const override { return &s_class; }

    CSpawnPointComponent();                                          // @ 0x0038B738
    ~CSpawnPointComponent() override;                                // @ 0x0038B898

    void set_scenario_params(MemoryStream& given) override;          // @ 0x0038A608
    int32_t call(FunctionCall& given) override;                      // @ 0x0038B35C
    // The actor file has a user more. One with a group leaves that to it. @ 0x0038AE3C
    void entered(ScenarioEntities&) override;
    void left(ScenarioEntities&) override;                           // @ 0x0038AF34
    void use_file();                                                 // @ 0x0038B050
    void let_file_go();                                              // @ 0x0038B1C0

    void activate();                                                 // @ 0x0038B2CC
    void deactivate();                                               // @ 0x00389D00
    const char* group() const;                                       // its name. @ 0x005E5A24
    CSpawnGroupComponent* spawn_group() const;                       // or null. @ 0x00217048

    void stay_within(Shape& shape);                                  // what it makes: a shape of the level's list, which deletes it. @ 0x0038AC48
    void fight_within(Shape& shape);                                 // the same, a shape that its AI asks about. @ 0x0038A128

    // So many seconds after its group began; below 0: whenever that was. @ 0x00389D90
    virtual bool may_make(float since_began);                        // vtable +0x80
    // Puts one where it is, or on the ground under that, and into the scenario. Null when none is to be had. @ 0x00204514
    // Virtual for the test's sake alone.
    virtual CEntity* make();
    void died(const CEntity& creature);                              // what it made. @ 0x0038A35C

    StringId makes;                                  // +0x30, an actor file
    // +0x34 not kept, 4 bytes: what it makes is called: its own name, _ and the actor file's
    EntityHandle m_group;                            // +0x38, the entity that has it
    StringId m_first_action;                         // +0x3C, of what it makes
    // +0x40 not kept, 20 bytes: a function that is asked first; no level of the cartridge has one
    String m_tells;                                  // +0x54, a function of the level's script, which gets the two entities
    bool m_on_ground = false;                        // +0x68
    bool m_needs_room = false;                       // +0x69, no one may stand there
    float m_not_before = 0;                          // +0x6C, seconds after its group began
    int32_t m_most = -1;                             // +0x70, of a group that makes one after the other; below 0: any number
    std::unique_ptr<Collider> m_area;                // +0x74, a shape of the level's list that what it makes fights in: CAIComponent::is_inside_spawn_shape
    // +0x78 not kept, 4 bytes: a space with that alone
    std::unique_ptr<Collider> m_edge;                // +0x7C, the same for what stops what it makes, besides the level
    std::unique_ptr<Space> m_within;                 // +0x80, that this is in
    StringId m_route;                                // +0x84, the shape within whose corners it walks (NavMesh::route)
    bool m_is_kept = false;                          // +0x88, on the blackboard, whether it is on
    StringId m_was_on;                               // +0x8C, by this name
    bool m_died = false;                             // +0x90, what it made
    int32_t m_count = 0;                             // +0x94, how many it made, less those that were taken away alive
    EntityHandle m_last;                             // +0x98, that it made

 protected:
    int m_uses = 0;                                  // ours alone: how often use_file() found the file. FIX (bug)
    void came(CEntity& creature);                    // @ 0x0020F708

 private:
    void turn(bool on);                              // its entity, and on the blackboard
    bool has_room() const;                           // in 0x00389D90
};

// The point that made it, or null. Inline in 0x00387E98 and 0x002C1148
CSpawnPointComponent* point_of(const CEntity& creature);

// vtable 0x006DECBC
class CFleechSwarmSpawnPointComponent : public CSpawnPointComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0078F1D8
    static void declare(Declare<CFleechSwarmSpawnPointComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    void prepare() override;                                         // @ 0x00430D90
    // With the Gravity Suit it is off, and looks so. Else not while leeches are at Samus, nor for its group's pause after. @ 0x00430C14
    bool may_make(float since_began) override;

    ObjectRef m_leeches;                             // +0x9C, her part for those that suck at her
};

}  // namespace msr::game
