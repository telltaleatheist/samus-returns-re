#include "game/world/bee_swarm.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/shape.h"
#include "game/engine/game_steps.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/screen_point.h"
#include "game/math/unit.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/ai_component.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/character_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBeeSwarmControllerComponent::s_class =
    a_class<CCharClassBeeSwarmControllerComponent, CCharClassSwarmControllerComponent>("CCharClassBeeSwarmControllerComponent");
constinit CClass CBeeSwarmControllerComponent::s_class = a_class<CBeeSwarmControllerComponent, CSwarmControllerComponent>("CBeeSwarmControllerComponent");

namespace {

constexpr float kCloses = 180.0f;                    // in a second, so fast a wish becomes true (0x00745228)
constexpr float kNearlyNone = 0.1f;

Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 more(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float length(const Vector3& v) { return canonical(std::sqrt(dot(v, v))); }
int32_t sign_of(float value) { return (value > 0) - (value < 0); }

using Places = std::vector<Vector3>;
bool has_places(const LevelPath* path) { return path && !path->lines.empty() && !path->lines.front().empty(); }

// The two places of a path that something is between, going by x, the one with the lower x first. Beside the path both are its end there.
struct Between {
    Vector3 a, b;
    int32_t at_a, at_b;                              // their numbers
};
// @ 0x005C1778
Between between(const LevelPath& path, float x) {
    const Places& line = path.lines.front();
    const auto count = static_cast<int32_t>(line.size());
    const auto at = [&line](int32_t which) { return line[static_cast<size_t>(which)]; };
    const Bounds3 all = path.bounds(0);
    const bool under = x < all.least.x;
    if (under || x > all.most.x) {
        int32_t end = 0;
        for (int32_t i = 1; i < count; ++i)
            if (under ? at(i).x < at(end).x : at(i).x > at(end).x) end = i;
        return {at(end), at(end), end, end};
    }
    Between found{at(0), at(0), 0, 0};
    const int32_t side = sign_of(canonical(at(0).x - x));
    for (int32_t i = 1; i < count; ++i) {
        found.b = at(i), found.at_b = i;
        if (sign_of(canonical(at(i).x - x)) != side) break;
        if (i != count - 1) found.a = at(i), found.at_a = i;
    }
    if (found.a.x > found.b.x) std::swap(found.a, found.b), std::swap(found.at_a, found.at_b);
    return found;
}

// How high the path is there. @ 0x005C16A4
float height(const Between& its, float x) {
    const auto far = [](float from, float value) { return from < canonical(value - kNearlyNone) || from > canonical(value + kNearlyNone); };
    if (!far(its.b.y, its.a.y) || !far(its.a.x, x)) return its.a.y;
    if (!far(its.b.x, x)) return its.b.y;
    return canonical(its.b.y + canonical(canonical(canonical(its.a.y - its.b.y) / canonical(its.a.x - its.b.x)) * canonical(x - its.b.x)));
}

void to_path(const LevelPath& path, Vector3& place) { place.y = height(between(path, place.x), place.x); }

const CEntity* player() { return game_entities().m_player.get(); }

}  // namespace

void CCharClassBeeSwarmControllerComponent::declare(Declare<CCharClassBeeSwarmControllerComponent>& d) {
    using C = CCharClassBeeSwarmControllerComponent;
    d.field<&C::m_joined_within>("m_fMinDist", 10.0f);
    d.field<&C::m_attack_way>("m_fMaxAttackXDist", 700.0f);
    d.field<&C::m_attacks_within>("m_fCanAttackXDist", 400.0f);
    d.field<&C::m_attack_speed>("m_fAttackVelocity", 2000.0f);
    d.field<&C::m_dives>("m_fPathOffset", 250.0f);
    d.field<&C::m_between_attacks>("m_fTimeSinceLastAttack", 1.5f);
    d.field<&C::m_apart>("m_fDefaultSeparation", 30.0f);
    d.field<&C::m_apart_attacking>("m_fAttackSeparation", 50.0f);
    d.field<&C::m_joins_within>("m_fConsolidationDistance", 20.0f);
    d.field<&C::m_rises>("m_fPreparationOffset", 100.0f);
    d.field<&C::m_prepares_for>("m_fPreparationTime", 1.0f);
    d.field<&C::m_most_attacking>("m_iMaxAttackerCount", 6);
    d.field<&C::m_attack_sound>("m_sSoundAttackBase", "actors/beeswarm/beeswarm_attack_0");
    d.field<&C::m_first_attack_sound>("m_iSoundAttackMin", 1);
    d.field<&C::m_last_attack_sound>("m_iSoundAttackMax", 3);
    d.field<&C::m_prepares_sound>("m_sSoundPreAttack", "actors/beeswarm/beeswarm_advice.wav");
    d.field<&C::m_attack_color>("m_vAttackColorRGB", {1, 0.2f, 0.2f});
    d.field<&C::m_attack_alpha>("m_fAttackColorAlpha", 1.0f);
    d.field<&C::m_color_comes_in>("m_fAttackColorFadeInTime", 0.15f);
    d.field<&C::m_color_goes_in>("m_fAttackColorFadeOutTime", 0.33f);
}

const CCharClassBeeSwarmControllerComponent* CBeeSwarmControllerComponent::bees() const { return dynamic_cast<const CCharClassBeeSwarmControllerComponent*>(its()); }
BillboardGroup& CBeeSwarmControllerComponent::group(int32_t which) const { return m_billboards->m_groups[static_cast<size_t>(which)]; }

// The rows

template <typename F>
void CBeeSwarmControllerComponent::for_followers(int32_t first, F does) {
    int32_t each = link(first).m_next;
    do {
        does(link(each));
        each = link(each).m_next;
    } while (!link(each).m_leads);
}

int32_t CBeeSwarmControllerComponent::leader_of(int32_t which) const {
    int32_t each = which;
    do {
        const Link& its = m_links[static_cast<size_t>(each)];
        if (its.m_leads) return each;
        each = its.m_next;
    } while (each != which);
    return -1;
}

void CBeeSwarmControllerComponent::make_leader(int32_t which) {
    Link& its = link(which);
    if (its.m_leads) return;
    Link& before = link(leader_of(which));
    its.m_leads = true, before.m_leads = false;
    its.m_count = before.m_count;
    std::swap(its.m_wanted, before.m_wanted);
}

// Those next to the leader stay behind, and the last of the row go with it.
int32_t CBeeSwarmControllerComponent::split(int32_t leader, int32_t most) {
    Link& first = link(leader);
    if (!first.m_leads || first.m_count - most <= 0) return -1;
    const int32_t rest = first.m_count - most;
    int32_t second = first.m_next;
    for (int32_t i = 1; i < rest; ++i) second = link(second).m_next;
    link(second).m_leads = true;
    link(second).m_count = rest;
    first.m_count -= rest;
    std::swap(first.m_next, link(second).m_next);
    return second;
}

void CBeeSwarmControllerComponent::join(int32_t leader, int32_t other) {
    Link &its = link(leader), &joins = link(other);
    its.m_wanted = canonical(canonical(its.m_wanted + joins.m_wanted) * 0.5f);
    its.m_count += joins.m_count;
    joins.m_leads = false;
    joins.m_wanted = bees()->m_apart;
    std::swap(its.m_next, joins.m_next);
}

void CBeeSwarmControllerComponent::join_near_rows(int32_t leader) {
    const float x = group(leader).place().x, within = bees()->m_joins_within;
    for (int32_t i = 0; i < static_cast<int32_t>(m_links.size()); ++i) {
        if (i == leader || !link(i).m_leads || link(i).m_next == -1 || i == m_attack.m_group || i == m_rest) continue;
        int32_t each = i;
        do {
            if (!group(each).m_shown) break;         // one that leads: the others of a row live
            const float there = group(each).place().x;
            if (canonical(x - within) <= there && there <= canonical(x + within)) {
                join(leader, i);
                break;
            }
            each = link(each).m_next;
        } while (!link(each).m_leads);
    }
}

void CBeeSwarmControllerComponent::color_row(int32_t which, float seconds, const float (&color)[4]) {
    int32_t each = which;
    do {
        for (PooledPicture* const picture : group(each).m_pictures) picture->fade(seconds, picture->m_color_now, color, false, false);
        each = link(each).m_next;
    } while (each != which && each != -1);
}

int32_t CBeeSwarmControllerComponent::left_in(int32_t which) const {
    if (which < 0 || static_cast<size_t>(which) >= m_links.size()) return 0;
    int32_t all = 0;
    for (int32_t each = which;;) {
        all += CSwarmControllerComponent::left_in(each);
        each = m_links[static_cast<size_t>(each)].m_next;
        if (each == -1) return 0;
        if (each == which) return all;
    }
}

void CBeeSwarmControllerComponent::group_died(int32_t which) {
    if (static_cast<size_t>(which) >= m_links.size() || link(which).m_next == -1) return;   // FIX (A): it is in no row; the original looks for it without an end
    int32_t before = which, leader = which;
    for (;; before = link(before).m_next) {
        if (link(before).m_leads) leader = before;
        if (link(before).m_next == which) break;
    }
    const bool last = link(leader).m_count < 2;
    if (!last) {
        link(before).m_next = link(which).m_next;
        --link(leader).m_count;
    }
    link(which).m_next = -1;
    if (leader == which) {
        if (!last) {                                 // the last of the row takes its place
            link(which).m_leads = false, link(before).m_leads = true;
            link(before).m_count = link(which).m_count;
            if (m_attack.m_group == which) m_attack.m_group = before;
        } else if (m_attack.m_group == which) {
            m_attack.m_group = m_rest = -1;
        }
    }
    if (!waits(which)) return;
    m_groups[static_cast<size_t>(which)].m_waits = false;
    if (last) no_longer_waits(which);
    else m_groups[static_cast<size_t>(before)].m_waits = true;
}

// Where they fly

void CBeeSwarmControllerComponent::begin_places() {
    const auto* const own = bees();
    if (!own) return;                                // FIX (A): the original reads through null
    const auto count = static_cast<int32_t>(m_billboards->m_groups.size());
    lead(0);
    m_links.resize(m_billboards->m_groups.size());
    for (int32_t i = 0; i < count; ++i) link(i) = {i - 1, false, link(i).m_count, own->m_apart, own->m_apart, own->m_speed};
    if (count) link(0) = {count - 1, true, count, 0, 0, own->m_speed};
    for (int32_t i = 0; i < count; ++i) {
        group(i).set_place(target_of(i));
        spread(group(i), m_billboards->own()->m_group_radius);
    }
    m_attacks = false;
    m_attack.m_group = m_rest = -1;
    m_attack.m_state = State::kNone;
    m_rows = 1;
}

Bounds2 CBeeSwarmControllerComponent::box() {
    Bounds2 all{{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
    const float radius = m_billboards->own()->m_radius;
    m_rows = 0;
    for (int32_t i = 0; i < static_cast<int32_t>(m_links.size()); ++i) {
        if (!link(i).m_leads || link(i).m_next < 0) continue;
        ++m_rows;
        const Vector3 its = group(i).place();
        for (const float by : {radius, -radius}) {
            const float x = canonical(its.x + by), y = canonical(its.y + by);
            all.least = {std::fmin(all.least.x, x), std::fmin(all.least.y, y)};
            all.most = {std::fmax(all.most.x, x), std::fmax(all.most.y, y)};
        }
    }
    if (m_rows == 1) all = {m_billboards->m_least, m_billboards->m_most};   // of all pictures
    return all;
}

// The point that made the swarm may have a shape that they fight in, or else the width of their path counts.
bool CBeeSwarmControllerComponent::she_is_out() const {
    const CEntity& her = *player();
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    if (Collider* const area = point ? point->m_area.get() : nullptr) {
        if (area->m_shape->kind() != ShapeKind::kPolygons) {
            auto* const moves = dynamic_cast<CCharacterMovement*>(her.way(Way::kMovement));
            Collider* const hers = moves ? moves->collider() : nullptr;
            return !hers || !shapes_touch(*area, *hers, 0);
        }
        const Vector3 at = her.place.place();
        for (const Polygon& each : static_cast<const PolygonsShape&>(*area->m_shape).m_polygons)
            if (each.m_closed && polygon_holds(each, {at.x, at.y})) return false;
        return true;
    }
    const float x = her.place.place().x;
    const Bounds3 all = m_logic_path->bounds(0);
    return x < all.least.x || x > all.most.x;
}

bool CBeeSwarmControllerComponent::she_is_between() const {
    if (!has_places(m_attack_path)) return false;    // FIX (A): the original reads through null
    const Vector3 her = player()->place.place();
    const auto find = [&her](const LevelPath& path, float higher, float* found) {
        Between its = between(path, her.x);
        if (her.x < its.a.x || her.x > its.b.x) return false;
        its.a.y = canonical(its.a.y + higher), its.b.y = canonical(its.b.y + higher);
        *found = height(its, her.x);
        return true;
    };
    const float room = bees()->m_attack_offset;
    float y = 0;
    return find(*m_attack_path, -room, &y) && !(her.y < y) && find(*m_logic_path, room, &y) && !(y < her.y);
}

int32_t CBeeSwarmControllerComponent::nearest_seen() const {
    const float x = player()->place.place().x;
    float least = FLT_MAX;
    int32_t found = -1;
    for (int32_t i = 0; i < static_cast<int32_t>(m_links.size()); ++i) {
        if (!group(i).m_shown || !is_on_screen(group(i).place())) continue;
        const float away = std::fabs(canonical(x - group(i).place().x));
        if (away < least && away <= bees()->m_attacks_within) least = away, found = i;
    }
    return found;
}

// Each row that is alone wants to be on her side, and the whole wants to be over her. Only a swarm that has to go no more than 50 to the right may attack: how far it is to
// the left isn't asked, for the number is compared with its sign.
void CBeeSwarmControllerComponent::lead(float delta) {
    if (!bees() || !player() || !has_places(m_logic_path)) return;   // FIX (A): the original asks for the path alone, but not for a place of it
    if (!m_attacks) m_since_attack = canonical(m_since_attack + delta);
    const float her = player()->place.place().x, reach = bees()->m_attacks_within, closes = canonical(kCloses * delta);
    const auto count = static_cast<int32_t>(m_links.size());
    for (int32_t i = 0; i < count; ++i) {
        Link& its = link(i);
        if (its.m_next < 0) continue;
        if (!its.m_leads) {
            const float still = canonical(its.m_wanted - its.m_now);
            its.m_now = closes <= std::fabs(still) ? canonical(its.m_now + canonical(static_cast<float>(sign_of(still)) * closes)) : its.m_wanted;
            continue;
        }
        const float x = group(i).place().x;
        bool alone = true;
        for (int32_t k = 0; k < count && alone; ++k)
            if (k != i && link(k).m_leads && link(k).m_next >= 0 && !(canonical(reach * 2.0f) <= std::fabs(canonical(group(k).place().x - x)))) alone = false;
        its.m_wanted = alone ? canonical(canonical(static_cast<float>(sign_of(canonical(her - x))) * kCloses) * delta) : 0;
    }
    const Bounds2 its = box();
    const Bounds3 path = m_logic_path->bounds(0);
    m_offset = canonical(her - canonical(canonical(its.least.x + its.most.x) * 0.5f));
    if (canonical(its.most.x + m_offset) > path.most.x) m_offset = canonical(path.most.x - its.most.x);
    else if (canonical(its.least.x + m_offset) < path.least.x) m_offset = canonical(path.least.x - its.least.x);
    m_she_is_out = she_is_out();
    m_chosen = -1;
    if (m_since_attack >= bees()->m_between_attacks && m_offset <= 50.0f && !m_attacks && she_is_between()) m_chosen = nearest_seen();
}

float CBeeSwarmControllerComponent::speed_of(int32_t which) const { return m_links[static_cast<size_t>(which)].m_speed; }

Vector3 CBeeSwarmControllerComponent::target_of(int32_t which) {
    if (!link(which).m_leads) return follower_target(which);
    if (which == m_attack.m_group) return m_attack.m_place;
    if (which == m_rest) return m_rest_place;
    if (m_attacks) return group(which).place();
    Vector3 to = leader_target(which);
    to.z = entity->place.place().z;
    if (link(which).m_next >= 0) join_near_rows(which);
    return to;
}

// Over her; or, when she isn't where they fight, to the end of the path that is farthest from her. FIX (A): without a path it stays, or is where it was made; the original reads through null.
Vector3 CBeeSwarmControllerComponent::leader_target(int32_t which) const {
    const Vector3 from = group(which).place();
    Vector3 to = from;
    Between goal;
    if (!m_she_is_out) {
        if (!has_places(m_logic_path)) return from;
        to.x = canonical(canonical(m_links[static_cast<size_t>(which)].m_wanted + m_offset) + from.x);
        goal = between(*m_logic_path, to.x);
        if (to.x >= goal.b.x) to = goal.b;
        else if (to.x <= goal.a.x) to = goal.a;
        else to.y = height(goal, to.x);
    } else {
        const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
        to = (point ? point->entity : entity)->place.place();
        if (!has_places(m_logic_path)) return to;
        if (const CEntity* const her = player()) {
            const float x = her->place.place().x;
            float most = -1;
            for (const Vector3& each : m_logic_path->lines.front())
                if (const float away = std::fabs(canonical(each.x - x)); away > most) most = away, to = each;
        }
        goal = between(*m_logic_path, to.x);
    }

    // Or first to the next corner on the way. So near to one it counts as past it.
    constexpr float kNear = 40.0f;
    const Places& line = m_logic_path->lines.front();
    const auto near = [&from](const Vector3& place) {
        const Vector3 way = less(from, place);
        return std::fabs(way.x) < kNear && std::fabs(way.y) < kNear && std::fabs(way.z) < kNear;
    };
    Between its = between(*m_logic_path, from.x);
    if (near(its.a) && its.at_a > 0) its.a = line[static_cast<size_t>(--its.at_a)];
    if (near(its.b) && its.at_b < static_cast<int32_t>(line.size()) - 1) its.b = line[static_cast<size_t>(++its.at_b)];
    if (goal.at_a >= its.at_b) return its.b;
    return its.at_a < goal.at_b ? to : its.a;
}

// Behind the one before it, on the path, but for the row that attacks.
Vector3 CBeeSwarmControllerComponent::follower_target(int32_t which) {
    constexpr float kAside = 15.0f;
    const CEntity* const her = player();
    Link& its = link(which);
    Vector3 to = group(which).place();
    if (its.m_next == -1 || !her) return to;         // FIX (A): without her it stays; the original reads through null
    const Vector3 before = group(its.m_next).place();
    Vector3 way = less(to, before);
    float far = length(way);
    if (!(canonical(far - kNearlyNone) > 0) && !(canonical(far + kNearlyNone) < 0)) way = less(to, her->place.place()), far = length(way);
    to = more(before, scaled(scaled(way, its.m_now), canonical(1.0f / far)));
    if (const int32_t leader = leader_of(which); leader != m_attack.m_group && has_places(m_logic_path)) {
        const float hers = her->place.place().x, x = group(leader).place().x, radius = m_billboards->own()->m_group_radius;
        to.x = canonical(to.x + canonical(static_cast<float>(sign_of(canonical(m_rows == 1 ? hers - x : x - hers))) * kAside));
        const Between beside = between(*m_logic_path, to.x);
        if (canonical(to.x + radius) >= beside.b.x) {
            to = {canonical(beside.b.x - radius), beside.b.y, beside.b.z};
        } else if (canonical(to.x - radius) <= beside.a.x) {
            to = {canonical(beside.a.x + radius), beside.a.y, beside.a.z};
        } else {
            to.y = height(beside, to.x);
            if (m_rows > 1 && canonical(to.y - kNearlyNone) <= before.y && canonical(to.y + kNearlyNone) >= before.y) to.y = canonical(to.y + kAside);
        }
    }
    if (!m_attacks) its.m_wanted = m_she_is_out ? 0 : bees()->m_apart;
    return to;
}

void CBeeSwarmControllerComponent::turn_creatures(float, int32_t which) {
    const auto* const own = bees();
    if (!own) return;                                // FIX (A): the original reads through null
    const float x = m_groups[static_cast<size_t>(which)].m_speed.x;
    int32_t wanted = 0;
    if (canonical(x - kNearlyNone) > 0 || canonical(x + kNearlyNone) < 0) {
        wanted = crt::to_s32(canonical(std::fabs(canonical(x / own->m_speed)) * 15.0f));
        if (x > 0) wanted = 255 - wanted;
    }
    uint8_t& turn = group(which).m_turn;
    turn = static_cast<uint8_t>(leaned(turn, wanted) % 255);
}

// The attack

bool CBeeSwarmControllerComponent::begins_to_wait(int32_t which) const { return which == m_chosen && m_links[static_cast<size_t>(which)].m_next >= 0; }

void CBeeSwarmControllerComponent::came_to_wait(int32_t which) {
    const auto& own = *bees();
    m_attacks = true;
    m_since_attack = 0;
    make_leader(which);
    m_rest = -1;
    m_attack.m_group = which;
    m_attack.m_state = State::kPrepares;
    prepare_attack();
    color_row(m_attack.m_group, own.m_color_comes_in, {unit(own.m_attack_color.x), unit(own.m_attack_color.y), unit(own.m_attack_color.z), unit(own.m_attack_alpha)});
}

void CBeeSwarmControllerComponent::wait(float delta, int32_t which) {
    if (m_attack.m_group >= 0) step_attack(delta);
    if (m_attack.m_group >= 0 && m_attack.m_state != State::kOver) return;
    if (bool& flag = m_groups[static_cast<size_t>(which)].m_waits) {
        flag = false;
        no_longer_waits(which);
    }
    m_attack.m_group = m_rest = -1;
    m_attack.m_state = State::kNone;
}

void CBeeSwarmControllerComponent::no_longer_waits(int32_t which) {
    color_row(which, bees()->m_color_goes_in, {1, 1, 1, 1});
    m_attacks = false;
    m_since_attack = 0;
    const CEntity* const her = player();
    if (!her) return;                                // FIX (A): the original reads through null
    for (int32_t i = 0; i < static_cast<int32_t>(m_links.size()); ++i)
        if (link(i).m_leads) link(i).m_wanted = canonical(group(i).place().x - her->place.place().x);
}

// FIX (A): without a player or one of its paths an attack is over at once; the original reads through null.
void CBeeSwarmControllerComponent::step_attack(float delta) {
    if (!player() || !has_places(m_logic_path) || !has_places(m_attack_path)) {
        m_attack.m_state = State::kOver;
        return;
    }
    State next = m_attack.m_state;
    switch (next) {
        case State::kNone: next = State::kDives; break;
        case State::kDives:
        case State::kAlongPath:
        case State::kReturns: next = move_attack(delta); break;
        case State::kJoins: next = join_again(); break;
        case State::kOver: break;
        case State::kPrepares:
            m_until_attack = canonical(m_until_attack - delta);
            if (m_until_attack <= 0) next = State::kDives;
            break;
    }
    if (next != m_attack.m_state) begin(next);
}

void CBeeSwarmControllerComponent::begin(State state) {
    const auto& own = *bees();
    m_attack.m_state = state;
    const int32_t leader = m_attack.m_group;
    if (state == State::kDives) {
        begin_dive();
    } else if (state == State::kReturns) {
        link(leader).m_speed = own.m_speed;
        for_followers(leader, [&own](Link& each) { each.m_speed = own.m_speed; });
    } else if (state == State::kJoins) {
        for_followers(leader, [](Link& each) { each.m_wanted = 0; });
    } else if (state == State::kOver) {
        if (link(leader).m_next != leader) for_followers(leader, [&own](Link& each) { each.m_wanted = own.m_apart; });
        link(leader).m_speed = own.m_speed;
    }
}

// They rise, and those that are too many stay where they are. Left out: with a switch that nothing turns on (0x00745224) they would stay behind only as the others dive.
void CBeeSwarmControllerComponent::prepare_attack() {
    const auto& own = *bees();
    const int32_t leader = m_attack.m_group;
    if (const int32_t rest = split(leader, own.m_most_attacking); rest >= 0) {
        m_rest = rest;
        Vector3 least = group(rest).place(), most = least;
        for (int32_t each = link(rest).m_next; each != rest; each = link(each).m_next) {
            const Vector3 its = group(each).place();
            least = {std::fmin(least.x, its.x), std::fmin(least.y, its.y), std::fmin(least.z, its.z)};
            most = {std::fmax(most.x, its.x), std::fmax(most.y, its.y), std::fmax(most.z, its.z)};
        }
        m_rest_place = scaled(more(least, most), 0.5f);
        if (has_places(m_logic_path)) to_path(*m_logic_path, m_rest_place);
    }
    const Vector3 at = group(leader).place();
    m_attack.m_place = {at.x, canonical(own.m_rises + at.y), at.z};
    const float speed = canonical(own.m_speed * 0.5f);
    for_followers(leader, [speed](Link& each) { each.m_wanted = 0, each.m_speed = speed; });
    m_until_attack = own.m_prepares_for;
    if (own.m_prepares_sound.empty()) return;
    sound::Effect what;
    what.file = own.m_prepares_sound;
    begin_sound_at(what, at, 1000.0f, 1000.0f);
}

// From far under where it is now, to the path of the attack, and along that to her side.
void CBeeSwarmControllerComponent::begin_dive() {
    const auto& own = *bees();
    const int32_t leader = m_attack.m_group;
    const auto dives = [&own](Link& each) { each.m_wanted = own.m_apart_attacking, each.m_speed = own.m_attack_speed; };
    dives(link(leader)), for_followers(leader, dives);
    const Vector3 at = group(leader).place();
    const Between its = between(*m_attack_path, at.x);
    m_attack.m_to = {at.x, height(its, at.x), at.z};
    m_attack.m_place = {at.x, canonical(at.y - own.m_dives), at.z};
    Vector3 hers = player()->place.place();
    to_path(*m_attack_path, hers);
    const bool ahead = dot(less(its.a, m_attack.m_to), less(hers, m_attack.m_to)) < 0;
    m_attack.m_node = ahead ? its.at_b : its.at_a;
    m_attack.m_way = ahead ? 1 : -1;
    sound_attack(at);
}

void CBeeSwarmControllerComponent::sound_attack(const Vector3& at) const {
    const auto& own = *bees();
    if (own.m_attack_sound.empty()) return;
    int32_t number = own.m_first_attack_sound;
    if (own.m_last_attack_sound != number) number += crt::divide(crt::random() & 0x7FFF, own.m_last_attack_sound - number).remainder;
    sound::Effect what;
    what.file = StringId((own.m_attack_sound.c_str() + std::to_string(number) + ".wav").c_str());
    begin_sound_at(what, at, 1000.0f, 1000.0f);
}

// Where its leader has to be. That hurries a little ahead of it, and in a step goes through as many of the phases as it comes to.
CBeeSwarmControllerComponent::State CBeeSwarmControllerComponent::move_attack(float delta) {
    Attack& its = m_attack;
    State state = its.m_state;
    const Places &attack = m_attack_path->lines.front(), &logic = m_logic_path->lines.front();
    const auto place_of = [&its](const Places& line) { return line[static_cast<size_t>(std::clamp(its.m_node, 0, static_cast<int32_t>(line.size()) - 1))]; };   // FIX (A): the original reads past a path of one place
    const auto go_back = [&](Vector3 to) {           // from there to the path that they live on
        const Between beside = between(*m_logic_path, to.x);
        to.y = height(beside, to.x);
        its.m_to = to;
        its.m_node = its.m_way > 0 ? beside.at_b : beside.at_a;
        return State::kReturns;
    };
    float still = canonical(canonical(link(its.m_group).m_speed + 10.0f) * delta);
    size_t in_place = 0;
    while (still > 0) {
        const Vector3 to = state == State::kAlongPath ? place_of(attack) : state == State::kJoins ? place_of(logic) : its.m_to;
        const Vector3 way = less(to, its.m_place);
        const float far = length(way);
        const float goes = state == State::kAlongPath && its.m_left < far ? its.m_left : far;
        still = canonical(still - goes);
        if (still <= 0) {
            const float last = canonical(still + goes);
            its.m_left = canonical(its.m_left - last);
            its.m_place = more(its.m_place, scaled(way, canonical(last / far)));
            break;
        }
        if (goes == far) its.m_place = to;
        else its.m_place = more(its.m_place, scaled(scaled(way, still), canonical(1.0f / far)));   // by what is left of the step, not by what is left of the way
        its.m_left = canonical(its.m_left - goes);
        in_place = goes > 0 ? 0 : in_place + 1;
        if (in_place > attack.size() + logic.size() + 4) break;   // FIX (A): all places of a path are one; the original never comes out of this
        if (state == State::kDives) {
            state = State::kAlongPath;
            its.m_left = bees()->m_attack_way;
        } else if (state == State::kAlongPath) {
            if (its.m_left <= 0) {
                state = go_back(its.m_place);
                continue;
            }
            its.m_node += its.m_way;
            if (its.m_node >= 0 && its.m_node < static_cast<int32_t>(attack.size())) continue;
            its.m_way = static_cast<int8_t>(-its.m_way);   // the path is over
            its.m_node += its.m_way;
            state = go_back(place_of(attack));
        } else if (state == State::kReturns) {
            state = State::kJoins;
        } else {
            its.m_node += its.m_way;
            if (its.m_node >= 0 && its.m_node < static_cast<int32_t>(logic.size())) continue;
            its.m_way = static_cast<int8_t>(-its.m_way);
            its.m_node += its.m_way * 2;
        }
    }
    return state;
}

// Rows that they are near become one with theirs; the attack is over once all of it are as high as it has to be.
CBeeSwarmControllerComponent::State CBeeSwarmControllerComponent::join_again() {
    const Vector3 at = group(m_attack.m_group).place();
    const float within = canonical(bees()->m_joins_within * bees()->m_joins_within);
    for (int32_t i = 0; i < static_cast<int32_t>(m_links.size()); ++i) {
        if (i == m_attack.m_group || !link(i).m_leads) continue;
        int32_t each = i;
        do {
            if (!group(each).m_shown || link(each).m_next < 0) break;   // it leads, and is dead
            const Vector3 way = less(at, group(each).place());
            if (dot(way, way) <= within) {
                const int32_t joins = m_attack.m_group;
                link(i).m_wanted = 0;
                for_followers(i, [](Link& one) { one.m_wanted = 0; });
                join(i, joins);
                link(joins).m_wanted = link(i).m_wanted = 0;
                m_groups[static_cast<size_t>(joins)].m_waits = false, m_groups[static_cast<size_t>(i)].m_waits = true;
                m_attack.m_group = i;
                break;
            }
            each = link(each).m_next;
        } while (!link(each).m_leads);
    }
    const float high = m_attack.m_place.y, room = bees()->m_joined_within;
    int32_t each = link(m_attack.m_group).m_next;
    do {
        const float y = group(each).place().y;
        if (high < canonical(y - room) || high > canonical(y + room)) return State::kJoins;
        each = link(each).m_next;
    } while (!link(each).m_leads);
    link(m_attack.m_group).m_wanted = canonical(group(m_attack.m_group).place().x - player()->place.place().x);
    return State::kOver;
}

}  // namespace msr::game
