#include "game/collision/space.h"

#include <algorithm>

#include "game/collision/collider.h"
#include "game/collision/line_tests.h"
#include "game/collision/plane.h"
#include "game/collision/shape_tests.h"
#include "game/collision/way_tests.h"

namespace msr::game {
namespace {

void take_out(List<Collider*>& colliders, const Collider& collider) {
    for (Collider*& at : colliders) {
        if (at != &collider) continue;
        at = colliders[colliders.size() - 1];
        colliders.resize(colliders.size() - 1);
        return;
    }
}

// Tells whose shape was touched. vtable 0x006E771C
class ForCollider : public ShapeListener {
 public:
    ForCollider(Collider& collider, TouchListener* listener) : collider_(collider), listener_(listener) {}
    uint32_t touched(uint32_t edge, const Contact& contact) override {   // @ 0x0054587C
        Touch touch{&collider_, edge, contact};
        if (collider_.m_shape->kind() == ShapeKind::kPolygons && (contact.m_says & Contact::kEdge)) {   // 0x005CE14C
            // FIX (A): of two polygon shapes the edge may be the asker's, and the original looks for it here even so, outside the lists
            const auto& polygons = static_cast<const PolygonsShape&>(*collider_.m_shape).m_polygons;
            const uint32_t number = edge >> 16, corner = edge & 0xFFFF;
            if (number < polygons.size() && corner < polygons.begin()[number].m_corners.size()) touch.m_surface = static_cast<uint8_t>(polygons.begin()[number].m_corners.begin()[corner].m_surface);
        }
        touch.m_contact.m_says |= Contact::kColliders;
        return listener_->touched(touch);
    }

 private:
    Collider& collider_;
    TouchListener* const listener_;
};

}  // namespace

void Space::add_group(const StringId& name, uint32_t layers) {
    ColliderGroup group;
    group.m_name = name;
    group.m_layers = layers;
    m_groups.append(group);
}

void Space::add(Collider& collider) {
    m_colliders.push_back(&collider);
    collider.m_space = this;
    if (!collider.m_in_tree) {
        collider.m_number = 0;
        for (ColliderGroup& group : m_groups)
            if (group.m_layers & collider.m_layers) group.m_colliders.append(&collider);
        return;
    }
    collider.m_number = m_in_tree.size();
    m_in_tree.append(&collider);
    m_tree_is_old = true;
    if (m_sorts_at_once) sort();
}

void Space::remove(Collider& collider) {
    const auto at = std::find(m_colliders.begin(), m_colliders.end(), &collider);
    if (at == m_colliders.end()) return;                       // FIX (A): the original reads through null
    m_colliders.erase(at);
    if (!collider.m_in_tree) {
        for (ColliderGroup& group : m_groups)
            if (group.m_layers & collider.m_layers) take_out(group.m_colliders, collider);
    } else {
        if (collider.m_number < m_in_tree.size()) m_in_tree[collider.m_number] = nullptr;   // FIX (A): one that was added twice is nowhere by now
        m_tree_is_old = true;
        if (m_sorts_at_once) sort();
    }
    collider.m_space = nullptr;
    collider.m_number = Collider::kNowhere;
}

bool Space::has(const Collider& collider) const { return std::find(m_colliders.begin(), m_colliders.end(), &collider) != m_colliders.end(); }

void Space::change_layers(Collider& collider, uint32_t from, uint32_t to) {
    for (ColliderGroup& group : m_groups) {
        const bool was = group.m_layers & from, is = group.m_layers & to;
        if (is && !was) group.m_colliders.append(&collider);
        if (was && !is) take_out(group.m_colliders, collider);
    }
}

void Space::sort() {
    if (!m_tree_is_old) return;
    m_tree_layers = 0;
    m_in_tree.clear();
    const uint32_t count = static_cast<uint32_t>(m_colliders.size());
    m_in_tree.reserve(count);
    List<const Bounds2*> boxes(count);
    for (Collider* collider : m_colliders) {
        if (!collider->m_in_tree) continue;
        collider->m_number = m_in_tree.size();
        collider->m_space = this;
        m_in_tree.append(collider);
        if (collider->m_bounds_are_old) collider->find_bounds();
        boxes.append(&collider->m_bounds);
        m_tree_layers |= collider->m_layers;
    }
    build_tree(boxes, m_tree);
    m_tree_is_old = false;
}

namespace {

// Each collider on one of the layers whose box meets that one: first those in the tree, then those of the first group that is for all the layers.
// Until the test's answer has kEnough.
template <class Test> bool test_each(const Space& space, uint32_t layers, const Bounds2& box, TouchListener* listener, Test&& test) {
    uint32_t answer = 0;
    const auto ask = [&](Collider& collider) {
        if (!collider.m_shape) return;                             // FIX (A): the original reads through null
        ForCollider told(collider, listener);
        answer |= test(*collider.m_shape, product(collider.m_place, collider.m_shape->m_place), listener ? &told : nullptr);   // 0x001FDFD0
    };
    const auto asked = [&](const Collider& collider) { return collider.m8A && (collider.m_layers & static_cast<uint16_t>(layers)); };
    if (space.m_tree_layers & layers) {
        visit(space.m_tree, box, [&](uint32_t number) {
            Collider* const collider = space.m_in_tree.begin()[number];
            if (collider && asked(*collider)) ask(*collider);
            return (answer & kEnough) == 0;
        });
    }
    for (const ColliderGroup& group : space.m_groups) {
        if (!(group.m_layers & layers) || (~group.m_layers & layers)) continue;
        for (Collider* const collider : group.m_colliders) {
            if (answer & kEnough) break;
            if (!asked(*collider)) continue;
            if (collider->m_bounds_are_old) collider->find_bounds();
            if (overlap(collider->m_bounds, box)) ask(*collider);
        }
        break;
    }
    return answer & kTouched;
}

}  // namespace

bool Space::test_line(uint32_t layers, const Line& line, TouchListener* listener) {
    return test_each(*this, layers, around(line), listener,
                     [&](const Shape& other, const Matrix& at, ShapeListener* told) { return game::test_line(line, other, at, told); });
}

bool Space::test_shape(uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener, uint32_t flags) {
    const Matrix at = product(place, shape.m_place);
    const Bounds3 box = shape.box(at);
    return test_each(*this, layers, {plane::xy(box.least), plane::xy(box.most)}, listener, [&](const Shape& other, const Matrix& other_at, ShapeListener* told) {
        return &other == &shape ? 0 : test_shapes(&shape, at, &other, other_at, told, flags);
    });
}

bool test_colliders(std::span<Collider* const> colliders, uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener) {
    const Matrix at = product(place, shape.m_place);
    const Bounds3 around_it = shape.box(at);
    const Bounds2 box{plane::xy(around_it.least), plane::xy(around_it.most)};
    uint32_t answer = 0;
    for (Collider* const each : colliders) {
        if (each->m_bounds_are_old) each->find_bounds();
        if (!overlap(each->m_bounds, box) || !each->m8A || !(each->m_layers & layers) || !each->m_shape || each->m_shape.get() == &shape) continue;
        ForCollider told(*each, listener);
        answer |= test_shapes(&shape, at, each->m_shape.get(), product(each->m_place, each->m_shape->m_place), listener ? &told : nullptr, 0);
        if (answer & kEnough) break;
    }
    return answer & kTouched;
}

bool Space::test_way(uint32_t layers, Shape& shape, const Matrix& place, const Vector2& way, TouchListener* listener) {
    const Matrix at = product(place, shape.m_place);
    Matrix there = at;
    there.rows[0][3] = plane::canonical(at.rows[0][3] + way.x), there.rows[1][3] = plane::canonical(at.rows[1][3] + way.y);
    const Bounds3 start = shape.box(at), end = shape.box(there);
    const Bounds2 box = around(Bounds2{plane::xy(start.least), plane::xy(start.most)}, Bounds2{plane::xy(end.least), plane::xy(end.most)});
    return test_each(*this, layers, box, listener, [&](const Shape& other, const Matrix& other_at, ShapeListener* told) {
        return &other == &shape ? 0 : game::test_way(shape, at, other, other_at, way, told);
    });
}

}  // namespace msr::game
