// The parts of an animation tree: nodes that give a pose, and controls that bend a joint on top. docs/animation-trees.md.
#pragma once
#include <memory>
#include <vector>

#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"

namespace msr::game {

class AnimationPart;
class PlayedAnimation;
class AnimationHalves;
struct JointControl;

// vtable 0x006CEF34
class CAnimTreeElement : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00779EA8
    static void declare(Declare<CAnimTreeElement>& d);
    const CClass* get_class() const override { return &s_class; }

    // vtable +0x48. @ 0x002E4218
    virtual void begin(const AnimationTreeFile::Part& part, AnimationTree& tree);

    const AnimationTreeFile::Part* m_part = nullptr;   // +0x08
    AnimationTree* m_tree = nullptr;                   // +0x0C
    bool m_runs = false;                               // +0x10

 protected:
    virtual void make() {}   // vtable +0x4C: its share in the tree's player. @ 0x002E422C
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

    CAnimTreeNode* m_parent = nullptr;       // +0x14
    std::vector<CAnimTreeNode*> m_nodes;     // +0x18, that hang on it
    std::vector<float> m_shares;             // +0x30, of each
    float m_share = 0.0f;                    // +0x48, its own in the whole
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

    // How it plays. vtable 0x006CDF18
    struct Playing {                         // @ 0x002D0990
        static constexpr uint32_t k3dsSize = 0x38;
        float m04 = 0.0f;                    // +0x04
        float m08 = 0.0f;                    // +0x08
        bool m0C = false;                    // +0x0C
        float m10 = 0.0f;                    // +0x10
        int32_t m14 = -1;                    // +0x14
        float m18 = 0.0f;                    // +0x18
        float m1C = 0.0f;                    // +0x1C
        int32_t m20 = -1;                    // +0x20
        int32_t m24 = -1;                    // +0x24
        void* m28 = nullptr;                 // +0x28
        void* m2C = nullptr;                 // +0x2C
        CAnimatedNode* m30 = nullptr;        // +0x30, the node itself
        ObjectRef m34;                       // +0x34, the same; in the original the node's second part, at +0x4C
    };

    float m50 = 0.0f;                        // +0x50
    bool m54 = true;                         // +0x54
    bool m55 = true;                         // +0x55
    bool m56 = true;                         // +0x56
    bool m57 = false;                        // +0x57
    bool m58 = false;                        // +0x58
    Playing m_playing;                       // +0x5C
    StringId m94;                            // +0x94
    // +0x98 not kept, 4 bytes: what m34 shares with that second part (0x002A38E8)
    PlayedAnimation* m_animation = nullptr;  // +0x9C, in the tree's player; null in this class itself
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

    void* mA0 = nullptr;                     // +0xA0
    float mA4 = 0.0f;                        // +0xA4
    bool mA8 = false;                        // +0xA8
};

// vtable 0x006D8920, and 0x006D89D0 at +0x4C
class CSamusBaseAnimationNode : public CSkeletalMultiAnimation {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x0077A1A8
    static void declare(Declare<CSamusBaseAnimationNode>& d);
    const CClass* get_class() const override { return &s_class; }

    bool mA9 = false;                        // +0xA9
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

    std::unique_ptr<JointControl> m_control;   // +0x14, in the tree's player; the original never frees it
    bool m18 = false;                          // +0x18
    float m1C = 0.0f;                          // +0x1C
};

// vtable 0x006CC2FC
class CBoneControl : public CAnimTreeControl {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x0077A0A8
    static void declare(Declare<CBoneControl>& d);
    const CClass* get_class() const override { return &s_class; }

    // +0x20 not kept, 4 bytes: m_control again
    StringId m_joint;                          // +0x24
    float m28 = 0.0f;                          // +0x28
    float m2C = 0.0f;                          // +0x2C
    // +0x30 not kept, 4 bytes: the constructor leaves it out
    float m34 = 0.0f;                          // +0x34
    float m38 = 0.0f;                          // +0x38
    bool m3C = false;                          // +0x3C

 protected:
    void make() override;                      // @ 0x0025CFF8
};

// Turns a joint to a place, as a head to Samus. vtable 0x006D06C4
class CLookAtPosControl : public CBoneControl {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x0077A2C0
    static void declare(Declare<CLookAtPosControl>& d);
    const CClass* get_class() const override { return &s_class; }

    float m40[6] = {};                         // +0x40
    // +0x58 not kept, 4 bytes: the constructor leaves it out
    float m5C[6] = {};                         // +0x5C
    float m74 = 10.0f;                         // +0x74
    float m78 = 10.0f;                         // +0x78

 protected:
    void make() override;                      // @ 0x00315F70
};

}  // namespace msr::game
