// The parts of an animation tree: nodes that give a pose, and controls that bend a joint on top. docs/animation-trees.md.
#pragma once
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"

namespace msr { class NamedValues; }

namespace msr::game {

class AnimationPart;
class PlayedAnimation;
class AnimationHalves;
struct Action;
struct JointControl;
struct KeptAnimation;

// How an action is started; a caller may give any of them. Two bits more do nothing.
enum ActionFlag : uint32_t {
    kOnlyAfter = 0x01,      // it may also end one with a greater number, if that is the one it was started from
    kAgain = 0x02,          // whatever plays, the same action too
    kKeepsPlace = 0x04,     // it begins as far into it as the last one was
    kKeepsSeconds = 0x08,   // the same, in seconds
    kMirrors = 0x10,        // with one of these two: as far from its end
    kTurnsAlone = 0x20,     // its first joint doesn't turn with what it hangs from
    kOnlyRound = 0x200,     // only in place of one that repeats
    kUpdatesModel = 0x400,  // its model is brought up to date at once. CAnimationComponent::play
    kGoesOn = 0x800,        // with the time that the last one had left over
};

// An action asked for by its name.
struct ActionRequest {
    static constexpr uint32_t k3dsSize = 0x18;
    StringId name;                     // +0x00
    const Action* action = nullptr;    // +0x04, once it is found
    uint32_t flags = 0;                // +0x08
    float seconds = 0.0f;              // +0x0C, to pass over in; below 0: the action's own
    int32_t frame = 0;                 // +0x10
    StringId from;                     // +0x14, what was played where it was asked for
};

// When a node tells of something: the number that the original gives with it.
enum class ActionMoment : uint8_t { kEvent = 0, kSureEvent = 1, kStarted = 2, kCutShort = 3, kEnded = 4 };

int32_t frame_at(float seconds);                                            // the one it is in; so near the next that is it. Inline in many
float own_seconds(const Action& action, float start, float seconds);        // as its call "Anim Speed" makes them. @ 0x005E1498
float own_seconds(const AnimationTree* tree, const Action& action, float start, float seconds);   // and as what slows the player does. @ 0x005B3584

// vtable 0x006CEF34
class CAnimTreeElement : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00779EA8
    static void declare(Declare<CAnimTreeElement>& d);
    const CClass* get_class() const override { return &s_class; }

    // vtable +0x48. @ 0x002E4218
    virtual void begin(const AnimationTreeFile::Part& part, AnimationTree& tree);
    void take_arguments();                                                // each that the file has for it, in order. @ 0x001E1898
    virtual void set_text(const StringId& /*name*/, const char* /*to*/) {}   // vtable +0x2C. @ 0x002E4230
    virtual void set_flag(const StringId& /*name*/, bool /*to*/) {}          // vtable +0x30. @ 0x002E4234
    virtual void set_count(const StringId& /*name*/, int32_t /*to*/) {}      // vtable +0x34, no class has its own. @ 0x002E423C
    virtual void set_number(const StringId& /*name*/, float /*to*/) {}       // vtable +0x3C. @ 0x002E4238

    const AnimationTreeFile::Part* m_part = nullptr;   // +0x08
    AnimationTree* m_tree = nullptr;                   // +0x0C
    bool m_runs = false;                               // +0x10

 protected:
    virtual void make() {}      // vtable +0x4C: its share in the tree's player. @ 0x002E422C
    virtual void started() {}   // vtable +0x54. @ 0x002E4290
    virtual void stopped() {}   // vtable +0x58. @ 0x002E42A4
};

// vtable 0x006CC904
class CAnimTreeNode : public CAnimTreeElement {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x00779F28
    static void declare(Declare<CAnimTreeNode>& d);
    const CClass* get_class() const override { return &s_class; }

    void hang(CAnimTreeNode& node);                            // @ 0x001F2178
    virtual AnimationPart* pose_part() { return nullptr; }     // vtable +0x7C. @ 0x002A2A18
    virtual void set_share(float share, uint32_t of) { m_shares[of] = share; }   // vtable +0x68. @ 0x002A2A20

    void configure();                        // vtable +0x5C, by the file's arguments; then those that hang on it. @ 0x002A2A4C
    void reset();                            // vtable +0x60, to how it began, and those too. @ 0x002A2AA0
    void share_out();                        // to those too. One that gets a share starts, one that loses it stops. @ 0x001E1670
    void step(float seconds);                // vtable +0x64, while it runs. Then its shares are given out and those too step. @ 0x002A2B00

    CAnimTreeNode* m_parent = nullptr;       // +0x14
    std::vector<CAnimTreeNode*> m_nodes;     // +0x18, that hang on it
    std::vector<float> m_shares;             // +0x30, of each
    float m_share = 0.0f;                    // +0x48, its own in the whole

 protected:
    virtual void clear();                    // vtable +0x50. @ 0x001F215C
    virtual void share_at_first();           // vtable +0x74: all for the first. @ 0x002A2A30
    virtual void run(float seconds);         // vtable +0x78. @ 0x002A2934

 private:
    void give_share(uint32_t to);            // inline at 0x001E1670 and 0x002A2B00
};

// One that plays an animation. vtable 0x006CC98C, and 0x006CCA38 at +0x4C
class CAnimatedNode : public CAnimTreeNode {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x00779CB0
    static void declare(Declare<CAnimatedNode>& d);
    const CClass* get_class() const override { return &s_class; }
    void begin(const AnimationTreeFile::Part& part, AnimationTree& tree) override;   // @ 0x002D035C
    AnimationPart* pose_part() override;                                             // @ 0x002A3710
    void set_text(const StringId& name, const char* to) override;     // @ 0x002A3430: "Bone", "BoneHierarchy"
    void set_flag(const StringId& name, bool to) override;            // @ 0x002A355C: "Events", "RootMotion"
    void set_number(const StringId& name, float to) override;         // @ 0x002A3630: "EventsWeightThreshold"
    // The action's animation, passing over to it in that time. Flag 0x20: its first joint turns with what it hangs from.
    // vtable +0x8C. @ 0x002A372C
    virtual void play(float seconds, const Action& action, uint32_t flags);

    // Starts that action, if the node may take it. Of the answer, 1: it runs, 2: it took it, 4: that one is at play. vtable +0x70. @ 0x002A398C
    uint32_t play(ActionRequest& request);
    bool may_play(ActionRequest& request) const;                      // @ 0x00180C80
    void tell(ActionMoment when, int16_t kind, NamedValues* arguments);   // the second vtable's first. @ 0x005E3BD8
    void set_frame(float frame);                                      // vtable +0x90. @ 0x0058F1D4
    void action_stopped(const Action& action);                        // vtable +0x98. @ 0x003513D4
    void action_ended(const Action& action);                          // vtable +0x9C. @ 0x002A33D0
    void find_mover();                                                // whether it moves the whole creature. @ 0x002A3818

    // How far its action is. In action_clock.cpp. vtable 0x006CDF18
    struct Playing {                         // @ 0x002D0990
        static constexpr uint32_t k3dsSize = 0x38;
        void start(const Action* action, uint32_t flags, int32_t frame);   // @ 0x002D0764
        void begun(bool tells);              // @ 0x002D0488, inline in 0x002D0764
        void stop(bool keeps_time);          // the one after it goes on from there. @ 0x001A6618
        void forward(float seconds);         // @ 0x002D0620
        void back(float seconds);            // @ 0x002D0560
        // It is there. The events are told from the last on, or of that frame alone, or with neither not at all. @ 0x001F2420
        void set_time(float seconds, bool since_last, bool with_this, bool keeps_time);
        // Those of a frame; only_sure: those that are told even when the action is cut short. True: one of them started another action.
        bool tell_events(int32_t frame, bool only_sure);   // @ 0x001F2704

        float m04 = 0.0f;                    // +0x04, seconds that it waits; below 0: until it is told otherwise
        float m08 = 0.0f;                    // +0x08
        bool m0C = false;                    // +0x0C
        float m10 = 0.0f;                    // +0x10, seconds into it
        int32_t m14 = -1;                    // +0x14, the frame
        float m18 = 0.0f;                    // +0x18, the seconds before the last step
        float m1C = 0.0f;                    // +0x1C, what was left over at the end
        int32_t m20 = -1;                    // +0x20, the last event that was told,
        int32_t m24 = -1;                    // +0x24, of this frame
        const Action* m28 = nullptr;         // +0x28
        const Action* m2C = nullptr;         // +0x2C, the one before
        CAnimatedNode* m30 = nullptr;        // +0x30, the node itself
        ObjectRef m34;                       // +0x34, the same; in the original the node's second part, at +0x4C
    };

    float m50 = 0.0f;                        // +0x50, the share from which its action's events count
    bool m54 = true;                         // +0x54, it has that share
    bool m55 = true;                         // +0x55, its action's events count
    bool m56 = true;                         // +0x56, it may move the whole creature
    bool m57 = false;                        // +0x57, it does, its place
    bool m58 = false;                        // +0x58, and its turn
    Playing m_playing;                       // +0x5C
    StringId m94;                            // +0x94, the name its action was asked for by
    // +0x98 not kept, 4 bytes: what m34 shares with that second part (0x002A38E8)
    PlayedAnimation* m_animation = nullptr;  // +0x9C, in the tree's player; null in this class itself

 protected:
    void started() override;                 // @ 0x002D0488
    void stopped() override;                 // @ 0x002A3720
    void clear() override;                   // @ 0x002A340C
    void share_at_first() override {}        // @ 0x002A3718
    void run(float seconds) override;        // @ 0x002A3298
    // Its player starts over from the joints at rest. @ 0x0057DA0C
    void play(float seconds, KeptAnimation* animation, uint32_t flags);
};

// vtable 0x006D7AB4, and 0x006D7B60 at +0x4C
class CSkeletalAnimationNode : public CAnimatedNode {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0077A44C
    static void declare(Declare<CSkeletalAnimationNode>& d);
    const CClass* get_class() const override { return &s_class; }

 protected:
    void make() override;                    // @ 0x003B085C
};

// vtable 0x006DD72C, and 0x006DD7D8 at +0x4C
class CSimpleSkeletalAnimationNode : public CAnimatedNode {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0077A34C
    static void declare(Declare<CSimpleSkeletalAnimationNode>& d);
    const CClass* get_class() const override { return &s_class; }

 protected:
    void make() override;                    // @ 0x0041B06C
};

// vtable 0x006D8A30, and 0x006D8AE0 at +0x4C
class CSkeletalMultiAnimation : public CSkeletalAnimationNode {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x0077A4CC
    static void declare(Declare<CSkeletalMultiAnimation>& d);
    const CClass* get_class() const override { return &s_class; }
    using CSkeletalAnimationNode::play;
    void play(float seconds, const Action& action, uint32_t flags) override;   // @ 0x003BBF7C

    KeptAnimation* mA0 = nullptr;            // +0xA0, the one it chose
    float mA4 = 0.0f;                        // +0xA4, the seconds it was given to pass over in
    bool mA8 = false;                        // +0xA8, it has stepped since it was given the action

 protected:
    // Which of the action's animations. vtable +0xA4. @ 0x003BBECC
    virtual void choose(const Action& action);
    void run(float seconds) override;        // chooses again. @ 0x003BBDAC
};

// It chooses by where Samus aims, and whether her gun fires. vtable 0x006D8920, and 0x006D89D0 at +0x4C
class CSamusBaseAnimationNode : public CSkeletalMultiAnimation {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x0077A1A8
    static void declare(Declare<CSamusBaseAnimationNode>& d);
    const CClass* get_class() const override { return &s_class; }

    uint8_t m_aims = 0;                      // +0xA9, the Aim that its animation is for (game/world/aim_component.h)

 protected:
    void choose(const Action& action) override;   // @ 0x003BA7A8, with 0x003BAA74
};

// Samus's legs, and the rest of Samus. vtable 0x006CE9E4
class CNodeFilterNode : public CAnimTreeNode {
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static CClass s_class;   // @ 0x0077A128
    static void declare(Declare<CNodeFilterNode>& d);
    const CClass* get_class() const override { return &s_class; }
    AnimationPart* pose_part() override;     // @ 0x002DCCBC

    AnimationHalves* m_halves = nullptr;     // +0x4C, in the tree's player

 protected:
    void share_at_first() override;          // both have it all. @ 0x002DCCC4
    void make() override;                    // @ 0x002DC8E8
};

// vtable 0x006CEEC0
class CAnimTreeControl : public CAnimTreeElement {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00779E28
    CAnimTreeControl();
    ~CAnimTreeControl() override;
    static void declare(Declare<CAnimTreeControl>& d);
    const CClass* get_class() const override { return &s_class; }

    virtual void step(float seconds);          // vtable +0x5C. @ 0x002E40EC
    void turn_on();                            // vtable +0x60. @ 0x002E4194
    void turn_off();                           // vtable +0x64. @ 0x002E4000

    std::unique_ptr<JointControl> m_control;   // +0x14, in the tree's player; the original never frees it
    bool m18 = false;                          // +0x18, it turns itself off once m1C is over
    float m1C = 0.0f;                          // +0x1C, seconds

 protected:
    virtual void bend(float /*seconds*/) {}    // vtable +0x68. @ 0x002E40BC
    void started() override;                   // @ 0x002E40C0
    void stopped() override;                   // @ 0x002E40D8
};

// vtable 0x006CC2FC
class CBoneControl : public CAnimTreeControl {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x0077A0A8
    static void declare(Declare<CBoneControl>& d);
    const CClass* get_class() const override { return &s_class; }
    void set_text(const StringId& name, const char* to) override;   // @ 0x0025D134: "Bone", "Space"
    void set_flag(const StringId& name, bool to) override;          // @ 0x0025D2B0: "Translation", "Add"
    void step(float seconds) override;         // @ 0x0025D518

    // +0x20 not kept, 4 bytes: m_control again
    StringId m_joint;                          // +0x24
    float m28 = 0.0f;                          // +0x28, seconds in which it comes in
    float m2C = 0.0f;                          // +0x2C, and goes out
    bool m30 = false;                          // +0x30, it goes out; the constructor leaves it as it is
    float m34 = 0.0f;                          // +0x34, seconds since it began to
    float m38 = 0.0f;                          // +0x38, of so many
    bool m3C = false;                          // +0x3C, it still does

 protected:
    void started() override;                   // @ 0x0025D408
    void stopped() override;                   // @ 0x0025D498
    void fade(float seconds, bool out);        // inline in both
    void make() override;                      // @ 0x0025CFF8
};

// Turns a joint to a place, as a head to Samus. vtable 0x006D06C4
class CLookAtPosControl : public CBoneControl {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x0077A2C0
    static void declare(Declare<CLookAtPosControl>& d);
    const CClass* get_class() const override { return &s_class; }
    void set_text(const StringId& name, const char* to) override;   // @ 0x003160C0: "LookAxis", "UpAxis", and its parent's

    // From now on there, so fast; below 0: at m74. It is there at once while it doesn't show. @ 0x003163C0
    void look_at(const Vector3& place, float speed);

    float m40[6] = {};                         // +0x40, the place, and how far it has come toward it
    uint16_t m58 = 0;                          // +0x58, a LookAxis: the joint's that points there; the constructor leaves both as they are
    uint16_t m5A = 0;                          // +0x5A, and that points up
    float m5C[6] = {};                         // +0x5C: at 0 what is added to the place, at 3 a turn on top, at 4 and 5 how far up and down it may look, all in radians
    float m74 = 10.0f;                         // +0x74
    float m78 = 10.0f;                         // +0x78, how fast it comes toward the place, 0 for at once

 protected:
    void make() override;                      // @ 0x00315F70
    void bend(float seconds) override;         // @ 0x0031643C
};

}  // namespace msr::game
