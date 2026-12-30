// The bombs that the Morph Ball lays: they wait, go off, and their blast grows. docs/shots.md, "The ball's bombs" and "The power bomb".
#pragma once
#include <cstdint>

#include "game/world/projectile_movement.h"

namespace msr::game {

class BlockGroup;
enum class BlockKind : uint8_t;

// vtable 0x006CCA6C
class CBombMovement : public CWeaponMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x2E0;
    static CClass s_class;   // @ 0x007931A4
    static void declare(Declare<CBombMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CBombMovement() = default;                                       // @ 0x002A5A38
    void renew() override;                                           // @ 0x002A5060
    void entered(ScenarioEntities& to) override;                     // the fans find it there. @ 0x002A5410
    void left(ScenarioEntities& from) override;                      // @ 0x002E2F64
    void take_step(float delta) override;                            // @ 0x002A4C24
    // Where the one who lays it leaves it, and how it is turned: not at all. vtable +0x10C. @ 0x002A5488
    virtual void where_laid(const CEntity& by, Vector3* at, Vector3* angles) const;
    // What is within the radius, once in each step in which the blast grows: each collider that it touches counts once, and `meets` is told of whose it is. @ 0x002A5554
    void blast(float radius, uint32_t layers, void (CBombMovement::*meets)(CEntity& whom, const Touch& touch));
    // What it does to the blocks of a group that it reaches: they break, or are uncovered, whatever the scripts' rule for shots. vtable +0x100. @ 0x002A57C0
    virtual void blast_blocks(BlockGroup& group, const Vector3& at, float radius, const Touch& touch);
    virtual void blast_meets(CEntity& whom, const Touch& touch);     // vtable +0x104. @ 0x002A58FC
    void blast_hits(CEntity& whom, const Touch& touch);              // vtable +0x108. @ 0x002A5100
    virtual void go_off();                                           // vtable +0x110. @ 0x002A48C4
    virtual bool breaks(BlockKind kind) const;                       // vtable +0x114. @ 0x005A8538
    void go_off_now(CEntity* hurts = nullptr);                       // a creature sets it off before its time, and may be hurt by that at once. @ 0x002A4AEC

    void ride(Collider* ground);                                     // null: none. @ 0x002A52E0

    // Left out: another list of all bombs, that it enters and leaves as it is turned on and off (0x002A59C4, 0x002A4818), which nothing ported goes through.

    StringId m_effect{""};                           // +0x2AC, as it goes off; a power bomb's isn't ported
    bool m_is_held = false;                          // +0x2B0, then it neither moves nor goes off by itself: the Diggernaut's vortex has it
    float m_farthest = 100.0f;                       // +0x2B4, the blast's radius at its end
    float m_grows_for = 0.35f;                       // +0x2B8, seconds
    float m_stays_for = 0.5f;                        // +0x2BC, seconds after it went off
    float m_waits_for = 0.81f;                       // +0x2C0, seconds until it does
    bool m_went_off = false;                         // +0x2C4
    float m_radius = 0;                              // +0x2C8, the blast's now
    float m_waited = 0;                              // +0x2CC
    float m_stayed = 0;                              // +0x2D0, since it went off
    float m_turns = 0;                               // +0x2D4, about z in a second; a fan sets it
    Handle<Collider> m_rides;                        // +0x2D8, ground that turns itself, with which it goes round
    float m_ground_angle = 0;                        // +0x2DC, that one's before

 private:
    void count_down(float delta);                                    // until it goes off, and then its blast. In 0x002A4C24
    void go_round();                                                 // the same
};

// vtable 0x006D251C. As it goes off its blast is a wave that grows far beyond the screen.
class CPowerBombMovement : public CBombMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x2F4;
    static CClass s_class;   // @ 0x00793388
    static void declare(Declare<CPowerBombMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CPowerBombMovement() = default;                                  // @ 0x00347E40
    void renew() override;                                           // @ 0x00347C34
    void put_away() override;                                        // a flash that is still there ends. @ 0x00347C5C
    void take_step(float delta) override;                            // @ 0x00347AF4
    void blast_meets(CEntity& whom, const Touch& touch) override;    // @ 0x00347DA0
    void go_off() override;                                          // @ 0x00347718
    bool breaks(BlockKind kind) const override;                      // @ 0x005B2858

    bool m_waits = true;                             // +0x2E0, it didn't go off yet: until then it is as a bomb. +0x2C4 stays off
    bool m_grows = true;                             // +0x2E1, and then the wave shrinks, and does nothing more
    float m_reach = 0;                               // +0x2E4, the wave's radius now; +0x2C8 stays 0
    float m_alerts_ball_within = 75;                 // +0x2E8, nothing ported reads it
    float m_farthest_reach = 1500;                   // +0x2EC
    float m_reach_speed = 1500;                      // +0x2F0, in a second
};

}  // namespace msr::game
