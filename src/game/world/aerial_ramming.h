// A flying boss rams Samus: it warns, flies at the place where she is on a path of its own, and brakes. Alphas, and Gammas too. docs/alpha.md, "The ram".
#pragma once
#include <cstdint>

#include "game/math/matrix.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

struct LevelPath;
struct NavigationOrder;

// vtable 0x006DD970
class CCharClassAerialRammingAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xEC;
    static CClass s_class;   // @ 0x0077BA3C
    static void declare(Declare<CCharClassAerialRammingAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCharClassAerialRammingAttack() = default;       // @ 0x0041D3F8

    StringId m_turn{""};                             // +0x84, the action when she is behind it; empty: it doesn't turn
    StringId m_end{""};                              // +0x88, when it is past her
    StringId m_impact{""};                           // +0x8C, when something stops it
    float m_least_above = -1.0f;                     // +0x90, how far below it she must be; as the next three, 0 or less for any
    float m_most_above = -1.0f;                      // +0x94
    float m_least_aside = -1.0f;                     // +0x98
    float m_most_aside = -1.0f;                      // +0x9C
    float m_brakes_for = 0.9f;                       // +0xA0, seconds until only m_glides is left of its speed
    StringId m_shake{""};                            // +0xA4, how the camera shakes when something stops it, with which the Spider Ball lets go
    Vector3 m_warns_look{1, -1, 0};                  // +0xA8, where it looks before it, to the right
    // +0xB4 not kept, 4 bytes: 400, which nothing found reads
    float m_speed = 3000.0f;                         // +0xB8, in a second
    float m_speeds_up = 2.0f;                        // +0xBC, how much of that it gains in a second
    float m_glides = 0;                              // +0xC0, the share of its speed that is left after it
    float m_glides_for = 0;                          // +0xC4, seconds until that is gone
    float m_ends_after = 0;                          // +0xC8, seconds until the action that ends it; 0: another has done so
    float m_ends_after_impact = 0;                   // +0xCC
    float m_ground_within = 0;                       // +0xD0, how far below it the ground has it bounce off
    Vector3 m_bounce{0, 0, 0};                       // +0xD4, that fast
    StringId m_crazy_end{"aircrazyend"};             // +0xE0, that action after a blow of Samus's
    StringId m_loop_end{"attackaerialrammingendloopend"};   // +0xE4, and otherwise
    float m_near = 800.0f;                           // +0xE8, so near to her it glows
};

// vtable 0x006D4868
class CAerialRammingAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x178;
    static CClass s_class;   // @ 0x0077B924
    static void declare(Declare<CAerialRammingAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CAerialRammingAttack() = default;                                          // @ 0x0037C6FC

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x0037C6B0
    void begins() override;                                                    // @ 0x0037C62C
    void step(float delta) override;                                           // @ 0x0037C578
    void ends() override;                                                      // @ 0x005B86E0
    // Not while she is too near, too far or above it a little, nor when a wall is on the way. Left out: that an interpolation part still turns it (0x005E2F40). @ 0x005B7974
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void event_148() override;                                                 // it goes. @ 0x0037C228
    // @ 0x0037BC38
    void met(CEntity& own, const Touch& touch) override;
    void past_her(CEntity& own) { if (m_its_own) end_with(own, m_its_own->m_end); }   // at the end of its path, as its order says. @ 0x0037BA64, by way of 0x006B78E0
    StringId action(CEntity& own) const override;                              // it turns first when she is behind it. @ 0x005B7CC0

    enum class State : int32_t { kNone = 0, kOver = 1, kTurns = 2, kWarns = 3, kRams = 4, kBrakes = 5, kGlides = 6, kSame = 7 };
    enum class She : int32_t { kInTheOpen = 1, kByWall = 2, kHangs = 3 };      // where she is, by which its path goes

    // +0x10 not kept, 8 bytes: its states' machine
    State m_state = State::kNone;                    // +0x18, there a pointer to one of six
    // +0x1C not kept, 40 bytes: the one before, and a list of them
    State m_next = State::kSame;                     // +0x44, kSame for none
    bool m_steps = false;                            // +0x48, one of them steps now, so the next one waits
    // +0x49 not kept, 219 bytes: a flag with which it waits outside of a step too, which nothing found sets, and the six
    She m_she = She::kInTheOpen;                     // +0x124
    Vector3 m_to{0, 0, 0};                           // +0x128, where she is
    bool m_to_left = false;                          // +0x134, from where it began
    bool m_stopped = false;                          // +0x135, something was in its way
    Vector3 m_from{0, 0, 0};                         // +0x138, where the action before it leads to
    float m_how_much = 0;                            // +0x144, of its speed, as it rams
    // +0x148 not kept, 12 bytes: where it was as the ram began, written only
    Vector3 m_stopped_at{0, 0, 0};                   // +0x154, the last time
    float m_rams_for = 0;                            // +0x160, seconds
    float m_braked_for = 0;                          // +0x164
    float m_glided_for = 0;                          // +0x168
    float m_turns_with = 0;                          // +0x16C, how much of its speed, as it turns
    float m_away = 0;                                // +0x170, from her in the last step
    const CCharClassAerialRammingAttack* m_its_own = nullptr;   // +0x174, its settings, if they are such

 protected:
    void go_to(State next);                          // at once, but for a step. As at 0x0037B580
    void stand_here();                               // @ 0x005B871C
    // Where the action before the ram leads to from here, and with `slows` as it slows down when she is behind it. @ 0x005B804C, with 0 for that
    Vector3 from_there(bool slows = true) const;
    bool is_free(const CEntity* own, const Vector3* from) const;   // from there, or for null from_there(). @ 0x005B7A10

 private:
    void change();                                   // @ 0x006A729C
    void enter(State now, State before);
    void step_state(float delta, NavigationOrder& order);   // that of its state, which says how it goes on

    void forget();                                   // what the last one left, and where she is now. Inline at 0x0037AF30 and 0x0037AC90
    void begins_to_turn();                           // @ 0x0037AF18
    void begins_to_warn(State before);               // @ 0x0037AC6C
    bool aim();                                      // at where she is now, while she is on the same side and the way is free. Inline at 0x0037B380 and 0x0037B524
    void turn(float delta);                          // @ 0x0037B4E8
    void warn(NavigationOrder& order);               // @ 0x0037B358
    void ram(float delta, NavigationOrder& order);   // @ 0x0037B9B8
    void brake(float delta, NavigationOrder& order);   // @ 0x0037B1C4
    void glide(float delta, NavigationOrder& order);   // @ 0x0037B6E4
    bool leaves_place();                             // it is out of its fight's place, and gives up. @ 0x0037C4AC
    void look_how_near();                            // it glows as it comes near to her. @ 0x0037C0F8
    bool end_with(CEntity& own, const StringId& action);   // that starts, and it brakes. @ 0x0037BA70

    bool is_behind(float x) const;                   // of where it looks
    She where_she_is() const;                        // as its AI has it; kInTheOpen without one of an Alpha or a Gamma
    Vector3 to_her() const;                          // the place that it aims at, above the floor she is on; 0 without her. @ 0x005B87DC
    Vector3 after_action(bool to_left) const;        // where the action before the ram leads to from here. In 0x005B804C and 0x0037AC6C
    void find_way(const Vector3& from, const Vector3& to, She she, LevelPath& out) const;   // @ 0x005B82C8
    // Whether its shape can go there, or her's is what stops it: `hers`. Else how far it can. @ 0x005B7D78
    bool goes(const CEntity& own, const Vector3& from, const Vector3& to, Vector3* out, bool* hers) const;
};

// Not while it wants to land or to take off, nor while its ice begins to break. vtable 0x006DA48C
class CGammaAerialRammingAttack : public CAerialRammingAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x178;
    static CClass s_class;   // @ 0x00784A80
    static void declare(Declare<CGammaAerialRammingAttack>&) {}      // @ 0x003D8050
    const CClass* get_class() const override { return &s_class; }
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C0934
};

// In an arena of several layers it waits until she is on its own, and ends when she has gone to another. vtable 0x006D9C58
class CAlphaAerialRammingAttack : public CAerialRammingAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x178;
    static CClass s_class;   // @ 0x00781190
    static void declare(Declare<CAlphaAerialRammingAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CAlphaAerialRammingAttack() = default;           // @ 0x003CC680
    void step(float delta) override;                 // @ 0x003CC5B0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BFD78
};

// vtable 0x006E02F4
class CCharClassAlphaTripleAerialRammingAttack : public CCharClassAerialRammingAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xF4;
    static CClass s_class;   // @ 0x00781708
    static void declare(Declare<CCharClassAlphaTripleAerialRammingAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCharClassAlphaTripleAerialRammingAttack() = default;            // @ 0x0051713C

    // +0xEC not kept, 8 bytes: 1.32 and 4, which nothing found reads
};

// Up to three rams, one right after the other; not for a newborn. Left out: that it does none while a charged shot of the Ice Beam has it frozen (in 0x005C8558). vtable 0x006DE864
class CAlphaTripleAerialRammingAttack : public CAlphaAerialRammingAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x180;
    static CClass s_class;   // @ 0x0078144C
    static void declare(Declare<CAlphaTripleAerialRammingAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CAlphaTripleAerialRammingAttack() = default;     // @ 0x0042F02C
    void begins() override;                          // @ 0x0042EFDC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C8558
    void event_142() override;                       // the next one, if the way is free. @ 0x0042EE20

    // +0x178 not kept, 4 bytes: its settings once more
    int32_t m_rams = 0;                              // +0x17C
};

// Something heavy hit a wall or the ground: the camera shakes that way, and the Spider Ball lets go for a second, wherever it is. @ 0x00257D00
void shake(const StringId& name, const Vector3& way);

}  // namespace msr::game
