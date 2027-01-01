// How Samus, the ball and the enemies move: the collider that counts, standing on the ground, and what a wall does to their speed.
// docs/movement.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/collision/mover.h"
#include "game/graphics/object_place.h"
#include "game/world/action_asked.h"
#include "game/world/movement.h"

namespace msr::game {

class Collider;
class Shape;
class CCollisionComponent;

// One step on its way: where the entity stands, how it is carried, and where it comes to.
struct StepFrame {
    static constexpr uint32_t k3dsSize = 0x114;
    float seconds = 0;                               // +0x00
    ObjectPlace from;                                // +0x04
    Vector3 m60{0, 0, 0};                            // +0x60, a way, for the mover's Motion::m40
    Vector3 carried{0, 0, 0};                        // +0x6C, by its animation or what it stands on
    Matrix turn = scale_matrix(1, 1, 1);             // +0x78, that its animation turns it by
    ObjectPlace to;                                  // +0xB8, the start at first

    // Where it would be if nothing were there: scale, speed and what is added to the speed in a second count. @ 0x0032A6BC
    void go(float scale, const Vector3& speed, const Vector3& added);
    void put(CEntity& entity) const;                 // there. @ 0x0032A9B4
};

// vtable 0x006D15E0. The original gives it no create function. Made by 0x0032BEC8.
class CCharacterMovement : public CMovementComponent,   // +0x00
                           public MoveListener {        // +0x1CC, there four words: this and its functions
 public:
    static CClass s_class;   // @ 0x007915EC
    static void declare(Declare<CCharacterMovement>&);
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override { find_collider(); }                  // @ 0x0032BEBC
    // Lets the smart object go and forgets what crushed it before, too. @ 0x0032BC60
    void step(float delta) override;
    void air_changed() override;                                     // @ 0x0032A180
    void take_step(float delta) override;                            // @ 0x0032A0AC
    void stop(bool starts_action) override;                          // @ 0x00329F28

    virtual void find_collider();                                    // vtable +0xF0. @ 0x0032A114
    virtual Collider* usual_collider();                              // vtable +0xFC, "Character". @ 0x005AFDDC
    virtual void use_collider(Collider* to) { m_usual = to; }        // vtable +0x100. @ 0x0032A6B0
    virtual void ground_changed();                                   // vtable +0x104, on_ground did. @ 0x0032B4A0

    // The depth of the ground that it is on, or far below it while it flies. vtable +0x98. @ 0x00329E08
    virtual void find_ground_height(StepFrame& frame);

    // Puts it there: on the ground when there is some just below, at that ground's depth. vtable +0xA8. @ 0x00329F50
    virtual void stand_at(const Vector3& place);
    // The ground straight below, from a little above down to so far under the place; it is kept as a contact. @ 0x00345F14
    bool find_ground_below(const Vector3& place, float depth, Vector3* at);

    // Its collider, put where it is now. @ 0x001EB9FC
    Collider* collider();
    float half_side() const;                                         // the greater side's of that; 0 without one. @ 0x005AFD78
    virtual ActionAsked fall_end() const;                            // vtable +0x10C, on the ground again. @ 0x0032B57C
    ActionAsked to_run(bool only_after) const;                       // what its action's "To Run" says. @ 0x0032A308
    virtual void fall_ended() {}                                     // vtable +0x114, as what fall_end() says starts. @ 0x0032A6B8
    void end_fall();                                                 // vtable +0x110, after a step. @ 0x0032A204

    // Moves the place, in three tries at most, to one where a shape touches none of those layers: hers, or, for null, its usual collider's. False, and the
    // place as it was, when there is none, or without a level. vtable +0xD4. @ 0x005AF6BC
    bool find_room(Vector3& place, uint16_t layers, Shape* shape = nullptr);

    // The mover's listener, vtable +0xF4 and +0xF8 of the classes that derive from it. For each contact here: what goes into it is lost, of the
    // speeds the mover goes on with and of the speed that it keeps. @ 0x0032B3FC
    bool touched(const Touch& touch, const MoveRound& round) override;
    // The first part of that, for all classes: the mover's own speeds alone. @ 0x0032AEBC
    void stop_way_into(const Touch& touch, const MoveRound& round) const;
    void keep_smart_object(const MoveRound& round);                  // the nearest contact with one, of the first round. @ 0x0032B740
    // Two contacts of a move from both sides: what crushes it is remembered for a little. @ 0x0032B924
    void find_crushing(const MoveState& state);

    struct Crushing {
        static constexpr uint32_t k3dsSize = 8;
        Handle<Collider> by;                         // +0x00
        float seconds = 0;                           // +0x04, that are left
    };

    Touch smart_object;                              // +0x178, of the last step
    bool on_ground = false;                          // +0x1B0
    bool was_on_ground = false;                      // +0x1B1
    bool fall_has_no_end = false;                    // +0x1B2, the action forbade it: "Ignore Fall End"
    float m1B4 = 0;                                  // +0x1B4, how long she still looks for a gap to fall into (0x2C9DC0)
    // +0x1B8 not kept, 4 bytes: the mover, a function here
    Collider* m_usual = nullptr;                     // +0x1BC
    Collider* m_by_action = nullptr;                 // +0x1C0, that its action asks for
    uint16_t stopping = 1;                           // +0x1C4, the layers that stop it
    uint16_t stopping_too = 1;                       // +0x1C6, in one other case
    uint16_t m1C8 = 1;                               // +0x1C8
    std::vector<Crushing> crushed_by;                // +0x1DC

    const Shape* shape() const;                      // of the collider that counts; null without one. In 0x00371684

 protected:
    CCollisionComponent* colliders() const;          // entity +0x1A0, or null
    // For a contact with an enemy, or in the air something frozen, below it or beside it: that can crush it. @ 0x005AFDFC
    bool can_crush(const Touch& touch) const;
    bool is_crushed_by(const Touch& touch) const;                    // it is remembered. @ 0x005AFCEC
    void remember_crushing(const Handle<Collider>& by, float seconds);   // for that long at least. @ 0x0032A524

 private:
    void count_crushing(float delta);                // @ 0x0032ABD0
    void take_collider_of_action();                  // what its tag "Change Character Collider" names. A part of 0x0032BC60
    void finish_fall();                              // inline at 0x0032B4D4 and 0x0032A260
};

}  // namespace msr::game
