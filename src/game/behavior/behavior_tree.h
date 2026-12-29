// A creature's behavior tree: which of its nodes are on, and its file. docs/ai.md.
#pragma once
#include <deque>
#include <memory>

#include "game/base/string_id.h"
#include "game/behavior/base_condition.h"
#include "game/data/pack_files.h"
#include "game/engine/blackboard.h"

namespace msr::file { class Registry; }

namespace msr::game {

// One creature's own tree, and which of its nodes are on. vtable 0x006E1158
class CBehaviorTree : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x00780F90
    static void declare(Declare<CBehaviorTree>& d);                  // @ 0x0027AEA0
    const CClass* get_class() const override { return &s_class; }

    struct Task {
        static constexpr uint32_t k3dsSize = 0x10;
        // +0x00 not kept, 4 bytes: its vtable
        BehaviorStatus status;     // +0x04
        CBehavior* node;           // +0x08, null: here a step ends
        // +0x0C not kept, 4 bytes: the next, in the original's chain
    };
    static constexpr int kMostInStep = 401;

    CBehaviorTree() = default;                                       // @ 0x0027B668
    ~CBehaviorTree() override { delete m_root; }                     // @ 0x0027B7E8

    void belong_to(CEntity* creature);                               // inline at 0x00371AE4
    void begin() { m_tasks.push_front({BehaviorStatus::kInvalid, m_root}); }   // @ 0x0027B248
    // Every node that is on, once, and at once those that it begins or ends. What is left when there are too many waits for the next step.
    // @ 0x0027B414
    void step(float delta);
    void happened(int16_t kind, NamedValues* arguments);             // every node that is on hears of it. @ 0x0027AF40
    void stop();                                                     // inline at 0x00371DEC

    // For the nodes. One that ends or begins another goes before all others.
    bool begin(CBehavior* node);                                     // @ 0x0027AF88
    bool go_on(const CBehavior& node, BehaviorStatus status);        // one that is on, with that. @ 0x0027B2E8
    bool abort(CBehavior* node);                                     // true: it is off now, false: at its turn, or it isn't on. @ 0x0027B0A0

    // For scripts: a node more, by its class's name, under that one. Left out: all of it; no script of the game's is known to call it. @ 0x0027AC1C
    void add_behavior(MemoryStream& given);

    CEntity* m_entity = nullptr;                     // +0x08
    std::deque<Task> m_tasks;                        // +0x0C, a list in the original
    CBehavior* m_root = nullptr;                     // +0x4C, its own
    // +0x50 not kept, 5 bytes: a name and a byte that nothing ported reads

 private:
    static BehaviorStatus run(float delta, CBehavior& node, BehaviorStatus status);   // @ 0x0029D3AC
};

// A node like it, with all below it, for that tree.
std::unique_ptr<CBehavior> copy_of(const CBehavior& node, CBehaviorTree& tree);

// A tree as its file has it, which creatures copy.
struct BehaviorTreeFile {
    static constexpr uint32_t k3dsSize = 0xE4;
    explicit BehaviorTreeFile(const StringId& its) : path(its) {}

    // FIX (A): false for a damaged file, or one with a node of a class that isn't ported. @ 0x00289588
    bool read(data::Bytes file);

    StringId path;                                   // +0x00
    int32_t uses = 0;                                // +0x04
    Blackboard values;                               // +0x08, that the creature's AI gets
    std::unique_ptr<CBehavior> root;                 // +0xD4, in a CBehaviorTree of its own in the original
};

// The one at *0x0076F2BC, made at its first use.
class BehaviorTreeFiles {
 public:
    explicit BehaviorTreeFiles(const file::Registry& devices);       // @ 0x0028A3E8
    ~BehaviorTreeFiles();
    BehaviorTreeFiles(const BehaviorTreeFiles&) = delete;
    BehaviorTreeFiles& operator=(const BehaviorTreeFiles&) = delete;

    void use(const StringId& path);                  // read at its first use. @ 0x0028A274
    void let_go(const StringId& path);               // @ 0x0028A2D4
    BehaviorTreeFile* find(const StringId& path);    // or null. Inline at 0x005C9614
    // A tree of its own for one creature. FIX (A): null without the file. @ 0x005A5000
    std::unique_ptr<CBehaviorTree> make(const StringId& path);

 private:
    const file::Registry* m_devices;                 // ours alone: where the files are
    std::deque<std::unique_ptr<BehaviorTreeFile>> m_files;   // +0x00, a list in the original
};
extern BehaviorTreeFiles* g_behavior_tree_files;     // @ 0x0076F2BC

}  // namespace msr::game
