#include "game/camera/boss_camera.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/math/interpolate.h"
#include "game/reflection/declare.h"
#include "game/sound/game_music.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/menus/metroid_radar.h"
#include "game/world/boss_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_music.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kBallUp = 0x1.529fb2p+6f;            // 84.656, the ball's place is at her feet
constexpr float kBeside = 250.0f, kAbove = 200.0f, kBelow = 100.0f;
constexpr float kWidthByHeight = 0x1.aaaaaap+0f;     // 1.6666666
constexpr float kDegree = 0x1.1df46ap-6f;

const Vector3 kSpeed{0.5f, 0.25f, 1.0f};             // at 0x0078E388

const StringId& knock_back() {
    static const StringId kName("METROID_KNOCK_BACK");
    return kName;
}

Vector3 matrix_place(const CEntity& of) {
    const auto& rows = of.place.m_matrix.rows;
    return {rows[0][3], rows[1][3], rows[2][3]};
}

const CBossAIComponent* boss_ai(const CEntity* boss) { return boss ? dynamic_cast<const CBossAIComponent*>(boss->way(msr::game::Way::kAI)) : nullptr; }

}  // namespace

constinit CClass CBossCameraCtrl::s_class = a_class<CBossCameraCtrl, CCameraBoundaryCtrl>("CBossCameraCtrl");

bool CBossCameraCtrl::is_dead_boss() const {
    const CLifeComponent* const life = boss() ? life_of(*boss()) : nullptr;
    return life && life->is_dead();
}

void CBossCameraCtrl::watch(CEntity* wanted) {
    if (boss() == wanted) return;
    m_boss = EntityHandle(wanted);
    if (wanted && life_of(*wanted)) m_boss_is_dead = is_dead_boss();
}

void CBossCameraCtrl::begin(CameraObject& camera) {
    CCameraBoundaryCtrl::begin(camera);
    m_samus_at = m_boss_at = m_samus_size = m_boss_size = m_most = m_least = {0, 0, 0};
    m_room_left = m_room_right = m_room_below = m_room_above = 0;
    m_boss_is_dead = false;
    m_distance_speed = 1.0f;
    m_share = 0.015f;
    if (const CEntity* const its = boss(); its && dynamic_cast<const CBossAIComponent*>(its->way(game::Way::kAI))) look_for_metroids(true);   // @ 0x002E87CC
    m_distance = m_wants_distance = find_distance();
    if (const Vector3 at = camera.m_object.place(); at.z < 3000.0f) m_followed.x = at.x, m_followed.y = at.y, m_distance = at.z;
    const Vector3& ahead = camera.m_object.m_view->m_ahead;
    constexpr float kStraight = 0.0001f;
    if (m_distance < 1000.0f || std::fabs(ahead.x) > kStraight || std::fabs(ahead.y) > kStraight) m_distance_speed = 20.0f;
}

void CBossCameraCtrl::end() {
    CCameraBoundaryCtrl::end();
    if (is_music_of(sound::MusicState::kCombat)) ask_for_music(sound::MusicState::kRelax);
    m_boss_is_dead = false;
}

bool CBossCameraCtrl::is_over() const {
    const CEntity* const its = boss();
    if (m_enabled && its && !is_dead_boss()) return false;           // left out: a boss's AI may let it be over earlier (vtable +0x174), and none that is ported does
    return !its || !its->way(msr::game::Way::kAnimation) || !action_has(*its, "Ignore Boss Camera Finished");
}

void CBossCameraCtrl::came() {
    if (const CEntity* const its = boss()) fights_boss(*its);
    ask_for_music(sound::MusicState::kCombat);
}

void CBossCameraCtrl::went() {
    fights_nobody();
    if (is_music_of(sound::MusicState::kCombat)) ask_for_music(sound::MusicState::kRelax);
    stop_shaking_camera(knock_back());
}

void CBossCameraCtrl::start_over() {
    const CEntity* const samus = game_entities().m_player.get();
    if (samus) m_followed = m_wants_to_follow = seen_place(*samus);   // FIX (A): the original reads through null without her
    m_distance_speed = 1.0f;
}

void CBossCameraCtrl::look_for() {
    if (m_part) m_wanted.depth = wanted_depth();
}

void CBossCameraCtrl::find_samus(const CEntity& samus) {
    m_samus_at = seen_place(samus);
    if (dynamic_cast<const CMorphBallMovement*>(samus.way(msr::game::Way::kMovement))) m_samus_at.y = canonical(m_samus_at.y + kBallUp);
    m_samus_size = {samus.mCC.x, canonical(samus.mD8 + samus.mCC.y), samus.mCC.z};
}

void CBossCameraCtrl::find_boss(const CEntity& its) {
    m_boss_at = matrix_place(its);
    m_boss_size = its.mCC;
    m_boss_at.y = canonical(its.mD8 + m_boss_at.y);
    const CBossAIComponent* const ai = boss_ai(&its);
    const auto* const settings = ai ? static_cast<const CCharClassBossAIComponent*>(ai->own()) : nullptr;
    if (!settings) return;
    const Bounds3 box = settings->fight_box(its);
    const auto size = [](float least, float most) { return canonical(most - least); };
    const auto middle = [](float least, float most) { return canonical(canonical(least + most) * 0.5f); };
    m_boss_size = {size(box.least.x, box.most.x), size(box.least.y, box.most.y), size(box.least.z, box.most.z)};
    m_boss_at = {middle(box.least.x, box.most.x), middle(box.least.y, box.most.y), middle(box.least.z, box.most.z)};
}

// Beside Samus as much as 250, or as far as a line goes until it meets one of the camera's regions. A boss with a floor or a ceiling (its AI's vtable +0x178, +0x17C) has these in view too.
CBossCameraCtrl::Room CBossCameraCtrl::find_space() {
    const float half = m_samus_size.x * 0.5f;
    const auto room = [&](float to) {
        const float side = canonical(m_samus_at.x + to * half);
        SegmentShape way;
        way.m_from = {canonical(m_samus_at.x + canonical(to * m_samus_size.x) * 0.5f), m_samus_at.y};
        way.m_to = {canonical(m_samus_at.x + to * canonical(kBeside + half)), m_samus_at.y};
        NearestTouch met({way.m_from.x, way.m_from.y, m_samus_at.z});
        if (!g_level_shapes || !g_level_shapes->m_camera_space.test_shape(kCameraRed, way, place_and_scale({0, 0, 0}, {1, 1, 1}), &met)) return kBeside;   // FIX (A): without a level the original reads through null
        return std::fabs(canonical(side - met.m_touch.m_contact.m_at.x));
    };
    const CBossAIComponent* const ai = boss_ai(boss());
    const bool has_more = !ai || ai->camera_shows_more();
    const Room its{room(-1.0f), room(1.0f), has_more ? kBelow : 0.0f, has_more ? kAbove : 0.0f};
    const float across = m_boss_size.x * 0.5f, up = m_boss_size.y * 0.5f, half_up = m_samus_size.y * 0.5f;
    m_most.x = std::max(canonical(m_samus_at.x + canonical(its.right + half)), canonical(m_boss_at.x + across));
    m_most.y = std::max(canonical(m_samus_at.y + canonical(its.above + half_up)), canonical(m_boss_at.y + up));
    m_least.x = std::min(canonical(canonical(m_samus_at.x - half) - its.left), canonical(m_boss_at.x - across));
    m_least.y = std::min(canonical(canonical(m_samus_at.y - half_up) - its.below), canonical(m_boss_at.y - up));
    if (ai) {
        if (const auto floor = ai->camera_floor()) m_least.y = std::min(m_least.y, *floor);
        if (ai->m_ceiling) m_most.y = std::max(m_most.y, ai->m_ceiling->at.y);
    }
    return its;
}

float CBossCameraCtrl::reach() const {
    return std::max(canonical(kUnminded.x + (m_most.x - m_least.x) * 0.5f), canonical(canonical(kUnminded.y + (m_most.y - m_least.y) * 0.5f) * kWidthByHeight));
}

float CBossCameraCtrl::find_distance() {
    const auto* const shown = static_cast<const CLogicCamera*>(m_level_camera.get());
    const CEntity* const samus = game_entities().m_player.get();
    if (!m_part || !shown || !samus || !boss()) return 0;
    find_samus(*samus);
    if (const auto* const moves = dynamic_cast<const CCharacterMovement*>(samus->way(msr::game::Way::kMovement)); moves && moves->real_speed.y < 0) {
        m_distance_speed = 100.0f;
        m_share = 0.5f;
    }
    find_boss(*boss());
    find_space();
    const float wanted = canonical(reach() / crt::f32_tan(m_part->m_field * 0.5f * kDegree));
    return wanted <= shown->min_extra_z_distance ? shown->min_extra_z_distance : wanted >= shown->max_extra_z_distance ? shown->max_extra_z_distance : wanted;
}

void CBossCameraCtrl::near_dead_boss(float delta) {
    constexpr float kThere = 0.1f, kLeast = 0x1.ccccccp+0f;          // 1.8
    const float x = canonical(m_boss_at.x - m_followed.x), y = canonical(m_boss_at.y - m_followed.y);
    if (std::fabs(x) <= kThere && std::fabs(y) <= kThere) return;
    const float by = 1.0f / (std::sqrt(x * x + y * y) + 0.0001f);
    const Vector3 way{canonical(x * by), canonical(y * by), 0};
    if (m_goes_by > 0) {
        m_goes_by = canonical(m_goes_by - canonical(m_goes_less * delta));
        if (!(m_goes_by > kLeast)) m_goes_by = kLeast;
    }
    m_wants_to_follow = {canonical(m_followed.x + canonical(way.x * m_goes_by) * delta), canonical(m_followed.y + canonical(way.y * m_goes_by) * delta), m_followed.z};
    if (way.x * (m_boss_at.x - m_wants_to_follow.x) + way.y * (m_boss_at.y - m_wants_to_follow.y) < 0) m_wants_to_follow.x = m_boss_at.x, m_wants_to_follow.y = m_boss_at.y;
}

void CBossCameraCtrl::look(float delta) {
    const auto* const shown = static_cast<const CLogicCamera*>(m_level_camera.get());
    const CEntity* const samus = game_entities().m_player.get();
    if (!m_part || !shown || !samus || !boss()) return;
    find_samus(*samus);
    find_boss(*boss());
    const Room room = find_space();
    m_room_left = room.left, m_room_right = room.right, m_room_below = room.below, m_room_above = room.above;
    m_most.z = m_least.z = m_samus_at.z;
    m_wants_to_follow = {canonical(canonical(m_least.x + m_most.x) * 0.5f), canonical(canonical(m_least.y + m_most.y) * 0.5f), m_samus_at.z};
    const float before = m_wants_distance, wide = reach();

    if (is_dead_boss()) {
        if (!m_boss_is_dead) {
            m_boss_is_dead = true;
            const Vector3 to{canonical(m_boss_at.x - m_samus_at.x), canonical(m_boss_at.y - m_samus_at.y), canonical(m_boss_at.z - m_samus_at.z)};
            const float far = canonical(std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z));
            shake_camera(knock_back(), {canonical(to.x / far), canonical(to.y / far), canonical(to.z / far)});
            m_nears_by = m_nears_less = far;
            m_goes_by = canonical(far * 1.8f);
            m_goes_less = canonical(m_goes_by * 0.5f);
        }
        if (m_nears_by > 0) m_nears_by = std::max(canonical(m_nears_by - m_nears_less * delta), 0.0f);
        m_wants_distance = canonical(m_wants_distance - delta * m_nears_by);
        m_samus_at = m_boss_at;
        m_samus_size = m_boss_size;
    } else {
        const float wanted = canonical(wide / crt::f32_tan(m_part->m_field * 0.5f * kDegree));
        m_wants_distance = wanted <= shown->min_extra_z_distance ? shown->min_extra_z_distance : wanted >= shown->max_extra_z_distance ? shown->max_extra_z_distance : wanted;
    }

    if (m_boss_is_dead) {
        near_dead_boss(delta);
    } else if (const float most = shown->max_extra_z_distance; canonical(m_wants_distance - 0.001f) <= most && most <= canonical(m_wants_distance + 0.001f)) {
        // As far as it gets away, it is Samus who stays in view.
        Vector3& to = m_wants_to_follow;
        const Corners seen = seen_from({to.x, to.y, canonical(to.z + m_wants_distance)}, to.z);
        std::ranges::copy(seen, m_seen);
        const float half = m_samus_size.x * 0.5f, half_up = m_samus_size.y * 0.5f;
        const float left = canonical(canonical(m_samus_at.x - half) - room.left), right = canonical(m_samus_at.x + canonical(room.right + half));
        const float low = canonical(canonical(m_samus_at.y - half_up) - room.below), high = canonical(m_samus_at.y + canonical(room.above + half_up));
        const Vector3 &lowest = seen[kLeftBottom], &highest = seen[kRightTop];
        if (lowest.x > left) to.x = canonical(to.x - canonical(lowest.x - left));
        else if (highest.x < right) to.x = canonical(to.x + canonical(right - highest.x));
        if (lowest.y > low) to.y = canonical(to.y - canonical(lowest.y - low));
        else if (highest.y < high) to.y = canonical(to.y + canonical(high - highest.y));
    }

    // It goes to its distance faster and faster, as long as that stays on the same side.
    constexpr float kFaster = 0x1.066666p+0f;        // 1.025
    const auto held = [](float speed) { return speed > 1.0f ? std::min(speed, 1000.0f) : 1.0f; };
    if (before <= m_wants_distance && m_distance <= before) m_distance_speed = held(canonical(m_distance_speed * (kFaster + wide * 0.0001f)));
    else if (m_wants_distance <= before && m_distance > before) m_distance_speed = held(canonical(m_distance_speed * kFaster));
    else if (m_wants_distance > m_distance) m_distance_speed = 10.0f;
    else if (m_wants_distance < m_distance) m_distance_speed = 5.0f;
}

void CBossCameraCtrl::come_nearer(float delta, bool jumps) {
    CCameraBoundaryCtrl::come_nearer(delta, jumps);
    look(delta);
    if (jumps) return be_there();
    const auto go = [](float& x, float to, float share) { x = canonical(interpolate(x, to, share)); };
    const auto off = [](float x, float to) { return std::fabs(x - to); };
    go(m_followed.x, m_wants_to_follow.x, off(m_followed.x, m_wants_to_follow.x) * delta * (kSpeed.x * m_share));
    go(m_followed.y, m_wants_to_follow.y, off(m_followed.y, m_wants_to_follow.y) * delta * (kSpeed.y * m_share));
    go(m_followed.z, m_wants_to_follow.z, off(m_followed.z, m_wants_to_follow.z) * delta * (kSpeed.z * m_share));
    go(m_distance, m_wants_distance, canonical(off(m_distance, m_wants_distance) * 0.00005f) * canonical(m_distance_speed * delta));
    const float share = canonical(m_share * 0x1.066666p+0f);
    m_share = share <= 0 ? 0.0f : share >= 1.0f ? 1.0f : share;
}

}  // namespace msr::game
