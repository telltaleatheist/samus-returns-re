// A thing's animation tree: the parts its file names, put together. docs/animation-trees.md.
#pragma once
#include <deque>
#include <memory>
#include <vector>

#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/actor_actions.h"

namespace msr::game {

class CAnimationComponent;
class CEntity;
struct DrawnModel;
struct ObjectPlace;

// vtable 0x006E09EC
class AnimationTree : public CAnimTreeNode {
 public:
    static constexpr uint32_t k3dsSize = 0x14C;

    // An action that came to its end in a step. The step goes on with what follows.
    struct Ended {
        static constexpr uint32_t k3dsSize = 0x10;
        bool m00 = false;                            // +0x00, never set
        CAnimatedNode* node = nullptr;               // +0x04
        const Action* action = nullptr;              // +0x08
        // +0x0C not kept, 4 bytes: its animation, for those who are told (0x00353330)
    };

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

    CBoneControl* control(const StringId& name) const;   // or null. @ 0x0059C0BC
    CAnimTreeNode* node(const StringId& name) const;   // inline at 0x001EA0BC, 0x001F9E40

    // From here on it moves that model: its nodes and controls are told what the file says, and start. The original is given the
    // entity whose model and place these are; `drawn` may be null, a tree without a model part is left alone. @ 0x001D784C
    // It plays that one's actions from now on, and moves its model, if it has one. @ 0x001D784C
    void belong_to(CEntity& entity);
    CAnimationComponent* animation() const;            // its entity's, or null
    DrawnModel* model() const;                         // the one its entity has now, or null
    void start_again();                                // vtable +0x60. @ 0x001E1658
    // All of it. The model poses by it in its own step after that. `back`: the actions' time goes back. @ 0x0059C15C
    void step(float seconds, bool back);

    const Named* named(const StringId& name) const;    // or null. @ 0x001D77CC
    // Starts the action of that name in those that may take it. False when none does, or none of those runs. @ 0x001A6178
    bool play(const Named& nodes, const StringId& name, float seconds, uint32_t flags, int32_t frame, const CAnimatedNode* from);
    bool play_again(float seconds, uint32_t flags);    // what each plays, by its name, for all. @ 0x001BA2F8
    // What an action at play has for that tag now, and in which node: the first that has any. @ 0x001ED304
    const ActionCall::Span* tag(const StringId& name, CAnimatedNode** in = nullptr) const;
    bool plays(const char* part, bool unless_over) const;   // one whose name has that in it. @ 0x001BECA4
    void no_mover() { m144 = nullptr, m148 = m149 = false; }

    CEntity* m_entity = nullptr;                     // +0x4C, whose it is
    std::unique_ptr<AnimationPlayer> m_player;       // +0x50
    std::vector<Ended> m_ended;                      // +0x54, a list in the original
    OrderedTable<StringId, CAnimTreeNode*> m_by_name;   // +0x6C
    std::vector<std::unique_ptr<CBoneControl>> m_controls;   // +0x9C
    std::vector<CAnimatedNode*> m_animated;          // +0xB4
    std::vector<std::unique_ptr<Named>> m_named;     // +0xCC
    // +0xE4 not kept, 24 bytes: a list of things it owns; empty here
    const AnimationTreeFile* m_file;                 // +0xFC
    uint32_t m100 = 0x1F;                            // +0x100, a bit for each ActionMoment that is told
    Matrix m104 = scale_matrix(1, 1, 1);             // +0x104
    CAnimatedNode* m144 = nullptr;                   // +0x144, whose action moves the whole creature
    bool m148 = false;                               // +0x148, its place
    bool m149 = false;                               // +0x149, and its turn
    bool m14A = false;                               // +0x14A, the actions' time goes back

 protected:
    void clear() override;                           // @ 0x0059BF7C

 private:
    void hang_root();                                // @ 0x001F9E40
    void name_nodes();                               // @ 0x001F9F5C
};

}  // namespace msr::game
