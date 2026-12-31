// A file that moves the camera, as the scene keeps it, and how the camera stands in it at a time. docs/scene.md, "A file that moves the camera".
#pragma once
#include <cstdint>
#include <memory>

#include "game/math/vector3.h"

namespace msr {
class StringId;
}
namespace msr::resource {
class CameraAnimationFile;
class Resource;
class ResourceManager;
}

namespace msr::game {

struct KeptCameraAnimation {                           // @ 0x001958E8
    static constexpr uint32_t k3dsSize = 0x8C;
    static constexpr float kFrames = 30.0f;            // +0x7C, in a second

    // The one in that file, null when it can't be loaded. Without a name it is one that holds nothing. Inline at 0x00185954, with 0x00199C94
    static std::unique_ptr<KeptCameraAnimation> load(resource::ResourceManager& resources, const StringId& file);
    KeptCameraAnimation() = default;
    ~KeptCameraAnimation();                            // @ 0x001735CC
    KeptCameraAnimation(const KeptCameraAnimation&) = delete;
    KeptCameraAnimation& operator=(const KeptCameraAnimation&) = delete;

    // Where the camera is and looks, how high it sees and how it is rolled, both in radians. Past the last camera of the file nothing is set.
    // @ 0x005E0F4C, 0x001720A8
    void at(float seconds, uint32_t which, Vector3& place, Vector3& target, float& field, float& roll) const;
    // What is up for the camera there, one long. @ 0x005E0EC4, a part
    void up_at(float seconds, uint32_t which, Vector3& up) const;

    resource::Resource* m_resource = nullptr;          // +0x00, with the use that loading it is
    // +0x04 not kept, 12 bytes: what kind of a thing it is, a mark, and itself again
    const resource::CameraAnimationFile* m_file = nullptr;   // +0x54, a list with a copy of each camera's numbers in the original
    float m_seconds = 0;                               // +0x80, how long the first camera's is, whichever is played
};

}  // namespace msr::game
