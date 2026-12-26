#include "game/world/actor_class_parts.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "game/data/file_reader.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/ai_navigation.h"
#include "game/world/attack_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/frozen_component.h"
#include "game/world/item_life.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"

namespace msr::game {
namespace {

// Components that aren't ported, so that the class table can't tell what they derive from, but whose part's class is. The table
// answers first, so a row does nothing once its component is ported.
struct Known {
    const char* component;
    const CClass* part;
};
constexpr const CClass* kPlain = &CCharClassComponent::s_class;
constexpr Known kKnown[] = {
    {"CADNMovementComponent", &CCharClassMovementComponent::s_class},
    {"CADNScannerUserComponent", kPlain},
    {"CArachnusBallMovement", &CCharClassEnemyMovement::s_class},
    {"CArachnusEnergyWaveMovement", &CCharClassProjectileMovement::s_class},
    {"CAudioComponent", kPlain},
    {"CBabyHatchlingCreationComponent", kPlain},
    {"CBabyHatchlingMovement", &CCharClassEnemyMovement::s_class},
    {"CBillboardCollisionComponent", &CCharClassCollisionComponent::s_class},
    {"CBillboardLifeComponent", kPlain},
    {"CBombMovement", &CCharClassWeaponMovement::s_class},
    {"CBombQueenMovement", &CCharClassWeaponMovement::s_class},
    {"CBossLifeComponent", &CCharClassEnemyLifeComponent::s_class},
    {"CCallbacksComponent", kPlain},
    {"CColliderTriggerComponent", kPlain},
    {"CDamageComponent", kPlain},
    {"CEnemyShieldComponent", kPlain},
    {"CEnergyWaveMovement", &CCharClassProjectileMovement::s_class},
    {"CEnergyWaveQueenMovement", &CCharClassProjectileMovement::s_class},
    {"CFactionComponent", kPlain},
    {"CFakePhysicsMovement", &CCharClassMovementComponent::s_class},
    {"CFireComponent", kPlain},
    {"CFleechSwarmEffectsComponent", kPlain},
    {"CFleechSwarmNavigationComponent", &CCharClassAINavigationComponent::s_class},
    {"CFleechSwarmSpawnPointComponent", kPlain},
    {"CFloorShockWaveComponent", kPlain},
    {"CGammaAttackComponent", &CCharClassAttackComponent::s_class},
    {"CGammaElectricPulse", kPlain},
    {"CGlowflyAnimationComponent", &CCharClassAnimationComponent::s_class},
    {"CGlowflyFrozenComponent", &CCharClassFrozenComponent::s_class},
    {"CGunComponent", kPlain},
    {"CGunzooMovement", &CCharClassEnemyMovement::s_class},
    {"CHazarousPoolComponent", kPlain},
    {"CHomingMovement", &CCharClassProjectileMovement::s_class},
    {"CInputComponent", kPlain},
    {"CInterpolationComponent", kPlain},
    {"CInventoryComponent", kPlain},
    {"CLarvaMetroidLifeComponent", &CCharClassEnemyLifeComponent::s_class},
    {"CManicMinerBotAttackComponent", &CCharClassAttackComponent::s_class},
    {"CMoheekAttackComponent", &CCharClassAttackComponent::s_class},
    {"CMorphBallMovement", &CCharClassMovementComponent::s_class},
    {"CMultiModelUpdaterComponent", &CCharClassModelUpdaterComponent::s_class},
    {"COmegaAttackComponent", &CCharClassAttackComponent::s_class},
    {"CPhaseDisplacementComponent", kPlain},
    {"CPickableItemComponent", kPlain},
    {"CPickableSpringBallComponent", kPlain},
    {"CPickableSuitComponent", kPlain},
    {"CPlayerLifeComponent", kPlain},
    {"CPowerBombMovement", &CCharClassWeaponMovement::s_class},
    {"CPowerBombQueenMovement", &CCharClassWeaponMovement::s_class},
    {"CPowerUpLifeComponent", &CCharClassItemLifeComponent::s_class},
    {"CQueenAttackComponent", &CCharClassAttackComponent::s_class},
    {"CQueenPlasmaArcAttackComponent", &CCharClassAttackComponent::s_class},
    {"CQueenPlasmaArcCollision", &CCharClassCollisionComponent::s_class},
    {"CQueenPlasmaArcComponent", kPlain},
    {"CReturnAreaSmartObjectComponent", kPlain},
    {"CRidleyAttackComponent", &CCharClassAttackComponent::s_class},
    {"CRidleyStormComponent", kPlain},
    {"CRockIcicleMovement", &CCharClassEnemyMovement::s_class},
    {"CSamusGunComponent", kPlain},
    {"CSamusModelUpdaterComponent", &CCharClassModelUpdaterComponent::s_class},
    {"CSamusMovement", &CCharClassMovementComponent::s_class},
    {"CScriptComponent", kPlain},
    {"CShockWaveComponent", kPlain},
    {"CSpawnGroupComponent", kPlain},
    {"CSpawnPointComponent", kPlain},
    {"CSpecialEnergyComponent", kPlain},
    {"CStalactiteMovement", &CCharClassProjectileMovement::s_class},
    {"CStartPointComponent", kPlain},
    {"CSuperMissileMovement", &CCharClassProjectileMovement::s_class},
    {"CTsumuriAcidDroolCollision", &CCharClassCollisionComponent::s_class},
    {"CTutorialAimingComponent", kPlain},
    {"CTutorialMissileAimingComponent", kPlain},
    {"CTutorialMissileComponent", kPlain},
    {"CWallfireFlameAttackComponent", &CCharClassAttackComponent::s_class},
    {"CWeightActivatedPlatformSmartObjectComponent", kPlain},
};

// What follows the settings of a part whose class isn't ported: letters as in 0x1D1054, and in brackets what comes as often as the
// number before it says. The parts that aren't here have settings alone.
struct Layout {
    const char* component;
    const char* layout;
};
constexpr Layout kLayouts[] = {
    {"CBeeSwarmControllerComponent", "[s][s][s]"},               // 0x00441B5C, as the next two
    {"CFlockingSwarmControllerComponent", "[s][s][s]"},
    {"CSwarmControllerComponent", "[s][s][s]"},
    {"CBillboardComponent", "s[siiibiif]s[sb[iii]]"},            // 0x004100B4
    {"CGrabComponent", "[sssfbbbbffffffffbbffffffffbb]"},        // 0x003B5FD4
    {"CSceneModelAnimationComponent", "[s[ss]]"},                // 0x00449040
};

const char* closing_bracket(const char* at) {
    for (int depth = 0;; ++at) {
        if (*at == '[') ++depth;
        if (*at == ']' && --depth == 0) return at;
    }
}

void pass(data::FileReader& from, const char* layout, const char* end) {
    for (; layout < end && from.good(); ++layout) {
        switch (*layout) {
            case 's': from.text(); break;
            case 'b': from.skip(1); break;
            case 'i': case 'f': from.skip(4); break;
            case '[': {
                const char* const last = closing_bracket(layout);
                const auto count = from.take<int32_t>();
                for (int32_t i = 0; i < count && from.good(); ++i) pass(from, layout + 1, last);
                layout = last;
            }
        }
    }
}

const CClass* part_named_after(const char* component) {
    return class_table().find(String((std::string("CCharClass") + (component[0] ? component + 1 : "")).c_str()));
}

// Null when it isn't ported.
const CClass* part_of(const char* component) {
    if (const CClass* record = class_table().find(String(component))) {
        for (; record; record = record->parent)
            if (const CClass* const part = part_named_after(record->name)) return part;
        return kPlain;
    }
    for (const Known& known : kKnown)
        if (std::strcmp(component, known.component) == 0) return known.part;
    return part_named_after(component);
}

}  // namespace

char setting_letter(const char* type) {
    static constexpr struct { const char* word; char letter; } kTypes[] = {
        {"float", 'f'}, {"int", 'i'}, {"bool", 'b'}, {"vec3", 'v'}, {"string", 's'},
    };
    for (const auto& known : kTypes)
        if (std::strcmp(type, known.word) == 0) return known.letter;
    return 0;
}

std::unique_ptr<CCharClassComponent> make_part(const char* component) {
    const CClass* const part = part_of(component);
    if (part && part->code->create && part->derives_from(&CCharClassComponent::s_class))
        return std::unique_ptr<CCharClassComponent>(static_cast<CCharClassComponent*>(part->code->create()));
    static std::set<std::string> named;
    if (named.insert(component).second)
        std::fprintf(stderr, "Settings kept as the file has them, as their class isn't ported: %s\n", component);
    const char* layout = "";
    for (const Layout& known : kLayouts)
        if (std::strcmp(component, known.component) == 0) layout = known.layout;
    return std::make_unique<UnportedPart>(layout);
}

void UnportedPart::read_settings(data::FileReader& from) {
    data::FileReader ahead = from;
    const auto count = ahead.take<int32_t>();
    for (int32_t i = 0; i < count && ahead.good(); ++i) {
        ahead.text();
        switch (setting_letter(ahead.text())) {
            case 'f': case 'i': ahead.skip(4); break;
            case 'b': ahead.skip(1); break;
            case 'v': ahead.skip(12); break;
            case 's': ahead.text(); break;
        }
    }
    pass(ahead, layout_, layout_ + std::strlen(layout_));
    if (!ahead.good()) return from.spoil();
    const data::Bytes all = from.bytes(ahead.at() - from.at());
    kept.assign(all.begin(), all.end());
}

std::string UnportedPart::text_setting(const char* name) const {
    data::FileReader from(data::Bytes(kept.data(), kept.size()));
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const bool found = std::strcmp(from.text(), name) == 0;
        switch (setting_letter(from.text())) {
            case 'f': case 'i': from.skip(4); break;
            case 'b': from.skip(1); break;
            case 'v': from.skip(12); break;
            case 's': if (const char* const text = from.text(); found && from.good()) return text;
        }
    }
    return "";
}

constinit CClass CCharClassModelUpdaterComponent::s_class =
    a_class<CCharClassModelUpdaterComponent, CCharClassComponent>("CCharClassModelUpdaterComponent");

// @ 0x0042FDE0
void CCharClassModelUpdaterComponent::declare(Declare<CCharClassModelUpdaterComponent>& d) {
    using C = CCharClassModelUpdaterComponent;
    d.field<&C::place_offset>("m_vInitPosWorldOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::angle_offset>("m_vInitAngWorldOffset", {0.0f, 0.0f, 0.0f});
}

constinit CClass CCharClassAnimationComponent::s_class = a_class<CCharClassAnimationComponent, CCharClassComponent>("CCharClassAnimationComponent");
void CCharClassAnimationComponent::declare(Declare<CCharClassAnimationComponent>&) {}   // @ 0x0040F5D0

void CCharClassAnimationComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const StringId animation(from.text());
        if (from.good()) brings.append(animation);
    }
}

void CCharClassAnimationComponent::after_reading() {
    for (const StringId& file : brings)
        if (g_shared_animations) g_shared_animations->load(file);
}

CCharClassAnimationComponent::~CCharClassAnimationComponent() {
    for (const StringId& file : brings)
        if (g_shared_animations) g_shared_animations->give_back(file);
}

constinit CClass CCharClassFXComponent::s_class = a_class<CCharClassFXComponent, CCharClassComponent>("CCharClassFXComponent");
void CCharClassFXComponent::declare(Declare<CCharClassFXComponent>&) {}   // @ 0x00395454

void CCharClassFXComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        Effect effect;
        effect.name = StringId(from.text());
        effect.m04 = from.take<int32_t>();
        effect.kind = from.take<int32_t>();
        if (from.good()) effects.append(effect);
    }
}

constinit CClass CCharClassCollisionComponent::s_class = a_class<CCharClassCollisionComponent, CCharClassComponent>("CCharClassCollisionComponent");

// @ 0x004110D4
void CCharClassCollisionComponent::declare(Declare<CCharClassCollisionComponent>& d) {
    d.field<&CCharClassCollisionComponent::size_added_at_spawn_point>("m_v3SpawnPointCollisionSizeInc", {0.0f, 0.0f, 0.0f});
}

void CCharClassCollisionComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    shapes.set(from.text());
    m44 = from.flag();
    m45 = from.flag();
}

constinit CClass CCharClassMenuAnimationChangeComponent::s_class =
    a_class<CCharClassMenuAnimationChangeComponent, CCharClassComponent>("CCharClassMenuAnimationChangeComponent");
void CCharClassMenuAnimationChangeComponent::declare(Declare<CCharClassMenuAnimationChangeComponent>&) {}   // @ 0x0044902C

}  // namespace msr::game
