#include "game/collision/collider.h"

#include <algorithm>
#include <utility>

#include "game/collision/space.h"
#include "game/data/file_reader.h"

namespace msr::game {
namespace {

constexpr size_t kHead = 8;   // what the file is, and its version: nothing looks at them

constexpr std::pair<std::string_view, uint16_t> kLayers[] = {
    {"GENERIC", kGeneric}, {"AI", kAi}, {"CAMERA_RED", kCameraRed}, {"PLAYER_COLLISIONS", kPlayerCollisions},
    {"CHARACTER_PLAYER", kCharacterPlayer}, {"HITTABLE_PLAYER", kHittablePlayer}, {"CHARACTER_ENEMY", kCharacterEnemy},
    {"HITTABLE_ENEMY", kHittableEnemy}, {"DAMAGE", kDamage}, {"CHARACTER_FROZEN", kCharacterFrozen}, {"HITTABLE_PROP", kHittableProp},
    {"GRAPPLE_HELPER", kGrappleHelper}, {"HITTABLE_ENEMY_NO_AUTOAIM", kHittableEnemyNoAutoaim},
    {"BREAKABLE_TILE_BLOCKER", kBreakableTileBlocker}, {"LISTENER", kListener}, {"ROTATING", kRotating}, {"ALL", uint16_t{0xFFFF}},
};

// @ 0x001926BC
ColliderRow read_row(data::FileReader& file, bool in_tree) {
    ColliderRow row;
    row.m_name = StringId(file.text());
    row.m_kind = StringId(file.text());
    row.m_bone = StringId(file.text());
    row.m_layers = layers_of(file.text());
    row.m_collider = std::make_unique<Collider>();
    Collider& collider = *row.m_collider;
    collider.m_name = row.m_name;
    collider.m_in_tree = in_tree;
    collider.m_layers = row.m_layers;
    collider.m8A = file.flag();
    collider.m_shape = read_shape(file);
    return row;
}

}  // namespace

uint16_t layers_of(std::string_view names) {
    uint16_t layers = 0;
    while (!names.empty()) {
        const size_t end = std::min(names.find('|'), names.size());
        for (const auto& [name, layer] : kLayers)
            if (names.substr(0, end) == name) layers |= layer;
        names.remove_prefix(std::min(end + 1, names.size()));
    }
    return layers;
}

void Collider::set_layers(uint16_t layers) {
    if (m_layers == layers) return;
    const uint16_t before = m_layers;
    m_layers = layers;
    if (m_space) m_space->change_layers(*this, before, layers);
    tell_of_change(true);
}

void Collider::tell_of_change(bool only_layers) const {
    const auto listeners = m_listeners;              // one may stop listening now
    for (ColliderListener* const each : listeners) each->collider_changed(*this, only_layers);
}

void Collider::add(ColliderListener& listener) {
    if (std::ranges::find(m_listeners, &listener) == m_listeners.end()) m_listeners.push_back(&listener);
}

void Collider::remove(ColliderListener& listener) { std::erase(m_listeners, &listener); }

void Collider::find_bounds() {
    m_bounds_are_old = false;
    if (!m_shape) {
        const Vector2 at{m_place.rows[0][3], m_place.rows[1][3]};
        m_bounds = {at, at};
        return;
    }
    const Bounds3 box = m_shape->box(product(m_place, m_shape->m_place));
    const Bounds2 now{{box.least.x, box.least.y}, {box.most.x, box.most.y}};
    m_bounds = m_bounds_grow ? around(m_bounds, now) : now;
}

bool read_colliders(data::Bytes bytes, bool in_tree, std::vector<ColliderRow>& rows) {
    rows.clear();
    data::FileReader file(bytes);
    file.skip(kHead);
    const uint32_t layers = file.take<uint32_t>();
    for (uint32_t i = 0; i < layers && file.good(); ++i) {
        file.text();                                             // the layer's name, for the editor
        const uint32_t count = file.take<uint32_t>();
        for (uint32_t j = 0; j < count && file.good(); ++j) rows.push_back(read_row(file, in_tree));
    }
    if (!file.good()) rows.clear();                              // FIX (A): the original goes on with what the memory held
    return file.good();
}

}  // namespace msr::game
