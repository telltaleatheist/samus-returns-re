// Where Samus is on the map, and which squares she sees on her way. docs/minimap.md.
#include "game/menus/metroid_radar.h"
#include "game/minimap/minimap.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/math/ease.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap_drawing.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"

namespace msr::game {

Minimap* g_minimap = nullptr;

Minimap::Minimap() { g_minimap = this; }

Minimap::~Minimap() {
    if (g_game) keep(g_game->m_board);
    if (g_minimap == this) g_minimap = nullptr;
}

// Left out: all of its look, and that the scripts hear of it ("minimap.SetScenarioSelected").
void Minimap::show(const String& group, const StringId& level, const OpenFile& open) {
    if (*group.c_str() && !(m_group == group.c_str())) {
        put_away();
        m_group = group;
        m_maps.clear();
        m_last = nullptr;                            // FIX (A): the original keeps the address of what is gone
        for (MinimapData& each : read_minimaps(group.c_str(), open)) m_maps.emplace_back(std::move(each));
        for (MinimapScenario& each : m_maps) each.take_back(g_game->m_board);
    }
    MinimapScenario* const its = find(level);
    if (m_shown == its) return;
    if (m_shown) m_is_locked = false, m_shows_pulse = m_shows_pulse && (m_wave_is_on || !*group.c_str());
    put_away();
    m_shown = its;
    m_moves_for = 0, m_moves_by = 1, m_stays_there = false;   // what moved over the map before is over
    if (!its) return;                                // FIX (A): the original numbers the level first, by null
    its->m_level = its->m_data.number_of(level);
    keep_as_known(its->m_data.m_name, its->m_data.m_levels[0]);
    find_poison(nullptr);
    its->make_pictures();
    flash_seal();
    flash_husk();
    show_mark();
}

void Minimap::put_away() {
    if (m_shown) keep(g_game->m_board);
    m_shown = nullptr;
    pool_is_drained();
    m_flashes_for = -1, m_flashing = nullptr, m_flash_ends = false;
    m_mark_flashes_for = -1, m_marked = nullptr, m_marked_in = nullptr, m_mark_ends = false;
    m_mark_column = m_mark_row = kNowhere;
}

void Minimap::keep(Blackboard& board) {
    for (MinimapScenario& each : m_maps) each.keep(board);
}

void Minimap::take_back(Blackboard& board) {
    for (MinimapScenario& each : m_maps) each.take_back(board);
}

MinimapScenario* Minimap::find(const StringId& level) {
    MinimapScenario* found = nullptr;                // the last, if there are several
    for (MinimapScenario& each : m_maps)
        if (each.m_data.has(level)) found = &each;
    return found;
}

// --- the Scan Pulse ---

bool Minimap::can_send_wave() const {
    const auto is_inside = [](int32_t at, int32_t of) { return at > 3 && at < of - 4; };
    return m_shown && is_inside(m_last_column, m_shown->m_data.m_columns) && is_inside(m_last_row, m_shown->m_data.m_rows);
}

void Minimap::begin_wave() {
    if (!can_send_wave()) return;
    m_pulse_stays = m_pulse_is_hidden = false, m_shows_pulse = true, m_pulse_seconds = 0;   // @ 0x00508A5C
    m_wave_is_on = true;
    m_shown->m_wave_clock = 1;
    m_pulse_column = m_last_column, m_pulse_row = m_last_row;
    m_shown->send_wave(m_last_column, m_last_row);
}

void Minimap::move_wave(int32_t column, int32_t row) {
    if (!m_wave_is_on) return;
    m_shown->take_wave_back();
    m_pulse_column = column, m_pulse_row = row;
    m_shown->send_wave(column, row);
    m_shown->settle_lit();
}

void Minimap::pause_wave() {
    m_kept_wave_clock = m_shown && m_wave_is_on ? m_shown->m_wave_clock : -1;
    m_pulse_is_hidden = true;
    if (m_shown) m_shown->end_lights();
}

void Minimap::resume_wave() {
    if (!m_shown || !m_wave_is_on) {
        m_kept_wave_clock = -1;
        return;
    }
    m_shown->m_wave_clock = m_kept_wave_clock;
    if (!can_send_wave()) return;
    m_pulse_column = m_last_column, m_pulse_row = m_last_row;
    m_shown->send_wave(m_last_column, m_last_row);
    m_shown->settle_lit();
}

void Minimap::wave_is_done() {
    if (!m_shown) return;
    m_wave_is_on = false;
    m_pulse_stays = true;
    m_shown->keep_wave();
}

void Minimap::end_wave(bool all_lights) {
    if (!m_shown) return;
    m_wave_is_on = m_shows_pulse = false;
    m_shown->m_wave_clock = -1;
    if (all_lights) m_shown->end_lights();
    else m_shown->take_wave_back();
}

void Minimap::stop_wave_clock() {
    m_shows_pulse = false;
    if (m_shown) m_shown->m_wave_clock = -1;
}

float Minimap::pulse_alpha() const {
    constexpr float kFull = 0.085f, kFaint = 0.025f, kTurns = 0.3f, kRate = 3.333333f, kEnds = 11.1f;
    const float at = m_pulse_seconds;
    const auto mix = [](float from, float to, float share) { return share >= 1 ? to : crt::canonical(crt::canonical(crt::canonical(1 - share) * from) + crt::canonical(to * share)); };
    if (!m_shows_pulse || m_pulse_is_hidden || !(at > 0)) return 0;
    if (at < kTurns) return mix(0, kFull, crt::canonical(at * kRate));
    if (at > kEnds) return mix(kFull, 0, crt::canonical(crt::canonical(at - kEnds) * kRate));
    return mix(kFull, kFaint, ease(crt::canonical(1 - there_and_back(crt::canonical(crt::canonical(at - kTurns) * kRate)))));
}

void Minimap::follow_camera(float seconds) {
    m_follows_camera = m_stays_there = true;
    m_moves_for = seconds;
    m_moves_by = crt::canonical(1 / seconds);
}

// FIX (A): for a seal that this map doesn't have the original reads through null. Left out: that the touch lets go of the map (0x00449CF8).
void Minimap::show_seal(const StringId& seal) {
    if (const MinimapCell* const its = m_shown ? m_shown->cell_with(MinimapSign::kSeal, seal) : nullptr) show_square(its->m_square->m_column, its->m_square->m_row);
}

// FIX (A): as in show_seal.
void Minimap::show_husk(const StringId& husk) {
    if (const MinimapCell* const its = m_shown ? m_shown->cell_with_husk(husk) : nullptr) show_square(its->m_square->m_column, its->m_square->m_row);
}

void Minimap::show_square(int32_t column, int32_t row) {
    m_shows_square = m_stays_there = true;
    m_moves_for = m_moves_by = 1;
    m_square_column = column, m_square_row = row;
}

Vector2 Minimap::looks_at() const {
    if (m_moves_by > 0 && (m_follows_camera || m_shows_square)) return m_middle;
    return m_shown ? her_mark_place(m_shown->m_data, her_column(), her_row()) : Vector2{0, 0};
}

void Minimap::go_back_to_her(float seconds) {
    m_mark_column = her_column(), m_mark_row = her_row();
    m_last = nullptr;
    m_last_column = m_last_row = kNowhere;
    m_stays_there = false;
    m_moves_for = seconds;
    m_moves_by = crt::canonical(1 / seconds);
    m_goes_to = m_middle;
}

// @ 0x0018F484, 0x0018F6FC
void Minimap::step_flashes(float seconds) {
    const auto flash = [seconds](float& flashes_for, bool& ends) {
        if (flashes_for < 0) return;
        const float before = flash_share(flashes_for);
        flashes_for = crt::canonical(flashes_for + seconds);
        if (ends && flash_share(flashes_for) < before) flashes_for = -1, ends = false;
    };
    flash(m_flashes_for, m_flash_ends);
    flash(m_mark_flashes_for, m_mark_ends);
}

// What flashes goes on in time, whether it is locked or not.
void Minimap::step(float seconds, uint32_t level) {
    step_flashes(seconds);
    if (m_shows_pulse) m_pulse_seconds = crt::canonical(m_pulse_seconds + seconds);
    if ((m_is_locked && !m_instead.get()) || !g_game || g_game->m_request.m_asked) return;
    if (const CEntity* const player = game_entities().m_player.get()) look_around(*player, seconds, level);
    m_instead = EntityHandle();
}

void Minimap::see(int32_t column, int32_t row) {
    if (MinimapCell* const cell = m_shown->cell(column, row)) m_shown->set_seen(*cell, true);
}

// Each square on the way from the last one, along its row at the new height and then up or down. The new one, too.
void Minimap::see_between(int32_t column, int32_t row) {
    const auto go = [](int32_t from, int32_t to, auto see_it) {
        if (std::abs(to - from) <= 1) return;
        while (from != to) see_it(from += to > from ? 1 : -1);
    };
    go(m_last_column, column, [&](int32_t at) { see(at, row); });
    go(m_last_row, row, [&](int32_t at) { see(column, at); });
}

// She went across a corner: of the two other squares there, one is seen that she hasn't been in and that has no wall in her way. Which one is tried first depends on the side that she goes to.
void Minimap::see_corner(int32_t column, int32_t row) {
    const int32_t right = column - m_last_column, up = row - m_last_row;
    if (std::abs(right) != 1 || std::abs(up) != 1) return;
    MinimapCell *const beside = m_shown->cell(m_last_column, row), *const over = m_shown->cell(column, m_last_row);
    if (!beside || !over) return;
    // The walls that would be in her way in the square of her old row; in the one of her old column it is the others.
    const uint8_t in_the_way = right > 0 ? (up < 0 ? 0x66 : 0x55) : (up > 0 ? 0x99 : 0xAA);
    const auto is_open = [](const MinimapCell& cell, uint8_t walls) { return cell.m_square && !cell.been_there() && !(cell.m_square->m_walls & walls); };
    const bool by_old_column = is_open(*beside, static_cast<uint8_t>(~in_the_way)), by_old_row = is_open(*over, in_the_way);
    if (by_old_column && (right > 0 || !by_old_row))
        m_shown->set_seen(*beside, true);
    else if (by_old_row)
        m_shown->set_seen(*over, true);
}

std::optional<Vector2> Minimap::middle_of_her_square() const {
    const MinimapCell* const its = m_shown ? m_shown->cell(m_last_column, m_last_row) : nullptr;
    if (!its || !its->m_square) return std::nullopt;
    const MinimapData& map = m_shown->m_data;
    const auto middle = [](float low, float high, float offset, float size) {
        const float there = crt::canonical(offset * size);
        return crt::canonical(crt::canonical(crt::canonical(low - there) + crt::canonical(high - there)) * 0.5f);
    };
    const Vector2 &low = its->m_square->m_low, &high = its->m_square->m_high, &offset = map.m_offsets[m_shown->m_level], &size = map.m_square_size;
    return Vector2{middle(low.x, high.x, offset.x, size.x), middle(low.y, high.y, offset.y, size.y)};
}

namespace {
Vector2 between(const Vector2& a, const Vector2& b, float share) {   // @ 0x001B2750
    if (share >= 1) return b;
    const float rest = crt::canonical(1 - share);
    return {crt::canonical(crt::canonical(a.x * rest) + crt::canonical(b.x * share)), crt::canonical(crt::canonical(a.y * rest) + crt::canonical(b.y * share))};
}
}  // namespace

void Minimap::look_around(const CEntity& player, float seconds, uint32_t level) {
    if (!m_shown || level == StringId().hash() || std::ranges::none_of(m_shown->m_data.m_levels, [&](const StringId& each) { return each.hash() == level; })) return;
    constexpr float kStands = 0x1.529fb2p+6f, kAbove = 100.0f;   // 84.656
    Vector3 place = player.place.place();
    const CComponent* const movement = player.way(Way::kMovement);
    if (!movement || !is_a(*movement, &CMorphBallMovement::s_class)) place.y -= kStands;   // FIX (A): without a movement the original reads through null
    const CEntity* const instead = m_instead.get();
    const bool is_elsewhere = m_follows_camera || m_shows_square;
    if (m_follows_camera) {
        const CCameraComponent* const camera = game_camera(game_entities());
        const CCameraCtrl* const first = camera ? camera->first() : nullptr;
        place = first ? first->m_now.position : Vector3{0, 0, 0};
    } else if (instead) {
        place = instead->place.place();
        place.y += kAbove;
    }
    const MinimapData& map = m_shown->m_data;
    const Vector2& offset = map.m_offsets[m_shown->m_level];
    int32_t column = kNowhere, row = kNowhere;
    if (m_shows_square) column = m_square_column, row = m_square_row;
    else map.find({place.x + offset.x * map.m_square_size.x, place.y + offset.y * map.m_square_size.y}, m_shown->m_level, m_last, m_last_column, m_last_row, column, row);
    const auto is_there = [&](int32_t at_column, int32_t at_row) {
        const MinimapCell* const cell = m_shown->cell(at_column, at_row);
        return cell && cell->m_square;
    };
    const auto is_near = [](int32_t a, int32_t b) {
        const auto apart = static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
        return apart >= -1 && apart <= 1;
    };
    if (!is_there(column, row)) {
        if (m_last_column < 0 || m_last_row < 0) return;
        if (is_near(column, m_last_column) && is_there(m_last_column, row))
            column = m_last_column;
        else if (is_near(row, m_last_row) && is_there(column, m_last_row))
            row = m_last_row;
        else
            return;
    }
    if (!is_elsewhere && !instead && m_last_column != kNowhere && m_last_row != kNowhere && !m_jumps) {
        see_between(column, row);
        see_corner(column, row);
    }
    m_jumps = false;
    if (column != m_last_column || row != m_last_row) move_wave(column, row);
    if (!is_elsewhere && (column != m_last_column || row != m_last_row)) {
        m_last_column = column, m_last_row = row;
        m_mark_column = m_mark_row = kNowhere;
        m_last = map.square(column, row);
        look_for_metroids(false);
    }
    if (!m_shows_square) see(column, row);
    if (!is_elsewhere) return;
    if (m_stays_there) m_goes_to = her_mark_place(map, column, row);
    if (m_moves_for > 0) {
        const Vector2 hers = her_column() == kNowhere ? m_goes_to : her_mark_place(map, her_column(), her_row());   // FIX (A): without her the original has the mark wherever it was
        const Vector2 &to = m_stays_there ? m_goes_to : hers, &from = m_stays_there ? hers : m_goes_to;
        m_moves_for = crt::canonical(m_moves_for - crt::canonical(seconds * 0.5f));
        m_middle = m_moves_for > 0 ? between(to, from, ease(crt::canonical(m_moves_for * m_moves_by))) : to;
    } else if (!m_stays_there) {
        m_follows_camera = m_shows_square = false;
    }
}

}  // namespace msr::game
