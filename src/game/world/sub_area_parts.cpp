// Entering a sub-area: its parts are turned on one after the other. docs/sub-areas.md.
#include "game/script/script_host.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

// Where the state keeps the name of a part's group; null for the walls.
constexpr StringId SubAreaState::*kOn[kSubAreaPartCount] = {nullptr, &SubAreaState::m_area_lights, &SubAreaState::m_lights, &SubAreaState::m_area_actors,
                                                           &SubAreaState::m_setup_actors, &SubAreaState::m_scenery, &SubAreaState::m_actors, &SubAreaState::m_blocks};

bool turn_group_of(SubAreaPart part, const StringId& name, bool on) {
    switch (part) {
        case kAreaActorsPart: case kSetupActorsPart: case kActorsPart: return turn_actor_group(name, on);
        case kBlocksPart: return turn_block_group(name, on);
        default: return turn_scenery_group(name, on);
    }
}

}  // namespace

bool SubAreaState::turn(SubAreaPart part, bool on, bool even_if_kept) {
    const uint32_t bit = 1u << part;
    if ((!even_if_kept && (m_kept & bit)) || ((m_is_on & bit) != 0) == on) return true;
    const SubAreaSetup* const its = setup();
    if (part == kWallsPart) {
        if (its && !its->m_walls.empty()) use_level_walls(its->m_walls);   // also when they are turned off
    } else {
        const StringId group = group_of_part(*m_area, its, part);
        if (!turn_group_of(part, group, on)) return false;
        this->*kOn[part] = on ? group : StringId();
        if (part == kActorsPart || part == kBlocksPart) settle_level_shapes();
    }
    m_is_on = on ? m_is_on | bit : m_is_on & ~bit;
    return true;
}

void SubAreaState::turn_all(uint32_t parts, bool on, bool even_if_kept) {
    for (uint32_t part = 0; part < kSubAreaPartCount; ++part)
        while ((parts & 1u << part) && !turn(static_cast<SubAreaPart>(part), on, even_if_kept)) {}
}

void SubAreas::turn_scenery_on() {
    if (!m_all_scenery) return;
    for (SubAreaState& state : m_states)
        for (const SubAreaPart part : {kSceneryPart, kAreaLightsPart, kLightsPart}) {
            state.turn_all(1u << part, true, true);
            state.m_kept |= 1u << part;
        }
}

void SubAreas::enter(SubAreaState& state, bool again) {
    if (m_now == &state && !again) return;
    m_before = m_now;
    m_now = &state;
    if (again || !camera_plays_file()) plan_sub_area_files(*this, state);
    else forget_plan();
    if (m_before) {
        if (m_before != &state) cross_sub_areas(*m_before, state);
        return;
    }
    enter_surroundings(state);
    change_sub_area_files(*this);
    state.turn_all(kAllSubAreaParts, true, false);
    script::call("CurrentScenario.OnSubAreaChange", {"", "", state.m_area->m_name.c_str(), state.m_setup.c_str(), true});
}

void SubAreas::follow_camera(const StringId& shape) {
    if (SubAreaState* const its = with_camera(shape)) enter(*its, false);
}

void SubAreas::hold_camera(const StringId& shape) {
    m_camera_held_in = shape;
    if (SubAreaState* const its = with_camera(shape); its && its != m_now) enter(*its, true);
    m_camera_is_held = true;
}

void SubAreas::let_camera_go() {
    m_camera_is_held = false;
    m_camera_held_in = StringId();
}

void SubAreas::set_camera_change(const CameraChange& change) {
    for (CameraChange& each : m_camera_changes)
        if (each.m_from == change.m_from && each.m_to == change.m_to) {
            each = change;
            return;
        }
    m_camera_changes.append(change);
}

CameraChange SubAreas::camera_change(const StringId& from, const StringId& to) const {
    for (const CameraChange& each : m_camera_changes)
        if (each.m_from == from && each.m_to == to) return each;
    return {};
}

void SubAreas::keep(const StringId& area, uint32_t parts, bool kept) {
    for (SubAreaState& state : m_states) {
        if (state.m_area->m_name != area) continue;
        parts &= kAllSubAreaParts;
        state.m_kept = kept ? state.m_kept | parts : state.m_kept & ~parts;
        if (!kept) state.turn_all(parts, &state == m_now, false);
        return;
    }
}

}  // namespace msr::game
