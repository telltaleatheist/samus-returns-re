// The shapes in the menus that can be touched, by name: closed lines of points on a stage. docs/menus.md, "Shapes".
#pragma once
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

struct TouchShape {
    static constexpr uint32_t k3dsSize = 0x30;

    // Whether the point is in it; one on a corner is. by_crossings: by counting the sides beside the point, which is right for
    // any shape. The menus don't: they look along a slanting line for the nearest side, and which way that one faces.
    bool holds(const Vector2& point, bool by_crossings = false) const;   // @ 0x006BE234
    void measure() const;                                                // @ 0x006BEEC4, and inline in 0x0044B6D4

    List<Vector3> m_points{0, 4};          // +0x00, with z 0
    // +0x18 not kept, 4 bytes: null in every one seen
    bool m_is_closed = false;              // +0x1C, without which it holds nothing
    mutable bool m_box_out_of_date = true;         // +0x1D
    mutable float m_least_x = 0;                   // +0x20
    mutable float m_least_y = 0;                   // +0x24
    mutable float m_most_x = 0;                    // +0x28
    mutable float m_most_y = 0;                    // +0x2C
};

// The part of the menus' manager that holds them.
class TouchShapes {
 public:
    // A later one of the same name hides the first, which stays for the widgets that have it.
    void add(const StringId& name, std::unique_ptr<TouchShape> shape);   // @ 0x0044B6D4
    TouchShape* find(uint32_t name) const;                               // @ 0x0044BB80, by the name's hash; null when there is none
    const std::vector<std::pair<StringId, std::unique_ptr<TouchShape>>>& all() const { return shapes_; }

 private:
    std::vector<std::pair<StringId, std::unique_ptr<TouchShape>>> shapes_;
};

TouchShapes& touch_shapes();   // the manager's

}  // namespace msr::game
