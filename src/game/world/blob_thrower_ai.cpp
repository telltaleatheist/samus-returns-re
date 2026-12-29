#include "game/world/blob_thrower_ai.h"

#include <cfloat>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/bee_swarm.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBlobThrowerSwarmAttack::s_class = a_class<CCharClassBlobThrowerSwarmAttack, CCharClassAttack>("CCharClassBlobThrowerSwarmAttack");
constinit CClass CBlobThrowerSwarmAttack::s_class = a_class<CBlobThrowerSwarmAttack, CAttack>("CBlobThrowerSwarmAttack");
constinit CClass CCharClassBlobThrowerAIComponent::s_class = a_class<CCharClassBlobThrowerAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassBlobThrowerAIComponent");
constinit CClass CBlobThrowerAIComponent::s_class = a_class<CBlobThrowerAIComponent, CBehaviorTreeAIComponent>("CBlobThrowerAIComponent");

namespace {

using Places = std::vector<Vector3>;

Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 more(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float square(const Vector3& v) { return canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z)); }

// How far to the right of it she is; without a player none. FIX (A): the original reads through null.
float her_side(const CEntity& own) {
    const CEntity* const her = game_entities().m_player.get();
    return her ? canonical(her->place.place().x - own.place.place().x) : 0;
}

CBeeSwarmControllerComponent* bees_of(const CEntity& swarm) { return dynamic_cast<CBeeSwarmControllerComponent*>(swarm_controller_of(swarm)); }

void put_on(CBeeSwarmControllerComponent& bees, const LevelPath* path, const LevelPath* attack) { bees.m_logic_path = path, bees.m_attack_path = attack; }

}  // namespace

// The attack

void CBlobThrowerSwarmAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassBlobThrowerSwarmAttack*>(its);
}

bool CBlobThrowerSwarmAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    if (action_has(*m_entity, "Attack") || !CAttack::may_be_chosen(asked, preset)) return false;
    const auto* const ai = dynamic_cast<const CBlobThrowerAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->m_its_own && ai->m_its_own->m_between_swarms < ai->m_without;
}

StringId CBlobThrowerSwarmAttack::action(CEntity&) const {
    static const StringId kLeft("leftattackblobthrow"), kRight("rightattackblobthrow");
    return m_entity->way(Way::kAnimation) && !(her_side(*m_entity) < 0) ? kRight : kLeft;
}

// As long as not all of it is seen it goes on without a swarm.
void CBlobThrowerSwarmAttack::event_148() {
    if (is_all_on_screen(*m_entity)) return make_swarm();
    auto* const animation = dynamic_cast<CAnimationComponent*>(m_entity->way(Way::kAnimation));
    if (const Action* const now = animation ? animation->action_in("FullBody") : nullptr) animation->play(StringId(now->m24), -1.0f, 1);
}

void CBlobThrowerSwarmAttack::make_swarm() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    const CSpawnPointComponent* const point = m_entity->way(Way::kLife) ? point_of(*m_entity) : nullptr;
    CSpawnGroupComponent* const group = point ? point->spawn_group() : nullptr;
    auto* const ai = dynamic_cast<CBlobThrowerAIComponent*>(m_entity->way(Way::kAI));
    if (!group || !ai || !ai->m_its_own || !m_its_own) return;   // FIX (A): for the settings, which the original reads through null
    const std::string name = std::string(m_entity->name.c_str()) + "#swarm";
    CEntity* const swarm = make_entity(game_entities(), name.c_str(), g_actor_classes ? g_actor_classes->find(m_its_own->m_swarm) : nullptr, kFlags);   // 0x001C8540
    if (!swarm) return;
    const Vector3 place = ai->swarm_place();
    swarm->put_at(place);
    swarm->face(m_entity->place.angles());
    swarm->made_by = m_entity->name;
    group->belongs(*swarm);
    ai->let_out(*swarm, place);
}

Vector3 comes_to_path(const LevelPath& path, const Vector3& place, float far, bool to_right) {
    const LevelPath::Nearest its = path.nearest(place);
    if (its.line < 0) return place;                  // FIX (A): a path without a line; the original reads before its first
    const Places& line = path.lines[static_cast<size_t>(its.line)];
    const auto at = [&line](int32_t node) { return line[static_cast<size_t>(node)]; };
    Vector3 now = more(at(its.node), scaled(less(at(its.node + 1), at(its.node)), its.share));
    float still = canonical(std::sqrt(canonical(canonical(far * far) - its.square)));
    for (int32_t node = to_right ? its.node + 1 : its.node; still > 0 && node >= 0 && node < static_cast<int32_t>(line.size()); node += to_right ? 1 : -1) {
        const Vector3 way = less(at(node), now);
        const float length = canonical(std::sqrt(square(way)));
        if (still <= length) return more(now, scaled(scaled(way, still), canonical(1.0f / length)));
        still = canonical(still - length);
        now = at(node);
    }
    return now;
}

// The settings

void CCharClassBlobThrowerAIComponent::declare(Declare<CCharClassBlobThrowerAIComponent>& d) {
    using C = CCharClassBlobThrowerAIComponent;
    d.field<&C::m_between_swarms>("m_fTimeForNextAttack", 3.0f);
    d.field<&C::m_comes_far>("m_fSpawnDistance", 300.0f);
    d.field<&C::m_swarm>("m_sSwarmCharclassName", "");
    d.property<&C::m_left>("m_v3SwarmLeftSpawnOffset", {0, 0, 0});
    d.property<&C::m_right>("m_v3SwarmRightSpawnOffset", {0, 0, 0});
}

void CCharClassBlobThrowerAIComponent::add_attacks() {
    m_attack.m_name = StringId("SWARM_ATTACK");
    m_attack.m_action = StringId("attackblobthrow");
    m_attack.m_flying = CCharClassAttack::Flying::kNot;
    m_attack.m_on_screen = true;
    m_attack.m_on_screen_for = 0.01f;
    m_attack.m_sight = Sight::kNone;
    m_attack.m_after_begin = 0.33f;
    m_attack.m_after_pause = m_attack.m_reaches_target = false;
    m_attack.m_swarm = m_swarm;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 1.0f;
    preset->m_looks_to_target = preset->m_looks_away = false;
    m_attack.add_preset(std::move(preset));
}

const StringId& CCharClassBlobThrowerAIComponent::shield_sound(uint32_t kinds) const {
    static const StringId kOne("weapons/wboost_impact_01.wav"), kTwo("weapons/wboost_impact_02.wav"), kThree("weapons/wboost_impact_03.wav"), kFour("weapons/wboost_impact_04.wav"),
        kFive("weapons/wboost_impact_05.wav");
    return kinds & kWeaponBoost ? any_of({&kOne, &kTwo, &kThree, &kFour, &kFive}) : any_shield_sound();
}

// The thrower

void CBlobThrowerAIComponent::declare(Declare<CBlobThrowerAIComponent>& d) {
    using C = CBlobThrowerAIComponent;
    d.function<&C::add_left_paths>("AddLeftSwarmPaths");
    d.function<&C::add_right_paths>("AddRightSwarmPaths");
    d.function<&C::add_change_path>("AddChangeSwarmPath");
    d.told<&C::add_dead_paths>("AddDeadSwarmPaths", "s");   // one letter, though it reads two names
}

void CBlobThrowerAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_its_own = dynamic_cast<const CCharClassBlobThrowerAIComponent*>(its);
    m_attacks.append(&m_attack);
    m_attack.take_settings(m_its_own ? &m_its_own->m_attack : nullptr);
}

// One that is peaceful shows no nest.
void CBlobThrowerAIComponent::begin_play() {
    static const StringId kPeaceful("bPeaceful"), kNest("C01_Nest_Ch001");
    CBehaviorTreeAIComponent::begin_play();
    const float seconds = m_its_own ? canonical(m_its_own->m_between_swarms - 0.5f) : 0;
    m_without = seconds > 0 ? seconds : 0;
    bool is_peaceful = false;
    m_values.get(section(), kPeaceful, &is_peaceful);
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) model->show_part(kNest, !is_peaceful);
}

void CBlobThrowerAIComponent::put_away() {
    CBehaviorTreeAIComponent::put_away();
    m_without = m_side = 0;
}

void CBlobThrowerAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    const CEntity* const swarm = m_swarm.get();
    if (!swarm || is_dead(swarm)) m_without = canonical(m_without + delta);
    else if (life_of(*entity) && !is_dead(entity)) follow_her();
}

void CBlobThrowerAIComponent::died(const Hit&) {
    const CEntity* const swarm = m_swarm.get();
    if (!swarm) return;
    if (CBeeSwarmControllerComponent* const bees = bees_of(*swarm)) put_on(*bees, m_dead.m_path, m_dead.m_attack);
    m_swarm = {};
}

void CBlobThrowerAIComponent::met_beam_burst(const Hit&, bool) { start_action(*entity, "impact"); }

// The swarm

Vector3 CBlobThrowerAIComponent::swarm_place() const {
    if (!m_its_own) return entity->place.place();    // FIX (A): the original reads through null
    return more(entity->place.place(), 0 <= her_side(*entity) ? m_its_own->m_right : m_its_own->m_left);
}

void CBlobThrowerAIComponent::let_out(CEntity& swarm, const Vector3& place) {
    take_swarm(swarm);
    CBeeSwarmControllerComponent* const bees = bees_of(swarm);
    if (!bees || !bees->m_logic_path || !m_its_own) return;
    const Vector3 to = comes_to_path(*bees->m_logic_path, place, m_its_own->m_comes_far, 0 <= canonical(place.x - entity->place.place().x));
    bees->come_out(place, to);
    swarm.put_at(to);
}

void CBlobThrowerAIComponent::take_swarm(CEntity& swarm) {
    m_swarm = EntityHandle(&swarm);
    m_without = m_side = 0;
    if (CBeeSwarmControllerComponent* const bees = bees_of(swarm)) bees->m_thrower = EntityHandle(entity);
    follow_her();
}

void CBlobThrowerAIComponent::follow_her() {
    const CEntity* const swarm = m_swarm.get();
    if (!swarm) return;
    const float side = her_side(*entity);
    const bool to_right = m_side <= 0 && side > 0;
    if (!to_right && !(0 <= m_side && side < 0)) return;
    const Side& to = to_right ? m_right : m_left;
    const Meets &from_meets = to_right ? m_left_meets : m_right_meets, &to_meets = to_right ? m_right_meets : m_left_meets;
    CBeeSwarmControllerComponent* const bees = bees_of(*swarm);
    if (!bees || bees->m_logic_path == to.m_path) return;
    if (m_side == 0) {
        put_on(*bees, to.m_path, to.m_attack);
        m_side = side;
    } else if (bees->change_path({.m_logic = to.m_path, .m_attack = to.m_attack, .m_along = m_change, .m_leaves = from_meets.m_own, .m_enters = from_meets.m_change, .m_ends = to_meets.m_change, .m_goes_on = to_meets.m_own})) {
        m_side = side;
    }
}

// What the script tells it

namespace {

// The first two of the places that are nearest to each other. FIX (A): of a path without a line none, where the original reads past its lines. @ 0x003B23D0
void find_meeting(const LevelPath* own, const LevelPath* change, CBlobThrowerAIComponent::Meets* meets) {
    if (!own || !change || own->lines.empty() || change->lines.empty()) return;
    const Places &a = own->lines.front(), &b = change->lines.front();
    float least = FLT_MAX;
    for (size_t i = 0; i < a.size(); ++i) {
        for (size_t k = 0; k < b.size(); ++k) {
            const float far = square(less(b[k], a[i]));
            if (far < least) least = far, *meets = {static_cast<int32_t>(i), static_cast<int32_t>(k)};
        }
    }
}

// The second isn't looked for without the first.
void find_paths(const char* path, const char* attack, CBlobThrowerAIComponent::Side* side) {
    side->m_path = level_path(path);
    if (side->m_path) side->m_attack = level_path(attack);
}

}  // namespace

void CBlobThrowerAIComponent::add_left_paths(const char* path, const char* attack) {
    find_paths(path, attack, &m_left);
    find_meeting(m_left.m_path, m_change, &m_left_meets);
}

void CBlobThrowerAIComponent::add_right_paths(const char* path, const char* attack) {
    find_paths(path, attack, &m_right);
    find_meeting(m_right.m_path, m_change, &m_right_meets);
}

void CBlobThrowerAIComponent::add_change_path(const char* path) {
    m_change = level_path(path);
    find_meeting(m_left.m_path, m_change, &m_left_meets);
    find_meeting(m_right.m_path, m_change, &m_right_meets);
}

void CBlobThrowerAIComponent::add_dead_paths(MemoryStream& given) {
    char path[MemoryStream::kText + 1], attack[MemoryStream::kText + 1];   // FIX (A): the original has room for 127 letters each
    given.read_text(path), given.read_text(attack);
    find_paths(path, attack, &m_dead);
}

}  // namespace msr::game
