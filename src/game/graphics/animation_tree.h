// A thing's animation tree: the parts its file names, put together. docs/animation-trees.md.
#pragma once
#include <deque>
#include <memory>
#include <vector>

#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"

namespace msr::game {

struct DrawnModel;
struct ObjectPlace;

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

    // From here on it moves that model: its nodes and controls are told what the file says, and start. The original is given the
    // entity whose model and place these are; `drawn` may be null, a tree without a model part is left alone. @ 0x001D784C
    void move(DrawnModel* drawn, const ObjectPlace& place);
    void start_again();                                // vtable +0x60. @ 0x001E1658
    // All of it. The model poses by it in its own step after that. `back`: the actions' time goes back. @ 0x0059C15C
    void step(float seconds, bool back);

    // +0x4C not kept, 4 bytes: whose it is, an entity
    DrawnModel* m_drawn = nullptr;                   // ours alone: the entity's model
    const ObjectPlace* m_place = nullptr;            // ours alone: where it stands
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

 protected:
    void clear() override;                           // @ 0x0059BF7C

 private:
    void hang_root();                                // @ 0x001F9E40
    void name_nodes();                               // @ 0x001F9F5C
};

}  // namespace msr::game
