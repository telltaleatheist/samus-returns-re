// The scene of a Metroid's death: where Samus and it are put, so that there is room for its camera, and that camera. docs/alpha.md, "The scene of its death".
#pragma once
#include <cstdint>

#include "game/math/vector3.h"
#include "game/script/arguments.h"
#include "game/world/boss_ai.h"

namespace msr::game {

class CEntity;

// Where both are to be.
struct DeathPlaces {
    static constexpr uint32_t k3dsSize = 0x20;
    bool m_from_afar = true;                         // +0x00, by the camera that comes from the fight's, else the one close by, which is there at once
    bool m_she_stays = false;                        // +0x01, until the DNA comes out
    Vector3 m_hers{0, 0, 0};                         // +0x04
    Vector3 m_its{0, 0, 0};                          // +0x10
    bool m_turns = false;                            // +0x1C, it turns around
};

// How they are there.
struct DeathFit {
    static constexpr uint32_t k3dsSize = 0x18;
    enum : uint32_t { kNear = 1, kFar = 2, kNoFloor = 4, kNotKnown = 8, kOtherCamera = 0x20, kNoRoom = 0x40 };   // nothing found sets 8

    bool m_is_good = false;                          // +0x00
    uint32_t m_problems = 0;                         // +0x04
    Vector3 m_apart{0, 0, 0};                        // +0x08, how far
    float m_side = 0;                                // +0x14, on which side of her it is: 1 right, -1 left
};

// How far apart they may be.
struct DeathRange {
    static constexpr uint32_t k3dsSize = 0x18;
    Vector3 m_least{0, 0, 0};                        // +0x00, of which only x is asked for, as of the next
    Vector3 m_most{0, 0, 0};                         // +0x0C
};

DeathRange death_range(const CEntity& her, const CEntity& creature);                       // @ 0x003C1274
DeathFit fit_of(const CEntity& creature, const DeathRange& range, const DeathPlaces& places, bool where_she_is);   // @ 0x003BFA68
bool has_floor(const DeathPlaces& places, bool where_she_is);                              // for her, there. @ 0x005BDC30
bool has_room_ahead(const CEntity& creature, const DeathPlaces& places);                   // the way that it looks. @ 0x005BE52C
// Of the level's landmarks for this the one that is best, with the creature where it is; without any the places as they are. @ 0x005BE8D4
DeathPlaces best_landmark(const CEntity& her, const char* group, const DeathRange& range, const DeathPlaces& now);
float score_of(const DeathRange& range, const DeathPlaces& now, const DeathPlaces& there); // @ 0x005BE6C8

// Finds the places. @ 0x003BE2E0, less what it ends with
bool find_places(const CEntity& her, const CEntity& creature, const char* group, DeathPlaces& places, DeathFit& fit);
// Puts it there, and her too unless she stays, and plays the camera. The rest of 0x003BF8FC
void show_death(CEntity& her, CEntity& creature, const DeathPlaces& places, const DeathFit& fit);
void move_her(CEntity& her, CEntity* creature, const DeathPlaces& places, const DeathFit& fit);   // and turns both. @ 0x003C05C0
void play_death_camera(CEntity& creature, const DeathPlaces& places);                      // @ 0x003C201C
// The parts of that: the camera, or null while another one of a death plays, and for a creature that isn't a boss; and how it is played.
const DeathCameras::Camera* next_death_camera(const CEntity& creature, const DeathPlaces& places);
script::Properties death_camera_options(const CEntity& creature, const DeathCameras::Camera& which);
// The same for one whose settings say all of it; `at_end`: a script's function, or empty for none. In 0x003C201C and 0x0037DE10
script::Properties death_camera_options(const DeathCameras& cameras, const DeathCameras::Camera& which, const std::string& at_end = {});

}  // namespace msr::game
