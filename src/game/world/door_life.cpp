#include "game/world/door_life.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/world_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CDoorLifeComponent::s_class = a_class<CDoorLifeComponent, CItemLifeComponent>("CDoorLifeComponent");

namespace {

const StringId& fire_when_open() { static const StringId kFile("props/doorchargecharge/doorfire_opened.wav"); return kFile; }
const StringId& fire_when_shut() { static const StringId kFile("props/doorchargecharge/doorfire_closed.wav"); return kFile; }

const StringId& glowing_material() { static const StringId kName("MP_FlowAdditiveAlphaClipMtl00_01"); return kName; }   // the word at 0x00708934

using Colors = CDoorLifeComponent::Colors;
// 0x00635844 makes them.
constexpr Colors kUsual{{{1, 0.9f, 0, 1}, {1, 1, 0.5f, 0}, {1, 0.5f, 0, 1}}};             // 0x00790B90
constexpr Colors kLocked{{{0, 0, 0, 1}, {0.8f, 0.06f, 0.07f, 1}, {0.5f, 0, 0, 1}}};       // 0x00790BC0
constexpr Colors kFlash{{{0.5f, 0, 0, 1}, {1, 0, 0, 0}, {0.5f, 0, 0, 1}}};                // 0x00790BF0
constexpr Colors kWhite{{{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}}};

constexpr const char *kOpen = "open", *kOpened = "opened", *kClose = "close", *kClosed = "closed", *kOpenBroken = "openBroken";

// As the original compares: a number within `slack` of another.
bool is_near(float number, float other, float slack) { return canonical(number - slack) <= other && other <= canonical(number + slack); }

// Its class may leave it to the doors' own number how much Phase Drift slows it.
void slow_as_doors(CEntity& entity) {
    if (entity.actor_class && entity.actor_class->mE8 < 0) entity.drift_factor = CTunableDoorLifeComponent::s_tunable.phase_displacement_factor_override;
}

}  // namespace

CDoorLifeComponent::CDoorLifeComponent() : m_flash(kLocked), m_colors(kUsual) {}

DrawnModel* CDoorLifeComponent::model() const {
    const auto* const its = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    return its && its->m_held ? its->m_held->m_object.m_item : nullptr;
}

void CDoorLifeComponent::show_colors(const Colors& colors) const {
    if (DrawnModel* const its = model())
        for (uint32_t which = 0; which < 3; ++which) its->set_mix_color(glowing_material(), which, colors.of[which]);
}

void CDoorLifeComponent::change_colors(const Colors& colors, float seconds) const {
    if (DrawnModel* const its = model())
        for (uint32_t which = 0; which < 3; ++which) its->change_mix_color(glowing_material(), which, colors.of[which], seconds);
}

bool CDoorLifeComponent::wants_charge() const { return (m_opens_from_left | m_opens_from_right) & kChargeBeam; }

// The first color's alpha is the light, and the first two are the brighter the more there is. The farther the light has to go the longer it takes, by the square.
void CDoorLifeComponent::light_up(float light, float speed) {
    constexpr float kLeast = 0.75f, kSoon = 0.001f;
    if (m_state == State::kLocked && light != 0 && speed == 0) return;
    float now[4] = {1, 1, 1, 1};
    const DrawnModel* const its = model();
    if (!its) return;                                // FIX (A): the original reads through null
    its->mix_color(glowing_material(), 0, now);
    const float way = canonical(std::fabs(canonical(light - now[3])) * speed), seconds = canonical(way * way);
    const float more = canonical(canonical(std::clamp(light, 0.5f, 1.0f) - 0.5f) * 2.0f);
    const float bright = more < 1 ? canonical(canonical(canonical(1.0f - more) * kLeast) + more) : 1.0f;
    Colors colors = m_colors;
    for (float& each : colors.of[0]) each = canonical(each * bright);
    for (float& each : colors.of[1]) each = canonical(each * bright);
    colors.of[0][3] = std::clamp(light, 0.0f, 1.0f);
    seconds > 0 ? change_colors(colors, seconds) : show_colors(colors);
    if (!(seconds > 0) && !(speed > 0)) return;
    m_light = light;
    if (light > 0) m_light_waits = seconds > 0 ? seconds : kSoon;
}

// Once the light has come to where it was told to, and the door is shut, it goes back to how it rests. The seconds that it waits aren't counted: the original
// puts the step's own there, below 0, and so looks at the very next step.
void CDoorLifeComponent::step_light(float delta) {
    constexpr float kSlack = 0.001f, kLater = 0.2f;
    if (!(m_light_waits > 0)) return;
    m_light_waits = canonical(-delta);
    if (!(m_light_waits < 0)) return;
    const DrawnModel* const its = model();
    if (!its) return;                                // FIX (A): the original reads through null
    float now[4] = {1, 1, 1, 1};
    its->mix_color(glowing_material(), 0, now);
    const float apart = canonical(now[3] - m_light);
    if (canonical(apart - kSlack) > 0 || canonical(apart + kSlack) < 0 || !plays_action(*entity, kClosed)) {
        m_light_waits = kLater;
        return;
    }
    light_up(m_state == State::kLocked ? 1.0f : resting_light(), m_light_speed);
    m_light_waits = 0;
}

// Red and dark in turns, a step each, and dark at the end.
void CDoorLifeComponent::step_flash(float delta) {
    const bool is_dark = is_near(m_flash.of[0][0], kLocked.of[0][0], 0.001f);
    if (m_flash_left <= 0 && is_dark) return;
    m_flash_left = canonical(m_flash_left - delta);
    if (!model()) return;
    m_flash = is_dark ? kFlash : kLocked;
    change_colors(m_flash, delta);
    m_colors = m_flash;
}

// @ 0x0032D404
void CDoorLifeComponent::declare(Declare<CDoorLifeComponent>& d) {
    using C = CDoorLifeComponent;
    d.field<&C::m_least_open>("m_fMinTimeOpened", 3.0f);
    d.field<&C::m_closes_beyond>("m_fMaxDistanceOpened", 400.0f);
    d.told<&C::set_interaction_params>("SetInteractionParams", "ssss");
    d.function<&C::close>("CloseDoor");
    d.function<&C::lock_at_once>("LockDoor");
    d.function<&C::can_be_closed_safely>("CanBeClosedSafely");
}

// "ffbsii". The last two say on which side it is hot; the door's actions switch the haze on and off.
void CDoorLifeComponent::set_scenario_params(MemoryStream& given) {
    constexpr float kNearest = 200.0f;               // at 0x006C573C
    CItemLifeComponent::set_scenario_params(given);
    if (!given.has_more()) return;
    float least = -1.0f, beyond = -1.0f;
    char shield[MemoryStream::kText + 1];
    given.read(&least, sizeof least), given.read(&beyond, sizeof beyond), given.read(&m_overcharged, 1);
    given.read_text(shield);
    given.read(&m_left_glow, sizeof m_left_glow), given.read(&m_right_glow, sizeof m_right_glow);
    if (0 <= least) m_least_open = least;
    if (0 <= beyond) m_closes_beyond = beyond < kNearest ? kNearest : beyond;
    if (m_overcharged)
        for (const char* const its : {"actors/props/door/fx/door_open_overcharge.bcptl", "actors/props/door/fx/door_open_overcharge_activ.bcptl"}) shared_effects().make_ahead(StringId(its), 1, false);
    m_shield = EntityHandle(shield[0] ? game_entities().find(StringId(shield), EntityLists::kAsScripts) : nullptr);
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects || (m_left_glow == 0 && m_right_glow == 0)) return;
    static const StringId kShut("areafx"), kOpened("areaopenfx");
    const Vector3 mirrored{-1, 1, 1};
    HeldEffect* const shut = effects->hold(kShut, StringId("actors/props/door/fx/doorchargecharge_heatfx.bcptl"), entity->place.place());
    if (shut && m_left_glow == 0) shut->m_object.set_scale(mirrored);
    HeldEffect* const opened = effects->hold(kOpened, StringId("actors/props/door/fx/doorchargecharge_heatopenfx.bcptl"), entity->place.place());
    if (opened && m_left_glow != 0) opened->m_object.set_scale(mirrored);
}

// What opens it from the left and from the right, and once a charged shot has opened it.
void CDoorLifeComponent::set_interaction_params(MemoryStream& given) {
    for (uint32_t* const kinds : {&m_opens_from_left, &m_opens_from_right, &m_later_from_left, &m_later_from_right}) {
        char names[MemoryStream::kText + 1];
        given.read_text(names);
        *kinds = damage_sources_of(names);
        m_open_to |= *kinds;
    }
}

void CDoorLifeComponent::pre_begin_play() {
    CItemLifeComponent::pre_begin_play();
    m_was_opened = StringId((std::string("entity_") + entity->name.c_str() + "_open").c_str());
    m_was_broken = StringId((std::string("entity_") + entity->name.c_str() + "_dead").c_str());
    m_colors = kUsual;
    want(State::kClosed);
    light_up(resting_light(), 0);
}

void CDoorLifeComponent::begin_play() {
    static const StringId kDoor("door");
    CItemLifeComponent::begin_play();
    if (g_game) player_is_reset(g_game->m_board);
    if (m_state == State::kClosed) burns_shut();
    const Vector3& at = entity->place.place();
    m_middle = {canonical(at.x), canonical(at.y + 150.0f), canonical(at.z)};
    m_size = {0, 0};
    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision)))
        if (Collider* const its = colliders->find(kDoor)) {
            if (its->m_bounds_are_old) its->find_bounds();
            m_size = {canonical(its->m_bounds.most.x - its->m_bounds.least.x), canonical(its->m_bounds.most.y - its->m_bounds.least.y)};
        }
    slow_as_doors(*entity);
}

void CDoorLifeComponent::renew() {
    CItemLifeComponent::renew();
    m_unlocks_in = -1.0f;
    slow_as_doors(*entity);
}

void CDoorLifeComponent::entered(ScenarioEntities&) {
    if (plays_action(*entity, kClose)) start_action_at_end(*entity, kClosed);
}

void CDoorLifeComponent::left(ScenarioEntities&) {
    if (m_overcharged || plays_action(*entity, kClosed) || plays_action(*entity, kClose)) return;
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    const Vector3& at = player->place.place();
    const float x = canonical(m_middle.x - at.x), y = canonical(m_middle.y - at.y);
    if (!(m_closes_beyond <= canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)))))) return;
    start_action(*entity, kClose);
    want(State::kClosed);
}

void CDoorLifeComponent::forget_charge() {
    if (m_opens_from_left & kChargeBeam) m_opens_from_left = m_later_from_left, m_later_from_left = 0;
    if (m_opens_from_right & kChargeBeam) m_opens_from_right = m_later_from_right, m_later_from_right = 0;
}

void CDoorLifeComponent::player_is_reset(Blackboard& kept) {
    bool was_opened = false;
    if (!kept.get(section_of_level(), m_was_opened, &was_opened) || !was_opened) return;
    forget_charge();
    if (!m_overcharged) return light_up(resting_light(), 0);
    start_action(*entity, kOpened);
    want(State::kOpen);
    light_up(0, 0);
}

void CDoorLifeComponent::step(float delta) {
    CItemLifeComponent::step(delta);
    m_steps_state = true;                                    // @ 0x006A6EB0
    for (int times = 0; times < 10 && m_state != State::kNone; ++times) {
        if (m_state == State::kOpen) open_step(delta);
        if (m_state == State::kLocked) locked_step(delta);
        if (m_wanted == State::kNone) break;
        change();
    }
    m_steps_state = false;
    step_light(delta);
    step_flash(delta);
}

void CDoorLifeComponent::want(State state) {
    m_wanted = state;
    if (!m_steps_state) change();
}

void CDoorLifeComponent::burns_shut() const {
    if (has_fire()) sound_of(*entity, fire_when_shut(), {.volume = 1, .near = 300, .far = 1000, .pitch = 1, .loops = true});
}

void CDoorLifeComponent::change() {
    if (m_wanted != State::kNone && m_wanted != m_state) {
        if (m_state != State::kNone) end_sound_of(*entity, m_state == State::kOpen ? fire_when_open() : fire_when_shut(), 0.5f);   // @ 0x0032C3EC, 0x0032C204
        if (m_state == State::kLocked) {                      // @ 0x0032C270
            m_is_red = m_pales = false;
            show_colors(kUsual);
            light_up(resting_light(), m_light_speed);
            m_flash = kLocked, m_flash_left = 0;
            m_unlocks_in = -1.0f;
            m_colors = kUsual;
        }
        m_state = m_wanted;
        m_state == State::kOpen ? open_starts() : m_state == State::kLocked ? locked_starts() : closed_starts();
    }
    m_wanted = State::kNone;
}

void CDoorLifeComponent::open_starts() {
    if (plays_action(*entity, kOpen) || plays_action(*entity, kOpened)) return;
    m_open_for = 0;
    // One that is closing opens from as far as it is.
    start_action(*entity, m_overcharged ? kOpenBroken : kOpen, plays_action(*entity, kClose) ? kKeepsPlace | kMirrors : 0);
    if (has_fire()) sound_of(*entity, fire_when_open(), {.volume = 1, .near = 500, .far = 1400, .pitch = 1.4f, .loops = true});
    const bool for_charge = wants_charge();
    if (g_game) g_game->m_board.set(section_of_level(), m_was_opened, true);
    if (g_game && for_charge) g_game->m_board.set(section_of_level(), m_was_broken, true);
    if (g_minimap) g_minimap->door_opens(m_middle, for_charge, m_overcharged);
    forget_charge();
}

void CDoorLifeComponent::closed_starts() {
    if (plays_action(*entity, kClose) || plays_action(*entity, kClosed)) return;
    start_action(*entity, kClose);
    burns_shut();
}

void CDoorLifeComponent::locked_starts() {
    m_locks_after_her = m_is_red = false;
    m_unlocks_in = -1.0f;
    if (!plays_action(*entity, kClose) && !plays_action(*entity, kClosed)) {
        start_action(*entity, kClose);
        burns_shut();
        if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->follow_action();
    }
    if (cutscene_is_playing()) return;               // then its step does it, at once
    m_is_red = true;
    change_colors(kLocked, 0.15f);
    m_colors = kLocked;
}

void CDoorLifeComponent::locked_step(float delta) {
    constexpr float kPales = 0x1.83127p-2f;              // 0.378
    if (!m_is_red) {
        m_is_red = true;
        show_colors(kLocked);
        m_colors = kLocked;
    }
    if (!(m_unlocks_in > 0)) return;
    m_unlocks_in = canonical(m_unlocks_in - delta);
    if (m_unlocks_in <= 0) return want(State::kClosed);
    if (m_unlocks_in > kPales || m_pales || !model()) return;
    change_colors(kUsual, kPales);
    m_pales = true;
}

bool CDoorLifeComponent::measure(Vector2& apart, Vector2& within) const {
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return false;
    const Vector3& at = player->place.place();
    apart = {std::fabs(canonical(m_middle.x - at.x)), std::fabs(canonical(m_middle.y - at.y))};
    within = {canonical(m_size.x * 0.5f), canonical(m_size.y * 0.5f)};
    if (auto* const moves = dynamic_cast<CCharacterMovement*>(player->way(Way::kMovement)))
        if (Collider* const hers = moves->collider()) {
            if (hers->m_bounds_are_old) hers->find_bounds();
            const Bounds2& box = hers->m_bounds;
            within.x = canonical(canonical(1.0f + canonical(canonical(box.most.x - box.least.x) * 0.5f)) + within.x);
            within.y = canonical(canonical(1.0f + canonical(canonical(box.most.y - box.least.y) * 0.5f)) + within.y);
        }
    return true;
}

void CDoorLifeComponent::open_step(float delta) {
    constexpr float kLightStays = 0.3f;
    if (m_overcharged) {
        if (!m_was_seen_open) {
            m_was_seen_open = plays_action(*entity, kOpened);
            return;
        }
        const bool was_lit = m_open_for < kLightStays;
        m_open_for = canonical(m_open_for + delta);
        if (was_lit && m_open_for >= kLightStays) light_up(0, m_light_speed);
        return;
    }
    m_open_for = canonical(m_open_for + delta);
    Vector2 apart, within;
    if (!measure(apart, within)) return;
    if (m_locks_after_her) {
        if (apart.x > within.x || apart.y > within.y) want(State::kLocked);
        return;
    }
    if (m_open_for < m_least_open) return;
    if (apart.x < std::max(m_closes_beyond, within.x) && apart.y < std::max(m_closes_beyond, within.y)) return;
    want(State::kClosed);
}

bool CDoorLifeComponent::can_be_closed_safely() {
    Vector2 apart, within;
    return measure(apart, within) && (apart.x > within.x || apart.y > within.y);
}

bool CDoorLifeComponent::close() {
    if (m_state != State::kClosed) want(State::kClosed);
    return true;
}

bool CDoorLifeComponent::lock(bool at_once) {
    if (m_state == State::kLocked) {
        if (m_unlocks_in > 0) m_unlocks_in = -1.0f, m_is_red = false;
        return false;
    }
    if (m_state == State::kOpen && !at_once && !can_be_closed_safely()) m_locks_after_her = true;
    else if (m_state != State::kNone) want(State::kLocked);
    return true;
}

bool CDoorLifeComponent::lock_at_once() { return lock(true), true; }

bool CDoorLifeComponent::unlock() {
    m_locks_after_her = false;
    if (m_state != State::kLocked) return false;
    m_unlocks_in = 0.6f;
    if (model()) change_colors(kWhite, 0x1.ae147cp-3f), m_colors = kUsual;   // 0.21
    return true;
}

// Left out: the byte at the game object's +0xC61, with which nothing opens.
HitResult CDoorLifeComponent::hit(Hit& hit) {
    if (m_cannot_be_hurt || m_not_hurt_for > 0 || !enabled()) return HitResult::kNothing;
    const CEntity* const shield = m_shield.get();
    const bool is_covered = shield && !(0 <= shield->seconds_left && !(hit.m_kinds & kPowerBomb));   // one that is going has seconds left
    if (!is_covered && is_open_to(hit)) return breaks(hit) ? HitResult::kHurt : HitResult::kOpens;
    withstood(hit);
    HitResult answer = HitResult::kNoHarm;
    if (hit.m_contact.m_says & Contact::kToward) {
        const float toward = canonical(hit.m_contact.m_toward.x);
        if ((toward > 0 && hit.m_kinds & m_later_from_left) || (toward < 0 && hit.m_kinds & m_later_from_right)) {
            static const StringId kFails("props/doorchargecharge/door_fail.wav"), kLimit("DOOR_FAIL");
            light_up(0.5f, m_light_speed);
            begin_sound_at({.file = kFails, .limited_as = kLimit, .volume = 0.5f, .pitch = 1.4f}, m_middle, 500, 2000);
            answer = HitResult::kOpensLater;
        }
        if (m_state == State::kLocked) {
            if (model()) m_flash = kFlash, show_colors(kFlash);
            m_flash_left = 0.6f;
        }
    }
    return answer;
}

bool CDoorLifeComponent::is_open_to(const Hit& hit) const {
    static const StringId kPowerBombs("powerbomb"), kMeleeCharge("ITEM_WEAPON_CHARGE_BEAM");
    if (m_state == State::kLocked || !CItemLifeComponent::is_open_to(hit)) return false;
    const bool has_normal = hit.m_contact.m_says & Contact::kNormal;
    const Vector3& normal = hit.m_contact.m_normal;
    if (has_normal && (is_near(canonical(normal.y), 1.0f, 0.001f) || is_near(canonical(normal.y), -1.0f, 0.001f))) return false;
    if (!has_normal && !hit.m_by) return false;              // FIX (A): the original reads through null
    // -1 is its left side, 1 its right one. Without a normal it is how far whoever hits it is, so that hardly anything fits.
    float side = has_normal ? canonical(normal.x) : canonical(m_middle.x - hit.m_by->place.place().x);
    if (hit.m_by && hit.m_by->actor_class && hit.m_by->actor_class->name == kPowerBombs) {
        const float half = canonical(m_size.x * 0.5f), x = hit.m_by->place.place().x;
        if (x > canonical(m_middle.x + half)) side = 1.0f;
        else if (x < canonical(m_middle.x - half)) side = -1.0f;
        else return false;
    }
    const bool is_left = is_near(side, -1.0f, 0.1f);
    if (!is_left && !is_near(side, 1.0f, 0.1f)) return false;
    if (!(hit.m_kinds & (is_left ? m_opens_from_left : m_opens_from_right))) return false;
    if (!(hit.m_kinds & kMeleeChargeBeam)) return true;
    const CEntity* const player = game_entities().m_player.get();
    const auto* const items = player ? dynamic_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    return !items || items->amount(kMeleeCharge) > 0;
}

// True when a rule that it was given has it go like other things; the original answers 8 where this is false.
bool CDoorLifeComponent::breaks(Hit& hit) {
    if (CItemLifeComponent::breaks(hit)) return true;
    want(State::kOpen);
    light_up(1.0f, m_light_speed);
    return false;
}

}  // namespace msr::game
