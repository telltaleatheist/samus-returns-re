#include "game/world/ridley_storm.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/graphics/surroundings.h"
#include "game/math/interpolate.h"
#include "game/reflection/declare.h"
#include "game/world/entity_lists.h"
#include "game/world/placed_sound.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using crt::canonical;

constinit CClass CRidleyStormComponent::s_class = a_class<CRidleyStormComponent, CComponent>("CRidleyStormComponent");

void CRidleyStormComponent::declare(Declare<CRidleyStormComponent>& d) {
    using C = CRidleyStormComponent;
    d.field<&C::m_thunders_above>("m_fLightIntensitySoundThresHold", 0.95f);
    d.told<&C::add_light>("AddLight", "s");
    d.told<&C::remove_light>("RemoveLight", "s");
    d.told<&C::set_thunders>("SetSoundEnabled", "b");
    d.told<&C::add_lightning>("AddConstant", "ssis");
    d.told<&C::forget_lightnings>("ResetConstants", "");
}

namespace {

// The look that the level has now, from its beginning, which ends what the lightning did to it.
void look_again() {
    if (g_surroundings) choose_look(g_surroundings->m_name, true, false);
}

StringId read_name(MemoryStream& given) {
    char name[MemoryStream::kText + 1] = {};
    given.read_text(name);
    return StringId(name);
}

}  // namespace

void CRidleyStormComponent::add_light(MemoryStream& given) {
    const StringId light = read_name(given);
    if (std::ranges::find(m_lights, light) == m_lights.end()) m_lights.push_back(light);
    look_again();
}

void CRidleyStormComponent::remove_light(MemoryStream& given) {
    const auto at = std::ranges::find(m_lights, read_name(given));
    if (at != m_lights.end()) m_lights.erase(at);
    look_again();
}

void CRidleyStormComponent::add_lightning(MemoryStream& given) {
    char thunder[MemoryStream::kText + 1] = {};
    Lightning its;
    its.m_model = read_name(given);
    its.m_material = read_name(given);
    given.read(&its.m_color, 4);
    given.read_text(thunder);
    its.m_thunder.set(thunder);
    m_lightnings.push_back(std::move(its));
}

void CRidleyStormComponent::be_quiet() {
    for (Lightning& each : m_lightnings) {
        each.m_quiet_for = 0;
        const CEntity* const sounds = each.m_sounds.get();
        if (sounds && sounds->way(Way::kPositionalSound)) end_area_sound(each.m_sound, 0);
        each.m_sounds = {};
    }
}

void CRidleyStormComponent::set_thunders(MemoryStream& given) {
    uint8_t on = 0;
    given.read(&on, 1);
    if (m_thunders == (on != 0)) return;
    m_thunders = on != 0;
    if (!m_thunders) be_quiet();
}

void CRidleyStormComponent::turned_off() {
    for (const StringId& each : m_lights) {
        set_light_strength(each.hash(), 0);
        turn_level_thing(each, false);
    }
    be_quiet();
    look_again();
}

void CRidleyStormComponent::thunder(Lightning& which) {
    if (!which.m_sounds.get()) {
        if (!*which.m_thunder.c_str()) return;
        CEntity* const found = game_entities().find(StringId(which.m_thunder.c_str()), EntityLists::kAsScripts);
        if (!found) return;
        which.m_sounds = EntityHandle(found);
    }
    auto* const sounds = static_cast<CPositionalSoundComponent*>(which.m_sounds.get()->way(Way::kPositionalSound));
    if (!sounds) return;
    which.m_quiet_for = 1;
    which.m_sound = sounds->play_once();
}

void CRidleyStormComponent::light_up() const {
    constexpr Vector3 kSky{0.208f, 0.247f, 0.137f}, kDepth{1, 1, 1};
    const SurroundingsPreset* const look = look_there_is();
    if (!look) return;
    const float at = m_strength;
    g_drawer->set_depth_color({interpolate(look->m_depth_color[0], kDepth.x, at), interpolate(look->m_depth_color[1], kDepth.y, at), interpolate(look->m_depth_color[2], kDepth.z, at), g_drawer->m_depth_color[3]});
    g_drawer->m_sky = {interpolate(look->m_sky.x, kSky.x, at), interpolate(look->m_sky.y, kSky.y, at), interpolate(look->m_sky.z, kSky.z, at)};
}

void CRidleyStormComponent::step(float delta) {
    m_strength = 0;
    for (Lightning& each : m_lightnings) {
        const float* const color = scenery_color(each.m_model, each.m_material, uint32_t(each.m_color));
        if (!color) continue;
        const float strength = color[3];
        m_strength = m_strength > strength ? m_strength : strength;
        each.m_quiet_for = canonical(each.m_quiet_for - delta);
        if (each.m_quiet_for < 0) each.m_quiet_for = -1;
        if (m_thunders && strength > m_thunders_above && each.m_quiet_for <= 0) thunder(each);
    }
    for (const StringId& each : m_lights) set_light_strength(each.hash(), m_strength);
    if (m_lights.empty()) light_up();
}

}  // namespace msr::game
