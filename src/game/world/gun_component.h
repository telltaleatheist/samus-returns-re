// Samus's guns, as her actor file names them, and the one in use. docs/shots.md, "Her guns" and "From the button to the shot".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/combat/guns.h"
#include "game/engine/listeners.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"
#include "game/world/input_component.h"

namespace msr::game {

class CFireComponent;
struct HeldEffect;
struct ItemChange;
struct Touch;
enum class BlockKind : uint8_t;
enum class HitResult : int32_t;

// Why the primary gun in use was chosen, when no button did it: she aims at what it takes hold of, or is locked on a creature that has such a place.
enum class GunChosenBy : int32_t { kAim = 1, kLock = 2, kNobody = 3 };

// vtable 0x006CCC8C
class CGunComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x144;
    static CClass s_class;   // @ 0x0078FBA0
    static void declare(Declare<CGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CGunComponent() { m_hears.m_most = 20; }                         // @ 0x002AD938
    ~CGunComponent() override;                                       // @ 0x002ADBB0

    void prepare() override;                                         // hears her input part. @ 0x002A92B0
    void pre_begin_play() override;                                  // and her guns. @ 0x002A7F30
    void begin_play() override;                                      // and hears what she gets. @ 0x002AD290
    void step(float delta) override;                                 // @ 0x002AC8D4

    void renew() override;                                           // @ 0x002A945C
    void begins_to_play(CEntity* before) override;                   // @ 0x002A9E9C
    void stops_playing(CEntity* next) override;                      // the gun before comes back, and what its muzzle shows ends. @ 0x002AA8C8
    void left(ScenarioEntities&) override { end_charge(false); }          // @ 0x002ABAAC
    void player_is_reset(Blackboard& kept) override;                 // @ 0x002A7CAC, with 0x002AA184

    CGun* in_use() const { return m_uses_first ? static_cast<CGun*>(m_gun) : m_second; }   // the one that fires. @ 0x002A8AFC
    // The secondary gun fires from now on, or the primary one again. Samus's own part is told too, when this is the ball's. @ 0x002A8C14
    void use_second(bool second, bool tells = true);
    void next_gun();                                 // of those that fire now, the next one that she has: the button "SwitchGun". @ 0x002AABEC
    void leave_empty();                              // the same, when nothing is left of the secondary one and it isn't the first. @ 0x002AC220
    // To the first gun of a group, by its name. False when there is none, she doesn't have it, or it is in use already. @ 0x002AD648
    // `keeps`: the one before is to come back by itself, unless that was so already.
    bool select(StringId name, bool keeps = false);
    // By itself, for a while: as soon as she doesn't charge and the gun in use lets it, or at once and with a shot. @ 0x002A8A58
    void choose(const StringId& name, GunChosenBy why, bool at_once);
    void choose_no_more(const StringId& name);       // that is over. @ 0x002A89AC
    void go_back();                                  // to the gun before. @ 0x002A8DC8
    bool select_second(const StringId& name);        // the same of the secondary ones
    void use_strongest();                            // of the first group, the one that she has of the greatest rank. vtable +0x84. @ 0x002AC024
    CGun* gun_of(const StringId& name) const;        // the last primary one of that name, or the first secondary one. @ 0x006A6194
    bool uses_second() const { return !m_uses_first; }               // @ 0x0020A348
    // A jump begins: what her part "FIRE" would fire next isn't fired. @ 0x002AB1A0
    void fire_nothing();
    bool fires() const { return mA6 || mA8 > 0; }                    // inline at 0x003BA7A8

    // The charge ends. `fires`: one that is far enough is fired, or waits on for an action that lets her fire.
    // @ 0x002A7CE4
    void end_charge(bool fires);
    // Her action ends the charge, as she climbs into a narrow way. `fires`: a full one is fired. Inline at 0x0035A248
    void end_charge_by_action(bool fires) { fire_charge(fires && is_full()); }
    // As she becomes the ball: she aims straight ahead, and a full charge is fired. Not while she hangs. @ 0x002AAA18
    void lower_for_ball();
    virtual void cutscene_begins();                                  // that takes her input. vtable +0x60. @ 0x002AA260
    // Full at once, and it stays until it is fired or something ends it: her melee gives her that. False for a gun that can't charge, or when it is full.
    // @ 0x002ABAB4
    bool fill_charge(float locked_seconds = 0);

    // By name, from actor files and scripts. Those that only a gun which isn't ported needs say so in the log.
    void add_primary_gun(MemoryStream& given);                       // @ 0x002A874C, with 0x002A8368
    void add_secondary_gun(MemoryStream& given);                     // @ 0x002A91D4, with 0x002A8EB0
    void select_gun(MemoryStream& given);                                 // @ 0x002AD8C8
    void set_charge(MemoryStream&);                                  // @ 0x002AA934
    void set_boost(MemoryStream&);                                   // @ 0x002AAB5C
    void set_billboards(MemoryStream&);                              // @ 0x002ABC2C

    CFireComponent* m_fire = nullptr;                // +0x30, her part "FIRE", a handle in the original
    Listeners<const ItemChange&>::Listener m_hears_items;   // +0x34
    PlayerActionListener m_hears;                    // +0x44, "GUN_INPUT"
    std::vector<std::vector<std::unique_ptr<CPrimaryGun>>> m_groups;   // +0x6C, by the gun's group, the one that counts first
    std::vector<std::unique_ptr<CSecondaryGun>> m_seconds;             // +0x84, missiles and the like, in the actor file's order
    CPrimaryGun* m_gun = nullptr;                    // +0x9C, the primary one in use
    CSecondaryGun* m_second = nullptr;               // +0xA0, the secondary one
    bool m_uses_first = true;                        // +0xA4, a primary gun, not a secondary one
    bool m_first_asked = true;                       // +0xA5, what use_second() was last asked for, whether she could or not
    bool mA6 = false;                                // +0xA6, the animations are those of a shot's recoil
    float mA8 = 0;                                   // +0xA8, the same while it is above 0
    bool mAC = false;                                // +0xAC, a shot is kept for the next step: her action didn't let her fire. The free aim's animation comes at once, without passing over
    bool m_charge_waits = false;                     // +0xAD, to be fired once her action lets her
    GunChosenBy m_chosen_by = GunChosenBy::kNobody;   // +0xB4
    StringId m_gun_before;                           // +0xB8, that comes back; empty: none
    StringId m_gun_waits;                            // +0xBC, chosen as soon as it can be; empty: none
    int32_t mB0 = 1;                                 // +0xB0, how it fires: FireKind; 2 with +0xC8 ends a spin, and with +0xDA keeps her from one
    float m_charge_fires_at = 0.5f;                  // +0xC0, seconds: what can be fired as it is let go
    float m_charge_full_at = 1.2f;                   // +0xC4, and counts as a charged shot
    bool mC8 = false;                                // +0xC8, it charges. With the stick pushed ahead she always aims ahead then
    float m_charge = 0;                              // +0xCC, seconds
    bool m_charge_shows = false;                     // +0xD0, it is far enough to be fired: it has its effects, and pulls what creatures dropped
    bool m_charge_stays = false;                     // +0xD1, whether the button is held or not
    float m_charge_locked_seconds = 0;               // +0xD4, by fill_charge(): how long the charge stays while she aims at one alone; 0: as ever, 0.4
    // +0xD8 not kept, 1 byte: a switch that nothing turns on
    bool m_charge_given = false;                     // +0xD9, by fill_charge(): the shot's bit 0x100
    bool mDA = false;                                // +0xDA, the fire button is held
    bool m_is_locked = false;                        // +0xDB, no gun changes, while the Grapple Beam draws her
    bool m_second_readied = false;                   // +0xDD, or put away in this step
    bool m_second_chosen = false;                    // +0xDE, another one in this step
    // +0xDC not kept, 1 byte: nothing ported reads it
    // +0xDF not kept, 81 bytes: nothing ported reads it
    sound::SoundId m_charge_heard = 0;               // +0x130, a handle in the original
    bool m_charge_is_loud = false;                   // +0x138: as loud as it gets, and then half as loud for good
    bool m_burst_sounds = false;                     // +0x139, the Beam Burst's shots go on: a sound comes after them
    StringId m_burst_end_sound;                      // +0x13C, that one, of the gun that began
    bool m_ice_comes_back = false;                   // +0x140, she had the Ice Beam as the Beam Burst began

 protected:
    bool is_full() const;                            // the charge, within a thousandth. Inline at 0x002AC270, 0x002ABEAC, 0x002ABAB4, 0x0034BD28, 0x0034C200
    virtual void step_charge(float delta);           // vtable +0x8C. @ 0x002A8B10
    virtual void charge_filled();                    // vtable +0x90. @ 0x002A8D98
    void step_waiting_gun();                         // vtable +0x88 of Samus's own part, nothing of the ball's, for which none waits. @ 0x0034CE40, 0x002ABC28
    void tell_second_readied();                      // @ 0x002AB228
    void shoot(bool first);                          // the primary gun or the secondary one, if she may now. @ 0x002AC270
    void bomb_as_ball(bool first);                   // a part of 0x002AC270
    virtual void take(CGun& gun, bool tells = true);   // vtable +0x94, less the displays and the sound. @ 0x002A9680
    void hold_charge(bool may);                      // with the button held a charge begins or goes on. The last part of 0x002A7FE0, and 0x002A7E18
    void choose_kind();                              // how it fires: in the Beam Burst or not. @ 0x002A8E1C
    bool may_change_by_itself() const;               // inline at 0x002A8A58, 0x0034CE40

 private:
    void hear_of_item(const ItemChange& change);     // a beam that she has got is in use. @ 0x002ABDF0
    void hear_input();                               // @ 0x002A7FE0
    void recoil(NamedValues& says);                  // her action says how. @ 0x002A9F5C
    void recoil_as_action_says();                    // inline at 0x002AC270, 0x002ABEAC
    FireKind how() const;                            // inline at 0x002AC270, 0x002ABEAC
    void put_down(CGun* gun);                        // vtable +0x98. @ 0x002AA838
    void fire_charge(bool fires);                    // the gun is put away: the charge ends as it is. @ 0x002ABEAC
    void forget_charge();                            // inline
    void sound_charge(float delta, bool was_held);   // a part of 0x002AC8D4
    void begin_charge_sound(const CGun& gun);        // inline there
    void end_burst_sound(const StringId& file);      // inline there and at 0x002A94F0
    void end_charge_sound();                         // @ 0x002A94F0
};

// Her own, which hurts whom she meets in a spin with a full charge or the Screw Attack. docs/attacks.md, "What Samus does in a spin". vtable 0x006D28C0
class CSamusGunComponent : public CGunComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x178;
    static CClass s_class;   // @ 0x007902A0
    static void declare(Declare<CSamusGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    void renew() override;                                           // @ 0x0034C0AC
    void stops_playing(CEntity* next) override;                      // and the Screw Attack ends. @ 0x0034CA88
    void step(float delta) override;                                 // @ 0x0034D41C
    void player_is_reset(Blackboard& kept) override;                 // @ 0x0034C180
    // The Grapple Beam lets go of what it holds and comes back, or, `at_once`, is gone. @ 0x0034C9F8
    void let_go_of_grapple(bool at_once);
    // The Beam Burst is on, or off again. It never works with the Ice Beam: the beam of the first group takes its place until then. In 0x00326F04; @ 0x0034CF2C
    void burst_begins();
    void burst_ends();
    bool is_in_spin() const;                         // @ 0x001FAA48
    void cutscene_begins() override;                                 // @ 0x0034C198

    bool strikes_in_spin() const { return m_charged_spin || m_screw; }
    bool has_charged_spin() const { return m_charged_spin; }
    bool has_screw() const { return m_screw; }       // the Screw Attack is on
    // The blocks that she breaks by touching them, with the Screw Attack alone. Whether that is one, and that it breaks if it is. docs/blocks.md
    bool breaks(BlockKind kind) const;                               // vtable +0x9C. @ 0x005B3048
    bool would_break(const Touch& touch) const;                      // @ 0x005B3070
    bool break_block(const Touch& touch) const;                      // @ 0x0034CEB4
    // A creature is about to hurt her where she touches it: she strikes first. kSurvived: it hurts her all the same, but for the Screw Attack; else what comes of its attack. @ 0x0034BF3C
    HitResult meets(CEntity* who, const Touch& touch);

    StringId m_spin_effect;                          // +0x144
    bool m_charged_spin = false;                     // +0x148, she spins with a full charge
    StringId m_screw_effect;                         // +0x14C
    bool m_screw = false;                            // +0x150, the Screw Attack is on
    int32_t m_until_burst_shot = 0;                  // +0x154, steps
    struct Struck {
        EntityHandle m_whom;                         // +0x00
        int32_t m_group;                             // +0x04, of a swarm, or -1
        // +0x08 not kept, 4 bytes: always -1
        float m_at;                                  // +0x0C, in the game's time
    };
    std::vector<Struck> m_struck;                    // +0x158, with the Screw Attack in this spin
    sound::SoundId m_screw_sound = 0;                // +0x170

 protected:
    void step_charge(float delta) override;          // @ 0x0034BD28
    void charge_filled() override { CGunComponent::charge_filled(), m_until_burst_shot = 0; }   // @ 0x0034BF24
    void take(CGun& gun, bool tells = true) override;   // @ 0x0034C14C

 private:
    HitResult strike(CEntity* who, const Touch& touch);   // @ 0x0034C200
    bool struck_just_now(CEntity& who, const Collider* its);   // else it is from now on. Inline there
    bool bounces_off(CEntity& who, HitResult result, const Touch& touch);   // one that doesn't die of the Screw Attack. False: it ends what she does instead. @ 0x0034CAF8
    CPrimaryGun* first_of(size_t group) const;       // the one that counts
    void begin_charged_spin();                       // where she can. In 0x0034BD28
    void end_charged_spin();                         // inline
    void end_screw();                                // inline
    void sound_screw();                              // unless it is still heard. @ 0x0034CFF4
    void color_spin(HeldEffect& effect) const;       // in the gun's color, as clear as it is by itself. In 0x0034BD28
};

}  // namespace msr::game
