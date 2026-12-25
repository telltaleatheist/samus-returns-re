#include "game/graphics/draw_state.h"

#include "crt/arm_float.h"

namespace msr::game {

DrawState g_draw_state;
DrawRequest g_draw_request;
ViewportRequest g_viewports[50];
DrawTarget g_targets[2];
uint8_t g_stencil_operations[8];

namespace {

// 0x00170BB8, 0x00549BD0, 0x00549E88: the chip's number for a compare; false for a number that has none.
bool chip_compare(int compare, uint8_t& chip) {
    if (compare < 0 || compare > 7)
        return false;
    chip = static_cast<uint8_t>(compare < 2 ? 1 - compare : compare);
    return true;
}

uint8_t in_range(int value, int largest) {
    return static_cast<uint8_t>(value >= 0 && value <= largest ? value : 0);
}

// Keeps `value`; true when that changes anything.
template <class T>
bool replace(T& kept, T value) {
    if (kept == value)
        return false;
    kept = value;
    return true;
}

void switch_state(bool& request, bool& state, bool on) {
    if (!replace(request, on))
        return;
    state = on;
    g_draw_request.m_state_changed = true;
}

}  // namespace

void settle_target() {
    DrawRequest& request = g_draw_request;
    if (request.m_target_changed) {
        request.m_target_changed = false;
        request.m_target_now = &g_targets[request.m_target];
    }
    request.m_viewport_changed = true;
}

void add_viewport(const ViewportRequest& viewport) {
    DrawRequest& request = g_draw_request;
    if (request.m_viewport >= 0 && request.m_viewport < 50)   // FIX (A): the original writes past the 50th
        g_viewports[request.m_viewport] = viewport;
    ++request.m_viewport;
    request.m_viewport_changed = true;
}

void take_viewport() {
    DrawRequest& request = g_draw_request;
    if (static_cast<uint32_t>(request.m_viewport) > 2) {
        --request.m_viewport;
        request.m_viewport_changed = true;
    }
}

void restart_state() {
    g_draw_request.m_target = 0;
    g_draw_request.m_target_changed = true;
    settle_target();
    g_draw_request.m_kept_told = nullptr;
}

void choose_screen(uint32_t screen) {
    DrawRequest& request = g_draw_request;
    if (replace(request.m_target, uint32_t{screen == 1}))
        request.m_target_changed = true;
    settle_target();
    request.m_screen = static_cast<uint8_t>(screen);
    request.m_target_now->m_height = 240;
    request.m_target_now->m_width = screen == 2 ? 320 : 400;
}

std::unique_ptr<DrawState> keep_state() { return std::make_unique<DrawState>(g_draw_state); }

void use_kept_state(const DrawState& kept) {
    g_draw_request.m_kept = &kept;
    g_draw_request.m_blend_changed = false;
}

void drop_kept_state() {
    g_draw_request.m_kept = nullptr;
    g_draw_request.m_blend_changed = false;
}

void set_blend(bool on) { switch_state(g_draw_request.m_blend, g_draw_state.m_blend, on); }
void set_alpha_test(bool on) { switch_state(g_draw_request.m_alpha_test, g_draw_state.m_alpha_test, on); }
void set_depth_test(bool on) { switch_state(g_draw_request.m_depth_test, g_draw_state.m_depth_test, on); }
void set_depth_write(bool on) { switch_state(g_draw_request.m_depth_write, g_draw_state.m_depth_write, on); }
void set_stencil(bool on) { switch_state(g_draw_request.m_stencil, g_draw_state.m_stencil, on); }

void set_color_writes(bool on) {
    if (!replace(g_draw_request.m_color_writes, on))
        return;
    g_draw_state.m_color_mask = on ? 15 : 0;
    g_draw_request.m_state_changed = true;
}

void set_blend_equation(int equation) {
    if (!replace(g_draw_request.m_blend_equation, equation))
        return;
    g_draw_state.m_color_equation = g_draw_state.m_alpha_equation = in_range(equation, 4);
    g_draw_request.m_state_changed = g_draw_request.m_blend_changed = true;
}

void set_blend_factors(int source, int target) {
    const bool new_source = replace(g_draw_request.m_blend_source, source);
    const bool new_target = replace(g_draw_request.m_blend_target, target);
    if (new_source)
        g_draw_state.m_color_source = g_draw_state.m_alpha_source = in_range(source, 9);
    if (new_target)
        g_draw_state.m_color_target = g_draw_state.m_alpha_target = in_range(target, 9);
    if (new_source || new_target)
        g_draw_request.m_state_changed = g_draw_request.m_blend_changed = true;
}

void set_cull(int mode) {
    if (!replace(g_draw_request.m_cull, mode))
        return;
    g_draw_state.m_cull = mode != 4;
    if (mode == 2 || mode == 3)
        g_draw_state.m_cull_face = static_cast<uint8_t>(mode - 2);
    g_draw_request.m_state_changed = true;
}

void set_alpha_reference(float reference) {
    const auto rounded = static_cast<uint8_t>(crt::to_u32(reference * 255.0f));   // 0x00549E4C
    if (!replace(g_draw_request.m_alpha_reference, rounded))
        return;
    g_draw_state.m_alpha_reference = rounded;
    g_draw_request.m_state_changed = true;
}

void set_alpha_compare(int compare) {
    if (!replace(g_draw_request.m_alpha_compare, compare))
        return;
    chip_compare(compare, g_draw_state.m_alpha_compare);
    g_draw_request.m_state_changed = true;
}

void set_depth_compare(int compare) {
    if (!replace(g_draw_request.m_depth_compare, compare))
        return;
    chip_compare(compare, g_draw_state.m_depth_compare);
    g_draw_request.m_state_changed = true;
}

void set_depth_range(float by_w, float near_depth, float far_depth) {
    constexpr float kSame = 0x1.4f8b58p-17f;   // 1e-5, at 0x001B480C
    DrawRequest& request = g_draw_request;
    const auto differs = [](float old, float value) {
        return crt::gt_or_nan(old - kSame, value) || crt::lt_or_nan(old + kSame, value);
    };
    if (!differs(request.m_depth_by_w, by_w) && !differs(request.m_depth_far, far_depth) && !differs(request.m_depth_near, near_depth))
        return;
    request.m_depth_by_w = g_draw_state.m_depth_by_w = by_w;
    request.m_depth_near = g_draw_state.m_depth_near = near_depth;
    request.m_depth_far = g_draw_state.m_depth_far = far_depth;
    request.m_state_changed = true;
}

void set_stencil_compare(int compare, int reference, int mask) {
    DrawRequest& request = g_draw_request;
    if (request.m_stencil_compare == compare && request.m_stencil_reference == reference && request.m_stencil_mask == mask)
        return;
    request.m_stencil_compare = compare;
    request.m_stencil_reference = reference;
    request.m_stencil_mask = mask;
    chip_compare(compare, g_draw_state.m_stencil_compare);
    g_draw_state.m_stencil_reference = static_cast<uint32_t>(reference);
    g_draw_state.m_stencil_mask = static_cast<uint32_t>(mask);
    request.m_state_changed = true;
}

void set_stencil_operations(int compared, int fail, int depth_fail, int pass) {
    constexpr uint8_t kPlace[8] = {2, 1, 0, 4, 3, 2, 7, 6};   // 0x00549A84
    DrawRequest& request = g_draw_request;
    if (request.m_stencil_fail == compared && request.m_stencil_depth_fail == depth_fail && request.m_stencil_pass == pass)
        return;
    request.m_stencil_fail = compared;
    request.m_stencil_depth_fail = depth_fail;
    request.m_stencil_pass = pass;
    const int second = depth_fail ? depth_fail : fail, third = pass ? pass : fail;
    const int first = fail || depth_fail || pass ? kPlace[fail & 7] : fail;
    if (compared != first || depth_fail != second || pass != third) {
        // FIX (A): "& 7" here and above; there are 8 operations.
        g_draw_state.m_stencil_fail = g_stencil_operations[first & 7];
        g_draw_state.m_stencil_depth_fail = g_stencil_operations[second & 7];
        g_draw_state.m_stencil_pass = g_stencil_operations[third & 7];
        request.m_stencil_fail = fail;
    }
    request.m_state_changed = true;
}

// --- telling the renderer ---

void tell_viewport(gfx::DrawSettings& told) {
    if (g_draw_request.m_viewport < 1 || g_draw_request.m_viewport > 50)   // FIX (A)
        return;
    const ViewportRequest& v = g_viewports[g_draw_request.m_viewport - 1];
    told.viewport = {static_cast<uint32_t>(v.m_x), static_cast<uint32_t>(v.m_y), static_cast<uint32_t>(v.m_width), static_cast<uint32_t>(v.m_height)};
    told.changed |= gfx::kViewport;
}

void tell_blend_rule(const DrawState& s, gfx::DrawSettings& told) {
    gfx::Blend& blend = told.blend;
    blend.color_equation = s.m_color_equation;
    blend.alpha_equation = s.m_alpha_equation;
    blend.color_source = s.m_color_source;
    blend.alpha_source = s.m_alpha_source;
    blend.color_target = s.m_color_target;
    blend.alpha_target = s.m_alpha_target;
    told.changed |= gfx::kBlend;
}

void tell_material_state(const DrawState& s, gfx::DrawSettings& told) {
    told.cull = !s.m_cull ? 0 : s.m_cull_face == s.m_front_face && s.m_cull_face <= 1 ? 2 : 1;
    if (s.m_blend) {
        tell_blend_rule(s, told);
        for (int i = 0; i < 4; ++i)
            told.blend.color[i] = s.m_blend_color[i];
        told.changed |= gfx::kBlendColor;
    } else {
        told.blend.color_equation = told.blend.alpha_equation = 0;
        told.blend.color_source = told.blend.alpha_source = 1;
        told.blend.color_target = told.blend.alpha_target = 0;
        told.changed |= gfx::kBlend;
    }
    told.alpha_test = {s.m_alpha_test, s.m_alpha_reference, s.m_alpha_compare};
    told.stencil = {s.m_stencil, s.m_stencil_compare, s.m_stencil_write_mask, static_cast<uint8_t>(s.m_stencil_reference),
                    static_cast<uint8_t>(s.m_stencil_mask | s.m_stencil_reference >> 8), s.m_stencil_fail, s.m_stencil_depth_fail, s.m_stencil_pass};
    // 0x005C6CA0
    told.target_writes = {s.m_color_mask != 0, s.m_depth_test && s.m_depth_write, s.m_stencil && s.m_stencil_write_mask != 0};
    told.changed |= gfx::kCull | gfx::kAlphaTest | gfx::kStencil | gfx::kTargetWrites;
}

void tell_depth(const DrawState& s, gfx::DrawSettings& told) {
    told.depth = {s.m_depth_test, s.m_depth_write, s.m_depth_compare, static_cast<uint8_t>(s.m_color_mask & 15)};
    told.changed |= gfx::kDepth;
}

void tell_depth_range(const DrawState& s, gfx::DrawSettings& told) {
    gfx::DepthRange& range = told.depth_range;
    const auto steps = static_cast<float>((1 << s.m_depth_bits) - 1);
    range.by_w = s.m_depth_by_w != 0.0f;
    if (range.by_w) {
        range.scale = -s.m_depth_by_w;
        range.offset = 0.0f;
        if (s.m_depth_offset_on)
            range.offset = s.m_depth_bits == 24 ? s.m_depth_offset * 128.0f / 16777215.0f : s.m_depth_offset / steps;
    } else {
        range.scale = s.m_depth_near - s.m_depth_far;
        range.offset = s.m_depth_near;
        if (s.m_depth_offset_on)
            range.offset = s.m_depth_near - range.scale * 128.0f * s.m_depth_offset / steps;
    }
    told.changed |= gfx::kDepthRange;
}

void tell_state(const DrawState& state, gfx::DrawSettings& told) {
    tell_material_state(state, told);
    tell_depth(state, told);
    tell_depth_range(state, told);
}

}  // namespace msr::game
