// Where a widget is and how it looks: its own values, and the same worked out from its parents. docs/menus.md, "Place".
#pragma once
#include <cstdint>

#include "game/math/vector2.h"

namespace msr::game {

struct Color {
    float r = 1.0f;   // +0x00
    float g = 1.0f;   // +0x04
    float b = 1.0f;   // +0x08
    float a = 1.0f;   // +0x0C
};

// Which part of a widget its X or Y places, and from which edge of the parent it counts.
enum class Edge : int32_t { kOrigin, kMiddle, kNear, kFar };

// A color between two, for t from 0 to 1. A part below 0 in one of them leaves the other's. @ 0x005003E8
Color between(const Color& a, const Color& b, float t);

// What there is to a widget before its stage: what an effect takes it from and to.
struct Look {
    static constexpr uint32_t k3dsSize = 0x38;

    Edge m_across = Edge::kOrigin;    // +0x00
    Edge m_down = Edge::kOrigin;      // +0x04
    Vector2 m_position{0, 0};         // +0x08, in parts of the stage, as sizes are
    float m_angle = 0;                // +0x10, in radians
    Vector2 m_size{1, 1};             // +0x14
    Vector2 m_scale{1, 1};            // +0x1C
    float m_depth = 0;                // +0x24
    Color m_color;                    // +0x28

    // An offset inside the widget as one outside it: scaled and turned. @ 0x001EC178
    Vector2 outside(const Vector2& offset) const;
    // The place of an offset inside the widget. @ 0x00212E00
    Vector2 place_of(const Vector2& offset) const;
    // The smallest upright box around the widget. @ 0x001FB71C
    void box(Vector2& smallest, Vector2& largest) const;
    // Where the widget's origin is in a parent of that size, whatever edges it counts from. @ 0x001D897C, and for a parent
    // of size 1 0x005CB160
    Vector2 origin_in(const Vector2& parent_size) const;
    // The place of an edge or middle of the widget in a parent of size 1, not turned. @ 0x001BD2D4
    Vector2 place_of_edge(Edge across, Edge down) const;
};

struct Placement : Look {
    static constexpr uint32_t k3dsSize = 0x40;
    static constexpr int32_t kParentsStage = 0x7FFFFFFF;

    int32_t m_stage = kParentsStage;  // +0x38, a stage's number
    bool m_enabled = true;            // +0x3C
    bool m_visible = true;            // +0x3D
    bool m_in_tree = false;           // +0x3E
};

// What changed since a widget was last drawn: its own and what it had from its parent.
enum Change : uint32_t {
    kPlaceChanged = 0x01,
    kAngleChanged = 0x02,
    kSizeChanged = 0x04,
    kDepthChanged = 0x08,
    kScaleChanged = 0x10,
    kColorChanged = 0x20,
    kEnabledChanged = 0x40,
    kVisibleChanged = 0x80,
    kAllChanged = 0xFFFFFFFF,
};

// Works out a widget's values from its own and its parent's worked out ones. The place only when it changed, and it is
// scaled and turned with the parent only if that changed as well. @ 0x001D8ACC
void combine(const Placement& parent, Placement& result, const Placement& own, uint32_t parent_changes, uint32_t changes);

}  // namespace msr::game
