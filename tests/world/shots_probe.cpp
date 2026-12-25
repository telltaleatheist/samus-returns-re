// Our shots, told what to do by tests/world/shots.py and shot_pictures.py: a letter and four numbers for each step, then what the step needs. A step that asks gets a length
// and a text back, numbers as their bits.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/shots.h"
#include "game/engine/game_clock.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/screen_point.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/blocks.h"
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

void say_picture(const Billboard& b) {
    say_vector(b.m_at);
    for (float part : b.m_color) say(part);
    for (uint32_t each : {uint32_t(b.m_column), uint32_t(b.m_row), uint32_t(uint8_t(b.m_across)), uint32_t(uint8_t(b.m_up)), uint32_t(b.m_turn)}) say(each);
}
template <class T, size_t N> void say_all(const T (&all)[N]) {
    for (const T& each : all) say(each);
}
// The shots' own and their glow, for one that isn't charged and one that is.
HeldBillboards& held(uint32_t which) { return *(which & 1 ? g_shots.m_pictures.m_shown_glows : g_shots.m_pictures.m_shown)[0][which >> 1]; }

void say_start() {
    for (uint32_t i = 0; i < 4; ++i) {
        const BillboardItem& item = *held(i).m_object.m_item;
        said += "item", say(uint32_t(held(i).m_object.m_can_be_unseen), uint32_t(held(i).m_object.m_on), item.m_room, item.m_piece[0], item.m_piece[1], item.m_times);
        say_all(item.m_blend), say_all(item.m_color);
        for (const auto& color : item.m_mix) say_all(color);
        say(uint32_t(item.m_twice), uint32_t(item.m_turned)), said += "\n";
        const Material& material = item.m_material;
        const resource::MaterialState& state = material.m_state;
        said += "material", say(material.m_cull, state.mAC, state.depth_compare, state.light_strength, state.flags, state.blend), say_all(state.blending);
        for (const uint8_t on : {state.lit, state.alpha_test, state.depth_test, state.depth_write, state.stencil}) say(uint32_t(on));
        say(uint32_t(material.m_corner_lights));
        for (int part = 0; part < 4; ++part)
            for (const auto& color : material.m_mix_bytes) say(uint32_t(color[part]));
        const resource::TextureSettings& texture = item.m_texture;
        say(uint32_t(material.m_textures[0] == &texture), uint32_t(texture.place)), say_all(texture.scale), say(texture.angle), say_all(texture.offset), say(texture.wrap_t, texture.wrap_s, texture.m24[0]), said += "\n";
        const ObjectNode& node = item.m_node;
        said += "node", say(uint32_t(node.m_mesh == &item.m_mesh), uint32_t(node.m_material == &material), uint32_t(node.m_id != nullptr), node.m0C, uint32_t(node.m11));
        for (const auto& row : item.m_mesh.m_parts[0].m_rows[0].rows) say_all(row);
        said += "\n";
    }
    for (uint32_t i = 0; i < 2; ++i) {
        const ShotLook& look = g_shots.m_pictures.m_looks[0][i];
        said += "look", say(uint32_t(look.m_parts.size())), say_all(look.m_glow_color), say(look.m_glow_across, look.m_glow_up), said += "\n";
        for (const ShotPart& part : look.m_parts) {
            said += "part", say_vector(part.m_shift), say_all(part.m_color);
            say(part.m_first_row, part.m_columns, part.m_rows, part.m_across, part.m_up), said += "\n";
        }
    }
    for (const auto& group : g_shots.m_pictures.m_lists)
        for (const auto& list : group)
            for (const Billboard& each : list) said += "begins", say(uint32_t(each.m_column), uint32_t(each.m_row)), said += "\n";
}
void say_filled(HeldBillboards& of) {
    const BillboardItem& item = *of.m_object.m_item;
    said += "given", say(item.m_count), said += "\n";
    for (uint32_t i = 0; i < item.m_count; ++i) said += "picture", say_picture(item.m_all[i]), said += "\n";
    const bool fresh = item.m_given;
    of.m_object.step(0);
    if (!fresh) return;
    const IndexBuffer* const indices = item.m_mesh.m_parts[0].m_indices;
    said += "seen", say(indices ? indices->m_count : 0, uint32_t(item.m_mesh.m_vertices != nullptr), uint32_t(indices != nullptr), uint32_t(item.m_node.m10)), said += "\n";
    const FilledBillboards& filled = item.m_filled[item.m_in_use];
    for (uint32_t i = 0; i < filled.m_count; ++i) {
        const BillboardCorner& c = filled.m_corners[i];
        said += "corner", say_vector(c.m_at), say_vector(c.m_toward), say_all(c.m_on_texture), say_all(c.m_color), said += "\n";
    }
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
// One without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t) {
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    crt::set_game_float_mode();
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Blocks> blocks;
    GameClock clock{};
    g_clock = &clock;
    std::vector<Collider*> all;
    std::vector<Billboard> pictures;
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
                g_level_blocks = nullptr, blocks.reset();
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
                if (!g_shots.m_pictures.m_shown[0][0]) break;
                for (uint32_t i = 0; i < Shots::kMost; ++i) {
                    const Shot& shot = g_shots.m_shots[i];
                    if (!shot.m_flies) continue;
                    said += "kept " + std::to_string(i), say(shot.m_kept), said += "\n";
                    for (uint32_t j = 0; j < Shot::kMostPictures; ++j)
                        if (shot.m_kept >> j & 1) said += "picture", say_picture(shot.m_pictures[j]), said += "\n";
                }
                for (uint32_t i = 0; i < 4; ++i) say_filled(held(i));
                break;
            }
            case 'E': g_shots.end_all(); continue;
            case 'P': crt::seed_random(1), g_shots.m_pictures.start(), say_start(); break;   // the pictures from here on, too
            case 'G': {                                           // pictures to be filled; a: how many, b: whether they are turned
                HeldBillboards& of = held(step.which);
                BillboardItem& item = *of.m_object.m_item;
                item.m_piece[0] = read_one<float>(), item.m_piece[1] = read_one<float>(), item.m_times = read_one<float>();
                for (float& part : item.m_color) part = read_one<float>();
                item.m_turned = step.b != 0;
                pictures.resize(step.a);
                for (Billboard& each : pictures) each = read_one<Billboard>();
                of.give(pictures.data(), step.a);
                say_filled(of);
                break;
            }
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
            case 'B':                                             // its blocks, all of them on
                blocks = std::make_unique<Blocks>(level->m_space);
                g_level_blocks = blocks.get();
                if (!blocks->read(bytes(step.a))) return 1;
                while (!blocks->turn_group(StringId("bg_all"), true)) {}
                continue;
            case 'H':
                for (const auto& group : blocks->m_groups)
                    for (size_t i = 0; i < group->m_blocks.size(); i += 2) group->m_blocks[i].m_state = BlockState::kCovered;
                continue;
            case 'R': g_block_rules = {Uncovers(step.a), step.b != 0}; continue;
            case 'D': g_shots.m_shots[step.which].m_goes_through_blocks = step.a != 0, g_shots.m_shots[step.which].m_bits = step.b; continue;
            case 'b':                                             // the blocks, and which of them hold the shots
                for (const auto& group : blocks->m_groups) {
                    said += "group " + std::to_string(group->m_id);
                    for (const Block& one : group->m_blocks) say(uint32_t(one.m_kind), uint32_t(one.m_state), one.m_back_in, one.m_back_after, one.m_off_since, one.m_grows_for, one.m_grows_in);
                    said += "\n";
                    for (const Polygon& polygon : static_cast<const PolygonsShape&>(*group->m_collider.m_shape).m_polygons) {
                        said += "wall";
                        for (const Polygon::Corner& corner : polygon.m_corners) say(corner.at.x, corner.at.y, corner.m_surface);
                        said += "\n";
                    }
                }
                for (uint32_t i = 0; i < Shots::kMost; ++i) {
                    if (!g_shots.m_shots[i].m_flies) continue;
                    said += "hit by " + std::to_string(i);
                    for (const auto& [group, block] : g_shots.m_shots[i].m_hit_blocks) say(group, block);
                    said += "\n";
                }
                break;
            default: return 1;
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
    std::_Exit(0);
}
