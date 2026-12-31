// How a drop flies, and what Samus gets for it. docs/drops.md, "In play".
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/math/vector2.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/world_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/flying_drops.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/spawn_group.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

using crt::canonical;

namespace {

Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }

float squared(const Vector3& v) { return canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z)); }

// So far that way from there, in that time.
Vector3 along(const Vector3& from, const Vector3& way, float speed, float delta) {
    const auto on = [=](float at, float to) { return canonical(at + canonical(canonical(to * speed) * delta)); };
    return {on(from.x, way.x), on(from.y, way.y), on(from.z, way.z)};
}

// Between 0 and `most`; a NaN stays.
float within(float value, float most) { return value <= 0 ? 0 : value >= most ? most : value; }

bool is_near_zero(const Vector3& v) {
    constexpr float kNear = 0x1.0624dep-10f;         // 0.001
    for (const float each : {v.x, v.y, v.z})
        if (crt::gt_or_nan(canonical(each - kNear), 0) || crt::lt_or_nan(canonical(each + kNear), 0)) return false;
    return true;
}

// How fast it goes at most, by the square of how far it is: 1700 beside her.
float top_speed(float far) { return canonical(canonical(canonical(16001000.0f - far) * 0x1.0c6f7ap-24f) * 1700.0f); }

CGunComponent* gun_of(const CEntity& player) {
    static const StringId kGun("GUN");
    return dynamic_cast<CGunComponent*>(player.part(kGun));
}

// Her charging beam pulls it. Not while she aims locked, nor in an action that lets the melee's camera in.
bool is_pulled(const CEntity& player, const CGunComponent* gun, float far) {
    if (!(CTunableDroppableBillboard::s_tunable.max_squared_distance_to_absorb > far) || !gun || !gun->m_charge_shows) return false;
    if (!(canonical(gun->m_charge_full_at - gun->m_charge_fires_at) > 0)) return false;
    const auto* const aims = static_cast<const CAimComponent*>(player.way(Way::kAim));
    return !(aims && aims->m_state == AimState::kLocked) && !action_has(player, "Melee Camera Allowed");
}

// Into the rock, or out of it.
void pass_walls(FlyingDrop& its, const Vector3& from) {
    if (wall_between(g_level_shapes->m_space, {from.x, from.y}, {its.m_at.x, its.m_at.y})) its.m_in_rock = !its.m_in_rock;
}

void fly_out_further(FlyingDrop& its, float delta) {
    const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
    const float fast = canonical(its.m_to_go * numbers.spawn_speed_factor);
    const float way = canonical((fast <= 0 ? 0 : crt::lt_or_nan(fast, numbers.max_spawn_velocity) ? fast : numbers.max_spawn_velocity) * delta);
    its.m_to_go = canonical(its.m_to_go - way);
    const auto on = [way](float at, float to) { return canonical(at + canonical(to * way)); };
    its.put_at({on(its.m_at.x, its.m_toward.x), on(its.m_at.y, its.m_toward.y), on(its.m_at.z, its.m_toward.z)});
    if (its.m_to_go < 10.0f) its.m_flies_out = false;
}

// It isn't pulled any more. In the rock it doesn't get slower.
void drift(FlyingDrop& its, float delta) {
    if (!(its.m_speed > 0)) return;
    if (!its.m_in_rock) its.m_speed = canonical(its.m_speed * 0.85f);
    const Vector3 from = its.m_at;
    its.put_at(along(from, its.m_way, its.m_speed, delta));
    pass_walls(its, from);
}

// @ 0x0014DC4C
void sound_bringing(sound::SoundId sound, float loudness) {
    if (!sound_is_heard(sound)) return;
    const float pitch = canonical(loudness + 1.0f);
    set_sound_loudness(sound, loudness);
    set_sound_pitch(sound, !(pitch > 0) ? 0 : pitch >= 2.0f ? 2.0f : pitch);
}

// @ 0x00141D24
void give_energy(CEntity& player, float amount) {
    auto* const life = static_cast<CLifeComponent*>(player.way(Way::kLife));
    if (life && amount > 0 && life->life() < life->most()) life->set_life(canonical(life->life() + amount), true);   // 0x00145114
}

// @ 0x00141E80
void give_aeion(float amount) {
    if (CSpecialEnergyComponent* const its = aeion_of_player()) its->add(amount);
}

// @ 0x0014DD78, and 0x00141E08, 0x00141E30, 0x00141E58
void give_ammo(CEntity& player, float amount, const StringId& item, const StringId& most_of) {
    static const StringId kFire("FIRE");
    CEntity* const who = game_entities().m_player.get();
    auto* const items = who ? static_cast<CInventoryComponent*>(who->way(Way::kInventory)) : nullptr;
    if (!items) return;
    const float has = canonical(amount + items->amount(item)), most = items->amount(most_of);
    items->set(item, has <= 0 ? 0 : crt::lt_or_nan(has, most) ? has : most);
    if (dynamic_cast<const CFireComponent*>(player.part(kFire))) script::call("guicallbacks.OnPlayerSecondaryGunsFire");   // 0x0015D9BC
}

void give(CEntity& player, const FlyingDrop& its) {
    const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
    switch (its.m_kind) {
        case DropKind::kLife:
        case DropKind::kBigLife: return give_energy(player, its.m_amount);
        case DropKind::kMissile: return give_ammo(player, its.m_amount, numbers.missile_current, numbers.missile_max);
        case DropKind::kSuperMissile: return give_ammo(player, its.m_amount, numbers.super_missile_current, numbers.super_missile_max);
        case DropKind::kPowerBomb: return give_ammo(player, its.m_amount, numbers.power_bomb_current, numbers.power_bomb_max);
        case DropKind::kAeion:
        case DropKind::kBigAeion: return give_aeion(its.m_amount);
        default: return;
    }
}

// Big energy sounds as small energy does. @ 0x00141D24, 0x00141E80 and 0x0014DD78
const StringId* sound_of_taking(DropKind kind) {
    static const StringId kEnergy("generic/lifeget.wav"), kAeion("generic/energyget.wav"), kAmmo("generic/obtencion.wav");
    switch (kind) {
        case DropKind::kLife:
        case DropKind::kBigLife: return &kEnergy;
        case DropKind::kAeion:
        case DropKind::kBigAeion: return &kAeion;
        case DropKind::kMissile:
        case DropKind::kSuperMissile:
        case DropKind::kPowerBomb: return &kAmmo;
        default: return nullptr;
    }
}

}  // namespace

// FIX (A): the original asks for her life without looking whether she has that part.
void FlyingDrops::step_one(FlyingDrop& its, float delta) {
    const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
    const float size = canonical(its.m_size + canonical(delta * 10.0f));
    its.set_size(crt::ge_or_nan(size, 1.0f) ? 1.0f : size);
    if (m_grow_old) its.m_age = canonical(its.m_age + delta);
    if (numbers.max_time_alive > 0 && its.m_age > numbers.max_time_alive) return its.go();
    if (numbers.time_to_start_blinking > 0 && its.m_age > numbers.time_to_start_blinking)
        its.show(crt::to_s32(canonical(canonical(its.m_age - numbers.time_to_start_blinking) / numbers.blink_period)) % 2 == 1);
    CEntity* const player = game_entities().m_player.get();
    const auto* const life = player ? static_cast<const CLifeComponent*>(player->way(Way::kLife)) : nullptr;
    if (!life || life->is_dead()) return;
    const CGunComponent* const gun = gun_of(*player);

    const Vector3 from = its.m_at, middle = player->place.place();
    Vector3 to{canonical(middle.x + its.m_aims_at.x), canonical(middle.y + its.m_aims_at.y), canonical(middle.z + its.m_aims_at.z)};
    float far = squared(minus(to, from));
    if (far < 40000.0f && !is_near_zero(its.m_aims_at)) to = middle, far = squared(minus(to, from));
    const float reach = !m_attracts ? 160000.0f : its.m_taken_at_once ? 0x1.e43e92p+63f : canonical(m_attraction_radius * m_attraction_radius);
    const Vector3 whole = minus(to, from);
    const float share = canonical(1.0f / canonical(canonical(std::sqrt(squared(whole))) + 0x1.a36e2ep-14f));
    const Vector3 way{canonical(whole.x * share), canonical(whole.y * share), canonical(whole.z * share)};
    const float far_at_most = within(far, 16000000.0f);
    if (far_at_most < 2500.0f && !its.m_fades) {
        take(its, *player, true);
        end_bringing();
        return its.use(false);
    }

    const float longer = canonical(its.m_seconds_out + canonical(canonical(160000.0f - far) * 0x1.0c6f7ap-19f)), longest = canonical(its.m_seconds_out * 1.5f);
    const float seconds = longer <= its.m_seconds_out ? its.m_seconds_out : longer >= longest ? longest : longer;
    const bool goes_on = its.m_flies_out && (its.m_age < numbers.time_to_be_collectible || (!(far <= 20000.0f) && its.m_age < seconds));
    const bool comes = its.m_attracted || (far < reach && !goes_on);
    if (its.m_attracted && its.m_speed < 1000.0f) its.m_speed = 1000.0f;
    if (!comes && (!is_pulled(*player, gun, far) || goes_on)) {
        if (its.m_flies_out) return fly_out_further(its, delta);
        const bool moves = its.m_speed > 0;
        drift(its, delta);
        return moves ? sound_bringing(m_brings, gun ? gun->m_charge : 0) : end_bringing();   // FIX (A): without a gun the original reads through null
    }
    if (its.m_fades) {
        const float left = canonical(its.m_opacity - canonical(delta * CTunableDropComponent::s_tunable.time_to_fade));
        if (!(left > 0)) return its.go();
        return its.set_opacity(left);
    }

    its.m_flies_out = false, its.m_age = 0;
    its.show(true);
    float speed;
    if (comes) {
        its.m_speed = canonical(its.m_speed * 0x1.2d2d2cp+0f);
        const float faster = m_attracts && far >= reach ? m_attraction_acceleration : 3000.0f;
        speed = within(canonical(its.m_speed + canonical(faster * delta)), top_speed(far_at_most));
    } else {
        const float charged = canonical(canonical(gun->m_charge - gun->m_charge_fires_at) / canonical(gun->m_charge_full_at - gun->m_charge_fires_at));
        speed = canonical((charged <= 0 ? 0 : crt::lt_or_nan(charged, 1.0f) ? charged : 1.0f) * top_speed(far_at_most));
    }
    its.put_at(along(from, way, speed, delta));
    pass_walls(its, from);
    static const StringId kBrings("actors/samus/ener_bringloop.wav");
    if (!sound_is_heard(m_brings)) m_brings = begin_sound({.file = kBrings, .volume = 0.1f, .repeats = true});
    sound_bringing(m_brings, comes ? 0.2f : canonical(gun->m_charge - gun->m_charge_fires_at));
    its.m_speed = speed, its.m_way = way;
}

// @ 0x0014DBCC
void FlyingDrops::end_bringing() {
    if (sound_is_heard(m_brings)) stop_sound(m_brings), m_brings = 0;
}

void FlyingDrops::step(float delta) {
    if (m_effects_left < 3) ++m_effects_left;
    if (!m_keeps_to_slow_motion) delta = canonical(delta / game_speed());
    for (FlyingDrop& each : m_drops)
        if (each.m_used) step_one(each, delta);
}

// Around a single one the box is inside out, as the original's is: least and most are changed over.
bool FlyingDrops::find_bounds(Bounds3& box) const {
    constexpr float kAround = 100.0f;
    bool any = false;
    const auto less = [](float& least, float than) { if (!(least < than)) least = than; };
    const auto more = [](float& most, float than) { if (!(most > than)) most = than; };
    for (const FlyingDrop& each : m_drops) {
        if (!each.m_used) continue;
        const Vector3 high{canonical(each.m_at.x + kAround), canonical(each.m_at.y + kAround), each.m_at.z}, low{canonical(each.m_at.x - kAround), canonical(each.m_at.y - kAround), each.m_at.z};
        if (!any) {
            any = true, box = {high, low};
            continue;
        }
        for (const Vector3& corner : {high, low}) {
            less(box.least.x, corner.x), less(box.least.y, corner.y), less(box.least.z, corner.z);
            more(box.most.x, corner.x), more(box.most.y, corner.y), more(box.most.z, corner.z);
        }
    }
    return any;
}

void FlyingDrops::take(FlyingDrop& its, CEntity& player, bool is_heard) {
    static const StringId kTaken("system/fx/generic/onpick.bcptl");
    give(player, its);
    if (const StringId* const sound = sound_of_taking(its.m_kind); is_heard && sound && !sound_is_heard(m_taken)) m_taken = begin_sound({.file = *sound});
    if (m_effects_left > 0) {                        // 0x0016888C
        --m_effects_left;
        shared_effects().fire(kTaken, its.m_at, {0, 0, 0}, player.drift_factor, {1, 1, 1});
    }
    its.leave_group();
}

void FlyingDrops::take_all(bool are_heard) {
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    for (FlyingDrop& each : m_drops)
        if (each.m_used) take(each, *player, are_heard), each.use(false);
    end_bringing();
}

}  // namespace msr::game
