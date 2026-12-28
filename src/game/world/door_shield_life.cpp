#include "game/world/door_shield_life.h"

#include <string>

#include "crt/arm_float.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassDoorShieldLifeComponent::s_class = a_class<CCharClassDoorShieldLifeComponent, CCharClassItemLifeComponent>("CCharClassDoorShieldLifeComponent");
constinit CClass CDoorShieldLifeComponent::s_class = a_class<CDoorShieldLifeComponent, CItemLifeComponent>("CDoorShieldLifeComponent");
constinit CClass CDoorSpazerBeamLifeComponent::s_class = a_class<CDoorSpazerBeamLifeComponent, CDoorShieldLifeComponent>("CDoorSpazerBeamLifeComponent");

namespace {

using Tint = CDoorShieldLifeComponent::Tint;
constexpr Choices<Tint>::Choice kTintNames[] = {{"NONE", Tint::kNone}, {"RED", Tint::kRed}, {"GREEN", Tint::kGreen}, {"YELLOW", Tint::kYellow}};
constexpr Choices<Tint> kTints{kTintNames, std::nullopt};   // 0x005E6CA0, 0x005E6CEC

}  // namespace

void CCharClassDoorShieldLifeComponent::declare(Declare<CCharClassDoorShieldLifeComponent>& d) {
    d.field<&CCharClassDoorShieldLifeComponent::m_by_material>("m_bDisolveByMaterial", false);
    d.field<&CCharClassDoorShieldLifeComponent::m_goes_after>("m_fTimeToStartDisolve", 0.0f);
}

void CDoorShieldLifeComponent::declare(Declare<CDoorShieldLifeComponent>& d) {
    using C = CDoorShieldLifeComponent;
    d.choice<&C::m_tint, kTints>("m_eColor", "NONE");
    d.field<&C::m_hurt_effect_for>("m_fDamageFXTime", 0x1.333334p-3f);
    d.field<&C::m_hurt_sound>("m_sDamageSound", "");
    d.field<&C::m_end_sound>("m_sKillSound", "");
}

HeldModel* CDoorShieldLifeComponent::model() const {
    const auto* const its = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    return its ? its->m_held : nullptr;
}

void CDoorShieldLifeComponent::pre_begin_play() {
    CItemLifeComponent::pre_begin_play();
    m_was_broken = StringId((std::string("entity_") + entity->name.c_str() + "_dead").c_str());
    HeldModel* const its = m_tint != Tint::kNone ? model() : nullptr;
    if (!its || !its->m_object.m_item->model()) return;   // FIX (A): of a file without a model the original reads through null
    its->m_object.m_item->set_mix_color(0, 0, {m_tint == Tint::kGreen ? 0.0f : 1.0f, m_tint == Tint::kRed ? 0.0f : 1.0f, 0.0f, 1.0f});
}

void CDoorShieldLifeComponent::begin_play() {
    CItemLifeComponent::begin_play();
    if (g_game) player_is_reset(g_game->m_board);
    if (!entity->is_going) hum();
}

void CDoorShieldLifeComponent::hum() {
    static const StringId kHum("props/doorchargecharge/missiledoor_hum.wav");
    if (sound_is_heard(m_hums) || m_tint == Tint::kNone) return;
    const bool is_green = m_tint == Tint::kGreen;
    m_hums = sound_of(*entity, kHum, {.volume = is_green ? 0.5f : 0.4f, .near = 400, .far = 1200, .pitch = is_green ? 1.3f : 1.0f, .loops = true, .ends_far_off = false});
}

void CDoorShieldLifeComponent::player_is_reset(Blackboard& kept) {
    bool was_broken = false;
    if (kept.get(section_of_level(), m_was_broken, &was_broken) && was_broken) game_entities().delete_later(*entity);
}

void CDoorShieldLifeComponent::step(float delta) {
    CItemLifeComponent::step(delta);
    if (!(m_goes_in > 0)) return;
    m_goes_in = canonical(m_goes_in - delta);
    if (!(m_goes_in <= 0)) return;
    m_goes_in = 0;
    go(0.5f);
}

void CDoorShieldLifeComponent::go(float seconds) {
    const auto* const its = settings && is_a(*settings, &CCharClassDoorShieldLifeComponent::s_class) ? static_cast<const CCharClassDoorShieldLifeComponent*>(settings) : nullptr;
    if (!its || !its->m_by_material) {               // FIX (A): without settings the original reads through null
        if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->dissolve(seconds);
    } else if (HeldModel* const held = model(); held && held->m_object.m_item->model()) {   // FIX (A): without a model too
        DrawnModel& drawn = *held->m_object.m_item;
        for (uint32_t i = 0; i < drawn.model()->m_materials.size(); ++i) {
            const float* const now = drawn.model()->m_materials[i].m_mix[0];
            drawn.change_mix_color(i, 0, {now[0], now[1], now[2], 0.0f}, seconds);
        }
    }
    if (entity->seconds_left < 0) entity->seconds_left = canonical(seconds + 0x1.99999ap-4f);   // 0.1; 0x00593180
}

bool CDoorShieldLifeComponent::is_broken() const { return is_dead() || m_life <= 0; }

void CDoorShieldLifeComponent::keep_broken() {
    if (g_game) g_game->m_board.set(section_of_level(), m_was_broken, true);
}

HitResult CDoorShieldLifeComponent::hit(Hit& hit) {
    if (m_cannot_be_hurt) return HitResult::kNothing;
    if (hit.m_kinds & kPowerBomb) hit.m_damage = m_life;
    if (!enabled()) return HitResult::kNothing;
    if (!is_open_to(hit)) {
        withstood(hit);
        return HitResult::kNoHarm;
    }
    const bool hurt = breaks(hit);
    if (is_broken()) {
        keep_broken();
        end_sound(*entity, m_hums, 0.5f);
        if (g_minimap) g_minimap->cover_breaks(entity->place.place(), hit.m_contact.m_at.x, true);
    }
    return hurt ? HitResult::kHurt : HitResult::kNothing;
}

// The beams that go through things don't meet the covers that aren't in their way.
Passes CDoorShieldLifeComponent::lets_through(uint32_t kinds, const Collider* touched) const {
    static const StringId kWaveDoor("doorwave"), kCreatureDoor("doorcreature"), kShield("shield"), kBody("body");
    const StringId& what = entity->actor_class->name;
    const bool is_wave = what == kWaveDoor;
    if (!is_wave && what != kCreatureDoor) return Passes::kNo;
    if (!(kinds & (is_wave ? kWaveBeam | kSpazerBeam | kPlasmaBeam : uint32_t(kPlasmaBeam)))) return Passes::kNo;
    const auto* const colliders = touched ? dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision)) : nullptr;
    return colliders && colliders->kind_of(*touched) == (is_wave ? kShield : kBody) ? Passes::kUnmet : Passes::kNo;
}

// A rule that it was given may take the hit instead.
bool CDoorShieldLifeComponent::breaks(Hit& hit) {
    if (CItemLifeComponent::breaks(hit)) return true;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)); effects && m_hurt_effect_for > 0) effects->show_hurt(m_hurt_effect_for);
    const float before = m_life;
    lose_to(hit);
    const auto sound = [this](const String& file) {
        static const StringId kLimit("DEFAULT");
        if (file.length()) begin_sound_at({.file = StringId(file.c_str()), .limited_as = kLimit}, entity->place.place(), 300, 3000);
    };
    if (m_most <= 0 || (before > 0 && m_life <= 0)) {
        sound(m_end_sound);
        if (CComponent* const colliders = entity->way(Way::kCollision)) colliders->enable(false);
        const float seconds = start_action(*entity, "death") ? 1.0f : 0.5f;
        const auto* const its = settings && is_a(*settings, &CCharClassDoorShieldLifeComponent::s_class) ? static_cast<const CCharClassDoorShieldLifeComponent*>(settings) : nullptr;
        if (its && its->m_goes_after > 0) m_goes_in = its->m_goes_after;
        else go(seconds);
    } else if (before > 0 && m_life > 0) {
        sound(m_hurt_sound);
        if (!start_action(*entity, "impacta")) start_action(*entity, "impactb");
    }
    return true;
}

void CDoorSpazerBeamLifeComponent::show_lid(int eye, bool shown) {
    static const StringId kLids[] = {StringId("C01_EyeLid_Ch"), StringId("C02_EyeLid_Ch"), StringId("C03_EyeLid_Ch")};
    if (HeldModel* const its = model()) its->show_part(kLids[eye], shown);
}

// None of the times that every life part counts, nor those of a shield.
void CDoorSpazerBeamLifeComponent::step(float delta) {
    if (entity->is_going) return;
    for (int eye = 0; eye < 3; ++eye) {
        if (!(m_shut_for[eye] > 0)) continue;
        m_shut_for[eye] = canonical(m_shut_for[eye] - delta);
        if (!(m_shut_for[eye] <= 0)) continue;
        m_shut_for[eye] = 0;
        show_lid(eye, false);
    }
}

HitResult CDoorSpazerBeamLifeComponent::hit(Hit& hit) {
    static const StringId kEyes[] = {StringId("eye1"), StringId("eye2"), StringId("eye3")};
    constexpr float kShut = 0x1.333334p-3f;          // 0.15
    if (m_cannot_be_hurt || !enabled()) return HitResult::kNothing;
    if (!is_open_to(hit)) {
        withstood(hit);
        return HitResult::kNoHarm;
    }
    HitResult result = HitResult::kNothing;
    const auto shut = [&](int eye) {
        m_shut_for[eye] = kShut;
        show_lid(eye, true);
        result = HitResult::kHurt;
    };
    if (hit.m_kinds & kPowerBomb) {
        for (int eye = 0; eye < 3; ++eye) shut(eye);
    } else if (const auto* const colliders = hit.m_touched ? dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision)) : nullptr) {
        const StringId& kind = colliders->kind_of(*hit.m_touched);
        for (int eye = 0; eye < 3; ++eye)
            if (kind == kEyes[eye] && !crt::gt_or_nan(m_shut_for[eye], 0)) shut(eye);
    }
    if (!(hit.m_kinds & (kSpazerBeam | kPowerBomb)) || !(m_shut_for[0] > 0) || !(m_shut_for[1] > 0) || !(m_shut_for[2] > 0)) return result;
    breaks(hit);
    if (is_broken()) {
        keep_broken();
        if (g_minimap) g_minimap->cover_breaks(entity->place.place(), hit.m_contact.m_at.x, false);
    }
    return result;
}

}  // namespace msr::game
