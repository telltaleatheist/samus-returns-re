#include "game/world/queen_plasma_arc.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/queen_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CQueenPlasmaArcAttackComponent::s_class = a_class<CQueenPlasmaArcAttackComponent, CAIAttackComponent>("CQueenPlasmaArcAttackComponent");
constinit CClass CQueenPlasmaArcCollision::s_class = a_class<CQueenPlasmaArcCollision, CTrailCollision>("CQueenPlasmaArcCollision");
constinit CClass CQueenPlasmaArcComponent::s_class = a_class<CQueenPlasmaArcComponent, CComponent>("CQueenPlasmaArcComponent");

namespace {

constexpr uint32_t kFrames = 7;

float by_chance() { return canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f); }

std::unique_ptr<HeldBillboards> hold(const char* texture, float across, float up, bool adds, const float (&second)[4]) {
    if (!g_shader_list || !g_frame_drawing) return nullptr;
    std::unique_ptr<HeldBillboards> made(hold_billboards(StringId(texture), kPassWorld));
    if (!made) return nullptr;                       // FIX (A): the original goes on without it
    BillboardItem& item = *made->m_object.m_item;
    made->m_object.set_on(true);
    made->m_object.set_can_be_unseen(false);
    item.set_room(CQueenPlasmaArcComponent::kMost);
    item.set_adds(adds);
    item.m_piece[0] = across, item.m_piece[1] = up;
    item.m_turned = true;
    item.set_mix_color(1, second);
    return made;
}

const StringId& plasma() { static const StringId its("QUEENPLASMARC"); return its; }   // @ 0x00738BE0, 0x00753E9C

}  // namespace

CQueenPlasmaArcComponent::Flame::Flame() {
    m_size = canonical(by_chance() + 0.5f);
    m_depth = canonical(-12.5f + canonical(by_chance() * 25.0f));
}

bool CQueenPlasmaArcComponent::Flame::step(float delta, Billboard& flame, Billboard& glow) {
    constexpr float kHardly = 0.1f, kGrows = 5.0f, kRound = 6.2831855f, kEach = 0.15915494f, kTurns = 255.0f;
    float left = 1.0f;
    if (m_goes && m_goes_in > 0) {
        m_goes_for = canonical(m_goes_for + delta);
        left = canonical(1.0f - std::clamp(canonical(m_goes_for / m_goes_in), 0.0f, 1.0f));
    }
    if (!(canonical(left - kHardly) > 0) && canonical(left + kHardly) >= 0) return m_goes = false;
    const float by = canonical(delta * kGrows);
    if (plane::whole(by) >= plane::whole(1.0f)) m_grown = 1.0f;
    else if (by >= 0) m_grown = canonical(canonical(canonical(1.0f - by) * m_grown) + by);
    flame.m_across = static_cast<int8_t>(crt::to_s32(canonical(100.0f * m_wide)));
    flame.m_up = static_cast<int8_t>(crt::to_s32(canonical(canonical(50.0f * m_size) * canonical(m_grown * left))));
    const float round = canonical((m_angles.z < 0 ? canonical(m_angles.z + kRound) : m_angles.z) * kEach);
    flame.m_turn = static_cast<uint8_t>(crt::to_u32(plane::whole(round) >= plane::whole(1.0f) ? kTurns : round < 0 ? 0.0f : canonical(kTurns * round)));
    // Its foot is on the way: under the ceiling it hangs, on a wall it stands off to the left.
    float x = 0, y = 0;
    if (plane::whole(round) > plane::whole(0.4f)) y = -float(flame.m_up);
    else if (plane::whole(round) > plane::whole(0.2f)) x = -float(flame.m_up);
    else y = float(flame.m_up);
    flame.m_at = {canonical(m_at.x + x), canonical(m_at.y + y), canonical(m_at.z + canonical(25.0f + canonical(m_depth * 1.5f)))};
    glow.m_across = flame.m_across, glow.m_up = flame.m_up, glow.m_at = flame.m_at, glow.m_turn = flame.m_turn;
    if (!(++m_steps & 1)) {
        flame.m_column = ~flame.m_column & 1;
        if (flame.m_column == 0) flame.m_row = static_cast<uint8_t>((flame.m_row + 1u) % kFrames);
    }
    const float its[4] = {0.9f, 0.6f, 1.0f, canonical(canonical(m_grown * left) * canonical(left * left))}, red[4] = {1.0f, 0.1f, 0.0f, canonical(m_grown * canonical(left * 0.3f))};
    std::ranges::copy(its, flame.m_color);
    std::ranges::copy(red, glow.m_color);
    return true;
}

CQueenPlasmaArcComponent::CQueenPlasmaArcComponent() {
    m_shown_glows = hold("system/fx/textures/glow.bctex", 1, 1, false, {0, 0, 0, 1});
    m_shown_flames = hold("system/fx/textures/firefloorlargeloop_rgba.bctex", 0.5f, 0.125f, true, {0, 0, 0.15f, 0});
    if (m_shown_flames) m_shown_flames->m_object.m_item->set_mix_color(2, {1, 1, 1, 0.5f});
    for (int32_t i = 0; i < kMost; ++i) {
        crt::random();                               // a number that the original draws and doesn't use
        m_flames[i].m_row = static_cast<uint8_t>((crt::random() & 0x7FFF) % kFrames);
        constexpr float kLight[4] = {0.9f, 0.6f, 1.0f, 1.0f}, kRed[4] = {1.0f, 0.1f, 0.0f, 0.3f};
        std::ranges::copy(kLight, m_flames[i].m_color);
        std::ranges::copy(kRed, m_glows[i].m_color);
    }
}

CQueenPlasmaArcComponent::~CQueenPlasmaArcComponent() = default;

void CQueenPlasmaArcComponent::show(int32_t count) {
    if (m_shown_flames) m_shown_flames->give(m_flames.data(), uint32_t(count));
    if (m_shown_glows) m_shown_glows->give(m_glows.data(), uint32_t(count));
}

void CQueenPlasmaArcComponent::begin_anew() {
    m_last = -1;
    m_out_for = 0, m_goes_out = false;
    m_began = {0, 0};
    show(0);
}

void CQueenPlasmaArcComponent::begin_play() {
    static const StringId kBurns("actors/queen/queen_ultraplasma.wav");
    if (!sound_is_heard(m_sound)) m_sound = sound_of(*entity, kBurns, {.volume = 0.6f, .near = 10000, .far = 10000, .pitch = 1, .fade_in = 3, .loops = true});
}

void CQueenPlasmaArcComponent::put_away() {
    begin_anew();
    end_sound(*entity, m_sound, 0);
}

void CQueenPlasmaArcComponent::begins_at(const Vector3& at) { m_began = {at.x, at.y}; }

void CQueenPlasmaArcComponent::extend(const Vector3& at, const Vector3& angles) {
    static const StringId kEnd("plasmaarchit");      // @ 0x0075407C
    constexpr float kApart = 2500.0f, kNew = 0.1f, kOld = 0.9f;
    if (m_goes_out) return;
    // FIX (A): without the Queen, or without that effect, the original reads through null.
    auto* const effects = m_of ? dynamic_cast<CFXComponent*>(m_of->way(Way::kFX)) : nullptr;
    if (HeldEffect* const end = effects ? effects->effect(kEnd) : nullptr) {
        end->set_place(at);
        const Vector3 was = end->m_object.m_place.angles();
        const auto between = [](float before, float now) { return canonical(canonical(before * kOld) + canonical(now * kNew)); };
        end->set_angles({between(was.x, angles.x), between(was.y, angles.y), between(was.z, angles.z)});
    }
    if (m_last >= kMost - 1) return;
    // As the original has it, the second is measured from the beginning of the way too, not from the first.
    const Vector3 from = m_last < 1 ? Vector3{m_began.x, m_began.y, 0} : m_all[m_last].m_at;
    const Vector3 way{canonical(from.x - at.x), canonical(from.y - at.y), canonical(from.z - at.z)};
    if (plane::whole(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z))) < plane::whole(kApart)) return;
    Flame& next = m_all[++m_last];
    next.m_at = at, next.m_angles = angles;
    next.m_wide = 1.0f, next.m_grown = 0;
}

void CQueenPlasmaArcComponent::go_out() {
    if (!std::exchange(m_goes_out, true)) {
        for (int32_t i = 0; i <= m_last; ++i) {
            const float share = by_chance();
            Flame& each = m_all[i];
            if (each.m_goes) continue;
            each.m_goes_in = canonical(canonical(0.5f + canonical(share * 0.5f)) * m_goes_out_in);
            each.m_goes_for = 0, each.m_goes = true;
        }
        end_sound(*entity, m_sound, m_goes_out_in);
    }
}

// One that is out changes places with the last, but not what is seen of it: that is the next one's from then on. And one less is shown than there are.
void CQueenPlasmaArcComponent::step_flames(float delta) {
    for (int32_t i = 0; i <= m_last;) {
        if (m_all[i].step(delta, m_flames[i], m_glows[i])) {
            ++i;
        } else {
            if (i < m_last) std::swap(m_all[i], m_all[m_last]);
            --m_last;
        }
    }
    show(std::max(m_last, 0));
}

void CQueenPlasmaArcComponent::step(float delta) {
    step_flames(delta);
    if (!m_goes_out || !(m_goes_out_in > 0)) return;
    m_out_for = canonical(m_out_for + delta);
    if (m_out_for < m_goes_out_in) return;
    m_goes_out = false;
    game_entities().delete_later(*entity);
}

void CQueenPlasmaArcComponent::took_life(float much, CEntity& of) {
    if (auto* const queen = m_of ? dynamic_cast<CQueenAIComponent*>(m_of->way(Way::kAI)) : nullptr) queen->arc_took_life(much, of);
}

CQueenAIComponent* CQueenPlasmaArcCollision::queen() const { return static_cast<CQueenAIComponent*>(m_queen.get()); }

CQueenPlasmaArcCollision::~CQueenPlasmaArcCollision() {
    if (CQueenAIComponent* const its = queen()) its->arc_is_gone(*this);
}

void CQueenPlasmaArcCollision::prepare() {
    CTrailCollision::prepare();
    if (!m_seen.get()) m_seen = ObjectRef(dynamic_cast<CQueenPlasmaArcComponent*>(entity->part(plasma())));
}

void CQueenPlasmaArcCollision::begin_play() {
    CTrailCollision::begin_play();
    m_combo = -1;
    CQueenAIComponent* const its = queen();
    if (!its) return;
    m_combo = its->m_combos.number();
    its->arc_is_there(*this);
}

void CQueenPlasmaArcCollision::put_away() {
    CTrailCollision::put_away();
    m_combo = -1;
    if (CQueenAIComponent* const its = queen()) its->arc_is_gone(*this);
    m_seen.clear();
}

bool CQueenPlasmaArcCollision::goes() const {
    constexpr float kAfterHit = 0.3f;
    const bool is_over = CTrailCollision::goes();
    if (const CQueenAIComponent* const its = is_over ? nullptr : queen(); its && (m_combo < 0 || its->m_combos.number() == m_combo) && plane::whole(its->m_combos.m_since_hit) <= plane::whole(kAfterHit)) return false;
    if (auto* const seen = static_cast<CQueenPlasmaArcComponent*>(m_seen.get())) seen->go_out();
    return true;
}

HitResult CQueenPlasmaArcAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    constexpr float kAside = std::numbers::pi_v<float> / 2, kLevel = 0.95f;
    const bool on_left = hit.m_contact.m_says & Contact::kNormal && plane::whole(-hit.m_contact.m_normal.x) > plane::whole(kLevel);
    hit.m_turns_to = Vector3{0, on_left ? kAside : -kAside, 0};
    hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

void CQueenPlasmaArcAttackComponent::took_life(float much, CEntity& of, const Hit&) {
    if (auto* const seen = dynamic_cast<CQueenPlasmaArcComponent*>(entity->part(plasma()))) seen->took_life(much, of);
}

}  // namespace msr::game
