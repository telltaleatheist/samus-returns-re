#include "game/graphics/program_choice.h"

#include <algorithm>
#include <iterator>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/draw.h"
#include "game/graphics/lights.h"
#include "game/graphics/material.h"

namespace msr::game {

namespace {

constexpr float kNear = 0.001f;

bool differs(float value, float kept) { return value < kept - kNear || kept + kNear < value; }

void set_switch_if(const ProgramNumber* number, bool on) {
    if (number)   // FIX (A): the original writes through null for a program with only some of a group
        set_switch(*number, on);
}

void tell_joint_use(Drawer& drawer) {
    const DrawerNumbers& numbers = drawer.m_numbers;
    if (!numbers.m_with_joints[0])
        return;
    for (int i = 0; i < 3; ++i)
        set_switch_if(numbers.m_with_joints[i], drawer.m_joint_use == i);
}

void tell_texture_move(const Drawer& drawer, int which, gfx::DrawSettings& told) {
    float rows[2][4];
    texture_move_rows(drawer.m_angles[which], rows, drawer.m_offsets[which], drawer.m_scales[which]);
    set_rows(*drawer.m_numbers.m_texture_moves[which], 2, rows, told);
}

void set_row_if(const ProgramNumber* number, const float (&row)[4], gfx::DrawSettings& told) {
    if (number)   // FIX (A): the original reads through null for a program with only some of the lights
        set_row(*number, row, told);
}

// For a program just chosen: the numbers that hold until something else sets them.
void tell_first_numbers(Drawer& drawer, gfx::DrawSettings& told) {
    const DrawerNumbers& numbers = drawer.m_numbers;
    // Here the original also makes both eyes' matrices ready (0x001939A4): no stereoscopic 3D in ours.
    if (numbers.m_with_depth_offset)
        set_switch(*numbers.m_with_depth_offset, g_draw_defaults.m_depth_offset);
    if (numbers.m_depth_color)
        set_row(*numbers.m_depth_color, {1, 1, 1, drawer.m_depth_color[3]}, told);
    if (drawer.m_camera) {
        tell_corner_lights(drawer, told);
        tell_light_uses(told);
        if (numbers.m_projection)
            set_matrix(*numbers.m_projection, drawer.m_projection, told);
        if (numbers.m_view)
            set_matrix(*numbers.m_view, drawer.m_view, told);
    }
    set_light_strength(drawer, 0, true, told);
    set_texture_places(drawer, nullptr, told);
    set_texture_moves(drawer, nullptr, told);
    set_joint_use(drawer, 0, true, told);
}

}  // namespace

void tell_corner_lights(Drawer& drawer, gfx::DrawSettings& told) {
    using crt::canonical;
    const DrawerNumbers& numbers = drawer.m_numbers;
    if (numbers.m_light_colors[0] && numbers.m_light_places[0]) {
        uint32_t& count = drawer.m_corner_lights;
        for (count = 0; count < drawer.m_found_corner_lights && count < drawer.m_most_corner_lights; ++count) {
            const ChosenLight& chosen = drawer.m_for_corners[count];
            const SceneLight& light = *chosen.m_light;
            const bool in_order = light.m_nearest < light.m_farthest;
            float color[4] = {0, 0, 0, in_order ? light.m_nearest : light.m_farthest};
            for (int i = 0; i < 3; ++i)
                color[i] = canonical(canonical(canonical(canonical(light.m_diffuse_color[i] * light.m_corner_strength) * g_draw_defaults.m_corner_lights) * light.m_strength_too) * chosen.m_strength);
            const Vector3 &at = light.m_place, &shift = drawer.m_shift;
            set_row_if(numbers.m_light_colors[count], color, told);
            set_row_if(numbers.m_light_places[count], {canonical(at.x + shift.x), canonical(at.y + shift.y), canonical(at.z + shift.z), in_order ? light.m_farthest : light.m_nearest}, told);
        }
        for (uint32_t i = drawer.m_found_corner_lights; i < drawer.m_most_corner_lights; ++i) {
            set_row_if(numbers.m_light_colors[i], {0, 0, 0, 0}, told);
            set_row_if(numbers.m_light_places[i], {0, 0, 0, 0}, told);
        }
        if (numbers.m_light_count) {   // a loop runs once more than its count: without a light it takes the second, which is black
            const uint8_t lights = std::min<uint8_t>(uint8_t(count), 6);
            set_loop(*numbers.m_light_count, lights ? lights - 1 : 0, lights ? 0 : 1, 1, told);
        }
    }
    if (numbers.m_sky)
        set_row(*numbers.m_sky, {drawer.m_sky.x, drawer.m_sky.y, drawer.m_sky.z, g_draw_defaults.m_sky_share}, told);
    if (numbers.m_ground)
        set_row(*numbers.m_ground, {drawer.m_ground.x, drawer.m_ground.y, drawer.m_ground.z, g_draw_defaults.m_ground_share}, told);
}

void find_numbers(const Shader& shader, DrawerNumbers* out) {
    auto find = [&](uint32_t id) { return number_of(shader, id); };
    DrawerNumbers& n = *out;
    n.m_projection = find(1);
    n.m_view = find(0);
    n.m_world = find(6);
    n.m_texture_places = find(0x57);
    n.m_texture_moves[0] = find(0x7A);
    n.m_texture_moves[1] = find(0x7B);
    n.m_flat_place = find(5);
    n.m_flat_info = find(4);
    for (uint32_t i = 0; i < 6; ++i) {
        n.m_light_colors[i] = find(0x8D + i * 2);
        n.m_light_places[i] = find(0x8E + i * 2);
    }
    n.m_joints = find(2);
    n.m_joint_use = find(3);
    n.m_depth_color = find(0x8A);
    n.m_light_strength = find(0x8B);
    n.m_light_strength_too = find(0x8B);
    n.m_sky = find(0xC8);
    n.m_ground = find(0xC9);
    for (uint32_t i = 0; i < 3; ++i)
        n.m_with_joints[i] = find(0xD5 + i);
    n.m_with_normals = find(0xD8);
    n.m_with_lights = find(0xD9);
    n.m_with_sky = find(0xDA);
    n.m_with_depth_color = find(0xDB);
    n.m_with_texture_moves[0] = find(0xDC);
    n.m_with_texture_moves[1] = find(0xDD);
    n.m_with_depth_offset = find(0xDE);
    n.m_lit_by_corner = find(0xDF);
    n.m_light_count = find(0xE6);
}

void texture_move_rows(float angle, float (&rows)[2][4], const float (&offset)[2], const float (&scale)[2]) {
    const float c = crt::f32_cos(-angle), s = crt::f32_sin(-angle);
    const float down_c = crt::canonical(scale[0] * c), down_s = crt::canonical(scale[0] * s);
    const float across_s = crt::canonical(scale[1] * s), across_c = crt::canonical(scale[1] * c);
    const float x = -offset[0] - 0.5f, y = -offset[1] - 0.5f;
    rows[0][0] = down_c;
    rows[0][1] = -down_s;
    rows[0][2] = crt::canonical((down_c * x - down_s * y) + 0.5f);
    rows[0][3] = 0;
    rows[1][0] = across_s;
    rows[1][1] = across_c;
    rows[1][2] = crt::canonical((across_s * x + across_c * y) + 0.5f);
    rows[1][3] = 0;
}

void set_program(const VertexProgram* program, gfx::DrawSettings& told) {
    ProgramChoice& choice = g_program_choice;
    if (choice.m_current == program)
        return;
    choice.m_current = program;
    set_vertex_format(nullptr);
    set_index_buffer(nullptr);
    choice.m_changed = false;
    told.program = program ? program->m_shader->m_file : nullptr;
    told.changed |= gfx::kProgram;
    if (program)
        settle_pixels(*program->m_pixels);
    else
        g_kept_mixing.m_current = nullptr;   // @ 0x001D30C0
}

bool choose_shader(Drawer& drawer, Shader*& current, Shader* shader, gfx::DrawSettings& told) {
    current = shader;
    if (!shader) {
        if (g_program_choice.m_current) {
            set_program(nullptr, told);
            drawer.m_numbers = {};
            g_kept_mixing.m_current = nullptr;
        }
        drawer.m_shader = nullptr;
        drawer.m_program = nullptr;
        return false;
    }
    drawer.m_program = program_of(*shader);
    drawer.m_shader = shader;
    if (g_program_choice.m_current == drawer.m_program)
        return false;
    set_program(drawer.m_program, told);
    if (shader->m_numbers) {
        drawer.m_numbers = *shader->m_numbers;
    } else if (drawer.m_found_count < std::size(drawer.m_found)) {
        DrawerNumbers& found = drawer.m_found[drawer.m_found_count++];
        find_numbers(*shader, &found);
        shader->m_numbers = &found;
        drawer.m_numbers = found;
    } else {   // FIX (A): there is room for 100
        find_numbers(*shader, &drawer.m_numbers);
    }
    if (drawer.m_program)   // FIX (A): a shader without a program gets no numbers
        tell_first_numbers(drawer, told);
    return true;
}

void set_light_strength(Drawer& drawer, float strength, bool always, gfx::DrawSettings& told) {
    const ProgramNumber* const number = drawer.m_numbers.m_light_strength ? drawer.m_numbers.m_light_strength : drawer.m_numbers.m_light_strength_too;
    if (!number || (!always && strength - kNear <= drawer.m_light_strength && drawer.m_light_strength <= strength + kNear))
        return;
    drawer.m_light_strength = strength;
    const float scale = drawer.m_camera ? drawer.m_camera->m_scale : 0;   // FIX (A): the original reads through null
    drawer.m_light_strength_row[3] = crt::canonical(scale * strength * g_draw_defaults.m_light_scale);
    set_row(*number, drawer.m_light_strength_row, told);
}

void set_texture_places(Drawer& drawer, const Material* material, gfx::DrawSettings& told) {
    const ProgramNumber* const number = drawer.m_numbers.m_texture_places;
    if (!number)
        return;
    float (&kept)[4] = drawer.m_texture_places;
    if (!material) {
        kept[0] = kept[1] = kept[2] = 0;
        kept[3] = drawer.m_depth_color[3];
    } else {
        const float (&wanted)[3] = material->m_texture_places;
        bool same = true;
        for (int i = 0; i < 3; ++i)
            same = same && wanted[i] - kNear <= kept[i] && kept[i] <= wanted[i] + kNear;
        if (same)
            return;
        std::copy(wanted, wanted + 3, kept);
    }
    set_row(*number, kept, told);
}

void set_texture_moves(Drawer& drawer, const Material* material, gfx::DrawSettings& told) {
    const DrawerNumbers& numbers = drawer.m_numbers;
    if (!material) {
        for (int i = 0; i < 2; ++i) {
            drawer.m_angles[i] = 0;
            drawer.m_scales[i][0] = drawer.m_scales[i][1] = 1;
            drawer.m_offsets[i][0] = drawer.m_offsets[i][1] = 0;
        }
    }
    for (int i = 0; i < 2; ++i) {
        if (!numbers.m_texture_moves[i] || !numbers.m_with_texture_moves[i])
            continue;
        const resource::TextureSettings* const move = material ? material->m_textures[i] : nullptr;
        if (!material) {
            tell_texture_move(drawer, i, told);
        } else if (move) {
            const float angle = move->angle, kept = drawer.m_angles[i];
            if (differs(move->scale[0], drawer.m_scales[i][0]) || differs(move->scale[1], drawer.m_scales[i][1]) ||
                crt::lt_or_nan(angle, kept - kNear) || crt::lt_or_nan(kept + kNear, angle) ||
                differs(move->offset[0], drawer.m_offsets[i][0]) || differs(move->offset[1], drawer.m_offsets[i][1])) {
                std::copy(move->scale, move->scale + 2, drawer.m_scales[i]);
                std::copy(move->offset, move->offset + 2, drawer.m_offsets[i]);
                drawer.m_angles[i] = angle;
                tell_texture_move(drawer, i, told);
            }
        }
        set_switch(*numbers.m_with_texture_moves[i], move != nullptr);
    }
}

void set_joint_use(Drawer& drawer, uint8_t use, bool always, gfx::DrawSettings& told) {
    if (!always && drawer.m_joint_use == use)
        return;
    drawer.m_joint_use = use;
    if (const ProgramNumber* const number = drawer.m_numbers.m_joint_use) {
        static constexpr float kUses[] = {0, 1, 2, 0, 0, 0};   // @ 0x0070AEFC, four from the use on
        const float* const from = kUses + std::min<int>(use, 2);
        set_row(*number, {from[0], from[1], from[2], from[3]}, told);
    }
    tell_joint_use(drawer);
}

}  // namespace msr::game
