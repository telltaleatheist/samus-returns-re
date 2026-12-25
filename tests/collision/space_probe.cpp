// Our boxes and spaces, told what to do by tests/collision/space.py: a letter and four numbers for each step, then what the step needs. A step that
// asks gets a length and a text back, numbers as their bits.
#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/collision/find_contact.h"
#include "game/collision/mover.h"
#include "game/collision/shape_tests.h"
#include "game/engine/blackboard.h"
#include "game/world/level_shapes.h"
#include "game/world/sub_areas.h"
#include "say_shapes.h"

using namespace said_shapes;

namespace {

constexpr uint32_t kSection = 0x1234;

void say_colliders(const char* what, const auto& colliders) {
    said += what;
    for (const Collider* collider : colliders) said += std::string(" ") + (collider ? collider->m_name.c_str() : "none");
    said += "\n";
}

void say_space(const Space& space) {
    said += std::string("space ") + space.m_name.c_str(), say(space.m_sorts_at_once, space.m_tree_layers, space.m_tree_is_old), said += "\n";
    say_colliders("colliders", space.m_colliders);
    say_colliders("in tree", space.m_in_tree);
    said += "tree";
    for (const BoxNode& node : space.m_tree) say_bounds(node.m_bounds), say(node.m_next);
    said += "\n";
    for (const ColliderGroup& group : space.m_groups) {
        said += std::string("group ") + group.m_name.c_str(), say(group.m_layers), said += "\n";
        say_colliders("its", group.m_colliders);
    }
}

void say_collider(const Collider& c) {
    said += std::string("collider ") + c.m_name.c_str();
    say_bounds(c.m_bounds), say(c.m_layers, c.m_number, c.m_space != nullptr, c.m_bounds_are_old), said += "\n";
}

void say_touch(const Touch& touch) {
    said += std::string("touched ") + (touch.m_collider ? touch.m_collider->m_name.c_str() : "none");
    say(touch.m_edge);
    for (const Vector3& v : {touch.m_contact.m_at, touch.m_contact.m_toward, touch.m_contact.m_normal}) say(v.x, v.y, v.z);
    say(touch.m_contact.m_share, touch.m_contact.m_says, touch.m_surface), said += "\n";
}

// Writes down what it is told, and answers as the test says: two bits for each, over and over.
class Told : public TouchListener, public ShapeListener {
 public:
    explicit Told(uint32_t answers) : answers_(answers) {}
    uint32_t touched(const Touch& touch) override {
        return say_touch(touch), answer();
    }
    uint32_t touched(uint32_t edge, const Contact& c) override {
        said += "met", say(edge);
        for (const Vector3& v : {c.m_at, c.m_toward, c.m_normal}) say(v.x, v.y, v.z);
        say(c.m_share, c.m_says), said += "\n";
        return answer();
    }

 private:
    uint32_t answer() { return answers_ >> 2 * (count_++ % 16) & 3; }

    uint32_t answers_, count_ = 0;
};

void say_vectors(std::initializer_list<Vector3> all) {
    for (const Vector3& v : all) say(v.x, v.y, v.z);
}

void say_state(const MoveState& state) {
    said += "state", say(state.m_goes_on, state.m_round);
    say_vectors({state.m_carried_speed, state.m_way_speed, state.m_speed, state.m_place, state.m_angles});
    say(state.m_seconds_left, state.m_count, state.m_touched_layers), said += "\n";
    for (uint32_t i = 0; i < state.m_count; ++i) say_touch(state.m_touches[i]);
    say_touch(state.m_ground);
}

// Writes down a move, answers as the test says, and may take away the speed into what is met.
class OnTheMove : public MoveListener {
 public:
    OnTheMove(uint32_t answers, bool stops) : answers_(answers), stops_(stops) {}
    bool touched(const Touch& touch, const MoveRound& round) override {
        said += "at ", say_touch(touch);
        if (stops_)
            for (Vector3* const speed : {&round.m_state.m_way_speed, &round.m_state.m_speed}) stop(*speed, touch.m_contact.m_toward);
        return !(answers_ >> count_++ % 32 & 1);
    }
    void round_done(const MoveRound& round) override {
        const MoveStep& step = round.m_step;
        const Motion& motion = round.m_motion;
        said += "round", say(round.m_options.m_all_contacts, motion.m_seconds);
        say_vectors({motion.m_place, motion.m_speed, motion.m_carried, step.m_own, step.m0C, step.m_carried_speed, step.m_way, step.m_direction, step.m_margin, step.m_far_way});
        say(step.m_carried_length, step.m_length, step.m_far_length, step.m_margin_share), said += "\n";
        for (const Touch& touch : round.m_touches) say_touch(touch);
        say_state(round.m_state);
    }
    void done(const MoveOptions&, const Motion&, MoveState& state) override { said += "done\n", say_state(state); }

 private:
    static void stop(Vector3& speed, const Vector3& toward) {
        const float into = speed.x * toward.x + speed.y * toward.y + speed.z * toward.z;
        if (!(into > 0.0f)) return;
        for (const auto axis : {&Vector3::x, &Vector3::y, &Vector3::z}) speed.*axis = crt::canonical(speed.*axis - toward.*axis * into);
    }

    uint32_t answers_, count_ = 0;
    bool stops_;
};

// A move as the test sends it.
struct Asked {
    uint32_t rounds, leaves_ground, all_contacts, in_level, layers, pushing, pushing_last, answers;
    float margin;
    Vector3 down;
    Motion motion;
};
static_assert(sizeof(Asked) == 12 * 4 + Motion::k3dsSize);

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

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::unique_ptr<LevelShapes> level;
    std::vector<Collider*> all;   // walls, then cameras
    MoveState state;              // of the last move
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        Collider* const c = step.which < all.size() ? all[step.which] : nullptr;
        const auto space = [&]() -> Space& { return step.a ? level->m_camera_space : level->m_space; };
        switch (step.what) {
            case 'f': {                                           // the level's two files
                all.clear();
                level = std::make_unique<LevelShapes>();
                g_level_shapes = level.get();
                if (!level->read_walls(bytes(step.a)) || !level->read_cameras(bytes(step.b))) return 1;
                for (auto* rows : {&level->m_walls, &level->m_cameras})
                    for (ColliderRow& row : *rows) all.push_back(row.m_collider.get());
                continue;
            }
            case 'o': space().m_sorts_at_once = step.b != 0; continue;
            case 'p': c->m_place = read_one<Matrix>(), c->m_bounds_are_old = true; continue;
            case 'g': c->m_bounds_grow = step.a != 0; continue;
            case 't': c->m_in_tree = step.a != 0; continue;
            case 'l': c->set_layers(static_cast<uint16_t>(step.a)); continue;
            case 'c': if (c->m_shape) c->m_shape->scale(read_one<float>()); else read_one<float>(); continue;
            case 'n': if (auto* const polygons = dynamic_cast<PolygonsShape*>(c->m_shape.get())) {   // their boxes don't count any more
                polygons->m_bounds_are_old = true;
                for (Polygon& polygon : polygons->m_polygons) polygon.m_bounds_are_old = true;
            } continue;
            case 'a': space().add(*c); continue;
            case 'r': space().remove(*c); continue;
            case 'm': space().m_tree_is_old = true; continue;
            case 's': if (step.a) settle_camera_shapes(); else level->m_space.sort(); continue;
            case 'u': use_camera_shape(StringId(reinterpret_cast<const char*>(bytes(step.a).data()))); continue;
            case 'w': level->use_walls(StringId(reinterpret_cast<const char*>(bytes(step.a).data()))); continue;
            case 'k': {                                           // the name that was kept, if step.b
                const std::vector<uint8_t> name = bytes(step.a);
                Blackboard board;
                if (step.b) board.set(kSection, StringId("ActiveScenarioCollider"), String(reinterpret_cast<const char*>(name.data())));
                level->use_kept_walls(board, kSection);
                continue;
            }
            case 'b': said.clear(), c->find_bounds(), say_collider(*c), say_shape(c->m_shape.get()); break;
            case 'd': {                                           // a copy
                said.clear();
                say_shape(c->m_shape ? c->m_shape->copy().get() : nullptr);
                break;
            }
            case 'q': {                                           // a line on these layers; which: whether anyone is told
                Told told(step.b);
                const Line line = read_one<Line>();
                said.clear();
                const bool touches = level->m_space.test_line(step.a, line, step.which ? &told : nullptr);
                said += touches ? "yes\n" : "no\n";
                break;
            }
            case 'h': if (auto* const polygons = dynamic_cast<PolygonsShape*>(c->m_shape.get())) polygons->m_solid = step.a != 0; continue;
            case 'y': {                                           // two colliders' shapes at two places, the second is a's; b as with 'z'
                const Matrix place = read_one<Matrix>(), other_place = read_one<Matrix>();
                Told told(read_one<uint32_t>());
                said.clear();
                const uint32_t answer = test_shapes(c->m_shape.get(), place, all[step.a]->m_shape.get(), other_place, step.b & 4 ? &told : nullptr, step.b & 3);
                said += std::to_string(answer) + "\n";
                break;
            }
            case 'z': {                                           // a collider's shape at a place; b: whether anyone is told, the flags, their answers
                const Matrix place = read_one<Matrix>();
                Told told(read_one<uint32_t>());
                said.clear();
                const bool touches = level->m_space.test_shape(step.a, *c->m_shape, place, step.b & 4 ? &told : nullptr, step.b & 3);
                said += touches ? "yes\n" : "no\n";
                break;
            }
            case 'x': {                                           // a line on these layers, and what is kept of it: the last, the nearest or 32
                const Line line = read_one<Line>();
                FirstTouch first;
                NearestTouch nearest({line.from.x, line.from.y, read_one<float>()});
                TouchList list;
                said.clear();
                const bool touches = level->m_space.test_line(step.a, line, std::array<TouchListener*, 3>{&first, &nearest, &list}[step.b]);
                if (step.b < 2) say_touch(step.b ? nearest.m_touch : first.m_touch);
                for (uint32_t i = 0; i < list.m_count; ++i) say_touch(list.m_touches[i]);
                said += touches ? "yes\n" : "no\n";
                break;
            }
            case 'e': {                                           // the ground under a collider; b: what is wanted
                const Vector3 place = read_one<Vector3>();
                const GroundSearch how = read_one<GroundSearch>();
                Vector3 stands_at{0, 0, 0};
                Touch touch;
                said.clear();
                const bool stands = find_ground(level->m_space, step.a, *c, place, how, step.b & 1 ? &stands_at : nullptr, step.b & 2 ? &touch : nullptr);
                say_touch(touch), said += "at", say(stands_at.x, stands_at.y, stands_at.z), said += stands ? "\nyes\n" : "\nno\n";
                break;
            }
            case 'j': {                                           // a collider's shape moved along a way on these layers; b: whether anyone is told
                const Matrix place = read_one<Matrix>();
                const Vector2 way = read_one<Vector2>();
                Told told(read_one<uint32_t>());
                said.clear();
                const bool touches = level->m_space.test_way(step.a, *c->m_shape, place, way, step.b ? &told : nullptr);
                said += touches ? "yes\n" : "no\n";
                break;
            }
            case '>': {                                           // a collider moved; a, bits: a state is kept, it goes on from the last one,
                const Asked asked = read_one<Asked>();            // who is told, takes speed away. b: how many other spaces, the camera's first
                MoveOptions options{asked.rounds, asked.leaves_ground != 0, asked.all_contacts != 0, asked.margin, 0, c, step.b,
                                    {&level->m_camera_space, &level->m_space}, asked.in_level != 0, static_cast<uint16_t>(asked.layers),
                                    static_cast<uint16_t>(asked.pushing), static_cast<uint16_t>(asked.pushing_last), asked.down};
                if (!(step.a & 2)) state = {};
                OnTheMove told(asked.answers, step.a & 8);
                said.clear();
                const Moved moved = move(options, asked.motion, step.a & 1 ? &state : nullptr, step.a & 4 ? &told : nullptr);
                if (step.a & 1) say_state(state);
                said += "moved", say_vectors({moved.m_place, moved.m_speed, moved.m_added}), said += "\n";
                break;
            }
            case 'i': said = colliders_touch(*c, *all[step.a]) ? "yes\n" : "no\n"; break;
            case 'v': {
                const Vector2 from = read_one<Vector2>(), to = read_one<Vector2>();
                said = wall_between(level->m_space, from, to) ? "yes\n" : "no\n";
                break;
            }
            case 'H': {                                           // the last of the camera's that holds a point, a: layers, b: not that one
                const Collider* const its = polygons_at(level->m_camera_space, step.a, read_one<Vector2>(), step.b < all.size() ? all[step.b] : nullptr);
                said = std::string(its ? its->m_name.c_str() : "none") + (its ? "\nyes\n" : "\nno\n");
                break;
            }
            case '?':
                said.clear();
                say_space(level->m_space), say_space(level->m_camera_space);
                said += std::string("in use ") + (level->m_walls_in_use ? level->m_walls_in_use->m_name.c_str() : "none") + "\n";
                for (const Collider* each : all) say_collider(*each);
                break;
            default: return 1;
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}
