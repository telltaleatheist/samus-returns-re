// A light that stands in a pass, and the item that the drawer takes. docs/graphics.md, "The lights".
#pragma once
#include <cstdint>

#include "game/graphics/lights.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

enum LightPulse : int32_t { kNoPulse = 0, kUpAndDown = 1, kNothingRandom = 2 };

struct ModelObject;

struct DrawnLight : DrawnItem {                        // @ 0x001743F0, 0x001564F8
    static constexpr uint32_t k3dsSize = 0x88;

    DrawnLight();
    ~DrawnLight() { stop(); }
    DrawnLight(const DrawnLight&) = delete;
    DrawnLight& operator=(const DrawnLight&) = delete;

    SceneLight* light() const { return static_cast<SceneLight*>(m_drawn); }   // null: none any more
    void stop();                                       // 0x0058593C
    void step();                                       // @ 0x00585974, by the clock's own time
    void show(SceneLight* light, bool moves);          // in 0x00585718, in place of the one it has
    void move(const Vector3& to);                      // @ 0x001B8DE4
    void follow(const ModelObject* model, const float* strength) { m_strength_of = model, m_strength_too = strength; }
    void settle_bounds();                              // @ 0x00174388, 0x001D964C: as far as it reaches

    Bounds m_bounds;                                   // +0x08
    // +0x40 not kept, 4 bytes: a switch that nothing seen reads
    void* m_drawn;                                     // +0x44, a SceneLight
    // +0x48 not kept, 4 bytes: its name
    float m_time = 0.0f;                               // +0x4C, in what its file moves of it
    float m_speed = 0.0f;                              // +0x50, of that; 0: nothing moves
    float m_corner_strength_first;                     // +0x54, as they were when it was made
    float m_pixel_strength_first;                      // +0x58
    float m5C[4] = {};                                 // +0x5C
    int32_t m_pulse = kNoPulse;                        // +0x6C, a LightPulse
    float m_pulse_speed = 0.0f;                        // +0x70, turned round at each end
    float m_pulse_from = 0.0f;                         // +0x74
    float m_pulse_to = 0.0f;                           // +0x78
    float m_pulse_rest = 0.0f;                         // +0x7C, in seconds, at the first of the two ends
    float m_pulse_rest_left = 0.0f;                    // +0x80
    const float* m_strength_too = nullptr;             // +0x84, taken in each step; null: it stays
    const ModelObject* m_strength_of = nullptr;        // ours alone: the model that has that number, null for none
};

// vtable 0x006E82F4
class LightInPass : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0xE0;
    // As the original numbers them here, the other way round than LightKind.
    enum Shape : uint8_t { kPoint = 1, kSpot = 2, kDirection = 3 };

    LightInPass();                                     // @ 0x00198444
    ~LightInPass() override { delete m_item; }         // @ 0x0057E194, 0x0057E138
    LightInPass(const LightInPass&) = delete;
    LightInPass& operator=(const LightInPass&) = delete;
    void set_shape(Shape shape);                       // @ 0x00198330
    void set_farthest(float distance);                 // @ 0x00154E74
    void set_place(const Vector3& place);              // +0x18 @ 0x00198374
    void set_steps(bool steps);                        // +0x38 @ 0x0057E01C
    void show(SceneLight* light, bool moves);          // +0x48 @ 0x0057DF7C
    void stop() override { m_item->stop(); }           // @ 0x0058593C
    void step(float) override;                         // @ 0x0057E05C
    void set_on(bool on) override;                     // @ 0x00173844
    DrawnItem* item() override { return m_item; }      // @ 0x001743E4, 0x005E0644

    DrawnLight* m_item;                                // +0xD8
    uint8_t m_shape = 0;                               // +0xDC, a Shape once it has one
};

}  // namespace msr::game
