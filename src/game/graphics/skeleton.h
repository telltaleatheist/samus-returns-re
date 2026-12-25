// The joints of a model at play: each one's place in its parent, and what that makes in the model. docs/models.md, "Joints and
// meshes at play".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/matrix.h"

namespace msr::resource {
class Model;
}

namespace msr::game {

struct Joint {
    static constexpr uint32_t k3dsSize = 0x74;

    void settle();                          // @ 0x001E601C, from its parent's, which must be settled

    Joint* m_parent = nullptr;              // +0x00
    const Matrix* m_at_rest = nullptr;      // +0x04, the model's
    const Matrix* m_place = nullptr;        // +0x08, in its parent: at rest until something moves it
    Matrix m_in_model{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x0C
    std::unique_ptr<Matrix> m_back;         // +0x4C, the way back from where it was when first settled
    std::unique_ptr<Matrix> m_moved;        // +0x50, how far it is from there; only for a joint that vertices are bent with
    StringId m_name;                        // +0x54
    std::vector<Joint*> m_children;         // +0x58
    bool m_stays = false;                   // +0x70, settling leaves it alone
};

class Skeleton {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;

    explicit Skeleton(const resource::Model& model);   // @ 0x005550F4, 0x0055310C
    Skeleton(const Skeleton&) = delete;
    Skeleton& operator=(const Skeleton&) = delete;

    Joint* find(uint32_t name);             // inline in 0x005550F4: the first with that hash, null for none

    std::vector<Joint> m_joints;            // +0x00, +0x04; never resized, the joints point to each other
    // +0x08 not kept, 4 bytes: the model's object
    // +0x0C not kept, 28 bytes: the joints in a table by their names' hashes
    bool m_settled = false;                 // +0x28
};

}  // namespace msr::game
