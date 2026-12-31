#include "game/world/trigger_component.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape_tests.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/player_in_water.h"
#include "game/world/sound_there.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CTriggerComponent::s_class = an_abstract_class<CTriggerComponent, CComponent>("CTriggerComponent");
constinit CClass CColliderTriggerComponent::s_class = a_class<CColliderTriggerComponent, CTriggerComponent>("CColliderTriggerComponent");

namespace {

using Text = char[MemoryStream::kText + 1];

void read(MemoryStream& given, String& to) {
    Text text;
    given.read_text(text);
    to.set(text);
}

void read(MemoryStream& given, bool& to) {
    uint8_t is = 0;
    if (given.read(&is, 1)) to = is != 0;
}

// Keeps the first contact, and wants no more. vtable 0x006E75A8
class FirstMet : public ShapeListener {
 public:
    uint32_t touched(uint32_t, const Contact& contact) override {    // @ 0x006B9360
        m_at = contact.m_at;
        return kTouched | kEnough;
    }
    Vector3 m_at{0, 0, 0};
};

constexpr const char* kEvents[] = {"OnEnter", "OnExit", "OnAllExit", "OnStay"};    // @ 0x0075C870

// The way that it went in this step, as long as 1; 0, 0, 0 when it doesn't move by itself. @ 0x0032244C
Vector3 direction_of(const CEntity& who) {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(who.way(Way::kMovement));
    if (!moves) return {0, 0, 0};
    const Vector3 at = who.place.place(), &from = moves->origin;
    const Vector3 went{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    const float square = canonical(canonical(canonical(went.x * went.x) + canonical(went.y * went.y)) + canonical(went.z * went.z));
    const float factor = canonical(1.0f / canonical(canonical(std::sqrt(square)) + 0.0001f));
    return {canonical(went.x * factor), canonical(went.y * factor), canonical(went.z * factor)};
}

// No edge holds the one who plays while they are in a trigger that harms, but for water, brambles, heat and lava. @ 0x001F2A60
void see_whether_edges_hold(const CEntity& who) {
    if (&who != game_entities().m_player.get()) return;
    g_game->m_edges_hold = std::ranges::none_of(who.triggers_in, [](const CEntity* each) {
        const auto* const its = static_cast<const CTriggerComponent*>(each->way(Way::kTrigger));
        return its && its->harms() && !its->m_is_water && !(its->m_harms_by & (kBrambles | kHeat | kLava));
    });
}

}  // namespace

// @ 0x00321C78
void CTriggerComponent::declare(Declare<CTriggerComponent>& d) {
    using C = CTriggerComponent;
    d.field<&C::m_calls_entity_script>("m_bCallEntityLuaCallback", false);
    d.field<&C::m_reverb>("m_iReverb", 0);
    d.field<&C::m_low_pass_filter>("m_iLowPassFilter", 5000);
    d.function<&C::enable_trigger>("EnableTrigger");
    d.function<&C::disable_trigger>("DisableTrigger");
    d.function<&C::is_player_inside>("IsPlayerInside");
}

CTriggerComponent::~CTriggerComponent() { all_go_out(); }

// "<entity>_<settings>_<condition>" with that end. In 0x005AF2E0, 0x003214DC and 0x00322EF8
StringId CTriggerComponent::key(const char* end, const Condition* of) const {
    std::string text = entity->name.c_str();
    if (settings) text += std::string("_") + settings->name.c_str();
    if (of) text += std::string("_") + of->m_name.c_str();
    return StringId((text + end).c_str());
}

void CTriggerComponent::enable_trigger() { enable(true), keep(key("_Enabled"), true); }
void CTriggerComponent::disable_trigger() { enable(false), keep(key("_Enabled"), false); }

void CTriggerComponent::keep(const StringId& key, bool value) const {
    if (m_is_kept) g_game->m_board.set(section_of_level(), key, value);
}

void CTriggerComponent::pre_begin_play() {
    if (!m_is_kept) return;
    for (const auto& each : m_conditions) g_game->m_board.get(section_of_level(), key("_Done", each.get()), &each->m_done);
    bool on = false;
    if (g_game->m_board.get(section_of_level(), key("_Enabled"), &on)) enable(on);
}

bool CTriggerComponent::is_player_inside() { return !m_player_inside.empty(); }

bool CTriggerComponent::is_inside(const StringId& who) const {
    return std::any_of(m_inside.begin(), m_inside.end(), [&](const Inside& each) {
        const CEntity* const its = each.who.get();
        return its && its->name == who;
    });
}

// "bsssssbbbbb", then as many as there are of "bbbbs". Left out, as nothing was found that reads them: the scenario's lists of water (+0x1C0) and of what slows (+0x1D8),
// and "WATER" in the game's list of texts (0x001445DC).
void CTriggerComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    constexpr Happens kWhen[] = {Happens::kComesIn, Happens::kGoesOut, Happens::kLeftEmpty};
    bool on = false;
    Text text, functions[3];
    read(given, on), read(given, m_on_enable), read(given, m_on_disable);
    for (Text& each : functions) given.read_text(each);
    read(given, m_enables_always), read(given, m_disables_always);
    drop_conditions();
    for (int i = 0; i < 3; ++i) {
        bool each_time = false;
        read(given, each_time);
        if (!*functions[i]) continue;
        set_function(kWhen[i], functions[i]);
        condition(kWhen[i], false)->m_each_time = each_time;
    }
    enable(on);
    if (given.has_more()) read(given, m_for_everyone);
    for (bool* const kind : {&m_is_water, &m_slows}) {
        if (!given.has_more()) continue;
        read(given, *kind);
        if (*kind) interval = 0;                         // it steps each time
    }
    m_is_kept = false;
    if (given.has_more()) read(given, m_is_kept);
    if (!given.has_more()) return;
    given.read_text(text);
    std::string sounds_as = text;
    for (char& each : sounds_as) each = static_cast<char>(std::tolower(static_cast<unsigned char>(each)));
    const CTunableTriggerComponent& its = CTunableTriggerComponent::s_tunable;
    if (sounds_as == "water") m_reverb = its.water_reverb, m_low_pass_filter = its.water_low_pass_filter;
    else if (sounds_as == "lava") m_reverb = its.lava_reverb, m_low_pass_filter = its.lava_low_pass_filter;
    else return;
    m_changes_sound = m_reverb != -1 || m_low_pass_filter != -1;
}

int32_t CTriggerComponent::call(FunctionCall& given) {
    struct ByName {
        StringId function, always;
    };
    static const ByName kWhen[] = {{StringId("OnEnter"), StringId("OnEnterAlways")}, {StringId("OnExit"), StringId("OnExitAlways")},
                                   {StringId("OnAllExit"), StringId("OnAllExitAlways")}, {StringId("OnStay"), StringId("OnStayAlways")}};
    static const StringId kOnEnable("OnEnable"), kOnDisable("OnDisable"), kDeleteAll("DeleteAllActivationConditions"), kAdd("AddActivationCondition"),
        kCallsScript("SetCallEntityLuaCallback"), kEnableAlways("OnEnableAlways"), kDisableAlways("OnDisableAlways");
    if (!given.m30) return CComponent::call(given);
    const StringId& name = given.function;
    for (size_t i = 0; i < std::size(kWhen); ++i) {
        if (name == kWhen[i].function) {
            Text text;
            given.arguments.read_text(text);
            set_function(Happens(i), text);
            return 1;
        }
        if (name == kWhen[i].always) {
            bool each_time = false;
            read(given.arguments, each_time);
            if (Condition* const its = condition(Happens(i), false)) its->m_each_time = each_time;
            return 1;
        }
    }
    if (name == kOnEnable) return read(given.arguments, m_on_enable), 1;
    if (name == kOnDisable) return read(given.arguments, m_on_disable), 1;
    if (name == kDeleteAll) return drop_conditions(), 1;
    if (name == kCallsScript) return read(given.arguments, m_calls_entity_script), 1;
    if (name == kEnableAlways) return read(given.arguments, m_enables_always), 1;
    if (name == kDisableAlways) return read(given.arguments, m_disables_always), 1;
    if (name != kAdd) return CComponent::call(given);
    auto next = std::make_unique<Condition>();               // "sibbbbbbsf", then what it does
    int32_t when = 0;
    read(given.arguments, next->m_name), given.arguments.read(&when, sizeof when);
    next->m_when = Happens(when - 1);
    for (bool* const each : {&next->m_top, &next->m_bottom, &next->m_left, &next->m_right, &next->m_on, &next->m_each_time}) read(given.arguments, *each);
    read(given.arguments, next->m_who), given.arguments.read(&next->m_interval, sizeof next->m_interval);
    next->m_action.m_of = entity;
    next->m_action.read(given.arguments);
    add(std::move(next));
    return 1;
}

CTriggerComponent::Condition* CTriggerComponent::condition(Happens when, bool make) {
    const String name((std::string("_Default") + kEvents[size_t(when)]).c_str());
    for (const auto& each : m_conditions)
        if (each->m_name.hash() == name.hash()) return each.get();
    if (!make) return nullptr;
    auto made = std::make_unique<Condition>();
    made->m_name = name, made->m_when = when, made->m_action.m_of = entity;
    add(std::move(made));
    return m_conditions.back().get();
}

void CTriggerComponent::add(std::unique_ptr<Condition> next) {
    if (next->m_action.m_damage > 0) m_harms = true, m_harms_by = next->m_action.m_kinds;
    m_conditions.push_back(std::move(next));
}

void CTriggerComponent::drop_conditions() {
    m_conditions.clear();
    m_harms = false;
}

void CTriggerComponent::set_function(Happens when, const char* function) {
    TriggeredAction& its = condition(when, true)->m_action;
    its.m_calls_another = false;
    its.m_function.set(function);
}

void CTriggerComponent::entered(ScenarioEntities& to) {
    if (std::ranges::none_of(to.m_triggers, [this](const EntityPointer& each) { return each.get() == entity; })) to.m_triggers.emplace_back(entity);
}

void CTriggerComponent::left(ScenarioEntities& from) {
    all_go_out();
    const auto found = std::ranges::find_if(from.m_triggers, [this](const EntityPointer& each) { return each.get() == entity; });
    if (found != from.m_triggers.end()) from.m_triggers.erase(found);
}

// The level's function, with the entity's name. FIX (A): none without a level, where the original reads through null.
void CTriggerComponent::tell_script(const char* event, const String& function) {
    CScriptComponent* const its = script_of(*entity);
    if (!its) return;
    if (m_calls_entity_script && *its->m_name.c_str()) its->call_own(event);
    const auto* const scenario = static_cast<const Scenario*>(game_entities().m_scenario);
    if (*function.c_str() && scenario) its->call_any((std::string(scenario->m_name.c_str()) + "." + function.c_str()).c_str(), {entity->name.c_str()});
}

void CTriggerComponent::turned_on() {
    if (!m_enables_always && m_was_on) return;
    m_was_on = true;
    tell_script("OnEnable", m_on_enable);
}

void CTriggerComponent::turned_off() {
    all_go_out();
    if (!m_disables_always && m_was_off) return;
    m_was_off = true;
    tell_script("OnDisable", m_on_disable);
}

void CTriggerComponent::step(float) {
    if (!enabled()) return;
    find_who_is_in();
    const CEntity* const player = game_entities().m_player.get();
    m_player_was_there = player != nullptr;
    if (player) m_player_place = player->place.place();
    const float now = g_game->m_game_time;
    for (const auto& each : m_conditions)
        if (each->m_when == Happens::kStays && each->m_interval >= 0 && canonical(each->m_last + each->m_interval) < now) each->m_last = now;
}

void CTriggerComponent::comes_in(CEntity& who, const Vector3& at) {
    if (entity->is_going) return;
    const bool is_player = game_entities().is_a_player(who);
    if (m_is_water && is_player) go_into_water(&at);
    if (m_slows && is_player && !has_gravity_suit(who)) ++g_game->m_slowed_by;
    happens(Happens::kComesIn, who);
}

void CTriggerComponent::goes_out(CEntity& who, const Vector3* at) {
    if (game_entities().is_a_player(who)) {
        if (m_is_water) come_out_of_water(at);
        if (m_slows && !has_gravity_suit(who)) g_game->m_slowed_by = std::max(g_game->m_slowed_by - 1, 0);
        sound(false);
    }
    happens(Happens::kGoesOut, who);
}

void CTriggerComponent::stays(CEntity& who) {
    static const StringId kChest("Chest Collider"), kEars("Listener");
    if (who.is_going) return;
    happens(Happens::kStays, who);
    if (!game_entities().is_a_player(who)) return;
    if (m_slows || m_is_water) {
        g_game->m_chest_is_under = touches(kChest, nullptr);
        g_game->m_ears_are_under = g_game->m_chest_is_under && touches(kEars, nullptr);
    }
    sound(g_game->m_ears_are_under || dynamic_cast<const CMorphBallMovement*>(who.way(Way::kMovement)));
}

void CTriggerComponent::sound(bool so) {
    if (!m_changes_sound || m_sounds_so == so) return;
    g_sound_there = so ? SoundThere{m_reverb, m_low_pass_filter} : SoundThere{};
    m_sounds_so = so;
}

void CTriggerComponent::is_left_empty(CEntity& by) {
    if (!entity->is_going) happens(Happens::kLeftEmpty, by);
}

void CTriggerComponent::happens(Happens what, CEntity& to) {
    bool any = false;                       // of the conditions waited for it, whoever they are for
    for (size_t i = 0; i < m_conditions.size(); ++i) {
        Condition& each = *m_conditions[i];
        if (what == Happens::kGoesOut) each.m_action.m_since = -1;
        if (each.m_when == Happens::kStays && each.m_interval >= 0 && g_game->m_game_time <= canonical(each.m_last + each.m_interval)) continue;
        const bool waits_for_it = each.m_when == what && each.m_on && (each.m_each_time || !each.m_done);
        any |= waits_for_it;
        if (waits_for_it && is_for(each, to) && is_on_side(each, to)) {
            const String& function = each.m_action.m_function;
            CScriptComponent* const theirs = script_of(to);
            if (theirs && !each.m_action.m_calls_another && *function.c_str() && game_entities().m_scenario)
                theirs->call_any(function.c_str(), {entity->name.c_str(), to.name.c_str(), direction_of(to)});
            act(each, to);
            if (!each.m_each_time) each.m_done = true;
        }
        if (m_is_kept) keep(key("_Done", &each), each.m_done);
    }
    CScriptComponent* const its = script_of(*entity);
    bool& still = m_script_has[size_t(what)];
    if (its && m_calls_entity_script && *its->m_name.c_str() && still) still = its->call_own(kEvents[size_t(what)], {to.name.c_str(), direction_of(to), any});
}

bool CTriggerComponent::is_for(const Condition& by, const CEntity& who) {
    return !*by.m_who.c_str() || (who.actor_class && who.actor_class->name.hash() == by.m_who.hash());
}

void CTriggerComponent::act(Condition& by, CEntity& on) { by.m_action.carry_out(on); }

bool CTriggerComponent::is_on_side(const Condition& by, const CEntity& who) {
    if (by.m_top && by.m_bottom && by.m_left && by.m_right) return true;
    const auto at_side = [this, &by](float x, float y) {
        const Vector2 its = middle(), whole = size();
        x = canonical(x - its.x), y = canonical(y - its.y);
        return (by.m_left && x <= canonical(whole.x * -0.5f)) || (by.m_right && x >= canonical(whole.x * 0.5f)) ||
               (by.m_bottom && y <= canonical(whole.y * -0.5f)) || (by.m_top && y >= canonical(whole.y * 0.5f));
    };
    const auto middle_of = [](float at, float whole) {       // of its box, from 0x005927BC
        const float half = canonical(whole * 0.5f);
        return canonical(canonical(canonical(at - half) + canonical(at + half)) * 0.5f);
    };
    const Vector3 at = who.place.place();
    if (at_side(middle_of(at.x, who.mCC.x), middle_of(canonical(who.mD8 + at.y), who.mCC.y))) return true;
    return m_player_was_there && &who == game_entities().m_player.get() && at_side(m_player_place.x, m_player_place.y);
}

// FIX (A): the list is looked at again after each. One that is turned off by what staying sets off is empty then, and the original goes on past its end.
void CTriggerComponent::find_who_is_in() {
    std::vector<Inside> now;
    find_touching(now);
    for (size_t i = 0; i < m_inside.size();) {
        CEntity* const who = m_inside[i].who.get();
        if (!who) {
            drop(i);
            continue;
        }
        const auto found = std::ranges::find_if(now, [who](const Inside& each) { return each.who.get() == who; });
        if (found == now.end()) {
            take_out(i, true);
            continue;
        }
        m_inside[i].at = found->at;
        *found = now.back();
        now.pop_back();
        stays(*who);
        ++i;
    }
    for (const Inside& next : now) take_in(next);
}

void CTriggerComponent::take_in(const Inside& next) {
    CEntity& who = *next.who.get();
    if (&who == game_entities().m_player.get()) m_player_inside = who.name;
    m_inside.push_back(next);
    who.triggers_in.push_back(entity);
    see_whether_edges_hold(who);
    comes_in(who, next.at);
}

// The place is what the list has there afterwards: that of the one who took it, or, for the last, their own.
void CTriggerComponent::take_out(size_t which, bool has_place) {
    CEntity* const who = m_inside[which].who.get();
    Vector3 at = m_inside[which].at;
    drop(which);
    if (!who) return;                                    // FIX (A): the original writes through null
    const EntityLists& lists = game_entities();
    if (has_place ? who == lists.m_player.get() : lists.is_a_player(*who)) m_player_inside = StringId();
    if (which < m_inside.size()) at = m_inside[which].at;
    goes_out(*who, has_place ? &at : nullptr);
    if (const auto found = std::ranges::find(who->triggers_in, entity); found != who->triggers_in.end()) who->triggers_in.erase(found);
    see_whether_edges_hold(*who);
    if (m_inside.empty()) is_left_empty(*who);
}

void CTriggerComponent::hand_over(CEntity& from, CEntity& to) {
    const auto found = std::ranges::find_if(m_inside, [&from](const Inside& each) { return each.who.get() == &from; });
    if (found != m_inside.end()) found->who = &to;       // FIX (A): for one who isn't in it the original writes past the last
    std::erase(from.triggers_in, entity);
    to.triggers_in.push_back(entity);
    m_player_inside = to.name;
}

void hand_over_triggers(CEntity& from, CEntity& to) {
    while (!from.triggers_in.empty()) static_cast<CTriggerComponent*>(from.triggers_in.front()->way(Way::kTrigger))->hand_over(from, to);
    see_whether_edges_hold(to);
}

void CTriggerComponent::drop(size_t which) {
    if (which + 1 != m_inside.size()) m_inside[which] = m_inside.back();
    m_inside.pop_back();
}

void CTriggerComponent::all_go_out() {
    while (!m_inside.empty()) take_out(m_inside.size() - 1, true);
}

void CTriggerComponent::let_go(CEntity& who) {
    const auto found = std::ranges::find_if(m_inside, [&who](const Inside& each) { return each.who.get() == &who; });
    if (found != m_inside.end()) take_out(static_cast<size_t>(found - m_inside.begin()), false);
}

CColliderTriggerComponent::CColliderTriggerComponent() = default;
CColliderTriggerComponent::~CColliderTriggerComponent() { drop_collider(); }

// FIX (A): without a level the shape isn't found, where the original reads through null.
void CColliderTriggerComponent::set_scenario_params(MemoryStream& given) {
    CTriggerComponent::set_scenario_params(given);
    Text name;
    given.read_text(name);
    if (!*name) return drop_collider();
    const ScenarioEntities* const of = entity->group ? entity->group : entity->listed_by;
    const LevelShape* const found = of ? find(static_cast<const Scenario*>(of)->m_shapes, StringId(name)) : nullptr;
    if (!found) return;
    use_shape(std::unique_ptr<Shape>(found->shape.get()), 0);
    m_shape_is_levels = true;
}

// How wide, how deep, how high.
void CColliderTriggerComponent::set_trigger_params(MemoryStream& given) {
    CTriggerComponent::set_trigger_params(given);
    Vector3 size{0, 0, 0};
    given.read(&size.x, sizeof size.x), given.read(&size.z, sizeof size.z), given.read(&size.y, sizeof size.y);
    use_box(size);
}

void CColliderTriggerComponent::use_box(const Vector3& size) {
    const Vector3 middle = entity->place.place();
    const Vector2 half{canonical(size.x * 0.5f), canonical(size.y * 0.5f)};
    auto box = std::make_unique<BoxShape>();
    box->m_least = {canonical(middle.x - half.x), canonical(middle.y - half.y)};
    box->m_most = {canonical(middle.x + half.x), canonical(middle.y + half.y)};
    use_shape(std::move(box), 0);
}

void CColliderTriggerComponent::use_shape(std::unique_ptr<Shape> shape, uint16_t layers) {
    drop_collider();
    m_collider = std::make_unique<Collider>();
    m_collider->set_layers(layers);
    m_collider->m_shape = std::move(shape);
}

void CColliderTriggerComponent::drop_collider() {
    if (m_shape_is_levels) (void)m_collider->m_shape.release();
    m_shape_is_levels = false;
    m_collider.reset();
}

// Left out: the two other ways, which never find anyone. docs/triggers.md, "For everyone, for no one"
void CColliderTriggerComponent::find_touching(std::vector<Inside>& now) {
    if (!m_collider || m_for_everyone) return;
    CEntity* const player = game_entities().m_player.get();
    Vector3 at{0, 0, 0};
    if (player && touches(StringId(), &at)) now.push_back({EntityHandle(player), at});
}

// FIX (A): a player without the part that is asked, and a trigger without a
// shape, don't touch, where the original reads through null.
bool CColliderTriggerComponent::touches(const StringId& name, Vector3* at) {
    const CEntity* const player = game_entities().m_player.get();
    if (!player || !m_collider) return false;
    Collider* theirs = nullptr;
    if (name.empty()) {
        if (auto* const moves = dynamic_cast<CPlayerMovement*>(player->way(Way::kPlayerMovement))) theirs = harms() ? moves->harmed_collider() : moves->collider();
    } else if (auto* const its = dynamic_cast<CCollisionComponent*>(player->way(Way::kCollision))) {
        theirs = its->find(name);
    }
    if (!theirs) return false;
    for (Collider* const each : {m_collider.get(), theirs})
        if (each->m_bounds_are_old) each->find_bounds();
    if (!overlap(m_collider->m_bounds, theirs->m_bounds)) return false;
    const auto place = [](const Collider& each) { return each.m_shape ? product(each.m_place, each.m_shape->m_place) : each.m_place; };   // 0x001FDFD0
    FirstMet met;
    if (!(test_shapes(m_collider->m_shape.get(), place(*m_collider), theirs->m_shape.get(), place(*theirs), &met, 0) & kTouched)) return false;
    if (at) *at = met.m_at;
    return true;
}

Vector2 CColliderTriggerComponent::middle() {
    if (!m_collider) return {0, 0};
    if (m_collider->m_bounds_are_old) m_collider->find_bounds();
    const auto& its = m_collider->m_bounds;
    return {canonical(canonical(its.least.x + its.most.x) * 0.5f), canonical(canonical(its.least.y + its.most.y) * 0.5f)};
}

Vector2 CColliderTriggerComponent::size() {
    if (!m_collider) return {0, 0};
    if (m_collider->m_bounds_are_old) m_collider->find_bounds();
    const auto& its = m_collider->m_bounds;
    return {canonical(its.most.x - its.least.x), canonical(its.most.y - its.least.y)};
}

}  // namespace msr::game
