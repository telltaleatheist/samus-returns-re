// What draws the items of a world's pass. docs/graphics.md, "The world's pass".
#pragma once
#include "game/base/list.h"
#include "game/graphics/item_drawer.h"
#include "game/graphics/picture_effects.h"

namespace msr::game {

struct DrawnLight;
struct Drawer;

// vtable 0x006E8C28
class WorldItemDrawer : public ItemDrawer {
 public:
    static constexpr uint32_t k3dsSize = 0xAEC;

    explicit WorldItemDrawer(uint32_t screen) : m_screen(screen) {}   // @ 0x0019ADF4
    void start() override;                    // @ 0x00590774
    void draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) override;   // @ 0x00590608
    void tell_effect(EffectNumber which, const float (&value)[4]);   // @ 0x00590788
    void set_fog(const float (&color)[4], float start, float end);   // @ 0x00590C80
    WorldItemDrawer* world_drawer() override { return this; }

    List<DrawnLight*> m_lights{0, 10};        // +0x04, those among its items
    List<DrawnItem*> m_drawn{0, 10};          // +0x1C, those to draw
    List<DrawnItem*> m_depth_first{0, 10};    // +0x34, materials over models that write depth: into the depth alone, before all others
    Drawer* m_drawer = nullptr;               // +0x4C, from start() on
    const CameraView* m_camera = nullptr;     // +0x50, while it draws
    // +0x54 not kept, 24 bytes: a copy of one of the next two
    PassView m_picture_view{0, 0, 400, 240, 0.0f, 1.0f};   // +0x6C, in the picture that the original draws to first
    // +0x84 not kept, 24 bytes: where on the screen that picture goes, the whole of it
    float m_fog_color[4] = {};                // +0x9C
    // +0xAC not kept, 16 bytes: not looked at
    float m_fog_start = 0.0f;                 // +0xBC
    float m_fog_end = 0.0f;                   // +0xC0
    float m_fog_reach = 1.0f;                 // +0xC4, how many times farther the fog ends, for the drawer's m8C54
    uint32_t m_screen;                        // +0xC8
    // +0xCC not kept, 2544 bytes: the effects' programs, which PictureEffects has
    Vector3 m_bloom_color{0.2f, 0.2f, 0.2f};  // +0xABC
    Vector3 m_color_factor{1, 1, 1};          // +0xAC8
    // +0xAD4 not kept, 16 bytes: of an effect that nothing turns on
    bool m_effects_on = true;                 // +0xAE4
    bool m_bloom_on = true;                   // +0xAE5
    bool m_phase_drift_on = false;            // +0xAE6
    // +0xAE7 not kept, 1 byte: for the effect that nothing turns on
    bool m_draws_always = false;              // +0xAE8, even when no other pass draws
    bool m_fog = false;                       // +0xAE9
    // +0xAEA not kept, 2 bytes: only copied in what was read

 private:
    void sort_items(DrawnItem* const* items, uint32_t count);   // @ 0x0058F8CC
    void draw_pass(const PassLook& look);                       // @ 0x0058F700 and 0x00590898, without the effects
};

}  // namespace msr::game
