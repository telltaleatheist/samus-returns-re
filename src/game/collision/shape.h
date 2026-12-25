// The shapes that things are tested for contact with. They lie in the plane of the screen: x and y. docs/collision.md.
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/list.h"
#include "game/data/file_reader.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"

namespace msr::game {

// What kind a shape is, as the original numbers them: one bit each.
enum class ShapeKind : uint32_t { kSegment = 0x01, kCircle = 0x02, kBox = 0x04, kCapsule = 0x08, kPolygons = 0x10, kCompound = 0x20, kTurnedBox = 0x40 };

// @ 0x001E53EC
class Shape {
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    virtual ~Shape() = default;
    virtual ShapeKind kind() const = 0;              // table +0x08
    // Its place, then what the kind has. A file that ends too early spoils the reader.
    virtual void read(data::FileReader& file);       // table +0x0C, @ 0x00545ADC

    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x04
};

// vtable 0x006E7530
class SegmentShape : public Shape {                  // @ 0x001D1B3C
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kSegment; }
    void read(data::FileReader& file) override;      // @ 0x0054280C, without a place

    Vector2 m_from{0, 0};                            // +0x44
    Vector2 m_to{0, 0};                              // +0x4C
};

// vtable 0x006E74E0
class CircleShape : public Shape {                   // @ 0x001D1AD0
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    ShapeKind kind() const override { return ShapeKind::kCircle; }
    void read(data::FileReader& file) override;      // @ 0x00542670

    Vector2 m_middle{0, 0};                          // +0x44
    float m_radius = 0;                              // +0x4C
};

// vtable 0x006E74B8
class BoxShape : public Shape {                      // @ 0x001D1A40
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kBox; }
    void read(data::FileReader& file) override;      // @ 0x0054237C

    Vector2 m_least{0x1.fffffep127f, 0x1.fffffep127f};      // +0x44
    Vector2 m_most{-0x1.fffffep127f, -0x1.fffffep127f};     // +0x4C
};

// Upright. vtable 0x006E7508
class CapsuleShape : public Shape {                  // @ 0x001D1B04
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kCapsule; }
    void read(data::FileReader& file) override;      // @ 0x005426FC

    Vector2 m_middle{0, 0};                          // +0x44
    float m_half_length = 0;                         // +0x4C, of the line between its round ends
    float m_radius = 0;                              // +0x50
};

// vtable 0x006E7490
class TurnedBoxShape : public Shape {                // @ 0x001D19E8
 public:
    static constexpr uint32_t k3dsSize = 0x6C;
    ShapeKind kind() const override { return ShapeKind::kTurnedBox; }
    void read(data::FileReader& file) override;      // @ 0x0054201C

    Vector2 m_middle{0, 0};                          // +0x44
    Vector2 m_across{1, 0};                          // +0x4C, its own x
    Vector2 m_up{0, 1};                              // +0x54, its own y
    Vector2 m_size{0, 0};                            // +0x5C
    float m_angle = 0;                               // +0x64, in radians
    float m68 = 0;                                   // +0x68
};

// The original has room for four shapes, but can't read any (docs/collision.md), so ours has none. vtable 0x006E7558
class CompoundShape : public Shape {                 // @ 0x001D1B74
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    ShapeKind kind() const override { return ShapeKind::kCompound; }
    void read(data::FileReader& file) override;      // @ 0x005428BC
    // +0x44 not kept, 20 bytes: how many shapes, and four pointers
};

struct Bounds2 {
    static constexpr uint32_t k3dsSize = 0x10;
    Vector2 least{0x1.fffffep127f, 0x1.fffffep127f};     // +0x00
    Vector2 most{-0x1.fffffep127f, -0x1.fffffep127f};    // +0x08
};

struct Polygon {
    static constexpr uint32_t k3dsSize = 0x30;
    struct Corner {
        static constexpr uint32_t k3dsSize = 0xC;
        Vector2 at{0, 0};                            // +0x00
        uint32_t m08 = 0;                            // +0x08, 0 to 3 on the cartridge, nearly always 1
    };
    List<Corner> m_corners{4, 4};                    // +0x00
    float m18 = 0;                                   // +0x18, close to 0 on the cartridge
    bool m_closed = false;                           // +0x1C
    bool m_bounds_are_old = true;                    // +0x1D
    Bounds2 m_bounds;                                // +0x20
};

// One of the boxes that a file may give after its polygons. The first is around all of them.
struct PolygonsNode {
    static constexpr uint32_t k3dsSize = 0x14;       // @ 0x001E4D5C, 0x001B3308
    Bounds2 m_bounds;                                // +0x00
    int32_t m10 = 0;                                 // +0x10, comes first in the file
};

// vtable 0x006E7610
class PolygonsShape : public Shape {                 // @ 0x001D1E60
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    ShapeKind kind() const override { return ShapeKind::kPolygons; }
    void read(data::FileReader& file) override;      // @ 0x00544FC4

    List<Polygon> m_polygons{10};                    // +0x44
    Bounds2 m_bounds;                                // +0x5C
    bool m_bounds_are_old = true;                    // +0x6C
    bool m_has_nodes = false;                        // +0x70
    List<PolygonsNode> m_nodes;                      // +0x74
    bool m8C = false;                                // +0x8C

 private:
    void read_polygons(data::FileReader& file);      // @ 0x00545020
    void read_nodes(data::FileReader& file);         // @ 0x001919E4
};

// The kind's name in a file, and the shape after it. Null for a name that isn't one, of which nothing more is read.
std::unique_ptr<Shape> read_shape(data::FileReader& file);   // @ 0x001B3CAC, less giving it to the collider

}  // namespace msr::game
