// The Metroids of Area 10, which are still larvae: their AI, and the life part of theirs. docs/larva.md.
#pragma once
#include <utility>
#include <vector>

#include "game/world/ai_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"

namespace msr::game {

// vtable 0x006DCF40
class CCharClassMetroidAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x124;
    static CClass s_class;   // @ 0x00787DDC
    static void declare(Declare<CCharClassMetroidAIComponent>&) {}   // @ 0x00412FE8
    const CClass* get_class() const override { return &s_class; }
    CCharClassMetroidAIComponent() { m_follows = Follows::kGround; } // @ 0x00412F9C
    void add_presets() override { ++m_presets; }                     // a CEnemyPreset, as a hornoad's. @ 0x00412EF8
    bool asks_about(const CEntity&, const Hit&) const override { return true; }   // @ 0x005C5404
    bool ignores(const CEntity&, const Hit& hit) const override { return hit.m_kinds & kScrewAttack; }   // @ 0x005C53B8
    // None is pushed while one has hold of Samus. @ 0x005C53C8
    Struck struck(const CEntity& own) const override;
};

// vtable 0x006D3EB4
class CMetroidAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8FC;
    static CClass s_class;   // @ 0x00787ED0
    static void declare(Declare<CMetroidAIComponent>& d);            // @ 0x0036952C
    const CClass* get_class() const override { return &s_class; }

    void put_away() override;                                        // @ 0x003694BC
    void step(float delta) override;                                 // @ 0x0036A338
    HitResult met_hit(Hit& hit) override;                            // @ 0x0036A4BC
    void died(const Hit& hit) override;                              // one Metroid less. @ 0x00369788
    bool goes_by_motion_speed() const override { return true; }      // @ 0x005B6DB0
    bool may_hurt() const override { return false; }                 // who touches it. @ 0x005B6DB8

    // By scripts: a door that is shut from when it is awake until all have died that come from these points.
    void add_door(const char* name);                                 // @ 0x00369368
    void add_point(const char* name);                                // @ 0x00369620

    // +0x8D8 not kept, 4 bytes: its settings once more
    std::vector<EntityHandle> m_doors;               // +0x8DC, lists with a fixed room in the original
    std::vector<EntityHandle> m_points;              // +0x8E8
    bool m_doors_are_shut = false;                   // +0x8F9
    bool m_is_counted = false;                       // +0x8FA, among those that are after her
    bool m_is_after_her = false;                     // +0x8FB, its tree says so
    // +0x8F8 not kept, 1 byte: nothing found reads it

 private:
    bool is_alive() const;
    void shut_doors();
    void count(bool is_one);
    void push_aside() const;                         // away from her, by a Super Missile. @ 0x0036A60C
};

// The Plasma Beam goes on behind it. vtable 0x006DB878
class CLarvaMetroidLifeComponent : public CEnemyLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xFC;
    static CClass s_class;   // @ 0x00790F5C
    static void declare(Declare<CLarvaMetroidLifeComponent>&) {}     // @ 0x003F3748
    const CClass* get_class() const override { return &s_class; }

    // Nothing but bombs even meets one that drains Samus. A bomb that does is noted, which makes it let go of her. @ 0x003F36DC
    Passes lets_through(uint32_t kinds, const Collider* touched) const override;
    bool was_bombed() { return std::exchange(m_was_bombed, false); }   // since it was asked last. @ 0x003F374C

 private:
    mutable bool m_was_bombed = false;               // +0xF4
};

// The group that it came from is known to the map as one of a Metroid from now on. In 0x002868FC and 0x00369788
void is_found(const CEntity& larva);

}  // namespace msr::game
