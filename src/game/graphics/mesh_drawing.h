// A model's meshes in their materials, from the settings to the draws. docs/graphics.md, "The world's pass".
#pragma once
#include "game/math/matrix.h"

namespace msr::game {

struct CameraView;
struct Drawer;
struct Material;
struct ModelCover;
struct ModelObject;
struct ObjectMesh;
struct ObjectNode;

// The view and the projection of the camera, for the programs chosen from here on. Nothing for the one it has already.
void set_camera(Drawer& drawer, const CameraView& camera);                       // @ 0x0058A758

bool shows(const ObjectNode& node);                                              // @ 0x005DF360

// Null: all the object's nodes, the last first.
void draw_object(Drawer& drawer, const ModelObject& object, const ObjectNode* node);   // @ 0x0058D8A4
// `only_mesh`: with the settings as they are.
void draw_node(Drawer& drawer, const ObjectNode& node, bool only_mesh, bool without_fog);   // @ 0x0058A35C
// Small pictures, which stand at no place of their own. With `twice` each is drawn first over what is behind it, in the last of the material's three
// colors, and then as the material has it.
void draw_billboards(Drawer& drawer, const ObjectNode& node, bool twice);        // @ 0x0058D740, 0x0058BDC0
void draw_particles(Drawer& drawer, const ObjectNode& node);                     // @ 0x0058DB8C, a set of an effect's: its joint has its place
void draw_cover(Drawer& drawer, ModelCover& cover);                             // @ 0x0058DA7C, its models once more in its material
void set_material(Drawer& drawer, Material& material, bool without_fog);         // @ 0x0058B8DC
// `with_shape`: its vertices and indices are set, too. Without `with_draw` it only sets.
void draw_mesh(Drawer& drawer, const ObjectMesh& mesh, bool with_shape, bool with_draw);   // @ 0x0058A9F8
// The last part drawn once more, in another place, twice: the original does so without 3D too, where both land in one picture. In 0x0058B4EC
void draw_mesh_again(Drawer& drawer, const Matrix& at);

}  // namespace msr::game
