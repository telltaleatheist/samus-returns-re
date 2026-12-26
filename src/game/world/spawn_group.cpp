#include "game/world/spawn_group.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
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

CSpawnGroupComponent::~CSpawnGroupComponent() {
    if (m_area_is_levels) (void)m_area->m_shape.release();
}

void CSpawnGroupComponent::stop() { log_once("A call that does nothing yet, as that isn't ported: DisableSpawnGroup"); }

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
        const auto* const scenario = static_cast<const Scenario*>(entity->group ? entity->group : game_entities().m_scenario);
        if (const LevelShape* const its = scenario ? find(scenario->m_shapes, StringId(text)) : nullptr) shape = its->shape.get(), m_area_is_levels = true;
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

// Left out: a group of Metroids, and one with an arena, are noted by the scenario (0x0059DB00, 0x002A4590).
void CSpawnGroupComponent::add(CSpawnPointComponent& point) {
    m_points.push_back(&point);
    point.m_group = EntityHandle(entity);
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

// Left out: that it is noted on the blackboard (0x001F37B8), and that scripts are told (0x00203D84, 0x00213FA4).
void CSpawnGroupComponent::begin() {
    if (m_on) return;
    m_on = true;
    m_since_began = 0;
    if (!m_player_inside && game_entities().m_player.get()) m_player_inside = touches_player();
    make_from_each();
}

// Left out: what happens when she goes out (0x00387E98, 0x00387E58). The group stays as if she were in it, and its creatures stay too.
void CSpawnGroupComponent::player_is(bool inside) {
    if (inside == m_player_inside || !inside) return;
    m_player_inside = true;
    make_from_each();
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

}  // namespace msr::game
