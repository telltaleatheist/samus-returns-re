// A thing's animation tree: the parts its file names, put together. docs/animation-trees.md.
#pragma once
#include <deque>
#include <memory>
#include <vector>

#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"

namespace msr::game {

// vtable 0x006E09EC
class AnimationTree : public CAnimTreeNode {
 public:
    static constexpr uint32_t k3dsSize = 0x14C;

    // Nodes that go by one name when an animation is asked for.
    struct Named {                                   // @ 0x00203B54
        static constexpr uint32_t k3dsSize = 0x1C;
        std::vector<CAnimatedNode*> nodes;           // +0x00
        StringId name;                               // +0x18
    };

    // FIX (A): what is of a class that isn't ported, or not of the right kind, is left out and named in the log once, and with it
    // what hangs there. The original reads through null. @ 0x001EA0BC
    explicit AnimationTree(const AnimationTreeFile& file);
    ~AnimationTree() override;                       // @ 0x002A2BFC

    CAnimTreeNode* node(const StringId& name) const;   // inline at 0x001EA0BC, 0x001F9E40

    // +0x4C not kept, 4 bytes: whose it is, not ported
    std::unique_ptr<AnimationPlayer> m_player;       // +0x50
    // +0x54 not kept, 24 bytes: a list with room for two, of 16 bytes each; empty here
    OrderedTable<StringId, CAnimTreeNode*> m_by_name;   // +0x6C
    std::vector<std::unique_ptr<CBoneControl>> m_controls;   // +0x9C
    std::vector<CAnimatedNode*> m_animated;          // +0xB4
    std::vector<std::unique_ptr<Named>> m_named;     // +0xCC
    // +0xE4 not kept, 24 bytes: a list of things it owns; empty here
    const AnimationTreeFile* m_file;                 // +0xFC
    uint32_t m100 = 0x1F;                            // +0x100
    Matrix m104 = scale_matrix(1, 1, 1);             // +0x104
    uint32_t m144 = 0;                               // +0x144
    bool m148 = false;                               // +0x148
    bool m149 = false;                               // +0x149
    bool m14A = false;                               // +0x14A

 private:
    void hang_root();                                // @ 0x001F9E40
    void name_nodes();                               // @ 0x001F9F5C
};

}  // namespace msr::game
