#include "game/graphics/color_mixing.h"

namespace msr::game {

ColorMixing g_color_mixing;
KeptMixing g_kept_mixing;

namespace {

void stage_changed(int stage) { g_color_mixing.m_choices[stage].m_stage_changed = g_color_mixing.m_stages_changed = true; }

void set(int stage, uint8_t MixStage::*member, uint8_t value) {
    uint8_t& kept = g_color_mixing.m_all.m_stages[stage].*member;
    if (kept == value)
        return;
    kept = value;
    stage_changed(stage);
}

void set_kept(int stage, uint8_t MixStage::*member, uint8_t value) {
    if (g_color_mixing.m_all.m_stages[stage].*member != value)
        g_color_mixing.m_buffer_changed = true;
    set(stage, member, value);
}

void set_input(int stage, uint8_t& kept_source, uint8_t& kept_operand, uint8_t source, uint8_t operand) {
    if (kept_source == source && kept_operand == operand)
        return;
    kept_source = source;
    kept_operand = operand;
    stage_changed(stage);
}

void copy(const Rgba& from, uint8_t (&to)[4]) {
    to[0] = from.r;
    to[1] = from.g;
    to[2] = from.b;
    to[3] = from.a;
}

// 0x001FB670
void tell_stage(int stage, const MixStage& s, gfx::DrawSettings& told) {
    gfx::Stage& t = told.stages[stage];
    t.combine[0] = s.m_color_combine;
    t.combine[1] = s.m_alpha_combine;
    t.scale[0] = s.m_color_scale;
    t.scale[1] = s.m_alpha_scale;
    for (int i = 0; i < 3; ++i) {
        t.color_sources[i] = s.m_color_sources[i];
        t.color_operands[i] = s.m_color_operands[i];
        t.alpha_sources[i] = s.m_alpha_sources[i];
        t.alpha_operands[i] = s.m_alpha_operands[i];
    }
    copy(s.m_color, t.color);
    told.changed |= gfx::kStage0 << stage | gfx::kStageColors;
}

// 0x001FB5EC
void tell_buffer(const MixStages& all, gfx::DrawSettings& told) {
    for (int i = 0; i < 4; ++i) {
        told.stage_buffer.keeps_color[i] = all.m_stages[i + 1].m_color_kept != 0;
        told.stage_buffer.keeps_alpha[i] = all.m_stages[i + 1].m_alpha_kept != 0;
    }
    copy(all.m_buffer_start, told.stage_buffer.start);
    told.changed |= gfx::kStageBuffer;
}

}  // namespace

void set_stage_color_combine(int stage, uint8_t how) { set(stage, &MixStage::m_color_combine, how); }
void set_stage_alpha_combine(int stage, uint8_t how) { set(stage, &MixStage::m_alpha_combine, how); }
void set_stage_color_scale(int stage, uint8_t scale) { set(stage, &MixStage::m_color_scale, scale); }
void set_stage_alpha_scale(int stage, uint8_t scale) { set(stage, &MixStage::m_alpha_scale, scale); }
void set_stage_color_kept(int stage, uint8_t kept) { set_kept(stage, &MixStage::m_color_kept, kept); }
void set_stage_alpha_kept(int stage, uint8_t kept) { set_kept(stage, &MixStage::m_alpha_kept, kept); }

void set_stage_color_input(int stage, int slot, uint8_t source, uint8_t operand) {
    MixStage& s = g_color_mixing.m_all.m_stages[stage];
    set_input(stage, s.m_color_sources[slot], s.m_color_operands[slot], source, operand);
}

void set_stage_alpha_input(int stage, int slot, uint8_t source, uint8_t operand) {
    MixStage& s = g_color_mixing.m_all.m_stages[stage];
    set_input(stage, s.m_alpha_sources[slot], s.m_alpha_operands[slot], source, operand);
}

void choose_stage_color(int stage, int color, bool always) {
    StageColorChoice& choice = g_color_mixing.m_choices[stage];
    if (!always && choice.m_color == color)
        return;
    choice.m_color = color;
    choice.m_stage_changed = true;
    g_color_mixing.m_all.m_stages[stage].m_color = g_color_mixing.m_colors[color];
    g_color_mixing.m_colors_changed = true;
}

bool set_mix_color(int color, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Rgba& kept = g_color_mixing.m_colors[color];
    if (kept.r == r && kept.g == g && kept.b == b && kept.a == a)
        return false;
    kept = {r, g, b, a};
    g_color_mixing.m_colors_changed = true;
    return true;
}

void tell_stage_colors(gfx::DrawSettings& told) {
    ColorMixing& mixing = g_color_mixing;
    if (!mixing.m_stages_changed && !mixing.m_colors_changed)
        return;
    if (mixing.m_colors_changed) {
        for (int i = 0; i < 6; ++i)
            mixing.m_told_colors[i].m_color = mixing.m_colors[mixing.m_choices[i].m_color];
        mixing.m_colors_changed = false;
    }
    for (int i = 0; i < 6; ++i)
        copy(mixing.m_told_colors[i].m_color, told.stages[i].color);
    told.changed |= gfx::kStageColors;
}

void tell_kept_mixing(const KeptPixels& kept, gfx::DrawSettings& told) {
    gfx::LightTable* const tables[] = {&told.lighting.highlights[0], &told.lighting.highlights[1], &told.lighting.fresnel};
    for (int i = 0; i < 3; ++i) {
        const KeptLightTable& from = kept.m_tables[i];
        tables[i]->looked_up_by = from.m_looked_up_by;
        tables[i]->from_minus_one = from.m_from_zero == 0;
        tables[i]->scale = from.m_scale;
        for (int step = 0; from.m_on && step < 256; ++step)
            tables[i]->steps[step] = {from.m_values[step], from.m_steps[step]};
    }
    told.changed |= gfx::kLights;
    for (int i = 0; i < 6; ++i)
        tell_stage(i, kept.m_stages.m_stages[i], told);
    tell_buffer(kept.m_stages, told);
}

void restart_mixing() {
    for (StageColorChoice& choice : g_color_mixing.m_choices)
        choice.m_stage_changed = true;
    g_color_mixing.m_colors_changed = g_color_mixing.m_stages_changed = g_color_mixing.m_buffer_changed = true;
    g_kept_mixing.m_told = nullptr;
}

void tell_mixing(gfx::DrawSettings& told) {
    ColorMixing& mixing = g_color_mixing;
    if (g_kept_mixing.m_current) {
        if (g_kept_mixing.m_told != g_kept_mixing.m_current) {
            tell_kept_mixing(*g_kept_mixing.m_current, told);
            g_kept_mixing.m_told = g_kept_mixing.m_current;
        }
        tell_stage_colors(told);
        return;
    }
    if (!mixing.m_stages_changed && !mixing.m_colors_changed)
        return;
    for (int i = 0; i < 6; ++i) {
        bool& changed = mixing.m_choices[i].m_stage_changed;
        if (!changed && !mixing.m_colors_changed)
            continue;
        changed = false;
        tell_stage(i, mixing.m_all.m_stages[i], told);
    }
    if (mixing.m_buffer_changed)
        tell_buffer(mixing.m_all, told);
    mixing.m_buffer_changed = false;
    tell_stage_colors(told);
    mixing.m_colors_changed = mixing.m_stages_changed = false;
}

}  // namespace msr::game
