#include "game/world/spawn_point.h"

#include <string>

#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"

namespace msr::game {

constinit CClass CSpawnPointComponent::s_class = a_class<CSpawnPointComponent, CComponent>("CSpawnPointComponent");
constinit CClass CFleechSwarmSpawnPointComponent::s_class = a_class<CFleechSwarmSpawnPointComponent, CSpawnPointComponent>("CFleechSwarmSpawnPointComponent");

namespace {
using Text = char[MemoryStream::kText + 1];
}

void CSpawnPointComponent::declare(Declare<CSpawnPointComponent>& d) {
    using C = CSpawnPointComponent;
    d.function<&C::activate>("Activate");
    d.function<&C::deactivate>("Deactivate");
    d.read_only<&C::group>("sSpawnGroup");
}

void CSpawnPointComponent::activate() { log_once("A call that does nothing yet, as spawning isn't ported: Activate"); }
void CSpawnPointComponent::deactivate() { log_once("A call that does nothing yet, as spawning isn't ported: Deactivate"); }

void CSpawnPointComponent::set_scenario_params(MemoryStream& given) {
    log_once("A spawn point makes nothing yet, as that isn't ported");
    CComponent::set_scenario_params(given);
    Text text;
    for (int i = 0; i < 2; ++i) given.read_text(text);   // the first is the spawn group's
    makes = StringId(*text ? text : "skeleton_light");
}

int32_t CSpawnPointComponent::call(FunctionCall& given) {
    static const StringId kCharClass("CharClass"), kNotYet[] = {StringId("MaxToGenerate"), StringId("NumGenerated"), StringId("StartAnimation"), StringId("SpawnOnFloor"),
                                                               StringId("OnBeforeGenerate"), StringId("OnEntityGenerated"), StringId("RenderDebug")};
    if (given.function == kCharClass && given.m30) {
        Text text;
        given.arguments.move_to(0);
        given.arguments.read_text(text);
        makes = StringId(text);
        return 1;
    }
    for (const StringId& name : kNotYet)
        if (given.function == name && given.m30) {
            log_once(std::string("A call that does nothing yet, as spawning isn't ported: ") + name.c_str());
            return 1;
        }
    return CComponent::call(given);
}

// Left out: the scenario's list of those that have something to make (its +0x2BC).
void CSpawnPointComponent::entered(ScenarioEntities&) {
    if (!makes.empty() && g_actor_classes) g_actor_classes->use(makes);
}

void CSpawnPointComponent::left(ScenarioEntities&) {
    if (!makes.empty() && g_actor_classes) g_actor_classes->let_go(makes);
}

}  // namespace msr::game
