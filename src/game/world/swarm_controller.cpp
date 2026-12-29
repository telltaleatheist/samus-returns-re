#include "game/world/swarm_controller.h"

#include <bit>
#include <cfloat>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/damage_source.h"
#include "game/data/file_reader.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/ai_component.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/billboard_parts.h"
#include "game/world/bomb_movement.h"
#include "game/world/drop_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassSwarmControllerComponent::s_class = a_class<CCharClassSwarmControllerComponent, CCharClassComponent>("CCharClassSwarmControllerComponent");
constinit CClass CCharClassFlockingSwarmControllerComponent::s_class =
    a_class<CCharClassFlockingSwarmControllerComponent, CCharClassSwarmControllerComponent>("CCharClassFlockingSwarmControllerComponent");
constinit CClass CSwarmControllerComponent::s_class = a_class<CSwarmControllerComponent, CComponent>("CSwarmControllerComponent");
constinit CClass CFlockingSwarmControllerComponent::s_class = a_class<CFlockingSwarmControllerComponent, CSwarmControllerComponent>("CFlockingSwarmControllerComponent");

namespace {

constexpr float kShortest = 0x1.a36e2ep-14f;         // 0.0001
constexpr float kNearlyNone = 0x1.0624dep-10f;       // 0.001

struct Strips {
    StringId death{"death"}, impact{"impact"}, impact2{"impact2"};   // at 0x007467F8 and after it
};
const Strips& strips() {
    static const Strips names;
    return names;
}

Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 more(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float square_of(const Vector3& v) { return canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z)); }
float square_between(const Vector2& a, const Vector2& b) {
    const float x = canonical(a.x - b.x), y = canonical(a.y - b.y);
    return canonical(canonical(x * x) + canonical(y * y));
}
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
Vector3 one_long(const Vector3& v) { return scaled(v, canonical(1.0f / canonical(canonical(std::sqrt(square_of(v))) + kShortest))); }
// Whether it is 0 but for so much.
bool is_none(float value, float but) { return !crt::gt_or_nan(canonical(value - but), 0) && !crt::lt_or_nan(canonical(value + but), 0); }
bool is_none(const Vector3& v, float but) { return is_none(v.x, but) && is_none(v.y, but) && is_none(v.z, but); }
Vector2 flat(const Vector3& v) { return {v.x, v.y}; }

float chance() { return canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f); }   // 0 to 1

const Bounds2& bounds_of(Collider& which) {
    if (which.m_bounds_are_old) which.find_bounds();
    return which.m_bounds;
}

// Half of its longer side.
float reach_of(Collider& which) {
    const Bounds2& box = bounds_of(which);
    const float wide = canonical(box.most.x - box.least.x), high = canonical(box.most.y - box.least.y);
    return canonical((wide <= high ? high : wide) * 0.5f);
}

void read_names(data::FileReader& from, std::vector<StringId>& to) {
    to.clear();
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) to.push_back(StringId(from.text()));
}

bool has_places(const LevelPath* path) { return path && !path->lines.empty() && !path->lines.front().empty(); }

using Turns = CCharClassFlockingSwarmControllerComponent::Turns;
constexpr Choices<Turns>::Choice kTurnNames[] = {{"Inclinate", Turns::kInclinate}, {"Raw", Turns::kRaw}};
constexpr Choices<Turns> kTurns{kTurnNames, Turns{}};
using Mode = CFlockingSwarmControllerComponent::Mode;
constexpr Choices<Mode>::Choice kModeNames[] = {{"Static", Mode::kStatic}, {"StaticAttack", Mode::kStaticAttack}, {"StaticAttackLoop", Mode::kStaticAttackLoop}, {"Loop", Mode::kLoop}};
constexpr Choices<Mode> kModes{kModeNames, Mode{}};

}  // namespace

void CCharClassSwarmControllerComponent::declare(Declare<CCharClassSwarmControllerComponent>& d) {
    using C = CCharClassSwarmControllerComponent;
    d.property<&C::m_speed>("m_fGroupVelocity", 750.0f);
    d.property<&C::m_least_wait>("m_fMinTimeInNode", 2.0f);
    d.property<&C::m_any_wait>("m_fTimeInNodeRandomness", 2.0f);
    d.property<&C::m_leaves>("m_fTargetChangeProbability", 0.01f);
    d.property<&C::m_life>("m_fIndividualLife", 1.0f);
    d.property<&C::m_attack_offset>("m_fAttackPathOffset", 1.0f);
    d.property<&C::m_most_leaving>("m_iMaxChangingTargetSimul", 3);
    d.field<&C::m_drops>("m_iTotalDrops", 1);
}

void CCharClassSwarmControllerComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    read_names(from, m_group_movements);
    read_names(from, m_movements);
    read_names(from, m_strips);
}

void CCharClassFlockingSwarmControllerComponent::declare(Declare<CCharClassFlockingSwarmControllerComponent>& d) {
    using C = CCharClassFlockingSwarmControllerComponent;
    d.field<&C::m_reach>("m_fContaimentDist", 190.0f);
    d.choice<&C::m_turns, kTurns>("m_eRotationMode", "Inclinate");
    d.field<&C::m_turn_speed>("m_fMaxAngularSpeed", 9.424778f);
    d.field<&C::m_cohesion>("m_fCohesion", 1.0f);
    d.field<&C::m_separation_factor>("m_fSeparationFactor", 0.5f);
    d.field<&C::m_separation>("m_fSeparation", 2.0f);
    d.field<&C::m_to_target>("m_fToTarget", 1.5f);
    d.field<&C::m_containment>("m_fContainment", 2.0f);
    d.field<&C::m_sharp_turns>("m_bAllowSharpTurns", false);
}

void CSwarmControllerComponent::declare(Declare<CSwarmControllerComponent>& d) {
    d.function<&CSwarmControllerComponent::set_logic_path>("AddLogicPath");
    d.function<&CSwarmControllerComponent::set_attack_path>("AddAttackPath");
    d.function<&CSwarmControllerComponent::set_idle_path>("AddIdlePath");
}

const CCharClassSwarmControllerComponent* CSwarmControllerComponent::its() const { return dynamic_cast<const CCharClassSwarmControllerComponent*>(settings); }

void CSwarmControllerComponent::set_logic_path(const char* name) { m_logic_path = level_path(name); }
void CSwarmControllerComponent::set_attack_path(const char* name) { m_attack_path = level_path(name); }
void CSwarmControllerComponent::set_idle_path(const char* name) { m_idle_path = level_path(name); }

const PictureStrip* CSwarmControllerComponent::strip(const StringId& name) const {
    const CCharClassBillboardComponent* const of = m_billboards ? m_billboards->own() : nullptr;
    return of ? picture_pool().strip(of->m_strips, name) : nullptr;
}

void CSwarmControllerComponent::prepare() {
    if (!m_billboards) m_billboards = billboards_of(*entity);
    if (!m_billboards) return;
    m_billboards->m_hit = [this](BillboardGroup& group, Hit& hit) { return this->hit(group, hit); };
    m_billboards->m_strip_ended = [this](PooledPicture& picture, const PictureStrip& strip) { return strip_ended(picture, strip); };
}

void CSwarmControllerComponent::begin_play() {
    const CCharClassSwarmControllerComponent* const own = its();
    if (!m_billboards || !own) return;
    m_billboards->begin(own->m_group_movements, own->m_strips, own->m_movements);
    int32_t creatures = 0;
    m_groups.resize(m_billboards->m_groups.size());
    for (size_t i = 0; i < m_groups.size(); ++i) {
        m_groups[i].m_waits = m_groups[i].m_stays = false;
        m_groups[i].m_speed = {0, 0, 0};
        creatures += static_cast<int32_t>(m_billboards->m_groups[i].m_pictures.size());
    }
    const float drops = static_cast<float>(own->m_drops);
    m_creatures_per_drop = drops > 0 ? canonical(static_cast<float>(creatures) / drops) : canonical(-1.0f - drops);
    m_until_drop = m_creatures_per_drop;
    all_live();
    begin_places();
}

void CSwarmControllerComponent::all_live() {
    for (size_t i = 0; i < m_groups.size(); ++i) {
        const size_t count = m_billboards->m_groups[i].m_pictures.size();
        m_groups[i].m_lives.assign(count, its()->m_life);
        m_groups[i].m_left = static_cast<int32_t>(count);
    }
    m_groups_left = static_cast<uint8_t>(m_groups.size());
}

int32_t CSwarmControllerComponent::left_in(int32_t group) const { return group >= 0 && static_cast<size_t>(group) < m_groups.size() ? m_groups[static_cast<size_t>(group)].m_left : 0; }

// FIX (A): nothing before it began to play, when the original reads past its empty list.
void CSwarmControllerComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_billboards || m_groups.size() != m_billboards->m_groups.size()) return;
    lead(delta);
    for (size_t i = 0; i < m_groups.size(); ++i) {
        const auto which = static_cast<int32_t>(i);
        if (!m_billboards->m_groups[i].m_shown) continue;
        if (waits(which)) {
            wait(delta, which);
        } else if (begins_to_wait(which) && !m_groups[i].m_waits) {
            m_groups[i].m_waits = true;
            came_to_wait(which);
        }
        if (!m_groups[i].m_stays) go_on(delta, which);
        turn_creatures(delta, which);
    }
}

void CSwarmControllerComponent::go_on(float delta, int32_t which) {
    BillboardGroup& group = m_billboards->m_groups[static_cast<size_t>(which)];
    Vector3& moves = m_groups[static_cast<size_t>(which)].m_speed;
    const float speed = speed_of(which);
    Vector3 to = target_of(which);
    const Vector3 from = group.place(), way = less(to, from);
    const float far = canonical(std::sqrt(square_of(way))), now = canonical(speed * delta);
    if (far <= now) {
        moves = scaled(way, canonical(1.0f / delta));
        arrived(which);
    } else {
        const Vector3 toward = scaled(way, canonical(1.0f / far));
        to = more(from, scaled(toward, now));
        moves = scaled(toward, speed);
    }
    group.set_place(to);
}

// FIX (A): a hit by nobody does nothing where the original asks for the place of who hits.
HitResult CSwarmControllerComponent::hit(BillboardGroup& group, Hit& hit) {
    const CTunableSwarmDamage& numbers = CTunableSwarmDamage::s_tunable;
    if (hit.m_kinds) m_last_kinds = hit.m_kinds;
    if (!m_billboards || !m_billboards->own() || !group.m_shown || left_in(group.m_index) == 0) return HitResult::kFliesOn;
    const auto around_first = [&](float room, float reach) {
        const Found first = find_on_line(room, hit, group);
        if (!first.m_picture) return HitResult::kFliesOn;
        hit_around(reach, flat(first.m_picture->place_now()), hit);
        return HitResult::kHurt;
    };
    if (hit.m_kinds & kEnergyShield) return around_first(numbers.lightning_armor_impact_radius, numbers.lightning_armor_impact_radius);
    if (hit.m_kinds & kElectricMelee) {
        if (!hit.m_by || !hit.m_by_collider || !hit.m_by_collider->m_shape || hit.m_by_collider->m_shape->kind() != ShapeKind::kCircle) return HitResult::kFliesOn;
        hit_by_blow(hit);
        return HitResult::kHurt;
    }
    if (hit.m_kinds & kScrewAttack) {
        const std::vector<float>& lives = m_groups[static_cast<size_t>(group.m_index)].m_lives;
        for (size_t i = 0; i < group.m_pictures.size(); ++i) {
            PooledPicture& each = *group.m_pictures[i];
            if (each.is_shown() && each.m_strip && each.m_strip->m_name != strips().death && lives[i] > 0) kill(each, i, hit);
        }
        return HitResult::kHurt;
    }
    if (hit.m_kinds & (kBomb | kPowerBomb)) {
        if (!hit.m_by) return HitResult::kFliesOn;
        float square = 0;
        if (const auto* const bomb = hit.m_kinds & kBomb ? dynamic_cast<const CBombMovement*>(hit.m_by->way(Way::kMovement)) : nullptr) {
            const float reach = canonical(bomb->m_farthest + m_billboards->own()->m_radius);
            square = canonical(reach * reach);
        }
        hit_within(square, hit.m_damage, group, flat(hit.m_by->place.place()), hit);
        return HitResult::kHurt;
    }
    if (hit.m_kinds & kChargeBeam) {
        const float reach = hit.m_by_collider ? reach_of(*hit.m_by_collider) : 0;
        return around_first(reach, canonical(numbers.charged_impact_extra_radius + reach));
    }
    if (hit.m_kinds & (kMissile | kSuperMissile))
        return around_first(numbers.missile_collider_radius, hit.m_kinds & kMissile ? numbers.missile_splash_damage_radius : numbers.super_missile_splash_damage_radius);
    const Found met = find_on_line(hit.m_by_collider ? reach_of(*hit.m_by_collider) : 25.0f, hit, group);
    if (!met.m_picture) return HitResult::kFliesOn;
    float& life = m_groups[static_cast<size_t>(group.m_index)].m_lives[met.m_which];
    const float left = canonical(life - hit.m_damage);
    if (left <= 0) {
        kill(*met.m_picture, met.m_which, hit);
        hit.m_contact.m_at = met.m_at;
        hit.m_contact.m_says |= Contact::kAt;
        return HitResult::kHurt;
    }
    life = left;
    if (const PictureStrip* const hurt = strip(strips().impact)) met.m_picture->start_strip(hurt, 0);
    return HitResult::kHurt;
}

CSwarmControllerComponent::Found CSwarmControllerComponent::find_on_line(float room, const Hit& hit, const BillboardGroup& group) const {
    const std::vector<float>& lives = m_groups[static_cast<size_t>(group.m_index)].m_lives;
    const float reach = canonical(m_billboards->own()->m_radius + room), square = canonical(reach * reach);
    const Vector3& from = hit.m_contact.m_at;
    const Vector3 toward = hit.m_contact.m_says & Contact::kToward ? hit.m_contact.m_toward : Vector3{0, 0, 0};
    Found found;
    float nearest = -FLT_MAX;
    for (size_t i = 0; i < group.m_pictures.size(); ++i) {
        PooledPicture& each = *group.m_pictures[i];
        if (!each.is_shown() || !each.m_strip || each.m_strip->m_name == strips().death || !(lives[i] > 0)) continue;
        const Vector3 now = each.place_now(), at{now.x, now.y, from.z}, back{-toward.x, -toward.y, -toward.z};   // how deep it is doesn't count
        // In 0x00522A50, whose line is given by its direction here.
        const float level = canonical(-canonical(canonical(at.x * back.x) + canonical(at.y * back.y)) - canonical(at.z * back.z));
        const float past = canonical(canonical(canonical(back.y * from.y) + canonical(back.z * from.z)) + canonical(level + canonical(back.x * from.x)));
        const Vector3 there = more(from, scaled(back, -past));
        if (square_of(less(at, there)) < square && nearest < -past) {
            nearest = -past;
            found = {&each, i, there};
        }
    }
    return found;
}

void CSwarmControllerComponent::for_groups_within(float reach, const Vector2& at, const std::function<void(BillboardGroup&)>& does) {
    const float to = canonical(m_billboards->own()->m_group_radius + reach);
    for (BillboardGroup& each : m_billboards->m_groups)
        if (left_in(static_cast<int32_t>(&each - m_billboards->m_groups.data())) != 0 && each.m_shown && square_between(flat(each.place()), at) < canonical(to * to)) does(each);
}

void CSwarmControllerComponent::hit_around(float reach, const Vector2& at, Hit& hit) {
    const float to = canonical(m_billboards->own()->m_radius + reach), square = canonical(to * to);
    for_groups_within(reach, at, [&](BillboardGroup& each) { hit_within(square, hit.m_damage, each, at, hit); });
}

void CSwarmControllerComponent::hit_within(float square, float damage, BillboardGroup& group, const Vector2& at, Hit& hit) {
    Group& its = m_groups[static_cast<size_t>(group.m_index)];
    for (size_t i = 0; i < group.m_pictures.size() && its.m_left != 0; ++i) {
        PooledPicture& each = *group.m_pictures[i];
        if (square > 0 && square_between(at, flat(each.place_now())) > square) continue;
        if (!each.is_shown() || !each.m_strip || each.m_strip->m_name == strips().death || !(its.m_lives[i] > 0)) continue;
        const float left = canonical(its.m_lives[i] - damage);
        if (crt::gt_or_nan(left, 0)) {
            its.m_lives[i] = left;
            if (const PictureStrip* const hurt = strip(strips().impact)) each.start_strip(hurt, 0);
        } else {
            kill(each, i, hit);
        }
    }
}

// It goes through the whole swarm, as far as her blow reaches.
void CSwarmControllerComponent::hit_by_blow(Hit& hit) {
    static const StringId kEffect("system/fx/generic/energyblock.bcptl");
    const Bounds2& box = bounds_of(*hit.m_by_collider);
    const Vector2 middle{canonical(canonical(box.least.x + box.most.x) * 0.5f), canonical(canonical(box.least.y + box.most.y) * 0.5f)};
    const float reach = static_cast<const CircleShape&>(*hit.m_by_collider->m_shape).m_radius;
    const float to = canonical(m_billboards->own()->m_radius + reach), square = canonical(to * to);
    const Vector3 from = hit.m_by->place.place(), angles = hit.m_by->place.angles();
    Vector3 sum{0, 0, 0};
    uint32_t count = 0;
    for_groups_within(reach, middle, [&](BillboardGroup& each) {
        if (!blow_reaches(from, angles, each.place(), false)) return;
        hit_within(square, hit.m_damage, each, middle, hit);
        sum = more(sum, each.place());
        ++count;
    });
    if (count == 0) return;
    shared_effects().fire(kEffect, scaled(sum, canonical(1.0f / static_cast<float>(count))), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
}

void CSwarmControllerComponent::kill(PooledPicture& picture, size_t which, Hit& hit) {
    const int32_t of = static_cast<const BillboardGroup*>(picture.m_carrier)->m_index;
    Group& group = m_groups[static_cast<size_t>(of)];
    group.m_lives[which] = 0;
    if (--group.m_left == 0) {
        group_died(of);
        --m_groups_left;
    }
    const PictureStrip* const death = strip(strips().death);
    if (!death) return;
    const Vector3 at = picture.place_now();
    hit.m_contact.m_at = at;
    hit.m_contact.m_says |= Contact::kAt;
    picture.start_strip(death, 0);
    picture.m_moves.start(-1.0f, nullptr, 0, 0);
    picture.m_place_is_own = true;
    picture.m_place = at;
    picture.set_turn(static_cast<uint8_t>(crt::divide(crt::random() & 0x7FFF, 0x100).remainder));
}

bool CSwarmControllerComponent::strip_ended(PooledPicture& picture, const PictureStrip& ended) {
    if (ended.m_name == strips().impact) {
        if (const PictureStrip* const again = strip(strips().impact2)) picture.start_strip(again, 0);
        return true;
    }
    if (ended.m_name != strips().death) return false;
    picture.m_shown = false;
    const auto any = [](const auto& all, const auto& shown) {
        for (const auto& each : all)
            if (shown(each)) return true;
        return false;
    };
    auto& group = *const_cast<BillboardGroup*>(static_cast<const BillboardGroup*>(picture.m_carrier));
    if (!any(group.m_pictures, [](const PooledPicture* each) { return each->is_shown(); })) {
        group.m_shown = false;
        if (m_billboards && !any(m_billboards->m_groups, [](const BillboardGroup& each) { return each.m_shown; })) {
            if (CLifeComponent* const life = life_of(*entity)) life->die(false, true);
            game_entities().delete_later(*entity);
        }
    }
    // Anything above -1, by its bits.
    if (std::bit_cast<uint32_t>(m_creatures_per_drop) >= std::bit_cast<uint32_t>(-1.0f)) return false;
    if (m_creatures_per_drop > 0) m_until_drop = canonical(m_until_drop - 1.0f);
    if (!(m_until_drop <= 0)) return false;
    m_until_drop = canonical(m_until_drop + m_creatures_per_drop);
    if (CDropComponent* const drops = drop_of(*entity)) drops->fall_from(picture.place_now());
    return true;
}

void CSwarmControllerComponent::struck_by_blow(CEntity& her, Collider* hers, const Touch& touch, bool electric) {
    if (!electric) return;
    Hit hit;
    hit.m_damage = 1000;
    hit.m_by = &her;
    hit.m_kinds = kElectricMelee;
    hit.m_touched = touch.m_collider.get();
    hit.m_edge = touch.m_edge;
    hit.m_contact = touch.m_contact;
    hit.m_by_collider = hers;
    if (auto* const life = dynamic_cast<CBillboardLifeComponent*>(life_of(*entity))) life->hit(hit);
}

void CSwarmControllerComponent::meets_armor(CEntity& her, const Hit& its) {
    Hit hit;
    hit.m_damage = 1000;
    hit.m_by = &her;
    hit.m_kinds = kEnergyShield;
    hit.m_touched = its.m_by_collider;
    hit.m_edge = its.m_edge;
    hit.m_contact = its.m_contact;
    hit.m_by_collider = its.m_touched;
    if (auto* const life = dynamic_cast<CBillboardLifeComponent*>(life_of(*entity))) life->hit(hit);
}

void CFlockingSwarmControllerComponent::declare(Declare<CFlockingSwarmControllerComponent>& d) {
    d.choice<&CFlockingSwarmControllerComponent::m_mode, kModes>("m_eMode", "Loop");
    d.function<&CFlockingSwarmControllerComponent::add_shape_path>("AddShapePath");
}

void CFlockingSwarmControllerComponent::add_shape_path(const char* shape, const char* path) {
    const LevelShape* const where = level_shape(shape);
    const LevelPath* const along = level_path(path);
    if (where && where->shape && along) m_attacks.push_back({along, where});
}

void CFlockingSwarmControllerComponent::renew() {
    CSwarmControllerComponent::renew();
    m_seconds = 0;
    m_target = m_target_way = {0, 0, 0};
    m_next = 0, m_until_next = 0;
    m_attack_along = nullptr;
}

// Only from their rest. Along the path of the first shape that who has hit them is in, or, in none, along the one that they live on.
HitResult CFlockingSwarmControllerComponent::hit(BillboardGroup& group, Hit& hit) {
    const HitResult result = CSwarmControllerComponent::hit(group, hit);
    if (result != HitResult::kHurt || (m_mode != Mode::kStaticAttack && m_mode != Mode::kStaticAttackLoop) || m_goes != Goes::kIdle) return result;
    const auto holds = [&hit](const Attack& each) {
        const Shape& shape = *each.m_shape->shape;
        if (shape.kind() != ShapeKind::kPolygons) return false;
        const List<Polygon>& polygons = static_cast<const PolygonsShape&>(shape).m_polygons;
        return polygons.size() == 1 && polygons.begin()->m_closed && polygon_holds(*polygons.begin(), flat(hit.m_by->place.place()));
    };
    const LevelPath* along = m_logic_path;
    if (const auto found = hit.m_by ? std::ranges::find_if(m_attacks, holds) : m_attacks.end(); found != m_attacks.end()) along = found->m_path;
    if (along) m_attack_along = along, m_next = 0, m_goes = Goes::kAttack;
    return result;
}

const CCharClassFlockingSwarmControllerComponent* CFlockingSwarmControllerComponent::flocks() const {
    return dynamic_cast<const CCharClassFlockingSwarmControllerComponent*>(settings);
}

Vector3 CFlockingSwarmControllerComponent::home() const {
    for (const LevelPath* const path : {m_idle_path, m_logic_path})
        if (has_places(path)) return path->lines.front().front();
    for (const Attack& each : m_attacks)
        if (has_places(each.m_path)) return each.m_path->lines.front().front();
    return entity->place.place();
}

void CFlockingSwarmControllerComponent::begin_places() {
    const auto* const own = flocks();
    if (!own) return;                                // FIX (A): the original reads through null
    if (m_mode == Mode::kLoop) {
        m_attack_along = m_logic_path, m_next = 0;
        m_goes = Goes::kAttack;
    } else if (m_mode == Mode::kStatic || m_mode == Mode::kStaticAttack || m_mode == Mode::kStaticAttackLoop) {
        m_goes = Goes::kIdle;
    }
    m_seconds = 0;
    m_home = home();
    move_target(0);
    m_ways.resize(m_billboards->m_groups.size());
    const float room = canonical(m_billboards->own()->m_group_radius - m_billboards->own()->m_radius);
    const auto near = [own](float middle) {
        const float reach = own->m_reach, by = canonical(-reach + canonical(chance() * canonical(reach + reach)));
        return canonical(middle + canonical(by * 0.8f));
    };
    for (size_t i = 0; i < m_ways.size(); ++i) {
        BillboardGroup& group = m_billboards->m_groups[i];
        const float x = near(m_target.x), y = near(m_target.y);
        group.set_place({x, y, m_target.z});
        const Vector3 way = less(m_home, group.place());
        m_ways[i] = scaled(way, canonical(1.0f / canonical(canonical(std::sqrt(square_of(way))) + kShortest)));
        spread(group, room);
    }
}

void spread(BillboardGroup& group, float room) {
    constexpr float kRound = 0x1.921fb6p+2f;
    if (group.m_pictures.empty()) return;
    const float half = canonical(kRound / canonical(static_cast<float>(group.m_pictures.size()) * 2.0f));
    float at = canonical(chance() * kRound);
    for (PooledPicture* const each : group.m_pictures) {
        const float more_angle = canonical(-half + canonical(chance() * canonical(half + half)));
        const float far = canonical(chance() * room);
        const Vector2 there = msr::turned({far, 0}, canonical(more_angle + at));
        at = canonical(at + canonical(half * 2.0f));
        each->m_place = {there.x, there.y, canonical(-25.0f + canonical(chance() * 50.0f))};
    }
}

bool CFlockingSwarmControllerComponent::go_along(const LevelPath* path, float delta) {
    if (!has_places(path)) return m_target = m_home, false;   // FIX (A): a line without a place counts as none; the original reads its first all the same
    const std::vector<Vector3>& line = path->lines.front();
    const auto place = [&line](uint32_t which) { return which < line.size() ? line[which] : line.back(); };   // FIX (A): a number left from a longer path, which the original reads past the end of this one
    float left = canonical(its()->m_speed * delta);
    if (is_none(left, kNearlyNone)) {
        m_target = place(m_next), m_until_next = 0;
        return false;
    }
    const uint32_t before = m_next;
    size_t in_place = 0;
    while (!is_none(left, kNearlyNone)) {
        if (!(m_until_next < left)) {
            m_target = more(m_target, scaled(m_target_way, left));
            m_until_next = canonical(m_until_next - left);
            left = 0;
            continue;
        }
        m_target = place(m_next);
        if (++m_next >= line.size()) m_next = 0;
        left = canonical(left - m_until_next);
        const Vector3 way = less(place(m_next), m_target);
        m_until_next = canonical(std::sqrt(square_of(way)));
        m_target_way = scaled(way, canonical(1.0f / canonical(m_until_next + kShortest)));
        in_place = m_until_next > 0 ? 0 : in_place + 1;
        if (in_place > line.size()) break;           // FIX (A): all its places are one; the original never comes out of this
    }
    return m_next < before;
}

// Of a state that is asked for as it steps, the first step comes at once, as long as the other's.
void CFlockingSwarmControllerComponent::move_target(float delta) {
    if (m_goes == Goes::kAttack) {
        if (!go_along(m_attack_along, delta) || m_mode != Mode::kStaticAttack) return;
        m_goes = Goes::kIdle, m_next = 0;
    }
    go_along(m_idle_path, delta);
}

std::vector<Vector3> CFlockingSwarmControllerComponent::wishes(const std::vector<Vector3>& places) const {
    const CCharClassFlockingSwarmControllerComponent& own = *flocks();
    const float radius = m_billboards->own()->m_group_radius;
    const float breath = crt::f32_sin(canonical(m_seconds * 2.0f));
    const float room = canonical(radius + canonical(canonical(radius * breath) * own.m_separation_factor)), near = canonical(room * room);
    const float inside = canonical(own.m_reach - radius), far = canonical(inside * inside);
    std::vector<Vector3> all;
    for (size_t i = 0; i < places.size(); ++i) {
        const Vector3& at = places[i];
        Vector3 sum{0, 0, 0}, close{0, 0, 0};        // how deep they are doesn't count in either
        uint32_t how_many = 0;
        for (size_t k = 0; k < places.size(); ++k) {
            if (k == i) continue;
            const Vector3 way = less(places[k], at);
            sum.x = canonical(sum.x + places[k].x), sum.y = canonical(sum.y + places[k].y);
            if (!(square_of(way) < near)) continue;
            ++how_many;
            close.x = canonical(way.x + close.x), close.y = canonical(way.y + close.y);
        }
        Vector3 together{0, 0, 0}, apart{0, 0, 0}, back{0, 0, 0};
        if (places.size() > 1) {
            const auto others = static_cast<float>(places.size() - 1);
            together = one_long({canonical(canonical(sum.x / others) - at.x), canonical(canonical(sum.y / others) - at.y), 0});
        }
        if (how_many != 0) {
            const auto count = static_cast<float>(how_many);
            const Vector3 to = one_long({canonical(close.x / count), canonical(close.y / count), 0});
            apart = {-to.x, -to.y, -to.z};
        }
        const Vector3 way = less(m_target, at), toward = one_long(way);
        // Too far from the target, or from the line that it goes along.
        if (m_goes == Goes::kIdle) {
            if (square_between({way.x, way.y}, {0, 0}) > far) back = one_long({way.x, way.y, 0});
        } else {
            const Vector3 nearest = nearest_on_line(m_target, less(m_target, scaled(m_target_way, own.m_reach)), at);
            if (square_of(less(at, nearest)) > far) back = one_long(less(nearest, at));
        }
        const Vector3 there = more(more({0, 0, 0}, scaled(toward, own.m_to_target)), scaled(back, own.m_containment));
        all.push_back(one_long(more(there, is_none(apart, kNearlyNone) ? scaled(together, own.m_cohesion) : scaled(apart, own.m_separation))));
    }
    return all;
}

// FIX (A): nothing without settings, which the original reads through null.
void CFlockingSwarmControllerComponent::lead(float delta) {
    const CCharClassFlockingSwarmControllerComponent* const own = flocks();
    if (!own || !m_billboards->own() || m_ways.size() != m_billboards->m_groups.size()) return;
    m_seconds = canonical(m_seconds + delta);
    move_target(delta);
    std::vector<Vector3> places;
    for (const BillboardGroup& each : m_billboards->m_groups)
        if (each.m_shown) places.push_back(each.place());
    const std::vector<Vector3> all = wishes(places);
    size_t shown = 0;
    for (size_t i = 0; i < m_ways.size(); ++i) {
        BillboardGroup& group = m_billboards->m_groups[i];
        if (!group.m_shown) continue;
        Vector3& way = m_ways[i];
        const Vector3& wish = all[shown++];
        if (!is_none(wish, kNearlyNone)) {
            float most = canonical(own->m_turn_speed * delta);
            // One that flies away from the target turns faster. Below -0.5, by its bits.
            if (own->m_sharp_turns && std::bit_cast<uint32_t>(dot(one_long(less(m_target, group.place())), way)) > 0xBF000000u) most = canonical(most * 9.0f);
            if (crt::f32_acos(dot(wish, way)) < most) {
                way = wish;
            } else {
                const float side = canonical(canonical(canonical(wish.x * way.y) - canonical(wish.y * way.x)) + canonical(wish.z * 0.0f));
                const Vector2 turned = msr::turned({way.x, way.y}, side > 0 ? -most : most);
                way = {turned.x, turned.y, way.z};
            }
        }
        group.set_place(more(group.place(), scaled(scaled(way, own->m_speed), delta)));
    }
}

int32_t leaned(int32_t now, int32_t wanted) {
    if (now > wanted) return now + (now - wanted <= 128 ? -5 : 5);
    return now + (wanted - now <= 128 ? 1 : -1);
}

void CFlockingSwarmControllerComponent::turn_creatures(float, int32_t which) {
    const auto* const own = flocks();
    if (!own || static_cast<size_t>(which) >= m_ways.size()) return;   // FIX (A): the original reads through null
    const Vector3& way = m_ways[static_cast<size_t>(which)];
    uint8_t& turn = m_billboards->m_groups[static_cast<size_t>(which)].m_turn;
    int32_t now = turn;
    if (!is_none(way, 0.1f)) {
        if (own->m_turns == Turns::kRaw) {
            const float share = canonical(crt::f32_acos(canonical(canonical(way.x * -1.0f) + canonical(way.y * 0.0f))) * 0x1.45f306p-3f);
            const bool up = canonical(canonical(way.x * 0.0f) + way.y) > 0;
            now = crt::to_s32(canonical((up ? canonical(1.0f - share) : share) * 255.0f));
        } else if (own->m_turns == Turns::kInclinate) {
            const int32_t lean = crt::to_s32(canonical(std::fabs(way.x) * 15.0f)), wanted = way.x > 0 ? 255 - lean : lean;
            now = leaned(now, wanted);
        }
    }
    turn = static_cast<uint8_t>(now % 255);
}

CSwarmControllerComponent* swarm_controller_of(const CEntity& entity) {
    static const StringId kController("CONTROLLER");
    return dynamic_cast<CSwarmControllerComponent*>(entity.part(kController));
}

}  // namespace msr::game
