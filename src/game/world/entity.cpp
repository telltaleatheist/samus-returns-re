#include "game/world/entity.h"

#include <algorithm>
#include <iterator>

#include "crt/arm_float.h"
#include "game/base/sort.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/script/arguments.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_classes.h"
#include "game/world/attack_turns.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/scenario_entities.h"
#include "game/world/trigger_component.h"

namespace msr::game {

using crt::canonical;

float g_time_speed = 1.0f;

namespace {

// The part of that name, if it is of that class, or of one derived from it.
struct WayRow {
    StringId part;
    StringId component;
};
const WayRow& way_row(size_t which) {
    static const WayRow kRows[] = {
        {StringId("CALLBACKS"), StringId("CCallbacksComponent")},
        {StringId("LIFE"), StringId("CLifeComponent")},
        {StringId("LIFE"), StringId("CPlayerLifeComponent")},
        {StringId("LIFE"), StringId("CCharacterLifeComponent")},
        {StringId("LIFE"), StringId("CEnemyLifeComponent")},
        {StringId("INPUT"), StringId("CInputComponent")},
        {StringId("SCRIPT"), StringId("CScriptComponent")},
        {StringId("TRIGGER"), StringId("CTriggerComponent")},
        {StringId("MOVEMENT"), StringId("CMovementComponent")},
        {StringId("MOVEMENT"), StringId("CPlayerMovement")},
        {StringId("MOVEMENT"), StringId("CSamusMovement")},
        {StringId("MOVEMENT"), StringId("CMorphBallMovement")},
        {StringId("MOVEMENT"), StringId("CEnemyMovement")},
        {StringId("ANIMATION"), StringId("CAnimationComponent")},
        {StringId("MODELUPDATER"), StringId("CModelUpdaterComponent")},
        {StringId("BILLBOARD"), StringId("CBillboardComponent")},
        {StringId("INTERPOLATION"), StringId("CInterpolationComponent")},
        {StringId("AI"), StringId("CAIComponent")},
        {StringId("INTERPOLATION"), StringId("CPlayerInterpolation")},
        {StringId("CAMERA"), StringId("CCameraComponent")},
        {StringId("POSITIONALSOUND"), StringId("CPositionalSoundComponent")},
        {StringId("TRIGGER"), StringId("CAreaSoundComponent")},
        {StringId("ATTACK"), StringId("CAttackComponent")},
        {StringId("GRAB"), StringId("CGrabComponent")},
        {StringId("FACTION"), StringId("CFactionComponent")},
        {StringId("INVENTORY"), StringId("CInventoryComponent")},
        {StringId("ATTACK"), StringId("CAIAttackComponent")},
        {StringId("FX"), StringId("CFXComponent")},
        {StringId("TARGETCOMP"), StringId("CTargetComponent")},
        {StringId("AINAVIGATION"), StringId("CAINavigationComponent")},
        {StringId("COLLISION"), StringId("CCollisionComponent")},
        {StringId("GUN"), StringId("CGunComponent")},
        {StringId("AIM"), StringId("CAimComponent")},
        {StringId("AUDIO"), StringId("CAudioComponent")},
        {StringId("TRIGGER"), StringId("CAreaMusicComponent")},
        {StringId("FROZEN"), StringId("CFrozenComponent")},
        {StringId("SCENEANIM"), StringId("CSceneModelAnimationComponent")},
    };
    static_assert(std::size(kRows) == static_cast<size_t>(Way::kCount));
    return kRows[which];
}

// The bosses' own factors for Phase Drift, which count before the file's.
struct Drift {
    StringId actor;
    float CTunableAbilityPhaseDisplacement::* factor;
};
const Drift* drift_of(const StringId& actor) {
    using T = CTunableAbilityPhaseDisplacement;
    static const Drift kRows[] = {
        {StringId("alpha"), &T::alpha_factor}, {StringId("alphaevolved"), &T::alpha_factor},
        {StringId("gamma"), &T::gamma_factor}, {StringId("gammaevolved"), &T::gamma_factor},
        {StringId("zeta"), &T::zeta_factor},   {StringId("zetaevolved"), &T::zeta_factor},
        {StringId("omega"), &T::omega_factor}, {StringId("omegaevolved"), &T::omega_factor},
        {StringId("queen"), &T::queen_factor}, {StringId("ridley"), &T::ridley_factor},
        {StringId("manicminerbot"), &T::manic_miner_bot_factor},
    };
    for (const Drift& row : kRows)
        if (row.actor == actor) return &row;
    return nullptr;
}

}  // namespace

bool is_of(const CComponent& part, const StringId& component) {
    const CClass* const type = class_table().find(component);
    return type && is_a(part, type);
}

bool has_script(const CEntity& entity) {
    static const StringId kScript("SCRIPT"), kScriptPart("CScriptComponent");
    const CComponent* const its = entity.part(kScript);
    return its && its->settings && its->settings->component == kScriptPart;
}

std::unique_ptr<CComponent> make_component(const StringId& component) {
    const CClass* const type = class_table().find(component);
    if (!type) return std::make_unique<UnportedComponent>(component);
    if (!type->code->create) return nullptr;
    std::unique_ptr<CTypedObject> made(type->code->create());
    if (!made || !is_a(*made, &CComponent::s_class)) return nullptr;
    return std::unique_ptr<CComponent>(static_cast<CComponent*>(made.release()));
}

void CEntity::close_ways(const CComponent& of) {
    for (CComponent*& way : ways)
        if (way == &of) way = nullptr;
}

CEntity::~CEntity() {
    m_link.let_go();
    m_life.let_go();
    while (!parts.empty()) {
        CComponent* const first = parts[0];
        close_ways(*first);
        parts.remove_at(0);
        delete first;
    }
    if (!actor_class) return;
    if (g_actor_classes)
        g_actor_classes->let_go(*actor_class);
    else
        --actor_class->users;                            // a test's own
}

void CEntity::use_class(CCharClass& of) {
    actor_class = &of;
    ++of.users;                                          // @ 0x001E1F38
    take_numbers();
}

void CEntity::take_numbers() {
    const CCharClass& of = *actor_class;
    mC0 = of.mEC;
    mC4 = of.mF0;
    mC8 = of.mF8;
    mCC = of.mFC;
    mD8 = mDC = of.m108;
    place.take_scale({of.scale, of.scale, of.scale});
    const Drift* const own = drift_of(of.name);
    drift_factor = own ? CTunableAbilityPhaseDisplacement::s_tunable.*own->factor : of.mE8;
}

void CEntity::add(std::unique_ptr<CComponent> part) {
    CComponent* const added = part.release();
    parts.append(added);
    added->entity = this;
    find_ways(*added);
}

// A later part of the same name takes the way, or closes it when it is of another class.
void CEntity::find_ways(CComponent& added) {
    if (!added.settings) return;
    for (size_t i = 0; i < ways.size(); ++i)
        if (const WayRow& row = way_row(i); row.part == added.settings->name)
            ways[i] = is_of(added, row.component) ? &added : nullptr;
}

std::unique_ptr<CComponent> CEntity::take_out(CComponent& part) {
    CComponent** const at = parts.find(&part);
    if (at == parts.end()) return nullptr;
    part.entity = nullptr;
    *at = parts[parts.size() - 1];
    parts.resize(parts.size() - 1);
    close_ways(part);
    return std::unique_ptr<CComponent>(&part);
}

void CEntity::sort_parts() {
    sort(parts.begin(), parts.end(), [](const CComponent* a, const CComponent* b) { return a->order > b->order; });
}

// The parts may add to the list, so each loop looks at its length again. Left out: the byte at 0x0075AB38, which is set meanwhile. docs/entities.md
void CEntity::prepare_parts() {
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->prepare();
}

void CEntity::start_parts() {
    prepare_parts();
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->start();
}

void CEntity::pre_begin_play() {
    static const StringId kScript("CScriptComponent");
    CComponent* script = nullptr;
    for (uint32_t i = 0; i < parts.size(); ++i) {
        if (is_of(*parts[i], kScript))
            script = parts[i];                           // of two, only the last is told
        else
            parts[i]->pre_begin_play();
    }
    if (script) script->pre_begin_play();
}

void CEntity::begin_play() {
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->begin_play();
    is_new = false;
}

void CEntity::put_at(Vector3 to, bool corrected) {
    if (CComponent* const movement = way(Way::kMovement); movement && corrected) movement->correct_place(to);
    place.put_at(to);
    was_placed = true;
    for (const Way told : {Way::kMovement, Way::kInterpolation, Way::kModelUpdater, Way::kCollision})
        if (CComponent* const part = way(told)) part->placed(to);
    if (g_game && game_entities().m_player.get() == this) attack_turns().choose();
}

void CEntity::face(const Vector3& angles) {
    place.take_angles(angles);
    was_turned = true;
    for (const Way told : {Way::kMovement, Way::kAINavigation, Way::kInterpolation, Way::kPlayerInterpolation, Way::kModelUpdater, Way::kAnimation})
        if (CComponent* const part = way(told)) part->turned(angles);
}

void CEntity::turn(bool to_on) {
    if (on == to_on) return;
    on = to_on;
    if (!in_play()) return;
    for (uint32_t i = 0; i < parts.size(); ++i)
        if (parts[i]->is_enabled) to_on ? parts[i]->turned_on() : parts[i]->turned_off();
}

// Parts that come while the others are told aren't.
void CEntity::enter(ScenarioEntities* to) {
    if (group == to) return;
    ScenarioEntities* const from = group;
    while (from && !triggers_in.empty()) static_cast<CTriggerComponent*>(triggers_in.front()->way(Way::kTrigger))->let_go(*this);
    group = to;
    const bool wakes = waits_for_group && on;
    const uint32_t count = parts.size();
    for (uint32_t i = 0; i < count; ++i) {
        CComponent& part = *parts[i];
        if (from) part.left(*from);
        if (to) part.entered(*to);
        if (wakes && part.is_enabled) to ? part.turned_on() : part.turned_off();
    }
}

bool CEntity::is_out_of_view() const {
    const CComponent* part = way(Way::kModelUpdater);
    if (!part) part = way(Way::kBillboard);
    return part && part->is_out_of_view();
}

float CEntity::time_factor() const { return g_time_speed != 1.0f && drift_factor >= 0 ? drift_factor : g_time_speed; }

// A part with an interval steps once that has passed, by whole intervals.
void CEntity::step(EntityLists& lists, float delta) {
    if (is_going) return;
    if (seconds_left > 0) {
        seconds_left = canonical(seconds_left - delta);
        if (seconds_left <= 0) {
            seconds_left = -1.0f;
            lists.delete_later(*this);                   // its parts still step
        }
    }
    const bool out_of_view = is_out_of_view();
    steps_out_of_view = out_of_view ? steps_out_of_view + 1 : 0;
    // Left out: whether one without a model is in view (0x001BE718). It is taken to be.
    if (sleeps && may_wake && !(way(Way::kModelUpdater) && out_of_view)) sleeps = false;
    if (!sleeps) {
        const float now = lists.game_time();
        for (uint32_t i = 0; i < parts.size(); ++i) {
            CComponent& part = *parts[i];
            if (!part.is_enabled) continue;
            float passed = delta;
            if (part.interval == 0) {
                part.m14 = 1.0f;
            } else if (part.interval > 0) {
                const float since = canonical(part.m14 + delta);
                const int32_t times = crt::to_s32(since / part.interval);
                passed = canonical(static_cast<float>(times) * part.interval);
                part.m14 = canonical(since - passed);
                if (times <= 0) continue;
            } else {
                continue;
            }
            part.stepped_at = now;
            part.step(passed);
        }
    }
    owed = 0;
    ++steps_taken;
}

CComponent* CEntity::part(const StringId& wanted) const {
    for (CComponent* const part : parts)
        if (part->settings && part->settings->name == wanted) return part;
    return nullptr;
}

bool CEntity::push_script_field(lua_State* L, const StringId& wanted) {
    CComponent* const its = part(wanted);
    if (its) script::push_object(L, *its);
    return its != nullptr;
}

void CEntity::call(FunctionCall& given) {
    if (given.part.empty()) {
        for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->call(given);
        return;
    }
    CComponent* const named = part(given.part);
    if (named && !call_function(*named, given.function, given.arguments)) named->call(given);
}

void CEntity::make_kept_calls() {
    const bool used_before = mE4 != 0;
    if (used_before) {
        seconds_left = -1.0f;
        m118 = false;
        is_new = true;
        steps_taken = steps_out_of_view = 0;
        owed = 0;
        steps_always = sleeps = false;
        for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->renew();
        if (actor_class) take_numbers();
    }
    if (actor_class)
        for (const auto& settings : actor_class->parts)
            for (PartCall& told : settings->calls)
                if (used_before ? !told.lasts : told.skipped) told.call.arguments.move_to(told.start), call(told.call);
    ++mE4;
}

// The original also empties each part's own handles (its +0x04), before the entity's. Ours has none to a part: what holds one of a stored entity
// beyond its use must let go here. docs/entities.md, "The store"
void CEntity::put_away() {
    is_going = false;
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->put_away();
    m_link.renew();
}

void CEntity::show(bool visible) {
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->set_visible(visible);
}

namespace {

// As one of that name, with the calls that its file has for all. 0x001A8290, where none is taken out of the store
CEntity* make_new(EntityLists& lists, const char* name, CCharClass* of, uint8_t flags) {
    auto* const entity = new CEntity;
    entity->name = StringId(lists.free_name(name).c_str());
    if (flags & kListed) lists.m_waiting.push_back(entity);
    entity->waits_for_group = flags & kWaitsForGroup;
    entity->m118 = flags & kFlag118;
    entity->use_class(*of);
    for (const auto& settings : of->parts) {
        std::unique_ptr<CComponent> part = make_component(settings->component);
        if (!part) continue;
        part->stepped_at = lists.game_time();
        part->take_settings(settings.get(), false);
        entity->add(std::move(part));
    }
    entity->sort_parts();
    entity->start_parts();
    for (const auto& settings : of->parts)
        for (PartCall& told : settings->calls) {
            if (told.skipped) continue;
            told.call.arguments.move_to(told.start);
            entity->call(told.call);
        }
    // Left out: the class's sounds are loaded here (0x001B1A7C).
    if (flags & kBeginsPlay) entity->pre_begin_play();
    return entity;
}

bool can_be_made(const StringId& component) {
    const CClass* const type = class_table().find(component);
    return !type || type->code->create;
}

// Whether the part at hand as its AI is a CBossAIComponent (0x0078101C): that or one of those that derive from it. None is ported, so their names say it.
bool is_a_boss(const CEntity& entity) {
    static const StringId kAI("AI");
    static const StringId kBosses[] = {StringId("CBossAIComponent"), StringId("CBaseAlphaAIComponent"), StringId("CAlphaAIComponent"), StringId("CGammaAIComponent"),
                                       StringId("CZetaAIComponent"), StringId("COmegaAIComponent"), StringId("CArachnusAIComponent"), StringId("CArachnusBallAIComponent"),
                                       StringId("CManicMinerBotAIComponent"), StringId("CQueenAIComponent"), StringId("CRidleyAIComponent")};
    bool is_one = false;                             // the last of that name is the one at hand
    for (const auto& settings : entity.actor_class->parts)
        if (settings->name == kAI && can_be_made(settings->component)) is_one = std::find(std::begin(kBosses), std::end(kBosses), settings->component) != std::end(kBosses);
    return is_one;
}

}  // namespace

CEntity* make_entity(EntityLists& lists, const char* name, CCharClass* of, uint8_t flags) {
    if (!of) return nullptr;
    CEntity* entity;
    if (flags & kFromStore && g_entity_store && g_entity_store->has(of->name)) {
        entity = g_entity_store->take(of->name);
        if (!entity) {
            collect_script_garbage();
            return nullptr;
        }
        entity->m118 = flags & kFlag118;
        entity->waits_for_group = flags & kWaitsForGroup;
        if (is_a_boss(*entity)) lists.m_boss = entity;
    } else {
        entity = make_new(lists, name, of, flags);
    }
    if (!(flags & kStaysOff)) entity->turn(true);
    entity->put_at({0, 0, 0});
    entity->face({0, 0, 0});
    if (flags & kInScenario && lists.m_scenario) lists.m_scenario->add(entity);
    collect_script_garbage();
    return entity;
}

}  // namespace msr::game
