// A thing that others are tested for contact with: a shape at a place, and the layers it is on. docs/collision.md.
#pragma once
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string_id.h"
#include "game/collision/shape.h"
#include "game/data/pack_files.h"

namespace msr::game {

class CCollisionComponent;
class Space;

// The layers, one bit each. Their names are the original's, from 0x001B3F1C.
enum Layer : uint16_t {
    kGeneric = 0x0001, kAi = 0x0002, kCameraRed = 0x0004, kPlayerCollisions = 0x0008,
    kCharacterPlayer = 0x0010, kHittablePlayer = 0x0020, kCharacterEnemy = 0x0040, kHittableEnemy = 0x0080,
    kDamage = 0x0100, kCharacterFrozen = 0x0200, kHittableProp = 0x0400, kGrappleHelper = 0x0800,
    kHittableEnemyNoAutoaim = 0x1000, kBreakableTileBlocker = 0x2000, kListener = 0x4000, kRotating = 0x8000,
    // Two of a level's groups (0x00178E5C).
    kHittable = 0x1CAB, kNavigable = 0x025B,
};
// From names with "|" between them; "ALL" is every layer, and a name that isn't one gives none.
uint16_t layers_of(std::string_view names);          // @ 0x001B3F1C

// By the class of the part whose it is: 0x00790778, 0x0079BF74 and 0x00798340.
enum class Whose : uint8_t { kNobodys, kEntitys, kLevels, kBlocks };

class Collider;

class ColliderListener {
 public:
    static constexpr uint32_t k3dsSize = 4;
    virtual ~ColliderListener() = default;
    virtual void collider_changed(const Collider& which, bool only_layers) = 0;   // table +0x00; there it is told what of it: 1, its shape, 2, its layers
};

// vtable 0x006E776C
class Collider {                                     // @ 0x001D279C
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static constexpr uint32_t kNowhere = 0xFFFFFFFF;

    // Its groups change too. In a tree its new layers count from the next sort on.
    void set_layers(uint16_t layers);                // @ 0x001D2730
    void tell_of_change(bool only_layers = false) const;   // @ 0x001ED054
    void add(ColliderListener& listener);            // once at most. In 0x003BBB80
    void remove(ColliderListener& listener);         // in 0x003BAEF8
    // The shape's box, or the place alone without a shape.
    void find_bounds();                              // @ 0x001ECE90

    HandleLink<Collider> m_link;                     // +0x04
    CCollisionComponent* m_part = nullptr;           // +0x08, whose it is; for an entity's only
    std::vector<ColliderListener*> m_listeners;      // +0x0C, who is told when it changes; a list there, 24 bytes
    // +0x24 not kept, 4 bytes: the number of its row in its part, -1 without one; number_of() looks for it
    StringId m_name;                                 // +0x28
    Space* m_space = nullptr;                        // +0x2C, that it is in
    uint32_t m_number = kNowhere;                    // +0x30, in the space's m_in_tree, 0 for one that isn't in a tree
    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x34
    std::unique_ptr<Shape> m_shape;                  // +0x74, given to it by 0x001E5478
    Bounds2 m_bounds;                                // +0x78
    uint16_t m_layers = kGeneric;                    // +0x88
    bool m8A = false;                                // +0x8A, from the file
    // +0x8B not kept, 1 byte: whether the shape is its own to delete; here it always is
    bool m_in_tree = false;                          // +0x8C, a space keeps these in a tree by place, and the others in groups by layer
    bool m_bounds_grow = false;                      // +0x8D, new bounds are around the old ones too
    bool m_bounds_are_old = true;                    // +0x8E, set when it gets a shape
    Whose m_whose = Whose::kNobodys;                 // ours alone: the class of that part
};

// What a file says of one collider.
struct ColliderRow {
    static constexpr uint32_t k3dsSize = 0x1C;
    StringId m_name;                                 // +0x00
    StringId m_kind;                                 // +0x04, "damage" for example
    StringId m_bone;                                 // +0x08, of the entity's model, that it goes with; often empty: with the entity
    bool m_goes_along = true;                        // +0x0C, with the entity; off: it stays where it was put
    uint32_t m_placed_at = 0;                        // +0x10, the game's step in which an entity's collider was last put where that is
    uint16_t m_layers = 0;                           // +0x14
    std::unique_ptr<Collider> m_collider;            // +0x18
};

// The colliders of a .bmscd or .bmscc file, or of a character's own file, in its order: the layers of the file don't count. Without the rows' other
// uses in 0x001573BC and 0x00157C80, which are the scenario's. False, and no rows, for a damaged file.
bool read_colliders(data::Bytes bytes, bool in_tree, std::vector<ColliderRow>& rows);   // @ 0x0017DDB8, less opening the file

}  // namespace msr::game
