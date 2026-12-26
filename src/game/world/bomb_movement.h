// The bomb that the Morph Ball lays: it waits, goes off, and its blast grows. docs/shots.md, "The ball's bombs".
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
    void take_step(float delta) override;                            // @ 0x002A4C24
    // Where the one who lays it leaves it, and how it is turned: not at all. vtable +0x10C. @ 0x002A5488
    virtual void where_laid(const CEntity& by, Vector3* at, Vector3* angles) const;
    // The blast as wide as it is now, once in each step in which it grows: each collider that it touches counts once. @ 0x002A5554
    void blast(uint32_t layers);
    // What it does to the blocks of a group that it reaches: they break, or are uncovered, whatever the scripts' rule for shots. vtable +0x100. @ 0x002A57C0
    virtual void blast_blocks(BlockGroup& group, const Vector3& at, const Touch& touch);
    virtual void blast_meets(CEntity& whom, const Touch& touch);     // vtable +0x104. @ 0x002A58FC
    void blast_hits(CEntity& whom, const Touch& touch);              // vtable +0x108. @ 0x002A5100
    virtual void go_off();                                           // vtable +0x110. @ 0x002A48C4
    virtual bool breaks(BlockKind kind) const;                       // vtable +0x114. @ 0x005A8538

    // Left out: the lists of bombs that it enters and leaves (0x002A59C4, 0x002A4818; the scenario's +0x20C, 0x002A5410, 0x002E2F64), which nothing ported
    // goes through, and that a creature sets it off before its time (0x002A4AEC).

    StringId m_effect{""};                           // +0x2AC, as it goes off; nothing ported plays it
    bool m_is_held = false;                          // +0x2B0, then it neither moves nor goes off by itself; nothing ported sets it
    float m_farthest = 100.0f;                       // +0x2B4, the blast's radius at its end
    float m_grows_for = 0.35f;                       // +0x2B8, seconds
    float m_stays_for = 0.5f;                        // +0x2BC, seconds after it went off
    float m_waits_for = 0.81f;                       // +0x2C0, seconds until it does
    bool m_went_off = false;                         // +0x2C4
    float m_radius = 0;                              // +0x2C8, the blast's now
    float m_waited = 0;                              // +0x2CC
    float m_stayed = 0;                              // +0x2D0, since it went off
    float m_turns = 0;                               // +0x2D4, about z in a second; nothing ported sets it
    // +0x2D8 not kept, 8 bytes: the ground that turns itself under it, and that one's angle, with which it would go round
};

}  // namespace msr::game
