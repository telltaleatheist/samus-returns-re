// The controller BOSS, which has the camera in a fight with one of the great creatures: it keeps Samus and the boss in view, goes farther away as they part, and goes up
// to the boss as that dies. docs/scene.md, "How it follows a fight".
#pragma once
#include <cstdint>

#include "game/camera/boundary_camera.h"
#include "game/world/entity.h"

namespace msr::game {

class CBossAIComponent;

// Left out: that the map's signals hear of it as it begins (0x002E87CC).
// vtable 0x006CE038
class CBossCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x228;
    static CClass s_class;   // @ 0x0078E368
    static void declare(Declare<CBossCameraCtrl>&) {}                // @ 0x002D36A4
    const CClass* get_class() const override { return &s_class; }

    CBossCameraCtrl() = default;                                     // @ 0x002D473C

    void begin(CameraObject& camera) override;                       // @ 0x002D4528
    void end() override;                                             // @ 0x002D4698
    // Without a boss, or with a dead one, once its action has no "Ignore Boss Camera Finished". @ 0x002D2A84
    bool is_over() const override;
    void came() override;                                            // the music of the fight begins. @ 0x002D2D9C
    void went() override;                                            // it ends, and it no longer shakes as something pushes it. @ 0x002D2ED4
    void start_over() override;                                      // @ 0x002D2B54
    void look_for() override;                                        // @ 0x002D2D6C
    void come_nearer(float delta, bool jumps) override;              // @ 0x002D36A8

    void watch(CEntity* boss);                                       // null: none. @ 0x002D2BFC
    CEntity* boss() const { return m_boss.get(); }

    EntityHandle m_boss;                     // +0x154
    Vector3 m_seen[4]{};                     // +0x158, the corners of what it sees from as far away as it gets, a little within
    // +0x188 not kept, 48 bytes: m_most, m_least and what is between, written only
    Vector3 m_samus_at{0, 0, 0};             // +0x1B8
    Vector3 m_boss_at{0, 0, 0};              // +0x1C4
    Vector3 m_samus_size{0, 0, 0};           // +0x1D0
    Vector3 m_boss_size{0, 0, 0};            // +0x1DC
    Vector3 m_most{0, 0, 0};                 // +0x1E8, the ends of the space that is to be seen
    Vector3 m_least{0, 0, 0};                // +0x1F4
    float m_room_left = 0;                   // +0x200, as much is to be seen beside Samus
    float m_room_right = 0;                  // +0x204
    float m_room_below = 0;                  // +0x208
    float m_room_above = 0;                  // +0x20C
    bool m_boss_is_dead = false;             // +0x210
    float m_nears_by = 0;                    // +0x214, how fast it goes nearer to one that is dead
    float m_nears_less = 0;                  // +0x218, so much slower in a second
    float m_goes_by = 0;                     // +0x21C, and to its place
    float m_goes_less = 0;                   // +0x220
    float m_share = 0;                       // +0x224, of its speed, which grows to 1

 private:
    struct Room {
        float left = 0, right = 0, below = 0, above = 0;
    };
    bool is_dead_boss() const;
    void find_samus(const CEntity& samus);
    void find_boss(const CEntity& boss);
    Room find_space();                                               // m_most and m_least across and up. Inline at 0x002D2FA4 and 0x002D3884
    float reach() const;                                             // half as wide as that, or as wide as it must be for the height
    float find_distance();                                           // at its beginning. @ 0x002D2FA4
    void look(float delta);                                          // @ 0x002D3884
    void near_dead_boss(float delta);                                // inline there
};

}  // namespace msr::game
