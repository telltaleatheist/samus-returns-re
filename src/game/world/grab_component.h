// The part by which one entity holds another: the player goes along with a thing that is used, or has hold of a creature. docs/smart-objects.md, "Held by a thing"
#pragma once
#include <cstdint>
#include <vector>

#include "game/world/actor_class.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

struct Hit;
struct StepFrame;

// What is asked of the part, and what an actor file says of each kind of creature that can be held.
struct Grab {
    static constexpr uint32_t k3dsSize = 0x6C;
    enum class Leads : uint8_t { kNeither = 0, kTarget = 1, kOwn = 2, kTargetOnce = 3 };   // "Default", "Grabber" and "Grabbed" in a file: who is taken along by whom

    struct Range {                                   // where the player has to be, from the creature's joint
        static constexpr uint32_t k3dsSize = 0x28;
        Vector3 m_least{-kFar, -kFar, -kFar};        // +0x00
        Vector3 m_most{kFar, kFar, kFar};            // +0x0C
        float m_most_above_ground = 0;               // +0x18, she; below 0: any, as in every file
        float m_its_most_above_ground = 0;           // +0x1C, the creature
        bool m_on_ground = false;                    // +0x20, bit 2 there: she has to stand. Bit 1, that she has to be in the air, is never set
        bool m_its_on_ground = false;                // +0x24, the same of the creature
    };
    static constexpr float kFar = 0x1.fffffep+127f;

    Leads m_leads = Leads::kTarget;                  // +0x00
    StringId m_target_class{""};                     // +0x04, of a file's: for whom it is
    StringId m_action{""};                           // +0x08, of the one that holds
    StringId m_target_action;                        // +0x0C, empty: the same
    float m_seconds = 0;                             // +0x10, until the one that is taken along is at its place; 0: at once
    bool m_level_with = false;                       // +0x14, of a file's: a counter brings the creature to her height
    bool m_not_by_melee = false;                     // +0x15, of a file's: the melee passes it over
    bool m_turns = true;                             // +0x16, the holder looks by its angles afterwards
    bool m_ends_shots = true;                        // +0x17, the holder's gun lets its charge go and gets none, and she has one ability alone
    bool m18 = true;                                 // +0x18, with that: the Beam Burst, and her charge stays; else the Lightning Armor
    Range m_begins;                                  // +0x1C
    Range m_holds;                                   // +0x44
};

// vtable 0x006D809C
class CCharClassGrabComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x00798560
    static void declare(Declare<CCharClassGrabComponent>& d);        // @ 0x003B66C4
    const CClass* get_class() const override { return &s_class; }
    void read_settings(data::FileReader& from) override;             // @ 0x003B5FD4

    std::vector<Grab> m_kinds;                       // +0x30, a list there
    StringId m_camera_effect{""};                    // +0x48, as it fires at what it holds
};

// Left out of a hold on a creature: the Metroid's camera (0x00337338),
// the list of all these parts (0x002BEBC4), and "GrabbedCharClass" (0x002C0954).
// vtable 0x006CDA80
class CGrabComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xFC;
    static CClass s_class;   // @ 0x0079ACEC
    static void declare(Declare<CGrabComponent>& d);                 // @ 0x002BE480
    const CClass* get_class() const override { return &s_class; }

    CGrabComponent() = default;                                      // @ 0x002C0A18
    ~CGrabComponent() override = default;                            // @ 0x002C0D18

    void renew() override;                                           // @ 0x002BDF90
    void left(ScenarioEntities&) override;                           // @ 0x002BEF88
    void step(float delta) override;                                 // @ 0x002C0060
    // Event 88 of its action: a Zeta that leads goes to the middle of its arena, or so far past it as the event says, in the time that it says. So their scene has room. @ 0x002BE538
    void happened(int16_t kind, NamedValues& arguments);

    void ask(const Grab& what, CEntity& target);                     // it takes hold in its next step. @ 0x002BDBEC
    void let_go();                                                   // from either side. @ 0x002C02BC
    bool is_in_grab() const { return m_holder || m_target; }         // @ 0x005A991C

    // Of a creature, once a blow has countered it: how the player may take hold of it from where she is, or null; and from then on that she may, until she can't any more or its action is over.
    // @ 0x005A92D0, 0x002BFD7C
    const Grab* kind_for(CEntity& her) const;
    void be_ready_for(CEntity& her);
    // It is hit: while that lasts, the player's part is asked to take hold of it. @ 0x002C08A0, and how @ 0x005A9688
    void was_hit(const Hit& hit);
    const Grab* kind_after(CEntity& her, const Hit& hit) const;
    void died_of(const Hit& hit);                    // that hold isn't to be, if it hasn't begun. @ 0x002BFE08
    // Its gun fires while one holds the other: the camera shakes toward the other, as the other's settings say. Not for a shot of three. @ 0x002BFEBC
    void shake_by_shot(int32_t kind) const;
    bool keeps_from_charging() const;                // its gun, while it holds or is held. @ 0x005A9388

    enum class State : uint8_t { kNone = 0, kIsAsked = 1, kIsHeld = 2 };
    // How the one that is taken along stands: its middle at the other's joint "DC_Grab", or its feet where the other is.
    enum class Link : int32_t { kNone = 0, kToJoint = 1, kFeetToPlace = 2 };

    float m_slanted_view_before = -1.0f;             // +0x30, the drawer's from before the hold, which is -1 meanwhile
    Link m_link = Link::kToJoint;                    // +0x34, of the one that leads
    EntityHandle m_holder;                           // +0x38, who holds it
    EntityHandle m_target;                           // +0x3C, whom it holds
    EntityHandle m_ready_for;                        // +0x40, who may take hold of it
    bool m_is_ready = false;                         // +0x44
    State m_state = State::kNone;                    // +0x48
    EntityHandle m_asked;                            // +0x4C, whom
    Grab m_grab;                                     // +0x50
    enum class Joins : uint8_t { kBegins = 0, kGoes = 1, kIsThere = 2 };
    Joins m_joins = Joins::kBegins;                        // +0xBC, to its place at the other
    float m_joins_seconds = 0;                         // +0xC0
    Vector3 m_joins_from{0, 0, 0};                     // +0xC4
    float m_joins_lasts = 0;                           // +0xD0
    float m_free_seconds = Grab::kFar;              // +0xD4, since the last hold
    float m_push = 0;                                // +0xD8, a second, along x: there a vector, whose other two are always 0, as the factors of its own way at +0xE4 are always 1
    float m_push_for = 0;                            // +0xF0, seconds left
    StringId m_ability_before{""};                   // +0xF8, that was chosen before

 private:
    bool can_be_held() const;                        // @ 0x005A9860
    bool is_in_reach(const Grab& kind, const Grab::Range& range, CEntity& her) const;   // Left out: the heights above the ground (0x005B24AC), which no file gives. @ 0x005A93D8
    void end_ready();                                // @ 0x002BFD7C
    void step_ready();                               // in 0x002C0060
    void begin();                                    // @ 0x002BF120
    void hold(float delta);                          // @ 0x002BDFD0
    void lead(float delta, CEntity& who);            // as its action moves it. @ 0x002BEC74
    void play(float delta, CEntity& leads, CEntity& follows);        // both actions, side by side. @ 0x002BE13C
    void follow(float delta, CEntity& follows, CEntity& leads);      // @ 0x002BE84C
    // Samus may use one of two abilities while it lasts, by its kind, and that one is chosen: the Beam Burst, or else the Lightning Armor. In 0x002BF120, at 0x002BF4B4
    void limit_abilities(const CEntity& target);
    // Where one that is taken along belongs. `begins`: at the start of the actions that will be. @ 0x002BE2C8
    Matrix place_at(CEntity& leads, bool begins) const;
    static void collide(float delta, StepFrame& frame, CEntity& who);                      // with the level. @ 0x002BFAFC
    void free(CEntity& who, bool turns);             // it moves by itself again. In 0x002C02BC
    void tell_minds(const CEntity& other, bool holds) const;          // both AIs
    void tell(CEntity& other, const char* own, const char* others) const;
};

CGrabComponent* grab_of(const CEntity& entity);      // or null

}  // namespace msr::game
