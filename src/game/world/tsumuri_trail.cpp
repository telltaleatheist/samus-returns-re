#include "game/world/tsumuri_trail.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/trigger_component.h"
#include "game/world/tsumuri_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CTsumuriAcidDroolAttack::s_class = a_class<CTsumuriAcidDroolAttack, CTrailAttack>("CTsumuriAcidDroolAttack");
constinit CClass CTsumuriAcidDroolCollision::s_class = a_class<CTsumuriAcidDroolCollision, CTrailCollision>("CTsumuriAcidDroolCollision");
constinit CClass CCharClassTsumuriAttackComponent::s_class = a_class<CCharClassTsumuriAttackComponent, CCharClassAttackComponent>("CCharClassTsumuriAttackComponent");
constinit CClass CTsumuriAttackComponent::s_class = a_class<CTsumuriAttackComponent, CAIAttackComponent>("CTsumuriAttackComponent");

namespace {

constexpr uint32_t kOnlyAfter = 1;                  // once the action at play is over

CTsumuriAIComponent* tsumuri_of(const CEntity* entity) { return entity ? dynamic_cast<CTsumuriAIComponent*>(entity->way(Way::kAI)) : nullptr; }

// Its path goes on for that long from where it is, the way it looks, or for a length below 0 the other way.
bool path_goes_on(const CEntity& own, float length) {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(own.way(Way::kMovement));
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    if (!moves || !ai || !moves->kept_touch.m_collider || !ai->m_path_is_limited || ai->m_path.lines() == 0) return false;
    const GroundPath& path = ai->m_path;
    if (path.m_closed) return true;
    const bool onward = moves->walk.goes_onward() != (length < 0);
    length = std::fabs(length);
    float share;
    Vector2 at{0, 0};
    const int32_t begins = path.nearest(plane::xy(own.place.place()), &share, &at);
    if (begins < 0) return false;
    const auto far = [](const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); };
    uint32_t number = uint32_t(begins);
    const GroundPath::Line first = path.line(number);
    length = canonical(length - far(plane::minus(onward ? first.to : first.from, at)));
    while (!(length <= 0)) {
        if (onward ? number + 1 >= path.lines() : number == 0) return false;
        number += onward ? 1 : -1;
        const GroundPath::Line line = path.line(number);
        length = canonical(length - far(plane::minus(line.to, line.from)));
    }
    return true;
}

}  // namespace

void CTsumuriAcidDroolAttack::draw_wait() { m_waits = canonical(0.1f + canonical(canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) * 0.4f)); }

void CTsumuriAcidDroolAttack::take_settings(const CCharClassAttack* its) {
    CTrailAttack::take_settings(its);
    if (its) m_its_drool = dynamic_cast<const CCharClassTsumuriAcidDroolAttack*>(its);
    draw_wait();
}

void CTsumuriAcidDroolAttack::begins() {
    CTrailAttack::begins();
    if (CTsumuriAIComponent* const ai = tsumuri_of(m_entity)) ai->m_has_trail = true;
    draw_wait();
}

void CTsumuriAcidDroolAttack::ends() {
    CTrailAttack::ends();
    if (CTsumuriAIComponent* const ai = tsumuri_of(m_entity); ai && !m_trail) ai->m_has_trail = false;
}

bool CTsumuriAcidDroolAttack::has_trail() const {
    const CTsumuriAIComponent* const ai = tsumuri_of(m_entity);
    return ai && ai->m_has_trail;
}

bool CTsumuriAcidDroolAttack::turns() const { return m_entity && action_has(*m_entity, "Turn"); }

bool CTsumuriAcidDroolAttack::has_room() const {
    if (!m_entity || !m_its_drool) return false;     // FIX (A): without its settings the original reads through null
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const bool ahead = ai && 0 <= ai->path_distance(false, true);
    return path_goes_on(*m_entity, ahead ? -m_its_drool->m_length : m_its_drool->m_length);
}

bool CTsumuriAcidDroolAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (has_trail() || turns() || !m_entity || !m_its_drool) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const float wanted = m_its_drool->m_reached_for;
    if (0 <= wanted && ai && (ai->m_reached ? ai->m_reached_for : 0) < wanted) return false;
    if (!has_room() || !CTrailAttack::may_be_chosen(asked, number)) return false;
    const CTsumuriAIComponent* const its = tsumuri_of(m_entity);
    return its && m_waits <= its->m_sees_for;
}

void CTsumuriAcidDroolAttack::event_148() {
    static const StringId kSide("fDirX");
    static constexpr const char* kLeaves = "attackaciddrool";
    if (!m_entity->way(Way::kAnimation)) return;
    if (plays_action(*m_entity, "scared")) {
        auto* const ai = dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI));
        if (!ai || ai->path_distance(false, true) < 0) {
            start_action(*m_entity, kLeaves);
            return;
        }
        start_action(*m_entity, "turntoacid");
        auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kMovement));
        float side;
        if (moves && moves->turn_round() && ai->m_values.get(ai->section(), kSide, &side)) ai->m_values.set(ai->section(), kSide, -side);
    } else if (plays_action(*m_entity, kLeaves)) {
        const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(m_entity->way(Way::kModelUpdater));
        if (model && model->m_held) model->m_held->step_at_once(0, true);
        make_trail(m_entity->place.place(), nullptr, nullptr);
    }
}

void CTsumuriAcidDroolAttack::is_over() {
    const CTsumuriAIComponent* const ai = tsumuri_of(m_entity);
    if (ai && !ai->m_has_trail) return;
    if (m_entity->way(Way::kAnimation) && !is_frozen(*m_entity)) start_action(*m_entity, "walk", kOnlyAfter);
}

void CTsumuriAcidDroolCollision::put_away() {
    CTrailCollision::put_away();
    if (CTsumuriAIComponent* const ai = tsumuri_of(m_creature.get())) ai->m_has_trail = false;
    m_creature = {};
}

void CCharClassTsumuriAttackComponent::declare(Declare<CCharClassTsumuriAttackComponent>& d) {
    using C = CCharClassTsumuriAttackComponent;
    d.field<&C::m_damage_every>("m_fDamageEvery", 1.0f);
    d.field<&C::m_dies_after>("m_fTimeToDie", -1.0f);
    d.field<&C::m_cloud>("m_sFXName", "cloud");
}

void CTsumuriAttackComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CAIAttackComponent::take_settings(its, its_own);
    m_its_own = dynamic_cast<const CCharClassTsumuriAttackComponent*>(its);
    m_not_for = 0;
    if (m_its_own) m_dies_in = m_its_own->m_dies_after;   // FIX (A): settings of another class are read as these in the original, as in the next
    m_harms = false;
}

void CTsumuriAttackComponent::renew() {
    CAIAttackComponent::renew();
    m_not_for = 0;
    if (m_its_own) m_dies_in = m_its_own->m_dies_after;
    m_gone_in = -1.0f;
}

void CTsumuriAttackComponent::put_away() {
    CAIAttackComponent::put_away();
    if (entity->listed_by) tell_harm_ended();
}

void CTsumuriAttackComponent::step(float delta) {
    constexpr int32_t kLetsGo = 0x3DCCCCCD;          // 0.1 seconds, compared as whole numbers; from 0x003BD508
    CAIAttackComponent::step(delta);
    if (m_touched_now) {
        m_touched_now = false;
        m_not_for = canonical(m_not_for - delta);
    } else if (m_harms) {
        tell_harm_ended();
    }
    if (0 <= m_dies_in) {
        m_dies_in = canonical(m_dies_in - delta);
        auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
        if (m_dies_in <= 0 && effects && m_its_own) {
            effects->activate(m_its_own->m_cloud, false, false);
            m_gone_in = 0.4f;
        }
    }
    if (!(0 <= m_gone_in)) return;
    m_gone_in = canonical(m_gone_in - delta);
    if (m_gone_in <= 0) {
        tell_harm_ended();
        game_entities().delete_later(*entity);
    } else if (plane::whole(m_gone_in) <= kLetsGo) {
        if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->turned_off();
    }
}

HitResult CTsumuriAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    m_touched_now = true;
    if (0 < m_not_for) return HitResult::kCannotBeHurt;
    if (m_its_own) {
        m_not_for = canonical(m_its_own->m_damage_every + m_not_for);
        hit.m_damage = attack_damage(m_its_own->m_damage.c_str());
    }
    const HitResult result = CAIAttackComponent::hurt(who, hit, theirs);
    if (result == HitResult::kHurt) tell_harm();
    return result;
}

namespace {

const StringId& alarm() { static const StringId kAlarmFile("actors/samus/damage_alarm.wav"); return kAlarmFile; }   // @ 0x0073F4A8
constexpr ItsSound kAlarm{.volume = 0.4f, .near = 1e6f, .far = 1, .pitch = 1, .loops = true};

// She is in lava or heat that harms her. A slip of the original's: heat counts only with the Gravity Suit and no Varia Suit, not without either. @ 0x005E30C4, 0x005E3000
bool harmed_by_place(const CEntity& her) {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kVaria("ITEM_VARIA_SUIT");
    const auto in = [&her](uint32_t kind) {
        return std::ranges::any_of(her.triggers_in, [kind](const CEntity* each) {
            const auto* const its = static_cast<const CTriggerComponent*>(each->way(Way::kTrigger));
            return its && its->m_harms_by & kind;
        });
    };
    const auto* const items = static_cast<const CInventoryComponent*>(her.way(Way::kInventory));
    if (in(kLava) && !(items && items->amount(kGravity) > 0)) return true;
    return in(kHeat) && !(items && (items->amount(kVaria) > 0 || items->amount(kGravity) == 0));
}

}  // namespace

// One that fades out already is told to the scripts as a new one. Far is less than near: it is as loud everywhere.
void CTsumuriAttackComponent::sound_alarm() {
    const CEntity* const her = game_entities().m_player.get();
    auto* const sounds = her ? dynamic_cast<EntitySounds*>(her->way(Way::kAudio)) : nullptr;
    if (!sounds) return;                             // FIX (A): the original reads that part through null
    m_alarm = sounds->heard(alarm());
    const auto* const before = look_at_sound(m_alarm);
    if (m_harms && !(before && before->fading_out <= 0)) {
        m_harms = false;
        if (before) set_sound_loudness(m_alarm, 0.4f);
    }
    if (!before) m_alarm = sound_of(*her, alarm(), kAlarm);
    if (!sound_is_heard(m_alarm)) return;
    const float until = canonical(m_its_own->m_damage_every + 0.1f);
    sounds->stop_later(m_alarm, 0.3f, until);
    fade_sound_out(m_alarm, 0.3f, until);
}

// The two only for a hit that she doesn't react to.
void CTsumuriAttackComponent::tell_harm() {
    if (!m_its_own || !m_its_own->m_without_reaction) return;
    sound_alarm();
    if (m_harms) return;
    script::call("guicallbacks.OnPlayerContinuousDamageStart");
    m_harms = true;
}

void CTsumuriAttackComponent::tell_harm_ended() {
    if (!m_its_own || !m_its_own->m_without_reaction || !m_harms) return;
    m_harms = false;
    const CEntity* const her = game_entities().m_player.get();
    if (her && harmed_by_place(*her)) {
        sound_of(*her, alarm(), kAlarm);
        return;
    }
    script::call("guicallbacks.OnPlayerContinuousDamageEnd");
    if (her) end_sound_of(*her, alarm(), canonical(m_its_own->m_damage_every + 0.1f));
    m_alarm = 0;
}

}  // namespace msr::game
