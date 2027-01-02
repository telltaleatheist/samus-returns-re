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
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fleech_swarm.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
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

void CSpawnPointComponent::activate() { turn(true); }
void CSpawnPointComponent::deactivate() { turn(false); }

void CSpawnPointComponent::turn(bool on) {
    entity->turn(on);
    if (m_is_kept && g_game) g_game->m_board.set(section_of_level(), m_was_on, on);
}

CSpawnPointComponent::CSpawnPointComponent() = default;

CSpawnPointComponent::~CSpawnPointComponent() {
    for (Collider* const each : {m_area.get(), m_edge.get()})
        if (each) (void)each->m_shape.release();
    if (CSpawnGroupComponent* const its = spawn_group()) its->forget(*this);   // FIX (A): the original's group goes on with it
}

namespace {
std::unique_ptr<Collider> collider_of(Shape& shape) {
    auto made = std::make_unique<Collider>();
    made->m_in_tree = true;
    made->m_shape.reset(&shape);
    made->m_layers = kAi;
    made->m8A = true;
    return made;
}

// The shape is the level's: one that was there before stays with the level.
void replace(std::unique_ptr<Collider>& old, Shape& shape) {
    if (old) (void)old->m_shape.release();
    old = collider_of(shape);
}
}  // namespace

void CSpawnPointComponent::fight_within(Shape& shape) { replace(m_area, shape); }

void CSpawnPointComponent::stay_within(Shape& shape) {
    m_within.reset();
    replace(m_edge, shape);
    m_within = std::make_unique<Space>(StringId(entity->name));
    m_within->add(*m_edge);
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

// "sssssb", then what may be missing: "b", "fi", "s", "s", "bb", "s". Left out: the function that is asked first.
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
    const auto* const level = static_cast<const Scenario*>(entity->group ? entity->group : game_entities().m_scenario);
    for (const auto take : {&CSpawnPointComponent::fight_within, &CSpawnPointComponent::stay_within}) {
        if (!given.has_more()) break;
        given.read_text(text);
        if (const LevelShape* const shape = *text && level ? msr::game::find(level->m_shapes, StringId(text)) : nullptr) (this->*take)(*shape->shape);
    }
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

// Left out: the function that is asked first.
int32_t CSpawnPointComponent::call(FunctionCall& given) {
    static const StringId kMost("MaxToGenerate"), kMade("NumGenerated"), kCharClass("CharClass"), kNothing("RenderDebug"), kFirstAction("StartAnimation"), kOnGround("SpawnOnFloor"),
        kAsked("OnBeforeGenerate"), kTells("OnEntityGenerated"), kMake("GenerateEntity");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    const auto take = [&values](auto& to) { return values.move_to(0), static_cast<int32_t>(values.read(&to, sizeof to) != 0); };
    Text its_text;
    const auto text = [&]() -> const char* { return values.move_to(0), values.read_text(its_text), its_text; };
    if (!given.m30) {
        if (name == kMost) return values.write(&m_most, sizeof m_most) != 0;
        if (name == kMade) return values.write(&m_count, sizeof m_count) != 0;
        return CComponent::call(given);
    }
    if (name == kMost) return take(m_most);
    if (name == kMade) return take(m_count);
    if (name == kCharClass) return makes = StringId(text()), 1;
    if (name == kFirstAction) return m_first_action = StringId(text()), 1;
    if (name == kOnGround) return take(m_on_ground), 1;
    if (name == kTells) return m_tells.set(text()), 1;
    if (name == kAsked) return log_once("A call that does nothing yet, as spawn points ask no script first: OnBeforeGenerate"), 1;
    if (name == kMake) return make(), 1;
    return name == kNothing ? 1 : CComponent::call(given);
}

// Left out: the scenario's list of those that have something to make (its +0x2BC).
void CSpawnPointComponent::use_file() {
    if (!makes.empty() && g_actor_classes && g_actor_classes->use(makes)) ++m_uses;
}

// FIX (bug): the original also gives back a use that it never had, as the file wasn't there. docs/fixes.md
void CSpawnPointComponent::let_file_go() {
    if (m_uses == 0) return;
    --m_uses;
    if (g_actor_classes) g_actor_classes->let_go(makes);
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

// Left out: the functions of scripts that are asked first and may say no (0x0020F41C).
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
    creature->made_by = entity->name;
    if (auto* const ai = dynamic_cast<CAIComponent*>(creature->way(Way::kAI))) ai->came_from_point();
    came(*creature);
    ++m_count;
    m_last = EntityHandle(creature);
    return creature;
}

void CSpawnPointComponent::came(CEntity& creature) {
    CSpawnGroupComponent* const its = spawn_group();
    if (m_most < 0 && !(its && its->m_again)) m_died = false;     // FIX (A): the original reads through null without a group
    creature.made_by = entity->name;
    if (its) its->creature_came(creature);
    if (!script_of(*entity) || !*m_tells.c_str() || !script::find_function(lua::g_state, m_tells.c_str())) return;
    script::push_object(lua::g_state, *entity);
    script::push_object(lua::g_state, creature);
    script::call_pushed(lua::g_state, 2, m_tells.c_str());
}

// Left out: that a Metroid's point is noted on the blackboard (in 0x0038A35C).
void CSpawnPointComponent::died(const CEntity& creature) {
    CSpawnGroupComponent* const its = spawn_group();
    if (!its) return;
    if (m_most < 0 && !its->m_again) m_died = true;
    its->creature_died(creature);
}

CSpawnPointComponent* point_of(const CEntity& creature) {
    static const StringId kSpawnPoint("SPAWNPOINT");
    const CEntity* const its = game_entities().find(creature.made_by, EntityLists::kAsScripts);
    return its ? dynamic_cast<CSpawnPointComponent*>(its->part(kSpawnPoint)) : nullptr;
}

void CFleechSwarmSpawnPointComponent::prepare() {
    const CEntity* const her = game_entities().m_player.get();
    m_leeches = ObjectRef(her ? leeches_on(*her) : nullptr);
}

bool CFleechSwarmSpawnPointComponent::may_make(float since_began) {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kFull("spawnpointflechswarm"), kEmpty("spawnpointflechswarmb");
    const CInventoryComponent* const items = items_of_player();
    const bool safe = items && items->amount(kGravity) > 0;
    if (is_enabled == safe) {
        if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) model->show_part(kFull, !safe), model->show_part(kEmpty, safe);
        enable(!safe);
    }
    if (!CSpawnPointComponent::may_make(since_began)) return false;
    const auto* const leeches = static_cast<const CFleechSwarmEffectsComponent*>(m_leeches.get());
    if (!leeches) return true;
    if (leeches->m_state != CFleechSwarmEffectsComponent::State::kNone) return false;
    const CSpawnGroupComponent* const its = spawn_group();
    return !its || its->m_pause <= leeches->since_end();
}

}  // namespace msr::game
