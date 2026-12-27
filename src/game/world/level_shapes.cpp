#include "game/world/level_shapes.h"

#include "game/base/string.h"
#include "game/engine/blackboard.h"

namespace msr::game {

LevelShapes* g_level_shapes = nullptr;

namespace {

// @ 0x007608B4: what a scenario's section keeps the name of its walls under
const StringId& walls_key() {
    static const StringId name("ActiveScenarioCollider");
    return name;
}

Collider* find(std::vector<ColliderRow>& rows, const StringId& name) {
    for (ColliderRow& row : rows)
        if (row.m_collider->m_name == name) return row.m_collider.get();
    return nullptr;
}

}  // namespace

LevelShapes::LevelShapes() : m_space(StringId("ScenarioCollisionScene"), false), m_camera_space(StringId("CameraCollisionScene"), false) {
    m_space.add_group(StringId("Hittable"), kHittable);
    m_space.add_group(StringId("Navigable"), kNavigable);
    m_space.add_group(StringId("Damage"), kDamage);
    m_space.add_group(StringId("BreakableTileBlocker"), kBreakableTileBlocker);
}

bool LevelShapes::read_walls(data::Bytes bytes) {
    const bool good = read_colliders(bytes, false, m_walls);
    for (ColliderRow& row : m_walls) row.m_collider->m_whose = Whose::kLevels;
    return good;
}

void LevelShapes::use_walls(const StringId& name, Blackboard* board, uint32_t section) {
    Collider* const walls = find(m_walls, name);
    if (!walls || walls == m_walls_in_use) return;
    if (m_walls_in_use) m_space.remove(*m_walls_in_use);
    m_walls_in_use = walls;
    m_space.add(*walls);
    if (board) board->set(section, walls_key(), String(walls->m_name.c_str()));
}

void LevelShapes::use_kept_walls(Blackboard& board, uint32_t section) {
    String kept("");
    board.get(section, walls_key(), &kept);
    const StringId name(kept.c_str());
    use_walls(name.empty() ? StringId("collision") : name);
}

Collider* LevelShapes::camera(const StringId& name) { return find(m_cameras, name); }

void LevelShapes::use_camera(const StringId& name) {
    Collider* const its = camera(name);
    if (its && !m_camera_space.has(*its)) m_camera_space.add(*its);
}
void LevelShapes::stop_camera(const StringId& name) {
    Collider* const its = camera(name);
    if (its && m_camera_space.has(*its)) m_camera_space.remove(*its);
}

}  // namespace msr::game
