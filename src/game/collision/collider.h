// A thing that others are tested for contact with: a shape at a place, and the layers it is on. docs/collision.md.
#pragma once
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/shape.h"
#include "game/data/pack_files.h"

namespace msr::game {

// The layers, one bit each. Their names are the original's, from 0x001B3F1C.
enum Layer : uint16_t {
    kGeneric = 0x0001, kAi = 0x0002, kCameraRed = 0x0004, kPlayerCollisions = 0x0008,
    kCharacterPlayer = 0x0010, kHittablePlayer = 0x0020, kCharacterEnemy = 0x0040, kHittableEnemy = 0x0080,
    kDamage = 0x0100, kCharacterFrozen = 0x0200, kHittableProp = 0x0400, kGrappleHelper = 0x0800,
    kHittableEnemyNoAutoaim = 0x1000, kBreakableTileBlocker = 0x2000, kListener = 0x4000, kRotating = 0x8000,
};
// From names with "|" between them; "ALL" is every layer, and a name that isn't one gives none.
uint16_t layers_of(std::string_view names);          // @ 0x001B3F1C

// vtable 0x006E776C
class Collider {                                     // @ 0x001D279C
 public:
    static constexpr uint32_t k3dsSize = 0x90;

    // +0x04 not kept, 36 bytes: who points to it, whose it is, and who is told when it changes
    StringId m_name;                                 // +0x28, its hash at +0x24
    // +0x2C not kept, 8 bytes: the space it is in, and where there (0x001B44D4)
    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x34
    std::unique_ptr<Shape> m_shape;                  // +0x74, given to it by 0x001E5478
    Bounds2 m_bounds;                                // +0x78
    uint16_t m_layers = kGeneric;                    // +0x88
    bool m8A = false;                                // +0x8A, from the file
    // +0x8B not kept, 1 byte: whether the shape is its own to delete; here it always is
    bool m8C = false;                                // +0x8C, a space keeps these in one list and the others by layer (0x001B44D4)
    bool m8D = false;                                // +0x8D
    bool m8E = true;                                 // +0x8E, set when it gets a shape
};

// What a file says of one collider.
struct ColliderRow {
    static constexpr uint32_t k3dsSize = 0x1C;
    StringId m_name;                                 // +0x00
    StringId m_kind;                                 // +0x04, "damage" for example
    StringId m08;                                    // +0x08, often empty
    // +0x0C not kept, 8 bytes: 1 and 0, always
    uint16_t m_layers = 0;                           // +0x14
    std::unique_ptr<Collider> m_collider;            // +0x18
};

// The colliders of a .bmscd or .bmscc file, or of a character's own file, in its order: the layers of the file don't count. Without the rows' other
// uses in 0x001573BC and 0x00157C80, which are the scenario's. False, and no rows, for a damaged file.
bool read_colliders(data::Bytes bytes, bool m8C, std::vector<ColliderRow>& rows);   // @ 0x0017DDB8, less opening the file

}  // namespace msr::game
