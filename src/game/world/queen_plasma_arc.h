// The Metroid Queen's arcs of plasma that stay: each is an actor of its own that lies along the floor, the ceiling or a wall, hurts, and is seen as flames. docs/queen.md, "Her arcs".
#pragma once
#include <array>
#include <cstdint>
#include <memory>

#include "game/graphics/billboard.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/ai_attack_component.h"
#include "game/world/component.h"
#include "game/world/trail_collision.h"

namespace msr::game {

struct HeldBillboards;
class CQueenAIComponent;

// What is seen and heard of an arc: up to 100 flames, one every 50 along its way, each with a glow. It goes out in a second, and its actor with it.
// vtable 0x006D9A04
class CQueenPlasmaArcComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3290;
    static constexpr int32_t kMost = 100;
    static CClass s_class;   // @ 0x00793E3C
    static void declare(Declare<CQueenPlasmaArcComponent>&) {}       // @ 0x003CA54C
    const CClass* get_class() const override { return &s_class; }

    CQueenPlasmaArcComponent();                                      // @ 0x003CAE38
    ~CQueenPlasmaArcComponent() override;                            // @ 0x003CB35C

    void start() override { begin_anew(); }                          // @ 0x003C9F60
    void begin_play() override;                                      // @ 0x003CA880
    void put_away() override;                                        // @ 0x003CA238
    void step(float delta) override;                                 // @ 0x003CA63C

    void begins_at(const Vector3& at);                               // @ 0x003CA504
    // Its end is there now, and the effect of her plasma too, turned to the angles bit by bit. Nothing once it goes out. @ 0x003CA188, with 0x003CA2C8
    void extend(const Vector3& at, const Vector3& angles);
    void go_out();                                                   // @ 0x003C9FB8
    void took_life(float much, CEntity& of);                         // the Queen hears of it. @ 0x003CA0E0

    struct Flame {                                                   // @ 0x003CAD84
        static constexpr uint32_t k3dsSize = 0x38;
        Flame();
        bool step(float delta, Billboard& flame, Billboard& glow);   // false: it is out. @ 0x003CAA08

        float m_goes_for = 0;                        // +0x00, seconds
        bool m_goes = false;                         // +0x04
        float m_size;                                // +0x08, by chance 0.5 to 1.5 times as high as usual
        float m_depth;                               // +0x0C, by chance
        uint32_t m_steps = 0;                        // +0x10
        float m_goes_in = 0;                         // +0x14, seconds, by chance
        Vector3 m_at{0, 0, 0};                       // +0x18
        Vector3 m_angles{0, 0, 0};                   // +0x24
        float m_wide = 0;                            // +0x30
        float m_grown = 0;                           // +0x34, 0 to 1
    };

    // +0x30 not kept, 48 bytes: the way that it takes, of which only the beginning is read
    Vector2 m_began{0, 0};                           // ours alone: the first place of that
    float m_goes_out_in = 1.0f;                      // +0x60, seconds
    float m_out_for = 0;                             // +0x64
    bool m_goes_out = false;                         // +0x68
    int32_t m_last = -1;                             // +0x6C, the number of the last flame
    std::array<Billboard, kMost> m_flames;           // +0x78
    std::array<Billboard, kMost> m_glows;            // +0xE8C
    std::array<Flame, kMost> m_all;                  // +0x1C9C
    // +0x327C not kept, 8 bytes: what its attack part tells of the life it took: took_life
    EntityHandle m_of;                               // +0x3284, the Queen
    sound::SoundId m_sound = 0;                      // +0x3288

 private:
    void begin_anew();                               // @ 0x003CA550
    void step_flames(float delta);                   // @ 0x003CA6AC
    void show(int32_t count);
    std::unique_ptr<HeldBillboards> m_shown_flames;  // +0x74
    std::unique_ptr<HeldBillboards> m_shown_glows;   // +0xE88
};

// vtable 0x006D9978
class CQueenPlasmaArcCollision : public CTrailCollision {
 public:
    static constexpr uint32_t k3dsSize = 0x120;
    static CClass s_class;   // @ 0x00793DB0
    static void declare(Declare<CQueenPlasmaArcCollision>&) {}       // @ 0x003C9E74
    const CClass* get_class() const override { return &s_class; }

    CQueenPlasmaArcCollision() { m_goes_with_it = false; }           // in 0x003C9C3C
    ~CQueenPlasmaArcCollision() override;                            // @ 0x003C9ED0
    void prepare() override;                                         // @ 0x003C9CA4
    void begin_play() override;                                      // @ 0x003C9E78
    void put_away() override;                                        // @ 0x003C9E10
    // Its time is over, the Queen begins another combo or is gone, or Samus was hit in this one. Then its flames go out. @ 0x005BFA58
    bool goes() const override;

    ObjectRef m_queen;                               // +0x110, her AI
    ObjectRef m_seen;                                // +0x114, the CQueenPlasmaArcComponent
    // +0x118 not kept, 1 byte: where it goes, which nothing found reads
    int32_t m_combo = -1;                            // +0x11C, the number of the one that it belongs to, below 0: none

 private:
    CQueenAIComponent* queen() const;
};

// vtable 0x006DE4B8
class CQueenPlasmaArcAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x00793D24
    static void declare(Declare<CQueenPlasmaArcAttackComponent>&) {}   // @ 0x0042D2C4
    const CClass* get_class() const override { return &s_class; }

    // Who is hit turns to the left, or to the right from a wall's that was touched on its left. @ 0x0042D334, 0x0042D2C8
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;

 protected:
    void took_life(float much, CEntity& of, const Hit& hit) override;   // in 0x003CA158
};

}  // namespace msr::game
