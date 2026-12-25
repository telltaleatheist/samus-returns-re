// Our reader of colliders on what tests/collision/colliders.py sends: the byte for +0x8C, and the file with its length. The answer is a length and a
// text that says what was read, numbers as their bits, or "damaged".
#include <cstdio>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "say_shapes.h"

using namespace said_shapes;

int main() {
    crt::set_game_float_mode();
    std::vector<ColliderRow> rows;
    uint32_t head[2];
    while (std::fread(head, 4, 2, stdin) == 2) {
        std::vector<uint8_t> file(head[1]);   // exactly as long, so that a sanitizer sees a read past the end
        if (std::fread(file.data(), 1, file.size(), stdin) != file.size()) return 1;
        said.clear();
        if (read_colliders(file, head[0] != 0, rows)) {
            for (const ColliderRow& row : rows) {
                const Collider& c = *row.m_collider;
                said += std::string("row ") + row.m_name.c_str() + "|" + row.m_kind.c_str() + "|" + row.m_bone.c_str() + "|" + c.m_name.c_str();
                say(row.m_layers), say_place(c.m_place), say_bounds(c.m_bounds), say(c.m_layers, c.m8A, c.m_in_tree, c.m_bounds_grow, c.m_bounds_are_old);
                said += "\n";
                say_shape(c.m_shape.get());
            }
        } else {
            said = rows.empty() ? "damaged\n" : "damaged, but not emptied\n";
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}
