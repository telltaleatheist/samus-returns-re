// Where ours departs from the original so as not to crash (docs/fixes.md): a material without a shader, and materials that go while their settings are
// in use. The original can't be asked.
#include <memory>

#include "check.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/material.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_units.h"

using namespace msr;
using namespace msr::game;

namespace {

// A material with nothing but its colors.
struct Made {
    alignas(Material) unsigned char room[sizeof(Material)]{};
    resource::ModelMaterial from{};
    bool there = true;

    Made() {
        Material& m = material();
        m.m_from = &from;
        for (int i = 0; i < 2; ++i) m.m_light38[i] = from.colors.light38[i];
        for (int i = 0; i < 3; ++i) m.m_mix[i] = from.colors.mix[i];
    }
    ~Made() { go(); }
    Material& material() { return *reinterpret_cast<Material*>(room); }
    void go() {
        if (there) material().~Material();
        there = false;
    }
};

bool in_use(const Material& m) { return g_draw_request.m_kept == m.m_kept_state.get() && g_texture_changes.m_kept == m.m_kept_textures.get(); }

}  // namespace

int main() {
    alignas(ShaderList) static unsigned char list[sizeof(ShaderList)];
    g_shader_list = reinterpret_cast<ShaderList*>(list);
    auto drawer = std::make_unique<Drawer>();
    Made first, second;

    first.material().m_state.depth_compare = 4;
    set_material(*drawer, first.material(), false);   // its shader isn't there
    CHECK(!g_program_choice.m_current && !g_told.program && drawer->m_material == &first.material());
    CHECK(first.material().m_kept_state && in_use(first.material()) && g_draw_request.m_depth_compare == 5);

    set_material(*drawer, second.material(), false);
    g_draw_request.m_kept_told = first.material().m_kept_state.get();   // as after a draw with the first
    g_texture_changes.m_kept_told = first.material().m_kept_textures.get();
    first.go();
    CHECK(in_use(second.material()) && !g_draw_request.m_kept_told && !g_texture_changes.m_kept_told);
    second.go();
    CHECK(!g_draw_request.m_kept && !g_texture_changes.m_kept);
    return finish("materials that lack something or go");
}
