// Into a sub-area that needs other files: the picture fades to black, the files change, and it fades in again. Until then the player walks on, and can't
// be steered. docs/sub-areas.md, "Crossing".
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/world/level_music.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

constexpr float kFar = 80.0f;                    // at 0x00146048, 0x0015FD30: farther than this she is taken along
constexpr uint32_t kDarkSteps = 5;               // in 0x0015E330
constexpr float kSoundFade = 0.25f;              // seconds, at 0x0015E008 and 0x0015F8F4

int32_t bits(float x) { return std::bit_cast<int32_t>(x); }
float sign(float x) { return static_cast<float>((x > 0) - (x < 0)); }
float squared(const Vector3& v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
Vector3 less(const Vector3& a, const Vector3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

}  // namespace

// She loses no life from now on, until the new one comes.
void SubAreas::cross_faded() {
    m_crossing = Crossing::kFaded;
    end_music_before(m_now->m_area->m_name, m_now->m_setup);
    const Vector3 camera = stop_crossing_camera();
    guard_crossing_player(true);
    if (const CrossingPlayer her = crossing_player(); her.is_led && m_before->m_area->m_name != m_now->m_area->m_name) {
        deafen_crossing_player(true);
        lead_crossing_player(sign(her.place.x - camera.x));
        m_walk.angle = her.angles.y;
        m_walk.from = m_walk.farthest = her.place;
    }
    set_sound_volume(kSoundGroup0, 0.0f, kSoundFade);
    m_walk.steps_left = kDarkSteps;
    if (crossing_fade().is_out) return arrive();
    fade_crossing_out();
}

void SubAreas::step_faded() {
    if (const CrossingPlayer her = crossing_player(); her.is_there && squared(m_walk.from) != 0.0f) {
        const Vector3 at = her.place;
        const float far = squared(less(at, m_walk.from)), distance = std::sqrt(far);
        // She goes no more than so far, and never back.
        if (bits(distance) > bits(kFar))
            put_crossing_player(m_walk.farthest);
        else if (bits(distance) < bits(kFar)) {
            if (squared(m_walk.farthest) != 0.0f && !(squared(less(m_walk.farthest, m_walk.from)) <= far))
                put_crossing_player(m_walk.farthest);
            else
                m_walk.farthest = at;
        }
    }
    const CrossingFade fade = crossing_fade();
    if (fade.runs) return;
    if (!fade.is_out) {
        let_player_go();
        m_crossing = Crossing::kNone;
    } else if (m_walk.steps_left) {
        --m_walk.steps_left;
    } else {
        arrive();
    }
}

// Left out: the HUD chooses its alarm again (0x0014FE50), which ours does at each change of her energy.
void SubAreas::arrive() {
    const SubArea &from = *m_before->m_area, &to = *m_now->m_area;   // of a crossing that the camera begins meanwhile the script isn't told here
    const StringId &from_setup = m_before->m_setup, &to_setup = m_now->m_setup;
    guard_crossing_player(false);
    set_sound_volume(kSoundGroup0, 1.0f, kSoundFade);
    if (const CrossingPlayer her = crossing_player(); her.is_led && her.is_samus && from.m_name != to.m_name && squared(m_walk.farthest) != 0.0f) {
        free_crossing_player();
        const float x = her.stick_x, y = her.angles.y;
        face_crossing_player({her.angles.x, x == 0.0f ? m_walk.angle : crt::canonical(sign(x) * sign(y) * y), her.angles.z});
        const Vector3 way = less(her.place, m_walk.from);
        if (sign(x) == sign(way.x) && bits(std::sqrt(squared(way))) > bits(kFar)) put_crossing_player(m_walk.farthest);
        relax_crossing_player();
        m_walk = {.steps_left = m_walk.steps_left};
    }
    enter_surroundings(*m_now, true);
    m_before->turn_all(kAllSubAreaParts, false, true, m_now);
    change_sub_area_files(*this);
    m_now->turn_all(kAllSubAreaParts, true, false, m_before);
    for (const uint32_t name : differing_lights(true)) set_light_strength(name, 1);
    enter_surroundings(*m_now, true);
    start_crossing_camera();
    fade_crossing_in();
    script::call("CurrentScenario.OnSubAreaChange", {from.m_name.c_str(), from_setup.c_str(), to.m_name.c_str(), to_setup.c_str(), true});
    let_player_go();
    m_crossing = Crossing::kNone;
}

// FIX (bug): also at the end of each, when the level ends, and when a smooth one is begun meanwhile. docs/fixes.md
void SubAreas::let_player_go() {
    free_crossing_player();
    deafen_crossing_player(false);
    guard_crossing_player(false);
    set_sound_volume(kSoundGroup0, 1.0f, kSoundFade);
    m_walk = {};
}

}  // namespace msr::game
