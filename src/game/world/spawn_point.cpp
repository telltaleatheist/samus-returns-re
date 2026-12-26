#include "game/world/spawn_point.h"

#include <bit>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/reflection/declare.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_group.h"
#include "game/world/start_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CSpawnPointComponent::s_class = a_class<CSpawnPointComponent, CComponent>("CSpawnPointComponent");
constinit CClass CFleechSwarmSpawnPointComponent::s_class = a_class<CFleechSwarmSpawnPointComponent, CSpawnPointComponent>("CFleechSwarmSpawnPointComponent");

namespace {
using Text = char[MemoryStream::kText + 1];
}

void CSpawnPointComponent::declare(Declare<CSpawnPointComponent>& d) {
    using C = CSpawnPointComponent;
    d.function<&C::activate>("Activate");
    d.function<&C::deactivate>("Deactivate");
    d.read_only<&C::group>("sSpawnGroup");
}

void CSpawnPointComponent::activate() { log_once("A call that does nothing yet, as spawning isn't ported: Activate"); }
void CSpawnPointComponent::deactivate() { log_once("A call that does nothing yet, as spawning isn't ported: Deactivate"); }

CSpawnPointComponent::~CSpawnPointComponent() {
    if (CSpawnGroupComponent* const its = spawn_group()) its->forget(*this);   // FIX (A): the original's group goes on with it
}

const char* CSpawnPointComponent::group() const {
    const CSpawnGroupComponent* const its = spawn_group();
    return its ? its->entity->name.c_str() : "";
}

CSpawnGroupComponent* CSpawnPointComponent::spawn_group() const {
    static const StringId kSpawnGroup("SPAWNGROUP");
    const CEntity* const its = m_group.get();
    return its ? dynamic_cast<CSpawnGroupComponent*>(its->part(kSpawnGroup)) : nullptr;
}

// "sssssb", then what may be missing: "b", "fi", "s", "s", "bb", "s". Left out: the two shapes (0x0038A128, 0x0038AC48), and the function that is asked first.
void CSpawnPointComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    m_was_on = StringId((std::string("entity_") + entity->name.c_str() + "_enabled").c_str());
    Text its_group, text;
    const auto flag = [&given](bool& to) {
        uint8_t is = 0;
        if (given.has_more()) given.read(&is, 1), to = is != 0;
    };
    given.read_text(its_group);
    given.read_text(text);
    makes = StringId(*text ? text : "skeleton_light");
    given.read_text(text);
    m_first_action = StringId(text);
    given.read_text(text);
    given.read_text(text);
    m_tells.set(text);
    flag(m_on_ground), flag(m_needs_room);
    if (given.has_more()) given.read(&m_not_before, 4), given.read(&m_most, 4);
    for (int shape = 0; shape < 2; ++shape)
        if (given.has_more()) given.read_text(text);
    bool is_on = true;
    flag(is_on), flag(m_is_kept);
    if (given.has_more()) {
        given.read_text(text);
        if (*text) m_route = StringId(text);
    }
    if (m_is_kept && g_game) g_game->m_board.get(section_of_level(), m_was_on, &is_on);
    entity->turn(is_on);
    static const StringId kSpawnGroup("SPAWNGROUP");
    const ScenarioEntities* const scenario = entity->group ? entity->group : game_entities().m_scenario;
    const CEntity* const other = scenario ? scenario->find(StringId(its_group)) : nullptr;   // the group is before its points in the list
    if (auto* const its = other ? dynamic_cast<CSpawnGroupComponent*>(other->part(kSpawnGroup)) : nullptr) its->add(*this);
}

int32_t CSpawnPointComponent::call(FunctionCall& given) {
    static const StringId kCharClass("CharClass"), kNotYet[] = {StringId("MaxToGenerate"), StringId("NumGenerated"), StringId("StartAnimation"), StringId("SpawnOnFloor"),
                                                               StringId("OnBeforeGenerate"), StringId("OnEntityGenerated"), StringId("RenderDebug")};
    if (given.function == kCharClass && given.m30) {
        Text text;
        given.arguments.move_to(0);
        given.arguments.read_text(text);
        makes = StringId(text);
        return 1;
    }
    for (const StringId& name : kNotYet)
        if (given.function == name && given.m30) {
            log_once(std::string("A call that does nothing yet, as spawning isn't ported: ") + name.c_str());
            return 1;
        }
    return CComponent::call(given);
}

// Left out: the scenario's list of those that have something to make (its +0x2BC).
void CSpawnPointComponent::use_file() {
    if (!makes.empty() && g_actor_classes) g_actor_classes->use(makes);
}

void CSpawnPointComponent::let_file_go() {
    if (!makes.empty() && g_actor_classes) g_actor_classes->let_go(makes);
}

void CSpawnPointComponent::entered(ScenarioEntities&) {
    if (!m_group.get()) use_file();
}

void CSpawnPointComponent::left(ScenarioEntities&) {
    if (!m_group.get()) let_file_go();
}

bool is_any_time(float seconds) { return std::bit_cast<int32_t>(seconds) > 0x34000000; }

// FIX (A): one without a group makes what it is asked for whenever it is. The original reads the group's pause through null.
bool CSpawnPointComponent::may_make(float since_began) {
    if (!is_enabled || !entity->on) return false;
    if (!(since_began < 0 || m_not_before <= canonical(since_began + 0x1p-23f))) return false;
    CSpawnGroupComponent* const its = spawn_group();
    if (its && its->m_again) {
        if (m_most >= 0 && static_cast<uint32_t>(m_most) <= static_cast<uint32_t>(m_count)) return false;
    } else if (its && m_died && is_any_time(its->m_pause) && its->m_left_at >= 0 && canonical(game_entities().game_time() - its->m_left_at) < its->m_pause) {
        return false;
    }
    if (g_entity_store && g_entity_store->has(makes) && g_entity_store->at_rest(makes) < 1) return false;
    if (!m_needs_room || has_room()) return true;
    if (its) its->m_since_made = 0;
    return false;
}

// Nothing that can be hit is where it would stand: a box as wide and high as its actor file says, and its collision part's settings add to it.
bool CSpawnPointComponent::has_room() const {
    static const StringId kCollision("COLLISION");
    const CCharClass* const of = g_actor_classes ? g_actor_classes->find(makes) : nullptr;
    if (!g_level_shapes || !of) return true;
    Vector3 added{0, 0, 0};
    for (const auto& part : of->parts) {
        if (!(part->name == kCollision)) continue;
        if (const auto* const its = dynamic_cast<const CCharClassCollisionComponent*>(part.get())) added = its->size_added_at_spawn_point;
        break;
    }
    const Vector2 half{canonical(canonical(of->mFC.x + added.x) * 0.5f), canonical(canonical(of->mFC.y + added.y) * 0.5f)};
    BoxShape box;
    box.m_least = {canonical(-half.x), canonical(of->mF8 - half.y)};
    box.m_most = {half.x, canonical(half.y + of->mF8)};
    Matrix there = scale_matrix(1, 1, 1);
    const Vector3& at = entity->place.place();
    there.rows[0][3] = at.x, there.rows[1][3] = at.y, there.rows[2][3] = at.z;
    return !g_level_shapes->m_space.test_shape(kHittableEnemyNoAutoaim | kHittableEnemy | kHittablePlayer, box, there, nullptr);
}

// Left out: the functions of scripts that are asked first and may say no (0x0020F41C), and that its AI hears that it was made (its vtable +0x150).
CEntity* CSpawnPointComponent::make() {
    CCharClass* const of = g_actor_classes ? g_actor_classes->find(makes) : nullptr;
    const std::string name = std::string(entity->name.c_str()) + "_" + makes.c_str();
    CEntity* const creature = make_entity(game_entities(), name.c_str(), of, kListed | kBeginsPlay | kFromStore | kWaitsForGroup);
    if (!creature) return nullptr;
    Vector3 at = entity->place.place();
    if (m_on_ground) at = ground_under(*creature, at);
    creature->put_at(at);
    creature->face(entity->place.angles());
    tell_movement(*creature, StringId("LastValidZDepth"), at.z);
    const CEntity* const of_scenario = m_group.get() ? m_group.get() : entity;
    if (of_scenario->group) of_scenario->group->add(creature);
    CAnimationComponent* const plays = animation_of(*creature);
    const auto starts = [plays](const StringId& action) { return !action.empty() && plays->play(action, 0.0f, kAgain); };
    if (plays && (starts(m_first_action) || starts(plays->m_spawn_action))) plays->step(0.0f);
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(creature->way(Way::kModelUpdater)); model && model->m_held) model->m_held->m_object.step_at_once(0.0f, true);
    came(*creature);
    ++m_count;
    m_last = EntityHandle(creature);
    return creature;
}

// Left out: the function of the level's script (m_tells).
void CSpawnPointComponent::came(CEntity& creature) {
    CSpawnGroupComponent* const its = spawn_group();
    if (m_most < 0 && !(its && its->m_again)) m_died = false;
    creature.made_by = entity->name;
    if (its) its->creature_came(creature);
}

bool CFleechSwarmSpawnPointComponent::may_make(float) {
    log_once("A spawn point of a swarm makes nothing yet, as that isn't ported");
    return false;
}

}  // namespace msr::game
