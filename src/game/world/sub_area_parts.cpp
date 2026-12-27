// Entering a sub-area, and crossing from one into another: their parts are turned on and off one after the other. docs/sub-areas.md.
#include <bit>

#include "crt/arm_float.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

// Where the state keeps the name of a part's group; null for the walls.
constexpr StringId SubAreaState::*kOn[kSubAreaPartCount] = {nullptr, &SubAreaState::m_area_lights, &SubAreaState::m_lights, &SubAreaState::m_area_actors,
                                                           &SubAreaState::m_setup_actors, &SubAreaState::m_scenery, &SubAreaState::m_actors, &SubAreaState::m_blocks};

bool turn_group_of(SubAreaPart part, const StringId& name, bool on, const StringId* staying) {
    switch (part) {
        case kAreaActorsPart: case kSetupActorsPart: case kActorsPart: return turn_actor_group(name, on, staying);
        case kBlocksPart: return turn_block_group(name, on, staying);
        default: return turn_scenery_group(name, on, staying);
    }
}

}  // namespace

StringId SubAreaState::group_of(SubAreaPart part) const {
    const StringId& on = this->*kOn[part];
    return on.empty() ? group_of_part(*m_area, setup(), part) : on;
}

bool SubAreaState::turn(SubAreaPart part, bool on, bool even_if_kept, const SubAreaState* other) {
    const uint32_t bit = 1u << part;
    if ((!even_if_kept && (m_kept & bit)) || ((m_is_on & bit) != 0) == on) return true;
    const SubAreaSetup* const its = setup();
    if (part == kWallsPart) {
        if (its && !its->m_walls.empty()) use_level_walls(its->m_walls);   // also when they are turned off
    } else {
        const StringId group = group_of_part(*m_area, its, part);
        const StringId staying = other ? other->group_of(part) : StringId();
        // In a sub-area that was entered again the original has the two groups of part 6 the wrong way round.
        const bool swapped = part == kActorsPart && other && g_sub_areas && g_sub_areas->is_entered_again();
        if (!turn_group_of(part, swapped ? staying : group, on, !other ? nullptr : swapped ? &group : &staying)) return false;
        this->*kOn[part] = on ? group : StringId();
        if (part == kActorsPart || part == kBlocksPart) settle_level_shapes();
    }
    m_is_on = on ? m_is_on | bit : m_is_on & ~bit;
    return true;
}

void SubAreaState::turn_all(uint32_t parts, bool on, bool even_if_kept, const SubAreaState* other) {
    for (uint32_t part = 0; part < kSubAreaPartCount; ++part)
        while ((parts & 1u << part) && !turn(static_cast<SubAreaPart>(part), on, even_if_kept, other)) {}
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
    bool files_change = false;
    if (again || !camera_plays_file()) files_change = plan_sub_area_files(*this, state);
    else forget_plan();
    if (m_before) {
        if (files_change || m_preferred == Crossing::kFaded) return cross_faded();
        if (m_before == &state) return;
        const bool was_faded = m_crossing == Crossing::kFaded;
        cross_smoothly();
        // FIX (bug): she would stay deaf and the picture black. docs/fixes.md
        if (was_faded) let_player_go(), start_crossing_camera(), fade_crossing_in();
        return;
    }
    enter_surroundings(state, true);
    change_sub_area_files(*this);
    state.turn_all(kAllSubAreaParts, true, false);
    script::call("CurrentScenario.OnSubAreaChange", {"", "", state.m_area->m_name.c_str(), state.m_setup.c_str(), true});
}

// The one before stays on until the camera no longer sees it, or goes on into another one.
void SubAreas::cross_smoothly() {
    enter_surroundings(*m_now, false);
    m_crossing = Crossing::kSmooth;
    start_turning({0, m_now, m_before, true, false});
    step_turning();
    m_lights_going = differing_lights(false), m_lights_coming = differing_lights(true);
    m_lights_time = 0;
    fade_lights(0);
    script::call("CurrentScenario.OnSubAreaChange",
                 {m_before->m_area->m_name.c_str(), m_before->m_setup.c_str(), m_now->m_area->m_name.c_str(), m_now->m_setup.c_str(), false});
}

void SubAreas::start_turning(const Turning& what) {
    if (m_turning.state) m_turning.state->turn_all(kAllSubAreaParts, m_turning.on, m_turning.even_if_kept, m_turning.other);
    m_turning = what;
}

void SubAreas::step_turning() {
    while (m_turning.state) {
        if (!m_turning.state->turn(static_cast<SubAreaPart>(m_turning.part), m_turning.on, m_turning.even_if_kept, m_turning.other)) {
            if (m_turning.on && m_camera_change == 0.0f) m_camera_change = slow_camera();
            return;
        }
        if (++m_turning.part < kSubAreaPartCount) continue;
        m_camera_change = 0;
        m_turning = {};
    }
}

std::vector<uint32_t> SubAreas::differing_lights(bool coming) const {
    std::vector<uint32_t> names;
    for (const SubAreaPart part : {kAreaLightsPart, kLightsPart})
        add_differing_lights(m_before->group_of(part), group_of_part(*m_now->m_area, m_now->setup(), part), coming, names);
    return names;
}

void SubAreas::fade_lights(float seconds) {
    m_lights_time = crt::canonical(m_lights_time + seconds);
    const auto share_after = [this](float whole) {
        const float share = crt::canonical(m_lights_time / whole);
        return std::bit_cast<int32_t>(share) >= std::bit_cast<int32_t>(1.0f) ? 1.0f : share < 0.0f ? 0.0f : share;   // without a time it is over at once
    };
    const CTunableSubAreaManager& times = CTunableSubAreaManager::s_tunable;
    const float gone = share_after(times.max_lights_fade_out_time), come = share_after(times.max_lights_fade_in_time);
    for (const uint32_t name : m_lights_going) set_light_strength(name, crt::canonical(1.0f - gone));
    for (const uint32_t name : m_lights_coming) set_light_strength(name, come);
}

void SubAreas::step(float seconds) {
    if (m_crossing == Crossing::kSmooth) fade_lights(seconds);
    if (m_crossing == Crossing::kFaded) step_faded();
    step_turning();
}

void SubAreas::drop_crossing() {
    if (m_crossing == Crossing::kFaded) let_player_go();          // FIX (bug): the original leaves her deaf. docs/fixes.md
    m_crossing = Crossing::kNone;
    m_lights_going.clear(), m_lights_coming.clear();
    m_turning = {}, m_camera_change = 0;                          // FIX (A): the original keeps these, with what it turns of a sub-area that is gone
}

void SubAreas::leave_before() {
    if (m_crossing == Crossing::kSmooth) end_smooth(m_now);
}

// Back into the one before: it is all still on, so nothing is to be turned off.
void SubAreas::end_smooth(const SubAreaState* next) {
    if (m_before && m_before != next) start_turning({0, m_before, m_now, false, false});
    m_lights_time = 0;
    for (const uint32_t name : m_lights_going) set_light_strength(name, 0);
    for (const uint32_t name : m_lights_coming) set_light_strength(name, 1);
    m_lights_going.clear(), m_lights_coming.clear();
    m_crossing = Crossing::kNone;
}

bool SubAreas::follow_camera(const StringId& shape) {
    SubAreaState* const its = with_camera(shape);
    if (m_crossing == Crossing::kSmooth) end_smooth(its);
    if (m_crossing == Crossing::kFaded) let_player_go(), m_crossing = Crossing::kNone;
    if (its) enter(*its, false);
    return m_crossing == Crossing::kSmooth;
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

SubAreaState* SubAreas::find(const StringId& area) {
    for (SubAreaState& state : m_states)
        if (state.m_area->m_name == area) return &state;
    return nullptr;
}

void SubAreas::turn_area(const StringId& area, bool on, bool even_if_kept) {
    if (SubAreaState* const its = find(area)) its->turn_all(kAllSubAreaParts, on, even_if_kept);
}

// Of the lights that belong to the sub-area those of the old setup go first; of all else the new comes first.
void SubAreas::change_parts(SubAreaState& state, const SubAreaSetup* from, const SubAreaSetup* to) {
    for (uint32_t i = 0; i < kSubAreaPartCount; ++i) {
        const auto part = static_cast<SubAreaPart>(i);
        if (!(state.m_is_on & 1u << i)) continue;
        if (part == kWallsPart) {
            if (to && !to->m_walls.empty()) use_level_walls(to->m_walls);
            continue;
        }
        const StringId old = group_of_part(*state.m_area, from, part), now = group_of_part(*state.m_area, to, part);
        if (old == now) continue;
        const auto comes = [&] { while (!turn_group_of(part, now, true, &old)) {} };
        const auto goes = [&] { while (!turn_group_of(part, old, false, &now)) {} };
        part == kAreaLightsPart ? (goes(), comes()) : (comes(), goes());
        state.*kOn[i] = now;
    }
}

// FIX (A): the original reads through null for a setup that the sub-area hasn't, one that is left or one that comes.
void SubAreas::change_setup(const StringId& area, const StringId& setup, bool kept, bool enters_again) {
    SubAreaState* const its = find(area);
    if (!its || its->m_setup == setup) return;
    const StringId before = its->m_setup;
    its->m_setup = setup;
    if (kept) keep_setup(its->m_area->m_setup_key, setup);
    const SubAreaSetup* const old = before.empty() ? nullptr : its->m_area->find(before);
    if (its == m_now) {
        enter_surroundings(*its, false, true);
        if (enters_again) enter(*its, true);
        else if (old) change_parts(*its, old, its->m_area->find(setup));
    }
    if (old)
        for (const StringId& camera : old->m_cameras) stop_camera_shape(camera);
    const SubAreaSetup* const now = its->setup();
    if (!now) return;
    if (!now->m_cameras_wait) {
        for (const StringId& camera : now->m_cameras) use_camera_shape(camera);
        settle_camera_shapes();
    }
    if (its != m_now || !now->m_cameras_wait) return;
    const StringId region = camera_region();                      // it may belong to another sub-area now
    if (region.empty()) return;
    SubAreaState* next = with_camera(region);
    if (!next)
        if (const StringId other = other_camera_region(); !other.empty()) next = with_camera(other);
    if (next) enter(*next, false);
}

void SubAreas::keep(const StringId& area, uint32_t parts, bool kept) {
    for (SubAreaState& state : m_states) {
        if (state.m_area->m_name != area) continue;
        parts &= kAllSubAreaParts;
        state.m_kept = kept ? state.m_kept | parts : state.m_kept & ~parts;
        if (kept) return;
        const bool on = &state == m_now || (m_crossing != Crossing::kNone && &state == m_before);
        state.turn_all(parts, on, false, on ? nullptr : m_now);
        return;
    }
}

}  // namespace msr::game
