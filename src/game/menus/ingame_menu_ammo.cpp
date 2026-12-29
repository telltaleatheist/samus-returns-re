// The numbers of missiles, super missiles and power bombs that the HUD shows. docs/menus.md, "The HUD".
#include <bit>
#include <cstdio>

#include "crt/arm_float.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"

namespace msr::game {

namespace {

constexpr float kFlareSeconds = 0.15f, kFlareShare = 0x1.aaaaa8p+2f;   // 1 / 0.15
constexpr Color kFullFlare{4, 3, 1, 2};                                // at 0x00794CD4

}  // namespace

// With all that she can have the number is green and yellow and its icon another one.
void CIngameMenu::write_ammo(size_t kind) {
    const HudNumber& its = m_ammo[kind];
    char digits[48];
    std::snprintf(digits, sizeof digits, "%.0f", double(its.m_shown));
    CText* const text = its.m_text.get();
    if (!text) return;                                   // FIX (A): the original reads through null
    text->set_text(String(digits));
    const bool full = its.m_shown >= its.m_most && its.m_most > 0;
    const float alpha = text->m_own.m_color.a;
    paint(text, full ? Color{1, 1, 0, alpha} : Color{0.76f, 0.9f, 1, alpha});
    if (CSprite* const icon = its.m_icon.get()) icon->set_picture(String(full ? kAmmo[kind].m_full_picture : kAmmo[kind].m_picture));
}

// Less is written at once, unless the number counts just then.
bool count_to(HudNumber& its, float has, float most) {
    const bool less = its.m_shown > has;
    if (its.m_shown == has || (less && (its.m_phase == HudNumber::kGoes || its.m_phase == HudNumber::kStill))) {
        its.m_shown = its.m_wanted = has;
        its.m_most = most;
        return true;
    }
    if (its.m_phase == HudNumber::kStill || its.m_phase == HudNumber::kFull) {
        if (its.m_phase == HudNumber::kFull) paint(its.m_flare.get(), {1, 1, 1, 0});
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds;
    } else if (its.m_phase == HudNumber::kGoes) {
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds - its.m_seconds;
    }
    const float way = has - its.m_shown;
    its.m_wanted = has;
    its.m_speed = std::bit_cast<int32_t>(way) < std::bit_cast<int32_t>(30.0f) ? 0.5f : interpolate(0.5f, 0x1.1aaaaap+2f, way * 0x1.ee9c8p-9f);
    its.m_most = most;
    return false;
}

bool step_count(HudNumber& its, float seconds, bool shines_at_most) {
    CSprite* const flare = its.m_flare.get();
    if (its.m_phase == HudNumber::kStill) return false;
    if (its.m_phase == HudNumber::kFull) {
        its.m_seconds -= seconds * 6.0f;
        if (its.m_seconds < 0) its.m_phase = HudNumber::kStill;
        paint(flare, its.m_seconds < 0 ? Color{1, 1, 1, 0} : Color{kFullFlare.r, kFullFlare.g, kFullFlare.b, its.m_seconds});
        return false;
    }
    its.m_seconds -= seconds;
    if (its.m_seconds < 0 && its.m_phase == HudNumber::kGoes) {
        its.m_phase = HudNumber::kStill;
        set_alpha(flare, 0);
        return false;
    }
    if (its.m_seconds >= 0) {
        set_alpha(flare, its.m_phase == HudNumber::kComes ? interpolate(1.5f, 0, its.m_seconds * kFlareShare) : interpolate(0, 1.5f, its.m_seconds * kFlareShare));
        return false;
    }
    const float light = interpolate(0.5f, 1.5f, back_and_forth(its.m_seconds * -5.0f));
    set_alpha(flare, light);
    if (its.m_wanted > its.m_shown) its.m_shown += its.m_speed * (seconds * 30.0f);
    if (!(its.m_wanted > its.m_shown)) {
        its.m_shown = its.m_wanted;
        if (shines_at_most && its.m_wanted >= its.m_most) {
            paint(flare, kFullFlare);
            its.m_phase = HudNumber::kFull;
            its.m_seconds = 1.5f;
        } else {
            its.m_phase = HudNumber::kGoes;
            its.m_seconds = interpolate(0, kFlareSeconds, light * 0x1.55553ep-1f);
        }
    }
    return true;
}

void settle_count(HudNumber& its) {
    its.m_phase = HudNumber::kStill;
    its.m_seconds = kFlareSeconds;
    its.m_shown = its.m_wanted;
    its.m_speed = 0;
    set_alpha(its.m_flare.get(), 0);
}

void CIngameMenu::set_ammo(size_t kind, float has, float most) {
    if (count_to(m_ammo[kind], has, most)) write_ammo(kind);
}

void CIngameMenu::step_ammo(size_t kind, float seconds) {
    if (step_count(m_ammo[kind], seconds, true)) write_ammo(kind);
}

void CIngameMenu::settle_ammo(size_t kind) {
    settle_count(m_ammo[kind]);
    write_ammo(kind);
}

}  // namespace msr::game
