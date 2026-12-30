#include "game/world/diggernaut_ring.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/camera/camera_component.h"
#include "game/camera/diggernaut_camera.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/surroundings.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr int32_t kLastStage = 2;
constexpr float kNoLight[4] = {0, 0, 0, 0};
constexpr float kWholeTurn = 0x1.921fb6p+2f, kThird = 0x1.0c1524p+1f, kHalfPi = std::numbers::pi_v<float> / 2;
constexpr float kDarkens = 0.3f;                     // seconds

const StringId kLight("MP_ManicMtl00_15"), kHeld("headringdc"), kSmall("headringsmall"), kBig("headringbig");
const StringId kBombMarks[] = {StringId("headbombup"), StringId("headbombright"), StringId("headbombleft")};   // of the big ring's contacts

// As the original asks some of them: of the bits, so that a NaN is over any number.
bool is_over(float a, float b) { return std::bit_cast<int32_t>(a) > std::bit_cast<int32_t>(b); }

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
Vector3 one_long(const Vector3& v) { return scaled(v, canonical(1.0f / canonical(canonical(std::sqrt(dot(v, v))) + 0.0001f))); }
Vector3 bent(const Vector3& v, float angle) {        // @ 0x00246584
    const Vector2 way = turned(Vector2{v.x, v.y}, angle);
    return {way.x, way.y, v.z};
}

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }
DrawnModel* model_of(const CEntity& entity) {
    CComponent* const its = entity.way(Way::kModelUpdater);
    return its ? its->drawn_model() : nullptr;
}

// Which of the contacts the bomb is at, or -1.
int contact_at(const DiggernautRing::Part& ring, const Vector3& bomb) {
    constexpr float kNear = 0.95f;                   // the cosine of the angle between
    const Vector3 toward = one_long({canonical(bomb.x - ring.m_at.x), canonical(bomb.y - ring.m_at.y), 0});
    for (int i = 0; i < 3; ++i)
        if (is_over(dot(ring.m_toward[i], toward), kNear)) return i;
    return -1;
}

// It looks back from the contact to the ring's middle. FIX (A): without such an effect the original writes through null.
void place_effect(CFXComponent& effects, const StringId& name, const Vector3& at, const Vector3& from, float leans) {
    HeldEffect* const its = effects.effect(name);
    if (!its || !its->m_object.particles()) return;
    const Vector3 way = one_long({canonical(from.x - at.x), canonical(from.y - at.y), canonical(from.z - at.z)});
    float angle = crt::f32_atan2(way.y, way.x);
    if (angle < 0) angle = canonical(angle + kWholeTurn);
    its->set_place(at);
    its->set_angles({0, leans, angle});
}

}  // namespace

void DiggernautRing::renew() {
    m_camera_began = m_is_stopped = false;
    m_lightning_clock = m_angle = m_rests_for = m_dies_in = 0;
    m_lightning_step = -1;
    for (Part* const each : {&m_small, &m_big}) std::ranges::fill(each->m_darkens_in, 0.0f);
}

bool DiggernautRing::all_gone() const {
    const auto is_there = [](bool there) { return there; };
    return std::ranges::none_of(m_small.m_there, is_there) && std::ranges::none_of(m_big.m_there, is_there);
}

void CManicMinerBotAIComponent::step_lightning(float delta) {
    struct Change { float at; bool on; };
    static constexpr Change kChanges[] = {{0, false}, {1.35f, true}, {5.25f, false}, {9.15f, true}, {13.05f, false}, {16.95f, true}, {20.85f, false}, {23.4f, false}};   // @ 0x00787D10
    constexpr float kHardly = 0.001f, kWarnsFor = 1.0f, kLowest = 0x1.2d97c8p+2f, kBlinks = 0x1.5fdbcp+4f;   // three quarters of a turn, and three and a half
    const JointControl* const held = joint_control(kHeld);
    DrawnModel* const model = model_of(*entity);
    if (const float share = held ? held->m04 : 0.0f; !crt::gt_or_nan(canonical(share - kHardly), 0) && !crt::lt_or_nan(canonical(share + kHardly), 0)) {   // the camera for it didn't begin yet
        set_lightning(false, true);
        if (model) model->set_mix_color(kLight, 0, m_own_light);
        m_ring.m_lightning_clock = 0;
        m_ring.m_lightning_step = 0;
        return;
    }
    if (m_ring.m_is_stopped) return;
    float& clock = m_ring.m_lightning_clock;
    clock = canonical(clock + delta);
    if (const float whole = std::end(kChanges)[-1].at; clock > whole) clock = canonical(clock - whole);
    const int32_t next = int32_t(uint32_t(m_ring.m_lightning_step + 1) % std::size(kChanges));
    const Change& change = kChanges[next];
    if (!crt::gt_or_nan(change.at, clock)) {
        m_ring.m_lightning_step = next;
        set_lightning(change.on, true);
        if (model) model->set_mix_color(kLight, 0, change.on ? kDiggernautLit : m_own_light);
        return;
    }
    const float warns_at = canonical(change.at - kWarnsFor);
    if (!change.on || crt::gt_or_nan(warns_at, clock) || !model) return;
    const float since = canonical(clock - warns_at);
    const float wave = canonical(crt::f32_sin(canonical(kLowest + canonical(follow_curve(since, "2s") * kBlinks))) + 1.0f);
    float color[4];
    mix(m_own_light, kDiggernautLit, canonical(since * canonical(wave * 0.5f)), color);
    model->set_mix_color(kLight, 0, color);
}

// How deep it is held goes by her place. FIX (A): without her that is left out; the original reads through null.
void CManicMinerBotAIComponent::hold_ring() const {
    constexpr float kAbove = 20.0f;
    JointControl* const its = joint_control(kHeld);
    if (!m_ring.m_camera_began || stage() != kLastStage || !its) return;
    its->m04 = 1;
    Matrix at = product(turn_by({0, 0, -m_ring.m_angle}), scale_matrix(1, 1, 1));
    const Vector3 own = entity->place.place();
    const CEntity* const her = target_of(*entity);
    at.rows[0][3] = canonical(at.rows[0][3] + own.x);
    at.rows[1][3] = canonical(at.rows[1][3] + canonical(own.y + kAbove));
    if (her) at.rows[2][3] = canonical(at.rows[2][3] + her->place.place().z);
    its->m0C = at;
}

void CManicMinerBotAIComponent::turn_ring(float delta) {
    static const StringId kTurns("finalstun");
    constexpr float kMarks[] = {kWholeTurn, kThird / 2, kThird, kWholeTurn / 2, kThird * 2, 0x1.4f1a6ep+2f};
    constexpr float kRests = 1.2f, kSoundFades = 0.2f;
    const CLifeComponent* const life = life_of(*entity);
    if (!entity->way(Way::kAnimation) || stage() != kLastStage || !life || life->is_dead()) return;
    DiggernautRing& ring = m_ring;
    const float by = canonical(canonical(delta * kWholeTurn) / settings().m_spin_seconds);
    const bool was_stopped = std::exchange(ring.m_is_stopped, action_has(*entity, "Manic Miner Bot Stop Head Rotation"));
    if (was_stopped && !ring.m_is_stopped) {
        ring.m_rests_for = 0;
    } else if (!was_stopped && !ring.m_is_stopped && ring.m_rests_for > 0) {
        ring.m_rests_for = canonical(ring.m_rests_for - delta);
        if (ring.m_rests_for <= 0) ring.m_rests_for = 0;
    }
    float moved = 0;
    if (ring.m_rests_for == 0) {
        const float before = ring.m_angle, after = canonical(before + by);
        const auto mark = std::ranges::find_if(kMarks, [&](float each) { return is_over(each, before) && !is_over(each, after); });
        ring.m_angle = mark == std::end(kMarks) ? after : *mark;
        if (mark != std::end(kMarks)) ring.m_rests_for = kRests;
        moved = canonical(ring.m_angle - before);
        if (is_over(ring.m_angle, kWholeTurn)) ring.m_angle = canonical(ring.m_angle - kWholeTurn);
    }
    if (ring.m_rests_for != 0 || !action_goes_on(*entity, kTurns)) end_sound(*entity, ring.m_sound, kSoundFades);
    else if (!sound_is_heard(ring.m_sound)) ring.m_sound = sound_of(*entity, settings().m_head_turns_sound, {.volume = 0.4f, .near = 20000, .far = 50000, .pitch = 1, .fade_in = kSoundFades, .loops = true});
    for (const auto& [name, angle] : {std::pair(&kSmall, moved), std::pair(&kBig, -moved)}) {
        JointControl* const its = joint_control(*name);
        if (!its) continue;
        its->m04 = 1;
        its->m0C = product(turn_by({angle, 0, 0}), its->m0C);
        make_rows_one_long(its->m0C);
    }
}

void CManicMinerBotAIComponent::find_ring() {
    const CAnimationComponent* const animation = animation_of(*entity);
    if (!animation || !animation->m_tree) return;
    for (const auto& [name, its] : {std::pair(&kSmall, &m_ring.m_small), std::pair(&kBig, &m_ring.m_big)}) {
        const CBoneControl* const control = animation->m_tree->control(*name);
        if (!control) continue;
        Matrix joint = scale_matrix(1, 1, 1);
        matrix_of_joint(*entity, control->m_joint, &joint);
        const auto column = [&](int i) { return Vector3{joint.rows[0][i], joint.rows[1][i], joint.rows[2][i]}; };
        its->m_at = column(3);
        its->m_toward[0] = one_long(column(2));
        its->m_toward[1] = bent(its->m_toward[0], -kThird);
        its->m_toward[2] = bent(its->m_toward[0], kThird);
    }
}

void CManicMinerBotAIComponent::darken_contacts(float delta) {
    static const StringId kOfSmall[] = {StringId("MP_ManicMtl00_16"), StringId("MP_ManicMtl00_17"), StringId("MP_ManicMtl00_18")},
                          kOfBig[] = {StringId("MP_ManicMtl00_07"), StringId("MP_ManicMtl00_08"), StringId("MP_ManicMtl00_09")},
                          kOfBigToo[] = {StringId("MP_ManicMtl00_12"), StringId("MP_ManicMtl00_14"), StringId("MP_ManicMtl00_13")};
    DrawnModel* const model = model_of(*entity);
    if (!model) return;
    const auto is_off = [&](float& left) { return left > 0 && (left = canonical(left - delta)) <= 0 && (left = 0, true); };
    for (size_t i = 0; i < 3; ++i) {
        if (is_off(m_ring.m_big.m_darkens_in[i])) model->set_mix_color(kOfBig[i], 0, kNoLight), model->set_mix_color(kOfBigToo[i], 0, kNoLight);
        if (is_off(m_ring.m_small.m_darkens_in[i])) model->set_mix_color(kOfSmall[i], 0, kNoLight);
    }
}

void CManicMinerBotAIComponent::step_ring(float delta) {
    static const StringId kExplosion("headexplosion");
    if (m_ring.m_bursts_in > 0) {
        m_ring.m_bursts_in = canonical(m_ring.m_bursts_in - delta);
        if (CFXComponent* const effects = effects_of(*entity); effects && m_ring.m_bursts_in <= 0) effects->enable(kExplosion, true, true);
    }
    if (!(m_ring.m_dies_in > 0)) return;
    m_ring.m_dies_in = canonical(m_ring.m_dies_in - delta);
    if (m_ring.m_dies_in > 0) return;
    m_ring.m_dies_in = 0;
    if (CLifeComponent* const life = life_of(*entity)) life->die(true, false);
}

void CManicMinerBotAIComponent::bomb_laid(CEntity& bomb) {
    constexpr float kFarthest = 68644.0f;            // squared
    if (stage() != kLastStage || !action_has(*entity, "Stunned")) return;
    const DiggernautRing::Part& ring = m_ring.m_big;
    const Vector3 at = bomb.place.place();
    const Vector3 away{canonical(at.x - ring.m_at.x), canonical(at.y - ring.m_at.y), 0};
    if (is_over(dot(away, away), kFarthest)) return;
    const int which = contact_at(ring, at);
    if (which < 0) return;
    const Vector3 to = plus(ring.m_at, scaled(ring.m_toward[which], settings().m_bomb_goes_to));
    bomb.put_at({to.x, to.y, at.z});
    m_ring.m_bombs.push_back(&bomb);
}

// Of the small ring's contacts the one that stands behind the big ring's is what the bomb wears out with it.
HitResult CManicMinerBotAIComponent::hit_ring(const Hit& hit) {
    constexpr float kBehind = 0.94f, kContactFar = 200.0f;
    DiggernautRing& ring = m_ring;
    const bool is_bomb = hit.m_by && dynamic_cast<const CBombMovement*>(hit.m_by->way(Way::kMovement));
    if (const auto its = std::ranges::find(ring.m_bombs, hit.m_by); is_bomb && its != ring.m_bombs.end()) {
        ring.m_bombs.erase(its);
        if (const int which = contact_at(ring.m_big, hit.m_by->place.place()); which >= 0) {
            const Vector3 at = plus(ring.m_small.m_at, scaled(ring.m_big.m_toward[which], kContactFar));
            const auto* const stands = std::ranges::find_if(ring.m_big.m_toward, [&](const Vector3& each) { return is_over(dot(ring.m_small.m_toward[0], each), kBehind); });
            if (stands == std::end(ring.m_big.m_toward)) {
                if (ring.m_big.m_there[which]) contact_holds(at, ring.m_small.m_at);
            } else if (const int behind = (which + 3 - int(stands - ring.m_big.m_toward)) % 3; ring.m_small.m_there[behind] && ring.m_big.m_there[which]) {
                ring.m_small.m_there[behind] = ring.m_big.m_there[which] = false;
                ring.m_small.m_darkens_in[behind] = ring.m_big.m_darkens_in[which] = kDarkens;
                contact_bursts(at, ring.m_small.m_at);
            }
        }
    }
    if (CFXComponent* const effects = effects_of(*entity))
        for (size_t i = 0; i < 3; ++i)
            if (!ring.m_big.m_there[i]) effects->enable(kBombMarks[i], false, false);
    if (ring.all_gone()) {
        ring.m_dies_in = kDarkens;
        set_lightning(false, true);
    }
    return HitResult::kCannotBeHurt;
}

void CManicMinerBotAIComponent::contact_bursts(const Vector3& at, const Vector3& from) {
    static const StringId kSparks("headlightning"), kExplosion("headexplosion");
    constexpr float kLeans = 0x1.226bf8p+0f, kExplodesAfter = 0.15f, kDrawn = 0x1.0002p-15f;
    if (CFXComponent* const effects = effects_of(*entity)) {
        effects->enable(kSparks, true, true);
        place_effect(*effects, kSparks, at, from, kLeans);
        place_effect(*effects, kExplosion, at, from, kLeans);
        m_ring.m_bursts_in = kExplodesAfter;
    }
    const bool first = is_over(canonical(float(crt::random() & 0x7FFF) * kDrawn), 0.5f);
    sound_of(*entity, first ? settings().m_lightning_sound_1 : settings().m_lightning_sound_2, {.volume = 1, .near = 5000, .far = 20000, .pitch = 1.4f});
}

void CManicMinerBotAIComponent::contact_holds(const Vector3& at, const Vector3& from) const {
    static const StringId kFails("headlightningfail");
    constexpr float kLeans = 0x1.226c3cp+0f;
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    effects->enable(kFails, true, true);
    place_effect(*effects, kFails, at, from, kLeans);
}

void CManicMinerBotAIComponent::ring_happened(int16_t kind) {
    static const StringId kCamera("MANICMINERBOTSTUN");
    CFXComponent* const effects = effects_of(*entity);
    if (kind == 122 && effects && m_lost_left && m_lost_right) {
        for (size_t i = 0; i < 3; ++i)
            if (m_ring.m_big.m_there[i]) effects->enable(kBombMarks[i], true, true);
    } else if (kind == 123 && effects) {
        for (const StringId& each : kBombMarks) effects->enable(each, false, false);
    } else if (kind == 69) {
        m_ring.m_camera_began = true;
        CCameraComponent* const camera = game_camera(game_entities());
        auto* const its = camera ? dynamic_cast<CManicMinerBotStunCameraCtrl*>(camera->controller(kCamera)) : nullptr;
        if (!its) return;
        its->watch(entity);
        camera->play(kCamera, false);
    } else if (kind == 99 && m_last_stuns == 1) {
        CEntity* const her = game_entities().m_player.get();
        if (her && her->way(Way::kSamusMovement)) her->face({0, entity->place.place().x < her->place.place().x ? -kHalfPi : kHalfPi, 0});
    }
}

}  // namespace msr::game
