#include "game/camera/dna_camera.h"

#include "game/camera/camera_component.h"
#include "game/camera/framing.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/math/ease.h"
#include "game/reflection/declare.h"
#include "game/world/entity_lists.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kEases = 1.5f;                       // seconds, both ways
constexpr float kUntil = 1.9f;                       // until it looks at the middle
constexpr float kLess = 200.0f;                      // that it looks less deep than they are away

float within(float least, float most, float at) { return at <= least ? least : at >= most ? most : at; }

// Asking for them may have it find them.
Vector3 angles_of(const CEntity& entity) {
    ObjectPlace place = entity.place;
    return place.angles();
}

// Slower toward the end.
float along_sine(float from, float to, float share) {
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    if (share < 0) return from;
    const float up = crt::f32_sin(canonical(share * 0x1.921fb6p+0f));
    return canonical(canonical(canonical(1.0f - up) * from) + canonical(to * up));
}

}  // namespace

constinit CClass CADNCameraCtrl::s_class = a_class<CADNCameraCtrl, CCameraBoundaryCtrl>("CADNCameraCtrl");

void CADNCameraCtrl::end() {
    CCameraBoundaryCtrl::end();
    m_wanted.field = m_part->m_field;
}

void CADNCameraCtrl::came() {
    m_is_over = m_goes_back = false;
    m_goes_back_since = m_from_distance = m_from_field = 0;
    m_from = {0, 0, 0};
    m_wanted.field = m_part->m_field;
}

void CADNCameraCtrl::start_over() {
    if (const CEntity* const dna = m_dna.get()) m_followed = m_wants_to_follow = dna->place.place();
}

void CADNCameraCtrl::follow(CEntity* dna) {
    m_dna = EntityHandle(dna);
    m_follows_since = g_clock->seconds_since_start();
}

void CADNCameraCtrl::see_both(CEntity* whom) {
    follow(whom);
    m_follows_since = canonical(m_follows_since - kUntil);
}

void CADNCameraCtrl::go_back() {
    if (m_goes_back) return;
    m_goes_back = true;
    m_goes_back_since = g_clock->seconds_since_start();
    m_from_distance = m_wants_distance;
    m_from = m_wants_to_follow;
    if (m_camera) m_from_field = m_camera->m_object.m_view->m_field;   // FIX (A): the original reads through null without the camera
}

float CADNCameraCtrl::distance() const {
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return 1500.0f;
    const Vector3 at = player->place.place();
    const float middle = canonical(player->mD8 + at.y), wide = canonical(player->mCC.x * 0.5f), tall = canonical(player->mCC.y * 0.5f);
    framing::Extent across{canonical(at.x - wide), canonical(at.x + wide)}, up{canonical(middle - tall), canonical(middle + tall)};
    if (const CEntity* const dna = m_dna.get()) {
        const Vector3 its = dna->place.place();
        const float its_middle = canonical(dna->mD8 + its.y), its_wide = canonical(dna->mCC.x * 0.5f), its_tall = canonical(dna->mCC.y * 0.5f);
        across.take(canonical(its.x + its_wide)), across.take(canonical(its.x - its_wide));
        up.take(canonical(its_middle + its_tall)), up.take(canonical(its_middle - its_tall));
    }
    return framing::distance_for(across, up, m_part->m_field);
}

void CADNCameraCtrl::look_for() {
    const CEntity *const player = game_entities().m_player.get(), *const dna = m_dna.get();
    if (!player) return;                             // FIX (A): the original reads through null
    const float now = g_clock->seconds_since_start();
    if (m_goes_back) return look_back(*player, now);
    if (!dna) return;
    constexpr float kNearest = 500.0f, kDnaFirst = 0.75f, kDnaLeast = 0.5f;
    const float since = canonical(now - m_follows_since);
    const float farther = within(0, 1.0f, canonical(since / kEases));
    m_wants_distance = canonical(kNearest + canonical(canonical(canonical(distance() + 300.0f) - kNearest) * farther));
    // It looks at the DNA at first, then more and more at the middle between the two.
    float share = within(kDnaLeast, kDnaFirst, canonical(kDnaFirst - canonical(since * 0.5f)));
    const float left = within(0, 1.0f, canonical(canonical(kUntil - since) / kEases));
    const float twice = canonical(left * 2.0f);
    const float eased = std::bit_cast<int32_t>(left) < 0x3F000000 ? canonical(twice * left) : canonical(canonical(canonical(left * 4.0f) - canonical(twice * left)) - 1.0f);
    share = canonical(share + canonical(canonical(1.0f - share) * eased));
    const float rest = canonical(1.0f - share);
    const Vector3 its = dna->place.place(), hers = player->place.place();
    const auto between = [&](float a, float b) { return canonical(canonical(a * share) + canonical(b * rest)); };
    m_wants_to_follow = {between(its.x, hers.x), between(its.y, hers.y), between(its.z, hers.z)};
    m_wanted.depth = wanted_depth(dna, kLess);
}

void CADNCameraCtrl::look_back(const CEntity& player, float now) {
    constexpr float kDistance = 350.0f, kField = 25.0f, kWaits = 0.5f;
    constexpr Vector3 kRight{8.0f, 0x1.d9eb86p+5f, 0}, kLeft{0x1.cf5c28p+1f, 0x1.9770a4p+5f, 0};   // 59.24; 3.62 and 50.93
    const Vector3& beside = crt::ge_or_nan(angles_of(player).y, 0) ? kRight : kLeft;
    const Vector3 at = player.place.place();
    float since = canonical(canonical(now - m_goes_back_since) - kWaits);
    if (since < 0) since = 0;
    const float share = msr::ease(within(0, 1.0f, canonical(since / kEases)));
    m_wants_distance = along_sine(m_from_distance, kDistance, share);
    m_wanted.field = along_sine(m_from_field, kField, share);
    const auto go = [&](float from, float to, float more) { return canonical(from + along_sine(0, canonical(canonical(to + more) - from), share)); };
    m_wants_to_follow = {go(m_from.x, at.x, beside.x), go(m_from.y, at.y, beside.y), go(m_from.z, at.z, beside.z)};
    m_wanted.depth = wanted_depth(&player, kLess);
}

void CADNCameraCtrl::come_nearer(float delta, bool jumps) {
    CCameraBoundaryCtrl::come_nearer(delta, jumps);
    if (jumps) return be_there();
    const float by = canonical(delta * 5.0f);
    using framing::nearer;
    m_followed = {nearer(m_followed.x, m_wants_to_follow.x, by), nearer(m_followed.y, m_wants_to_follow.y, by), nearer(m_followed.z, m_wants_to_follow.z, by)};
    m_distance = nearer(m_distance, m_wants_distance, by);
}

}  // namespace msr::game
