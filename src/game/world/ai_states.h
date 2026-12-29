// What a creature's AI is doing: one state at a time, each of which says what comes next. docs/ai.md.
#pragma once
#include <memory>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string.h"
#include "game/reflection/class.h"

namespace msr { class NamedValues; }

namespace msr::game {

class CEntity;
class CBehaviorTree;
class CAttack;

bool is_dead(const CEntity* entity);

// vtable 0x006CC0D8
class CAIBaseState : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x00779C10
    static void declare(Declare<CAIBaseState>& d);
    const CClass* get_class() const override { return &s_class; }

    CAIBaseState() = default;                         // @ 0x002556DC
    virtual const char* own_name() const { return "BASE"; }   // what vtable +0x14 sets. @ 0x0025556C
    void belong_to(CEntity& creature);                // vtable +0x18. @ 0x0025537C
    virtual void prepare() {}                         // vtable +0x20, before its creature's first step. @ 0x0025557C
    virtual void begins(CAIBaseState* /*before*/) {}  // vtable +0x24. @ 0x002556D8
    virtual void step(float /*delta*/) {}             // vtable +0x28. @ 0x002556D4
    virtual void ends(CAIBaseState* /*next*/) {}      // vtable +0x2C. @ 0x002556CC
    virtual void choose_next() {}                     // vtable +0x30: into m_next, if it is over. @ 0x002555C4

    HandleLink<CAIBaseState> m_link;                  // +0x04
    float m_for = 0;                                  // +0x08, seconds, since it began
    CEntity* m_entity = nullptr;                      // +0x0C
    String m_name{""};                                // +0x10
    // +0x24 not kept, 4 bytes: the machine that has it; nothing ported asks
    Handle<CAIBaseState> m_next;                      // +0x28
};

// The one that an AI begins with: at its next step the other follows. vtable 0x006CDEC4
class CAIInitialState : public CAIBaseState {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x00779C90
    static void declare(Declare<CAIInitialState>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* own_name() const override { return "INITIAL"; }   // @ 0x002CF744
    void choose_next() override { m_next = m_first; }             // @ 0x002CF758

    Handle<CAIBaseState> m_first;                     // +0x2C
};

// vtable 0x006E0784
class CAIState : public CAIBaseState {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x0079A78C
    static void declare(Declare<CAIState>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* own_name() const override { return "AI"; }        // @ 0x00593BB0
    void begins(CAIBaseState*) override { m_for = 0; }            // @ 0x00593CBC
    void step(float delta) override;                              // @ 0x00593C90
    void ends(CAIBaseState*) override { m_for = 0; }              // @ 0x00593C80
    void choose_next() override;                                  // @ 0x00593BDC
    virtual void happened(int16_t /*kind*/, NamedValues* /*arguments*/) {}   // of its creature's action. vtable +0x44
    virtual CAttack* choose_attack() const { return nullptr; }    // to come, before anyone asks for it. vtable +0x3C. @ 0x00593BC4
    virtual bool keeps_attack() const { return false; }           // vtable +0x40. @ 0x00593BCC

    // What follows when there is nothing for it to do any more. No settings that are ported name one.
    Handle<CAIBaseState> m_when_dead;                 // +0x2C
    Handle<CAIBaseState> m_when_target_dead;          // +0x30
    Handle<CAIBaseState> m_when_ignored;              // +0x34, the AI is
};

// vtable 0x006CC290
class CAIIdleState : public CAIState {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0079A700
    static void declare(Declare<CAIIdleState>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* own_name() const override { return "IDLE"; }      // @ 0x0025CB1C
    void step(float delta) override;                              // it stands and looks at its target. @ 0x0025CB30
    void choose_next() override;                                  // @ 0x002553C8

    Handle<CAIBaseState> m_after;                     // +0x38
};

// Goes through the creature's behavior tree. vtable 0x006D472C
// Left out: that all who wait for a turn choose when one begins (in 0x00371E48, with its settings' +0x11D).
class CAIBehaviorTreeState : public CAIState {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0078D830
    static void declare(Declare<CAIBehaviorTreeState>& d);
    const CClass* get_class() const override { return &s_class; }

    CAIBehaviorTreeState();                                       // @ 0x00371B0C
    ~CAIBehaviorTreeState() override;
    const char* own_name() const override { return "BEHAVIORTREE"; }   // @ 0x00371B58
    void prepare() override;                                      // @ 0x00371B68
    void begins(CAIBaseState* before) override;                   // @ 0x00371E48
    void step(float delta) override;                              // @ 0x00371E10
    void ends(CAIBaseState* next) override;                       // @ 0x00371DEC
    CAttack* choose_attack() const override;                      // if its settings ask for that. @ 0x00371BEC
    bool keeps_attack() const override { return true; }           // @ 0x00371DB0
    void happened(int16_t kind, NamedValues* arguments) override;   // its tree's nodes hear of it. @ 0x00371DB8

    std::unique_ptr<CBehaviorTree> m_tree;                        // +0x38
};

// vtable 0x006CDF08
class AIStateMachine {
 public:
    AIStateMachine() = default;                       // @ 0x002CFEAC
    AIStateMachine(const AIStateMachine&) = delete;

    // Of two of one class it keeps the first. @ 0x002CFD8C
    CAIBaseState* add(std::unique_ptr<CAIBaseState> state);
    void step(float delta);                           // @ 0x002CFC80
    void change_to(CAIBaseState* state);              // @ 0x002CF7B0
    void begin_again() { change_to(m_again.get()); }  // @ 0x002CFC64

    Handle<CAIBaseState> m_first;                     // +0x04
    Handle<CAIBaseState> m_again;                     // +0x08, when its creature is taken into use anew
    Handle<CAIBaseState> m_now;                       // +0x0C
    Handle<CAIBaseState> m_before;                    // +0x10
    std::vector<std::unique_ptr<CAIBaseState>> m_states;   // +0x14, +0x30: a table by the classes' names and a chain in the original
};

}  // namespace msr::game
