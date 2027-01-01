#include "game/world/actor_class_parts.h"

#include <cstring>
#include <memory>
#include <string>

#include "game/data/file_reader.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/movement.h"
#include "game/world/swarm_controller.h"

namespace msr::game {
namespace {

// Two components that aren't ported, so that the class table can't tell what they derive from, but whose part's class is. No actor file has one.
struct Known {
    const char* component;
    const CClass* part;
};
constexpr Known kKnown[] = {
    {"CFruitFlyControllerComponent", &CCharClassSwarmControllerComponent::s_class},
    {"CSteeringMovement", &CCharClassMovementComponent::s_class},
};

const CClass* part_named_after(const char* component) {
    return class_table().find(String((std::string("CCharClass") + (component[0] ? component + 1 : "")).c_str()));
}

const CClass& part_of(const char* component) {
    for (const Known& known : kKnown)
        if (std::strcmp(component, known.component) == 0) return *known.part;
    if (const CClass* const part = part_named_after(component)) return *part;
    const CClass* const record = class_table().find(String(component));
    for (const CClass* above = record ? record->parent : nullptr; above; above = above->parent)
        if (const CClass* const part = part_named_after(above->name)) return *part;
    return CCharClassComponent::s_class;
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

// FIX (A): for a class that is only a parent, as an AI's, or none of a part, the original writes through null.
std::unique_ptr<CCharClassComponent> make_part(const char* component) {
    const CClass& part = part_of(component);
    if (!part.code->create || !part.derives_from(&CCharClassComponent::s_class)) return std::make_unique<CCharClassComponent>();
    return std::unique_ptr<CCharClassComponent>(static_cast<CCharClassComponent*>(part.code->create()));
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
