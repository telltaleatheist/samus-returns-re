// Our side of tests/script/menu_scripts.py: the menus' manager started with scripts, and scripts that make and set widgets.
// stdin: a command to a line, its parts separated by tabs, files in hex; stdout: what each says.
#include <algorithm>
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <span>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/guns.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/display_container.h"
#include "game/menus/effects.h"
#include "game/menus/hud.h"
#include "game/menus/tank_signs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/menu_text.h"
#include "game/menus/sprite.h"
#include "game/menus/touch_shape.h"
#include "game/menus/tutorial_window.h"
#include "game/menus/widget_requests.h"
#include "game/minimap/minimap.h"
#include "game/reflection/class_table.h"
#include "game/script/report.h"
#include "game/script/delayed_calls.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/energy_wave.h"
#include "game/world/ball_movement.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/dna_taking.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/husks.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace msr::game {
// Notes the events that a traced container gets, and does something once when it gets one in a phase: see send() in menu_scripts.py.
struct Act {
    std::string what;
    CDisplayObject* other = nullptr;
};
std::map<std::pair<std::string, int>, Act> acts;
struct Tracer : EventHandler {
    explicit Tracer(CDisplayObject& widget) : widget(widget) {}
    void handle(WidgetEvent& event) override {
        std::printf("event %s %d %d", widget.m_name.c_str(), int(event.m_kind), int(event.m_phase));
        static const NamedValues kNone;
        for (const NamedValues::Entry& entry : (event.m_values ? *event.m_values : kNone).entries()) {
            bool yes = false;
            int32_t number = 0;
            float real = 0;
            if (event.m_values->get(entry.id, &real)) {
                std::printf(" %08X %c %08X", entry.id, entry.kind, std::bit_cast<uint32_t>(real));
                continue;
            }
            if (event.m_values->get(entry.id, &yes)) number = yes;
            else event.m_values->get(entry.id, &number);
            std::printf(" %08X %c %d", entry.id, entry.kind, number);
        }
        std::printf("\n");
        const auto found = acts.find({widget.m_name.c_str(), int(event.m_phase)});
        if (found == acts.end()) return;
        const Act act = found->second;
        acts.erase(found);
        if (act.what == "stop") event.m_stopped = true;
        if (act.what == "delete") delete_widget(*act.other);
        if (act.what == "send") send_event(*act.other, EventKind::kGoRight);
    }
    CDisplayObject& widget;
};
CDisplayObjectContainer* traced(const StringId& name) {
    CDisplayObjectContainer* const made = make_container(name, nullptr);
    for (int kind = 0; kind < int(EventKind::kWithoutName); ++kind)
        made->add_handler(EventKind(kind), std::make_unique<Tracer>(*made), nullptr, 7);
    return made;
}
}  // namespace msr::game

// No font is there, as on the other side.
namespace msr::text {
Fonts* g_fonts;
Fonts::~Fonts() = default;
void Fonts::name(const std::string& name, const Named& font) {
    std::printf("font %s %s %s %u %d\n", name.c_str(), font.file.c_str(), font.other.c_str(), font.value, font.flag);
}
const Fonts::Named* Fonts::named(const std::string&) const { return nullptr; }
const Font* Fonts::get(int, const std::string&) { return nullptr; }
}  // namespace msr::text

namespace {

std::map<std::string, std::string> cartridge;

std::string from_hex(const std::string& hex) {
    std::string text;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) text += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return text;
}

// Said at once, or kept in `kept_back` if that is set.
std::string* kept_back = nullptr;
[[gnu::format(printf, 1, 2)]] void print(const char* how, ...) {
    va_list values;
    va_start(values, how);
    char text[4096];
    const int length = std::vsnprintf(text, sizeof text, how, values);
    va_end(values);
    if (length < 0 || size_t(length) >= sizeof text) std::abort();
    kept_back ? void(kept_back->append(text, size_t(length))) : void(std::fwrite(text, 1, size_t(length), stdout));
}

// Of what `shows` says only the lines that aren't as the time before. See changes() in menu_scripts.py.
template <class Shows>
void show_changes(const std::string& name, const Shows& shows) {
    static std::map<std::string, std::vector<std::string>> before;
    std::string all;
    kept_back = &all;
    shows();
    kept_back = nullptr;
    std::vector<std::string> lines;
    std::istringstream from(all);
    for (std::string line; std::getline(from, line);) lines.push_back(line);
    std::vector<std::string>& last = before[name];
    std::printf("%zu lines\n", lines.size());
    for (size_t i = 0; i < lines.size(); ++i)
        if (i >= last.size() || lines[i] != last[i]) std::printf("%zu: %s\n", i, lines[i].c_str());
    last = std::move(lines);
}

void show(float x) { print(" %08x", std::bit_cast<unsigned>(x)); }

void show(const std::u16string& text) {
    print(" ");
    for (const char16_t c : text) print("%04x", static_cast<unsigned>(c));
}

void show_tree(const CDisplayObject& w, int depth) {
    print("%*s%s %s %d %d", depth, "", w.m_name.c_str(), w.get_class()->name, int(w.m_own.m_across), int(w.m_own.m_down));
    const Placement& at = w.m_own;
    for (const float x : {at.m_position.x, at.m_position.y, at.m_angle, at.m_size.x, at.m_size.y, at.m_scale.x, at.m_scale.y, at.m_depth, at.m_color.r,
                          at.m_color.g, at.m_color.b, at.m_color.a})
        show(x);
    print(" %d %d%d%d %d %d %d %d%d%d%d %u", at.m_stage, at.m_enabled, at.m_visible, at.m_in_tree, w.m_focus_number, w.m_order_in_tree, w.m_order,
                w.m_focusable, w.m_can_be_dragged, w.m_autosize, w.m_is_on_redraw_list, w.m_effect_count);
    if (const auto* const sprite = dynamic_cast<const CSprite*>(&w)) {
        print(" '%s' '%s'", sprite->m_texture.c_str(), sprite->m_picture_name.c_str());
        for (const float x : {sprite->m_frame.u, sprite->m_frame.v, sprite->m_frame.width, sprite->m_frame.height, sprite->m_frame.angle, sprite->m_turning}) show(x);
        print(" %d %d%d%d%d%d%d", int(sprite->m_blending), sprite->m_scale_repeats, sprite->m_flipped_across, sprite->m_flipped_down, sprite->m_smooth,
                    sprite->m_per_eye, sprite->m_second_color);
    } else if (const auto* const label = dynamic_cast<const CLabel*>(&w)) {
        show(label->m_text), show(label->m_given);
        print(" '%s' %d%d", label->m_font_name.c_str(), label->m_outlined, label->m_centered);
    } else if (const auto* const text = dynamic_cast<const CText*>(&w)) {
        show(text->m_given);
        print(" '%s' %d", text->m_font_name.c_str(), text->m_align);
    }
    print("\n");
    if (const auto* const box = dynamic_cast<const CDisplayObjectContainer*>(&w))
        for (const WidgetNode* n = box->m_children.m_first; n; n = n->m_next) show_tree(*n->m_widget, depth + 1);
}

const char* called(const CDisplayObject* widget) { return widget ? widget->m_name.c_str() : "none"; }

void show(const Color& color) {
    for (const float x : {color.r, color.g, color.b, color.a}) show(x);
}

template <class T>
void show_part(const PartRef<T>& part) { std::printf("part %s\n", called(part.get())); }
template <class T, size_t n>
void show_part(const std::array<PartRef<T>, n>& parts) {
    for (const auto& part : parts) show_part(part);
}

// By kind, and the newest first in each.
void show_handlers(const CDisplayObject* widget, const CLowerScreenMenu& menu) {
    std::printf("handlers %s", called(widget));
    for (int kind = 0; widget && kind < int(EventKind::kNone); ++kind)
        widget->m_handlers.look([&](EventKind of, uint32_t phases, const EventHandler& handler, const EventCondition* condition) {
            if (int(of) != kind) return;
            std::printf(" %d %u %d", kind, phases, condition != nullptr);
            const auto* const own = dynamic_cast<const MenuEventHandler*>(&handler);
            own && own->m_menu == &menu ? std::printf(" %x", own->m_function) : std::printf(" other");
        });
    std::printf("\n");
}

int number_of_file(const FileSlot& slot) {
    const auto* const mode = static_cast<const MainMenuMode*>(GameObject::s_modes[1]);
    return slot.m_file ? int(slot.m_file - mode->m_files) + 1 : 0;
}

void show_parts(const CLowerScreenMenu& m) {
    const auto show_all = [](const auto&... part) { (show_part(part), ...); };
    show_all(m.m_composition, m.m_top, m.m_top_info, m.m_top_title, m.m_top_left, m.m_top_right, m.m_top_ornament_left, m.m_top_ornament_right,
             m.m_amiibo_title, m.m_bottom, m.m_button_ornament, m.m_info_big, m.m_bottom_ornament_left, m.m_bottom_ornament_right,
             m.m_description_ornaments, m.m_middle, m.m_info, m.m_label, m.m_slot_label, m.m_buttons, m.m_highlight_top, m.m_highlight_bottom, m.m_slot,
             m.m_slot_number, m.m_slot_energy, m.m_slot_tanks, m.m_slot_reserve_energy, m.m_slot_reserve_special, m.m_slot_reserve_missiles, m.m_slot_icon,
             m.m_slot_metroids, m.m_slot_difficulty, m.m_slot_completion, m.m_slot_time, m.m_slot_new_game, m.m_slot_federation, m.m_slot_weave,
             m.m_huge_middle, m.m_huge_bottom, m.m_controls, m.m_fade, m.m_samus_icon, m.m_circle, m.m_background_logo, m.m_intro, m.m_intro_text,
             m.m_text_indicator, m.m_intro_indicator, m.m_picture_left, m.m_picture_right, m.m_picture_center, m.m_transition_left, m.m_transition_right,
             m.m_transition_center, m.m_top_gallery, m.m_images, m.m_incomplete_images, m.m_complete_images, m.m_unlock, m.m_unlock_bars, m.m_unlock_flare,
             m.m_bars_right, m.m_bars_left, m.m_top_text, m.m_top_fade, m.m_logo, m.m_logo_flare, m.m_logo_copyright, m.m_gallery, m.m_gallery_text,
             m.m_gallery_extra_text, m.m_pop_up, m.m_pop_up_message,
             m.m_amiibo_reader);
    for (const MenuButton* const b : {&m.m_help_left, &m.m_help_right, &m.m_back, &m.m_accept, &m.m_copy, &m.m_erase, &m.m_up, &m.m_down, &m.m_gallery_left,
                                      &m.m_gallery_right, &m.m_pop_up_accept}) {
        std::printf("button %x %s %s %s", b->m_is_on | b->m_is_pressed << 8, called(b->m_base), called(b->m_icon), called(b->m_icon_b));
        show(b->m_seconds_left);
        for (const Color& color : b->m_from) show(color);
        for (const Color* const three : {b->m_colors.m_first, b->m_colors.m_second, b->m_colors.m_third})
            for (int i = 0; i < 3; ++i) show(three[i]);
        std::printf("\n");
        std::printf("shape");
        if (!b->m_base->m_touch_shape) std::printf(" none");
        else
            for (const Vector3& corner : b->m_base->m_touch_shape->m_points)
                for (const float x : {corner.x, corner.y, corner.z}) show(x);
        std::printf("\n");
    }
    for (const BigMenuButton& b : m.m_big_buttons) {
        std::printf("big %d %s %s %s", b.m_badge_is_on, called(b.m_base), called(b.m_badge), called(b.m_label));
        for (const float x : {b.m_badge_at.x, b.m_badge_at.y, b.m_fading}) show(x);
        for (const Color& color : b.m_from) show(color);
        for (int i = 0; i < 10; ++i) show(b.m_colors[i]);
        std::printf(" %s %s\n", b.m_selected_picture, b.m_normal_picture);
    }
    for (const GalleryQuarter& q : m.m_quarters) {
        show_all(q.m_lock, q.m_padlock, q.m_inner_circle, q.m_outer_circle, q.m_flash, q.m_lines_a, q.m_line_a, q.m_lines_b, q.m_line_b, q.m_flare, q.m_image,
                 q.m_frame);
        std::printf("quarter");
        show(q.mF4);
        std::printf("\n");
    }
    for (const FileSlot& s : m.m_slots) {
        std::printf("slot %s %s", called(s.m_container), called(s.m_background));
        show(s.m_fading);
        for (const Color& color : s.m_from) show(color);
        for (int i = 0; i < 11; ++i) show(s.m_colors[i]);
        std::printf(" %s %s", s.m_selected_picture, s.m_normal_picture);
        for (const uint32_t x : s.m94) std::printf(" %08x", x);
        std::printf(" %d '%s'", number_of_file(s), s.m80.c_str());
        for (const String& text : s.mBC) std::printf(" '%s'", text.c_str());
        std::printf("\n");
        show_all(s.m_number, s.m_energy, s.m_tanks, s.m_reserve_energy, s.m_reserve_special, s.m_reserve_missiles, s.m_icon, s.m_metroids, s.m_difficulty,
                 s.m_completion, s.m_time, s.m_new_game, s.m_federation, s.m_weave);
    }
    for (const MenuMessage& x : m.m_messages)
        std::printf("message %d %d %d %d '%s'\n", x.m_keeps_circle_coming, x.m_keeps_circle_going, x.m_next_state, x.m1C, x.m_text.c_str());
    for (const MenuState& s : m.m_states) {
        std::printf("state %x %x %x %x %x %x %x", s.m_enter, s.m_leave, s.m_step, s.m_change_a, s.m_change_b, s.m_back, s.m_accept);
        for (const MenuFunction row : s.m_row) std::printf(" %x", row);
        std::printf("\n");
    }
    for (const MenuButton* const b : {&m.m_help_left, &m.m_help_right, &m.m_back, &m.m_accept, &m.m_copy, &m.m_erase, &m.m_up, &m.m_down, &m.m_gallery_left,
                                      &m.m_gallery_right, &m.m_pop_up_accept})
        show_handlers(b->m_base, m);
    for (const BigMenuButton& b : m.m_big_buttons) show_handlers(b.m_base, m);
    for (const FileSlot& s : m.m_slots) show_handlers(s.m_background, m);
    show_handlers(m.m_intro_text.get(), m);
    show_handlers(m.m_info_big.get(), m);
    std::printf("focus list");
    for (const FocusNode* node = g_menus->m_focus_list.m_first; node; node = node->m_next) std::printf(" %s", called(node->m_widget));
    std::printf("\n");
}

void show_entered(const MainMenuMode& mode) {
    const ScenarioRequest& r = g_game->m_request;
    std::printf("request [%d, %d, %d, %d, %d, %d] ['%s', '%s', '%s', '%s', '%s', '%s']\n", r.m_asked, r.m_fade_in, r.m59, r.m5A, r.m70, r.m71, r.m_level.c_str(),
                r.m_scenario.c_str(), r.m_start_point.c_str(), r.m_player_name.c_str(), r.m_camera.c_str(), r.m5C.c_str());
    const ScreenFade& fade = g_game->m_first_fade;
    std::printf("fade %d", fade.m_fade_in_waits);
    for (const float x : {fade.m_color[0], fade.m_color[1], fade.m_color[2], fade.m_alpha, fade.m_seconds, fade.m_delay, fade.m_waited})
        std::printf(" %08x", std::bit_cast<uint32_t>(x));
    std::printf("\nmode %x %x %x %d husks [%d, %d]\n", unsigned(mode.m_last_pictures[0]), unsigned(mode.m_last_pictures[1]), unsigned(mode.m_last_pictures[2]), mode.m_files_are_read, g_husks[0].m3C,
                g_husks[1].m3C);
}

// The boards of the game object that the start of a game empties and fills, in the order of BEGUN_BOARDS.
Blackboard* const* begun_boards() {
    static Blackboard* all[5];
    all[0] = &g_game->m_profile_board, all[1] = &g_game->m_board, all[2] = &g_game->m_checkpoint_board, all[3] = &g_game->m_saved_board, all[4] = &g_game->m628;
    return all;
}

// Something in each board, a time played, and the mode the game is in: none, the title or INGAME.
void fill_boards_and_mode(int which, MainMenuMode& title) {
    static GameMode* const in_game = new IngameMode;
    g_game->m_board.lock(false);
    for (int i = 0; i < 5; ++i) begun_boards()[i]->set(StringId("OLD").hash(), StringId("Left"), int32_t(i));
    g_game->m_time_played = 12;
    g_game->m_profile = String("before");
    g_game->m_mode = which == 0 ? nullptr : which == 1 ? static_cast<GameMode*>(&title) : in_game;
    g_game->m_mode_is_asked_for = g_game->m_request.m_asked = false;
    g_game->m_mode_asked_for = String("");
}

// The files of one save, in memory.
struct OneSave : file::Storage {
    std::map<std::string, std::vector<uint8_t>> held;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const auto it = held.find(path);
        return it == held.end() ? file::Status::NotFound : (*out = it->second, file::Status::Ok);
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        const auto it = held.find(path);
        return it == held.end() ? file::Status::NotFound : (*out = it->second.size(), file::Status::Ok);
    }
    file::Status write(const std::string& path, const uint8_t* data, size_t size) override { return held[path].assign(data, data + size), file::Status::Ok; }
    file::Status move(const std::string& folder, const std::string& to) override {
        decltype(held) moved;
        for (auto& [path, bytes] : held) moved[path.starts_with(folder + "/") ? to + path.substr(folder.size()) : path] = std::move(bytes);
        return held = std::move(moved), file::Status::Ok;
    }
};

// A save with what file_is_read has.
void put_save(const std::string& profile, size_t first_tank, OneSave& save) {
    for (int i = 0; i < 5; ++i) begun_boards()[i]->clear();
    g_game->m_board.lock(false);
    const uint32_t game = StringId("GAME").hash(), settings = StringId("SETTINGS").hash();
    g_game->m_profile_board.set(game, StringId("Won"), int32_t{5});
    g_game->m_profile_board.set(settings, StringId("Difficulty"), int32_t{1});
    size_t number = 0;
    for (const char* const tank : {"LIFE", "SPECIAL_ENERGY", "MISSILE"})
        for (const char* const has : {"_ACTIVE", "_FULL"})
            if (number++ >= first_tank) g_game->m_profile_board.set(settings, StringId((std::string("ITEM_RESERVE_TANK_") + tank + has).c_str()), true);
    g_game->m_saved_board.set(game, StringId("Left"), int32_t{7});
    saving().keep_in(&save);
    Blackboard* const boards[] = {&g_game->m_profile_board, &g_game->m_saved_board};
    saving().ask(String(profile.c_str()), boards, {});
    saving().finish(), saving().tell();
}

// While a file may be copied, each of the three has a save.
const OneSave& three_saves() {
    static const OneSave made = [] {
        OneSave one, three;
        Blackboard settings, save;
        settings.set_file(String("pkprfl"), String(".bmssv")), save.set_file(String("common"), String(".bmssv"));
        settings.set(StringId("SETTINGS").hash(), StringId("Difficulty"), int32_t{1});
        save.set(StringId("PLAYER").hash(), StringId("LevelID"), String("any"));
        Blackboard* const boards[] = {&settings, &save};
        saving().keep_in(&one);
        saving().ask(String("profile0"), boards, {});
        saving().finish(), saving().tell();
        saving().keep_in(nullptr);
        for (const auto& [path, bytes] : one.held)
            for (const char* const profile : {"profile0", "profile1", "profile2"}) three.held[profile + path.substr(8)] = bytes;
        return three;
    }();
    return made;
}

void show_boards(int count);

void show_game() {
    const ScenarioRequest& r = g_game->m_request;
    std::printf("mode %d '%s' request [%d, %d, %d, %d, %d, %d] ['%s', '%s', '%s', '%s', '%s', '%s']\n", g_game->m_mode_is_asked_for, g_game->m_mode_asked_for.c_str(), r.m_asked, r.m_fade_in,
                r.m59, r.m5A, r.m70, r.m71, r.m_level.c_str(), r.m_scenario.c_str(), r.m_start_point.c_str(), r.m_player_name.c_str(), r.m_camera.c_str(), r.m5C.c_str());
    std::printf("profile %s played %08x\n", g_game->m_profile.c_str(), std::bit_cast<uint32_t>(g_game->m_time_played));
    show_boards(5);
}

void show_boards(int count) {
    for (int i = 0; i < count; ++i)
        for (const char* const name : {"OLD", "GAME", "SETTINGS"}) {
            const uint32_t id = StringId(name).hash();
            if (!begun_boards()[i]->has_section(id)) continue;
            const Section& section = begun_boards()[i]->section(id);
            std::printf("board %d %s %d", i, name, section.changed);
            for (const auto& entry : section.values.entries()) std::printf(" %08x%c", entry.id, entry.kind);
            MemoryStream values;
            values.write(section.values.values());
            values.move_to(0);
            std::printf(" ");
            for (uint8_t byte; values.has_more() && values.read(&byte, 1);) std::printf("%02x", byte);
            std::printf("\n");
        }
}

// What the menu keeps for its steps, in the order of STEP_WORDS, STEP_BYTES and CHANGED_PARTS.
void show_kept(CLowerScreenMenu& m) {
    const auto f = [](float x) { return std::bit_cast<int32_t>(x); };
    int32_t slot = 0, big = 0;
    for (int32_t i = 0; i < 4; ++i) {
        if (i < 3 && m.m_chosen_slot == &m.m_slots[uint32_t(i)]) slot = i + 1;
        if (m.m_chosen_big_button == &m.m_big_buttons[size_t(i)]) big = i + 1;
    }
    for (const int32_t x : {m.m_came_from, m.m_state, m.m_state_before, m.m_next_state, f(m.m_change_seconds), m.m_change_wait, m.m_kept_input, slot,
                            f(m.m_state_seconds), f(m.m_lines_alpha), f(m.m_lines_width), big, m.m_page, m.m_page_part, m.m_gallery_part, m.m_image, m.m_image_before, m.m_image_count, m.mF84, m.mF88, f(m.m_letters_typed),
                            f(m.m_indicator_seconds), m.m_message, m.mFA4, m.mFA8, f(m.m_reader_seconds), m.mFC4, f(m.mFC8), f(m.m_animation_seconds)})
        std::printf(" %x", unsigned(x));
    std::printf(" ");
    for (const bool x : {m.m_is_changing, m.m145, m.m_is_leaving, m.m155, m.m157, m.m_gallery_is_busy, m.m159, m.m_state_flag, m.m_goes_to_image, m.m_begins_new_game, m.mF9D, m.mFAC, m.mFAD, m.mFAE,
                         m.m_reader_starts, m.m_reader_ends, m.m_reader_stops, m.m_is_program_start, m.mFC1, m.mFC2})
        std::printf("%d", x);
    for (const CDisplayObject* const part : {static_cast<CDisplayObject*>(m.m_middle.get()), static_cast<CDisplayObject*>(m.m_label.get()),
                                             static_cast<CDisplayObject*>(m.m_fade.get()), m.m_circle.get(), m.m_background_logo.get(),
                                             static_cast<CDisplayObject*>(m.m_top_fade.get())})
        std::printf(" %08x/%08x/%d", unsigned(f(part->m_own.m_angle)), unsigned(f(part->m_own.m_color.a)), part->m_own.m_enabled);
}

// What a file's button shows, by the parts from +0xF8 on, and the flags of its summary.
void show_files(CLowerScreenMenu& m, const MainMenuMode& mode) {
    const auto show_one = [](const auto& part) {
        const CDisplayObject& w = *part.get();
        std::printf("%d", w.m_own.m_enabled);
        if (const auto* const sprite = dynamic_cast<const CSprite*>(&w)) std::printf(" '%s'", sprite->m_picture_name.c_str());
        if (const auto* const label = dynamic_cast<const CLabel*>(&w)) show(label->m_given);
        std::printf("\n");
    };
    for (uint32_t i = 0; i < 3; ++i) {
        const FileSlot& s = m.m_slots[i];
        std::printf("file %d %d", number_of_file(s), s.m_number.get()->m_parent->m_own.m_enabled);
        for (const uint32_t x : s.m94) std::printf(" %u", x);
        std::printf(" '%s' '%s' '%s' '%s'", s.m80.c_str(), s.mBC[0].c_str(), s.mBC[1].c_str(), s.mBC[2].c_str());
        const FileSummary& f = mode.m_files[i];
        std::printf(" %d%d%d%d%d %u\n", f.m_is_there, f.m_is_completed, f.m_metroid_2_unlocked, f.m_concept_art_unlocked, f.m_music_unlocked, uint32_t(f.m_difficulty));
        show_one(s.m_number), show_one(s.m_energy);
        for (const auto& tank : s.m_tanks) show_one(tank);
        const auto show_all = [&](const auto&... part) { (show_one(part), ...); };
        show_all(s.m_reserve_energy, s.m_reserve_special, s.m_reserve_missiles, s.m_icon, s.m_metroids, s.m_difficulty, s.m_completion, s.m_time, s.m_new_game,
                 s.m_federation, s.m_weave);
    }
}

MenuButton CLowerScreenMenu::* const kScreenButtons[] = {&CLowerScreenMenu::m_back, &CLowerScreenMenu::m_accept, &CLowerScreenMenu::m_copy,
                                                             &CLowerScreenMenu::m_erase};

// See screen() in menu_scripts.py.
void put_screen(CLowerScreenMenu& m, const std::vector<std::string>& part) {
    const auto whole = [&](size_t i) { return std::stoi(part[i]); };
    const auto number = [&](size_t i) { return std::stof(part[i]); };
    const auto made_up = [](float step, size_t n) { return Color{step * float(n), step * float(n + 1), step * float(n + 2), step * float(n + 3)}; };
    m.m_state = whole(1), m.m_state_before = whole(2), m.m_next_state = whole(3);
    m.m_is_changing = whole(4) != 0, m.m_is_leaving = whole(5) != 0, m.m145 = whole(6) != 0;
    m.m_change_wait = whole(7), m.m_change_seconds = number(8), m.m_kept_input = 0;
    m.m_chosen_slot = whole(9) >= 0 ? &m.m_slots[uint32_t(whole(9))] : nullptr;
    m.m_state_seconds = number(10), m.m_state_flag = whole(11) != 0, m.m_lines_alpha = number(12), m.m_lines_width = number(13);
    for (uint32_t i = 0; i < 3; ++i) {
        m.m_slots[i].m_fading = number(14);
        for (size_t n = 0; n < 4; ++n) m.m_slots[i].m_from[n] = made_up(0.0625f, 4 * n + i);
    }
    for (size_t i = 0; i < 4; ++i) {
        MenuButton& button = m.*kScreenButtons[i];
        button.m_is_on = whole(15) != 0, button.m_is_pressed = whole(16) != 0, button.m_seconds_left = number(17);
        for (size_t n = 0; n < 6; ++n) button.m_from[n] = made_up(0.03125f, 4 * n + i);
    }
    if (part.size() > 18 && !part[18].empty()) m.m154 = uint8_t(whole(18));
}

void show_placed(const CDisplayObject* w) {
    const Placement& own = w->m_own;
    print("%s %d %d %d", called(w), own.m_enabled, int(own.m_across), int(own.m_down));
    for (const float x : {own.m_position.x, own.m_position.y, own.m_size.x, own.m_size.y}) show(x);
    show(own.m_color);
    print("\n");
}

// See seen() and opened() in menu_scripts.py.
void put_seen(CLowerScreenMenu& m, FileSummary& f, const std::vector<std::string>& part) {
    bool* const flags[] = {&f.m_credits_seen, &f.m_hard_seen, &f.m_fusion_seen, &f.m_fusion_unlocked, &f.m_amiibo_unlocked, &f.m_amiibo_seen};
    for (size_t i = 0; i < std::size(flags); ++i) *flags[i] = part[2][i] == '1';
    for (size_t i = 0; i < 11; ++i) f.m_quarters_won[i] = int8_t(part[3][i] - '0'), f.m_quarters_seen[i] = int8_t(part[4][i] - '0');
    m.m157 = part[5] == "1";
}

void show_opened(const CLowerScreenMenu& m) {
    std::printf("opened %d %d ", m.m157, m.m_message);
    for (const BigMenuButton& b : m.m_big_buttons) std::printf("%d", b.m_badge_is_on);
    std::printf("\n");
    const auto show_one = [](const auto& part) {
        const CDisplayObject& w = *part.get();
        std::printf("%d", w.m_own.m_enabled);
        if (const auto* const sprite = dynamic_cast<const CSprite*>(&w)) std::printf(" '%s'", sprite->m_picture_name.c_str());
        if (const auto* const label = dynamic_cast<const CLabel*>(&w)) show(label->m_given);
        std::printf("\n");
    };
    const auto show_all = [&](const auto&... part) { (show_one(part), ...); };
    show_all(m.m_slot_number, m.m_slot_energy);
    for (const auto& tank : m.m_slot_tanks) show_one(tank);
    show_all(m.m_slot_reserve_energy, m.m_slot_reserve_special, m.m_slot_reserve_missiles, m.m_slot_icon, m.m_slot_metroids, m.m_slot_difficulty, m.m_slot_completion,
             m.m_slot_time, m.m_slot_new_game, m.m_slot_federation, m.m_slot_weave);
    show_placed(m.m_middle.get()), show_placed(m.m_fade.get()), show_placed(m.m_circle.get()), show_placed(m.m_background_logo.get());
}

// See popped() in menu_scripts.py.
void show_pop_up(const CLowerScreenMenu& m) {
    for (const CDisplayObject* const part : std::initializer_list<const CDisplayObject*>{m.m_top.get(), m.m_bottom.get(), m.m_middle.get(), m.m_fade.get(), m.m_samus_icon.get(), m.m_highlight_top.get(),
                                                                                         m.m_highlight_bottom.get(), m.m_circle.get(), m.m_pop_up.get(), m.m_pop_up_message.get()})
        show_placed(part);
    std::printf("says"), show(m.m_pop_up_message.get()->m_given), std::printf("\n");
    std::printf("button %x", m.m_pop_up_accept.m_is_on | m.m_pop_up_accept.m_is_pressed << 8);
    show(m.m_pop_up_accept.m_seconds_left);
    for (const Color& color : m.m_pop_up_accept.m_from) show(color);
    std::printf("\n");
}

// See to_big() and big_shown() in menu_scripts.py.
void put_big_button(CLowerScreenMenu& m, const std::vector<std::string>& part) {
    const auto whole = [&](size_t i) { return std::stoi(part[i]); };
    m.m_state = whole(1);
    for (size_t i = 0; i < 4; ++i) {
        BigMenuButton& button = m.m_big_buttons[i];
        button.m_fading = std::stof(part[9]);
        for (size_t n = 0; n < 2; ++n) button.m_from[n] = {0.0625f * float(4 * n + i), 0.0625f * float(4 * n + i + 1), 0.0625f * float(4 * n + i + 2), 0.0625f * float(4 * n + i + 3)};
        button.m_base->m_own.m_enabled = whole(10) >> i & 1;
        if (button.m_badge) button.m_badge->m_own.m_enabled = whole(11) >> i & 1;
    }
    m.m_chosen_big_button = whole(2) >= 0 ? &m.m_big_buttons[size_t(whole(2))] : nullptr;
    m.m_state_seconds = std::stof(part[7]), m.m_state_flag = whole(8) != 0;
    m.go_to_big_button(m.m_big_buttons[size_t(whole(3))], whole(4) != 0, whole(5) != 0, whole(6) != 0);
}

void show_big_buttons(CLowerScreenMenu& m) {
    for (const CDisplayObject* const part : std::initializer_list<const CDisplayObject*>{
             m.m_slot_label.get(), m.m_buttons.get(), m.m_highlight_top.get(), m.m_highlight_bottom.get(), m.m_slot.get(), m.m_slot_number.get(),
             m.m_slot_new_game.get(), m.m_huge_middle.get(), m.m_huge_bottom.get(), m.m_samus_icon.get()})
        show_placed(part);
    for (const BigMenuButton& b : m.m_big_buttons) {
        std::printf("big");
        show(b.m_fading);
        for (const Color& color : b.m_from) show(color);
        std::printf(" '%s'\n", b.m_base->m_picture_name.c_str());
        for (const CDisplayObject* const part : std::initializer_list<const CDisplayObject*>{b.m_base, b.m_badge, b.m_label})
            if (part) show_placed(part);
    }
}

void show_screen(CLowerScreenMenu& m) {
    const auto& one = show_placed;
    const auto all = [&](const auto&... part) { (one(part.get()), ...); };
    all(m.m_top, m.m_bottom, m.m_middle, m.m_buttons, m.m_top_fade, m.m_top_left, m.m_top_right, m.m_highlight_top, m.m_highlight_bottom, m.m_samus_icon);
    for (const auto which : kScreenButtons) {
        const MenuButton& b = m.*which;
        std::printf("button %x", b.m_is_on | b.m_is_pressed << 8);
        show(b.m_seconds_left);
        for (const Color& color : b.m_from) show(color);
        std::printf("\n");
        for (const CDisplayObject* const part : {b.m_base, b.m_icon, b.m_icon_b})
            if (part) one(part);
    }
    for (const FileSlot& s : m.m_slots) {
        std::printf("slot");
        show(s.m_fading);
        std::printf(" '%s'\n", s.m_background->m_picture_name.c_str());
        one(s.m_container), one(s.m_background);
        all(s.m_number, s.m_energy);
        for (const auto& tank : s.m_tanks) all(tank);
        all(s.m_reserve_energy, s.m_reserve_special, s.m_reserve_missiles, s.m_icon, s.m_metroids, s.m_difficulty, s.m_completion, s.m_time, s.m_new_game,
            s.m_federation, s.m_weave);
    }
}

void show_story(CLowerScreenMenu& m) {
    const auto all = [&](const auto&... part) { (show_placed(part.get()), ...); };
    all(m.m_top, m.m_bottom, m.m_middle, m.m_fade, m.m_circle, m.m_background_logo, m.m_intro, m.m_intro_text, m.m_text_indicator, m.m_intro_indicator,
        m.m_picture_left, m.m_picture_right, m.m_picture_center, m.m_top_gallery, m.m_complete_images, m.m_top_fade);
    std::printf("letters %d of %d, eyes %d %d %d\n", m.m_intro_text.get()->m_glyphs_shown, m.m_intro_text.get()->m_glyphs, m.m_picture_left.get()->m_shown_to,
                m.m_picture_right.get()->m_shown_to, m.m_picture_center.get()->m_shown_to);
}

// By the function that the original has for it.
void give(CLowerScreenMenu& m, uint32_t function, WidgetEvent& event) {
    switch (function) {
        case 0x4C8994: m.end_change(); break;
        case 0x4AC7A0: m.on_activated(event); break;
        case 0x4E4028: m.on_cancel(event); break;
        case 0x4E42A8: m.on_r_button(event); break;
        case 0x4E41D4: m.on_l_button(event); break;
        case 0x4CBF08: m.on_go_left(event); break;
        case 0x4D17EC: m.on_go_right(event); break;
        case 0x4C7E40: m.on_go_up(event); break;
        case 0x4CB684: m.on_go_down(event); break;
        default: MenuEventHandler(m, MenuFunction(function)).handle(event);
    }
}

// See press() and gallery() in menu_scripts.py.
void show_press(CLowerScreenMenu& m, uint32_t function) {
    WidgetEvent event{ObjectRef(static_cast<CTypedObject*>(&m)), EventKind(0), nullptr, false, EventPhase::kAtWidget};
    give(m, function, event);
    std::printf("answered %d", event.m_stopped);
    show_kept(m);
    std::printf("\n");
}

void show_gallery(CLowerScreenMenu& m) {
    for (const CDisplayObject* const part : std::initializer_list<const CDisplayObject*>{m.m_top_gallery.get(), m.m_gallery.get()}) show_tree(*part, 0);
    show_placed(m.m_fade.get()), show_placed(m.m_top_fade.get());
    for (const MenuButton* const b : {&m.m_back, &m.m_gallery_left, &m.m_gallery_right}) {
        print("button %x", b->m_is_on | b->m_is_pressed << 8);
        show(b->m_seconds_left);
        for (const Color& color : b->m_from) show(color);
        print("\n");
    }
    print("eyes");
    for (const CSprite* const part : {m.m_picture_left.get(), m.m_picture_right.get(), m.m_picture_center.get(), m.m_transition_left.get(), m.m_transition_right.get(), m.m_transition_center.get()})
        print(" %d", part->m_shown_to);
    print("\n");
}

// By the function that the original has for it: see answer() in menu_scripts.py, whose arguments follow it in `given`.
void show_answer(CLowerScreenMenu& m, MainMenuMode& mode, const std::vector<int>& given) {
    const auto at = [&](size_t i, int otherwise) { return i < given.size() ? given[i] : otherwise; };
    m.m_state = given[1];
    m.m_is_changing = given[2] != 0;
    m.m_is_leaving = given[3] != 0;
    m.m_change_wait = 0;
    m.m_kept_input = given[4];
    const int big = at(5, -1), slot = at(6, -1);
    m.m_chosen_big_button = big >= 0 ? &m.m_big_buttons[size_t(big)] : nullptr;
    m.m_chosen_slot = slot >= 0 ? &m.m_slots[uint32_t(slot)] : nullptr;
    for (size_t i = 0; i < 4; ++i) m.m_big_buttons[i].m_base->m_own.m_enabled = at(7, 15) >> i & 1;
    m.m154 = uint8_t(at(8, 0));
    m.m_gallery_is_busy = at(9, 0) != 0;
    m.m_copy.m_is_on = m.m_erase.m_is_on = at(10, 0) != 0;
    for (uint32_t i = 0; i < 3; ++i) {
        m.m_slots[i].m_file = &mode.m_files[i];
        mode.m_files[i].m_is_there = at(11, 0) >> i & 1;
    }
    const int touched = at(12, -1);
    WidgetEvent event{ObjectRef(touched >= 0 ? static_cast<CTypedObject*>(m.m_slots[uint32_t(touched)].m_background) : &m), EventKind(0), nullptr, false, EventPhase::kAtWidget};
    give(m, uint32_t(given[0]), event);
    std::printf("answered %d", event.m_stopped);
    show_kept(m);
    std::printf("\n");
    for (const MenuButton* const b : {&m.m_help_left, &m.m_help_right, &m.m_copy, &m.m_erase}) {
        std::printf("button %x", b->m_is_on | b->m_is_pressed << 8);
        show(b->m_seconds_left);
        for (const Color& color : b->m_from) show(color);
        std::printf("\n");
    }
}

void show_window(const TutorialWindow& w) {
    std::printf("window %d%d%d", w.m_is_there, w.m_is_fading, w.m_fades_in);
    show(w.m_seconds);
    std::printf(" %d %d\n", int(w.m_message), int(w.m_waiting));
    show_placed(w.m_window.get());
    for (const auto& piece : w.m_pieces) show_placed(piece.get());
    show_placed(w.m_text.get());
    std::printf("text");
    show(w.m_text.get()->m_text);
    std::printf("\n");
}

CIngameMenu& ingame_menu(const ObjectRef& kept) { return *static_cast<CIngameMenu*>(kept.get()); }

std::span<Effect* const> effects_of(const CDisplayObject& w) { return {w.m_effects, std::min(w.m_effect_count, 3u)}; }

void say_harm(const CHUD& hud) {
    std::printf("harm %u %u %d %d", unsigned(hud.m_harm), unsigned(hud.m_next_harm), hud.m_steps_harm, hud.m_harm_goes_on);
    show(hud.m_hit_seconds), show(hud.m_hit_goes_on);
    std::printf("\n");
}

void show_ingame_part(const std::string& path) {
    const CDisplayObject* const w = g_menus->m_root->find(String(("IngameMenuRoot.IngameMenuComposition." + path).c_str()));
    if (!w) return void(std::printf("no %s\n", path.c_str()));
    const Placement& at = w->m_own;
    std::printf("%s %d %d %d %d", path.c_str(), at.m_enabled, int(at.m_across), int(at.m_down), at.m_stage);
    for (const float x : {at.m_position.x, at.m_position.y, at.m_angle, at.m_size.x, at.m_size.y, at.m_color.r, at.m_color.g, at.m_color.b, at.m_color.a}) show(x);
    if (const auto* const sprite = dynamic_cast<const CSprite*>(w))
        std::printf(" '%s' %d%d%d %d", sprite->m_picture_name.c_str(), sprite->m_flipped_across, sprite->m_flipped_down, sprite->m_second_color, w->m_order);
    else if (const auto* const label = dynamic_cast<const CLabel*>(w))
        show(label->m_given), std::printf(" %d", label->m_centered);
    else if (const auto* const text = dynamic_cast<const CText*>(w))
        show(text->m_given);
    std::printf("\n");
}

// The window that asks, on the requests of message_window.py.
void show_lock(const CIngameMenu& m) {
    std::printf("lock %d%d%d%d%d %d", m.m_is_locked, m.m_stay_lit.upper, m.m_stay_lit.lower, m.m_stay_lit.side, m.m_stay_lit.map, m.m_abilities_dont_unlock);
    for (const float light : m.m_panel_light) show(light);
    std::printf("\n");
}

void show_message(const CIngameMenu& menu) {
    show_ingame_part("LowerComposition.LowerInfoComposition.DNAFlare");
    for (const char* const part : {"", ".USMComposition"}) show_ingame_part(std::string("USSEF") + part);
    for (const char* const part : {"TL", "TR", "BL", "BR", "T", "B", "L", "R", "M", "ABase", "AIconA", "AIconB", "BBase", "BIconA", "BIconB", "LH", "LM"})
        show_ingame_part(std::string("USSEF.USMComposition.USM") + part);
    const MessageWindow& m = menu.m_message;
    std::printf("kind %d %d", int(m.m_kind), m.m_part), show(m.m_there_seconds), std::printf(" %d", g_game->m_menu_fades_sound);
    String checkpoint("");
    g_game->m_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &checkpoint);
    std::printf(" '%s'", checkpoint.c_str());
    String setup("");                                // which the room of the Scan Pulse has, and that it is kept
    const SubAreaState* const room = g_sub_areas ? g_sub_areas->find(StringId("collision_camera_011")) : nullptr;
    const bool is_kept = room && g_game->m_board.get(section_of_level(), room->m_area->m_setup_key, &setup) && StringId(setup.c_str()) == room->m_setup;
    std::printf(!room || room->m_setup == StringId("Default") ? " ''\n" : " '%s %s %d 0'\n", "collision_camera_011", room ? room->m_setup.c_str() : "", is_kept);
    std::printf("message %d%d%d", m.m_is_open, m.m_is_moving, m.m_comes);
    show(m.m_seconds);
    std::printf(" %x %d %d '%s' '%s'\n", m.m_said_yes | m.m_said_no << 8, menu.m_kept_input, g_menus->m_pauses_game, m.m_yes_function.c_str(), m.m_no_function.c_str());
    show_lock(menu);
    for (const MenuButton* const button : {&m.m_yes, &m.m_no}) {
        std::printf("button %x", button->m_is_on | button->m_is_pressed << 8);
        show(button->m_seconds_left);
        std::printf("\n");
    }
}

void show_ingame_kept(const CIngameMenu& m) {
    std::printf("menu %d %d %d %d %d %d%d%d%d%d", m.m_state, m.m_state_before, m.m_next_state, m.m_change_wait, m.m_kept_input, m.m_is_changing, m.m_goes_by_a, m.m_is_leaving,
                m.m_waits_longer, m.m_accepted);
    for (const float x : {m.m_change_seconds, m.m_state_seconds, m.m_lines_alpha, m.m_lines_width}) show(x);
    const auto small = m.m_chosen - m.m_pause_buttons.data();
    const bool is_small = small >= 0 && small < std::ssize(m.m_pause_buttons);
    const auto item = m.m_chosen - m.m_items.data(), ability = m.m_chosen - m.m_ability_buttons.data();
    std::printf(" %d %d\n", !m.m_chosen ? -1 : is_small ? int(small) + 4 : item >= 0 && item < std::ssize(m.m_items) ? int(item) + 9 : ability >= 0 && ability < std::ssize(m.m_ability_buttons) ? int(ability) + 28 : m.m_chosen >= m.m_areas.data() && m.m_chosen < m.m_areas.data() + m.m_areas.size() ? int(m.m_chosen - m.m_areas.data()) + 32 : int(m.m_chosen - m.m_big_buttons.data()), g_menus->m_focus.get() == &m);
    for (const MenuButton* const hint : {&m.m_back, &m.m_accept}) {
        std::printf("hint %x", hint->m_is_on | hint->m_is_pressed << 8);
        show(hint->m_seconds_left);
        std::printf("\n");
    }
}

// The map of the world and the legend, on the requests of world_map_page.py.
struct WorldRequests {
    static constexpr const char* kSigns[] = {"Samus2020_Small", "item_energytank", "item_missiletank", "item_supermissiletank", "item_powerbombtank", "item_senergytank", "itemsphere", "itemenabled",
        "itemdisabled", "energyrecharge", "ammorecharge", "savestation", "teleporter", "teleporteroff", "systemmechdna", "systemmechdnaoff", "spenergybestowalstatue", "spenergycloud", "item_ship",
        "doorpowerright", "doorclosedright", "doorchargeright", "doormissileright", "doorsupermissileright", "doorpowerbombright", "doorwaveright", "doorspazerright", "doorplasmaright", "husk", "Metroid_A",
        "Metroid_B"};
    static void know(const std::vector<std::string>& part) {
        static Minimap& map = *new Minimap;          // for as long as the probe runs
        if (map.m_maps.empty())
            for (size_t i = 0; i < kWorldMapAreas.size(); ++i) {
                MinimapData data;
                data.m_levels[0] = StringId(kWorldMapAreas[i].m_name);
                MinimapScenario& its = map.m_maps.emplace_back(std::move(data));
                for (size_t j = 0; j < MinimapScenario::kPins; ++j) its.m_pin_kinds[j] = j < i ? 0x80 : 0;
            }
        g_minimap = &map;
        for (const WorldMapArea& area : kWorldMapAreas) g_game->m_board.set(StringId(area.m_levels).hash(), StringId((std::string(area.m_name) + "_discovered").c_str()), false);
        g_game->m_board.set(StringId("s000_surface").hash(), StringId("s110_surfaceb_discovered"), false);
        for (size_t i = 2; i < part.size(); ++i) {
            if (part[i] == "s110_surfaceb") g_game->m_board.set(StringId("s000_surface").hash(), StringId("s110_surfaceb_discovered"), true);
            for (const WorldMapArea& area : kWorldMapAreas)
                if (part[i] == area.m_name) keep_as_known(StringId(area.m_levels), StringId(area.m_name));
        }
        for (size_t i = 0; i < kWorldMapAreas.size(); ++i) g_game->m_board.set(StringId("GAME").hash(), StringId((std::string(kWorldMapAreas[i].m_name) + "_PROGRESS").c_str()), int32_t(i) + 3);
        g_game->m_scenario = StringId(part[1].c_str());
        map.m_shown = map.find(g_game->m_scenario);
    }
    static void show_ways(CIngameMenu& m) {
        for (size_t i = 0; i < m.m_areas.size(); ++i) {
            if (!is_known(kWorldMapAreas[i])) continue;
            std::string said = "from " + std::to_string(i);   // after its sounds
            for (const CIngameMenu::KeptInput way : {CIngameMenu::kKeptUp, CIngameMenu::kKeptDown, CIngameMenu::kKeptLeft, CIngameMenu::kKeptRight}) {
                WidgetEvent event{ObjectRef(), EventKind::kEntered, nullptr, false, EventPhase::kAtWidget};
                m.m_area = &m.m_areas[i];
                m.areas().go_to(m.m_areas[i], true, false, false);
                way == CIngameMenu::kKeptUp ? m.on_go_up(event) : way == CIngameMenu::kKeptDown ? m.on_go_down(event) : way == CIngameMenu::kKeptLeft ? m.on_go_left(event) : m.on_go_right(event);
                said += " " + std::to_string(m.m_chosen - m.m_areas.data());
            }
            std::printf("%s\n", said.c_str());
        }
    }
};

// The page of what she has, on the requests of status_page.py.
struct StatusRequests {
    using M = CIngameMenu;
    static void take(const std::vector<std::string>& part) {
        static CCharClassComponent settings;
        static CAbilityComponent* abilities = nullptr;
        static const AbilityKind kind{StringId("any"), StringId("any")};
        if (!abilities) {
            settings.name = StringId("ABILITY");
            abilities = new CAbilityComponent, abilities->settings = &settings;
            game_entities().m_player.get()->add(std::unique_ptr<CComponent>(abilities));
        }
        abilities->m_abilities.clear();
        if (part[1] == "1") abilities->m_abilities.push_back(std::make_unique<CAbility>(kind));   // a new one isn't locked
        g_game->m_fusion = part[2] == "1";
        const int tanks = std::stoi(part[3]);
        static constexpr const char *kKinds[] = {"LIFE", "SPECIAL_ENERGY", "MISSILE"}, *kWhat[] = {"_ACTIVE", "_FULL"};
        for (int i = 0; i < 6; ++i)
            g_game->m_board.set(StringId("GAME").hash(), StringId((std::string("ITEM_RESERVE_TANK_") + kKinds[i / 2] + kWhat[i % 2]).c_str()), (tanks >> i & 1) != 0);
        static constexpr const char* kItems[] = {"WEAPON_CHARGE_BEAM", "WEAPON_ICE_BEAM", "WEAPON_WAVE_BEAM", "WEAPON_GRAPPLE_BEAM", "WEAPON_SPAZER_BEAM", "WEAPON_PLASMA_BEAM",
                                                 "WEAPON_SUPER_MISSILE_MAX", "WEAPON_BOMB", "WEAPON_POWER_BOMB_MAX", "VARIA_SUIT", "GRAVITY_SUIT", "MORPH_BALL", "SPIDER_BALL", "SPRING_BALL",
                                                 "HIGH_JUMP_BOOTS", "SPACE_JUMP", "SCREW_ATTACK"};
        auto& items = *static_cast<CInventoryComponent*>(game_entities().m_player.get()->ways[size_t(Way::kInventory)]);
        for (size_t i = 0; i < std::size(kItems); ++i) items.set(StringId((std::string("ITEM_") + kItems[i]).c_str()), std::stof(part[4 + i]));
    }
    static void show_kept(const M& m) {
        std::printf("text %d %d", m.m_text_page, m.m_text_pages), show(m.m_text_letters), show(m.m_more_seconds), std::printf(" %d\n", m.m_typing_is_heard);
        for (const MenuButton* const hint : {&m.m_status_button, &m.m_map_left_button, &m.m_text_up, &m.m_text_down})
            std::printf("hint %x", hint->m_is_on | hint->m_is_pressed << 8), show(hint->m_seconds_left), std::printf("\n");
        std::printf("items");
        for (const BigMenuButton& item : m.m_items) std::printf(" %d", item.m_base->m_focusable), show(item.m_fading);
        std::printf("\n");
    }
    static M::KeptInput way(const std::string& name) { return name == "right" ? M::kKeptRight : name == "left" ? M::kKeptLeft : name == "up" ? M::kKeptUp : M::kKeptDown; }
    static void go(M& m, M::KeptInput way) {
        WidgetEvent event{ObjectRef(), EventKind::kEntered, nullptr, false, EventPhase::kAtWidget};
        way == M::kKeptRight ? m.on_left_stick_right(event) : way == M::kKeptLeft ? m.on_left_stick_left(event) : way == M::kKeptUp ? m.on_left_stick_up(event) : m.on_left_stick_down(event);
    }
    // With every set of things that she can have, how many of them the stick reaches all of, from the first.
    static void show_reached(M& m) {
        m.m_reaches_all = true;
        int all = 0, sets = 0;
        for (uint32_t set = 0; set < 1u << 17; ++set, ++sets) {
            uint32_t has = 0, seen = 1, bit = 0;
            for (uint32_t i = 0; i < 19; ++i) {
                const bool there = i == 0 || i == 7 || (set >> bit++ & 1);   // the Power Beam and the missiles
                m.m_items[i].m_base->m_focusable = there;
                has |= uint32_t(there) << i;
            }
            std::vector<uint32_t> open{0};
            while (!open.empty()) {
                m.m_chosen = &m.m_items[open.back()];
                open.pop_back();
                for (const M::KeptInput to : {M::kKeptRight, M::kKeptLeft, M::kKeptUp, M::kKeptDown}) {
                    const BigMenuButton* const next = m.item_for(to);
                    if (!next) continue;
                    const uint32_t i = uint32_t(next - m.m_items.data());
                    if (!(seen >> i & 1)) seen |= 1u << i, open.push_back(i);
                }
            }
            all += seen == has;
        }
        m.m_reaches_all = false;
        std::printf("reached all with %d of %d sets\n", all, sets);
    }
    static void show_abilities(const M& m) {
        std::printf("abilities %x", m.m_map_right_button.m_is_on | m.m_map_right_button.m_is_pressed << 8), show(m.m_map_right_button.m_seconds_left);
        for (const BigMenuButton& ability : m.m_ability_buttons) std::printf(" %d", ability.m_base->m_focusable), show(ability.m_fading);
        std::printf(" %d\n", m.m_ability && m.m_ability >= m.m_ability_buttons.data() ? int(m.m_ability - m.m_ability_buttons.data()) : -1);
    }
    static void show_all_ways(M& m) {
        const auto tell = std::exchange(on_menu_call, nullptr);
        const auto report = std::exchange(script::on_report, nullptr);
        for (BigMenuButton& item : m.m_items) {
            if (!item.m_base->m_focusable) continue;
            std::printf("from %d", int(&item - m.m_items.data()));
            for (const M::KeptInput to : {M::kKeptRight, M::kKeptLeft, M::kKeptUp, M::kKeptDown}) {
                m.items().go_to_item(item, true);
                go(m, to);
                std::printf(" %d", int(m.m_chosen - m.m_items.data()));
            }
            std::printf("\n");
        }
        on_menu_call = tell;
        script::on_report = report;
    }
};

void press_ingame(CIngameMenu& menu, const std::string& button) {
    static const std::map<std::string, void (CDisplayObject::*)(WidgetEvent&)> buttons{
        {"a", &CDisplayObject::on_activated}, {"b", &CDisplayObject::on_cancel}, {"start", &CDisplayObject::on_start_button}, {"r", &CDisplayObject::on_r_button},
        {"l", &CDisplayObject::on_l_button}, {"left", &CDisplayObject::on_go_left}, {"right", &CDisplayObject::on_go_right}, {"up", &CDisplayObject::on_go_up},
        {"down", &CDisplayObject::on_go_down}};
    WidgetEvent event{ObjectRef(), EventKind::kEntered, nullptr, false, EventPhase::kAtWidget};
    g_game->m_mode_is_asked_for = g_game->m_first_fade.m_rectangle->m_is_fading = false;   // nothing steps the fade here
    (menu.*buttons.at(button))(event);
    if (g_game->m_mode_is_asked_for) std::printf("mode %s\n", g_game->m_mode_asked_for.c_str());
    std::printf("stopped %d\n", event.m_stopped);
    show_ingame_kept(menu);
}

void step_ingame(CIngameMenu& m, const std::vector<std::string>& paths, int count) {
    while (count-- > 0) {
        ScreenFade& fade = g_game->m_first_fade;
        fade.m_is_out = false;
        auto& playing = *static_cast<IngameMode*>(g_game->find_mode(String("INGAME")));
        playing.m_end = 6;
        g_game->m_request.m59 = g_game->m_mode_is_asked_for = false;
        m.step(0.0625f);
        if (g_game->m_request.m59) std::printf("goes on\n");         // which ends her end as well
        else if (!playing.m_end) std::printf("end is over\n");
        if (g_game->m_mode_is_asked_for) std::printf("mode %s\n", g_game->m_mode_asked_for.c_str());
        if (fade.m_is_out) {
            const FadeColor& to = fade.m_rectangle->m_to;
            std::printf("fades out");
            for (const float x : {fade.m_rectangle->m_length, to.r, to.g, to.b}) show(x);
            std::printf("\n");
        }
        // Of pause_menu.py: which of the boards the one of now was made from.
        if (String from(""); g_game->m_board.get(StringId("probe").hash(), StringId("from"), &from) && !(from == "")) {
            std::printf("restart from the %s\n", from.c_str());
            g_game->m_board.set(StringId("probe").hash(), StringId("from"), String(""));
            g_game->m_checkpoint_board.set(StringId("probe").hash(), StringId("from"), String("checkpoint"));
        }
        show_ingame_kept(m);
        for (const std::string& path : paths) show_ingame_part(path);
    }
}

// The HUD, on the requests of hud.py.
CADNScannerUserComponent& hers_for_dna() {
    static auto* const its = new CADNScannerUserComponent;   // the player's, who keeps it
    return *its;
}

struct PlayersLife : CPlayerLifeComponent {
    CEntity player;
} * players_life = nullptr;

CHUD& hud_of(CIngameMenu& menu) { return static_cast<CHUD&>(*menu.m_composition.get()); }

void take_players_life(float energy, float most, bool there) {
    if (!players_life) {
        static CCharClassComponent settings;
        settings.name = StringId("ADNSCANNERUSER");
        hers_for_dna().settings = &settings;
        players_life = new PlayersLife;
        players_life->entity = &players_life->player;   // a cutscene ends her flashing
        players_life->player.add(std::unique_ptr<CComponent>(&hers_for_dna()));
    }
    players_life->m_life = energy, players_life->m_most = most;
    players_life->player.ways[size_t(Way::kLife)] = there ? players_life : nullptr;
    game_entities().m_player = EntityHandle(&players_life->player);
}

void take_aeion(float amount, float most, float cost, bool there) {
    static CCharClassComponent settings;
    static CSpecialEnergyComponent* aeion = nullptr;
    if (!players_life) take_players_life(0, 0, false);
    if (!aeion) {
        aeion = new CSpecialEnergyComponent, aeion->settings = &settings;
        players_life->player.add(std::unique_ptr<CComponent>(aeion));
    }
    settings.name = StringId(there ? "SPECIALENERGY" : "other");
    aeion->m_amount = amount, aeion->m_most = most;
    CTunableAbilityScanningPulse::s_tunable.energy_on_activation = cost;
}

void take_guns(const std::vector<std::string>& part) {
    static CGunComponent guns;
    static CInventoryComponent items;
    static CMissileGun gun;
    if (!players_life) take_players_life(0, 0, false);
    CEntity& player = players_life->player;
    gun.m_name = StringId(part[1].c_str());
    guns.entity = &player;                           // a cutscene ends what she does with them
    guns.m_gun = nullptr, guns.m_second = &gun, guns.m_uses_first = false;
    player.ways[size_t(Way::kInventory)] = &items;
    player.ways[size_t(Way::kGun)] = part[1].empty() ? nullptr : &guns;
    static constexpr const char* kKinds[] = {"MISSILE", "SUPER_MISSILE", "POWER_BOMB"};
    for (size_t i = 0; i < 3; ++i) {
        const std::string name = std::string("ITEM_WEAPON_") + kKinds[i];
        items.set(StringId((name + "_CURRENT").c_str()), std::stof(part[2 + 2 * i]));
        items.set(StringId((name + "_MAX").c_str()), std::stof(part[3 + 2 * i]));
    }
}

CCharClassComponent abilities_class;                 // of the part that weapon_buttons.py gives her

// The guns for weapon_buttons.py: who plays, whether missiles are readied, which beams and which others she has, which of them is in use, her Power Bombs, and whether the Beam Burst is on.
void take_weapons(const std::vector<std::string>& part) {
    static CEntity samus;
    static CGunComponent guns;
    static CInventoryComponent items;
    static CSamusMovement walks;
    static CMorphBallMovement rolls;
    static constexpr const char *kBeams[] = {"PowerBeam", "IceBeam", "GrappleBeam"}, *kSeconds[] = {"Missile", "SuperMissile", "Third"};
    CEntity& player = players_life->player;
    player.ways[size_t(Way::kInventory)] = &items;
    player.ways[size_t(Way::kPlayerMovement)] = part[1] == "samus" ? static_cast<CComponent*>(&walks) : &rolls;
    samus.ways[size_t(Way::kGun)] = &guns;
    game_entities().m_first_player = EntityHandle(&samus);
    game_entities().m_second_player = EntityHandle(&samus);
    const auto is = [&](CGun& gun, const char* name, bool there) {
        const StringId item((std::string("ITEM_OF_") + name).c_str());
        gun.m_name = StringId(name), gun.m_item = item, gun.m_entity = &player;
        items.set(item, there);
    };
    guns.m_groups.resize(3), guns.m_seconds.resize(part[4].size());
    for (size_t i = 0; i < 3; ++i) {
        if (guns.m_groups[i].empty()) guns.m_groups[i].push_back(std::make_unique<CPowerBeamGun>());
        is(*guns.m_groups[i][0], kBeams[i], part[3][i] == '1');
    }
    for (size_t i = 0; i < part[4].size(); ++i) {
        if (!guns.m_seconds[i]) guns.m_seconds[i] = std::make_unique<CMissileGun>();
        is(*guns.m_seconds[i], kSeconds[i], part[4][i] == '1');
    }
    items.set(StringId("ITEM_WEAPON_POWER_BOMB_MAX"), std::stof(part[7]));
    static const AbilityKind kBurst{StringId("EnergyWave"), StringId("ITEM_NOTHING")};
    static CAbilityComponent abilities;
    struct Burst : CAbilityEnergyWave {
        explicit Burst(const AbilityKind& kind) : CAbilityEnergyWave(kind) {
            for (const uint32_t each : {kReady, kActive}) m_states.add({each, nullptr, nullptr, nullptr});
        }
        using CAbility::ask;
    };
    if (abilities.m_abilities.empty()) {
        abilities_class.name = StringId("ABILITY"), abilities.settings = &abilities_class, abilities.entity = &player;
        abilities.m_abilities.push_back(std::make_unique<Burst>(kBurst));
        player.parts.append(&abilities);
    }
    static_cast<Burst&>(*abilities.m_abilities[0]).ask(part[8] == "1" ? CAbility::kActive : CAbility::kReady);
    guns.m_gun = guns.m_groups[std::stoi(part[5])][0].get(), guns.m_second = guns.m_seconds[std::stoi(part[6])].get(), guns.m_uses_first = part[2] == "0";
}

void look_at_weapons(CIngameMenu& m) {
    const auto at = std::ranges::find_if(m.m_weapons, [&m](const BigMenuButton& each) { return &each == m.m_chosen; });
    std::printf("weapons %d %d %d %d %d", at == m.m_weapons.end() ? -1 : int(at - m.m_weapons.begin()), m.m_weapon_groups[0].m_dims, m.m_weapon_groups[1].m_dims, m.m_shows_power_bombs,
                m.m_power_bombs_rise);
    for (const float x : {m.m_weapon_groups[0].m_alpha, m.m_weapon_groups[1].m_alpha, m.m_power_bombs_light, m.m_state_seconds}) show(x);
    std::printf("\n");
    for (const char* const group : {"SamusWeapons", "MorphWeapons"}) show_ingame_part(std::string("SideComposition.") + group);
    for (int i = 1; i <= 4; ++i)
        for (const char* const its : {"Base", "Icon"}) show_ingame_part("SideComposition." + std::string(i == 3 ? "Morph" : "Samus") + "Weapons.Weapon" + std::to_string(i) + its);
}

// Her Reserve Tanks, on the requests of reserve_tanks.py.
struct TankRequests {
    static constexpr const char *kKinds[] = {"LIFE", "SPECIAL_ENERGY", "MISSILE"}, *kWhat[] = {"_ACTIVE", "_FULL"};
    static StringId key(size_t i) { return StringId((std::string("ITEM_RESERVE_TANK_") + kKinds[i / 2] + kWhat[i % 2]).c_str()); }
    static void set(size_t i, bool on) { g_game->m_board.set(StringId("GAME").hash(), key(i), on); }
    static void show(const CIngameMenu& m) {
        std::printf("tanks %d %d %d %d %d", m.m_fill_step, m.m_fills_missiles, m.m_is_in_play, g_menus->m_pauses_game_too, g_game->m_menu_fades_sound);
        for (const float to : m.m_fill_to) ::show(to);
        std::printf("\n");
        for (size_t i = 0; i < 3; ++i) {
            const TankSign& its = m.m_tank_signs[i];
            std::printf("tank %d%d%d", its.m_is_there, its.m_is_full, its.m_flashes), ::show(its.m_seconds);
            std::printf(" %d%d\n", has_tank(ReserveTank(i)), tank_is_full(ReserveTank(i)));
        }
        const CInventoryComponent& items = *items_of_player();
        const CSpecialEnergyComponent* const aeion = aeion_of_player();
        std::printf("has"), ::show(items.amount(StringId(kAmmo[0].m_has))), ::show(items.amount(StringId(kAmmo[1].m_has))), ::show(aeion ? aeion->m_amount : 0), std::printf("\n");
        for (const HudNumber* const number : {&m.m_energy, &m.m_aeion, &m.m_ammo[0], &m.m_ammo[1]}) {
            std::printf("number %d", number->m_phase);
            for (const float x : {number->m_seconds, number->m_shown, number->m_wanted, number->m_speed, number->m_most}) ::show(x);
            std::printf(" %d\n", number->m_phase ? number->m_rises : 0);
        }
        show_lock(m);
    }
    static void take(CIngameMenu& m, const std::string& what, const std::vector<std::string>& part, const std::vector<std::string>& looked) {
        if (what == "tanks") {
            CTunableReserveTanks& holds = CTunableReserveTanks::s_tunable;
            holds.life = std::stof(part[1]), holds.energy = std::stof(part[2]), holds.missiles = std::stof(part[3]), holds.super_missiles = std::stof(part[4]);
        } else if (what == "tanks_have") {
            for (size_t i = 0; i < 6; ++i) set(i, part[1 + i] == "1");
        } else if (what == "tanks_filled") {
            show_tank_filled(ReserveTank(std::stoi(part[1])));
            fill_tank(ReserveTank(std::stoi(part[1])));
            show(m);
        } else if (what == "tanks_used") {
            const auto which = ReserveTank(std::stoi(part[1]));
            if (which == ReserveTank::kMissiles) show_missile_tank_used(part[2] != "1");
            else show_tank_used(which);
            empty_tank(which);
            show(m);
        } else if (what == "tanks_begin") {
            begin_to_fill();
            show(m);
        } else {
            for (int i = std::stoi(part[1]); i > 0; --i) step_ingame(m, looked, 1), show(m);
        }
    }
};

// Its main actor is in an action that has that at its end.
void set_cutscene(bool plays, bool may_be_skipped = true, uint8_t at_its_end = 0) {
    static const AnimationTreeFile kFile(StringId("none"));
    static ActionGroup group{StringId("Default")};
    static ActionSet set(StringId("FullBody"), 1, &group);
    static Action action(1);
    static CAnimatedNode node;
    action.set = &set, action.m04 = at_its_end;
    node.m_runs = true, node.m_playing.m28 = &action;
    g_drawer->m_in_cutscene = plays;
    g_cutscenes.end();
    if (!plays) return;
    g_cutscenes.start([may_be_skipped](const String&, Take& take) {
        auto animation = std::make_unique<CAnimationComponent>();
        animation->m_tree = new AnimationTree(kFile);
        animation->m_tree->m_named.push_back(std::make_unique<AnimationTree::Named>(AnimationTree::Named{{&node}, StringId("FullBody")}));
        auto* const actor = new CEntity;
        actor->ways[size_t(Way::kAnimation)] = animation.get();
        actor->add(std::move(animation));
        take.m_actors.emplace_back().m_plays = std::make_shared<CastMember>(actor);
        take.m_can_be_skipped = may_be_skipped;
        return true;
    });
    lua_getglobal(lua::g_state, "guicallbacks");     // the scripts' own, which don't hear of it
    lua_pushnil(lua::g_state);
    lua_setglobal(lua::g_state, "guicallbacks");
    g_cutscenes.launch(String("one"));
    lua_setglobal(lua::g_state, "guicallbacks");
}

void step_hud(CIngameMenu& m, int count) {
    static const std::vector<std::string> parts = [] {
        const std::string status = "UpperComposition.StatusComposition.";
        std::vector<std::string> all{"UpperComposition", "LowerComposition", "SideComposition", "BackgroundLogo", status + "EnergyCounter", status + "EnergyFlare"};
        for (const AmmoKind& kind : kAmmo)
            for (const char* const part : {kind.m_counter, kind.m_flare, kind.m_icon, kind.m_selection}) all.push_back(status + part);
        all.push_back(status + "FlareSE");
        const std::string bar = status + "SpecialEnergyBarComponents";
        all.push_back(bar);
        all.push_back("UpperComposition.SpecialAbilitiesIconsComposition");
        for (const char* const strip : {"Current", "Previous", "SPH"})
            for (const char* const part : {"_Left", "_Middle", "_Right"}) all.push_back(bar + ".SEB_" + strip + part);
        for (const char* const part : {"SEB_Max_Middle", "LineBarsLow_02", "LineBarsLow_03"}) all.push_back(bar + "." + part);
        for (int i = 1; i <= 10; ++i) all.push_back(status + "EnergyTanksContainerComposition.Tank" + std::to_string(i));
        for (const char* const part : {"DNACounter", "DNAFlare", "DNAMechIcon", "DNAMechCounter", "MechFlare", "MetroidCounter", "MetroidRadar", "MetroidRadarColor", "MetroidRadarWhite", "MetroidFlare"}) all.push_back(std::string("LowerComposition.LowerInfoComposition.") + part);
        return all;
    }();
    while (count-- > 0) {
        m.step(0.0625f);
        std::printf("hud %d %d %d %d", m.m_state, m.m_next_state, m.m_is_changing | m.m_goes_by_a << 8 | m.m_is_leaving << 16, m.m_play_follows);
        show(hud_of(m).m_energy);
        std::printf(" %d\n", hud_of(m).m_locked);
        for (const HudNumber* const its : {&m.m_energy, &m.m_aeion, &m.m_ammo[0], &m.m_ammo[1], &m.m_ammo[2], &m.m_dna, &m.m_seal_dna}) {
            std::printf("number %d", its->m_phase);
            for (const float x : {its->m_seconds, its->m_shown, its->m_wanted, its->m_speed, its->m_most}) show(x);
            std::printf(" %d\n", its->m_phase ? its->m_rises : 0);
        }
        std::printf("aeion");
        for (const float x : {m.m_aeion_before, m.m_aeion_blinks, m.m_aeion_cost_alpha}) show(x);
        std::printf("\nenough %d", m.m_enough_step);
        show(m.m_enough_seconds), show(hers_for_dna().m_goes_in);
        String checkpoint("");
        g_game->m_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &checkpoint);
        int32_t knows = 0;
        g_game->m_board.get(StringId("Legend").hash(), StringId("husk"), &knows);
        std::printf(" %d %d%d %d '%s'\n", g_husk_is_shown, m.m_minimap.m_square_column == 7, knows == 2, m.m_minimap.m_flashes_for >= 0, checkpoint.c_str());
        show_lock(m);
        for (const std::string& path : parts) show_ingame_part(path);
    }
}

}  // namespace

int main() {
    CLowerScreenMenu::s_stays_out_of_unported_states = false;   // the press alone is compared
    crt::set_game_float_mode();
    build_classes();
    lua::hooks.print = [](const char* text) { std::printf("%s", text); };
    on_menu_call = [](uint32_t function, const std::string& with) {
        std::printf("call %x %s\n", function, with.c_str());
        CEntity* const seen_through = function == 0x4C5C04 ? game_entities().camera() : nullptr;
        if (seen_through) seen_through->ways[static_cast<size_t>(Way::kCamera)] = nullptr;   // the original's side has no camera, and nothing here reads its files
    };
    script::on_report = [](const script::Report& report) {
        if (report.kind == script::Report::kLoadFailed && !report.detail.empty())
            std::printf("load error: %s\n", report.detail.c_str());
        else if (report.kind == script::Report::kMenuNotPorted)
            std::printf("not ported %x %s\n", report.address, report.detail.c_str());
        else if (report.kind == script::Report::kCallFailed && !report.name.ends_with(".main"))
            std::printf("call error: %s\n", report.detail.c_str());
    };
    InputDevices devices;
    g_input_devices = &devices;
    static GameClock clock;
    g_clock = &clock;
    g_input_queue = new InputQueue;
    g_frame_drawing = new FrameDrawing;
    g_frame_drawing->m_scene = new Scene;
    text::g_fonts = new text::Fonts(nullptr);
    text::g_texts = new text::Texts(nullptr);
    std::unique_ptr<script::ScriptHost> host;
    MainMenuMode* mode = nullptr;
    const auto window = std::make_unique<TutorialWindow>();
    ObjectRef ingame;
    std::vector<std::string> ingame_parts;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> part;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) part.push_back(word);
        part.resize(std::max<size_t>(5, part.size()));
        const std::string& what = part[0];
        if (what == "file") {
            cartridge[part[1]] = from_hex(part[2]);
        } else if (what == "new") {
            if (lua::g_state) lua_close(lua::g_state);
            cartridge.clear();
            crt::seed_random(1);   // the original's memory goes back to what it was, its random numbers' too
            lua::g_state = lua::new_state();
            lua::open_libraries(lua::g_state);
            script::add_game_to_scripts(lua::g_state);
            const auto read_file = [](const std::string& path, std::string* data) {
                const auto found = cartridge.find(path);
                std::printf("opens %s\n", path.c_str());
                if (found == cartridge.end()) return false;
                *data = found->second;
                return true;
            };
            host = std::make_unique<script::ScriptHost>(read_file);
            script::g_script_host = host.get();
            if (!g_drawer) g_drawer = new Drawer;   // the menus' cameras ask it how far they see
            g_menus = new MenuManager(read_file);   // left behind with its widgets, as the program does
            g_game = new GameObject;
            mode = new MainMenuMode;
            GameObject::s_modes.assign({new CreditsMode, mode});
            g_husks.resize(2);
        } else if (what == "start") {
            g_menus->start();
        } else if (what == "run") {
            std::printf("ran %d\n", host->run_file(part[1], nullptr, true));
        } else if (what == "delete") {
            delete_widget(*g_menus->m_root->find(String(part[1].c_str())));
        } else if (what == "sprite") {
            CSprite* const sprite = make_sprite(StringId(part[1].c_str()), String(part[2].c_str()));
            std::printf("sprite %s\n", called(sprite));
            if (sprite) g_menus->m_root->add(*sprite);
        } else if (what == "container") {
            CDisplayObjectContainer* const box = make_container(StringId(part[1].c_str()), nullptr);
            std::printf("container %s\n", called(box));
            g_menus->m_root->add(*box);
        } else if (what == "window") {
            *window = TutorialWindow();
            window->make(*static_cast<CDisplayObjectContainer*>(g_menus->m_root->find(String(part[1].c_str()))));
            show_window(*window);
        } else if (what == "window_does") {
            const uint32_t value = part[1] == "step" ? 0 : uint32_t(std::stoul(part[2]));
            if (part[1] == "step") window->step(std::stof(part[2]));
            else if (part[1] == "show") window->show(TutorialMessage(value));
            else if (part[1] == "drop") window->drop(value != 0);
            else if (part[1] == "forget") window->forget(value != 0);
            else window->fit(value);
            show_window(*window);
        } else if (what == "find") {
            const StringId name(part[1].c_str());
            const auto& root = *g_menus->m_root;
            std::printf("find %s %s %s\n", called(find_part<CDisplayObject>(root, name)), called(find_part<CSprite>(root, name)),
                        called(find_part<CDisplayObjectContainer>(root, name)));
        } else if (what == "main") {
            make_main_menu(mode->m_menu, String(part[1].c_str()));
            const auto* const menu = static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            std::printf("main %d %d\n", menu->m_came_from, g_menus->m_focus.get() != nullptr);
        } else if (what == "enter") {
            static_cast<CreditsMode*>(GameObject::s_modes[0])->mDD = part[2] == "1";
            for (Husk& husk : g_husks) husk.m3C = true;
            mode->enter(String(part[1].c_str()));
            show_entered(*mode);
        } else if (what == "leave") {
            static_cast<CreditsMode*>(GameObject::s_modes[0])->mDD = part[2] == "1";
            g_game->m_unload = 0;
            mode->leave(String(part[1].c_str()));
            std::printf("left %d %u %d\n", mode->m_menu.get() != nullptr, g_game->m_unload, g_menus->m_stages.value(4).m_on);
        } else if (what == "scene") {
            const_cast<StringId&>(g_menus->m_stages.key(4)) = StringId("Scene");
        } else if (what == "game_begins") {
            auto& menu = *static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            FileSummary& file = mode->m_files[std::stoul(part[1])];
            file.m_difficulty = std::stoi(part[2]), file.m_is_there = false;
            menu.m_chosen_slot = &menu.m_slots[uint32_t(std::stoul(part[1]))];
            menu.m_chosen_slot->m_file = &file;
            menu.m_begins_new_game = part[4] != "1";
            OneSave save;
            if (part[4] == "1") put_save("profile" + part[1], size_t(std::stoul(part[5])), save);
            fill_boards_and_mode(std::stoi(part[3]), *mode);
            menu.start_game();
            show_game();
            saving().keep_in(nullptr);
        } else if (what == "game_script") {
            fill_boards_and_mode(std::stoi(part[1]), *mode);
            std::printf("ran %d\n", host->run_file("t.lua", nullptr, true));
            show_game();
        } else if (what == "root_off" || what == "root_on") {
            g_menus->m_root->set_enabled(what == "root_on");
        } else if (what == "look") {
            std::printf("menu");
            show_kept(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
            std::printf("\n");
        } else if (what == "begin") {
            static_cast<CLowerScreenMenu*>(mode->m_menu.get())->begin();
        } else if (what == "go") {
            static_cast<CLowerScreenMenu*>(mode->m_menu.get())->go_to_state(std::stoi(part[1]), part[2] == "1", part[3] == "1");
        } else if (what == "answer") {
            std::vector<int> given;
            for (size_t i = 1; i < part.size() && !part[i].empty(); ++i) given.push_back(std::stoi(part[i]));
            OneSave nowhere;   // without a save, which can be erased even so
            if (given[1] == 22) saving().keep_in(&nowhere);
            show_answer(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), *mode, given);
            saving().keep_in(nullptr);
        } else if (what == "ready") {
            mode->m_files_are_read = part[1] == "1";
        } else if (what == "record") {
            const auto number = [&](size_t i) { return std::bit_cast<float>(uint32_t(std::stoul(part[i], nullptr, 16))); };
            FileSummary& f = mode->m_files[std::stoul(part[1])];
            bool* const flags[] = {&f.m_is_there, &f.m_is_completed, &f.m_metroid_2_unlocked, &f.m_concept_art_unlocked, &f.m_music_unlocked,
                                   &f.m_has_energy_tank, &f.m_energy_tank_is_full, &f.m_has_special_tank, &f.m_special_tank_is_full,
                                   &f.m_has_missile_tank, &f.m_missile_tank_is_full};
            for (size_t i = 0; i < std::size(flags); ++i) *flags[i] = part[2][i] == '1';
            float* const numbers[] = {&f.m_energy, &f.m_most_energy, &f.m_metroids_left, &f.m_seconds, &f.m_percent};
            for (size_t i = 0; i < std::size(numbers); ++i) *numbers[i] = number(3 + i);
            f.m_difficulty = std::stoi(part[8]);
        } else if (what == "seen") {
            put_seen(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), mode->m_files[std::stoul(part[1])], part);
        } else if (what == "played") {
            mode->m_files[std::stoul(part[1])].m_amiibo_tutorial_played = part[2] == "1";
        } else if (what == "looked") {
            FileSummary& f = mode->m_files[std::stoul(part[1])];
            f.m_metroid_2_seen = part[2][0] == '1', f.m_concept_art_seen = part[2][1] == '1', f.m_music_seen = part[2][2] == '1';
            f.m_suits_unlocked = uint32_t(std::stoul(part[3]));
        } else if (what == "last_pictures") {
            for (size_t i = 0; i < 3; ++i) mode->m_last_pictures[i] = std::stoi(part[1 + i]);
            auto& credits = *static_cast<CreditsMode*>(GameObject::s_modes[0]);
            credits.mDD = credits.m_can_be_skipped = credits.m_shows_picture = false, credits.m_picture = 0;
            g_game->m_mode_is_asked_for = false, g_game->m_mode_asked_for = String("");
        } else if (what == "to_credits") {
            const auto& credits = *static_cast<CreditsMode*>(GameObject::s_modes[0]);
            std::printf("mode %d '%s' credits %d %d %d %x last %d %d %d\n", g_game->m_mode_is_asked_for, g_game->m_mode_asked_for.c_str(), credits.mDD, credits.m_can_be_skipped, credits.m_shows_picture, credits.m_picture,
                        mode->m_last_pictures[0], mode->m_last_pictures[1], mode->m_last_pictures[2]);
        } else if (what == "to_message") {
            auto& menu = *static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            menu.m_message = std::stoi(part[1]), menu.mFAD = part[2] == "1", menu.mFA8 = std::stoi(part[3]);
        } else if (what == "popped") {
            show_pop_up(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "profile") {
            static OneSave kept;
            kept = three_saves();
            saving().keep_in(&kept);
            g_game->m_profile_board.clear();
            g_game->m_profile = String(("profile" + part[1]).c_str());
        } else if (what == "profile_shown") {
            std::printf("written %d\n", saving().is_going_on());
            saving().finish(), saving().tell();
            show_boards(1);
        } else if (what == "sheets") {
            std::printf("sheets");
            for (size_t which = 1; which < part.size() && !part[which].empty(); ++which)
                for (int i = 0; i < 40; ++i) {
                    char name[32];
                    std::snprintf(name, sizeof name, "%s%03d", part[which].c_str(), i);
                    if (sprite_sheets().sheet(String((std::string("gui/textures/") + name + ".bctex").c_str()))) std::printf(" %s", name);
                }
            std::printf("\n");
        } else if (what == "opened") {
            show_opened(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "corners") {
            static_cast<CLowerScreenMenu*>(mode->m_menu.get())->place_top_corners(std::stof(part[1]));
        } else if (what == "lines") {
            auto& menu = *static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            const int big = std::stoi(part[2]), slot = std::stoi(part[3]);
            menu.m_state = std::stoi(part[1]);
            menu.m_chosen_big_button = big >= 0 ? &menu.m_big_buttons[size_t(big)] : nullptr;
            menu.m_state_seconds = std::stof(part[6]), menu.m_state_flag = part[7] == "1";
            menu.step_lines(part[4] == "1", part[5] == "1", slot >= 0 ? &menu.m_slots[uint32_t(slot)] : nullptr);
        } else if (what == "plain") {
            auto& states = static_cast<CLowerScreenMenu*>(mode->m_menu.get())->m_states;
            for (uint32_t i = part[1].empty() ? 14 : uint32_t(std::stoi(part[1])); i < 50; ++i) {
                if (std::find(part.begin() + 2, part.end(), std::to_string(i)) != part.end()) continue;
                states[i].m_enter = 0x4AC264, states[i].m_leave = 0x4A8F64, states[i].m_step = 0x4AD018;
                states[i].m_change_a = 0x4C76E0, states[i].m_change_b = 0x4C8990;
            }
        } else if (what == "letters") {
            static_cast<CLowerScreenMenu*>(mode->m_menu.get())->m_intro_text.get()->m_glyphs = std::stoi(part[1]);
        } else if (what == "gallery") {
            show_changes(what, [&] { show_gallery(*static_cast<CLowerScreenMenu*>(mode->m_menu.get())); });
        } else if (what == "press") {
            show_press(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), uint32_t(std::stoi(part[1])));
        } else if (what == "story") {
            show_story(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "to_big") {
            put_big_button(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), part);
        } else if (what == "step_big") {
            auto& menu = *static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            for (BigMenuButton& button : menu.m_big_buttons) menu.step_big_button(button, std::stof(part[1]));
        } else if (what == "big_shown") {
            show_big_buttons(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "screen") {
            put_screen(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), part);
        } else if (what == "shown") {
            show_screen(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "files") {
            show_files(*static_cast<CLowerScreenMenu*>(mode->m_menu.get()), *mode);
        } else if (what == "number") {
            std::printf("number %s\n", text::number_in(std::stoi(part[2]), part[1]).c_str());
        } else if (what == "steps") {
            auto& menu = *static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            const bool animates = part[3] == "1";
            const bool may_copy = menu.m_next_state == 13 && (menu.m_state == 37 || menu.m_state == 38);
            OneSave saves = may_copy ? three_saves() : OneSave();
            if (may_copy) saving().keep_in(&saves);
            for (int i = std::stoi(part[1]); i > 0; --i) {
                if (animates) menu.m_animation_seconds = 0;
                menu.step(std::stof(part[2]));
                std::printf("step");
                show_kept(menu);
                std::printf(" '%s'\n", animates ? menu.m_animation.c_str() : "");
            }
            if (may_copy) saving().keep_in(nullptr);
        } else if (what == "traced") {
            static_cast<CDisplayObjectContainer*>(g_menus->m_root->find(String(part[2].c_str())))->add(*traced(StringId(part[1].c_str())));
        } else if (what == "focusable") {
            CDisplayObject& widget = *g_menus->m_root->find(String(part[1].c_str()));
            widget.set_position({std::stof(part[3]), std::stof(part[4])}, Edge::kMiddle, Edge::kMiddle);
            widget.set_focusable(true);
            widget.set_focus_number(std::stoi(part[2]));
        } else if (what == "touchable") {
            CDisplayObject& widget = *g_menus->m_root->find(String(part[1].c_str()));
            widget.set_position({std::stof(part[2]), std::stof(part[3])}, Edge::kOrigin, Edge::kOrigin);
            widget.set_size({std::stof(part[4]), std::stof(part[4])});
            widget.set_stage(kStageDown);
            widget.m_can_be_dragged = part[5] == "1";
        } else if (what == "touch") {
            TouchDevice& touch = g_input_devices->m_touch;
            touch.m_x = uint16_t(std::stoi(part[1]));
            touch.m_y = uint16_t(std::stoi(part[2]));
            touch.m_down = part[3] == "1";
        } else if (what == "focus") {
            g_menus->set_focus(part[1] == "none" ? nullptr : g_menus->m_root->find(String(part[1].c_str())), std::stoi(part[2]));
        } else if (what == "directional") {
            g_menus->m_directional_focus = part[1] == "1";
        } else if (what == "pad") {
            g_clock->m_total = std::stof(part[1]);
            InputListener& heard = g_menus->m_input;
            for (size_t i = 3; i < part.size() && !part[i].empty(); ++i) {
                std::istringstream one(part[i]);
                int event;
                InputMessage& message = heard.m_messages[heard.m_count++];
                one >> message.m_input >> event >> message.m_value >> message.m_pad;
                message.m_event = InputEvent(event);
            }
            g_menus->m_stick = g_menus->m_second_stick = {0, 0};
            take_menu_input(std::stof(part[2]));
            const auto* const focused = static_cast<CDisplayObject*>(g_menus->m_focus.get());
            const auto bits = [](float x) { return std::bit_cast<uint32_t>(x); };
            std::printf("focus %s %08X %08X %08X\n", focused ? focused->m_name.c_str() : "none", bits(g_menus->m_stick_sent_at),
                        bits(g_menus->m_second_stick_sent_at), bits(g_menus->m_l3_seconds));
            std::printf("touch %s %s %d%d%d %08X %08X %08X %08X %08X\n", called(static_cast<CDisplayObject*>(g_menus->m_touched.get())),
                        called(static_cast<CDisplayObject*>(g_menus->m_touch_began_on.get())), g_menus->m_is_touching, g_menus->m_lets_go_as_click,
                        g_menus->m_is_dragging, bits(g_menus->m_drag_offset.x), bits(g_menus->m_drag_offset.y), bits(g_menus->m_drag_wait),
                        bits(g_menus->m_touched_at.x), bits(g_menus->m_touched_at.y));
            g_menus->m_stick_before = g_menus->m_stick;
            g_menus->m_second_stick_before = g_menus->m_second_stick;
            heard.m_count = 0;
        } else if (what == "answers" || what == "send") {
            game::acts.clear();
            for (size_t i = what == "send" ? 3 : 1; i < part.size(); ++i) {
                std::istringstream does(part[i]);
                std::string name, act, other;
                int phase;
                if (does >> name >> phase >> act)
                    game::acts[{name, phase}] = {act, does >> other ? g_menus->m_root->find(String(other.c_str())) : nullptr};
            }
            if (what == "send") send_event(*g_menus->m_root->find(String(part[1].c_str())), EventKind(std::stoi(part[2])));
        } else if (what == "quarter") {
            static_cast<CLowerScreenMenu*>(mode->m_menu.get())->m_quarters[std::stoul(part[1])].set_state(std::stoi(part[2]));
        } else if (what == "parts") {
            show_parts(*static_cast<const CLowerScreenMenu*>(mode->m_menu.get()));
        } else if (what == "event") {
            const bool left = part[1] == "left";
            WidgetEvent event{ObjectRef(), left ? EventKind::kLeft : EventKind::kEntered, nullptr, false, EventPhase(std::stoi(part[2]))};
            auto* const menu = static_cast<CLowerScreenMenu*>(mode->m_menu.get());
            left ? menu->on_left(event) : menu->on_entered(event);
        } else if (what == "ingame") {
            GameObject::s_modes.push_back(new IngameMode);
            make_ingame_menu(ingame);
            set_cutscene(true);                      // so that the menu rests
        } else if (what == "hud" || what == "message_hud" || what == "pause" || what == "status" || what == "page" || what == "world") {
            if (what != "hud" && what != "message_hud") {   // without a text a key comes out as itself, as something to tell the lines apart by
                static const file::Registry no_files;
                text::g_texts = new text::Texts(&no_files);
                text::g_texts->start(0);
            }
            if (what == "pause" || what == "world" || what == "status" || what == "page") {
                GameObject::s_modes.push_back(new MapMenuMode);
                g_game->m_checkpoint_board.set(StringId("probe").hash(), StringId("from"), String("checkpoint"));
                g_game->m_saved_board.set(StringId("probe").hash(), StringId("from"), String("save"));
            }
            GameObject::s_modes.push_back(new IngameMode);
            make_ingame_menu(ingame);
            hud_of(ingame_menu(ingame)).m_menu = &ingame_menu(ingame);
            if (what == "message_hud") {                 // the room of the Scan Pulse, without anything in it
                static SubAreas areas;
                const std::string file = std::string(8, '\0') + std::string("\1\0\0\0", 4) + "collision_camera_011" + std::string(5, '\0');   // one without setups
                if (!areas.read({reinterpret_cast<const uint8_t*>(file.data()), file.size()}, StringId("s000_surface"), nullptr)) return 1;
                SubArea& room = areas.areas()[0];
                for (const char* const each : {"Default", "After_ScanningPulse"}) {
                    room.m_setups.resize(room.m_setups.size() + 1);
                    room.m_setups[room.m_setups.size() - 1].m_name = StringId(each);
                    room.m_setups[room.m_setups.size() - 1].m_cameras_wait = true;   // so that no camera is asked for
                }
                g_sub_areas = &areas;
            }
        } else if (what == "hud_life") {
            take_players_life(std::stof(part[1]), std::stof(part[2]), part[3] != "0");
        } else if (what == "hud_hears") {
            part[1].empty() ? g_game->m_life_listeners.tell() : part[1] == "aeion" ? g_game->m_aeion_listeners.tell() : part[1] == "second gun" ? g_game->m_second_gun_listeners.tell() : g_game->m_item_listeners.tell({name_hash(part[1].c_str()), 0});
        } else if (what == "hud_aeion") {
            take_aeion(std::stof(part[1]), std::stof(part[2]), std::stof(part[3]), part[4] != "0");
            ingame_menu(ingame).m_aeion_cost_alpha = part.size() > 5 ? std::stof(part[5]) : 0;
        } else if (what == "hud_pauses") {
            g_menus->m_pauses_game = part[1] == "1", g_menus->m_pauses_game_too = part[2] == "1";
        } else if (what == "weapon_guns") {
            take_weapons(part);
        } else if (what == "weapon_hears") {
            part[1] == "1" ? g_game->m_burst_listeners.tell() : g_game->m_gun_listeners.tell();
        } else if (what == "weapon_look") {
            look_at_weapons(ingame_menu(ingame));
        } else if (what == "weapon_steps") {
            for (int i = std::stoi(part[1]); i > 0; --i) ingame_menu(ingame).step(0.0625f), look_at_weapons(ingame_menu(ingame));
        } else if (what == "hud_lock") {
            CIngameMenu& m = ingame_menu(ingame);
            if (!part[4].empty()) m.lock_panels({part[1] == "1", part[2] == "1", part[3] == "1", part[4] == "1"});
            else if (!part[1].empty()) m.unlock_for_abilities();
            else m.unlock_panels();
            show_lock(m);
        } else if (what == "hud_fires") {
            take_guns(part);
        } else if (what == "hud_enough") {
            hers_for_dna().m_goes_in = 0;
            ingame_menu(ingame).m_minimap.m_flashes_for = -1;
            ingame_menu(ingame).say_enough_dna(StringId("LE_Seal"));
        } else if (what == "hud_husk") {
            static MinimapScenario* its = nullptr;   // a map with that husk alone, in the last of eight squares
            if (!its) {
                MinimapData map;
                map.m_columns = 8, map.m_rows = 1;
                MinimapSquare& square = map.m_squares.emplace_back();
                square.m_column = 7;
                MinimapSign& sign = square.m_signs.emplace_back();
                sign.m_entity.set("Husk_1"), sign.m_kind.set("husk"), sign.m_picture = StringId("husk");
                its = new MinimapScenario(std::move(map));
                g_husks[1].name.set("Husk_1");
            }
            CIngameMenu& m = ingame_menu(ingame);
            m.m_minimap.m_shown = its, m.m_minimap.m_flashes_for = -1;
            g_husk_in_use = &g_husks[1], g_husk_is_shown = g_husk_is_chosen = true;
            m.say_husk(StringId("Husk_1"));
        } else if (what == "hud_cutscene") {
            const StringId name = abilities_class.name;
            abilities_class.name = StringId();       // the part isn't told: it is there for its one state alone
            set_cutscene(part[1] == "1");
            abilities_class.name = name;
        } else if (what == "hud_hums") {
            g_game->m_menu_of_play = ObjectRef(&ingame_menu(ingame));
            hud_in_play()->m_cancel_hum.play("generic/cancelpowers_hum.wav", 0.5f);
        } else if (what == "hud_play") {
            ingame_menu(ingame).play_with_hud();
        } else if (what == "hud_seal") {
            ingame_menu(ingame).show_seal_dna();
        } else if (what == "hud_metroids") {
            auto& items = *static_cast<CInventoryComponent*>(players_life->player.ways[size_t(Way::kInventory)]);
            const StringId total("ITEM_METROID_TOTAL_COUNT");
            if (!part[1].empty()) items.set(total, std::stof(part[1])), items.set(StringId("ITEM_METROID_COUNT"), std::stof(part[2])), tell_of_metroids();
            std::printf("metroids"), show(items.amount(total)), show(ingame_menu(ingame).m_metroids.m_wanted), std::printf("\n");
            show_ingame_part("LowerComposition.LowerInfoComposition.MetroidCounter");
        } else if (what == "hud_harm") {
            CHUD& hud = hud_of(ingame_menu(ingame));
            if (!part[1].empty()) hud.m_least_energy = std::stof(part[1]), hud.m_energy_is_low = part[2] == "1";
            hud.step(0.0625f);
            say_harm(hud);
            CDisplayObject& light = *hud.find(String("UpperComposition.StatusComposition.UpperScreenHighlight"));
            light.is_fading();                           // makes the effect
            light.m_effects[0]->step(0.0625f);
            show_ingame_part("UpperComposition.StatusComposition.UpperScreenHighlight");
        } else if (what == "hud_hit") {
            CHUD& hud = hud_of(ingame_menu(ingame));
            const std::string names[] = {"UpperComposition.StatusComposition.EnergyCounter", "UpperComposition.StatusComposition.EnergyTanksContainerComposition", "UpperComposition.StatusComposition.UpperScreenHighlight"};
            g_game->m_hit_listeners.tell(part[1] == "1");
            for (const std::string& name : names)
                for (Effect* const each : effects_of(*hud.find(String(name.c_str()))))
                    if (auto* const shakes = dynamic_cast<ShakeEffect*>(each); shakes && shakes->m_time == 0) {
                        std::printf("%s shakes by %s %g for %g\n", name.c_str(), shakes->m_curve.c_str(), double(shakes->m_strength), double(shakes->m_length));
                        shakes->m_time = 0.25f;
                    }
            say_harm(hud);
            for (const std::string& name : names) show_ingame_part(name);
            for (int i = std::stoi(part[2]); i > 0; --i) {
                for (const std::string& name : names)
                    for (Effect* const each : effects_of(*hud.find(String(name.c_str()))))
                        if (auto* const fades = dynamic_cast<FadeEffect*>(each)) fades->step(0.125f);
                for (const std::string& name : names) show_ingame_part(name);
            }
        } else if (what == "hud_dna_comes") {
            ingame_menu(ingame).m_message.m_dna_comes = part[1] == "1";
        } else if (what == "hud_cancels") {
            static CCharClassComponent settings;
            static const AbilityKind kind{StringId("any"), StringId("any")};
            struct Owned : CAbility {
                Owned(bool is_owned) : CAbility(kind) {
                    for (const uint32_t each : {kLocked, kReady}) m_states.add({each, nullptr, nullptr, nullptr});
                    ask(is_owned ? kReady : kLocked);
                }
            };
            CAbilityComponent hers;
            settings.name = StringId("ABILITY"), hers.settings = &settings, hers.entity = game_entities().m_player.get();
            for (int i = 0; i < 4; ++i) hers.m_abilities.push_back(std::make_unique<Owned>(i < std::stoi(part[2])));
            hers.m_button_seconds = std::stof(part[1]);
            CTunableAbilityComponent::s_tunable.hold_to_start_deactivating_all = 0.3f, CTunableAbilityComponent::s_tunable.hold_to_complete_deactivating_all = 1.3f;
            auto& parts = hers.entity->parts;
            parts.append(&hers);
            hud_of(ingame_menu(ingame)).step_cancel_cross();
            parts.remove(&hers);
            for (const char* const each : {"TL", "TR", "BL", "BR"}) show_ingame_part(std::string("UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector.Cancel") + each);
        } else if (what == "hud_blinks") {
            static CCharClassComponent settings;
            static const char* const kNames[] = {"ScanningPulse", "EnergyShield", "EnergyWave", "PhaseDisplacement"};
            static const AbilityKind kinds[] = {{StringId(kNames[0]), StringId("any")}, {StringId(kNames[1]), StringId("any")}, {StringId(kNames[2]), StringId("any")}, {StringId(kNames[3]), StringId("any")}};
            struct Hers : CAbility {
                Hers(const AbilityKind& kind, uint32_t state) : CAbility(kind) { m_states.add({state, nullptr, nullptr, nullptr}), ask(State(state)); }
            };
            CAbilityComponent hers;
            settings.name = StringId("ABILITY"), hers.settings = &settings, hers.entity = game_entities().m_player.get();
            for (int i = 0; i < 4; ++i) hers.m_abilities.push_back(std::make_unique<Hers>(kinds[i], std::stoi(part[2 + i])));
            hers.m_chosen = hers.m_abilities[0].get();
            hers.m_disabled_for = std::stof(part[1]);
            auto& parts = hers.entity->parts;
            parts.append(&hers);
            hud_of(ingame_menu(ingame)).show_abilities();
            parts.remove(&hers);
            for (const char* const name : kNames)
                for (const char* const each : {".Frame", ".Icon", ".FX_Static", ".FX_Dynamic"}) show_ingame_part(std::string("UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector.") + name + each);
        } else if (what == "hud_taken") {
            CIngameMenu& menu = ingame_menu(ingame);
            CHUD& hud = hud_of(menu);
            hud.take_abilities();
            for (CDisplayObject* const each : {static_cast<CDisplayObject*>(menu.m_aeion_parts.get()), static_cast<CDisplayObject*>(menu.m_abilities.get())})
                for (uint32_t i = 0; i < std::min(each->m_effect_count, 3u); ++i)
                    if (auto* const shakes = dynamic_cast<ShakeEffect*>(each->m_effects[i]); shakes && shakes->m_time == 0) {
                        std::printf("%s shakes by %s %g for %g\n", each == menu.m_abilities.get() ? "cross" : "bar", shakes->m_curve.c_str(), double(shakes->m_strength), double(shakes->m_length));
                        shakes->m_time = 0.25f;
                    }
            std::printf("taken %d\n", hud.m_abilities_are_taken);
        } else if (what == "hud_refuses") {
            on_sound_asked = [](const sound::Effect& its, const Vector3*, float, float) {
                std::printf("heard %s", its.file.c_str());
                for (const float each : {its.volume, its.pitch, its.fade_in}) std::printf(" %08x", std::bit_cast<uint32_t>(each));
                std::printf(" %u %s %d\n", unsigned(its.group), its.limited_as.c_str(), its.repeats);
            };
            CHUD& hud = hud_of(ingame_menu(ingame));
            hud.m_abilities_are_taken = part[4] == "1";
            hud.refuse_ability(StringId(part[1].c_str()), part[2] == "1", part[3] == "1");
            on_sound_asked = nullptr;
            const std::string path = "UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector." + part[1] + ".Icon";
            CDisplayObject& icon = *hud.find(String(path.c_str()));
            icon.is_fading();                            // makes the effect
            for (int i = 0; i < 4; ++i) show_ingame_part(path), icon.m_effects[0]->step(0.1875f);
            show_ingame_part(path);
        } else if (what == "message") {
            show_message(ingame_menu(ingame));
        } else if (what == "message_steps") {
            for (int i = std::stoi(part[1]); i > 0; --i) {
                g_game->m_mode_is_asked_for = false;
                ingame_menu(ingame).step(0.0625f);
                if (g_game->m_mode_is_asked_for) std::printf("mode %s\n", g_game->m_mode_asked_for.c_str());
                show_message(ingame_menu(ingame));
            }
        } else if (what == "message_counts") {
            set_cutscene(part[2] == "1", part[3] != "0", part[4].empty() ? 0 : uint8_t(std::stoul(part[4])));
            script::DelayedCalls none;
            script::g_delayed_calls = &none;
            IngameMode playing;
            playing.m_menu = ingame;
            playing.m_paused = true;
            g_clock->m_elapsed = std::stoull(part[1]);
            g_game->m_time_played = 12;
            playing.step(0.0625f);
            script::g_delayed_calls = nullptr;
            std::printf("played %08x\n", std::bit_cast<uint32_t>(g_game->m_time_played));
        } else if (what == "message_fit") {
            ingame_menu(ingame).m_message.lay_out({std::stof(part[1]), std::stof(part[2])});
            show_message(ingame_menu(ingame));
        } else if (what == "hud_steps") {
            step_hud(ingame_menu(ingame), std::stoi(part[1]));
        } else if (what == "pause_knows") {
            static_cast<CInventoryComponent*>(players_life->player.ways[size_t(Way::kInventory)])->set(StringId("ITEM_SPECIAL_ENERGY_SCANNING_PULSE"), std::stof(part[1]));
            g_game->m_board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), part[2] == "1");
        } else if (what == "pause_map") {
            static Minimap& map = *new Minimap;      // for as long as the probe runs
            map.m_shown = nullptr;
            map.m_maps.clear();
            g_minimap = &map;
            g_game->m_scenario = StringId("s010_area1");
            ingame_menu(ingame).m_title_line.get()->set_text(String("-"));
            if (!part[1].empty()) {
                MinimapData data;
                data.m_levels[0] = StringId(part[1].c_str());
                map.m_shown = &map.m_maps.emplace_back(std::move(data));
                for (size_t i = 0; i < MinimapScenario::kPins; ++i) map.m_shown->m_pin_kinds[i] = uint8_t(std::stoi(part[3 + i]));
                g_game->m_board.set(StringId("GAME").hash(), StringId((part[1] + "_PROGRESS").c_str()), std::stoi(part[2]));
            }
        } else if (what == "pause_alone_unlocks") {
            ingame_menu(ingame).m_abilities_dont_unlock = part[1] == "1";
        } else if (what == "pause_alone") {          // this one has no parts to be put back
            game_entities().m_player = {};
        } else if (what == "pause_side") {
            ingame_menu(ingame).go_along_pause(part[1] == "1");
            show_ingame_kept(ingame_menu(ingame));
        } else if (what.starts_with("tanks")) {
            TankRequests::take(ingame_menu(ingame), what, part, ingame_parts);
        } else if (what == "ingame_go") {
            ingame_menu(ingame).go_to_state(std::stoi(part[1]), part[2] == "1", part[3] == "1", part[4] == "1");
        } else if (what == "ingame_rest") {
            ingame_menu(ingame).rest();
        } else if (what == "ingame_tells") {
            ingame_menu(ingame).tell_of_skip(part[1] == "1");
        } else if (what == "ingame_top") {
            ingame_menu(ingame).color_top({std::stof(part[1]), std::stof(part[2]), std::stof(part[3]), std::stof(part[4])});
        } else if (what == "ingame_press") {
            press_ingame(ingame_menu(ingame), part[1]);
        } else if (what == "ingame_keeps") {
            CIngameMenu& menu = ingame_menu(ingame);
            menu.m_kept_input = CIngameMenu::KeptInput(std::stoi(part[1]));
            g_game->m_mode_is_asked_for = g_game->m_first_fade.m_rectangle->m_is_fading = false;
            menu.do_kept_input();
            if (g_game->m_mode_is_asked_for) std::printf("mode %s\n", g_game->m_mode_asked_for.c_str());
            show_ingame_kept(menu);
        } else if (what == "ingame_from") {
            ingame_menu(ingame).m_state_before = std::stoi(part[1]);
        } else if (what == "ingame_row") {
            CIngameMenu& menu = ingame_menu(ingame);
            menu.big_buttons().go_to(menu.m_big_buttons[std::stoul(part[1])], part[2] == "1", part[3] == "1", part[4] == "1");
        } else if (what == "status_has") {
            StatusRequests::take(part);
        } else if (what == "status_kept") {
            StatusRequests::show_kept(ingame_menu(ingame));
        } else if (what == "status_text") {
            ingame_menu(ingame).m_text_pages = std::stoi(part[1]);
            ingame_menu(ingame).m_long_text.get()->m_glyphs = std::stoi(part[2]);
        } else if (what == "status_page") {
            ingame_menu(ingame).turn_text_page(part[1] == "1");
        } else if (what == "status_way") {
            StatusRequests::go(ingame_menu(ingame), StatusRequests::way(part[1]));
            show_ingame_kept(ingame_menu(ingame));
        } else if (what == "status_as_first") {
            ingame_menu(ingame).m_reaches_all = false;
        } else if (what == "status_reached") {
            StatusRequests::show_reached(ingame_menu(ingame));
        } else if (what == "page_kept") {
            StatusRequests::show_abilities(ingame_menu(ingame));
        } else if (what == "page_has") {
            auto& items = *static_cast<CInventoryComponent*>(game_entities().m_player.get()->ways[size_t(Way::kInventory)]);
            static constexpr const char* kKinds[] = {"SCANNING_PULSE", "ENERGY_SHIELD", "ENERGY_WAVE", "PHASE_DISPLACEMENT"};
            for (size_t i = 0; i < 4; ++i) items.set(StringId((std::string("ITEM_SPECIAL_ENERGY_") + kKinds[i]).c_str()), std::stof(part[1 + i]));
        } else if (what == "message_item") {
            ingame_menu(ingame).m_message.tell_ability(String(part[1].c_str()), String(part[2].c_str()), false, true);
        } else if (what == "message_new") {
            ingame_menu(ingame).m_new_item = StringId(part[1].c_str());
        } else if (what == "page_new") {
            ingame_menu(ingame).m_new_item = StringId(part[1].c_str());
            g_game->m_mode_is_asked_for = false;
            ingame_menu(ingame).show_new_item(part[2] == "1");
            if (g_game->m_mode_is_asked_for) std::printf("mode %s\n", g_game->m_mode_asked_for.c_str());
        } else if (what == "status_ways") {
            StatusRequests::show_all_ways(ingame_menu(ingame));
        } else if (what == "ingame_kept") {
            show_ingame_kept(ingame_menu(ingame));
        } else if (what == "ingame_look") {
            ingame_parts.assign(part.begin() + 1, part.end());
            for (const std::string& path : ingame_parts) show_ingame_part(path);
        } else if (what == "ingame_others") {
            std::printf("there ");
            for (size_t i = 1; i < part.size(); ++i)
                std::printf("%d", g_menus->m_root->find(String(("IngameMenuRoot.IngameMenuComposition." + part[i]).c_str()))->m_own.m_enabled);
            std::printf("\n");
        } else if (what == "ingame_steps") {
            step_ingame(ingame_menu(ingame), ingame_parts, std::stoi(part[1]));
        } else if (what == "world_knows") {
            WorldRequests::know(part);
        } else if (what == "world_map") {
            std::printf("map %s\n", g_minimap->area() ? g_minimap->area()->c_str() : "-");
        } else if (what == "world_ways") {
            WorldRequests::show_ways(ingame_menu(ingame));
        } else if (what == "world_legend") {
            for (size_t i = 0; i < kLegendSigns; ++i) g_game->m_board.set(StringId("Legend").hash(), StringId(WorldRequests::kSigns[i]), std::stoi(part[1 + i]));
        } else if (what == "world_pad") {
            devices.m_pad.m_status.m_held = uint32_t(std::stoul(part[1]));
            devices.m_pad.m_status.m_y = int16_t(std::stoi(part[2]));
        } else if (what == "world_list") {
            const CIngameMenu& menu = ingame_menu(ingame);
            std::printf("list"), show(menu.m_list_speed), std::printf(" %d %d\n", menu.m_list_scrolls, menu.m_list.get()->m_focusable);
        } else if (what == "world_glides") {
            const_cast<CIngameMenu&>(ingame_menu(ingame)).m_list_speed = std::stof(part[1]);
        } else if (what == "world_drawn") {
            const CIngameMenu& menu = ingame_menu(ingame);
            for (size_t i = 0; i < kLegendSigns; ++i) std::printf("%d%d", int(menu.m_list_rows[i]->m_blending), int(menu.m_list_icons[i]->m_blending));
            for (const char* const line : {"ListBoundaryTop", "ListBoundaryBot"}) std::printf("%d", int(find_part<CSprite>(*menu.m_list.get(), StringId(line))->m_blending));
            std::printf("\n");
        } else if (what == "ride_knows") {           // on the requests of ride_state.py
            g_game->m_board.clear();
            for (size_t i = 1; i < part.size(); ++i) {
                if (part[i] == "s110_surfaceb") g_game->m_board.set(StringId("s000_surface").hash(), StringId("s110_surfaceb_discovered"), true);
                for (const WorldMapArea& area : kWorldMapAreas)
                    if (part[i] == area.m_name) keep_as_known(StringId(area.m_levels), StringId(area.m_name));
            }
            ingame_menu(ingame).show_known_areas();
        } else if (what == "ride_in") {
            g_game->m_scenario = StringId(part[1].c_str());
            for (const WorldMapArea& area : kWorldMapAreas)
                if (part[1] == area.m_name) g_game->m_scenario = StringId(area.m_levels);
        } else if (what == "ride_elevator") {
            ingame_menu(ingame).set_elevator(part[1].c_str(), part[2] == "1");
        } else if (what == "ride_steps") {
            for (int i = std::stoi(part[1]); i > 0; --i) {
                CIngameMenu& m = ingame_menu(ingame);
                m.step(std::bit_cast<float>(0x3D088889));
                const auto number = [&m](const BigMenuButton* which) { return which >= m.m_areas.data() && which < m.m_areas.data() + m.m_areas.size() ? int(which - m.m_areas.data()) : -1; };
                std::printf("ride %d %d %d %d %d%d%d%d %d %d", m.m_state, m.m_state_before, m.m_next_state, m.m_change_wait, m.m_is_changing, m.m_goes_by_a, m.m_is_leaving, m.m_waits_longer, number(m.m_chosen), number(m.m_area));
                for (const float x : {m.m_change_seconds, m.m_state_seconds, m.m_lines_alpha, m.m_lines_width}) show(x);
                std::printf("\n");
                for (const std::string& path : ingame_parts) show_ingame_part(path);
            }
        } else if (what == "language") {
            std::printf("language %s\n", text::language_name(std::stoi(part[1])));
        } else if (what == "tree_changes") {
            show_changes(what, [] { show_tree(*g_menus->m_root, 0); });
        } else if (what == "tree") {
            show_tree(*g_menus->m_root, 0);
        }
        if (lua::g_state && what != "file") std::printf("stack %d\n", lua_gettop(lua::g_state));
    }
    return 0;
}
