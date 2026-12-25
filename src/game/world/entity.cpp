#include "game/world/entity.h"

#include "game/base/sort.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/samus_tunables.h"

namespace msr::game {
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

// Nothing is of a class that isn't ported.
bool is_of(const CComponent& part, const StringId& component) {
    const CClass* const type = class_table().find(component);
    return type && is_a(part, type);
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

// Null when the original has no such component. One that isn't ported is an empty part.
std::unique_ptr<CComponent> make_component(const StringId& component) {
    const CClass* const type = class_table().find(component);
    if (!type) return std::make_unique<UnportedComponent>(component);
    if (!type->code->create) return nullptr;
    std::unique_ptr<CTypedObject> made(type->code->create());
    if (!made || !is_a(*made, &CComponent::s_class)) return nullptr;
    return std::unique_ptr<CComponent>(static_cast<CComponent*>(made.release()));
}

}  // namespace

CEntity::~CEntity() {
    while (!parts.empty()) {
        CComponent* const first = parts[0];
        for (CComponent*& way : ways)                    // @ 0x0020A184
            if (way == first) way = nullptr;
        parts.remove_at(0);
        delete first;
    }
    if (actor_class) --actor_class->users;               // @ 0x00184500
}

void CEntity::use_class(CCharClass& of) {
    actor_class = &of;
    ++of.users;                                          // @ 0x001E1F38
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

void CEntity::sort_parts() {
    sort(parts.begin(), parts.end(), [](const CComponent* a, const CComponent* b) { return a->order > b->order; });
}

// The parts may add to the list, so each loop looks at its length again.
void CEntity::start_parts() {
    // Left out: the byte at 0x0075AB38, which is set during this first loop. docs/entities.md
    for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->prepare();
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

void CEntity::turn(bool to_on) {
    if (on == to_on) return;
    on = to_on;
    if (!in_play()) return;
    for (uint32_t i = 0; i < parts.size(); ++i)
        if (parts[i]->is_enabled) to_on ? parts[i]->turned_on() : parts[i]->turned_off();
}

CComponent* CEntity::part(const StringId& wanted) const {
    for (CComponent* const part : parts)
        if (part->settings && part->settings->name == wanted) return part;
    return nullptr;
}

void CEntity::call(FunctionCall& given) {
    if (given.part.empty()) {
        for (uint32_t i = 0; i < parts.size(); ++i) parts[i]->call(given);
        return;
    }
    CComponent* const named = part(given.part);
    if (named && !call_function(*named, given.function, given.arguments)) named->call(given);
}

std::unique_ptr<CEntity> make_entity(const StringId& name, CCharClass* of, uint8_t flags) {
    if (!of) return nullptr;
    auto entity = std::make_unique<CEntity>();
    entity->name = name;
    entity->waits_for_group = flags & kWaitsForGroup;
    entity->m118 = flags & kFlag118;
    entity->use_class(*of);
    for (const auto& settings : of->parts) {
        std::unique_ptr<CComponent> part = make_component(settings->component);
        if (!part) continue;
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
    if (!(flags & kStaysOff)) entity->turn(true);
    // Left out: it is put at 0, 0, 0 and turned to 0, 0, 0, where it is already, which its parts are told (0x001D73E0, 0x001D7200).
    collect_script_garbage();
    return entity;
}

}  // namespace msr::game
