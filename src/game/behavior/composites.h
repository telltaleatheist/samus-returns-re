// The nodes of behavior trees that have others: which of them runs when. docs/ai.md.
#pragma once
#include <deque>

#include "game/base/list.h"
#include "game/behavior/base_condition.h"

namespace msr::game {

// vtable 0x006E0C3C
class CComposite : public CBehavior {
 public:
    static CClass s_class;   // @ 0x0077EC14
    static void declare(Declare<CComposite>& d);                     // @ 0x00279274
    const CClass* get_class() const override { return &s_class; }

    CComposite() = default;                                          // @ 0x002794B0
    ~CComposite() override;                                          // @ 0x0027951C
    void add(std::unique_ptr<CBehavior> child) override;             // @ 0x00279278
    void belong_to(CEntity* creature) override;                      // @ 0x00279460
    void copy_to(CBehavior& copy, CBehaviorTree& tree) const override;   // @ 0x00278F38

    List<CBehavior*> m_children{0, 10, true};        // +0x18, its own
};

// All its children side by side, until the first of them has ended: then the others are aborted. vtable 0x006E4160
class CParallel : public CComposite {
 public:
    static constexpr uint32_t k3dsSize = 0x80;
    static CClass s_class;   // @ 0x00780E10
    static void declare(Declare<CParallel>& d);                      // @ 0x0029DFFC
    const CClass* get_class() const override { return &s_class; }

    CParallel() = default;                                           // @ 0x0029E064
    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0029DD0C
    void child_aborted(CBehavior& child) override;                   // @ 0x0029DA14
    void begin() override;                                           // @ 0x0029E000
    BehaviorStatus run(float delta) override;                        // @ 0x0029D788
    BehaviorStatus abort() override;                                 // @ 0x0029DBF8

    bool m_all_must_succeed = false;                 // +0x30, nothing sets it, nor the next
    bool m_all_must_fail = false;                    // +0x31
    BehaviorStatus m_then = BehaviorStatus::kInvalid;   // +0x32, once those are aborted that it waits for
    std::deque<CBehavior*> m_active;                 // +0x34, a list in the original
    int32_t m_succeeded = 0;                         // +0x74
    int32_t m_failed = 0;                            // +0x78
    int32_t m_waits_for = 0;                         // +0x7C, so many to be aborted

 private:
    bool drop(CBehavior& child);
    bool abort_active();                             // false: there are some that take longer
};

// Its children one after the other, until one succeeds. vtable 0x006E41B4
class CSelector : public CComposite {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x00780E90
    static void declare(Declare<CSelector>& d);                      // @ 0x0029E314
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0029E2EC
    void child_aborted(CBehavior& child) override;                   // @ 0x0029E26C
    void begin() override;                                           // @ 0x0029E318
    BehaviorStatus run(float delta) override;                        // @ 0x0029E200
    BehaviorStatus abort() override;                                 // @ 0x0029E288

    int32_t m_at = -1;                               // +0x30, which child
    BehaviorStatus m_last = BehaviorStatus::kInvalid;   // +0x34, how that one did
};

// Its children one after the other, until one fails. vtable 0x006E4208
class CSequence : public CComposite {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x00780F10
    static void declare(Declare<CSequence>& d);                      // @ 0x0029E4A0
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0029E488
    void child_aborted(CBehavior& child) override;                   // @ 0x0029E414
    void begin() override;                                           // @ 0x0029E4A4
    BehaviorStatus run(float delta) override;                        // @ 0x0029E39C
    BehaviorStatus abort() override;                                 // @ 0x0029E430

    int32_t m_at = -1;                               // +0x30
    BehaviorStatus m_last = BehaviorStatus::kInvalid;   // +0x34
};

// One with a single child. vtable 0x006E0C90
class CDecorator : public CBehavior {
 public:
    static CClass s_class;   // @ 0x00780B10
    static void declare(Declare<CDecorator>& d);                     // @ 0x0027967C
    const CClass* get_class() const override { return &s_class; }

    CDecorator() = default;                                          // @ 0x00279790
    ~CDecorator() override { delete m_child; }                       // @ 0x00279804
    void add(std::unique_ptr<CBehavior> child) override;             // @ 0x00279680
    void belong_to(CEntity* creature) override;                      // @ 0x0027977C
    void copy_to(CBehavior& copy, CBehaviorTree& tree) const override;   // @ 0x00279600

    CBehavior* m_child = nullptr;                    // +0x18, its own
};

// Its child again and again, however it does. vtable 0x006E3FAC
class CRepeat : public CDecorator {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00780C10
    static void declare(Declare<CRepeat>& d);                        // @ 0x0029CB20
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0029CAFC
    void child_aborted(CBehavior& child) override;                   // @ 0x0029CAB0
    void begin() override { m_begun = m_child_runs = false; }        // @ 0x0029CB74
    BehaviorStatus run(float delta) override;                        // @ 0x0029CA58
    BehaviorStatus abort() override;                                 // @ 0x0029CACC

    bool m_waits = false;                            // +0x1C, for the next step before it begins again
    bool m_begun = false;                            // +0x1D
    bool m_child_runs = false;                       // +0x1E
};

// Its child again for as long as that fails; otherwise it ends as its child does. vtable 0x006E13E8
class CRepeatIfFailed : public CDecorator {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00780C90
    static void declare(Declare<CRepeatIfFailed>& d);                // @ 0x0027CFA4
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0027CF78
    void child_aborted(CBehavior& child) override;                   // @ 0x0027B2CC
    void begin() override { m_begun = m_child_runs = false; }        // @ 0x0027CFF8
    BehaviorStatus run(float delta) override;                        // @ 0x0027CEF0
    BehaviorStatus abort() override;                                 // @ 0x0027CF48

    bool m_waits = false;                            // +0x1C, for the next step before it begins again
    bool m_begun = false;                            // +0x1D
    bool m_child_runs = false;                       // +0x1E
};

// Its child again for as long as that succeeds; otherwise it ends as its child does. vtable 0x006E165C
class CRepeatIfSuccess : public CDecorator {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00780D10
    static void declare(Declare<CRepeatIfSuccess>& d);                // @ 0x0027E820
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x0027E7F4
    void child_aborted(CBehavior& child) override;                   // @ 0x0027E7A8
    void begin() override { m_begun = m_child_runs = false; }        // @ 0x0027E874
    BehaviorStatus run(float delta) override;                        // @ 0x0027E750
    BehaviorStatus abort() override;                                 // @ 0x0027E7C4

    bool m_waits = false;                            // +0x1C, for the next step before it begins again
    bool m_begun = false;                            // +0x1D
    bool m_child_runs = false;                       // +0x1E
};

// Its child once; it ends in its own way, however that does. vtable 0x006E1B1C
class CSuppressDecorator : public CDecorator {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00780D90
    static void declare(Declare<CSuppressDecorator>& d);              // @ 0x002833EC
    const CClass* get_class() const override { return &s_class; }

    void child_ended(CBehavior& child, BehaviorStatus how) override;   // @ 0x002833D8
    void child_aborted(CBehavior& child) override;                   // @ 0x0028338C
    void begin() override { m_child_runs = false; }                  // @ 0x00283454
    BehaviorStatus run(float delta) override;                        // @ 0x0028335C
    BehaviorStatus abort() override;                                 // @ 0x002833A8

    BehaviorStatus m_status = BehaviorStatus::kSuccess;   // +0x1C
    bool m_child_runs = false;                       // +0x1D
};

}  // namespace msr::game
