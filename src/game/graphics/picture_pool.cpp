#include "game/graphics/picture_pool.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/graphics/scene.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kFrame = 0x1.111112p-5f;         // 1/30, at 0x002DB660 and 0x00416A84
constexpr float kFrameToStart = 0x1.11111p-5f;   // the next float below, at 0x001C6900 and 0x00416AEC

Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 difference(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& a, float factor) { return {canonical(a.x * factor), canonical(a.y * factor), canonical(a.z * factor)}; }

void take_color(float (&to)[4], const float (&from)[4]) { std::transform(from, from + 4, to, unit); }   // 0x001B87C8

template <typename Named>
bool same(const Named* a, const Named* b) { return a && b && a->m_name == b->m_name; }

uint32_t frame_at(float time) { return crt::to_u32(canonical(time * 30.0f)); }

// Whether it is past its end. One that loops is brought back instead.
bool is_over(float& time, uint32_t frames, bool loops) {
    const float length = canonical(static_cast<float>(frames) * kFrame);
    if (!(time > length)) return false;
    if (loops) {
        do time = canonical(time - length);
        while (time > length);
        return false;
    }
    time = length;
    return true;
}

// From `most` below 0 to `most` above it.
float drawn(float most) {
    const float share = canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    return canonical(-most + share * (most + most));
}

float held(float x) { return x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x; }

// In 0x0014CFB0.
void draw_color(PooledPicture& picture, const PictureGroupSettings& settings) {
    float color[4];
    std::copy_n(settings.m_color, 4, color);
    if (settings.m_any_brightness > 0.0f) {
        const float more = drawn(settings.m_any_brightness);
        for (int i = 0; i < 3; ++i) color[i] = canonical(color[i] + more);
    }
    for (int i = 0; i < 4; ++i)
        if (settings.m_any_color[i] > 0.0f) color[i] = canonical(drawn(settings.m_any_color[i]) + color[i]);
    std::transform(color, color + 4, color, held);
    take_color(picture.m_color, color);
    take_color(picture.m_color_now, color);
}

template <typename Banks, typename Kept>
void add_to(Banks& banks, const StringId& bank, const Kept& one) {
    auto at = std::ranges::find(banks, bank, [](const auto& each) { return each.m_name; });
    if (at == banks.end()) at = banks.insert(at, {bank, {}});
    at->m_all.push_back(one);
}

template <typename Banks>
auto find_in(const Banks& banks, const StringId& bank, const StringId& name) -> decltype(&banks.front().m_all.front()) {
    for (const auto& each : banks)
        if (each.m_name == bank)
            for (const auto& one : each.m_all)
                if (one.m_name == name) return &one;
    return nullptr;
}

}  // namespace

void MovementPlayer::reset() { *this = MovementPlayer(); }

void MovementPlayer::start(float factor, const PictureMovement* movement, uint32_t frame, uint8_t flags) {
    if (same(m_movement, movement)) return;
    m_movement = movement;
    m_flags = flags;
    m_time = canonical(static_cast<float>(frame) * kFrameToStart);
    m_factor = factor >= 0.0f ? factor : m_usual_factor;
}

uint32_t MovementPlayer::next_frame(float delta, const std::function<bool(const PictureMovement&)>& ended) {
    m_time = canonical(m_time + delta);
    if (is_over(m_time, static_cast<uint32_t>(m_movement->m_places.size()), m_movement->m_loops) && !ended(*m_movement) && m_next && !same(m_movement, m_next)) {
        m_movement = m_next;
        m_flags = 0;
        m_time = 0.0f;
        m_factor = m_usual_factor;
    }
    return frame_at(m_time);
}

void MovementPlayer::step(float delta, float strip_time, bool has_strip, const std::function<bool(const PictureMovement&)>& ended) {
    if (!m_movement) {
        m_shift = {0, 0, 0}, m_size = 1.0f, m_turn = 0, m_alpha = 1.0f;
        return;
    }
    const auto count = static_cast<uint32_t>(m_movement->m_places.size());   // of the one it began the step with, as in the original
    uint32_t frame = has_strip && (m_flags & kByStrip) ? frame_at(strip_time) : next_frame(delta, ended);
    if (frame >= count) frame = count - 1;
    // FIX (A): the original reads past a list that is too short.
    if (frame < m_movement->m_places.size()) m_shift = times(m_movement->m_places[frame], m_factor);
    if (frame < m_movement->m_sizes.size()) m_size = m_movement->m_sizes[frame];
    if (frame < m_movement->m_turns.size()) m_turn = m_movement->m_turns[frame];
    if (frame < m_movement->m_alphas.size()) m_alpha = m_movement->m_alphas[frame];
}

Vector3 PictureCarrier::place() const { return m_entity ? sum(m_entity->place.place(), m_place) : m_place; }

Vector3 PictureCarrier::moved_place() const { return sum(place(), m_shift); }

void PooledPicture::reset() {
    m_index = -1;
    m_carrier = nullptr;
    m_place = {0, 0, 0};
    m_turn = 0;
    m_strip = m_next_strip = nullptr;
    m_strip_time = 0.0f;
    m_size = 1.0f;
    m_shown = m_place_is_own = false;
    m_moves.reset();
    take_color(m_color_now, m_color);
    m_steps = true;
    if (m_drawn) m_drawn->m_across = m_drawn->m_up = 0;
}

void PooledPicture::set_place(const Vector3& place) { m_place = m_carrier && !m_place_is_own ? difference(place, m_carrier->place()) : place; }

void PooledPicture::set_turn(uint8_t turn) { m_turn = m_carrier ? static_cast<uint8_t>(turn - m_carrier->m_turn) : turn; }

void PooledPicture::start_strip(const PictureStrip* strip, uint32_t frame) {
    if (same(m_strip, strip)) return;
    m_strip = strip;
    m_strip_time = canonical(static_cast<float>(frame) * kFrameToStart);
}

void PooledPicture::set_color(const float (&color)[4]) {
    take_color(m_color, color);
    take_color(m_color_now, color);
    m_fade_left = 0.0f;
}

void PooledPicture::set_alpha(float alpha) {
    m_color_now[3] = unit(alpha);
    m_fade_left = 0.0f;
}

void PooledPicture::fade(float seconds, const float (&from)[4], const float (&to)[4], bool show, bool then_hide) {
    m_fade_left = m_fade_length = seconds;
    take_color(m_fade_from, from);
    take_color(m_fade_to, to);
    m_hides_after_fade = then_hide;
    if (show) m_shown = true;
}

void PooledPicture::resize(float factor) {
    if (!(canonical(factor - 0.001f) <= 1.0f) || !(canonical(factor + 0.001f) >= 1.0f)) {
        const auto resized = [factor](int8_t size) { return static_cast<int8_t>(crt::to_s32(canonical(static_cast<float>(size) * factor))); };
        m_drawn->m_across = resized(m_drawn->m_across);
        m_drawn->m_up = resized(m_drawn->m_up);
    }
}

uint32_t PooledPicture::next_frame(float delta) {
    m_strip_time = canonical(m_strip_time + delta * m_strip->m_speed);
    if (is_over(m_strip_time, m_strip->m_count, m_strip->m_loops)) {
        const bool stays = m_group && m_group->m_strip_ended && m_group->m_strip_ended(*this, *m_strip);
        if (!stays && m_next_strip && !same(m_strip, m_next_strip)) {
            m_strip = m_next_strip;
            m_strip_time = 0.0f;
        }
    }
    const uint32_t frame = frame_at(m_strip_time);
    return m_strip->m_count <= frame ? m_strip->m_count - 1 : frame;
}

void PooledPicture::show_frame(uint32_t frame) {
    uint8_t column = static_cast<uint8_t>(frame + m_strip->m_column), row = static_cast<uint8_t>(m_strip->m_row);
    while (column >= m_columns) {
        column = static_cast<uint8_t>(column - m_columns);
        if (++row >= m_rows) row = 0;
    }
    m_drawn->m_column = column;
    m_drawn->m_row = row;
}

void PooledPicture::step_strip(float delta) {
    if (!m_strip) return;
    m_drawn->m_across = static_cast<int8_t>(m_strip->m_across);
    m_drawn->m_up = static_cast<int8_t>(m_strip->m_up);
    resize(m_size);
    resize(m_moves.m_size);
    show_frame(next_frame(delta));
}

void PooledPicture::step_fade(float delta) {
    if (!(m_fade_left > 0.0f)) return;
    m_fade_left = canonical(m_fade_left - delta);
    if (crt::gt_or_nan(m_fade_left, 0.0f)) {
        const float share = canonical(canonical(m_fade_length - m_fade_left) / m_fade_length);
        for (int i = 0; i < 4; ++i) m_color_now[i] = unit(interpolate(m_fade_from[i], m_fade_to[i], share));
        return;
    }
    m_fade_left = 0.0f;
    take_color(m_color_now, m_fade_to);
    if (m_hides_after_fade) m_shown = false;   // from the next step on
}

Vector3 PooledPicture::place() const { return m_place_is_own || !m_carrier ? m_place : sum(m_carrier->place(), m_place); }

Vector3 PooledPicture::place_now() const {
    const Vector3 moved = sum(m_place, m_moves.m_shift);
    if (m_place_is_own || !m_carrier) return moved;
    return sum(m_carrier->moved_place(), times(moved, m_carrier->m_scale));
}

void PooledPicture::step(float delta) {
    if (!is_shown() || !m_steps) {
        m_drawn->m_across = m_drawn->m_up = 0;
        return;
    }
    step_strip(delta);
    step_fade(delta);
    take_color(m_drawn->m_color, m_color_now);
    m_drawn->m_color[3] = canonical(m_moves.m_alpha * m_drawn->m_color[3]);   // as the movement was at the end of the last step
    m_moves.step(delta, m_strip_time, m_strip != nullptr,
                 [this](const PictureMovement& its) { return m_group && m_group->m_movement_ended && m_group->m_movement_ended(*this, its); });
    m_drawn->m_at = place_now();
    m_drawn->m_turn = static_cast<uint8_t>(m_moves.m_turn + m_turn + (m_carrier ? m_carrier->m_turn : 0));
}

void PictureGroup::step(float delta) {
    if (!m_held || !m_on) return;
    for (PooledPicture& each : m_pictures) each.step(delta);
    m_held->give(m_drawn.data(), static_cast<uint32_t>(m_drawn.size()));
}

void PictureGroup::turn(bool to_on) {
    if (m_held) m_held->m_object.set_on(to_on);
    m_on = to_on;
}

void PictureGroup::reset() {
    if (m_held) m_held->m_object.set_on(false);
    for (PooledPicture& each : m_pictures) each.reset();
}

int32_t PicturePool::add(const StringId& texture, const PictureGroupSettings& settings) {
    if (settings.m_count == 0 || texture.empty() || settings.m_columns == 0 || settings.m_rows == 0) return -1;
    auto made = std::make_unique<PictureGroup>();
    made->m_on = settings.m_on;
    made->m_pictures.resize(settings.m_count);
    made->m_drawn.resize(settings.m_count);
    made->m_held.reset(hold_billboards(texture, kPassWorld));
    if (!made->m_held) return -1;
    BillboardItem& item = *made->m_held->m_object.m_item;
    item.m_piece[0] = canonical(1.0f / static_cast<float>(settings.m_columns));
    item.m_piece[1] = canonical(1.0f / static_cast<float>(settings.m_rows));
    item.m_are_boxes = settings.m_are_boxes;
    item.set_room(settings.m_count);
    item.set_adds(settings.m_adds);
    item.set_depth_test(settings.m_depth_test);
    item.m_turned = settings.m_turned;
    made->m_held->m_object.set_on(false);
    item.m_node.m0C = m_next_order++ & 0xFF;
    for (uint32_t i = 0; i < settings.m_count; ++i) {
        PooledPicture& picture = made->m_pictures[i];
        picture.m_group = made.get();
        picture.m_index = static_cast<int32_t>(i);
        picture.m_columns = settings.m_columns;
        picture.m_rows = settings.m_rows;
        draw_color(picture, settings);
        picture.m_drawn = &made->m_drawn[i];
        take_color(picture.m_drawn->m_color, settings.m_color);
    }
    made->m_id = static_cast<int32_t>(m_groups.size());
    m_groups.push_back(std::move(made));
    return m_groups.back()->m_id;
}

PictureGroup* PicturePool::group(int32_t id) const {
    return id >= 0 && static_cast<size_t>(id) < m_groups.size() ? m_groups[static_cast<size_t>(id)].get() : nullptr;
}

void PicturePool::add_strip(const StringId& bank, const PictureStrip& strip) { add_to(m_strips, bank, strip); }
void PicturePool::add_movement(const StringId& bank, const PictureMovement& movement) { add_to(m_movements, bank, movement); }
const PictureStrip* PicturePool::strip(const StringId& bank, const StringId& name) const { return find_in(m_strips, bank, name); }
const PictureMovement* PicturePool::movement(const StringId& bank, const StringId& name) const { return find_in(m_movements, bank, name); }

void PicturePool::end() {
    m_groups.clear();
    m_strips.clear();
    m_movements.clear();
}

void PicturePool::step(float delta) {
    for (const std::unique_ptr<PictureGroup>& each : m_groups)
        if (each) each->step(delta);
}

void PicturePool::drop(int32_t id) {
    if (id >= 0 && static_cast<size_t>(id) < m_groups.size()) m_groups[static_cast<size_t>(id)].reset();
}

void PicturePool::drop_strips(const StringId& bank) {
    std::erase_if(m_strips, [&](const Bank<PictureStrip>& each) { return each.m_name == bank; });
}

PicturePool& picture_pool() {
    static PicturePool pool;
    return pool;
}

}  // namespace msr::game
