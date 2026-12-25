// A level's scenery by name (.bmssd): its models, those that stand in many places, its lights, and groups of all three. docs/scenery.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/file_reader.h"
#include "game/math/vector3.h"

namespace msr::game {

struct SceneryFile {
    struct Model {                  // which stands where it was made
        StringId name;
        bool shown;
        // Two switches, a number and seven more follow, which nothing uses.
    };
    struct Place {
        Vector3 at, angles, scale;  // the angles in radians
    };
    struct Repeated {
        StringId name;
        std::vector<Place> places;
    };
    struct Light {                  // what it adds to the light of that name in the level's .bclgt
        StringId name;
        uint8_t flags[2];           // only the second is used, and for a point: 1, it falls on corners
        int32_t number;             // not used
        float strengths[2];         // DrawnLight::m_corner_strength_first and the next
        int32_t pulse;              // a LightPulse
        float pulse_numbers[4];     // from DrawnLight::m_pulse_speed on
    };
    enum Kind : uint32_t { kModel, kRepeated, kLight };
    struct Member {
        uint32_t kind;
        uint32_t id;                // a name's hash, or for kRepeated which of all the places, counted on from one model to the next
    };
    struct Group {
        StringId name;
        std::vector<Member> members;
    };

    std::vector<Model> models;
    std::vector<Repeated> repeated;
    std::vector<Light> lights;
    std::vector<Group> groups;
};

// The reading in 0x00195EA4. FIX (A): false for a file that ends too early, where the original reads on.
bool read_scenery_file(data::FileReader& from, SceneryFile& out);

}  // namespace msr::game
