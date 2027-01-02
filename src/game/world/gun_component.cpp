#include "game/world/gun_component.h"

#include <algorithm>
#include <bit>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/menus/panels_lock.h"
#include "game/menus/widget_call.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/energy_wave.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/script_component.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using Text = char[MemoryStream::kText + 1];

}  // namespace

constinit CClass CGunComponent::s_class = a_class<CGunComponent, CComponent>("CGunComponent");

// @ 0x002AA31C
void CGunComponent::declare(Declare<CGunComponent>& d) {
    using C = CGunComponent;
    d.told<&C::add_primary_gun>("AddPrimaryGun", "sssfssssssii");
    d.told<&C::add_secondary_gun>("AddSecondaryGun", "sssfsss");
    d.told<&C::select_gun>("SelectGun", "sb");
    d.told<&C::set_charge>("SetGunChargeParams", "sss");
    d.told<&C::set_boost>("SetWeaponBoostParams", "sbf");
    d.told<&C::set_billboards>("SetBillBoardGroupParams", "ssiii");
}

CGunComponent::~CGunComponent() {
    if (auto* const heard = entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr) heard->remove(m_hears);
    if (m_hears_items.m_who && g_game) g_game->m_item_listeners.remove(m_hears_items);
}

void CGunComponent::prepare() {
    if (!m_fire) m_fire = dynamic_cast<CFireComponent*>(entity->part(StringId("FIRE")));
    auto* const heard = dynamic_cast<CInputComponent*>(entity->way(Way::kInput));
    if (heard && m_hears.m_part) heard->remove(m_hears);
    if (heard) heard->add(m_hears);
    m_hears.m_part = this;
}

void CGunComponent::pre_begin_play() {
    for (const auto& group : m_groups)
        for (const auto& each : group) each->pre_begin_play();
    for (const auto& each : m_seconds) each->pre_begin_play();
}

// FIX (A): without a game there is no list.
void CGunComponent::begin_play() {
    if (!g_game) return;
    if (m_hears_items.m_who) g_game->m_item_listeners.remove(m_hears_items);
    m_hears_items = {this, [](void* who, const ItemChange& change) { return static_cast<CGunComponent*>(who)->hear_of_item(change), true; }};
    g_game->m_item_listeners.add(m_hears_items);
}

void CGunComponent::hear_of_item(const ItemChange& change) {
    switch (change.item) {
        case "ITEM_WEAPON_ICE_BEAM"_name: select(StringId("IceBeam")); break;
        case "ITEM_WEAPON_PLASMA_BEAM"_name: case "ITEM_WEAPON_SPAZER_BEAM"_name: case "ITEM_WEAPON_WAVE_BEAM"_name: case "ITEM_WEAPON_CHARGE_BEAM"_name:
            if (!m_groups.empty() && !m_groups[0].empty()) select(m_groups[0][0]->m_name);   // FIX (A): the original reads through null
            break;
        default: break;
    }
}

// Left out: what all guns do in each step (their +0x54: the strips behind the shots, which nothing fills, docs/left-out.md),
// and what +0xDC and +0xDF are for.
void CGunComponent::step(float delta) {
    CComponent::step(delta);
    step_waiting_gun();
    const bool was_held = mDA;
    hear_input();
    step_charge(delta);
    if (mA8 > 0) {
        const float left = crt::canonical(mA8 - delta);
        mA8 = left <= 0 ? 0 : left;
    }
    if (CGun* const gun = in_use()) gun->step_in_use();
    sound_charge(delta, was_held);
    if (mAC) mAC = false, shoot(m_uses_first);
    if (std::exchange(m_second_chosen, false)) script::call("guicallbacks.OnPlayerSecondaryGunLoop");
    if (std::exchange(m_second_readied, false) && g_game) tell_second_readied();
}

// The script makes the sounds of it: Samus's has the first two, the ball's the third.
void CGunComponent::tell_second_readied() {
    g_game->m_second_gun_listeners.tell();
    CScriptComponent* const script = script_of(*entity);
    if (!script || g_game->m_first_fade.m_rectangle->m_is_fading) return;
    script->call_own(m_uses_first ? "OnMissileClose" : "OnMissileOpen");
    script->call_own("OnBombWeaponChanged");
}

// The gun that fired until now hears the button, and then the other one may be the one that shoots. While the way to another room is black the gun stays as it
// is. Nothing is heard while the HUD's panels are locked.
void CGunComponent::hear_input() {
    const auto* const stick = dynamic_cast<const PlayerStick*>(entity->way(Way::kInput));
    const auto* const input = dynamic_cast<const CInputComponent*>(stick);
    if (!stick || (input && input->is_input_ignored()) || panels_are_locked()) {
        if (!g_sub_areas || g_sub_areas->crossing() != SubAreas::Crossing::kFaded) use_second(false);   // FIX (A): the original makes the sub-areas
        if (!m_charge_stays && (entity->sleeps || action_has(*entity, "Ignore Input"))) end_charge(false);
        m_charge_given = false;
        return m_hears.m_messages.clear();
    }
    const bool held = mDA;
    bool may_charge = false, readies = false, jumps = false;
    mDA = false;
    for (const PlayerActionMessage& each : m_hears.m_messages) {
        if (each.event == InputEvent::kPressed && each.action == PlayerAction::kSwitchGun) next_gun();
        if (each.event == InputEvent::kPressed && each.action == PlayerAction::kJump) jumps = true;
        if (each.event == InputEvent::kHeld && each.action == PlayerAction::kFire) mDA = true, may_charge = !action_has(*entity, "Cant Charge");
        if (each.event == InputEvent::kHeld && each.action == PlayerAction::kSwitchGunMode) readies = true;
    }
    m_hears.m_messages.clear();
    CGun* const gun = in_use();
    const int answer = !gun || held == mDA ? 0 : mDA ? gun->pressed() : gun->let_go();
    if (gun && held == mDA && jumps) gun->jump_pressed();
    use_second(readies);
    if (answer == 1) shoot(m_uses_first);
    if (!m_charge_stays) hold_charge(may_charge && answer == 0);
}

// Left out: that a creature she is locked on may forbid the kept shot ("Buffer Input Action Forbidden", which no file has).
void CGunComponent::shoot(bool first) {
    static constexpr const char* kBecomesBall = "2mb";   // crouch2mb, fall2mb, spinfall2mb, climb1m2mb and the like. 0x00749E14
    static const StringId kCantFire("Cant Fire"), kBuffer("Buffer Input"), kBufferAction("Buffer Input Action");
    CGun* const gun = first ? static_cast<CGun*>(m_gun) : m_second;
    CAnimationComponent* const its = animation_of(*entity);
    if (!gun || !its || !its->m_tree) return;        // FIX (A): the original reads through null without an animation
    if (const ActionCall::Span* const cant = its->m_tree->tag(kCantFire)) {
        if (its->m_tree->plays(kBecomesBall, false)) return bomb_as_ball(first);
        bool keeps = false;
        String then;
        if (cant->arguments) cant->arguments->get(kBuffer.hash(), &keeps);
        mAC = keeps;
        if (keeps && cant->arguments->get(kBufferAction.hash(), &then) && *then.c_str()) its->play(StringId(then.c_str()), 0.0f, kKeepsSeconds);
        return;
    }
    if (!gun->can_fire()) {
        static const StringId kFails("weapons/fail_weapon.wav");
        const auto* const counted = dynamic_cast<const CSecondaryGun*>(gun);
        const CEntity* const player = game_entities().m_player.get();
        if (counted && player && counted->left() <= 0) sound_of(*player, kFails, {.volume = 0.2f, .near = 500, .far = 5000, .pitch = 1.3f});
        return;
    }
    recoil_as_action_says();
    auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (mB0 != FireKind::kBurst && aim) aim->about_to_fire(*gun);
    if (m_fire) {
        m_fire->ask(gun, !first, how());
        if (mB0 == FireKind::kBurst) {
            m_burst_sounds = true;
            if (CAbilityEnergyWave* const burst = beam_burst_of_player()) burst->pay_for_shot(*gun);
        }
    }
    if (m_charge_stays) end_charge(false);
    m_charge_given = false;
    if (const CGrabComponent* const holds = grab_of(*entity)) holds->shake_by_shot(mB0);
    if (aim) aim->gun_fired();
}

// While she rolls up the ball's gun is asked, and its part "FIRE" keeps the shot until she is the ball.
void CGunComponent::bomb_as_ball(bool first) {
    const CEntity* const ball = game_entities().m_second_player.get();
    auto* const its = ball ? dynamic_cast<CGunComponent*>(ball->way(Way::kGun)) : nullptr;
    if (!its || !its->m_fire || its->m_fire->waits()) return;
    its->shoot(first || !its->m_second || !its->m_second->is_owned());
}

void CGunComponent::recoil_as_action_says() {
    static const StringId kFire("Fire Action"), kShot("Fire Action Shot");
    const CAnimationComponent* const its = animation_of(*entity);
    const AnimationTree* const tree = its ? its->m_tree : nullptr;   // FIX (A): the original reads through null without one
    const ActionCall::Span* says = tree && entity->way(Way::kSamusMovement) ? tree->tag(kShot) : nullptr;
    if (tree && !says) says = tree->tag(kFire);
    if (!says) mA8 = 0x1.eb851ep-4f;                 // 0.12 seconds
    else if (says->arguments) recoil(*says->arguments);
}

bool CGunComponent::is_full() const {
    constexpr float kNear = 0x1.0624dep-10f;         // 0.001
    return mC8 && !crt::gt_or_nan(crt::canonical(m_charge - kNear), m_charge_full_at) && crt::canonical(m_charge + kNear) >= m_charge_full_at;
}

FireKind CGunComponent::how() const { return {.m_kind = mB0, .m_charged = is_full(), .m5 = m_charge_given}; }

void CGunComponent::recoil(NamedValues& says) {
    static const StringId kSeconds("BlendTime"), kKeeps("Maintain Frame");
    StringId name;
    if (!names_action(says, &name)) return;
    float seconds = 0;
    bool keeps = true;
    says.get_number(kSeconds, &seconds);
    says.get(kKeeps.hash(), &keeps);
    animation_of(*entity)->play(name, seconds, keeps ? kAgain | kKeepsSeconds : kAgain);
}

void CGunComponent::fire_nothing() {
    m_charge_given = false;
    if (m_fire && m_fire->waits()) m_fire->ask(nullptr, false, {.m_kind = 1});
    if (m_charge_stays) end_charge(false);
}

void CGunComponent::forget_charge() {
    mC8 = m_charge_stays = m_charge_given = m_charge_shows = false;
    m_charge = 0;
}

void CGunComponent::end_charge(bool fires) {
    if (!m_charge_stays) {
        if (!mC8) return end_charge_sound();
        m_charge_waits = false;
        if (fires && mB0 != FireKind::kBurst && m_charge_fires_at <= m_charge) {
            if (action_has(*entity, "Cant Fire")) m_charge_waits = true;
            else shoot(m_uses_first);
        }
        if (m_charge_waits) return end_charge_sound();
    }
    if (const CGun* const gun = in_use(); gun && (m_charge_stays || m_charge_fires_at <= m_charge)) gun->charge_ends(mB0);
    forget_charge();
    end_charge_sound();
}

// It begins low and quiet, and rises: to half its loudness, from where it falls back to a quarter, and to its own pitch. In the Beam Burst one sound goes on as it is while the
// button is held, and another comes after it, also when the first had no time to begin. One that was cut off begins anew as the charge ends, and fades.
void CGunComponent::sound_charge(float delta, bool was_held) {
    const CGun* const gun = in_use();
    if (!gun) return;                                // FIX (A): the original reads through null
    const bool bursts = mB0 == FireKind::kBurst;
    if (!m_charge_shows && !m_charge_heard) {
        if (bursts && m_burst_sounds && was_held && !mDA) end_burst_sound(gun->m_burst_end_sound);
        return;
    }
    const auto* const heard = look_at_sound(m_charge_heard);
    if (!heard) begin_charge_sound(*gun);
    if (!m_charge_shows) return end_charge_sound();
    if (!heard || bursts) return;
    const float louder = crt::canonical(heard->volume + crt::canonical(delta * 0.4f)), higher = crt::canonical(heard->pitch + crt::canonical(delta * 0.8f));
    if (!m_charge_is_loud && louder > 0.5f) m_charge_is_loud = true;
    set_sound_loudness(m_charge_heard, m_charge_is_loud ? 0.25f : std::max(louder, 0.1f));
    set_sound_pitch(m_charge_heard, std::clamp(higher, 0.1f, 1.0f));
}

void CGunComponent::begin_charge_sound(const CGun& gun) {
    m_burst_sounds = mB0 == FireKind::kBurst;
    if (m_burst_sounds) {
        m_charge_heard = sound_of(*entity, gun.m_burst_sound, {.volume = 1, .near = 800, .far = 5000, .pitch = 1, .loops = true});
        m_burst_end_sound = gun.m_burst_end_sound;
    } else {
        m_charge_heard = sound_of(*entity, gun.m_charge_sound, {.volume = 0.1f, .near = 500, .far = 2000, .pitch = 0.1f, .loops = true});
        m_charge_is_loud = false;
    }
}

void CGunComponent::end_charge_sound() {
    if (const CGun* const gun = in_use()) end_sound_of(*entity, gun->m_burst_sound, 0.25f), end_sound_of(*entity, gun->m_charge_sound, 0.25f);
    if (sound_is_heard(m_charge_heard) && m_burst_sounds) end_burst_sound(m_burst_end_sound);
    m_charge_heard = 0;
}

void CGunComponent::end_burst_sound(const StringId& file) {
    sound_of(*entity, file, {.volume = 0.4f, .near = 500, .far = 3000, .pitch = 1});
    m_burst_sounds = false;
}

void CGunComponent::cutscene_begins() {
    end_charge(false);
    if (mB0 != FireKind::kBurst) return;
    if (const CGun* const gun = in_use()) end_sound_of(*entity, gun->m_burst_sound, 0);
    m_charge_heard = 0;
}

namespace {
// By the kind of FireKind: when a charge can be fired, and when it is full. @ 0x00768A24
struct ChargeTimes {
    float fires_at, full_at;
};
constexpr ChargeTimes times_of(int32_t kind) { return kind == FireKind::kBurst ? ChargeTimes{0, 0} : ChargeTimes{0.5f, 1.2f}; }
}  // namespace

bool CGunComponent::fill_charge(float locked_seconds) {
    if (is_full()) return false;
    const CGun* const gun = in_use();
    if (!gun || !gun->m_charges) return false;
    if (!mC8) {
        m_charge_waits = false;
        m_charge_fires_at = times_of(mB0).fires_at, m_charge_full_at = times_of(mB0).full_at;
        gun->charge_shows(mB0);
        mC8 = m_charge_stays = true;
        m_charge_locked_seconds = locked_seconds;
    }
    m_charge_given = m_charge_shows = true;
    m_charge = m_charge_full_at;
    charge_filled();
    return true;
}

void CGunComponent::hold_charge(bool may) {
    const CGun* const gun = in_use();
    if (!gun || !gun->can_charge(mB0)) return end_charge(true);
    if (const CGrabComponent* const holds = grab_of(*entity); holds && holds->keeps_from_charging()) return end_charge(true);
    if (mC8 == may) return;
    if (!may) return end_charge(true);
    if (entity->way(Way::kSamusMovement) && action_has(*entity, "Spin Jump")) return;
    mC8 = true, m_charge = 0, m_charge_waits = false;
    m_charge_fires_at = times_of(mB0).fires_at, m_charge_full_at = times_of(mB0).full_at;
}

void CGunComponent::step_charge(float delta) {
    if (!mC8) return;
    if (m_charge_waits) return end_charge(true);
    const float before = m_charge;
    m_charge = crt::canonical(m_charge + delta);
    if (m_charge <= 0) m_charge = 0;
    else if (!crt::lt_or_nan(m_charge, m_charge_full_at)) m_charge = m_charge_full_at;
    if (in_use() && (m_charge_fires_at == 0 || m_charge_fires_at > before) && m_charge >= m_charge_fires_at) in_use()->charge_shows(mB0), m_charge_shows = true;
    if (in_use() && m_charge >= m_charge_full_at && m_charge_full_at > before) charge_filled();
}

void CGunComponent::charge_filled() {
    if (const CGun* const gun = in_use()) gun->charge_is_full(mB0);
}

void CGunComponent::fire_charge(bool fires) {
    if (!mC8) return;
    if (fires && m_gun && m_gun->can_fire()) {       // FIX (A): the original reads through null without a gun
        recoil_as_action_says();
        if (m_fire) m_fire->ask(m_gun, false, how());
        if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) aim->gun_fired();
    }
    end_charge(false);
}

void CGunComponent::lower_for_ball() {
    static const StringId kTop("Top");
    if (action_has(*entity, "Hang")) return;
    auto* const its = dynamic_cast<CAnimationComponent*>(entity->way(Way::kAnimation));
    if (auto* const top = its && its->m_tree ? dynamic_cast<CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr) top->m_aims = kAimFront;
    fire_charge(is_full() && !action_has(*entity, "Gun Unpossess Check Cant Fire"));
}

void CGunComponent::add_primary_gun(MemoryStream& given) {
    Text name, type, actor, item, at_muzzle, charged_there, boosted_there, tells, charge, burst = "", burst_end = "";
    float between = 0;
    int32_t group = -1, rank = -1;
    given.read_text(name);
    given.read_text(type);
    given.read_text(actor);
    given.read(&between, sizeof between);
    given.read_text(item);
    given.read_text(at_muzzle);
    given.read_text(charged_there);
    given.read_text(boosted_there);
    given.read_text(tells);
    given.read_text(charge);
    given.read(&group, sizeof group);
    given.read(&rank, sizeof rank);
    float color[4] = {0, 0, 0, 1};
    if (given.has_more()) given.read(color, 3 * sizeof(float));
    if (given.has_more()) given.read_text(burst), given.read_text(burst_end);
    const CClass* const its = class_table().find(StringId(type));
    if (!its || !its->code->create || !its->derives_from(&CPrimaryGun::s_class))
        return log_once(std::string("A gun of Samus's that isn't ported: ") + name);
    if (group < 0) return;                           // FIX (A): the original writes before its list
    std::unique_ptr<CPrimaryGun> gun(static_cast<CPrimaryGun*>(its->code->create()));
    gun->m_name = StringId(name);
    gun->m_actor = StringId(actor);
    gun->m_entity = entity;
    gun->m_between = between;
    gun->m_fired_at = -between;
    gun->m_item = StringId(item);
    gun->m_group = group;
    gun->m_rank = rank;
    gun->m_tells = StringId(tells);
    gun->m_charge_sound = StringId(charge);
    gun->m_burst_sound = StringId(burst);
    gun->m_burst_end_sound = StringId(burst_end);
    gun->take_burst(at_muzzle);
    gun->m_charged_burst = StringId(charged_there);
    gun->m_boosted_burst = StringId(boosted_there);
    gun->m_colors_cannon = true;
    std::ranges::transform(color, gun->m_color, [](float each) { return std::clamp(each, 0.0f, 1.0f); });
    if (m_groups.size() <= static_cast<size_t>(group)) m_groups.resize(group + 1);
    m_groups[group].push_back(std::move(gun));
}

void CGunComponent::add_secondary_gun(MemoryStream& given) {
    Text name, type, actor, item, left_item, at_muzzle, tells;
    float between = 0;
    given.read_text(name);
    given.read_text(type);
    given.read_text(actor);
    given.read(&between, sizeof between);
    given.read_text(item);
    given.read_text(left_item);
    given.read_text(at_muzzle);
    given.read_text(tells);
    const CClass* const its = class_table().find(StringId(type));
    if (!its || !its->code->create || !its->derives_from(&CSecondaryGun::s_class))
        return log_once(std::string("A gun of Samus's that isn't ported: ") + name);
    std::unique_ptr<CSecondaryGun> gun(static_cast<CSecondaryGun*>(its->code->create()));
    gun->m_name = StringId(name);
    gun->m_actor = StringId(actor);
    gun->m_entity = entity;
    gun->m_between = between;
    gun->m_fired_at = -between;
    gun->m_item = StringId(item);
    gun->m_left_item = StringId(left_item);
    gun->take_burst(at_muzzle);
    gun->m_tells = StringId(tells);
    m_seconds.push_back(std::move(gun));
}

void CGunComponent::select_gun(MemoryStream& given) {
    Text name;
    bool primary = true;
    given.move_to(0);
    given.read_text(name);
    given.read(&primary, sizeof primary);
    end_charge(false);
    if (primary) select(StringId(name));
    else select_second(StringId(name));
}

// The gun can charge, and what is seen then: before it is full, once it is, as the Beam Burst's fire ends, and while that lasts.
void CGunComponent::set_charge(MemoryStream& given) {
    Text name, grows, full, boost_ends, boost;
    given.move_to(0);
    for (Text* const each : {&name, &grows, &full, &boost_ends, &boost}) given.read_text(*each);
    CGun* const gun = gun_of(StringId(name));
    if (!gun) return;
    gun->m_charges = true;
    gun->m_charge_effect = StringId(grows);
    gun->m_full_effect = StringId(full);
    gun->m_boost_end_effect = StringId(boost_ends);
    gun->m_boost_effect = StringId(boost);
}

CGun* CGunComponent::gun_of(const StringId& name) const {
    CGun* found = nullptr;
    for (const auto& group : m_groups)
        for (const auto& each : group)
            if (each->m_name == name) found = each.get();
    for (const auto& each : m_seconds)
        if (!found && each->m_name == name) found = each.get();
    return found;
}

// Whether the Beam Burst works with that gun, and how quickly it fires then.
void CGunComponent::set_boost(MemoryStream& given) {
    Text name;
    bool bursts = false;
    int32_t rate = -1;
    given.move_to(0);
    given.read_text(name);
    given.read(&bursts, sizeof bursts);
    given.read(&rate, sizeof rate);
    if (CGun* const gun = gun_of(StringId(name))) gun->m_bursts = bursts, gun->m_burst_rate = rate;
}

void CGunComponent::set_billboards(MemoryStream&) {}   // the pictures of her shots: ours has them in game/combat/shot_pictures.h, as the file says

// Her script makes the sound of it, unless it comes by itself. FIX (A): the original reads through null at a group without a gun.
bool CGunComponent::select(StringId name, bool keeps) {
    const auto found = std::ranges::find_if(m_groups, [&name](const auto& group) { return !group.empty() && group[0]->m_name == name && group[0]->is_owned(); });
    m_gun_waits = StringId();
    if (found == m_groups.end() || (*found)[0].get() == m_gun) return false;
    m_gun_before = m_gun_before.empty() && keeps && m_gun ? m_gun->m_name : StringId();
    put_down(m_gun);
    m_gun = (*found)[0].get();
    take(*m_gun);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnBeamWeaponChanged", {keeps || (g_game && g_game->m_scenario_is_loading)});
    return true;
}

bool CGunComponent::may_change_by_itself() const {
    constexpr int32_t kLeast = 0x3C23D70A;           // 0.01
    return std::bit_cast<int32_t>(m_charge) < kLeast && m_gun->may_change();
}

void CGunComponent::choose(const StringId& name, GunChosenBy why, bool at_once) {
    if (!m_gun || m_gun->m_name == name) return;
    m_chosen_by = why;
    if (!at_once && !may_change_by_itself()) return void(m_gun_waits = name);
    select(name, true);
    if (at_once) shoot(true);
}

void CGunComponent::choose_no_more(const StringId& name) {
    if (!m_gun) return;
    if (m_gun_waits != name) {
        if (m_gun_before.empty() || m_gun->m_name != name || !m_gun->may_change()) return;
        select(m_gun_before, true);
        m_chosen_by = GunChosenBy::kNobody;
    }
    m_gun_waits = StringId();
}

void CGunComponent::go_back() {
    if (!m_gun_before.empty()) select(m_gun_before, true);
    m_chosen_by = GunChosenBy::kNobody;
    m_gun_waits = StringId();
}

void CGunComponent::step_waiting_gun() {
    if (m_gun && !m_gun_waits.empty() && may_change_by_itself()) select(m_gun_waits, true);
}

bool CGunComponent::select_second(const StringId& name) {
    const auto found = std::ranges::find_if(m_seconds, [&name](const auto& gun) { return gun->m_name == name && gun->is_owned(); });
    if (found == m_seconds.end() || found->get() == m_second) return false;
    put_down(m_second);
    m_second = found->get();
    take(*m_second);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnMissileWeaponChanged");
    m_second_chosen = true;                          // in 0x002A9680, of the secondary one unless it is only readied
    return true;
}

// Left out: what the touch screen shows of it (0x001F452C).
void CGunComponent::use_second(bool second, bool tells) {
    const CEntity* const samus = game_entities().m_first_player.get();
    if (auto* const hers = samus && samus != entity ? dynamic_cast<CGunComponent*>(samus->way(Way::kGun)) : nullptr) hers->use_second(second, std::exchange(tells, false));
    m_first_asked = !second;
    if (!m_second || !m_gun || m_gun->m_in_use != second || !m_second->is_owned() || m_is_locked) return;
    put_down(second ? static_cast<CGun*>(m_gun) : m_second);
    m_uses_first = !second;
    if (second) leave_empty();
    take(*in_use(), tells);
    m_second_readied = true;
}

void CGunComponent::leave_empty() {
    if (m_second && m_second->left() <= 0 && m_seconds[0].get() != m_second) next_gun();
}

// In the Beam Burst the Ice Beam is passed over.
void CGunComponent::next_gun() {
    const CEntity* const samus = game_entities().m_first_player.get();
    if (auto* const hers = samus && samus != entity ? dynamic_cast<CGunComponent*>(samus->way(Way::kGun)) : nullptr) return hers->next_gun();
    if (m_is_locked) return;
    size_t now = 0;
    if (m_uses_first) {
        for (size_t i = 0; i < m_groups.size(); ++i)
            if (std::ranges::any_of(m_groups[i], [this](const auto& gun) { return gun.get() == m_gun; })) now = i;
        for (size_t i = 1; i < m_groups.size(); ++i) {
            const size_t next = (now + i) % m_groups.size();
            const auto& group = m_groups[next];
            if (next == 1 && beam_burst_is_on()) continue;
            if (!group.empty() && group[0]->is_owned()) return void(select(group[0]->m_name));   // FIX (A): the original reads through null at an empty group
        }
        return;
    }
    for (size_t i = 0; i < m_seconds.size(); ++i)
        if (m_seconds[i].get() == m_second) now = i;
    for (size_t i = 1; i < m_seconds.size(); ++i) {
        const CSecondaryGun& next = *m_seconds[(now + i) % m_seconds.size()];
        if (next.is_owned()) return void(select_second(next.m_name));
    }
}

void CGunComponent::choose_kind() {
    const CGun* const gun = in_use();
    const int32_t kind = gun && gun->m_bursts && beam_burst_is_on() ? FireKind::kBurst : 1;
    if (mB0 == kind) return;
    end_charge(false);
    mB0 = kind;
}

void CGunComponent::take(CGun& gun, bool tells) {
    gun.taken(*this);
    choose_kind();
    if (tells && g_game) g_game->m_gun_listeners.tell();
}

void CGunComponent::put_down(CGun* gun) {
    if (!gun) return;
    if (mC8) mAC = false;
    gun->put_away();
    if (action_has(*entity, "Gun Unpossess Check Cant Fire")) end_charge(!m_charge_given);
    else fire_charge(!m_charge_given);
}

void CGunComponent::use_strongest() {
    if (m_groups.empty() || m_groups[0].empty()) return;   // FIX (A): the original reads through null
    auto& group = m_groups[0];
    std::unique_ptr<CPrimaryGun>* best = nullptr;
    int32_t rank = -1;
    for (auto& each : group)
        if (each->is_owned() && rank < each->m_rank) rank = each->m_rank, best = &each;
    const bool changes = best && *best != group[0], was_in_use = changes && group[0].get() == m_gun;
    if (was_in_use) put_down(m_gun);
    if (changes) std::swap(group[0], *best);
    if (m_gun && !was_in_use) return;
    m_gun = group[0].get();
    take(*m_gun);
}

void CGunComponent::renew() {
    CComponent::renew();
    mA8 = 0;
    mAC = m_charge_waits = mDA = m_is_locked = false;
    forget_charge();
    mB0 = 1;
    end_charge_sound();
    choose_kind();
    m_gun_before = m_gun_waits = StringId();
}

void CGunComponent::begins_to_play(CEntity* before) {
    renew();
    const auto* const other = before ? dynamic_cast<const CGunComponent*>(before->part(StringId("GUN"))) : nullptr;
    if (!other) return;
    use_second(m_second && m_second->is_owned() && !other->m_first_asked, false);
    script::call("guicallbacks.OnPlayerSecondaryGunsChanged");
    mDA = other->mDA;
    m_is_locked = false;
}

void CGunComponent::stops_playing(CEntity*) {
    go_back();
    if (m_gun) m_gun->end_bursts();
    end_charge(false);
}

void CGunComponent::player_is_reset(Blackboard&) {
    end_charge(false);
    m_gun = m_groups.empty() || m_groups[0].empty() ? nullptr : m_groups[0][0].get();   // FIX (A): the original reads through null
    m_second = m_seconds.empty() ? nullptr : m_seconds[0].get();                          // the same
    m_uses_first = m_first_asked = true;
    mA8 = 0;
    mAC = m_charge_waits = mDA = m_second_readied = m_second_chosen = false;
    forget_charge();
    if (m_gun) m_gun->show_taken(*this);
    if (m_second) m_second->show_taken(*this);
    script::call("guicallbacks.OnPlayerSecondaryGunsChanged");
    use_strongest();
    use_second(false);
}

}  // namespace msr::game
