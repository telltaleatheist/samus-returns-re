#include "game/world/spawn_group.h"

#include <algorithm>
#include <bit>
#include <span>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/shots.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CSpawnGroupComponent::s_class = a_class<CSpawnGroupComponent, CComponent>("CSpawnGroupComponent");

void CSpawnGroupComponent::declare(Declare<CSpawnGroupComponent>& d) {
    using C = CSpawnGroupComponent;
    d.read_only<&C::arena>("sArenaId");
    d.function<&C::begin>("EnableSpawnGroup");
    d.function<&C::stop>("DisableSpawnGroup");
}

// The level that it is in. 0x0020A154
Scenario* CSpawnGroupComponent::scenario() const { return static_cast<Scenario*>(entity && entity->group ? entity->group : game_entities().m_scenario); }

CSpawnGroupComponent::~CSpawnGroupComponent() {
    if (Scenario* const its = entity ? scenario() : nullptr) {
        if (*arena()) its->m_arenas.remove(*this);
        std::erase_if(its->m_metroid_groups, [this](const auto& each) { return !each || each.get() == this; });
    }
    if (m_area_is_levels) (void)m_area->m_shape.release();
}

// "bbiifsssssssss", then what may be missing: "b", "b", "s", "ffffff", "b", "ff", "i", "s", "b". Left out: the nine names of functions, which the cartridge's
// levels leave empty, and the second "ff", of which the first number goes to +0x1CC, that nothing found reads.
void CSpawnGroupComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    char text[MemoryStream::kText + 1] = "";
    const auto flag = [&given](bool& to) {
        uint8_t is = 0;
        if (given.has_more()) given.read(&is, 1), to = is != 0;
    };
    flag(m_again), flag(m_no_limit);
    given.read(&m_most, 4), given.read(&m_most_at_once, 4), given.read(&m_pause, 4);
    for (int i = 0; i < 9; ++i) given.read_text(text);
    flag(m_is_kept), flag(m_begins_by_itself);
    *text = 0;
    if (given.has_more()) given.read_text(text);
    float box[6] = {0, 0, 0, 10000.0f, 10000.0f, 10000.0f};   // from its entity to the middle, then how long the sides are
    if (given.has_more()) given.read(box, sizeof box);
    Shape* shape = nullptr;
    if (*text) {
        const Scenario* const level = scenario();
        if (const LevelShape* const its = level ? find(level->m_shapes, StringId(text)) : nullptr) shape = its->shape.get(), m_area_is_levels = true;
    } else {
        const Vector3& at = entity->place.place();
        const Vector2 middle{canonical(at.x + box[0]), canonical(at.y + box[1])}, half{canonical(box[3] * 0.5f), canonical(box[4] * 0.5f)};
        auto* const area = new BoxShape;
        area->m_least = {canonical(middle.x - half.x), canonical(middle.y - half.y)};
        area->m_most = {canonical(middle.x + half.x), canonical(middle.y + half.y)};
        shape = area;
    }
    if (shape) {                                     // in no space, and on no layer: only touches_player() asks
        m_area = std::make_unique<Collider>();
        m_area->m_shape.reset(shape);
        m_area->m_layers = 0;
        m_area->m_in_tree = true;
    }
    bool unused = false;
    float two[2];
    flag(unused);
    if (given.has_more()) given.read(two, sizeof two);
    if (given.has_more()) given.read(&m_first, 4);
    if (given.has_more()) given.read_text(text), m_arena = StringId(text);
    flag(m_waits_for_others);
}

void CSpawnGroupComponent::entered(ScenarioEntities&) {
    for (CSpawnPointComponent* const point : m_points) point->use_file();
}

void CSpawnGroupComponent::left(ScenarioEntities&) {
    for (CSpawnPointComponent* const point : m_points) point->let_file_go();
}

// One of Metroids is noted by the scenario.
void CSpawnGroupComponent::add(CSpawnPointComponent& point) {
    m_points.push_back(&point);
    point.m_group = EntityHandle(entity);
    Scenario* const its = is_metroid(point.makes) ? scenario() : nullptr;
    if (!its || std::ranges::any_of(its->m_metroid_groups, [this](const auto& each) { return each.get() == this; })) return;
    its->m_metroid_groups.emplace_back(this);
    its->m_arenas.add(*this);
}

void CSpawnGroupComponent::forget(const CSpawnPointComponent& point) { std::erase(m_points, &point); }

// FIX (A): false for a player without a movement. The original reads through null.
bool CSpawnGroupComponent::touches_player() const {
    const CEntity* const player = game_entities().m_player.get();
    auto* const its = player ? dynamic_cast<CCharacterMovement*>(player->way(Way::kPlayerMovement)) : nullptr;
    Collider* const hers = its && m_area ? its->collider() : nullptr;
    return hers && colliders_touch(*m_area, *hers);
}

void CSpawnGroupComponent::turned_on() {
    if (!m_on && m_begins_by_itself && !m_is_kept) begin();          // @ 0x00387514
    if (game_entities().m_player.get()) player_is(touches_player());
}

void CSpawnGroupComponent::step(float delta) {
    turned_on();
    if (!m_again || !m_on || !m_player_inside || m_makes_none) return;
    m_since_began = canonical(m_since_began + delta);
    if (m_there < m_most_at_once) m_since_made = canonical(m_since_made + delta);
    if (m_pause <= m_since_made && !(m_waits_for_others && m_others > 0)) make_in_turns(false);
}

// Left out, here and in ended(): that scripts are told (0x00203D84, 0x00213FA4).
void CSpawnGroupComponent::begin() {
    if (m_on) return;
    m_on = true;
    m_since_began = 0;
    if (m_is_kept) keep_whether_on();
    if (!m_player_inside && game_entities().m_player.get()) m_player_inside = touches_player();
    make_from_each();
}

void CSpawnGroupComponent::stop() {
    if (!m_on) return;
    m_on = false;
    m_makes_none = false;
    ended();
}

void CSpawnGroupComponent::ended() {
    if (m_is_kept) keep_whether_on();
    if (is_any_time(m_pause)) m_left_at = game_entities().game_time();
}

// Left out: that scripts are told that she went out (0x00203D84).
void CSpawnGroupComponent::player_is(bool inside) {
    if (inside == m_player_inside) return;
    m_player_inside = inside;
    if (inside) return make_from_each();
    for (const EntityHandle& each : m_made)
        if (CEntity* const creature = each.get()) take_away(*creature);
    for (const EntityHandle& each : m_belongings)
        if (CEntity* const thing = each.get()) {     // 0x00387E58
            if (CLifeComponent* const life = life_of(*thing); life && !life->is_dead()) life->die(false, false);
            game_entities().delete_later(*thing);
        }
    m_made.clear();
    m_belongings.clear();
    m_there = 0;
    if (is_any_time(m_pause)) m_left_at = game_entities().game_time();
}

// One that lives doesn't count as made any more, so there may be another in its place. Left out: that its point has then made none at all while the byte +0x154
// of the game object is set, which nothing does (player_info.h).
// FIX (A): the original writes through null when what has its point's name isn't a spawn point.
void CSpawnGroupComponent::take_away(CEntity& creature) {
    const CLifeComponent* const life = life_of(creature);
    if (m_count > 0 && life && !life->is_dead()) {
        if (CSpawnPointComponent* const point = point_of(creature)) --point->m_count;
        --m_count;
        if (m_there > 0) --m_there;
    }
    game_entities().delete_later(creature);
}

// Left out: scripts that are told of a death and of the last (0x00203D84, 0x00213FA4).
void CSpawnGroupComponent::creature_died(const CEntity& creature) {
    const auto its = std::ranges::find_if(m_made, [&creature](const EntityHandle& each) { return each.get() == &creature; });
    if (its == m_made.end()) return;
    *its = m_made.back();
    m_made.pop_back();
    --m_there;
    if (m_is_kept) keep_death();
    if (m_there != 0 || (m_count != m_most && m_again && m_on)) return;
    if (m_is_kept) stop();
    if (Scenario* const its = scenario()) its->m_arenas.last_died(*this);
}

void CSpawnGroupComponent::keep_whether_on() {
    if (g_game) g_game->m_board.set(section_of_level(), m_was_on, m_on);
}

void CSpawnGroupComponent::keep_death() {
    if (!g_game) return;
    int32_t deaths = 0;
    g_game->m_board.get(section_of_level(), m_deaths, &deaths);
    g_game->m_board.set(section_of_level(), m_deaths, deaths + 1);
}

void CSpawnGroupComponent::pre_begin_play() {
    const std::string its = std::string("entity_") + entity->name.c_str();
    m_was_on = StringId((its + "_enabled").c_str());
    m_deaths = StringId((its + "_deaths").c_str());
}

void CSpawnGroupComponent::begin_play() {
    if (g_game) player_is_reset(g_game->m_board);
}

void CSpawnGroupComponent::player_is_reset(Blackboard& kept) {
    if (!m_is_kept) return;
    bool was_on = m_begins_by_itself;
    kept.get(section_of_level(), m_was_on, &was_on);
    if (was_on) begin();
    int32_t deaths = 0;
    if (kept.get(section_of_level(), m_deaths, &deaths)) m_count = std::min(deaths, m_most);
}

// Left out: the functions of scripts that it calls, and who else hears of it (0x00272C50).
int32_t CSpawnGroupComponent::call(FunctionCall& given) {
    static const StringId kNothing[] = {StringId("Enable"), StringId("Disable"), StringId("Reset")};
    static const StringId kToldOf[] = {StringId("OnBeforeGenerateEntity"), StringId("OnEntityGenerated"), StringId("OnEnable"), StringId("OnDisable"), StringId("OnMaxSimultaneous"),
                                       StringId("OnMaxGenerated"), StringId("OnEntityDead"), StringId("OnEntityDamaged"), StringId("OnAllEntitiesDead")};
    static const StringId kBegins("IsAutoenabled"), kKept("IsAutomanaged"), kAgain("IsGenerator"), kNoLimit("IsInfinite"), kMost("MaxToGenerate"), kMade("NumGenerated"),
        kMostAtOnce("MaxSimultaneous"), kPause("GenerateEvery"), kHears("AddTriggeredAction"), kText("SetAmmoCharclasses");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    const auto is_one_of = [&name](std::span<const StringId> names) { return std::ranges::find(names, name) != names.end(); };
    const auto answer = [&values](auto its) { return static_cast<int32_t>(values.write(&its, sizeof its) != 0); };
    const auto take = [&values](auto& to) { return values.move_to(0), static_cast<int32_t>(values.read(&to, sizeof to) != 0); };
    if (given.m30) {
        if (is_one_of(kNothing)) return 1;
        if (is_one_of(kToldOf)) return log_once(std::string("A call that does nothing yet, as scripts aren't told of spawn groups: ") + name.c_str()), 1;
        if (name == kAgain) return take(m_again);
        if (name == kNoLimit) return take(m_no_limit);
        if (name == kMost) return take(m_most);
        if (name == kMade) return take(m_count);
        if (name == kMostAtOnce) return take(m_most_at_once);
        if (name == kPause) return take(m_pause);
    } else {
        if (name == kBegins) return answer(m_begins_by_itself);
        if (name == kKept) return answer(m_is_kept);
        if (name == kAgain) return answer(m_again);
        if (name == kMost) return answer(m_most);
        if (name == kMade) return answer(m_count);
    }
    if (name == kHears) return log_once("A call that does nothing yet, as scripts aren't told of spawn groups: AddTriggeredAction"), 1;
    return name == kText ? 1 : CComponent::call(given);
}

bool CSpawnGroupComponent::may_have_more() const {
    return m_no_limit || ((m_most < 1 || m_count < m_most) && (m_most_at_once < 1 || m_there < m_most_at_once));
}

// Left out: that scripts are told that she came in (0x00203D84).
void CSpawnGroupComponent::make_from_each() {
    if (!m_on || !m_player_inside || m_makes_none) return;
    if (m_again) {
        m_since_began = 0;
        if (m_first > 0 || std::bit_cast<int32_t>(m_pause) < 0x34000000) make_in_turns(true);
        return;
    }
    for (size_t i = 0; i < m_points.size() && may_have_more(); ++i)
        if (m_points[i]->may_make(-1.0f)) m_points[i]->make();
}

// From any of its points on, each once at most. Without a pause as many as it may have, else one, or as she comes in the first few.
void CSpawnGroupComponent::make_in_turns(bool as_she_comes) {
    if (!may_have_more() || m_points.empty()) return;
    const auto count = static_cast<uint32_t>(m_points.size());
    const uint32_t start = static_cast<uint32_t>(crt::random()) % count;
    int32_t made = 0;
    uint32_t next = start;
    do {
        CSpawnPointComponent& point = *m_points[next];
        if (point.may_make(m_since_began)) {
            point.make();                            // FIX (A): the original reads through null when it can't
            ++made;
            if (!may_have_more() || (is_any_time(m_pause) && (!as_she_comes || m_first <= made))) return;
        }
        next = (next + 1) % count;
    } while (next != start);
}

// Left out: that scripts are told of it, and of the last that it may have (0x00203D84, 0x00213FA4).
void CSpawnGroupComponent::creature_came(CEntity& creature) {
    m_made.emplace_back(&creature);
    ++m_there, ++m_count;
    if (m_again) m_since_made = 0;
}

void CSpawnGroupComponent::belongs(CEntity& thing) {
    std::erase_if(m_belongings, [](const EntityHandle& each) { return !each; });   // 0x003885EC
    m_belongings.emplace_back(&thing);
}

void CSpawnGroupComponent::drop_is_gone() {
    --m_others;
    if (m_waits_for_others && m_others <= 0 && m_pause > 0) m_others = 0, m_since_made = 0;
}

}  // namespace msr::game
