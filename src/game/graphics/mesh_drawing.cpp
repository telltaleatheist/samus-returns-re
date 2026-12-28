#include "game/graphics/mesh_drawing.h"

#include <utility>

#include "crt/arm_float.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_items.h"
#include "game/graphics/fog.h"
#include "game/graphics/lights.h"
#include "game/graphics/model_cover.h"
#include "game/graphics/model_object.h"
#include "game/graphics/pixel_settings.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/texture_units.h"

namespace msr::game {

using crt::canonical;

namespace {

// The projection as the 3DS's library makes it again from its six sides (0x0021B650, 0x0021B438), turned for a screen that
// lies on its side (0x0021F03C).
Matrix for_the_screen(const Matrix& p) {
    const auto& m = p.rows;
    const float nearest = canonical(m[2][3] / m[2][2]), farthest = canonical(m[2][3] / (m[2][2] - 1.0f));
    const float across = canonical(m[2][3] / canonical(m[0][0] * m[2][2])), up = canonical(m[2][3] / canonical(m[1][1] * m[2][2]));
    const float left = canonical((m[0][2] - 1.0f) * across), right = canonical((m[0][2] + 1.0f) * across);
    const float bottom = canonical((m[1][2] - 1.0f) * up), top = canonical((m[1][2] + 1.0f) * up);

    const float by_width = 1.0f / (right - left), by_height = 1.0f / (top - bottom), by_depth = 1.0f / (farthest - nearest);
    Matrix out{};
    out.rows[0][1] = canonical(nearest * 2.0f * by_height);
    out.rows[0][2] = canonical((top + bottom) * by_height);
    out.rows[1][0] = -canonical(nearest * 2.0f * by_width);
    out.rows[1][1] = -0.0f;
    out.rows[1][2] = -canonical((right + left) * by_width);
    out.rows[1][3] = -0.0f;
    out.rows[2][2] = canonical(farthest * by_depth);
    out.rows[2][3] = canonical(canonical(farthest * nearest) * by_depth);
    out.rows[3][2] = -1.0f;
    return out;
}

}  // namespace

Matrix projection_of(const CameraMatrices& camera) {
    Matrix out = camera.m_projection;
    if (!camera.m_in_rows) {
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < row; ++column) std::swap(out.rows[row][column], out.rows[column][row]);
        std::swap(out.rows[0][0], out.rows[1][1]);
    }
    return for_the_screen(out);
}

namespace {

void set_matrix_of(float (&to)[4][4], const Matrix& from) {
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column) to[row][column] = from.rows[row][column];
}

void set_switch_if(const ProgramNumber* number, bool on) {
    if (number) set_switch(*number, on);
}

// Depth less or equal, for what isn't blended, becomes less. @ 0x00170B4C
void set_depth_of(const resource::MaterialState& state) {
    set_depth_test(state.depth_test != 0);
    set_depth_write(state.depth_write != 0);
    set_depth_compare(state.blend == 0 && state.depth_compare == 4 ? 5 : int(state.depth_compare));
}

// @ 0x005DFBC0
void set_state_of(const Material& material) {
    const resource::MaterialState& state = material.m_state;
    set_blend(state.blend != 0);
    if (state.blend != 0) {
        set_blend_equation(int(state.blending[0]));
        set_blend_factors(int(state.blending[1]), int(state.blending[2]));
    }
    set_alpha_test(state.alpha_test != 0);
    if (state.alpha_test != 0) {
        set_alpha_compare(int(state.alpha_compare));
        set_alpha_reference(0.5f);
    }
    set_depth_of(state);
    set_stencil(state.stencil != 0);
    if (state.stencil != 0) {
        const auto& operations = state.stencil_operations;
        set_stencil_operations(int(operations[0]), int(operations[1]), int(operations[2]), 0);
        set_stencil_compare(int(state.stencil_compare[0]), int(state.stencil_compare[1]), int(state.stencil_compare[2]));
    }
    set_cull(int(material.m_cull));
}

// @ 0x005DFCA8
void set_textures_of(const Material& material) {
    for (int unit = 0; unit < 3; ++unit) {
        const resource::TextureSettings* const settings = material.m_textures[unit];
        const Texture* const picture = settings ? material.m_pictures[unit] : nullptr;
        if (picture) {
            set_texture_on(unit, true);
            set_texture(unit, picture);
        } else {
            set_texture(unit, nullptr);
            set_texture_on(unit, false);
        }
        if (!settings) continue;
        set_texture_minify(unit, 2);
        set_texture_magnify(unit, 2);
        set_texture_wrap_t(unit, int(settings->wrap_t));
        set_texture_wrap_s(unit, int(settings->wrap_s));
    }
}

// Each kind of settings is kept the first time, and from then on it is what the draws get, whatever becomes of the material.
void set_kept(Material& material) {
    if (!material.m_kept_textures) {
        set_textures_of(material);
        material.m_kept_textures = keep_textures();
    }
    use_kept_textures(*material.m_kept_textures);
    if (!material.m_kept_state) {
        set_state_of(material);
        material.m_kept_state = keep_state();
    }
    use_kept_state(*material.m_kept_state);
}

// The bytes of a color that moves are made again each time. @ 0x005DFA80
void set_mix_color_from(uint32_t which, Material& material, uint32_t from) {
    if (material.m_mix[from] != material.m_from->colors.mix[from]) material.take_mix_color(from);
    const uint8_t (&bytes)[4] = material.m_mix_bytes[from];
    set_mix_color(int(which), bytes[0], bytes[1], bytes[2], bytes[3]);
}

void set_mix_colors(Material& material) {
    for (uint32_t i = 0; i < 3; ++i) set_mix_color_from(i, material, i);
}

// The five colors that a material has for the lights. The moving ones as above (0x005DFB30).
void set_light_colors(Material& material) {
    for (uint32_t i = 0; i < 2; ++i)
        if (material.m_light38[i] != material.m_from->colors.light38[i]) material.take_light_color(i);
    set_material_light(kOverallColor, material.m_light1C_bytes);
    set_material_light(kOwnColor, material.m_light10_bytes);
    set_material_light(kDiffuseColor, material.m_light28_bytes);
    set_material_light(kFirstHighlightColor, material.m_light38_bytes[0]);
    set_material_light(kSecondHighlightColor, material.m_light38_bytes[1]);
}

}  // namespace

bool shows(const ObjectNode& node) { return node.m11 && node.m10 && (!node.m_id || node.m_id->m_shown); }

void set_camera(Drawer& drawer, const CameraView& camera) {
    if (drawer.m_camera == &camera) return;
    drawer.m_camera = &camera;
    Matrix view = camera.m_matrices->m_view;
    drawer.m_shift = {0, 0, 0};
    if (drawer.m_about_camera) {
        drawer.m_shift = {-camera.m_eye.x, -camera.m_eye.y, 0};
        const Vector3& at = camera.m_target;
        const Vector3 target{canonical(at.x + drawer.m_shift.x), canonical(at.y + drawer.m_shift.y), canonical(at.z + drawer.m_shift.z)};
        view = look_at({0, 0, camera.m_eye.z}, target, camera.m_up);
    }
    set_matrix_of(drawer.m_view, view);
    set_matrix_of(drawer.m_projection, projection_of(*camera.m_matrices));   // both as for one eye: no stereoscopic 3D in ours
    if (g_points_beside != 0)
        for (float& each : drawer.m_projection[1]) each = canonical(each / beside_factor());   // the second row goes along the screen's long side
}

void draw_object(Drawer& drawer, const ModelObject& object, const ObjectNode* node) {
    if (drawer.m_fog) set_fog(true);
    drawer.m_object_place = &object.m40;
    if (node) {
        draw_node(drawer, *node, false, false);
        return;
    }
    for (size_t i = object.m_nodes.size(); i > 0; --i) draw_node(drawer, object.m_nodes[i - 1], false, false);
}

void draw_cover(Drawer& drawer, ModelCover& cover) {
    const uint32_t count = uint32_t(cover.m_covered.size());
    if (!count) return;
    if (drawer.m_fog) set_fog(true);
    if (drawer.m_material == cover.m_material)
        ++g_draw_defaults.m_same_materials;
    else if (drawer.m_sets_materials)
        set_material(drawer, *cover.m_material, false);
    for (uint32_t i = 0; i < count; ++i) {
        if (const ModelObject* const model = cover.begin(i)) {
            drawer.m_object_place = &model->m40;
            for (const ObjectNode& node : model->m_nodes) draw_node(drawer, node, true, false);
        }
        cover.end(i);
    }
}

void draw_node(Drawer& drawer, const ObjectNode& node, bool only_mesh, bool without_fog) {
    if (!shows(node) || !node.m_mesh) return;
    if (only_mesh) {
        draw_mesh(drawer, *node.m_mesh, true, true);
        return;
    }
    Material* const material = node.m_material;
    if (!material || !(material->m_state.flags & drawer.m_drawn_flags) || !drawer.m_draws_nodes) return;
    drawer.m_drew_node = true;
    if (drawer.m_material == material) {
        ++g_draw_defaults.m_same_materials;
        if (without_fog && drawer.m_fog) set_fog(false);
    } else if (drawer.m_sets_materials) {
        set_material(drawer, *material, without_fog);
    }
    const DrawerNumbers& numbers = drawer.m_numbers;
    const bool unlit = numbers.m_light_count && !material->m_corner_lights;
    if (unlit) set_switch_if(numbers.m_with_lights, false);
    draw_mesh(drawer, *node.m_mesh, true, true);
    if (unlit) set_switch_if(numbers.m_with_lights, material->m_state.lit && drawer.m_corner_lights != 0);
}

static constexpr Matrix kNoPlace{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // at 0x00771C54

void draw_particles(Drawer& drawer, const ObjectNode& node) {
    drawer.m_object_place = &kNoPlace;
    draw_node(drawer, node, false, true);
}

// Left out: a material that the fog doesn't fall on (its +0xBD). For those drawn once a switch that nothing sets (0x0070AE53) has it fall on them all the same;
// none that is drawn twice has one.
void draw_billboards(Drawer& drawer, const ObjectNode& node, bool twice) {
    Material* const material = node.m_material;
    if (!shows(node) || !material || !(material->m_state.flags & drawer.m_drawn_flags)) return;
    drawer.m_object_place = &kNoPlace;
    if (twice) drawer.m_material = nullptr;
    if (drawer.m_material == material)
        ++g_draw_defaults.m_same_materials;
    else if (drawer.m_sets_materials)
        set_material(drawer, *material, false);
    draw_mesh(drawer, *node.m_mesh, true, !twice);
    if (!twice) return;
    const auto blend = [](uint32_t equation, uint32_t source, uint32_t target) {
        set_blend(true);
        set_blend_equation(int(equation));
        set_blend_factors(int(source), int(target));
    };
    blend(0, 6, 7);
    set_mix_color_from(0, *material, 2);
    draw_item(drawer, false);
    set_mix_color_from(0, *material, 0);
    const uint32_t (&own)[3] = material->m_state.blending;
    blend(own[0], own[1], own[2]);
    draw_item(drawer, false);
}

void set_material(Drawer& drawer, Material& material, bool without_fog) {
    const bool changed = choose_shader(drawer, g_shader_list->m_current, material.m_shader, g_told);
    set_kept(material);
    set_depth_of(material.m_state);
    drawer.m_material = &material;
    if (without_fog && drawer.m_fog) set_fog(false);
    set_light_strength(drawer, material.m_state.light_strength, false, g_told);

    const VertexProgram* const program = g_program_choice.m_current;
    if (program) {   // FIX (A): the original reads through null for a material whose shader isn't there
        // So a second material with the same program is lit in the colors of the first, as in the original.
        if (changed && program->m_pixels->m_lit) set_light_colors(material);
        if (program->m_pixels->m_takes_color) set_mix_colors(material);
    }
    if (changed) {
        const DrawerNumbers& numbers = drawer.m_numbers;
        const bool lit = material.m_state.lit != 0;
        set_switch_if(numbers.m_with_normals, true);
        set_switch_if(numbers.m_lit_by_corner, lit);
        set_switch_if(numbers.m_with_lights, lit && drawer.m_corner_lights != 0);
        set_switch_if(numbers.m_with_sky, lit);
        set_switch_if(numbers.m_with_depth_color, lit);
    }
    set_texture_places(drawer, &material, g_told);
    set_texture_moves(drawer, &material, g_told);
}

namespace {

void tell_place(const Drawer& drawer, Matrix place) {
    if (!drawer.m_numbers.m_world) return;
    place.rows[0][3] = canonical(place.rows[0][3] + drawer.m_shift.x);
    place.rows[1][3] = canonical(place.rows[1][3] + drawer.m_shift.y);
    place.rows[2][3] = canonical(place.rows[2][3] + drawer.m_shift.z);
    set_matrix(*drawer.m_numbers.m_world, place.rows, g_told);
}

}  // namespace

void draw_mesh_again(Drawer& drawer, const Matrix& at) {
    tell_place(drawer, at);   // FIX (A): for a program without one, the original writes through null
    draw(true);
    draw(true);
}

void draw_mesh(Drawer& drawer, const ObjectMesh& mesh, bool with_shape, bool with_draw) {
    const DrawerNumbers& numbers = drawer.m_numbers;
    tell_place(drawer, *drawer.m_object_place);
    for (const ObjectPart& part : mesh.m_parts) {
        if (numbers.m_joints) {
            set_rows(*numbers.m_joints, int(part.m_rows.size()) * 3, part.m_rows.empty() ? nullptr : part.m_rows[0].rows, g_told);
            set_joint_use(drawer, part.m_joints_each, false, g_told);
        }
        if (with_shape) {
            set_vertex_format(mesh.m_vertices);
            set_index_buffer(part.m_indices);
        }
        if (with_draw) draw_item(drawer, false);
    }
}

}  // namespace msr::game
