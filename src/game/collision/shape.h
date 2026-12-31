// The shapes that things are tested for contact with. They lie in the plane of the screen: x and y. docs/collision.md.
#pragma once
#include <cstdint>
#include <memory>
#include <string_view>

#include "game/base/list.h"
#include "game/collision/boxes.h"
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
    // The box around it when it is put there. The place's turn and scale count for a turned box only, and there only the turn.
    virtual Bounds3 box(const Matrix& place) = 0;    // table +0x10
    virtual void scale(float) {}                     // table +0x14: 0x005428A8 for lines and 0x00545674 for polygons do nothing
    virtual std::unique_ptr<Shape> copy() const = 0; // table +0x1C

    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x04
};

// vtable 0x006E7530
class SegmentShape : public Shape {                  // @ 0x001D1B3C
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kSegment; }
    void read(data::FileReader& file) override;      // @ 0x0054280C, without a place
    Bounds3 box(const Matrix& place) override;       // @ 0x005DBE58
    std::unique_ptr<Shape> copy() const override { return std::make_unique<SegmentShape>(*this); }   // @ 0x005DBEDC

    Vector2 m_from{0, 0};                            // +0x44
    Vector2 m_to{0, 0};                              // +0x4C
};

// vtable 0x006E74E0
class CircleShape : public Shape {                   // @ 0x001D1AD0
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    ShapeKind kind() const override { return ShapeKind::kCircle; }
    void read(data::FileReader& file) override;      // @ 0x00542670
    Bounds3 box(const Matrix& place) override;       // @ 0x005DBCB8
    void scale(float by) override;                   // @ 0x005426D8
    std::unique_ptr<Shape> copy() const override { return std::make_unique<CircleShape>(*this); }   // @ 0x005DBD18

    Vector2 m_middle{0, 0};                          // +0x44
    float m_radius = 0;                              // +0x4C
};

// vtable 0x006E74B8
class BoxShape : public Shape {                      // @ 0x001D1A40
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kBox; }
    void read(data::FileReader& file) override;      // @ 0x0054237C
    Bounds3 box(const Matrix& place) override;       // @ 0x005DBBE8
    void scale(float by) override;                   // @ 0x00542408, about its middle
    std::unique_ptr<Shape> copy() const override { return std::make_unique<BoxShape>(*this); }   // @ 0x005DBC30

    Vector2 m_least{0x1.fffffep127f, 0x1.fffffep127f};      // +0x44
    Vector2 m_most{-0x1.fffffep127f, -0x1.fffffep127f};     // +0x4C
};

// Upright. vtable 0x006E7508
class CapsuleShape : public Shape {                  // @ 0x001D1B04
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    ShapeKind kind() const override { return ShapeKind::kCapsule; }
    void read(data::FileReader& file) override;      // @ 0x005426FC
    Bounds3 box(const Matrix& place) override;       // @ 0x005DBD8C
    void scale(float by) override;                   // @ 0x00542780
    std::unique_ptr<Shape> copy() const override { return std::make_unique<CapsuleShape>(*this); }   // @ 0x005DBDD8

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
    Bounds3 box(const Matrix& place) override;       // @ 0x005DBA48
    void scale(float by) override;                   // @ 0x0054210C
    float angle_at(const Matrix& place) const;       // @ 0x00208D90, with the place's turn about z
    float angle_at(const Matrix& place, const Matrix& then) const;   // the same with the turns of two places
    std::unique_ptr<Shape> copy() const override { return std::make_unique<TurnedBoxShape>(*this); }   // @ 0x005DBB10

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
    // With shapes the original has the box around all of them (0x005DBF4C), and scales each (0x00542B4C).
    Bounds3 box(const Matrix&) override { return {}; }
    std::unique_ptr<Shape> copy() const override { return std::make_unique<CompoundShape>(*this); }   // @ 0x005DC090
    // +0x44 not kept, 20 bytes: how many shapes, and four pointers
};

struct Polygon {
    static constexpr uint32_t k3dsSize = 0x30;
    struct Corner {
        static constexpr uint32_t k3dsSize = 0xC;
        Vector2 at{0, 0};                            // +0x00
        uint32_t m_surface = 0;                      // +0x08, what the edge that begins here is made of: nearly always 1, 2 for oil
    };
    List<Corner> m_corners{4, 4};                    // +0x00
    float m18 = 0;                                   // +0x18, close to 0 on the cartridge
    bool m_closed = false;                           // +0x1C
    bool m_bounds_are_old = true;                    // +0x1D
    Bounds2 m_bounds;                                // +0x20
};

// vtable 0x006E7610
class PolygonsShape : public Shape {                 // @ 0x001D1E60
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    ShapeKind kind() const override { return ShapeKind::kPolygons; }
    void read(data::FileReader& file) override;      // @ 0x00544FC4
    Bounds3 box(const Matrix& place) override;       // @ 0x005DE164
    std::unique_ptr<Shape> copy() const override { return nullptr; }   // @ 0x005DE1DC

    List<Polygon> m_polygons{10};                    // +0x44
    Bounds2 m_bounds;                                // +0x5C
    bool m_bounds_are_old = true;                    // +0x6C
    bool m_has_nodes = false;                        // +0x70
    // The tree of all edges. A thing is an edge: its polygon's number times 0x10000, and that of the corner it begins at.
    List<BoxNode> m_nodes;                           // +0x74
    bool m_solid = false;                            // +0x8C, whether what is inside touches them too: those of a level's list (0x00167658)

 private:
    void read_polygons(data::FileReader& file);      // @ 0x00545020
    void read_nodes(data::FileReader& file);         // @ 0x001919E4
    void find_bounds();                              // @ 0x005CDFBC
};

const Polygon* polygon_of(const PolygonsShape& polygons, uint32_t edge);   // that an edge of these belongs to, or null. @ 0x00213924
std::unique_ptr<Shape> new_shape(std::string_view name);     // null for a name that isn't one. Part of 0x001B3CAC, and of 0x0035E4B4
// The kind's name in a file, and the shape after it. Null for a name that isn't one, of which nothing more is read.
std::unique_ptr<Shape> read_shape(data::FileReader& file);   // @ 0x001B3CAC, less giving it to the collider

}  // namespace msr::game
