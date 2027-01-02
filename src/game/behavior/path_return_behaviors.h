// The nodes of behavior trees that bring a creature back to its path, around walls, as the halzyn's have them. docs/ai.md, "The halzyn".
#pragma once
#include "game/behavior/behaviors.h"
#include "game/world/nav_search.h"
#include "game/world/scenario.h"

namespace msr::game {

// To the place of its path that is right over or under it, or, when none is, to the nearest corner. Fails without a way there. vtable 0x006E1DD4
class CReturnToPathAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0xF78;
    static CClass s_class;   // @ 0x0077D9C4
    static void declare(Declare<CReturnToPathAction>&) {}            // @ 0x002886C0
    const CClass* get_class() const override { return &s_class; }
    CReturnToPathAction() = default;                                 // @ 0x00288EC4
    void begin() override;                                           // @ 0x00288C7C
    BehaviorStatus run(float delta) override;                        // it is there within 50. @ 0x00288668
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x002886B8
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x00288B58

    BehaviorStatus m_goes = BehaviorStatus::kInvalid;                // +0x18, running or failed
    Vector3 m_goal{0, 0, 0};                         // +0x1C
    FoundWay m_way;                                  // +0x28, there; of one line

    virtual const LevelPath* choose_path() const;                    // vtable +0x4C. @ 0x005A5438
    // Where to on that path, and how far that is, or the square of that. Whether there is such a place. vtable +0x50. @ 0x002886C4
    virtual bool find_goal(const LevelPath& path, Vector3* goal, float* far) const;

 private:
    bool nearest_on(const LevelPath& path, size_t line, Vector3* goal, float* far) const;   // @ 0x002887B4
};

// To the corner of its path that is the farthest from its target. vtable 0x006E1E84
class CGotoEndOfPathAction : public CReturnToPathAction {
 public:
    static constexpr uint32_t k3dsSize = 0xF78;
    static CClass s_class;   // @ 0x0077D608
    static void declare(Declare<CGotoEndOfPathAction>&) {}           // @ 0x0028A520
    const CClass* get_class() const override { return &s_class; }
    bool find_goal(const LevelPath& path, Vector3* goal, float* far) const override;   // @ 0x0028A524, 0x0028A60C
};

// To the middle of its path, or as the one before. Only the path's first line counts. vtable 0x006E27C8
class CGotoMiddleOfPathAction : public CReturnToPathAction {
 public:
    static constexpr uint32_t k3dsSize = 0xF7C;
    static CClass s_class;   // @ 0x0077D714
    static void declare(Declare<CGotoMiddleOfPathAction>& d);        // @ 0x0028F5B4
    const CClass* get_class() const override { return &s_class; }
    bool find_goal(const LevelPath& path, Vector3* goal, float* far) const override;   // @ 0x0028F628

    bool m_to_far_end = true;                        // +0xF78, not to the middle

 private:
    static bool middle_of(const std::vector<Vector3>& line, Vector3* goal, float* far);   // @ 0x0028F764
    bool far_end_of(const std::vector<Vector3>& line, Vector3* goal, float* far) const;   // @ 0x0028F944
};

}  // namespace msr::game
