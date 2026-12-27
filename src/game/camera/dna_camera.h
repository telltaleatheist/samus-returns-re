// The controller ADN, which has the camera while a Metroid's DNA flies to Samus: it goes from the DNA to her, and back to how the level is seen. docs/alpha.md, "Its DNA".
#pragma once
#include <cstdint>

#include "game/camera/boundary_camera.h"
#include "game/world/entity.h"

namespace msr::game {

// vtable 0x006CD4E8
class CADNCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x180;
    static CClass s_class;   // @ 0x0077B3F0
    static void declare(Declare<CADNCameraCtrl>&) {}
    const CClass* get_class() const override { return &s_class; }

    CADNCameraCtrl() = default;                                      // @ 0x002B3524

    void end() override;                                             // @ 0x002B34FC
    bool is_over() const override { return m_is_over; }              // @ 0x002B2C10
    void came() override;                                            // @ 0x002B32A8
    void start_over() override;                                      // @ 0x002B2C1C
    void look_for() override;                                        // @ 0x002B2D1C
    void come_nearer(float delta, bool jumps) override;              // @ 0x002B3318

    void follow(CEntity* dna);                                       // @ 0x002B3178
    void see_both(CEntity* whom);                                    // ours alone: the same, as it is once that is over with which it draws back
    void go_back();                                                  // to Samus's side, from now on. @ 0x002B348C

    EntityHandle m_dna;                              // +0x154
    // +0x158 not kept, 4 bytes: how far away it must be for both and 300 more, which only look_for reads and finds anew
    bool m_is_over = true;                           // +0x15C
    float m_follows_since = 0;                       // +0x160, by the game's clock
    bool m_goes_back = false;                        // +0x164
    float m_goes_back_since = 0;                     // +0x168
    float m_from_distance = 0;                       // +0x16C, where it was then
    Vector3 m_from{0, 0, 0};                         // +0x170
    float m_from_field = 0;                          // +0x17C

 private:
    float distance() const;                          // for Samus and the DNA. @ 0x005A8D6C
    void look_back(const CEntity& player, float now);
};

}  // namespace msr::game
