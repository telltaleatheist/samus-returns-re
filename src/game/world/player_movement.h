// What Samus and the ball share of how they move. docs/movement.md, "The classes".
#pragma once
#include <cstdint>

#include "game/math/vector2.h"
#include "game/world/character_movement.h"
#include "game/world/entity.h"
#include "game/world/player_stick.h"

namespace msr::game {

struct Block;
struct Hit;

// vtable 0x006CEA6C. The original gives it no create function.
class CPlayerMovement : public CCharacterMovement {
 public:
    static CClass s_class;   // @ 0x00799E78
    static void declare(Declare<CPlayerMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CPlayerMovement() = default;                                     // @ 0x002DEF1C
    void start() override;                                           // @ 0x002DCD28
    void step(float delta) override;                                 // @ 0x002DEEF8
    void take_step(float delta) override;                            // @ 0x002DCF14
    void stop(bool starts_action) override;                          // @ 0x002DCD54
    // It takes over what the one before stands in and on, and how long that one was in the air or on the ground. @ 0x002DCF78, 0x0032A1B0
    void begins_to_play(CEntity* before) override;
    void player_is_reset(Blackboard& kept) override;                 // @ 0x002DD93C
    void level_changed() override;                                   // @ 0x002DD950
    void use_collider(Collider* to) override;                        // takes the layers of a player's from the one before. @ 0x002DD97C
    void ground_changed() override;                                  // @ 0x002DEB20

    void happened(int16_t kind);                                     // an action's events 33 and 37. @ 0x002DD5A8

    virtual void let_run(bool on) = 0;                               // vtable +0x120
    virtual bool is_jumping() const { return false; }                // off the ground, and holds on to nothing. vtable +0x124; both have their own
    virtual Collider* harmed_collider() { return collider(); }       // vtable +0x15C, for a trigger that harms; null: it doesn't. @ 0x001EB9F8
    virtual void choose_hittable();                                  // vtable +0x154. @ 0x002DECC8
    virtual void landed() = 0;                                       // vtable +0x144
    virtual void lives_again() {}                                    // vtable +0x14C, her life part came alive
    virtual void thrown(const Vector3& way, const CEntity* /*by*/) { set_speed(way); }   // by whose hit, or null. vtable +0x148
    // Down from there with its collider, at most so far: where it is then, and what it touches. Without anything there: that place. vtable +0x9C
    virtual Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch* touch) = 0;
    virtual void dies() {}                                           // vtable +0x150. @ 0x002DEEF4
    virtual void input_ends() {}                                     // vtable +0x134, her input part hears nothing from now on
    virtual void input_begins() {}                                   // vtable +0x138, or hears again

    bool stick_is_forced() const { return m_stick_is_forced; }       // @ 0x005E56F4
    // By name: "SetRunEnabled", "StartForcedAnalogInput", "StopForcedAnalogInput".
    void set_run_enabled(bool on) { let_run(on); }                   // @ 0x002DCDE4
    void force_stick(float x, float y) { m_stick_is_forced = true, m_stick = {x, y}; }   // @ 0x002DE100
    void free_stick() { m_stick_is_forced = false, m_stick = {0, 0}; }                   // @ 0x002DDD74

    // How fast a hit throws them who look along these angles: backwards and up. @ 0x002DEB50
    Vector3 impact(const Vector3& angles, const Hit& hit) const;

    StickNow stick_now() const;                                      // its own, or the one that is forced on it; inline at 0x002C50D8

    float m_stick_x = 0;                             // +0x1F4, in the last step
    float m_stick_y = 0;                             // +0x1F8
    // +0x1FC not kept, 12 bytes: the other stick's in the last step, and -0.3
    bool m_ground_turns = false;                     // +0x208, what it stands on turns, and it with that
    float m_ground_angle = 0;                        // +0x20C, how that lay in the last step
    float m_ground_radius = 0;                       // +0x210
    bool m_stick_is_forced = false;                  // +0x214
    Vector2 m_stick{0, 0};                           // +0x218, in place of the real one's
    float m220 = 0;                                  // +0x220, seconds in which the stick doesn't move her in the air; they run out while there is a level
    float m_impact_x = 500;                          // +0x224, the speed that a hit gives her
    float m_impact_y = 1500;                         // +0x228
    float m_impact_air_y = 1000;                     // +0x22C, in the air
    float m_hard_impact_x = 500;                     // +0x230
    float m_hard_impact_y = 1500;                    // +0x234
    float m_hard_impact_air_y = 1000;                // +0x238
    EntityHandle m_uses;                             // +0x23C, whose smart object it stood on last
    Collider* m_hittable = nullptr;                  // +0x240, the first of its colliders that is marked and can be hit as a player's

    // The stick doesn't move it in the air. vtable +0x160. @ 0x005AB1C0
    virtual bool cannot_steer() const;

    // To the right, as long as the Metroid Queen roars, and harder and harder for the first two seconds. What carries it to the left counts no more, nor does its speed that way if the wind `stops` it. @ 0x002DD6F0
    void blown_by_wind(StepFrame& frame, float delta, bool stops);

 protected:
    static float turn_of(const Collider& of);                        // about z
    void see_if_ground_turns();                                      // once it is known what it stands on. @ 0x002DDD08
    // Round ground takes it along, by as much as it turned since the last step: that much. @ 0x002DD7F4
    float turn_with_ground(float seconds);
    void stand_on(const Collider* which);                            // a smart object is told. @ 0x002DD420
    // It is the top of a block that breaks under its weight, so it doesn't hold it. While time is slow it does. @ 0x005AB214
    bool gives_way(const Touch& touch, Block** which = nullptr) const;
    void drop(float seconds);                                        // off the ground, as if since that long; inline in the original
    bool is_over_gap();                                              // @ 0x002DE6F4

 private:
    Collider* hittable_collider();                                   // vtable +0x158. @ 0x005AB318
};

}  // namespace msr::game
