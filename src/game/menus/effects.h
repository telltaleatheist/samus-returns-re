// The four effects: blinking, a change of color, a move, a shake. docs/menus.md, "Effects".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/menus/effect.h"
#include "game/menus/placement.h"

namespace msr::game {

class CDisplayObject;

// The widget's color goes to another and back.
// vtable 0x006E6104
class BlinkEffect : public Effect {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static const StringId kName;   // "BlinkFX", kept at *0x00707EF8
    explicit BlinkEffect(CDisplayObject& widget) : m_widget(&widget) {}   // @ 0x00506C98
    ~BlinkEffect() override;                 // @ 0x00506D10
    const StringId& name() const override;   // @ 0x005CBBB8
    void step(float seconds) override;       // @ 0x00506A40
    bool is_over() const override;           // @ 0x005CBB98

    // Seconds there and back; below 0: it doesn't blink. inline at 0x004A6E80
    void set_period(float period);

    bool m_is_new = false;             // +0x04, takes the widget's color at its next step
    Color m_color{0, 0, 0, 0};         // +0x08, a part below 0 leaves that part of the widget's color alone
    float m_period = -1;               // +0x18
    float m_seconds_left = -1;         // +0x1C, below 0: without an end
    Color m_widgets_color{0, 0, 0, 0}; // +0x20, which it gets back at the end
    float m_time = 0;                  // +0x30
    CDisplayObject* m_widget;          // +0x34
};

// The widget's color goes to another, and stays.
// vtable 0x006E5FDC
class FadeEffect : public Effect {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static const StringId kName;   // "FadeFX", kept at *0x007082B0
    explicit FadeEffect(CDisplayObject& widget) : m_widget(&widget) {}    // @ 0x00504B34
    ~FadeEffect() override;                  // @ 0x00504BA8
    const StringId& name() const override;   // @ 0x005CBB7C
    void step(float seconds) override;       // @ 0x005049C8
    bool is_over() const override;           // @ 0x005CBB5C

    bool m_is_new = false;             // +0x04
    Color m_from{0, 0, 0, 0};          // +0x08
    Color m_to{0, 0, 0, 0};            // +0x18, a part below 0 leaves that part alone
    float m_time = 0;                  // +0x28
    float m_length = -1;               // +0x2C, below 0: over
    CDisplayObject* m_widget;          // +0x30
};

// The widget goes from one place, angle, depth and scale to another.
// vtable 0x006E54E4
class MoveEffect : public Effect {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static const StringId kName;   // "TransformInterpFX", kept at *0x00708EC4
    enum Curve : uint16_t { kStraight = 1, kSlowingDown = 2 };

    explicit MoveEffect(CDisplayObject& widget) : m_widget(&widget) {}    // @ 0x004EF33C
    ~MoveEffect() override;                  // @ 0x004EF41C
    const StringId& name() const override;   // @ 0x005CB924
    void step(float seconds) override;       // @ 0x004EF0E4
    bool is_over() const override;           // @ 0x005CB910

    // `what`: which of place, angle, depth and scale, as in Change. The edges: whose place it is that moves evenly.
    // @ 0x004EEFA4
    void start(float seconds, const Look& from, const Look& to, uint16_t curve, uint32_t what, Edge across, Edge down);
    // From where the widget is. @ 0x004EF0A8
    void start(float seconds, const Look& to, uint16_t curve, uint32_t what, Edge across, Edge down);

    CDisplayObject* m_widget;          // +0x04
    Look m_from;                       // +0x08
    Look m_to;                         // +0x40
    Edge m_across = Edge::kNear;       // +0x78
    Edge m_down = Edge::kNear;         // +0x7C
    uint16_t m_curve = kStraight;      // +0x80
    uint32_t m_what = kAllChanged;     // +0x84
    float m_length = 0;                // +0x88
    float m_time = 0;                  // +0x8C
    bool m_is_running = false;         // +0x90
};

// The widget shakes up and left and back, as a curve of easing.h says.
// vtable 0x006E6468
class ShakeEffect : public Effect {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static const StringId kName;   // "ShakeFX", kept at *0x00708D04
    explicit ShakeEffect(CDisplayObject& widget) : m_widget(&widget) {}   // @ 0x00516CF4
    ~ShakeEffect() override;                 // @ 0x00516D44
    const StringId& name() const override;   // @ 0x005CBC24
    void step(float seconds) override;       // @ 0x00516BB4
    bool is_over() const override;           // @ 0x005CBC08

    String m_curve{""};                // +0x04, none: over
    float m_strength = 1;              // +0x18
    float m_length = 1;                // +0x1C
    float m_time = 0;                  // +0x20
    Vector2 m_from{0, 0};              // +0x24
    CDisplayObject* m_widget;          // +0x2C
};

}  // namespace msr::game
