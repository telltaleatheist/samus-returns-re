#include "game/world/drop_component.h"

#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/tunables/world_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/inventory_component.h"
#include "game/world/swarm_controller.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassDropComponent::s_class = a_class<CCharClassDropComponent, CCharClassComponent>("CCharClassDropComponent");
constinit CClass CDropComponent::s_class = a_class<CDropComponent, CComponent>("CDropComponent");

void CCharClassDropComponent::declare(Declare<CCharClassDropComponent>& d) {
    using C = CCharClassDropComponent;
    d.field<&C::m_nothing>("m_fNothingProbability", 0.0f);
    d.field<&C::m_life>("m_fLifeProbability", 0.0f);
    d.field<&C::m_big_life>("m_fLifeBigProbability", 0.0f);
    d.field<&C::m_aeion>("m_fSpecialEnergyProbability", 1.0f);
    d.field<&C::m_missile>("m_fMissileProbability", 0.0f);
    d.field<&C::m_super_missile>("m_fSuperMissileProbability", 0.0f);
    d.field<&C::m_power_bomb>("m_fPowerBombProbability", 0.0f);
    d.field<&C::m_dna>("m_fADNProbability", 0.0f);
    d.field<&C::m_spring_ball>("m_fSpringBallProbability", 0.0f);
    d.field<&C::m_least_aeion>("m_iMinSpecialEnergy", 1);
    d.field<&C::m_most_aeion>("m_iMaxSpecialEnergy", 4);
    d.field<&C::m_least_big_aeion>("m_iMinSpecialEnergyBig", 0);
    d.field<&C::m_most_big_aeion>("m_iMaxSpecialEnergyBig", 2);
    d.field<&C::m_least_boosted_aeion>("m_iCrazyWeaponBoostMinSpecialEnergy", -1);
    d.field<&C::m_most_boosted_aeion>("m_iCrazyWeaponBoostMaxSpecialEnergy", -1);
    d.field<&C::m_least_boosted_big_aeion>("m_iCrazyWeaponBoostMinSpecialEnergyBig", -1);
    d.field<&C::m_most_boosted_big_aeion>("m_iCrazyWeaponBoostMaxSpecialEnergyBig", -1);
    d.field<&C::m_joint>("m_sADNNode", "");
    d.field<&C::m_offset>("m_vADNOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_drop_offset>("m_vDropOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_aeion_factor_when_charging>("m_fProbabilityMultiplierForSEWhenDieInCrazy", 1.5f);
    d.field<&C::m_on_death>("m_bDropOnDeath", false);
    d.field<&C::m_count>("m_iNumOfDroppedItems", 1);
    d.field<&C::m_least_distance>("m_fMinDistance", -5.0f);
    d.field<&C::m_most_distance>("m_fMaxDistance", 20.0f);
    d.field<&C::m_depth>("m_fMaxZDisp", 10.0f);
    d.field<&C::m_not_into_ground>("m_bRestrictFloorSectors", true);
    d.field<&C::m_items_on_death>("m_bDropItemOnDeath", false);
    d.field<&C::m_aeion_on_death>("m_bDropSEOnDeath", false);
    d.field<&C::m_items_by_melee>("m_bDropItemOnDeathByMelee", false);
    d.field<&C::m_aeion_by_melee>("m_bDropSEOnDeathByMelee", false);
    d.field<&C::m_items_by_electric_melee>("m_bDropItemOnDeathByElectricMelee", false);
    d.field<&C::m_aeion_by_electric_melee>("m_bDropSEOnDeathByElectricMelee", false);
    d.field<&C::m_least_of_kind>("m_iMaxItemTypeMin", 2);
    d.field<&C::m_most_of_kind>("m_iMaxItemTypeMax", 4);
    d.field<&C::m_least_super_missiles>("m_iMaxSuperMissileMin", -1);
    d.field<&C::m_most_super_missiles>("m_iMaxSuperMissileMax", -1);
    d.field<&C::m_side>("m_sDirToDrop", "None");
    d.field<&C::m_only_that_side>("m_bStrictDir", false);
    d.field<&C::m_taken_at_once>("m_bAutomaticGrab", false);
}

namespace {

int32_t drawn() { return crt::random() & 0x7FFF; }
float share() { return canonical(static_cast<float>(drawn()) * 0x1.0002p-15f); }
int32_t drawn_between(int32_t least, int32_t most) {
    const int32_t end = most + 1;
    return least == end ? least : least + drawn() % (end - least);
}

const CEnemyLifeComponent* enemy_life(const CEntity& of) { return static_cast<const CEnemyLifeComponent*>(of.way(Way::kEnemyLife)); }

DropSide side_named(const String& name) {
    static constexpr const char* kNames[] = {"Front", "Back", "Up", "Down", "FrontUp", "FrontDown", "BackUp", "BackDown", "Player"};
    int32_t which = 0;
    for (const char* const each : kNames)
        if (++which; name == each) return DropSide{which};
    return DropSide::kNone;
}

// Where the player is from there. "Back" is wider than "front" as the original has it, and up or down behind it is only "back". FIX (A): without a player it stays the player's side; the original reads through null.
DropSide side_of_player(const CEntity& from) {
    constexpr float kNearFront = 0x1.d906bcp-1f, kFrontAtAll = 0x1.87de2ap-2f;   // the cosines of 22.5 and 67.5 degrees
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return DropSide::kPlayer;
    const auto less = [](float a, float b) { return canonical(a - b); };
    const auto dot = [](const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); };
    const auto as_whole = [](float x) { return std::bit_cast<int32_t>(x); };
    ObjectPlace its = from.place;
    const Vector3 to = player->place.place(), at = its.place(), far{less(to.x, at.x), less(to.y, at.y), less(to.z, at.z)};
    const float unit = canonical(1.0f / canonical(canonical(std::sqrt(dot(far, far))) + 0x1.a36e2ep-14f));
    const Vector3 way{canonical(far.x * unit), canonical(far.y * unit), canonical(far.z * unit)};
    const float ahead = dot(way, {its.angles().y < 0 ? -1.0f : 1.0f, 0, 0});
    if (as_whole(ahead) >= as_whole(kNearFront)) return DropSide::kFront;
    if (ahead <= -kFrontAtAll) return DropSide::kBack;
    const bool is_up = dot(way, {0, 1, 0}) > 0;
    if (as_whole(ahead) > as_whole(kFrontAtAll)) return is_up ? DropSide::kFrontUp : DropSide::kFrontDown;
    return is_up ? DropSide::kUp : DropSide::kDown;
}

void take_aeion(NamedValues& with, Drops& how) {
    static const StringId kLeast("Min Special Energy"), kMost("Max Special Energy"), kLeastBig("Min Special Energy Big"), kMostBig("Max Special Energy Big");
    with.get(kLeast.hash(), &how.m_least_aeion), with.get(kMost.hash(), &how.m_most_aeion);
    with.get(kLeastBig.hash(), &how.m_least_big_aeion), with.get(kMostBig.hash(), &how.m_most_big_aeion);
}

struct Way8 {
    float distance;
    Vector3 toward;
};
// One of the open directions, of those that were used the least, and how far. @ 0x002B3B84
Way8 way_out(const CEntity& from, const Drops& how, DropDirections& to) {
    const CDropComponent* const its = drop_of(from);
    const float width = its ? its->m_width : 0.0f;
    const float more = canonical(share() * canonical(how.m_most_distance - how.m_least_distance));
    const float distance = canonical(canonical(how.m_least_distance + more) + width);
    auto& used = to.m_used;
    constexpr uint32_t kShut = DropDirections::kShut;
    const auto after = [](uint32_t which) { return which + 1 < 8 ? which + 1 : 0; };
    uint32_t which = static_cast<uint32_t>(drawn()) % 8;
    if (used[which] == kShut) {
        const uint32_t first = which;
        do which = after(which);
        while (used[which] == kShut && which != first);
    }
    if (used[which]) {
        const uint32_t first = which;
        do which = after(which);
        while ((used[which] == kShut || used[which] >= used[first]) && which != first);
    }
    ++used[which];
    constexpr float kEighth = 0x1.921fb6p-1f;
    const float angle = canonical(canonical(-0x1.921fb6p-2f + canonical(share() * kEighth)) + static_cast<float>(which) * kEighth);
    const float z = canonical(-how.m_depth + canonical(share() * canonical(how.m_depth + how.m_depth)));
    const float x = canonical(crt::f32_cos(angle) * distance), y = canonical(crt::f32_sin(angle) * distance);
    const float length = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
    const float by = canonical(1.0f / canonical(length + 0x1.a36e2ep-14f));
    return {distance, {canonical(x * by), canonical(y * by), canonical(z * by)}};
}

}  // namespace

CDropComponent* drop_of(const CEntity& entity) {
    static const StringId kDrop("DROP");
    return dynamic_cast<CDropComponent*>(entity.part(kDrop));
}

DropLimits& drop_limits() {
    static DropLimits limits;
    return limits;
}

void read_first_statue(Blackboard& of_game) {
    bool played = false;
    of_game.get(StringId("s000_surface").hash(), StringId("FirstTimeDNAStatuePlayed"), &played);
    drop_limits().m_first_statue_played = played;
}

const CCharClassDropComponent* CDropComponent::own() const { return dynamic_cast<const CCharClassDropComponent*>(settings); }

void CDropComponent::start() {
    const CCharClassDropComponent* const its = own();
    if (!its) return;                                // FIX (A): the original reads through null
    Drops& to = m_usual;
    to.m_life = its->m_life, to.m_big_life = its->m_big_life, to.m_missile = its->m_missile, to.m_super_missile = its->m_super_missile, to.m_power_bomb = its->m_power_bomb;
    to.m_aeion = its->m_aeion, to.m_dna = its->m_dna, to.m_nothing = its->m_nothing;
    to.m_least_aeion = its->m_least_aeion, to.m_most_aeion = its->m_most_aeion, to.m_least_big_aeion = its->m_least_big_aeion, to.m_most_big_aeion = its->m_most_big_aeion;
    to.m_count = its->m_count;
    to.m_least_distance = its->m_least_distance, to.m_most_distance = its->m_most_distance, to.m_depth = its->m_depth;
    to.m_joint = its->m_joint, to.m_offset = its->m_offset;
    to.m_side = side_named(its->m_side), to.m_only_that_side = its->m_only_that_side;
    to.m_taken_at_once = its->m_taken_at_once;
    to.m_raw_offset = {0, 0, 0}, to.m_attracted = false;
}

void CDropComponent::begin_play() {
    CComponent::begin_play();
    auto* const moves = static_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    if (!moves) {
        m_width = 50;
        return;
    }
    const Collider* its = moves->collider();
    if (!its) its = moves->usual_collider();
    if (!its) return;
    Shape& shape = *its->m_shape;
    if (shape.kind() == ShapeKind::kCircle) {
        m_width = static_cast<const CircleShape&>(shape).m_radius;
        return;
    }
    const Bounds3 box = shape.box(shape.m_place);
    const float wide = canonical(box.most.x - box.least.x), high = canonical(box.most.y - box.least.y);
    m_width = canonical((wide < high ? wide : high) * 0.5f);
}

void CDropComponent::renew() {
    CComponent::renew();
    m_times_charging = 0;
}

bool CDropComponent::may() const {
    if (const CEnemyLifeComponent* const life = enemy_life(*entity)) return !(life->m_died_of & kEnergyShield);
    const CSwarmControllerComponent* const swarm = swarm_controller_of(*entity);
    return !swarm || !(swarm->m_last_kinds & kEnergyShield);
}

void CDropComponent::draw_limits(const Drops& how) const {
    const CCharClassDropComponent* const its = own();
    if (!its) return;
    DropLimits& to = drop_limits();
    const auto usual = [&how] { return drawn_between(how.m_least_of_kind, how.m_most_of_kind); };
    to.m_most.big_life = usual();
    to.m_most.missile = usual();
    const int32_t least = its->m_least_super_missiles, most = its->m_most_super_missiles;
    to.m_most.super_missile = drawn_between(least < 0 ? how.m_least_of_kind : least, most < 0 ? how.m_most_of_kind : most);
    to.m_most.power_bomb = usual();
    to.m_fallen = {};
}

namespace {

// @ 0x002B3754
DropKind drawn_kind(const CEntity& creature, const CEntity& target, const CInventoryComponent& has, const Drops& how) {
    static const StringId kMissiles("ITEM_WEAPON_MISSILE_CURRENT"), kMostMissiles("ITEM_WEAPON_MISSILE_MAX"), kSupers("ITEM_WEAPON_SUPER_MISSILE_CURRENT"),
        kMostSupers("ITEM_WEAPON_SUPER_MISSILE_MAX"), kPowerBombs("ITEM_WEAPON_POWER_BOMB_CURRENT"), kMostPowerBombs("ITEM_WEAPON_POWER_BOMB_MAX");
    DropLimits& limits = drop_limits();
    DropLimits::Each& fallen = limits.m_fallen;
    const DropLimits::Each& most = limits.m_most;
    float life = 0, big_life = 0, missile = 0, super_missile = 0, power_bomb = 0, all = 0;
    const auto weighs = [&all](float& its, float weight) { its = weight, all = canonical(weight + all); };

    const auto* const energy = static_cast<const CLifeComponent*>(target.way(Way::kPlayerLife));
    if (energy && energy->m_life < energy->m_most) {   // FIX (A): the original asks one without that part through null
        life = all = how.m_life;
        if (fallen.big_life < most.big_life) weighs(big_life, how.m_big_life);
    }
    const float missiles = has.amount(kMissiles), most_missiles = has.amount(kMostMissiles);
    const auto may_missile = [&] { return fallen.missile < most.missile && (limits.m_first_statue_played || std::bit_cast<int32_t>(missiles) <= std::bit_cast<int32_t>(9.0f)); };
    if (missiles < most_missiles && may_missile()) weighs(missile, how.m_missile);
    const float supers = has.amount(kSupers), most_supers = has.amount(kMostSupers);
    if (supers < most_supers && fallen.super_missile < most.super_missile) weighs(super_missile, how.m_super_missile);
    const float power_bombs = has.amount(kPowerBombs), most_power_bombs = has.amount(kMostPowerBombs);
    const CEnemyLifeComponent* const died = enemy_life(creature);
    const bool may_power_bomb = fallen.power_bomb < most.power_bomb && !(died && died->m_died_of & kPowerBomb);
    const auto weighs_power_bomb = [&] { weighs(power_bomb, canonical(canonical(how.m_power_bomb * all) / canonical(1.0f - how.m_power_bomb))); };   // so it is that share of all
    if (power_bombs < most_power_bombs && may_power_bomb && all != 0) weighs_power_bomb();
    if (all == 0) {                                  // the target is short of nothing that may fall: anything that it can hold
        weighs(life, how.m_life);
        if (fallen.big_life < most.big_life) weighs(big_life, how.m_big_life);
        if (most_missiles > 0 && may_missile()) weighs(missile, how.m_missile);
        if (most_supers > 0 && fallen.super_missile < most.super_missile) weighs(super_missile, how.m_super_missile);
        if (most_power_bombs > 0 && may_power_bomb) weighs_power_bomb();
        if (all == 0) return DropKind::kLife;
    }
    float at = canonical(share() * all);
    if (at <= life) return DropKind::kLife;
    const struct { DropKind kind; float weight; int32_t& count; } others[] = {
        {DropKind::kBigLife, big_life, fallen.big_life}, {DropKind::kMissile, missile, fallen.missile}, {DropKind::kSuperMissile, super_missile, fallen.super_missile},
        {DropKind::kPowerBomb, power_bomb, fallen.power_bomb},
    };
    float before = life;
    for (const auto& each : others) {
        at = canonical(at - before);
        before = each.weight;
        if (!(each.weight >= at)) continue;
        ++each.count;
        return each.kind;
    }
    return DropKind::kNone;
}

}  // namespace

// Left out: that nothing falls while 30 of something lie about: that number (*0x00747738) is never changed.
DropKind which_falls(const CEntity& creature, Drops& how) {
    const CLifeComponent* const life = life_of(creature);
    if (life && life->is_dead() && how.m_dna > 0) {
        how.m_dna = 0;
        return DropKind::kDna;
    }
    const CEntity* const target = target_of(creature);
    const auto* const has = target ? static_cast<const CInventoryComponent*>(target->way(Way::kInventory)) : nullptr;
    if (!has) return DropKind::kNone;
    const DropKind which = drawn_kind(creature, *target, *has, how);
    const CEnemyLifeComponent* const died = enemy_life(creature);
    if (died && (died->m_died_specially || action_has(creature, "Crazy"))) return which;   // 0x005B56F0
    return how.m_nothing >= share() ? DropKind::kNone : which;
}

void CDropComponent::ask(DropKind kind, const Drops& how, DropDirections& to, bool of_aeion, bool fades, const Vector3* from) {
    const Way8 way = way_out(*entity, how, to);
    const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
    const float seconds = how.m_out == 2 ? numbers.time_spawning_melee : numbers.time_spawning;
    const DropAsked asked{kind, entity, way.toward, way.distance, how.m_joint, how.m_offset, of_aeion ? Vector3{0, 0, 0} : how.m_raw_offset, seconds, !of_aeion && how.m_attracted, how.m_taken_at_once, fades};
    from ? fly_out_from(asked, *from) : fly_out(asked);
}

void CDropComponent::items_fall(Drops& how, DropDirections& to, const Vector3* from) {
    for (int32_t i = 0; i < how.m_count; ++i)
        if (const DropKind kind = which_falls(*entity, how); kind != DropKind::kNone) ask(kind, how, to, false, false, from);
}

void CDropComponent::aeion_falls(const Drops& how, DropDirections& to, const Vector3* from) {
    const bool useful = can_use_aeion();
    if (!how.m_aeion_without_abilities && !useful) return;
    const CEnemyLifeComponent* const life = enemy_life(*entity);
    if (life && life->m_died_of & kEnergyShield) return;
    if (!crt::gt_or_nan(how.m_aeion, share())) return;
    const int32_t count = drawn_between(how.m_least_aeion, how.m_most_aeion), big = drawn_between(how.m_least_big_aeion, how.m_most_big_aeion);
    const bool fades = !useful && CTunableDropComponent::s_tunable.fade_energy_when_no_abilities;
    for (int32_t i = 0; i < big; ++i) ask(DropKind::kBigAeion, how, to, true, fades, from);
    for (int32_t i = 0; i < count; ++i) ask(DropKind::kAeion, how, to, true, fades, from);
}

void CDropComponent::fall(Drops& how) {
    if (!may() || !is_enabled) return;
    draw_limits(how);
    DropDirections to = open_directions(*entity, how);
    items_fall(how, to);
    aeion_falls(how, to);
}

// The items are drawn as often again as there are to be, so with a count of two there are four.
void CDropComponent::fall_from(const Vector3& place) {
    if (!may() || !is_enabled) return;
    draw_limits(m_usual);
    for (int32_t i = 0; i < m_usual.m_count; ++i) {
        draw_limits(m_usual);
        DropDirections to = open_directions(*entity, m_usual);
        items_fall(m_usual, to, &place);
    }
    DropDirections to = open_directions(*entity, m_usual);
    aeion_falls(m_usual, to, &place);
}

void CDropComponent::fall_from_thing(const Hit& last) {
    const CCharClassDropComponent* const its = own();
    if (!its) return;                                // FIX (A): the original reads through null
    if (its->m_on_death) return fall(m_usual);
    const bool blow = last.m_kinds & kMelee, electric = last.m_kinds & kElectricMelee, other = !blow && !electric;
    enum { kNothing, kItems, kAeionOnly } what = kNothing;
    if (its->m_items_on_death && other) what = kItems;
    else if (its->m_aeion_on_death && other) what = kAeionOnly;
    else if (its->m_items_by_melee && blow) what = kItems;
    else if (its->m_aeion_by_melee && blow) what = kAeionOnly;
    else if (its->m_items_by_electric_melee && electric) what = kItems;
    else if (its->m_aeion_by_electric_melee && electric) what = kAeionOnly;
    if (what == kNothing || !may() || !is_enabled) return;
    if (what == kItems) draw_limits(m_usual);        // 0x002B647C, and without it 0x002B4B50
    DropDirections to = open_directions(*entity, m_usual);
    if (what == kItems) items_fall(m_usual, to);
    else aeion_falls(m_usual, to);
}

// FIX (A): nothing without settings, which the original reads through null.
void CDropComponent::happened(int16_t kind, NamedValues* arguments) {
    const CCharClassDropComponent* const its = own();
    if (!its) return;
    NamedValues none;
    NamedValues& with = arguments ? *arguments : none;
    if (kind == 29) fall_thrown_back(*its, with);
    if (kind == 87) fall_at_end(*its);
    if (kind == 241) fall_as_asked(*its, with);
    if (kind == 248) fall_by_chance(*its, with);
}

void CDropComponent::fall_at_end(const CCharClassDropComponent& its) {
    const CTunableDropComponent& numbers = CTunableDropComponent::s_tunable;
    Drops how = m_usual;
    how.m_aeion_without_abilities = numbers.drop_energy_when_no_abilities_mode == 2;
    how.m_least_of_kind = its.m_least_of_kind, how.m_most_of_kind = its.m_most_of_kind;
    const CEnemyLifeComponent* const life = enemy_life(*entity);
    if (numbers.use_crazy_weapon_boost && life && life->m_died_charging && life->m_died_of & kWeaponBoost) {
        if (its.m_least_boosted_aeion >= 0 && its.m_most_boosted_aeion >= 0 && its.m_least_boosted_big_aeion >= 0 && its.m_most_boosted_big_aeion >= 0) {
            how.m_least_big_aeion = its.m_least_boosted_big_aeion, how.m_most_big_aeion = its.m_most_boosted_big_aeion;
            how.m_least_aeion = its.m_least_boosted_aeion, how.m_most_aeion = its.m_most_boosted_aeion;
        } else {                                     // all of it is big
            how.m_least_big_aeion += how.m_least_aeion, how.m_most_big_aeion += how.m_most_aeion;
            how.m_least_aeion = how.m_most_aeion = 0;
        }
    }
    fall(how);
}

// Aeion alone, once in its life, if a plain blow threw it back; with "Force" always.
void CDropComponent::fall_thrown_back(const CCharClassDropComponent& its, NamedValues& with) {
    constexpr uint32_t kPlainBlow = 1;
    static const StringId kForce("Force");
    bool always = false;
    with.get(kForce.hash(), &always);
    const auto* const ai = static_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!always && (m_times_charging != 0 || !ai || ai->m_thrown_by != kPlainBlow)) return;
    const CTunableDropComponent& numbers = CTunableDropComponent::s_tunable;
    Drops how = m_usual;
    how.m_least_of_kind = its.m_least_of_kind, how.m_most_of_kind = its.m_most_of_kind;
    how.m_out = 2;
    how.m_least_aeion = how.m_most_aeion = how.m_least_big_aeion = how.m_most_big_aeion = -1;
    how.m_count = 0;
    take_aeion(with, how);
    if (how.m_least_aeion < 0) how.m_least_aeion = numbers.crazy_min_energy;
    if (how.m_most_aeion < 0) how.m_most_aeion = numbers.crazy_max_energy;
    if (how.m_least_big_aeion < 0) how.m_least_big_aeion = numbers.crazy_min_big_energy;
    if (how.m_most_big_aeion < 0) how.m_most_big_aeion = numbers.crazy_max_big_energy;
    how.m_aeion_without_abilities = numbers.drop_energy_when_no_abilities_mode > 0;
    fall(how);
    ++m_times_charging;
}

// FIX (A): one without a part for its attacks wasn't countered; the original reads through null.
bool CDropComponent::take_asked(NamedValues& with, Drops& how) const {
    static const StringId kJoint("Node"), kX("Offset X"), kY("Offset Y"), kZ("Offset Z"), kSide("Direction"), kOnly("Strict Direction"), kLeast("Min Distance"), kMost("Max Distance"), kCount("Num Of Dropped Items"),
        kNotByBlow("Do not drop with normal melee"), kNotByElectric("Do not drop with electric melee"), kAttract("Force Attract"), kRawX("Raw Offset X"), kRawY("Raw Offset Y"), kRawZ("Raw Offset Z");
    if (String joint; with.get(kJoint.hash(), &joint)) how.m_joint = StringId(joint.c_str());
    with.get_number(kX, &how.m_offset.x), with.get_number(kY, &how.m_offset.y), with.get_number(kZ, &how.m_offset.z);
    String side;
    with.get(kSide.hash(), &side);
    how.m_side = side_named(side);
    with.get(kOnly.hash(), &how.m_only_that_side);
    with.get_number(kLeast, &how.m_least_distance), with.get_number(kMost, &how.m_most_distance);
    with.get(kCount.hash(), &how.m_count);
    take_aeion(with, how);
    bool not_by_blow = false, not_by_electric = false;
    with.get(kNotByBlow.hash(), &not_by_blow), with.get(kNotByElectric.hash(), &not_by_electric);
    how.m_attracted = false, how.m_raw_offset = {0, 0, 0};
    with.get(kAttract.hash(), &how.m_attracted);
    with.get_number(kRawX, &how.m_raw_offset.x), with.get_number(kRawY, &how.m_raw_offset.y), with.get_number(kRawZ, &how.m_raw_offset.z);
    const auto* const attacks = static_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    const uint32_t blow = attacks ? attacks->m_countered_by : 0;
    return !(not_by_blow && blow == 1) && !(not_by_electric && blow == 2);
}

void CDropComponent::fall_as_asked(const CCharClassDropComponent& its, NamedValues& with) {
    Drops how = m_usual;
    how.m_least_of_kind = its.m_least_of_kind, how.m_most_of_kind = its.m_most_of_kind;
    if (!take_asked(with, how)) return;
    if (how.m_side == DropSide::kPlayer) how.m_side = side_of_player(*entity);
    how.m_aeion_without_abilities = CTunableDropComponent::s_tunable.drop_energy_when_no_abilities_mode == 2;
    fall(how);
}

void CDropComponent::fall_by_chance(const CCharClassDropComponent& its, NamedValues& with) {
    static const StringId kNothing("Nothing Probability"), kLeastOfKind("Max Item Type Min"), kMostOfKind("Max Item Type Max"), kLife("Life Probability"), kBigLife("Life Big Probability"), kMissile("Missile Probability"),
        kSuperMissile("Super Missile Probability"), kPowerBomb("Power Bomb Probability");
    float nothing = 0;
    with.get_number(kNothing, &nothing);
    if (!crt::lt_or_nan(nothing, share())) return;
    Drops how = m_usual;
    how.m_least_of_kind = its.m_least_of_kind, how.m_most_of_kind = its.m_most_of_kind;
    with.get(kLeastOfKind.hash(), &how.m_least_of_kind), with.get(kMostOfKind.hash(), &how.m_most_of_kind);
    const bool may_fall = take_asked(with, how);
    with.get_number(kLife, &how.m_life), with.get_number(kBigLife, &how.m_big_life), with.get_number(kMissile, &how.m_missile);
    with.get_number(kSuperMissile, &how.m_super_missile), with.get_number(kPowerBomb, &how.m_power_bomb);
    if (!may_fall) return;
    if (how.m_side == DropSide::kPlayer) how.m_side = side_of_player(*entity);
    how.m_aeion_without_abilities = CTunableDropComponent::s_tunable.drop_energy_when_no_abilities_mode == 2;
    fall(how);
}

}  // namespace msr::game
