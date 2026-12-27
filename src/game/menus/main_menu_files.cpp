// The three files' data on the main menu, and the title's way to them and back. docs/menus.md, "The three files' data".
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/sprite.h"
#include "game/text/texts.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f;
constexpr float kMessageSeconds = 3;   // the shortest time that the message about the files stays

template <class... Numbers>
String written(const char* format, Numbers... numbers) {
    char text[32];
    std::snprintf(text, sizeof text, format, numbers...);
    return String(text);
}

void say(const PartRef<CLabel>& label, const String& text) {
    if (CLabel* const there = label.get()) there->set_text(text);
}

void picture(const PartRef<CSprite>& sprite, const char* name) {
    if (CSprite* const there = sprite.get()) there->set_picture(String(name));
}

int32_t whole_tanks(float energy) { return std::max(crt::to_s32(energy * 0.01f), 0); }

void show_energy(FileSlot& slot, const FileSummary& file) {
    const int32_t full = whole_tanks(file.m_energy), tanks = whole_tanks(file.m_most_energy);
    slot.m80 = written("%02d", int(crt::to_s32(file.m_energy - float(full) * 100.0f + 0.5f)));
    say(slot.m_energy, slot.m80);
    for (int32_t i = 0; i < int32_t(slot.m_tanks.size()); ++i) {
        const PartRef<CSprite>& tank = slot.m_tanks[size_t(i)];
        enable(tanks > i, tank);
        slot.m94[size_t(i)] = tanks <= i ? 0 : full > i ? 2 : 1;
        if (tanks > i) picture(tank, full > i ? kFullTank : kEmptyTank);
    }
}

// `again`: another file's may be shown there, so an empty one is set, too.
void show_reserves(const FileSlot& slot, const FileSummary& file, bool again) {
    if (again) {
        picture(slot.m_reserve_energy, "ReseveTank_E_Empty_BN");      // of 0x00795E8C
        picture(slot.m_reserve_special, "ReseveTank_S_Empty_BN");     // of 0x00795EB4
        picture(slot.m_reserve_missiles, "ReseveTank_M_Empty_BN");    // of 0x00795EDC
    }
    if (file.m_energy_tank_is_full) picture(slot.m_reserve_energy, "ReseveTank_E_full_BN");       // of 0x00795EA0
    if (file.m_special_tank_is_full) picture(slot.m_reserve_special, "ReseveTank_S_full_BN");     // of 0x00795EC8
    if (file.m_missile_tank_is_full) picture(slot.m_reserve_missiles, "ReseveTank_M_full_BN");    // of 0x00795EF0
    enable(file.m_has_energy_tank, slot.m_reserve_energy);
    enable(file.m_has_special_tank, slot.m_reserve_special);
    enable(file.m_has_missile_tank, slot.m_reserve_missiles);
}

}  // namespace

const char* name_of_difficulty(int32_t difficulty) {
    switch (difficulty) {
        case 1: return "#GUI_HARD_TITLE";       // of 0x00707AA0
        case 2: return "#GUI_FUSION_TITLE";     // of 0x00707A90
        default: return "#GUI_NORMAL_TITLE";    // of 0x00707B08
    }
}

std::u16string g_damaged_save_text;

// The original writes each of the ten tanks out. @ 0x004C5EE8
void CLowerScreenMenu::show_file(uint32_t number, bool again) {
    FileSlot& slot = m_slots[number];
    FileSummary& file = *slot.m_file;
    CDisplayObject* const around = slot.m_number.get() ? slot.m_number.get()->m_parent : nullptr;
    if (file.m_is_there) {
        slot.mBC[0] = written("%d", int(crt::to_s32(file.m_metroids_left)));
        const uint32_t seconds = crt::to_u32(file.m_seconds), minutes = seconds / 60;
        slot.mBC[1] = written("%02d:%02d:%02d", int(minutes / 60), int(minutes % 60), int(seconds % 60));
    }
    if (around) around->set_enabled(true);
    enable(true, slot.m_number);
    say(slot.m_number, String(letter_of(slot)));   // of 0x00707C6C, 0x00707E9C, 0x00707C68
    if (file.m_is_there) {
        if (again) enable(true, slot.m_energy);   // the file may have been empty
        show_energy(slot, file);
        show_reserves(slot, file, again);
        enable(true, slot.m_icon, slot.m_metroids);
        say(slot.m_metroids, slot.mBC[0]);
        enable(true, slot.m_difficulty);
        say(slot.m_difficulty, String(name_of_difficulty(file.m_difficulty)));
        enable(true, slot.m_completion);
        const String percent = written(crt::ge_or_nan(file.m_percent, 100) ? "%.0f%%" : "%.1f%%", crt::to_f64(file.m_percent));
        slot.mBC[2] = String(text::number_in(text::g_texts->language(), percent.c_str()).c_str());
        say(slot.m_completion, slot.mBC[2]);
        enable(true, slot.m_time);
        say(slot.m_time, slot.mBC[1]);
        enable(false, slot.m_new_game);
    } else {
        enable(false, slot.m_energy);
        for (const PartRef<CSprite>& tank : slot.m_tanks) enable(false, tank);
        enable(false, slot.m_reserve_energy, slot.m_reserve_special, slot.m_reserve_missiles, slot.m_icon, slot.m_metroids, slot.m_difficulty,
               slot.m_completion, slot.m_time);
        enable(true, slot.m_new_game);
        if (CLabel* const label = slot.m_new_game.get(); label && file.m_is_damaged) {   // FIX (A): the original shows it as empty
            if (slot.m_new_game_text.empty()) slot.m_new_game_text = label->m_given;
            label->set_text(g_damaged_save_text);
        } else if (label && !slot.m_new_game_text.empty()) {
            label->set_text(std::exchange(slot.m_new_game_text, {}));
        }
        file.m_is_completed = file.m_metroid_2_unlocked = file.m_concept_art_unlocked = file.m_music_unlocked = false;
    }
    if (around) around->set_enabled(false);
    enable(file.m_is_completed, slot.m_federation, slot.m_weave);
}

// Says that the files are being seen to, for as long as they aren't read and three seconds at least. In 0x004D3518
void CLowerScreenMenu::step_files_message(float seconds, bool files_are_read) {
    CDisplayObject* const accept[] = {m_pop_up_accept.m_base, m_pop_up_accept.m_icon, m_pop_up_accept.m_icon_b};
    const auto enable_accept = [&](bool enabled) {
        for (CDisplayObject* const part : accept)
            if (part) part->set_enabled(enabled);
    };
    enable(true, m_pop_up);
    enable_accept(false);
    say(m_pop_up_message, String("#GUI_SAVE_DATA_CORRUPT"));
    if (!mFC2) {
        mFC4 = 0;
        mFC8 = 0;
    }
    mFC2 = true;
    mFC8 += seconds;
    if (mFC4 == 0) {
        float alpha = mFC8 * 8.0f;
        if (crt::gt_or_nan(alpha, 1)) {
            mFC4 = 1;
            alpha = 1;
        }
        set_alpha(m_pop_up.get(), alpha);
    } else if (mFC4 == 1) {
        if (!files_are_read || !crt::gt_or_nan(mFC8, kMessageSeconds)) return;
        mFC8 = kMessageSeconds;
        mFC4 = 2;
    } else if (mFC4 == 2) {
        float alpha = 1.0f - (mFC8 - kMessageSeconds) * 8.0f;
        if (alpha < 0) {
            mFC2 = false;
            alpha = 0;
            enable_accept(true);
            enable(false, m_pop_up);
        }
        set_alpha(m_pop_up.get(), alpha);
    }
}

// The title goes for the files, or comes back from them. Before the first time, the files' data goes to their buttons. @ 0x004D3518
void CLowerScreenMenu::change_title_and_files(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    step_title(seconds);
    set_alpha(m_middle.get(), shown);
    set_alpha(m_logo.get(), shown);
    set_alpha(m_logo_flare.get(), shown);
    set_alpha(m_logo_copyright.get(), shown);
    if (!is_over) return;
    if (!m_is_leaving || !m145 || mFC1) return end_change();
    auto* const mode = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")));
    if (!mode) return;
    if (!mode->m_files_are_read || mFC2) return step_files_message(seconds, mode->m_files_are_read);
    for (uint32_t i = 0; i < 3; ++i) {
        m_slots[i].m_file = &mode->m_files[i];
        show_file(i);
    }
    mFC1 = true;
    end_change();
}

}  // namespace msr::game
