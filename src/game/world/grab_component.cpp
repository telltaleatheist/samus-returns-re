#include "game/world/grab_component.h"

#include <bit>
#include <cstring>
#include <utility>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/data/file_reader.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/drawer.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/ability.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/all_ai.h"
#include "game/world/animation_component.h"
#include "game/world/baby_creation.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/zeta_ai.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr Choices<CGrabComponent::Link>::Choice kLinkNames[] = {{"RootToDC_Grab", CGrabComponent::Link::kToJoint}, {"FeetToRoot", CGrabComponent::Link::kFeetToPlace}};
constexpr Choices<CGrabComponent::Link> kLinks{kLinkNames, CGrabComponent::Link::kNone};
constexpr const char *kHolds = "Grabber Track", *kIsHeldTag = "Grabbed Track", *kBody = "FullBody";

const StringId& joint() { static const StringId kName("DC_Grab"); return kName; }
Vector3 way(const Vector3& from, const Vector3& to) { return {canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)}; }
void set_place(Matrix& of, const Vector3& to) { of.rows[0][3] = to.x, of.rows[1][3] = to.y, of.rows[2][3] = to.z; }
void turn_part(CEntity& whose, Way which, bool on) { if (CComponent* const part = whose.way(which)) part->enable(on); }

// One without actions counts as one that has them.
bool may_have(const CEntity& entity, const char* tag) { return !animation_of(entity) || action_has(entity, tag); }

// What takes a character's speed at a wall, without what its own class adds.
struct Plainly : MoveListener {
    explicit Plainly(CCharacterMovement& its) : m_its(its) {}
    bool touched(const Touch& touch, const MoveRound& round) override { return m_its.CCharacterMovement::touched(touch, round); }   // @ 0x002BDB70
    CCharacterMovement& m_its;
};

}  // namespace

constinit CClass CCharClassGrabComponent::s_class = a_class<CCharClassGrabComponent, CCharClassComponent>("CCharClassGrabComponent");
constinit CClass CGrabComponent::s_class = a_class<CGrabComponent, CComponent>("CGrabComponent");

void CCharClassGrabComponent::declare(Declare<CCharClassGrabComponent>& d) { d.field<&CCharClassGrabComponent::m_camera_effect>("m_sFireCameraFXPreset", ""); }

void CCharClassGrabComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        Grab kind;
        const char* const leads = from.text();
        using Leads = Grab::Leads;
        kind.m_leads = !std::strcmp(leads, "Default") ? Leads::kTarget : !std::strcmp(leads, "Grabber") ? Leads::kOwn : !std::strcmp(leads, "Grabbed") ? Leads::kTargetOnce : Leads::kNeither;
        kind.m_target_class = StringId(from.text());
        kind.m_action = StringId(from.text());
        kind.m_seconds = from.take<float>();
        for (bool* const each : {&kind.m_level_with, &kind.m_not_by_melee, &kind.m_ends_shots, &kind.m18}) *each = from.flag();
        for (Grab::Range* const range : {&kind.m_begins, &kind.m_holds}) {
            for (float* const each : {&range->m_least.x, &range->m_least.y, &range->m_least.z, &range->m_most.x, &range->m_most.y, &range->m_most.z, &range->m_most_above_ground, &range->m_its_most_above_ground}) *each = from.take<float>();
            range->m_on_ground = from.flag(), range->m_its_on_ground = from.flag();
        }
        if (from.good()) m_kinds.push_back(kind);
    }
}

void CGrabComponent::declare(Declare<CGrabComponent>& d) {
    d.choice<&CGrabComponent::m_link, kLinks>("m_eLinkModeAsGrabber", "RootToDC_Grab");
    d.read_only<&CGrabComponent::is_in_grab>("bIsInGrab");
}

CGrabComponent* grab_of(const CEntity& entity) { return dynamic_cast<CGrabComponent*>(entity.way(Way::kGrab)); }

void CGrabComponent::renew() {
    m_holder = m_target = {};
    m_free_seconds = Grab::kFar;
}

void CGrabComponent::left(ScenarioEntities&) {
    if (m_state == State::kIsHeld) let_go();
}

void CGrabComponent::ask(const Grab& what, CEntity& target) {
    if (m_state == State::kIsHeld) let_go();
    m_state = State::kIsAsked;
    m_asked = EntityHandle(&target);
    m_grab = what;
}

bool CGrabComponent::can_be_held() const {
    const CLifeComponent* const life = life_of(*entity);
    return entity->seconds_left < 0 && !(g_entity_store && g_entity_store->rests(*entity)) && !(life && life->is_dead()) && !is_in_grab();
}

bool CGrabComponent::is_in_reach(const Grab& kind, const Grab::Range& range, CEntity& her) const {
    if (kind.m_not_by_melee) return false;
    if (!crt::lt_or_nan(canonical(her.place.matrix().rows[0][2] * entity->place.matrix().rows[0][2]), 0)) return false;   // they look at each other, or both away
    if (const CAnimationComponent* const its = animation_of(*entity)) {
        Matrix joint_at = scale_matrix(1, 1, 1);
        const StringId& action = kind.m_target_action.empty() ? kind.m_action : kind.m_target_action;
        if (Matrix at; its->joint_in(0, its->find_for_joint(action, joint()), joint(), &at)) joint_at = at;
        const Vector3 way_to_her = way({joint_at.rows[0][3], joint_at.rows[1][3], joint_at.rows[2][3]}, her.place.place());
        const auto within = [](float value, float least, float most) { return !crt::lt_or_nan(value, least) && !crt::gt_or_nan(value, most); };
        if (!within(way_to_her.x, range.m_least.x, range.m_most.x) || !within(way_to_her.y, range.m_least.y, range.m_most.y) || !within(way_to_her.z, range.m_least.z, range.m_most.z)) return false;
    }
    const auto in_air = [](const CEntity& who) { const auto* const moves = dynamic_cast<const CMovementComponent*>(who.way(Way::kMovement)); return moves && moves->in_air; };
    return !(range.m_on_ground && in_air(her)) && !(range.m_its_on_ground && in_air(*entity));
}

const Grab* CGrabComponent::kind_for(CEntity& her) const {
    const CGrabComponent* const hers = grab_of(her);
    const auto* const its = dynamic_cast<const CCharClassGrabComponent*>(settings);
    if (!hers || !hers->can_be_held() || !its || !her.actor_class) return nullptr;
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    for (const Grab& kind : its->m_kinds)
        if (kind.m_target_class == her.actor_class->name && !kind.m_not_by_melee && (!ai || ai->may_be_held(kind, her)) && is_in_reach(kind, kind.m_begins, her)) return &kind;
    return nullptr;
}

const Grab* CGrabComponent::kind_after(CEntity& her, const Hit& hit) const {
    const CGrabComponent* const hers = grab_of(her);
    const auto* const its = dynamic_cast<const CCharClassGrabComponent*>(settings);
    if (!m_is_ready || !hers || !hers->can_be_held() || !its || !her.actor_class) return nullptr;
    if (!(entity->seconds_left < 0) || (g_entity_store && g_entity_store->rests(*entity)) || !may_have(*entity, "Can Be Grabbed")) return nullptr;
    if (her.way(Way::kSamusMovement) && action_has(her, "Hang")) return nullptr;
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    for (const Grab& kind : its->m_kinds)
        if (kind.m_target_class == her.actor_class->name && !kind.m_not_by_melee && (!ai || ai->may_be_held(kind, her)) && is_in_reach(kind, kind.m_begins, her) && (!ai || ai->may_be_held_by(hit)) && is_in_reach(kind, kind.m_holds, her)) return &kind;
    return nullptr;
}

namespace {
CEntity* who_hits(const Hit& hit) {
    const auto* const flies = hit.m_by ? dynamic_cast<const CWeaponMovement*>(hit.m_by->way(Way::kMovement)) : nullptr;
    return flies ? flies->m_shooter.get() : hit.m_by;
}
}  // namespace

void CGrabComponent::was_hit(const Hit& hit) {
    CEntity* const her = who_hits(hit);
    if (const Grab* const kind = her ? kind_after(*her, hit) : nullptr) grab_of(*her)->ask(*kind, *entity);
}

void CGrabComponent::died_of(const Hit& hit) {
    CEntity* const her = who_hits(hit);
    if (!her || !kind_after(*her, hit)) return;
    CGrabComponent& hers = *grab_of(*her);
    if (hers.m_state == State::kIsAsked && hers.m_asked.get() == entity) hers.m_state = State::kNone, hers.m_asked = {};
}

void CGrabComponent::shake_by_shot(int32_t kind) const {
    constexpr float kLittle = 0.0001f;
    const CEntity* const other = m_holder ? m_holder.get() : m_target.get();
    const CGrabComponent* const theirs = kind != 2 && other ? grab_of(*other) : nullptr;
    const auto* const its = theirs ? dynamic_cast<const CCharClassGrabComponent*>(theirs->settings) : nullptr;
    if (!its || its->m_camera_effect.empty()) return;
    const Vector3 to = way(entity->place.place(), other->place.place());
    const float square = canonical(canonical(canonical(to.x * to.x) + canonical(to.y * to.y)) + canonical(to.z * to.z));
    const float one = canonical(1.0f / canonical(canonical(std::sqrt(square)) + kLittle));
    shake_camera(its->m_camera_effect, {canonical(to.x * one), canonical(to.y * one), canonical(to.z * one)});
}

void CGrabComponent::be_ready_for(CEntity& her) {
    m_ready_for = EntityHandle(&her);
    m_is_ready = true;
}

void CGrabComponent::end_ready() {
    m_is_ready = false;
    if (plays_action(*entity, "attacksynchrofail")) start_action(*entity, "attacksynchronograbfail", kOnlyAfter | kKeepsSeconds);
    m_ready_for = {};
}

void CGrabComponent::step_ready() {
    CEntity* const her = m_ready_for.get();
    if (m_is_ready && !(her && may_have(*entity, "Can Be Grabbed") && kind_for(*her))) end_ready();
}

void CGrabComponent::step(float delta) {
    CComponent::step(delta);
    step_ready();
    if (!is_in_grab()) {
        m_free_seconds = canonical(m_free_seconds + delta);
        if (m_state == State::kIsAsked && m_asked) {
            if (can_be_held()) begin();
            else m_state = State::kNone, m_asked = {};
        }
    }
    if (m_target) hold(delta);
    if (const CAnimationComponent* const its = m_holder ? animation_of(*entity) : nullptr; its && (!action_has(*entity, kIsHeldTag) || its->is_over())) let_go();
}

void CGrabComponent::tell(CEntity& other, const char* own, const char* others) const {
    CScriptComponent* const theirs = script_of(other);
    if (CScriptComponent* const its = script_of(*entity)) its->call_own(own, {other.name.c_str()});
    if (theirs) theirs->call_own(others);
}

void CGrabComponent::tell_minds(const CEntity& other, bool holds) const {
    for (const CEntity* const each : {static_cast<const CEntity*>(entity), &other})
        if (auto* const ai = dynamic_cast<CAIComponent*>(each->way(Way::kAI))) holds ? ai->hold_begins() : ai->hold_ends();
}

namespace {
const StringId kSlowsTime("PhaseDisplacement"), kScan("ScanningPulse"), kArmor("EnergyShield"), kBurst("EnergyWave");

CAbilityComponent* abilities_of_either(const CEntity& target, const CEntity& holder) {
    CAbilityComponent* const its = abilities_of(target);
    return its ? its : abilities_of(holder);
}
}  // namespace

void CGrabComponent::limit_abilities(const CEntity& target) {
    m_ability_before = StringId("");
    CAbilityComponent* const abilities = abilities_of_either(target, *entity);
    if (!abilities) return;
    abilities->let_use(kSlowsTime, false);
    abilities->let_use(kScan, false);
    if (!m_grab.m_ends_shots) return;
    const StringId &one = m_grab.m18 ? kBurst : kArmor, &other = m_grab.m18 ? kArmor : kBurst;
    abilities->let_use(other, false);
    const StringId chosen = abilities->m_chosen ? abilities->m_chosen->m_kind->m_name : StringId("");
    if (chosen == one) return;
    abilities->choose_if_there(one);
    m_ability_before = chosen;
}

bool CGrabComponent::keeps_from_charging() const { return (m_holder.get() || m_target.get()) && m_grab.m_ends_shots && !m_grab.m18; }

void CGrabComponent::begin() {
    CEntity* const target = m_asked.get();
    CGrabComponent* const theirs = target ? grab_of(*target) : nullptr;
    if (!theirs) {
        m_state = State::kNone, m_asked = {};
        return;
    }
    if (m_is_ready) end_ready();
    m_state = theirs->m_state = State::kIsHeld;
    m_target = EntityHandle(target);
    theirs->m_holder = theirs->m_asked = EntityHandle(entity);
    theirs->m_grab = m_grab;
    const CCameraComponent* const camera = game_camera(game_entities());
    if (CCameraCtrl* const shows = camera ? camera->first() : nullptr) shows->jump_next();
    m_slanted_view_before = std::exchange(g_drawer->m_slanted_view, -1.0f);   // 0x001D9C68, 0x0019B320
    turn_part(*entity, Way::kMovement, false);
    turn_part(*target, Way::kMovement, false);
    if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kSamusMovement)); samus && !samus->hears_nothing) {
        samus->hears_nothing = true;
        samus->m_hears.m_messages.clear();
        samus->input_ends();
    }
    const StringId& action = m_grab.m_target_action.empty() ? m_grab.m_action : m_grab.m_target_action;
    CAnimationComponent* const own = animation_of(*entity);
    if (own) own->play(m_grab.m_action, -1.0f, 2), own->hold(true);
    if (CAnimationComponent* const its = animation_of(*target)) its->play(action, -1.0f, 2), its->hold(true);
    for (const CEntity* const each : {target, entity})
        if (auto* const effects = dynamic_cast<CFXComponent*>(each->way(Way::kFX))) effects->end_hurt();
    limit_abilities(*target);
    if (m_grab.m_ends_shots && !m_grab.m18)
        if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->end_charge(false);
    turn_part(*target, Way::kInterpolation, false);
    turn_part(*entity, Way::kInterpolation, false);
    static const StringId kHasBaby("BABYHATCHLINGCREATION");
    const CEntity* const samus = game_entities().m_first_player.get();
    const auto* const has = samus ? dynamic_cast<const CBabyHatchlingCreationComponent*>(samus->part(kHasBaby)) : nullptr;
    if (const CEntity* const baby = has ? has->m_baby.get() : nullptr) turn_ai_off({entity->name, target->name, baby->name});
    else turn_ai_off({entity->name, target->name});
    m_joins = Joins::kBegins;
    m_joins_seconds = 0;
    m_joins_from = entity->place.place();
    m_joins_lasts = m_grab.m_seconds;
    if (auto* const moves = dynamic_cast<CCharacterMovement*>(entity->way(Way::kMovement)); m_grab.m_seconds <= 0 && own && moves && !action_has(*entity, "Ignore Grab Movement")) {
        moves->find_collider();
        StepFrame frame;
        frame.seconds = g_game->m_free_camera_step;
        frame.from = entity->place;
        frame.to.take_matrix(place_at(*target, true));
        frame.m60 = frame.carried = way(entity->place.place(), frame.to.place());
        collide(frame.seconds, frame, *entity);
        entity->place.take_matrix(frame.to.matrix());
        own->forget_motion();
        m_joins = Joins::kIsThere;
    }
    m_push = m_push_for = 0;
    tell_minds(*target, true);
    tell(*target, "OnStartGrab", "OnGrabbedBy");
}

void CGrabComponent::hold(float delta) {
    CEntity& target = *m_target.get();
    if (const CAnimationComponent* const own = animation_of(*entity); own && (!action_has(*entity, kHolds) || own->is_over())) return let_go();
    if (m_grab.m_leads == Grab::Leads::kNeither) return;             // FIX (A): the original goes on with null
    const bool leads_itself = m_grab.m_leads == Grab::Leads::kOwn;
    CEntity &leads = leads_itself ? *entity : target, &follows = leads_itself ? target : *entity;
    lead(delta, leads);
    play(delta, leads, follows);
    if (m_state != State::kIsHeld || !m_target) return;
    if (may_have(*entity, kHolds) && may_have(target, kIsHeldTag)) follow(delta, follows, leads);
    else let_go();
}

void CGrabComponent::happened(int16_t kind, NamedValues& arguments) {
    static const StringId kTime("Time"), kOffset("OffsetX");
    CEntity* const target = m_target.get();
    if (kind != 88 || !target) return;
    float past = 0;
    m_push = m_push_for = 0;
    arguments.get_number(kTime, &m_push_for);
    arguments.get_number(kOffset, &past);
    if (!(plane::whole(m_push_for) > plane::whole(0x1p-23f)) || m_grab.m_leads == Grab::Leads::kNeither) return;   // FIX (A): without one that leads the original reads through null
    CEntity& leads = m_grab.m_leads == Grab::Leads::kOwn ? *entity : *target;
    const auto* const ai = dynamic_cast<const CZetaAIComponent*>(leads.way(Way::kAI));
    if (!ai) return;
    const float middle = canonical(canonical(ai->m_arena.least.x + ai->m_arena.most.x) * 0.5f);
    if (!(::msr::turned(turn_by(leads.place.angles()), {0, 0, 1}).x >= 0)) past = -past;
    m_push = canonical(canonical(canonical(past + middle) - leads.place.place().x) / m_push_for);
}

void CGrabComponent::lead(float delta, CEntity& who) {
    auto* const moves = dynamic_cast<CMovementComponent*>(who.way(Way::kMovement));
    if (!moves) return;
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = who.place;
    CAnimationComponent* const its = animation_of(who);
    if (its) its->hold(false);
    Vector3 look{0, 0, 0};
    moves->go_by_action(delta, frame.to, frame.m60, frame.carried, frame.turn, look);
    if (its) its->hold(true);
    if (plane::whole(m_push_for) > plane::whole(0x1p-23f)) {
        const float pushed = canonical(m_push * delta);
        frame.m60.x = canonical(frame.m60.x + pushed), frame.carried.x = canonical(frame.carried.x + pushed);
        m_push_for = canonical(m_push_for - delta);
    }
    frame.go(-1.0f, {0, 0, 0}, {0, 0, 0});
    collide(delta, frame, who);
    frame.put(who);
}

void CGrabComponent::play(float delta, CEntity& leads, CEntity& follows) {
    CAnimationComponent *const first = animation_of(leads), *const second = animation_of(follows);
    if (first) {
        first->hold(false);
        first->step(delta);
        first->hold(true);
    }
    if (!second) return;
    second->hold(false);
    const CEntity* const target = m_target.get();
    if (first && target && may_have(*entity, kHolds) && may_have(*target, kIsHeldTag)) {
        const Action *const one = first->action_in(kBody), *const other = second->action_in(kBody);
        if (one && other && !(one->name == other->name)) second->play(one->name, -1.0f, 2);   // FIX (A): without an action the original reads through null
        second->set_time_in(kBody, first->seconds_in(kBody));
    } else {
        second->step(delta);
    }
    second->hold(true);
}

Matrix CGrabComponent::place_at(CEntity& leads, bool begins) const {
    Matrix at = scale_matrix(1, 1, 1);
    const CGrabComponent* const its = grab_of(leads);
    if (!its) return at;
    if (its->m_link == Link::kFeetToPlace) {
        at = entity->place.matrix();
        const Vector3 there = leads.place.place();
        const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
        set_place(at, {there.x, model ? canonical(model->m_floor + there.y) : at.rows[1][3], there.z});
    } else if (its->m_link == Link::kToJoint) {
        const CAnimationComponent* const plays = animation_of(leads);
        const bool holds = m_holder.get() == &leads || m_grab.m_target_action.empty();
        const Action* const action = !plays ? nullptr : begins ? plays->find_action(StringId(kBody), holds ? m_grab.m_action : m_grab.m_target_action, false) : plays->action_in(kBody);
        if (Matrix in; plays && plays->joint_in(begins ? 0 : plays->seconds_in(kBody), action, joint(), &in, false)) return product(leads.place.matrix(), in);
        CComponent* const model = leads.way(Way::kModelUpdater);
        if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr) drawn->joint_place(joint(), at);
    }
    return at;
}

void CGrabComponent::follow(float delta, CEntity& follows, CEntity& leads) {
    if (!follows.way(Way::kMovement)) return;
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = follows.place;
    if (CComponent* const model = leads.way(Way::kModelUpdater)) model->step(delta);   // FIX (A): the original reads through null
    if (!may_have(follows, "Ignore Grab Movement")) {
        Matrix there = place_at(leads, false);
        const Vector3 end{there.rows[0][3], there.rows[1][3], there.rows[2][3]};
        if (m_joins == Joins::kBegins) m_joins_from = follows.place.place();                       // in every step of the way, as nothing sets kGoes
        if (m_joins != Joins::kIsThere) {
            m_joins_seconds = canonical(m_joins_seconds + delta);
            if (m_joins_seconds > m_joins_lasts) m_joins_seconds = m_joins_lasts, m_joins = Joins::kIsThere;
            const float share = m_joins_lasts > 0 ? canonical(m_joins_seconds / m_joins_lasts) : 1.0f;
            if (std::bit_cast<int32_t>(share) < std::bit_cast<int32_t>(1.0f)) {
                const float rest = canonical(1.0f - share);
                const auto part = [rest, share](float from, float to) { return canonical(canonical(from * rest) + canonical(to * share)); };
                set_place(there, {part(m_joins_from.x, end.x), part(m_joins_from.y, end.y), part(m_joins_from.z, end.z)});
            }
        }
        frame.to.take_matrix(there);
    } else {
        frame.to.take_matrix(follows.place.matrix());
    }
    frame.m60 = frame.carried = way(frame.from.place(), frame.to.place());
    collide(delta, frame, follows);
    frame.put(follows);
}

void CGrabComponent::collide(float delta, StepFrame& frame, CEntity& who) {
    auto* const moves = dynamic_cast<CCharacterMovement*>(who.way(Way::kMovement));
    if (!moves || may_have(who, "Ignore Collision")) return;
    MoveOptions options;
    options.m_rounds = 2;
    options.m_thing = moves->collider();
    if (!options.m_thing) return;
    options.m_layers = options.m_pushing = options.m_pushing_last = moves->stopping;
    Motion motion;
    motion.m_seconds = delta;
    motion.m_place = frame.from.place();
    motion.m40 = frame.m60, motion.m_carried = frame.carried;
    Plainly listener(*moves);
    set_place(frame.to.m_matrix, move(options, motion, nullptr, &listener).m_place);
}

void CGrabComponent::free(CEntity& who, bool turns) {
    if (CAnimationComponent* const its = animation_of(who)) its->hold(false);
    if (auto* const moves = dynamic_cast<CMovementComponent*>(who.way(Way::kMovement))) {
        moves->enable(true);
        if (turns) {
            const Matrix turned = turn_by(who.place.angles());
            moves->look = {turned.rows[0][2], turned.rows[1][2], turned.rows[2][2]};
        }
    }
}

void CGrabComponent::let_go() {
    if (const CEntity* const holder = m_holder.get()) {
        m_state = State::kNone, m_asked = {};
        if (CGrabComponent* const theirs = grab_of(*holder)) theirs->let_go();
        return;
    }
    const bool turns = m_grab.m_turns;
    m_state = State::kNone, m_asked = {};
    m_free_seconds = 0;
    CEntity* const target = m_target.get();
    if (target) {                                    // FIX (A): the original reads through null without one
        g_drawer->m_slanted_view = m_slanted_view_before;
        if (CGrabComponent* const theirs = grab_of(*target)) {
            theirs->m_holder = theirs->m_asked = {};
            theirs->m_state = State::kNone;
            theirs->m_free_seconds = 0;
        }
        m_target = {};
        free(*target, true);
        turn_part(*target, Way::kInterpolation, true);
        if (CAbilityComponent* const abilities = abilities_of_either(*target, *entity)) {
            for (const StringId* const each : {&kSlowsTime, &kScan, &kArmor, &kBurst}) abilities->let_use(*each, true);
            abilities->go_back_to(m_ability_before);
        }
    }
    free(*entity, turns);
    if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kSamusMovement))) {
        const Vector3 at = entity->place.place();
        samus->stand_at(at);
        StepFrame frame;
        frame.to.put_at(at);
        samus->find_ground_height(frame);
        entity->put_at(frame.to.place());
        if (samus->hears_nothing) samus->hears_nothing = false, samus->m_hears.m_messages.clear();
    }
    turn_part(*entity, Way::kInterpolation, true);
    turn_ai_on();
    if (target) tell_minds(*target, false), tell(*target, "OnEndGrab", "OnEndGrabbedBy");
}

}  // namespace msr::game
