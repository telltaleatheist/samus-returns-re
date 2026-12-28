// What a swarm has besides its pictures: a collider for each group, and a life part that hands on each hit. docs/swarms.md.
#pragma once
#include <cstdint>

#include "game/world/collision_component.h"
#include "game/world/life_component.h"

namespace msr::game {

class CBillboardComponent;
class CSwarmControllerComponent;
struct BillboardGroup;

// vtable 0x006DCB84
class CBillboardCollisionComponent : public CCollisionComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078DAE0
    static void declare(Declare<CBillboardCollisionComponent>&) {}   // @ 0x0040ECEC
    const CClass* get_class() const override { return &s_class; }

    CBillboardCollisionComponent() = default;                        // @ 0x0040E9F0
    void prepare() override;                                         // @ 0x0040EA48
    void step(float delta) override;                                 // each where its group is, as long as one of it lives. @ 0x0040ECF0

    CBillboardComponent* m_billboards = nullptr;     // +0x94, handles there
    CSwarmControllerComponent* m_controller = nullptr;   // +0x98
};

// It never loses life of its own: the controller lets the pictures die, and it after them. vtable 0x006D7D64
class CBillboardLifeComponent : public CLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xBC;
    static CClass s_class;   // @ 0x0078DBF8
    static void declare(Declare<CBillboardLifeComponent>&) {}        // @ 0x003B1CC0
    const CClass* get_class() const override { return &s_class; }

    CBillboardLifeComponent() = default;                             // @ 0x003B19BC
    void prepare() override;                                         // @ 0x003B1A14
    HitResult hit(Hit& hit) override;                                // @ 0x003B1CC4
    Passes lets_through(uint32_t kinds, const Collider*) const override;   // the Plasma Beam. @ 0x003B1CB4

    CBillboardComponent* m_billboards = nullptr;     // +0xB4, handles there
    CCollisionComponent* m_colliders = nullptr;      // +0xB8
};

int32_t number_of(const CCollisionComponent& part, const Collider* which);   // among all its colliders, or -1. @ 0x005B4FA0
// Of a swarm the group that is met, which counts by itself for what hits each once; -1 for all others.
int32_t group_met(const CEntity& whom, const Collider* touched);
// The group of a swarm whose collider that is, or null. In 0x00304934
const BillboardGroup* group_at(const CEntity& whom, const Collider* touched);

}  // namespace msr::game
