// A part that changes how models of the level's scenery move: the plants that hurt move otherwise as Samus's Lightning Armor keeps them off. docs/scenery.md, "Models that a script moves".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

struct KeptAnimation;

// The animations, by the scenery's model and the name that a script calls them by. All of one actor file share this, and it knows which name was the last.
// vtable 0x006E0224
class CCharClassSceneModelAnimationComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    struct Row {
        static constexpr uint32_t k3dsSize = 0x0C;
        Row(const StringId& model, const StringId& name, std::unique_ptr<KeptAnimation> animation);
        Row(Row&&) noexcept;
        ~Row();
        StringId m_model;                            // +0x00
        StringId m_name;                             // +0x04
        std::unique_ptr<KeptAnimation> m_animation;  // +0x08
    };
    static CClass s_class;   // @ 0x00791D70
    static void declare(Declare<CCharClassSceneModelAnimationComponent>&) {}   // @ 0x0044965C
    const CClass* get_class() const override { return &s_class; }

    void read_settings(data::FileReader& from) override;             // @ 0x00449040
    void animate(const StringId& name);                              // @ 0x005CB0BC, nothing when that was the last one too

    StringId m_at_play;                              // +0x30
    std::vector<Row> m_rows;                         // +0x34
};

// vtable 0x006DE0AC
class CSceneModelAnimationComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x00791DFC
    static void declare(Declare<CSceneModelAnimationComponent>& d);  // @ 0x00422018
    const CClass* get_class() const override { return &s_class; }

    const StringId& name() const { return m_name; }                  // @ 0x005E7ED4
    void animate(const char* name);                                  // @ 0x005E7EEC

    StringId m_name;                                 // +0x30
};

}  // namespace msr::game
