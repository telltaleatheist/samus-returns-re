// Our colliders of one part on the requests of tests/collision/bodies.py: a letter and four numbers for each step, then what the step needs. A step that asks gets a
// length and a text back, numbers as their bits.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/space.h"
#include "game/world/collision_component.h"
#include "game/world/level_shapes.h"
#include "say_shapes.h"

using namespace said_shapes;

namespace {

// Writes down what it is told, and answers as the test says: two bits for each, over and over.
struct Told : TouchListener {
    uint32_t answers = 0, count = 0;
    uint32_t touched(const Touch& touch) override {
        const Contact& c = touch.m_contact;
        said += std::string("touched ") + touch.m_collider->m_name.c_str(), say(touch.m_edge);
        for (const Vector3& v : {c.m_at, c.m_toward, c.m_normal}) say(v.x, v.y, v.z);
        say(c.m_share, c.m_says, touch.m_surface), said += "\n";
        return answers >> 2 * (count++ % 16) & 3;
    }
};

std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}
template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    CCollisionComponent body;
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        switch (step.what) {
            case 'f': {                                           // a level's walls are the part's colliders here
                LevelShapes level;
                if (!level.read_walls(bytes(step.a)) || !level.read_cameras(bytes(step.b))) return 1;
                body.m_rows = std::move(level.m_walls), level.m_walls.clear();
                for (const ColliderRow& row : body.m_rows) row.m_collider->m_space = nullptr;
                continue;
            }
            case 'k': bytes(step.a); continue;
            case 'p': {
                Collider& its = *body.m_rows[step.which].m_collider;
                its.m_place = read_one<Matrix>(), its.m_bounds_are_old = true;
                continue;
            }
            case 'z': {                                           // one's shape at a place; b: whether anyone is told
                const Matrix place = read_one<Matrix>();
                Told told;
                told.answers = read_one<uint32_t>();
                said.clear();
                said += body.test_shape(step.a, *body.m_rows[step.which].m_collider->m_shape, place, step.b ? &told : nullptr) ? "yes\n" : "no\n";
                const auto length = uint32_t(said.size());
                std::fwrite(&length, sizeof length, 1, stdout), std::fwrite(said.data(), 1, length, stdout), std::fflush(stdout);
                continue;
            }
        }
        return 1;
    }
    std::_Exit(0);
}
