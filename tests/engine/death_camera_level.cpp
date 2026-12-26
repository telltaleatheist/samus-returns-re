// What stands around the controller in test_death_camera.py: the player, the camera and the controller behind it. In a file of its own, as the test's glue would have to lay out every class of these headers.
#define private public
#include "game/camera/boundary_camera.h"
#include "game/camera/camera_component.h"
#undef private
#include <bit>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>

#include "game/camera/death_camera.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"

void said(const std::string& what);   // the glue's

using namespace msr;
using namespace msr::game;

namespace {

template <class T> struct Room {
    alignas(16) char bytes[sizeof(T)];
    T* operator->() { return reinterpret_cast<T*>(bytes); }
    T* get() { return reinterpret_cast<T*>(bytes); }
};
Room<EntityLists> lists;
Room<CEntity> player;
Room<CLifeComponent> life;
Room<CCameraComponent> part;
Room<CameraObject> camera;
const EntityHandle its_handle(player.get());   // not in a case, where it would count
Vector3 stands;
CCameraCtrl* behind;

struct Before : CCameraCtrl {
    const CClass* get_class() const override { return &CCameraBoundaryCtrl::s_class; }
};
union BeforeRoom {
    BeforeRoom() {}
    ~BeforeRoom() {}
    Before as_controller;
    char bytes[sizeof(CCameraBoundaryCtrl)];
} before;

float real(uint32_t bits) { return std::bit_cast<float>(bits); }

void set_up(const uint32_t* given) {
    std::memset(lists.bytes, 0, sizeof lists.bytes);
    if (given[3]) new (&lists->m_player) EntityHandle(its_handle);
    player->place.put_at({real(given[0]), real(given[1]), real(given[2])});
    player->ways[size_t(Way::kLife)] = life.get();
    life->m_state = CLifeComponent::State(given[4]);
    stands = {real(given[9]), real(given[10]), real(given[11])};
}

}  // namespace

uint32_t is_over(const uint32_t* given) {
    set_up(given);
    return CDeathCameraCtrl().is_over();
}

void begins(const uint32_t* given) {
    static const char* const kNames[] = {"", "METROID", "BOSS", "ANIMATED"};
    set_up(given);
    CDeathCameraCtrl controller;
    controller.m_part = part.get();
    CLogicCamera of_level;
    of_level.min_extra_z_distance = real(given[6]);
    if (of_level.min_extra_z_distance != 0) controller.m_level_camera = ObjectRef(&of_level);
    std::memset(before.bytes, 0, sizeof before.bytes);
    new (&before.as_controller) Before;
    before.as_controller.m_name = StringId(kNames[given[5]]);
    reinterpret_cast<CCameraBoundaryCtrl*>(before.bytes)->m_push = {real(given[7]), real(given[8])};
    behind = given[5] ? &before.as_controller : nullptr;
    controller.begin(*camera.get());
    before.as_controller.~Before();
}

namespace msr::game {
EntityLists& game_entities() { return *lists.get(); }
CLifeComponent* life_of(const CEntity& of) { return static_cast<CLifeComponent*>(of.way(Way::kLife)); }
Vector3 SceneCamera::place() { return stands; }
CCameraCtrl* CCameraComponent::next() const { return behind; }
void CCameraComponent::stop_shaking() { said("shakes end"); }
CClass CCameraBoundaryCtrl::s_class, CLogicCamera::s_class;
bool ObjectPlace::move_to(const Vector3&) { return false; }
void ObjectPlace::put_at(const Vector3& to) { m_matrix.rows[0][3] = to.x, m_matrix.rows[1][3] = to.y, m_matrix.rows[2][3] = to.z; }
CClass CCameraCtrl::s_class;
void CCameraCtrl::begin(CameraObject&) {
    const float wanted[] = {m_wanted.position.x, m_wanted.position.y, m_wanted.position.z, m_wanted.direction.x, m_wanted.direction.y, m_wanted.direction.z};
    std::string all = "begins";
    for (const float one : wanted) {
        char text[16];
        std::snprintf(text, sizeof text, " %08X", std::bit_cast<uint32_t>(one));
        all += text;
    }
    said(all);
}
void CCameraCtrl::end() {}
void CCameraCtrl::aim(float, bool) {}
void CCameraCtrl::take_field() {}
void CCameraCtrl::step(float) {}
void CCameraCtrl::jump() {}
void CCameraCtrl::ease(float) {}
}
