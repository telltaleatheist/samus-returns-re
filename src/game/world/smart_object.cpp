#include "game/world/smart_object.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/surroundings.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/usable_component.h"

namespace msr::game {

constinit CClass CSmartObjectComponent::s_class = a_class<CSmartObjectComponent, CComponent>("CSmartObjectComponent");
constinit CClass CWeightActivatedPlatformSmartObjectComponent::s_class =
    a_class<CWeightActivatedPlatformSmartObjectComponent, CSmartObjectComponent>("CWeightActivatedPlatformSmartObjectComponent");

void CSmartObjectComponent::declare(Declare<CSmartObjectComponent>& d) {
    using C = CSmartObjectComponent;
    d.field<&C::m_interpolation_time>("m_fInterpolationTime", 1.0f);
    d.told<&C::set_use_state>("SetUseState", "s");
    d.told<&C::start_use>("OnStartUse", "s");
    d.told<&C::accepted>("OnUseAccepted", "");
    d.told<&C::declined>("OnUseDeclined", "");
    d.told<&C::continued>("OnUseContinued", "");
    d.told<&C::refresh_usable>("RefreshUsableEntity", "");
}

void CWeightActivatedPlatformSmartObjectComponent::declare(Declare<CWeightActivatedPlatformSmartObjectComponent>& d) {
    d.field<&CWeightActivatedPlatformSmartObjectComponent::m_dust_effect>("m_sDustFX", "dust");
}

// An empty name leaves what was there.
void CSmartObjectComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    char text[MemoryStream::kText + 1];
    uint8_t on = 0;
    given.read(&on, 1);
    for (String* const each : {&m_script, &m5C, &m48}) {
        given.read_text(text);
        if (*text) each->set(text);
    }
    for (StringId* const each : {&m_usable_name, &m_begin_action, &m_abort_action}) {
        given.read_text(text);
        if (*text) *each = StringId(text);
    }
    const auto name_sides = [](const StringId& action, StringId& left, StringId& right) {
        if (!*action.c_str()) return;
        left = StringId((std::string("left") + action.c_str()).c_str());
        right = StringId((std::string("right") + action.c_str()).c_str());
    };
    name_sides(m_begin_action, m_begin_left, m_begin_right);
    name_sides(m_abort_action, m_abort_left, m_abort_right);
    // A truth value and a number may follow; the original reads them and lets them be.
    enable(on != 0);
}

bool CSmartObjectComponent::find_usable() {
    if (!m_usable && *m_usable_name.c_str()) {
        const ScenarioEntities* const scenario = entity->group ? entity->group : entity->listed_by;
        if (scenario) m_usable = scenario->find(m_usable_name);   // FIX (A): the original reads through null without a level
        if (CUsableComponent* const its = usable()) its->m_belongs_to = EntityHandle(entity);
    }
    return bool(m_usable);
}

CUsableComponent* CSmartObjectComponent::usable() const {
    static const StringId kUsable("USABLE");
    const CEntity* const found = m_usable.get();
    CComponent* const part = found ? found->part(kUsable) : nullptr;
    return part && is_a(*part, &CUsableComponent::s_class) ? static_cast<CUsableComponent*>(part) : nullptr;
}

void CSmartObjectComponent::player_uses_it() {
    if (CUsableComponent* const its = usable()) its->player_uses_it();
}

void CSmartObjectComponent::ride_begins() {
    if (CUsableComponent* const its = is_in_use() ? usable() : nullptr) its->ride_begins();
}

bool CSmartObjectComponent::stood_on(const Collider& which) {
    static const StringId kSmartObject("smartobject");
    if (is_in_use() || !(which.m_name == kSmartObject) || which.m_part != entity->way(Way::kCollision)) return false;
    use(StringId());
    return true;
}

void CSmartObjectComponent::tell_script(CEntity& player, bool usable_too) {
    if (!*m_script.c_str() || !script::find_function(lua::g_state, m_script.c_str())) return;
    script::push_object(lua::g_state, *entity);
    script::push_object(lua::g_state, player);
    if (usable_too) {
        if (CEntity* const usable = m_usable.get()) script::push_object(lua::g_state, *usable);
        else lua_pushnil(lua::g_state);              // FIX (A): the original reads through null
    }
    script::call_pushed(lua::g_state, usable_too ? 3 : 2, m_script.c_str());
}

void CSmartObjectComponent::tell_script_of_all() {
    if (CEntity* const player = game_entities().m_player.get()) tell_script(*player, true);
}

void CSmartObjectComponent::use(const StringId& action) {
    if (action.hash() == 0) return;                  // no text's, not even the empty one's
    CEntity* const player = game_entities().m_player.get();
    if (player) tell_script(*player, false);
    find_usable();
    CEntity* const other = m_usable.get();
    CGrabComponent* const holds = player && other && animation_of(*player) ? grab_of(*player) : nullptr;
    if (!holds) return;
    m_hold.m_seconds = m_interpolation_time;
    m_hold.m_action = action;
    m_hold.m_ends_shots = false;
    holds->ask(m_hold, *other);
}

void CSmartObjectComponent::set_use_state(MemoryStream& given) {
    char text[MemoryStream::kText + 1];
    given.move_to(0);
    given.read_text(text);
    use(StringId(text));
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const movement = player ? dynamic_cast<CPlayerMovement*>(player->way(Way::kPlayerMovement)) : nullptr) movement->m_uses = EntityHandle(entity);   // 0x002DCE28
}

void CSmartObjectComponent::start_use(MemoryStream&) { find_usable(); }

namespace {

using Platform = CWeightActivatedPlatformSmartObjectComponent;

const StringId& press() { static const StringId kName("press"); return kName; }
const StringId& pressed() { static const StringId kName("pressed"); return kName; }
const StringId& release() { static const StringId kName("release"); return kName; }
const StringId& released() { static const StringId kName("released"); return kName; }

// The node that plays the whole body's action, or null.
const CAnimatedNode* whole_body(const CEntity& entity) {
    static const StringId kFullBody("FullBody");
    const CAnimationComponent* const its = animation_of(entity);
    const AnimationTree::Named* const nodes = its && its->m_tree ? its->m_tree->named(kFullBody) : nullptr;
    return nodes && !nodes->nodes.empty() ? nodes->nodes.front() : nullptr;
}

float seconds_left(const CEntity& entity) {          // of that action. @ 0x005B38A4
    const CAnimatedNode* const node = whole_body(entity);
    return node ? (node->m_playing.m28 ? node->m_playing.m28->seconds : 0.0f) - node->m_playing.m10 : 0.0f;
}

bool plays_one_that_repeats(const CEntity& entity) { // @ 0x005E3720
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree && std::ranges::any_of(its->m_tree->m_animated, [](const CAnimatedNode* node) {
        return node->m_runs && node->m_playing.m28 && node->m_playing.m28->m04 == Action::kRepeats;
    });
}

DrawnModel* drawn_model_of(const CEntity& entity) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    return drawn && drawn->model() ? drawn : nullptr;
}

}  // namespace

void Platform::pre_begin_play() {
    CSmartObjectComponent::pre_begin_play();
    m_states.add({kIsStoodOn, &Platform::stood_on_begins, nullptr, &Platform::stood_on_steps});
    m_states.add({kGoesDown, &Platform::down_begins, nullptr, &Platform::down_steps});
    m_states.add({kIsDown, &Platform::is_down_begins, &Platform::rests_end, &Platform::is_down_steps});
    m_states.add({kComesUp, &Platform::up_begins, nullptr, &Platform::up_steps});
    m_states.add({kIsUp, &Platform::is_up_begins, &Platform::rests_end, &Platform::is_up_steps});
    m_states.add({kIsFinished, &Platform::finished_begins, nullptr, nullptr});
}

StringId Platform::finished_name() const { return StringId((std::string("entity_") + entity->name.c_str() + "_finished").c_str()); }

void Platform::begin_play() {
    CSmartObjectComponent::begin_play();
    find_usable();
    bool is_finished = false;
    if (g_game) {
        player_is_reset(g_game->m_board);
        g_game->m_board.get(section_of_level(), finished_name(), &is_finished);
    }
    const CUsableComponent* const its = usable();
    if (is_finished) ask(kIsFinished);
    else if (its && !its->may_be_used()) ask(kIsDown);
    if (state() == kNone) ask(kIsUp);
    if (its && !its->was_found()) show_glow(0, true), show_dust(false, true);
    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->follow(false);
}

void Platform::player_is_reset(Blackboard& kept) {
    bool is_finished = false;
    if (!kept.get(section_of_level(), finished_name(), &is_finished)) kept.set(section_of_level(), finished_name(), false);
}

void Platform::finish() {
    ask(kIsFinished);
    if (g_game) g_game->m_board.set(section_of_level(), finished_name(), true);
}

void Platform::usable_was_found() {
    if (state() == kIsDown) return;
    show_glow(1, false);
    show_dust(true, false);
}

// Once the usable entity is there, all is up to its usable part.
void Platform::use(const StringId& action) {
    if (!m_usable) CSmartObjectComponent::use(action);
    if (const CUsableComponent* const its = usable(); its && its->may_be_used()) ask(kIsStoodOn);
}

void Platform::start_use(MemoryStream& given) {
    CSmartObjectComponent::start_use(given);
    char text[MemoryStream::kText + 1] = "";
    if (given.has_more()) given.read_text(text);
    CEntity* const player = game_entities().m_player.get();
    CUsableComponent* const its = usable();
    if (!player || !its) return;
    its->leave(player, String(text));
    ask(kIsDown);
}

void Platform::player_is_ready() {
    CEntity* const player = game_entities().m_player.get();
    if (CUsableComponent* const its = usable(); player && its) its->use(player);
}

// The middle of the player's collider would be on top of it, less than 50 off, and the player's place above it or not far beside. FIX (A): without a collider of either the original reads through null.
bool Platform::is_under_player() const {
    static const StringId kSmartObject("smartobject");
    const CEntity* const player = game_entities().m_player.get();
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const own = player && colliders ? colliders->find_kind(kSmartObject) : nullptr;
    if (!own) return false;
    if (own->m_bounds_are_old) own->find_bounds();
    float half_width = 0, half_height = 0;
    if (auto* const movement = dynamic_cast<CCharacterMovement*>(player->way(Way::kMovement))) {
        const Collider* const theirs = movement->collider();
        if (!theirs || !theirs->m_shape) return false;
        const Bounds3 box = theirs->m_shape->box(theirs->m_shape->m_place);
        half_width = crt::canonical((box.most.x - box.least.x) * 0.5f), half_height = crt::canonical((box.most.y - box.least.y) * 0.5f);
    }
    const Bounds2& on = own->m_bounds;
    const float x = player->place.place().x, y = player->place.place().y;
    if (x < on.least.x - half_width * 0.9f || x > on.most.x + half_width * 0.9f) return false;
    return std::fabs(y - ((on.least.y + on.most.y) * 0.5f + half_height + (on.most.y - on.least.y) * 0.5f)) < 50;
}

void Platform::show_dust(bool on, bool always) {
    const CUsableComponent* const its = usable();
    if (!m_usable || !(always || (its && its->was_found()))) return;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    HeldEffect* const dust = effects ? effects->effect(m_dust_effect) : nullptr;
    if (!dust) return;                               // FIX (A): the original goes on with null
    if (ParticleSystem* const its = dust->m_object.particles()) its->set_emits(on);
    if (on) dust->set_on(true);
    else dust->m_object.end_after_last();
}

void Platform::show_glow(float share, bool always) {
    const CUsableComponent* const its = usable();
    if (!m_usable || !((its && its->was_found()) || always || (share - 0.001f <= 0 && 0 <= share + 0.001f))) return;
    DrawnModel* const drawn = drawn_model_of(*entity);
    if (!drawn || uint32_t(m_glow_material) >= drawn->model()->m_materials.size()) return;
    const float* const now = drawn->model()->m_materials[m_glow_material].m_mix[0];
    drawn->set_mix_color(m_glow_material, 0, {now[0], now[1], now[2], !crt::gt_or_nan(share, 0) ? 0.0f : std::bit_cast<int32_t>(share) < std::bit_cast<int32_t>(1.0f) ? share : 1.0f});
}

void Platform::show_color(const float (&color)[4]) {
    if (DrawnModel* const drawn = drawn_model_of(*entity)) drawn->set_mix_color(m_color_material, 1, color);
}

void Platform::rest_colliders() {
    auto* const its = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!its) return;
    its->follow(false);
    its->place_all(true);
}

void Platform::rests_end() {
    if (auto* const its = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) its->follow(true);
}

float Platform::share_of_action() const {
    const CAnimatedNode* const node = whole_body(*entity);
    return node && node->m_playing.m28 ? crt::canonical(float(node->m_playing.m14) / float(int32_t(node->m_playing.m28->frames))) : 0.0f;
}

void Platform::stood_on_begins() {
    if (crt::gt_or_nan(m_wait, 0)) m_stood_for = 0;
    else ask(kGoesDown);
}

void Platform::stood_on_steps(float delta) {
    if (!is_under_player()) return ask(kComesUp);
    m_stood_for = crt::canonical(m_stood_for + delta);
    if (m_stood_for >= m_wait) ask(kGoesDown);
}

void Platform::down_begins() {
    if (plays_action(*entity, press().c_str()) || plays_action(*entity, pressed().c_str())) return;
    start_action(*entity, press().c_str(), plays_action(*entity, release().c_str()) ? 0x14 : 0);
    show_dust(false, false);
}

// Once it is down, Samus is taken as soon as she stands still.
void Platform::down_steps(float) {
    if (!is_under_player()) return ask(kComesUp);
    if (plays_action(*entity, pressed().c_str())) {
        const CEntity* const player = game_entities().m_player.get();
        const auto* const samus = player ? dynamic_cast<const CMovementComponent*>(player->way(Way::kSamusMovement)) : nullptr;
        const bool stands_still = !samus || (samus->real_speed.x - 0.001f <= 0 && samus->real_speed.x + 0.001f >= 0);
        if (stands_still && take_player()) ask(kIsDown);
        return;
    }
    if (!plays_action(*entity, press().c_str())) return;
    const float share = share_of_action();
    float color[4];
    mix(m_color_up, m_color_down, share * share, color);
    show_color(color);
    show_glow(1 - share, false);
}

bool Platform::take_player() {
    CEntity* player = game_entities().m_player.get();
    const bool is_ball = game_entities().m_second_player.get() == player;
    if (is_ball) ask_for_samus(*g_game, true, false, StandsUp::kUpright, StringId(), false);
    if (!player) return false;                       // FIX (A): the original reads through null
    CUsableComponent* const its = usable();
    if (!is_ball && its && plays_one_that_repeats(*player)) {
        its->prepare_use(*player);
        return true;
    }
    auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput));
    if (input && !input->is_input_ignored()) input->ignore_all_for(crt::canonical(seconds_left(*player) + 0.1f), false);
    return false;
}

void Platform::is_down_begins() {
    start_action(*entity, pressed().c_str(), 0x402);
    show_color(m_color_down);
    show_glow(0, false);
    rest_colliders();
}

void Platform::is_down_steps(float) {
    if (const CUsableComponent* const its = usable(); its && its->may_be_used() && !is_under_player()) ask(kComesUp);
}

void Platform::up_begins() {
    if (!plays_action(*entity, release().c_str()) && !plays_action(*entity, released().c_str())) start_action(*entity, release().c_str(), plays_action(*entity, press().c_str()) ? 0x14 : 0);
    show_dust(true, false);
    m_stood_for = 0;
}

void Platform::up_steps(float delta) {
    if (is_under_player()) {
        const bool waits = crt::gt_or_nan(m_wait, 0);
        if (waits) m_stood_for = crt::canonical(m_stood_for + delta);
        if (!waits || m_stood_for >= m_wait) ask(kGoesDown);
        return;
    }
    m_stood_for = 0;
    if (plays_action(*entity, release().c_str())) {
        const float share = share_of_action();
        float color[4];
        mix(m_color_down, m_color_up, share * share, color);
        show_color(color);
        show_glow(share, false);
    } else if (plays_action(*entity, released().c_str())) {
        ask(kIsUp);
    }
}
void Platform::is_up_begins() {
    start_action(*entity, released().c_str(), 0x401);
    show_glow(1, false);
    show_dust(true, false);
    rest_colliders();
}

void Platform::is_up_steps(float) {
    if (const CUsableComponent* const its = usable(); its && !its->may_be_used()) ask(kIsDown);
}

void Platform::finished_begins() {
    start_action(*entity, pressed().c_str(), 2);
    show_glow(0, false);
    show_dust(false, false);
}

}  // namespace msr::game
