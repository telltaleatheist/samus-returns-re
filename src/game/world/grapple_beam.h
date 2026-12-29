// The Grapple Beam as it flies: an actor of its own, whose movement this is. docs/grapple-beam.md, "The beam".
#pragma once
#include <cstdint>
#include <vector>

#include "game/world/grapple_point.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

class CGrappleBeamGun;
struct HeldModel;
struct PoolItem;
class CSamusMovement;

// vtable 0x006DE39C
class CCharClassGrappleBeamComponent : public CCharClassWeaponMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x70;
    static CClass s_class;   // @ 0x0078F514
    static void declare(Declare<CCharClassGrappleBeamComponent>& d);   // @ 0x0042C9E8
    const CClass* get_class() const override { return &s_class; }

    float m_damage = 0;                              // +0x6C; nothing reads it: the gun's own counts
};

// vtable 0x006D6014
class CGrappleBeamComponent : public CWeaponMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3AC;
    static CClass s_class;   // @ 0x0078F620
    static void declare(Declare<CGrappleBeamComponent>& d);          // @ 0x0039988C
    const CClass* get_class() const override { return &s_class; }

    CGrappleBeamComponent();                                         // @ 0x0039AB8C
    ~CGrappleBeamComponent() override;                               // @ 0x0039AD14

    // What it does, each a state with that number. kNone: it wants no other.
    enum class State : uint8_t { kUnset = 0, kRests = 1, kFliesOut = 2, kHolds = 3, kComesBack = 4, kNone = 5 };

    void pre_begin_play() override;                                  // it rests. @ 0x00399608
    void turned_off() override;                                      // @ 0x00397F24
    void step(float delta) override;                                 // @ 0x0039A760

    bool rests() const { return m_state == State::kRests; }
    bool holds() const { return m_state == State::kHolds; }
    bool may_fly() const { return rests() || m_state == State::kComesBack; }   // @ 0x005BB3F8
    void fly();                                                      // if it may. @ 0x0039A884
    void shorten(float most) { m_length = m_seen_length = most < m_length ? most : m_length; }   // in 0x004366C8
    void rest() { want(State::kRests); }                             // whatever it does. @ 0x00397EFC
    // The fire button is let go: it comes back, or, if it holds something, may let go of it from its next step on. And it is pressed again. @ 0x0039983C, 0x0039992C
    void button_let_go();
    void button_pressed() { m_lets_go = false; }
    void ask_to_let_go() { m_lets_go = true; }                       // as soon as her action lets it. In 0x00399214
    // A wall is between what it holds and her. `anew`: from her muzzle as it is now, which she asks for as she is first drawn to a point (0x00436454). @ 0x00399F74
    bool is_shut_off(bool anew);
    void let_go();                                                   // of what it holds, and comes back. @ 0x0039A718
    void come_back();                                                // the same, and also if it still flies. @ 0x0039A834
    std::vector<Matrix> places_of_pieces() const;                    // inline at 0x0039A8C8
    CGrapplePointComponent* held() const { return static_cast<CGrapplePointComponent*>(m_held.get()); }   // null without one

    CGrappleBeamGun* m_gun = nullptr;                // +0x2E8, whose it is
    EntityHandle m_samus;                            // +0x2EC

    // +0x2AC not kept, 4 bytes: the class of the machine that has its states
    // +0x2B0 not kept, 4 bytes: whose machine that is
    State m_state = State::kUnset;                   // +0x2B4, there a pointer to one of the four
    // +0x2B8 not kept, 40 bytes: the one before, and a list of the four
    State m_wanted = State::kNone;                   // +0x2E0
    bool m_steps = false;                            // +0x2E4, a state's step runs: another state comes only after it
    // +0x2E5 not kept, 2 bytes: with one of them it waits outside of a step too; nothing sets them
    float m_length = 0;                              // +0x2F0
    float m_seen_length = 0;                         // +0x2F4, shorter where it met something
    ObjectRef m_held;                                // +0x2F8, the point that it holds
    // +0x2FC not kept, 144 bytes: the four states
    float m_held_for = 0;                            // +0x38C, seconds
    bool m_has_met = false;                          // +0x390, so it comes back
    bool m_lets_go = false;                          // +0x391, as soon as her action lets it
    float m_piece_size = 0.65f;                      // +0x394
    StringId m_first_effect{"inigrapplebeam"};       // +0x398, of hers, while it is out
    StringId m_end_effect{"end"};                    // +0x39C, of its own, where it ends
    HeldModel* m_piece = nullptr;                    // +0x3A0, what all of it is made of
    std::vector<PoolItem*> m_pieces;                 // +0x3A4, with their count at +0x3A8: as many as the longest beam needs, null until one is seen

 private:
    void want(State to);                                             // at once, outside of a step
    void change();                                                   // @ 0x006A77D4
    void step_states(float delta);                                   // @ 0x006A78C8
    void begins(State now);                                          // @ 0x00399194, 0x00399274, 0x003988A0, 0x0039991C
    void ends(State before);                                         // @ 0x003984B4
    void fly_out(float delta);                                       // @ 0x00398758
    void hold(float delta);                                          // @ 0x00398514
    void fly_back(float delta);                                      // @ 0x00399938

    void start_at_muzzle();                                          // and the way she aims. @ 0x00399994
    void reach_to(const Vector3& at);                                // its way and length from here to there
    void look_behind();                                              // for what is between her and her muzzle. @ 0x00399BB8
    // What it meets on that line. `far`: how long it is now of the line's `most`. `flies`: it comes back once it is as long as that. @ 0x003988D0
    void look(const Vector3& from, const Vector3& to, float far, float most, bool flies);
    bool meet(const Vector3& way_there, const Touch& touch);         // false: it flies on. @ 0x00397FD4
    void take_hold(const Touch& touch, CGrapplePointComponent& point);   // or not, and comes back. @ 0x00399D94
    void hang_on(CGrapplePointComponent& point);                     // @ 0x0039A2DC
    void drop_held();                                                // inline at 0x00399194, 0x003984B4
    void let_go_if_asked();                                          // @ 0x00399A7C
    bool stays_held() const;                                         // her action says so, or she stands in something. Inline at 0x00399A7C, 0x00398514
    // A line that passes near a point to swing from takes it, if she moves or pushes the stick that way. @ 0x005BB468
    enum class Near : uint8_t { kNone, kPoint, kHelper };
    bool swings_to(const Touch& touch, Near what, const CGrapplePointComponent* point) const;

    Vector3 end_at(float length) const;                              // @ 0x005BB420
    void show(bool on);                                              // @ 0x00397F2C
    void drop_pieces();                                              // inline in both
    void draw();                                                     // @ 0x0039A8C8
    void make_piece();                                               // @ 0x0039932C
};

}  // namespace msr::game
