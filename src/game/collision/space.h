// What stands in one space, kept so that what is near can be found. docs/collision.md.
#pragma once
#include <cstdint>
#include <deque>
#include <span>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/math/matrix.h"

namespace msr::game {

class Collider;
class Shape;

// The colliders on some of the layers, for questions about none but those.
struct ColliderGroup {
    static constexpr uint32_t k3dsSize = 0x24;
    StringId m_name;                                 // +0x00
    uint32_t m_layers = 0;                           // +0x04, the other layers at +0x08
    List<Collider*> m_colliders;                     // +0x0C, in no order: the last one takes a removed one's place
};

class Space {
 public:
    static constexpr uint32_t k3dsSize = 0xEC;

    // sorts_at_once: whether each change sorts it anew, as after a space is made; else it waits for sort().
    explicit Space(const StringId& name, bool sorts_at_once = true) : m_name(name), m_sorts_at_once(sorts_at_once) {}   // @ 0x001923F4
    void add_group(const StringId& name, uint32_t layers);      // @ 0x00192C40

    void add(Collider& collider);                    // @ 0x001B44D4
    void remove(Collider& collider);                 // @ 0x001D1EC0, 0x001D1EF8
    bool has(const Collider& collider) const;        // @ 0x00192C14
    void change_layers(Collider& collider, uint32_t from, uint32_t to);   // @ 0x001D258C, its groups only
    // Makes the tree of those that are in one, if anything changed. A collider that moved is only found where it was until then.
    void sort();                                     // @ 0x001D2248

    // Whether the line touches a collider on one of the layers. The listener is told of each contact until it has enough, in no order of distance: first
    // those in the tree, then those of the first group that is for all the layers. A collider in a tree is looked for where it was at the last sort.
    bool test_line(uint32_t layers, const Line& line, TouchListener* listener);   // @ 0x0020B438, 0x00213C50
    // The same for a shape put there, unless it is the collider's own. flags: shape_tests.h. Its box is found anew.
    bool test_shape(uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener, uint32_t flags = 0);   // @ 0x001BD84C, 0x001ECC44

    // The same for a shape that is moved from there along a way.
    bool test_way(uint32_t layers, Shape& shape, const Matrix& place, const Vector2& way, TouchListener* listener);   // @ 0x005DE638, 0x005DE3EC

    StringId m_name;                                 // +0x00
    std::deque<Collider*> m_colliders;               // +0x04, all, in the order they came: a list in the original
    bool m_sorts_at_once;                            // +0x1C
    uint32_t m_tree_layers = 0;                      // +0x20, of any in the tree
    List<BoxNode> m_tree;                            // +0x24, a thing is a collider's number in m_in_tree
    bool m_tree_is_old = false;                      // +0x3C
    List<Collider*> m_in_tree;                       // +0x40, those with +0x8C set. Null for one that was removed since
    List<ColliderGroup> m_groups{0, 4, false};       // +0x58, room for four
};

// The same as Space::test_shape of just those, in their order. In 0x005B4C1C
bool test_colliders(std::span<Collider* const> colliders, uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener);

}  // namespace msr::game
