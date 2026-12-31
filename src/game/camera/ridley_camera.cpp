#include "game/camera/ridley_camera.h"

#include <bit>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/screen_point.h"
#include "game/math/ease.h"
#include "game/math/interpolate.h"
#include "game/reflection/declare.h"
#include "game/world/all_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/interpolation_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/special_energy_component.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kSlowFor = 0.85f, kShownFor = 1.0f;   // seconds
constexpr float kPi = std::numbers::pi_v<float>, kPart = 0x1.6c16c2p-8f;   // one in 180

// As the original asks: of the bits.
bool is_under(float a, float b) { return std::bit_cast<int32_t>(a) < std::bit_cast<int32_t>(b); }

// No farther than that from where it was.
Vector3 near(const Vector3& from, const Vector3& to) {
    constexpr float kMost = 50.0f;
    const float x = canonical(to.x - from.x), y = canonical(to.y - from.y), z = canonical(to.z - from.z), far = canonical(std::sqrt(x * x + y * y + z * z));
    if (std::bit_cast<int32_t>(far) <= std::bit_cast<int32_t>(kMost)) return to;
    const float by = canonical(1.0f / canonical(far + 0x1.a36e2ep-14f));
    return {canonical(from.x + canonical(canonical(x * by) * kMost)), canonical(from.y + canonical(canonical(y * by) * kMost)), canonical(from.z + canonical(canonical(z * by) * kMost))};
}

}  // namespace

constinit CClass CRidleyPresetChangeCameraCtrl::s_class = a_class<CRidleyPresetChangeCameraCtrl, CCameraBoundaryCtrl>("CRidleyPresetChangeCameraCtrl");

void CRidleyPresetChangeCameraCtrl::begin(CameraObject& camera) {
    m_is_over = m_saw_drops = m_goes_back = m_aeion_is_full = m_was_shown = false;
    m_share = m_aeion_before = 0;
    if (const CSpecialEnergyComponent* const aeion = aeion_of_player()) m_aeion_before = aeion->amount();
    CCameraBoundaryCtrl::begin(camera);
}

void CRidleyPresetChangeCameraCtrl::end() {
    CCameraBoundaryCtrl::end();
    flying_drops().m_keeps_to_slow_motion = true;
    turn_ai_on();
    if (!m_was_shown) tell_ridley();
}

void CRidleyPresetChangeCameraCtrl::start_over() {
    m_to_middle = {0, 0, 0};
    if (const CEntity* const her = game_entities().m_player.get()) m_followed = m_wants_to_follow = seen_place(*her);
    m_distance = 0;
}

void CRidleyPresetChangeCameraCtrl::tell_ridley() {
    const CEntity* const ridley = m_ridley.get();
    auto* const ai = ridley && ridley->way(game::Way::kAnimation) ? dynamic_cast<CRidleyAIComponent*>(ridley->way(game::Way::kAI)) : nullptr;
    if (ai) m_was_shown = ai->m_stage_was_seen = true;
}

// The first Aeion that she takes meanwhile fills all she has room for, and only then is his stage's scene due.
void CRidleyPresetChangeCameraCtrl::step(float delta) {
    CCameraBoundaryCtrl::step(delta);
    if (m_aeion_is_full) {
        if (canonical(canonical(m_time - kSlowFor) - kShownFor) >= 0) tell_ridley();
        return;
    }
    CSpecialEnergyComponent* const aeion = aeion_of_player();
    if (!aeion) return;
    if (aeion->amount() > m_aeion_before) aeion->set_amount(aeion->most());
    else if (aeion->most() != m_aeion_before) return;
    m_aeion_is_full = true;
}

void CRidleyPresetChangeCameraCtrl::look_for() {
    const CEntity* const her = game_entities().m_player.get();
    if (!m_part || !her) return;
    if (is_under(m_time, kSlowFor)) show_drops(*her);
    else go_back();
}

void CRidleyPresetChangeCameraCtrl::show_drops(const CEntity& her) {
    constexpr float kWidthByHeight = 0x1.aaaaaap+0f;   // @ 0x001B2650
    constexpr float kDropsFrom = 0.17f, kDropsTo = 0.425f;
    g_game->ease_speed(0.2f, 0);
    flying_drops().m_keeps_to_slow_motion = is_under(kDropsFrom, m_time) && !is_under(kDropsTo, m_time);

    Bounds3 box{{0, 0, 0}, {0, 0, 0}};
    if (!flying_drops().find_bounds(box)) return;
    if (m_saw_drops) {                               // to the left and down it only grows
        if (m_drops.least.x < box.least.x) box.least.x = m_drops.least.x;
        if (m_drops.least.y < box.least.y) box.least.y = m_drops.least.y;
        box = {near(m_drops.least, box.least), near(m_drops.most, box.most)};
    }
    const float half = canonical(canonical(canonical(m_part->m_field * kPi) * kPart) * 0.5f);
    const float across = canonical(canonical(canonical(box.most.x - box.least.x) * 0.5f) / crt::f32_tan(half));
    const float up_field = field_down(canonical(canonical(half * 180.0f) * 0x1.45f306p-2f), kWidthByHeight);
    const float up = canonical(canonical(canonical(box.most.y - box.least.y) * 0.5f) / crt::f32_tan(canonical(canonical(up_field * kPi) * kPart)));
    m_wants_distance = across > up ? across : up;
    m_wanted.direction = {0, 0, 1};
    const Vector3 at = her.place.place();
    const auto middle = [](float a, float b) { return canonical(canonical(a + b) * 0.5f); };
    m_to_middle = {canonical(middle(box.least.x, box.most.x) - at.x), canonical(middle(box.least.y, box.most.y) - at.y), canonical(middle(box.least.z, box.most.z) - at.z)};
    m_wants_to_follow = at;
    m_wanted.depth = wanted_depth();
    m_saw_drops = true;
    m_drops = box;
}

// FIX (A): once the last of those behind it ends as it is asked, that one is left out; the original reads on through null.
void CRidleyPresetChangeCameraCtrl::go_back() {
    if (!m_goes_back) {
        g_game->ease_speed(1.0f, 0);
        m_goes_back = true;
        m_from = m_wanted;
    }
    const float since = canonical(m_time - kSlowFor);
    m_share = msr::ease(since > 0 ? since < 1.0f ? since : 1.0f : 0.0f);

    CCameraCtrl* next = m_part->next();
    for (CCameraCtrl* asked = nullptr; next && next != asked;) {
        asked = next;
        asked->aim(0, true);
        if (asked->is_over()) next = m_part->next();
    }
    if (!next) return;
    next->aim(0, true);
    const CameraStand& to = next->m_wanted;
    m_wanted = {by_sine(m_share, m_from.position, to.position), by_sine(m_share, m_from.direction, to.direction), by_sine(m_share, m_from.field, to.field), by_sine(m_share, m_from.roll, to.roll), by_sine(m_share, m_from.depth, to.depth)};
}

void CRidleyPresetChangeCameraCtrl::come_nearer(float delta, bool jumps) {
    CCameraBoundaryCtrl::come_nearer(delta, jumps);
    const float by = canonical(delta * 1000.0f);
    const auto nearer = [by](float& from, float to) { from = interpolate(from, to, canonical(std::fabs(canonical(from - to)) * by)); };
    nearer(m_followed.x, m_wants_to_follow.x), nearer(m_followed.y, m_wants_to_follow.y), nearer(m_followed.z, m_wants_to_follow.z);
    nearer(m_distance, m_wants_distance);
}

void CRidleyPresetChangeCameraCtrl::look_at_followed(bool jumps) {
    if (is_under(m_time, kSlowFor)) return CCameraBoundaryCtrl::look_at_followed(jumps);
    const auto go_there = [this] { m_now.position = m_wanted.position, m_now.direction = m_wanted.direction; };
    Vector3 target = m_followed;
    if (jumps) go_there();
    if (m_keeps_to_region) keep_inside(target);
    if (jumps) go_there();
    m_last_wanted = m_wanted.position;
}

Vector3 CRidleyPresetChangeCameraCtrl::target_offset() const { return is_under(m_time, kSlowFor) ? m_to_middle : Vector3{0, 0, 0}; }

Vector3 CRidleyPresetChangeCameraCtrl::eye_offset() const {
    if (!is_under(m_time, kSlowFor)) return {0, 0, 0};
    return {m_to_middle.x, m_to_middle.y, canonical(m_distance + m_to_middle.z)};
}

}  // namespace msr::game
