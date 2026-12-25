// A model's file (MMDL) and a model's animation (MANM), read into structures of our own. docs/models.md.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "game/file/devices.h"
#include "game/graphics/vertex_format.h"
#include "game/math/matrix.h"

namespace msr::resource {

struct ModelVertices {                   // 0x18 bytes and 0x10 for each attribute
    struct Attribute {
        game::VertexUse use;             // +0x00
        uint32_t offset;                 // +0x04, in the data
        uint32_t numbers;                // +0x08: the kind of number in the low half, how many in the high one
    };
    // +0x00 not kept, 4 bytes: where the original puts what it makes of these
    uint32_t flags;                      // +0x04, of game::BufferFlags
    uint32_t bytes;                      // +0x08
    uint32_t count;                      // +0x0C
    const uint8_t* data;                 // +0x10, in the file
    std::vector<Attribute> attributes;   // +0x18, their number at +0x14
};

struct ModelIndices {                    // 0x14 bytes
    // +0x00 not kept, 4 bytes: as in ModelVertices
    uint32_t numbers;                    // +0x04
    uint32_t flags;                      // +0x08
    uint32_t count;                      // +0x0C, of 16 bits each
    const uint8_t* data;                 // +0x10, in the file
};

// Triangles that are moved by the same few joints.
struct ModelPart {                       // 0x10 bytes
    const ModelIndices* indices;         // +0x00
    uint32_t joints_each;                // +0x04, 0 to 2: how it takes its joints (ObjectPart)
    std::vector<uint32_t> joints;        // +0x0C, by number; how many at +0x08
};

struct ModelMesh {                       // 0x64 bytes
    Matrix place;                        // +0x00
    Vector3 size;                        // +0x40, of the box around it; the box's middle is where `place` puts it
    const ModelVertices* vertices;       // +0x4C
    // +0x50 not kept, 4 bytes: how many parts, which the original counts
    std::vector<ModelPart> parts;        // +0x54
    Vector3 shift;                       // +0x58, turned as each joint is and added to its place
};

// How a material uses one of its textures.
struct TextureSettings {                 // 0x3C bytes
    // +0x00 not kept, 4 bytes: where the original puts the texture
    int32_t place;                       // +0x04, which of the vertices' texture places; -2 is some other way
    float scale[2];                      // +0x08
    float angle;                         // +0x10
    float offset[2];                     // +0x14
    uint32_t wrap_t, wrap_s;             // +0x1C
    uint32_t m24[6];                     // +0x24, not looked at
};
static_assert(sizeof(TextureSettings) == 14 * 4);

struct ModelTexture {
    const char* name;                    // the material's +0x94, +0x9C, +0xA4; "" for none
    bool there;                          // the material's +0x98, +0xA0, +0xA8: without one the name isn't looked at
    TextureSettings settings;
};

// Colors are red, green, blue and mostly alpha, 0 to 1.
struct MaterialColors {                  // 0x8C bytes, from the material's +0x08
    uint32_t m08;
    uint32_t cull;                       // +0x0C, as set_cull takes it
    float light10[3];                    // +0x10, for the lights, as the next four
    float light1C[3];                    // +0x1C
    float light28[4];                    // +0x28
    float light38[2][4];                 // +0x38
    float mix[3][4];                     // +0x58, for set_mix_color
    uint32_t m88[3];                     // +0x88, not looked at
};
static_assert(sizeof(MaterialColors) == 35 * 4);

// Most of it is what the setters in draw_state.h take.
struct MaterialState {                   // 0x54 bytes, from the material's +0xAC
    uint32_t mAC;
    uint8_t lit;                         // +0xB0, or so it looks: the vertex program's switches for light follow it (0x58B8DC)
    uint8_t alpha_test;                  // +0xB1
    uint8_t depth_test;                  // +0xB2
    uint8_t depth_write;                 // +0xB3
    uint8_t stencil;                     // +0xB4
    uint8_t mB5[3];
    uint32_t alpha_compare;              // +0xB8
    uint32_t depth_compare;              // +0xBC
    float light_strength;                // +0xC0
    uint32_t flags;                      // +0xC4, bits; a model's object has those of all its materials together
    uint32_t blend;                      // +0xC8, 0: none
    uint32_t blending[3];                // +0xCC, the equation and the two factors
    uint32_t mD8[3];
    uint32_t mE4;
    uint32_t stencil_operations[3];      // +0xE8
    uint32_t stencil_compare[3];         // +0xF4, with the reference and the mask
};
static_assert(sizeof(MaterialState) == 21 * 4);

struct ModelMaterial {                   // 0x114 bytes, or more
    const char* name;                    // +0x00
    const char* shader;                  // +0x04
    MaterialColors colors;               // +0x08
    ModelTexture textures[3];            // +0x94
    MaterialState state;                 // +0xAC
    const char* lookup;                  // +0x100, a table's texture, by its name
    uint32_t m104;                       // +0x104
};

struct ModelMeshId {                     // 0x08 bytes
    const char* name;                    // +0x00
    uint32_t shown;                      // +0x04, 0 or 1; what reads it wasn't looked at
};

// What is drawn: a mesh in a material.
struct ModelNode {                       // 0x14 bytes
    const ModelMesh* mesh;               // +0x00
    const ModelMaterial* material;       // +0x04
    const ModelMeshId* id;               // +0x08, null: none
    uint32_t m0C;                        // +0x0C, 0 or 1
    uint32_t m10;                        // +0x10, 0 to 3
};

struct ModelTransform {                  // 0x64 bytes
    Vector3 place;                       // +0x00
    Vector3 angles;                      // +0x0C, in radians
    Vector3 scale;                       // +0x18
    // +0x24 not kept, 64 bytes: the matrix that the original makes of the three
};

struct ModelJoint {                      // 0x14 bytes
    const ModelTransform* transform;     // +0x00
    const char* name;                    // +0x04
    const char* parent;                  // +0x08, its name; "" for none
    uint32_t m0C;                        // +0x0C, 0 or 1: whether vertices are bent with it (0x55310C)
    // +0x10 not kept, 4 bytes: a list, empty in every file of the game's
};

struct ModelCurve {                      // 0x18 bytes
    uint32_t count;                      // +0x00, keys
    uint32_t bytes_each;                 // +0x04
    uint32_t m08, m0C;                   // +0x08
    float value;                         // +0x10, without keys
    const uint8_t* keys;                 // +0x14, in the file; null: none
    bool there;                          // whether the file has it at all
};

// How a material moves by itself.
struct ModelMaterialAnimation {          // 0x24 bytes
    const ModelMaterial* material;       // +0x00
    const char* m04;                     // +0x04, a text
    uint32_t kind;                       // +0x08: 0 has the first five curves, 1 the first four
    uint32_t loops;                      // +0x0C, or so it looks
    float length;                        // +0x10
    int32_t m14;                         // +0x14, which of the textures or of the colors
    bool lists[3];                       // +0x18, +0x1C, +0x20: whether the file has that list of curves
    std::vector<ModelCurve> curves;      // those of all its lists
};

class ModelFile {
 public:
    explicit ModelFile(file::Bytes bytes);   // @ 0x0054EA68, with 0x0054E5BC and 0x0057A510
    ModelFile(const ModelFile&) = delete;
    ModelFile& operator=(const ModelFile&) = delete;

    bool whole() const { return whole_; }    // FIX (A): false, and nothing in it, for a file that leads outside itself
    const std::vector<ModelVertices>& vertices() const { return vertices_; }
    const std::vector<ModelIndices>& indices() const { return indices_; }
    const std::vector<ModelMesh>& meshes() const { return meshes_; }
    const std::vector<ModelMaterial>& materials() const { return materials_; }
    const std::vector<ModelNode>& nodes() const { return nodes_; }
    const std::vector<ModelMeshId>& mesh_ids() const { return mesh_ids_; }
    const std::vector<ModelTransform>& transforms() const { return transforms_; }
    const std::vector<ModelJoint>& joints() const { return joints_; }
    const std::vector<ModelMaterialAnimation>& material_animations() const { return material_animations_; }

 private:
    // The file: 0x30 bytes, the letters and the version, then nine lists. An entry is the offset of a thing and of the next entry.
    std::vector<ModelVertices> vertices_;                       // +0x08
    std::vector<ModelIndices> indices_;                         // +0x0C
    std::vector<ModelMesh> meshes_;                             // +0x10
    std::vector<ModelMaterial> materials_;                      // +0x14
    std::vector<ModelNode> nodes_;                              // +0x18
    std::vector<ModelMeshId> mesh_ids_;                         // +0x1C
    std::vector<ModelTransform> transforms_;                    // +0x20
    std::vector<ModelJoint> joints_;                            // +0x24, by way of two words, the first of which is the list
    // +0x28 not kept, 4 bytes: a list of names, empty in every file of the game's
    std::vector<ModelMaterialAnimation> material_animations_;   // +0x2C
    bool whole_ = false;
};

// How one of a joint's nine numbers moves: a constant, or keys that a curve goes through.
struct AnimationTrack {
    struct Key {
        float frame, value;
        float in, out;                   // the slopes before and after it, or so it looks
    };
    uint16_t count = 0;                  // +0x00, keys; 0: only `value`
    uint16_t m02 = 0;                    // +0x02, 2 in every file of the game's
    float value = 0;                     // +0x08 of a constant
    std::vector<Key> keys;               // +0x04
};

struct AnimatedJoint {                   // 0x28 bytes
    uint32_t joint;                      // +0x00, its name's hash
    AnimationTrack place[3];             // +0x04. One that the file lacks is the constant 0
    AnimationTrack angles[3];            // +0x10, or so it looks: 0 too
    AnimationTrack scale[3];             // +0x1C: 1
};

class AnimationFile {
 public:
    explicit AnimationFile(file::Bytes bytes);   // 0x550B58, 0x550B20, 0x55095C
    bool whole() const { return whole_; }        // FIX (A): as ModelFile's
    uint32_t past_end() const { return past_end_; }   // what happens there: 0 it stays, 1 it goes round, 2 it turns back (0x001B5364)
    float length() const { return length_; }
    const std::vector<AnimatedJoint>& joints() const { return joints_; }

 private:
    uint32_t past_end_ = 0;               // the file's +0x08, 0 or 1 in every file of the game's
    float length_ = 0;                    // the file's +0x0C, in frames
    std::vector<AnimatedJoint> joints_;   // the file's +0x14, their number at +0x10
    bool whole_ = false;
};

// A camera that a file moves. What a curve isn't there for stays as the camera has it.
struct MovedCamera {                     // 0x64 bytes
    const char* name;                    // +0x00
    uint32_t past_end;                   // +0x04, 0 in every file of the game's; nothing was seen to read it
    float length;                        // +0x08, in frames
    Vector3 place;                       // +0x0C
    Vector3 angles;                      // +0x18, or so it looks. Nothing was seen to read what comes of it
    Vector3 scale;                       // +0x24
    Vector3 target;                      // +0x30, where it looks: a place in the file
    float roll;                          // +0x34, in radians
    float field;                         // +0x38, how high it sees, in radians
    float m3C;                           // +0x3C, its width by its height, or so it looks; the game's camera doesn't take it
    float nearest;                       // +0x40, the same
    float farthest;                      // +0x44, the same
    ModelCurve moves_place[3];           // +0x48, three places in the file of three curves each: place, angles and scale
    ModelCurve moves_angles[3];
    ModelCurve moves_scale[3];
    ModelCurve moves_target[3];          // +0x4C, a place in the file of three curves
    ModelCurve moves_roll;               // +0x50
    ModelCurve moves_field;              // +0x54
    ModelCurve moves_m3C;                // +0x58
    ModelCurve moves_nearest;            // +0x5C
    ModelCurve moves_farthest;           // +0x60
};

// What moves a camera (MCAN). A file has one camera or two, one for each side of whom it is played around.
class CameraAnimationFile {
 public:
    explicit CameraAnimationFile(file::Bytes bytes);   // 0x551AA0, 0x551A44, 0x551980, 0x5514C8, 0x55175C, 0x551870
    bool whole() const { return whole_; }              // FIX (A): as ModelFile's
    const std::vector<MovedCamera>& cameras() const { return cameras_; }

 private:
    std::vector<MovedCamera> cameras_;    // the file's +0x08, their number at the original's +0x04
    bool whole_ = false;
};

// A light, and how it moves.
struct FileLight {                       // 0x9C bytes
    const char* name;                    // +0x00
    uint8_t kind;                        // +0x04, a LightKind: 1 from one direction, 2 a spot, 3 a point
    float nearest;                       // +0x08
    float farthest;                      // +0x0C
    float angles[2];                     // +0x10
    float strength;                      // +0x18
    Vector3 place;                       // +0x1C
    float ambient[4];                    // +0x28
    float diffuse[4];                    // +0x38
    float highlights[2][4];              // +0x48
    Vector3 direction;                   // +0x68
    uint32_t past_end;                   // +0x74: 0 it stays there, 1 it goes round
    float length;                        // +0x78, in steps of the game
    ModelCurve moves_nearest;            // +0x7C
    ModelCurve moves_farthest;           // +0x80
    bool moves_one[6];                   // +0x84 to +0x98, whether the file has that place of curves:
    ModelCurve moves_place[3];
    ModelCurve moves_ambient[4];
    ModelCurve moves_diffuse[4];
    ModelCurve moves_highlights[2][4];
    ModelCurve moves_direction[3];
};

// A level's lights (MLTG).
class LightFile {
 public:
    explicit LightFile(file::Bytes bytes);   // @ 0x0054E568, 0x0054E0D4, 0x0054E010, 0x0054E294
    bool whole() const { return whole_; }    // FIX (A): as ModelFile's
    const std::vector<FileLight>& lights() const { return lights_; }

 private:
    std::vector<FileLight> lights_;       // the file's +0x08, their number at the original's +0x08
    bool whole_ = false;
};

}  // namespace msr::resource
