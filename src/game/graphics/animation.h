// A model's animations at play: where each joint is at a frame, one animation passing over into the next. docs/models.md, "Animations at play".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/graphics/model_object.h"
#include "game/math/matrix.h"

namespace msr::resource {
struct AnimatedJoint;
struct AnimationTrack;
class AnimationFile;
}

namespace msr::game {

// Where a model's joints are, each in its parent.
class Pose {
 public:
    static constexpr uint32_t k3dsSize = 0x24;

    Matrix* find(uint32_t name);                       // @ 0x00551C00, 0x001ED094: the first with that hash, null for none
    void begin(const Skeleton& skeleton);              // inline in 0x001B8E68: every joint, where it is now

    std::vector<Matrix> m_places;                      // +0x04
    std::vector<uint32_t> m_names;                     // +0x08, the joints' names' hashes
    // +0x0C not kept, 24 bytes: how many, the room, and one to go through them by
};

// Vtable 0x6E7828.
struct AnimationObject : LoadedObject {
    static constexpr uint32_t k3dsSize = 0x20;

    const resource::AnimatedJoint* find(uint32_t name) const;   // @ 0x0021C5CC

    // +0x14 not kept, 8 bytes: one to go through its joints by
    const resource::AnimationFile* m_animation = nullptr;       // +0x1C, null when it was given something else

 private:
    void fill() override;                                       // @ 0x005520F8
};

// An animation as a thing of the scene has it.
struct LoadedAnimation {                               // @ 0x001B9690
    static constexpr uint32_t k3dsSize = 0x5C;

    LoadedAnimation() = default;
    ~LoadedAnimation() { set(nullptr); }               // @ 0x0019A08C
    void set(resource::Resource* resource);            // @ 0x001F82F4, with a use of it. The object it had goes at once, so nothing may play it any more

    std::unique_ptr<AnimationObject> m_object;         // +0x44
    float m_speed = 30.0f;                             // +0x4C, frames in a second
    float m_seconds = 0.0f;                            // +0x50, how long it is
    resource::Resource* m_resource = nullptr;          // +0x54
    int32_t m_frames = 0;                              // +0x58
};

class AnimationPlayer;

// One animation, being played. Vtable 0x6E8B88.
class PlayedAnimation {                                // @ 0x001D5DC4
 public:
    static constexpr uint32_t k3dsSize = 0x30;

    explicit PlayedAnimation(AnimationPlayer& player) : m_player(&player) {}
    virtual ~PlayedAnimation() = default;              // @ 0x0058F23C
    PlayedAnimation(const PlayedAnimation&) = delete;
    PlayedAnimation& operator=(const PlayedAnimation&) = delete;

    virtual void step(float seconds);                  // +0x14 @ 0x0058F070
    virtual void pose(Pose& pose);                     // +0x18 @ 0x0058F0D8, only the joints that it moves
    virtual void play(float seconds, AnimationObject* animation);   // +0x24 @ 0x0058ED60, from its first frame; `seconds` are for one that mixes
    void set_frame(float frame);                       // @ 0x0058F1DC
    void only(uint32_t joint);                         // @ 0x0058ED7C, with the others named so
    void only_from(uint32_t joint);                    // @ 0x0058EE84, and all that hang from it

    AnimationPlayer* m_player;                         // +0x04
    AnimationObject* m_animation = nullptr;            // +0x08
    float m_frame = 0.0f;                              // +0x0C
    float m_speed = 30.0f;                             // +0x10, frames in a second
    std::vector<uint32_t> m_only;                      // +0x14, joints' names' hashes; empty: all
    // +0x2C not kept, 1 byte: what works out a joint is given its address and doesn't look
    bool m_runs = false;                               // +0x2D
    bool m_turns_with_parent = false;                  // +0x2E, off: its first joint's turn doesn't count what the joint hangs from
};

// One that passes over into the next. Vtable 0x6E8B50.
class MixedAnimation : public PlayedAnimation {        // @ 0x001B9790
 public:
    static constexpr uint32_t k3dsSize = 0x88;

    using PlayedAnimation::PlayedAnimation;
    void step(float seconds) override;                 // @ 0x0058F028
    void pose(Pose& pose) override;                    // @ 0x0058E8C8
    void play(float seconds, AnimationObject* animation) override;   // @ 0x0058E874, passing over in that time; 0 or less: at once

    Pose m_last;                                       // +0x30, what it gave last
    Pose m_from;                                       // +0x54, and when the animation began
    float m_mixed = 0.0f;                              // +0x78, seconds of
    float m_mixes_for = 0.0f;                          // +0x7C
    float m_share = 1.0f;                              // +0x80, of the new one
    bool m_begins = false;                             // +0x84
};

// What moves the joints of one model. Vtable 0x6E8A90.
class AnimationPlayer {                                // @ 0x001D5B68, 0x001B9328
 public:
    static constexpr uint32_t k3dsSize = 0x90;

    // One that mixes joins it, and is its first.
    explicit AnimationPlayer(ModelObject& model);
    void step(float seconds);                          // +0x14 @ 0x006BD520
    void pose(Pose& pose);                             // +0x18 @ 0x0058E478
    // One step of the thing whose model it is, up to where its joints are settled. True: they must be. Inline in 0x001D5504
    bool move(Pose& pose, float seconds, bool held);

    std::vector<std::unique_ptr<PlayedAnimation>> m_animations;   // +0x20, all of which step. +0x08 has them again; only its first poses
    bool m_changed = true;                             // +0x38, the pose must be worked out again
    ModelObject* m_model;                              // +0x3C
    MixedAnimation* m_main;                            // +0x40
    // +0x44 not kept, 48 bytes: joints that don't pass over but jump. What fills it wasn't found
    // +0x74 not kept, 24 bytes: what else changes the pose after the animation. Nothing ported does
    bool m_starts_over = false;                        // +0x8C, from the joints at rest
};

// Every joint of the model is from then on where the pose has it, or at rest. The pose must stay where it is. @ 0x001D3AA4
void hang_in(ModelObject& model, Pose& pose);

float number_at(const resource::AnimationTrack& track, float frame);   // @ 0x0021EDF0
Matrix joint_at(const resource::AnimatedJoint& joint, float frame);    // @ 0x0021BDAC
// Each of `out` between where the two others have it. @ 0x0058E220
void mix(float share, Pose& out, Pose& from, Pose& to);

}  // namespace msr::game
