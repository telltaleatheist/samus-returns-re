// What Samus does when a Metroid dies: she stands still, holds out her hand for its DNA and takes it in. docs/alpha.md, "Its DNA".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/world/entity.h"

namespace msr::game {

// A part of hers. vtable 0x006D8D20. Left out: the scene of the death before it, for which she and the creature are put where there is room (0x003BE2E0, 0x003BFA68), what the HUD shows
// and hides meanwhile, and the music (0x0057A988).
class CADNScannerUserComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x244;
    static CClass s_class;   // @ 0x0077B56C
    static void declare(Declare<CADNScannerUserComponent>& d);       // @ 0x003C0140
    const CClass* get_class() const override { return &s_class; }

    CADNScannerUserComponent() = default;                            // @ 0x003C279C

    void pre_begin_play() override;                                  // @ 0x003BFCF0
    void renew() override;                                           // @ 0x003BFC8C
    void begins_to_play(CEntity*) override {}                        // @ 0x003BFE5C
    void step(float delta) override;                                 // @ 0x003C2634
    void happened(int16_t kind);                                     // of an action: 43. vtable +0x74. @ 0x003C046C

    // By a script, as a creature that has DNA dies. @ 0x003C1884
    void creature_dies(CTypedObject* creature);
    void death_camera_is_over() {}                                   // by one, too. @ 0x003C2014
    void begin_for(CEntity& creature);                               // @ 0x003C1614
    void dna_is_there(CEntity& dna);                                 // it came out of that. @ 0x003BEF04
    void dna_came();                                                 // to her hand. @ 0x003C124C
    Vector3 hand() const;                                            // where it flies to. @ 0x005BDB64
    void let_go() { m_goes_in = 0.5f; }                              // as the last DNA that a seal needs is hers; the lower screen says so once it has shown which seal (0x00480128), which isn't ported. @ 0x003C2004
    bool is_busy() const { return m_state != State::kNone && m_state != State::kIdle; }   // ours alone
    // Whether she has as much DNA as the seal that is next needs, with so many more. @ 0x005BE2D0
    bool has_enough(int32_t more) const;

    enum class State : int32_t { kIdle = 1, kCreatureDies = 2, kDnaIsThere = 3, kHoldsOut = 4, kTakesIn = 5, kSeesSeal = 6, kHasEnough = 7, kNone = 8 };

    // +0x30 not kept, 8 bytes: its states' machine
    State m_state = State::kNone;                    // +0x38, there a pointer to one of seven
    // +0x3C not kept, 40 bytes: the one before, and a list of them
    State m_next = State::kNone;                     // +0x64, kNone for none
    bool m_steps = false;                            // +0x68, one of them steps now, so the next one waits
    // +0x69 not kept, 271 bytes: a flag with which it waits outside of a step too, which nothing found sets, the seven, and what the scene of the death needs
    float m_for = 0;                                 // +0x178, seconds of what she does
    bool m_camera_is_back = false;                   // +0x17C
    float m_creature_gone_for = 0;                   // +0x180, seconds
    // +0x184 not kept, 12 bytes: how far into the action she holds, written only, and 4 bytes not known
    float m_takes_for = 0;                           // +0x190, below 0 once that has begun
    bool m_took = false;                             // +0x194
    float m_near = 0;                                // +0x198, so near, squared, she draws at it
    bool m_draws = false;                            // +0x19C
    // +0x19D not kept, 43 bytes: whether the music stays, and what the scene of the death needs
    EntityHandle m_creature;                         // +0x1C8
    EntityHandle m_dna;                              // +0x1CC
    StringId m_defeated{""};                         // +0x1D0, by which the dead are counted
    StringId m_group{""};                            // +0x1D4, of the spawn point that made the creature
    // +0x1D8 not kept, 56 bytes: what the scene of the death needs
    int32_t m_seal_step = 0;                         // +0x210, of kSeesSeal: it gets dark, the seal is shown, it gets dark again
    float m_seal_for = 0;                            // +0x214, seconds
    float m_seal_seconds = 0;                        // +0x218, of the camera's file
    bool m_seal_is_known = false;                    // +0x21C
    // +0x21D not kept, 27 bytes: what the scene of the death needs
    bool m_counted = false;                          // +0x238
    float m_ends_in = 0;                             // +0x23C, seconds
    float m_goes_in = 0;                             // +0x240, seconds

 private:
    void go_to(State next);                          // at once, but for a step
    void enter_next();                               // @ 0x006A7A44
    void enter(State before);
    void leave();
    void step_state(float delta);

    void begin_idle(State before);                   // @ 0x003BE9D4
    void end_idle();                                 // @ 0x003BE1FC
    void step_dna_is_there(float delta);             // @ 0x003C1934
    void begin_holding_out();                        // @ 0x003C0294, 0x003BEC18
    void step_holding_out(float delta);              // @ 0x003BFE60
    void step_taking_in(float delta);                // @ 0x003BF27C
    void end_taking_in();                            // @ 0x003BF134
    void begin_seeing_seal();                        // the first DNA in the first level leads her there. @ 0x003C0FE4
    void step_seeing_seal(float delta);              // @ 0x003C08BC
    void end_seeing_seal();                          // @ 0x003C0794
    void begin_has_enough();                         // @ 0x003C03F0
    void step_has_enough(float delta);               // @ 0x003C0014

    void point_hand(const StringId& action, float seconds, const Vector2& way);
    Vector2 way_to_creature() const;                 // or to the DNA, when that is gone
    void show(const StringId& effect);
    void take();                                     // she has it
    void keep_game() const;
    void camera_back(bool at_once);                  // @ 0x003BED90
};

// How far into an action of that length, in which her hand goes round once, it points that way. ahead: how much of the way that she looks is x. @ 0x003C1464
float seconds_toward(const Vector2& way, const Vector3& angles, float ahead, float whole);

// Samus's, or null.
CADNScannerUserComponent* dna_taking_of(const CEntity& entity);

// It comes out of a dead Metroid, from that joint or, without one, its middle. In 0x005469C8, and 0x00546590
void leave_dna(const CEntity& creature, const StringId& joint, const Vector3& offset);

}  // namespace msr::game
