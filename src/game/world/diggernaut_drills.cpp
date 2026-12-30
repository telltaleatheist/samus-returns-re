#include "game/world/diggernaut_drills.h"

#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/model_joint.h"
#include "game/world/shock_wave.h"

namespace msr::game {

constinit CClass CCharClassManicMinerBotWhippingDrillsAttack::s_class = a_class<CCharClassManicMinerBotWhippingDrillsAttack, CCharClassAttack>("CCharClassManicMinerBotWhippingDrillsAttack");
constinit CClass CCharClassManicMinerBotRotatingDrillsAttack::s_class = a_class<CCharClassManicMinerBotRotatingDrillsAttack, CCharClassAttack>("CCharClassManicMinerBotRotatingDrillsAttack");
constinit CClass CCharClassManicMinerBotCrushingDrillsAttack::s_class = a_class<CCharClassManicMinerBotCrushingDrillsAttack, CCharClassAttack>("CCharClassManicMinerBotCrushingDrillsAttack");
constinit CClass CManicMinerBotWhippingDrillsAttack::s_class = a_class<CManicMinerBotWhippingDrillsAttack, CAttack>("CManicMinerBotWhippingDrillsAttack");
constinit CClass CManicMinerBotRotatingDrillsAttack::s_class = a_class<CManicMinerBotRotatingDrillsAttack, CAttack>("CManicMinerBotRotatingDrillsAttack");
constinit CClass CManicMinerBotCrushingDrillsAttack::s_class = a_class<CManicMinerBotCrushingDrillsAttack, CAttack>("CManicMinerBotCrushingDrillsAttack");

namespace {

const StringId kTurns("attackrotatingdrills"), kThrows("attackrockthrowing");

CManicMinerBotAIComponent* machine_of(const CEntity& own) { return dynamic_cast<CManicMinerBotAIComponent*>(own.way(Way::kAI)); }

}  // namespace

StringId plays_now(const CEntity& machine) {
    const CAnimationComponent* const animation = animation_of(machine);
    const Action* const its = animation ? animation->action_in("FullBody") : nullptr;
    return its ? its->name : StringId("");
}

CEntity* make_where_it_is(const CEntity& machine, const StringId& actor) {
    constexpr uint8_t kMade = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, as what is fired
    CEntity* const its = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kMade);
    if (its) its->put_at(machine.place.place());
    return its;
}

StringId CCharClassManicMinerBotWhippingDrillsAttack::action(const CEntity& own) const {
    if (!own.way(Way::kAnimation)) return m_action;
    const StringId now = plays_now(own);
    const CEntity* const her = target_of(own);
    if (her && own.place.place().x > her->place.place().x) return now == kTurns ? StringId("attackrotatingdrills2whippingleft") : now == kThrows ? StringId("attackrockthrowing2whippingleft") : m_from_left;
    return now == kTurns ? StringId("attackrotatingdrills2whippingright") : now == kThrows ? StringId("attackrockthrowing2whippingright") : m_from_right;
}

StringId CCharClassManicMinerBotRotatingDrillsAttack::action(const CEntity& own) const {
    static const StringId kToRight("attackwhippingdrillsl2r"), kToLeft("attackwhippingdrillsr2l");
    const StringId now = plays_now(own);
    return now == kToRight ? StringId("attackwhippingdrillsl2r2rotdrills") : now == kToLeft ? StringId("attackwhippingdrillsr2l2rotdrills") : now == kThrows ? StringId("attackrockthrowing2rotdrills") : m_action;
}

void CManicMinerBotWhippingDrillsAttack::take_settings(const CCharClassAttack* its) {
    COmegaStrikes::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassManicMinerBotWhippingDrillsAttack*>(its);
}

void CManicMinerBotWhippingDrillsAttack::begins() {
    m_done = 0;
    COmegaStrikes::begins();
    if (CManicMinerBotAIComponent* const ai = machine_of(*m_entity)) ai->m_has_whipped = true;
}

bool CManicMinerBotWhippingDrillsAttack::action_ended(const Action& ended) {
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (!animation || !m_its_own) return true;       // FIX (A): the original reads its settings through null
    const CCharClassManicMinerBotWhippingDrillsAttack& its = *m_its_own;
    const bool right = ended.name == its.m_to_right;
    if (!right && !(ended.name == its.m_to_left)) return true;
    if (++m_done < its.m_times) {
        animation->play(right ? its.m_turns_right : its.m_turns_left);
        return true;
    }
    CManicMinerBotAIComponent* const ai = machine_of(*m_entity);
    if (!ai || !ai->goes_over_from(*this)) animation->play(right ? its.m_ends_right : its.m_ends_left);
    return false;
}

void CManicMinerBotRotatingDrillsAttack::begins() {
    if (CManicMinerBotAIComponent* const ai = machine_of(*m_entity)) ai->m_has_turned_drills = true;
    COmegaStrikes::begins();
}

bool CManicMinerBotRotatingDrillsAttack::action_ended(const Action& ended) {
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (!animation || !(ended.name == kTurns)) return true;
    CManicMinerBotAIComponent* const ai = machine_of(*m_entity);
    if (!ai || !ai->goes_over_from(*this)) animation->play(StringId("attackrotatingdrillsend"));
    return false;
}

void CManicMinerBotCrushingDrillsAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassManicMinerBotCrushingDrillsAttack*>(its);
}

void CManicMinerBotCrushingDrillsAttack::begins() {
    static const StringId kShows("manicminerbotcrushing");
    if (CEntity* const shows = make_where_it_is(*m_entity, kShows)) m_shows = EntityHandle(shows);
}

void CManicMinerBotCrushingDrillsAttack::ends() {
    if (CEntity* const shows = m_shows.get()) game_entities().delete_later(*shows);   // 0x001D71EC
    m_shows = {};
}

ShockWave CManicMinerBotCrushingDrillsAttack::wave() const {
    constexpr float kFar = 1050.0f;
    ShockWave wave;
    wave.m_actor = StringId("floorshockwave");
    wave.m_on_floor = true;
    wave.m_most = kFar;
    wave.m_seconds = m_its_own ? m_its_own->m_wave_seconds : 0;   // FIX (A): the original reads its settings through null
    wave.m_side = uint32_t(Side::kPlayers);
    wave.m_hit.m_damage_name = StringId("fDamageManicMinerBotCrushingDrillsSonicWave");
    wave.m_hit.m_damage = CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_crushing_drills_sonic_wave;
    return wave;
}

void CManicMinerBotCrushingDrillsAttack::event_148() {
    static const StringId kDrills[] = {StringId("L01_Drill_SKN"), StringId("R01_Drill_SKN")};
    if (!m_entity->way(Way::kModelUpdater)) return;
    ShockWave so = wave();
    for (const StringId& each : kDrills) {
        place_of_joint(*m_entity, each, &so.m_at);
        send_shock_wave(so, *m_entity);
    }
}

}  // namespace msr::game
