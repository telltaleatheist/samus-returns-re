// Behavior trees: the node every other derives from, and the node that asks a question.
#pragma once
#include <cstdint>
#include <memory>

#include "game/reflection/class.h"

namespace msr { class NamedValues; }

namespace msr::game {

class CEntity;
class CBehaviorTree;

// How a node did, or how it is with it.
enum class BehaviorStatus : uint8_t { kNone, kInvalid, kRunning, kAborting, kSuspended, kSuccess, kFailed, kAborted };

// A node. vtable 0x006E4000
class CBehavior : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0077EB88
    static void declare(Declare<CBehavior>& d);
    const CClass* get_class() const override { return &s_class; }

    virtual void add(std::unique_ptr<CBehavior> /*child*/) {}                      // vtable +0x14: this one has none. @ 0x0029D45C
    virtual void child_ended(CBehavior& /*child*/, BehaviorStatus /*how*/) {}      // vtable +0x18
    virtual void child_aborted(CBehavior& /*child*/) {}                            // vtable +0x1C
    virtual void belong_to(CEntity* creature) { m_entity = creature; }             // vtable +0x24. @ 0x0029D460
    virtual void happened(int16_t /*kind*/, NamedValues* /*arguments*/) {}         // vtable +0x28, of its creature's action
    virtual void begin() {}                                                        // vtable +0x38, before its first step. @ 0x0029D458
    virtual BehaviorStatus run(float delta) = 0;                                   // vtable +0x3C. kSuspended: its children go on
    virtual BehaviorStatus abort() = 0;                                            // vtable +0x40
    // vtable +0x44: it is over. Not told to one that a child ended. @ 0x0029D3A8
    virtual void ends(BehaviorStatus /*how*/) {}
    // vtable +0x48: what `copy` has besides its fields. @ 0x0029D38C
    virtual void copy_to(CBehavior& copy, CBehaviorTree& tree) const { copy.m_tree = &tree; }

    CBehaviorTree* m_tree = nullptr;                 // +0x08
    CEntity* m_entity = nullptr;                     // +0x0C
    ObjectRef m_parent;                              // +0x10
    // +0x14 not kept, 4 bytes: which kind of node it is; nothing ported asks
};

// Asks once, and answers at once: with one status for yes and one for no. kRunning asks again at the next step. vtable 0x006E11D0
class CBaseCondition : public CBehavior {
 public:
    static CClass s_class;   // @ 0x0077EB08
    static void declare(Declare<CBaseCondition>& d);
    const CClass* get_class() const override { return &s_class; }

    CBaseCondition() = default;                                      // @ 0x0027BA6C
    BehaviorStatus run(float) override { return holds() != negate ? on_true : on_false; }   // @ 0x0027B8F4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027B930
    virtual bool holds() const = 0;                      // vtable +0x4C

    bool negate = false;                                 // +0x18
    BehaviorStatus on_true = BehaviorStatus::kSuccess;   // +0x19
    BehaviorStatus on_false = BehaviorStatus::kFailed;   // +0x1A
};

}  // namespace msr::game
