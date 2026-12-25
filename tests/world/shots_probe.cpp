// Our shots, told what to do by tests/world/shots.py: a letter and four numbers for each step, then what the step needs. A step that asks gets a length
// and a text back, numbers as their bits.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "game/combat/shots.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/screen_point.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/collision_component.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"

using namespace said_shapes;

namespace {

uint32_t tag_now;   // which of the three her action has, by the script's number; 0 none

template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}
std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}

void say_vector(const Vector3& v) { say(v.x, v.y, v.z); }

void say_shot(uint32_t number, const Shot& shot) {
    said += "shot " + std::to_string(number);
    say(uint32_t(shot.m_beam), uint32_t(shot.m_look), shot.m_bits, shot.m_hit_edge);
    say_vector(shot.m_hit.m_at), say_vector(shot.m_hit.m_toward), say_vector(shot.m_hit.m_normal), say(shot.m_hit.m_share, shot.m_hit.m_says, shot.m_quickness);
    for (const Vector3& v : {shot.m_speed, shot.m_added_speed, shot.m_shooter_was_at, shot.m_direction, shot.m_at}) say_vector(v);
    say(uint32_t(shot.m_goes_through_blocks), uint32_t(shot.mB9), uint32_t(shot.m_flies), shot.m_seconds, shot.m_angle, uint32_t(bool(shot.m_shooter))), said += "\n";
}

struct Shooter {
    CEntity entity;
    CMovementComponent movement;
};

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static constexpr const char* kTags[] = {"", "Gun Check Back Hang Distance", "Gun Check Back Analog Distance", "Gun Check Back Analog Fall Distance"};
    return tag_now && std::strcmp(tag, kTags[tag_now]) == 0;
}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    crt::set_game_float_mode();
    std::unique_ptr<LevelShapes> level;
    std::vector<Collider*> all;
    std::unique_ptr<Shooter> shooter;
    CEntity creature;
    CCharClassCollisionComponent plain, only_so_far;
    only_so_far.m45 = true;
    CCollisionComponent parts[2];
    for (CCollisionComponent& part : parts) part.entity = &creature;
    parts[0].settings = &plain, parts[1].settings = &only_so_far;
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    SceneCamera camera;
    camera.m_view->make_matrices();
    CTunableGun& numbers = CTunableGun::s_tunable;
    numbers.check_back_default_distance = 90, numbers.check_back_analog_distance = 120, numbers.check_back_analog_fall_distance = 140, numbers.check_back_hang_distance = 125;
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        Collider* const c = step.which < all.size() ? all[step.which] : nullptr;
        said.clear();
        switch (step.what) {
            case 'f':                                             // the level's two files; no shot is left
                all.clear();
                level = std::make_unique<LevelShapes>();
                g_level_shapes = level.get();
                if (!level->read_walls(bytes(step.a)) || !level->read_cameras(bytes(step.b))) return 1;
                for (ColliderRow& row : level->m_walls) all.push_back(row.m_collider.get());
                g_shots = Shots();
                shooter.reset();
                continue;
            case 'k': bytes(step.a), level->use_walls(StringId("collision")); continue;   // which reading the files does in the original
            case 'p': c->m_place = read_one<Matrix>(), c->m_bounds_are_old = true; continue;
            case 't': c->m_in_tree = step.a != 0; continue;
            case 'c': if (const float by = read_one<float>(); c->m_shape) c->m_shape->scale(by); continue;
            case 'a': level->m_space.add(*c); continue;
            case 's': level->m_space.sort(); continue;
            case 'W': c->m_whose = Whose(step.a), c->m_part = c->m_whose == Whose::kEntitys ? &parts[step.b] : nullptr; continue;
            case 'S': {                                           // who shoots; a, bits: there, moves, moves as a player. b: the action's tag
                const Vector3 at = read_one<Vector3>(), speed = read_one<Vector3>();
                if (!(step.a & 1)) { shooter.reset(); continue; }
                if (!shooter) shooter = std::make_unique<Shooter>();
                shooter->entity.place.put_at(at);
                shooter->movement.real_speed = speed;
                shooter->entity.ways[size_t(Way::kMovement)] = step.a & 2 ? &shooter->movement : nullptr;
                shooter->entity.ways[size_t(Way::kPlayerMovement)] = step.a & 4 ? &shooter->movement : nullptr;
                tag_now = step.b;
                continue;
            }
            case 'F': {                                           // one more shot; a: the beam, b, bits: three, charged, +0x05, +0xB9, looks behind
                const Vector3 muzzle = read_one<Vector3>(), direction = read_one<Vector3>(), added = read_one<Vector3>();
                Shot* const shot = g_shots.take(Beam(step.a));
                if (!shot) { said = "none\n"; break; }
                shot->m_at = muzzle, shot->m_direction = direction, shot->m_added_speed = added, shot->m_bits = 0;
                shot->begin({step.b & 1 ? 2 : 0, (step.b & 2) != 0, (step.b & 4) != 0}, shooter ? &shooter->entity : nullptr, step.b & 8);
                if (leave_gun(*shot, shooter ? &shooter->entity : nullptr, muzzle, direction, step.b & 16)) shot->m_flies = false;
                say_shot(uint32_t(shot - g_shots.m_shots.data()), *shot);
                break;
            }
            case 'T': {                                           // a step of all
                bool flew[Shots::kMost];
                for (uint32_t i = 0; i < Shots::kMost; ++i) flew[i] = g_shots.m_shots[i].m_flies;
                g_shots.step(read_one<float>());
                for (uint32_t i = 0; i < Shots::kMost; ++i)
                    if (flew[i]) say_shot(i, g_shots.m_shots[i]);
                break;
            }
            case 'E': g_shots.end_all(); continue;
            case 'V': g_level_shapes = step.a ? level.get() : nullptr; continue;
            case 'C': {                                           // the camera; a: whether anything is drawn, b: whether there is one
                camera.m_view->m_field = read_one<float>();
                camera.m_view->m_matrices->m_view = read_one<Matrix>();
                drawing->m_on = step.a != 0;
                drawing->m_scene->m_passes[0]->m_camera = step.b ? &camera : nullptr;
                continue;
            }
            case 'w': {                                           // where a place is seen
                const Vector3 at = read_one<Vector3>();
                ScreenPoint on;
                const bool there = find_on_screen(at, 0, on);
                said = "seen", say(there, on.x, on.y), said += "\n";
                break;
            }
            default: return 1;
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
    std::_Exit(0);
}
