// A trail that a creature leaves: a line on the ground that hurts, which grows with the creature, and goes from its beginning on once its time is over.
// docs/attacks.md, "The tsumuri's trail".
#pragma once
#include <cstdint>
#include <deque>

#include "game/collision/shape.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"

namespace msr::game {

class CTrailAttack;

// vtable 0x006CEC64
class CTrailCollision : public CCollisionComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x110;
    static CClass s_class;   // @ 0x007942B8
    static void declare(Declare<CTrailCollision>&) {}                // @ 0x002E09A8
    const CClass* get_class() const override { return &s_class; }

    void renew() override;                                           // @ 0x002E07FC
    void put_away() override;                                        // @ 0x002E0924
    void step(float delta) override;                                 // @ 0x002E1004
    virtual bool goes() const { return 0 < m_lasts && m_lasts <= m_age; }   // it gets shorter. vtable +0x80. @ 0x005AB490

    void begin(const StringId& name, const StringId& kind, uint16_t layers);   // with no length yet. @ 0x002E09AC
    void extend(const Vector2& to, bool corner);                     // its end is there, or it has one more corner. @ 0x002E0830
    // By so much, from its beginning on; below 0 by all of it. Whether something is left. @ 0x002E0590
    bool shorten(float by);

    std::deque<float> m_speeds;                      // +0x98, with which each of its lines goes, the first at first; there a linked list
    Collider* m_line_collider = nullptr;             // +0xAC
    Polygon m_line;                                  // +0xB0, seen from where the actor is
    // +0xD0 not kept, 16 bytes: a box that nothing found reads
    float m_age = 0;                                 // +0xE0, seconds
    float m_lasts = 0;                               // +0xE4, until it begins to go; 0: it stays
    float m_goes_at = 0;                             // +0xE8
    Vector3 m_began{0, 0, 0};                        // +0xEC
    sound::SoundId m_sound = 0;                      // +0xF8, of a tsumuri's gas if its actor's script says nothing else
    float m_fade_out = 0;                            // +0x100, seconds, of that
    CTrailAttack* m_attack = nullptr;                // +0x104, that made it
    bool m_goes_with_it = true;                      // +0x108, the actor too, when it is gone and the last of its effect
    StringId m_effect{""};                           // +0x10C
    EntityHandle m_creature;                         // ours alone: whose that attack is. A tsumuri's keeps a handle to its AI (tsumuri_trail.h)

 private:
    void hum();                                                      // in 0x002E09AC
    void show_line();                                // the collider has the shape that the line has now
};

}  // namespace msr::game
