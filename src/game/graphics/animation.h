// A model's animations at play: where each joint is at a frame, one animation passing over into the next. docs/models.md, "Animations at play".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/graphics/model_object.h"
#include "game/math/matrix.h"

namespace msr::resource {
class ResourceManager;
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

// An animation as a thing that the scene keeps: one that isn't its model's own, but comes by a name in an actor file.
struct KeptAnimation {                                 // @ 0x00212B64
    static constexpr uint32_t k3dsSize = 0x6C;

    // The animation in that file, null when it can't be loaded. Without a name it is one that holds nothing. Inline at 0x00209DBC and 0x0021DB78
    static std::unique_ptr<KeptAnimation> load(resource::ResourceManager& resources, const StringId& file);
    KeptAnimation() = default;
    ~KeptAnimation();                                  // inline at 0x0013D1D8
    KeptAnimation(const KeptAnimation&) = delete;
    KeptAnimation& operator=(const KeptAnimation&) = delete;

    resource::Resource* m_resource = nullptr;          // +0x00, with the use that loading it is
    // +0x04 not kept, 12 bytes: what kind of a thing it is, a mark, and itself again
    LoadedAnimation m_animation;                       // +0x10
};

class AnimationPlayer;

// What has a part in the pose: an animation, or several of these put together.
class AnimationPart {
 public:
    static constexpr uint32_t k3dsSize = 0x08;

    explicit AnimationPart(AnimationPlayer* player) : m_player(player) {}
    virtual ~AnimationPart() = default;
    AnimationPart(const AnimationPart&) = delete;
    AnimationPart& operator=(const AnimationPart&) = delete;

    virtual void step(float /*seconds*/) {}            // +0x14 @ 0x006BCDA0
    virtual void pose(Pose& pose) = 0;                 // +0x18
    virtual bool add(AnimationPart* /*part*/) { return false; }   // +0x1C @ 0x006BCD98

    AnimationPlayer* m_player;                         // +0x04, which owns it
};

// Several, in their order. Vtable 0x6E8AC0.
class AnimationGroup : public AnimationPart {
 public:
    static constexpr uint32_t k3dsSize = 0x20;

    using AnimationPart::AnimationPart;
    bool add(AnimationPart* part) override;            // @ 0x006BD244

    std::vector<AnimationPart*> m_parts;               // +0x08
};

// Two, each for its own joints: the legs and the rest. Vtable 0x6E8B20.
class AnimationHalves : public AnimationGroup {        // inline at 0x002DC8E8
 public:
    static constexpr uint32_t k3dsSize = 0x20;

    using AnimationGroup::AnimationGroup;
    void pose(Pose& pose) override;                    // @ 0x0058E80C, one after the other
};

// What bends one joint after the animations. Vtable 0x6E89C0.
struct JointControl {                                  // @ 0x0058E088
    static constexpr uint32_t k3dsSize = 0x58;

    enum Space : uint16_t { kWorld = 1, kLocal = 2, kModel = 3 };   // only kWorld makes a difference
    void bend(Pose& pose) const;                       // @ 0x0058DC14

    float m04 = 0.0f;                                  // +0x04, its share; at 0 or less it is passed over
    AnimationPlayer* m_player = nullptr;               // +0x08
    Matrix m0C = scale_matrix(1, 1, 1);                // +0x0C, where it puts the joint
    int32_t m4C = -1;                                  // +0x4C, the joint's name's hash
    uint16_t m_space = 0;                              // +0x50, what m0C counts from; not set by the constructor
    bool m52 = true;                                   // +0x52, off: the joint stays in its place and only turns
    bool m53 = false;                                  // +0x53, on top of how the joint is
};

// One animation, being played. Vtable 0x6E8B88.
class PlayedAnimation : public AnimationPart {         // @ 0x001D5DC4
 public:
    static constexpr uint32_t k3dsSize = 0x30;

    explicit PlayedAnimation(AnimationPlayer& player) : AnimationPart(&player) {}   // its destructor: 0x0058F23C

    void step(float seconds) override;                 // @ 0x0058F070
    void pose(Pose& pose) override;                    // @ 0x0058F0D8, only the joints that it moves
    virtual void play(float seconds, AnimationObject* animation);   // +0x24 @ 0x0058ED60, from its first frame; `seconds` are for one that mixes
    void set_frame(float frame);                       // @ 0x0058F1DC
    void only(uint32_t joint);                         // @ 0x0058ED7C, with the others named so
    void only_from(uint32_t joint);                    // @ 0x0058EE84, and all that hang from it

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

struct ModelMotion;

// What moves the joints of one model. Vtable 0x6E8A90.
class AnimationPlayer : public AnimationGroup {
 public:
    static constexpr uint32_t k3dsSize = 0x90;

    AnimationPlayer() : AnimationGroup(nullptr) {}     // @ 0x001D5B68, without any and for no model yet
    ~AnimationPlayer() override;                       // FIX (A): what it moves forgets it
    explicit AnimationPlayer(ModelObject& model);      // inline at 0x001B9328: one that mixes joins it, and is its first
    void step(float seconds) override;                 // @ 0x006BD520
    void pose(Pose& pose) override;                    // @ 0x0058E478
    template <class T> T* own(std::unique_ptr<T> part) {   // inline at 0x001B9328, 0x003B085C and 0x002DC8E8
        T* const kept = part.get();
        kept->m_player = this;
        m_animations.push_back(std::move(part));
        return kept;
    }
    // One step of the thing whose model it is, up to where its joints are settled. True: they must be. Inline in 0x001D5504
    bool move(Pose& pose, float seconds, bool held);

    std::vector<std::unique_ptr<AnimationPart>> m_animations;   // +0x20, all of which step. Of those in m_parts only the first poses
    bool m_changed = true;                             // +0x38, the pose must be worked out again
    ModelObject* m_model = nullptr;                    // +0x3C
    MixedAnimation* m_main = nullptr;                  // +0x40, null in a tree's
    // +0x44 not kept, 48 bytes: joints that don't pass over but jump. What fills it wasn't found
    std::vector<JointControl*> m_controls;             // +0x74
    bool m_starts_over = false;                        // +0x8C, from the joints at rest
    ModelMotion* m_motion = nullptr;                   // ours alone: what has it, when that isn't its owner
};

// Every joint of the model is from then on where the pose has it, or at rest. The pose must stay where it is. @ 0x001D3AA4
void hang_in(ModelObject& model, Pose& pose);

float number_at(const resource::AnimationTrack& track, float frame);   // @ 0x0021EDF0
Matrix joint_at(const resource::AnimatedJoint& joint, float frame);    // @ 0x0021BDAC
// From the one frame to the other, as seen from the first: its place, its turn or both. Its turn alone when neither is asked for. @ 0x0057DBF8
Matrix joint_moves(const resource::AnimatedJoint& joint, float from, float to, bool place, bool turn);
// Each of `out` between where the two others have it. @ 0x0058E220
void mix(float share, Pose& out, Pose& from, Pose& to);

}  // namespace msr::game
