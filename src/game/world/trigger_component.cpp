#include "game/world/trigger_component.h"

#include <algorithm>
#include <cctype>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape_tests.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/tunables/world_tunables.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"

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

// Left out of both: what is kept in the blackboard, for one with m_is_kept.
void CTriggerComponent::enable_trigger() { enable(true); }
void CTriggerComponent::disable_trigger() { enable(false); }

bool CTriggerComponent::is_player_inside() { return !m_player_inside.empty(); }

// "bsssssbbbbb", then as many as there are of "bbbbs". Left out: the functions for coming in, going out and all being out, with whether each is called
// each time, which are conditions; the scenario's lists of water (+0x1C0) and heat (+0x1D8), and the look of water, "WATER" (0x001445DC).
void CTriggerComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    bool on = false, each_time;
    Text text;
    read(given, on), read(given, m_on_enable), read(given, m_on_disable);
    for (int i = 0; i < 3; ++i) given.read_text(text);
    read(given, m_enables_always), read(given, m_disables_always);
    for (int i = 0; i < 3; ++i) read(given, each_time);
    enable(on);
    if (given.has_more()) read(given, m_for_everyone);
    for (bool* const kind : {&m_is_water, &m_is_heat}) {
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
    static const StringId kLater[] = {StringId("OnEnter"), StringId("OnExit"), StringId("OnAllExit"), StringId("OnStay"), StringId("OnEnable"), StringId("OnDisable"),
                                      StringId("DeleteAllActivationConditions"), StringId("AddActivationCondition"), StringId("SetCallEntityLuaCallback"),
                                      StringId("OnEnterAlways"), StringId("OnStayAlways"), StringId("OnExitAlways"), StringId("OnAllExitAlways"), StringId("OnEnableAlways"),
                                      StringId("OnDisableAlways")};
    if (!given.m30 || std::ranges::find(kLater, given.function) == std::end(kLater)) return CComponent::call(given);
    log_once(std::string("A call to a trigger that does nothing yet: ") + given.function.c_str());
    return 1;
}

void CTriggerComponent::entered(ScenarioEntities& to) {
    if (std::ranges::none_of(to.m_triggers, [this](const EntityPointer& each) { return each.get() == entity; })) to.m_triggers.emplace_back(entity);
}

void CTriggerComponent::left(ScenarioEntities& from) {
    all_go_out();
    const auto found = std::ranges::find_if(from.m_triggers, [this](const EntityPointer& each) { return each.get() == entity; });
    if (found != from.m_triggers.end()) from.m_triggers.erase(found);
}

// Left out: the functions of m_on_enable (in 0x00323D84) and m_on_disable.
void CTriggerComponent::turned_off() { all_go_out(); }

void CTriggerComponent::step(float) {
    if (!enabled()) return;
    find_who_is_in();
    const CEntity* const player = game_entities().m_player.get();
    m_player_was_there = player != nullptr;
    if (player) m_player_place = player->place.place();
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

// Left out: the edges hold Samus no more while she is in one that harms (0x001F2A60), here and in take_out.
void CTriggerComponent::take_in(const Inside& next) {
    CEntity& who = *next.who.get();
    if (&who == game_entities().m_player.get()) m_player_inside = who.name;
    m_inside.push_back(next);
    who.triggers_in.push_back(entity);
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
    if (m_inside.empty()) is_left_empty(*who);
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
    make_collider();
    m_collider->m_shape.reset(found->shape.get());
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
    make_collider();
    const Vector3 middle = entity->place.place();
    const Vector2 half{canonical(size.x * 0.5f), canonical(size.y * 0.5f)};
    auto box = std::make_unique<BoxShape>();
    box->m_least = {canonical(middle.x - half.x), canonical(middle.y - half.y)};
    box->m_most = {canonical(middle.x + half.x), canonical(middle.y + half.y)};
    m_collider->m_shape = std::move(box);
}

void CColliderTriggerComponent::make_collider() {
    drop_collider();
    m_collider = std::make_unique<Collider>();
    m_collider->set_layers(0);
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

// Left out: for a trigger that harms Samus's movement says which her body is (0x005AA458). FIX (A): a player without the part that is asked, and a trigger without a
// shape, don't touch, where the original reads through null.
bool CColliderTriggerComponent::touches(const StringId& name, Vector3* at) {
    const CEntity* const player = game_entities().m_player.get();
    if (!player || !m_collider) return false;
    Collider* theirs = nullptr;
    if (name.empty()) {
        if (auto* const moves = dynamic_cast<CPlayerMovement*>(player->way(Way::kPlayerMovement))) theirs = moves->collider();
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

}  // namespace msr::game
