// Small pictures as the original is given them, for test_mesh_drawing.py.
#pragma once
#include "../tests/graphics/mesh_given.h"

namespace msr {

struct PicturesGiven {
    const NodeGiven* m_node;         // +0x04
};
extern Matrix g_no_place;            // @ 0x00771C54, where they stand: nowhere of their own

void draw_given_billboards(game::Drawer& drawer, const PicturesGiven* given, bool twice);

}  // namespace msr
