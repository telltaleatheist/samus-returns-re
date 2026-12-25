// A mesh of a model at play: its parts with the joints that place or bend them, and the box around it. docs/models.md, "Joints
// and meshes at play".
#pragma once
#include <cstdint>
#include <vector>

#include "game/math/matrix.h"

namespace msr::resource {
class Model;
struct ModelMesh;
}

namespace msr::game {

class Skeleton;
struct IndexBuffer;
struct VertexFormat;

// The upper three rows of a matrix, as the vertex programs take a joint.
struct JointRows {
    float rows[3][4];
};

struct ObjectPart {
    static constexpr uint32_t k3dsSize = 0x14;

    std::vector<JointRows> m_rows;          // +0x00, moved by the mesh's shift
    IndexBuffer* m_indices = nullptr;       // +0x04
    std::vector<const Matrix*> m_joints;    // +0x08, +0x0C, a skeleton's; null for none
    uint8_t m_joints_each = 0;              // +0x10, 0: one places it all, 1: the places of several, 2: how far they have moved
};

struct ObjectMesh {
    static constexpr uint32_t k3dsSize = 0xF8;

    ObjectMesh();                           // @ 0x001E651C, one part with one joint, which doesn't move it
    ObjectMesh(const resource::Model& model, const resource::ModelMesh& from);   // @ 0x00554280
    // Its parts' joints and its box: the first half of 0x00553400 after the skeleton.
    void join(const resource::ModelMesh& from, Skeleton& skeleton);
    void set_joint(uint32_t part, uint32_t number, const Matrix* joint);         // @ 0x001943A4
    void take_joints();                     // @ 0x001E6404, the rows again after its joints have moved
    void find_first_use();                  // @ 0x0019446C, after it gets other vertices
    void place_box();                       // @ 0x0055405C, by the first joint of the first part

    VertexFormat* m_vertices = nullptr;     // +0x00
    uint32_t m_first_use = 0;               // +0x04, the bit of the first use that the vertices have (VertexUse)
    std::vector<ObjectPart> m_parts;        // +0x08, +0x0C
    Vector3 m_shift{0, 0, 0};               // +0x10
    float m_shift_length = 0;               // +0x1C
    Vector3 m_middle{0, 0, 0};              // +0x20
    Vector3 m_size{0, 0, 0};                // +0x2C
    Vector3 m_middle_in_model{0, 0, 0};     // +0x38
    Vector3 m_half_size{0, 0, 0};           // +0x44
    float m_radius = 0;                     // +0x50
    Matrix m_place = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};               // +0x54
    Vector3 m_corners[8]{};                 // +0x94
    bool m_has_shift = false;               // +0xF4, one that is more than nothing

 private:
    JointRows rows_of(const Matrix& joint) const;
};

}  // namespace msr::game
