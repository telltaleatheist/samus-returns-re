// The Chozo statue that glows as it gives Samus an ability, and by which she may go back to where an area begins. docs/smart-objects.md, "The statue"
#pragma once
#include <cstdint>

#include "game/world/smart_object.h"

namespace msr::game {

// vtable 0x006DED48
class CReturnAreaSmartObjectComponent : public CSmartObjectComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x128;
    static CClass s_class;   // @ 0x00791F94
    static void declare(Declare<CReturnAreaSmartObjectComponent>&) {}   // @ 0x00431250
    const CClass* get_class() const override { return &s_class; }

    CReturnAreaSmartObjectComponent() = default;                     // @ 0x00431080
    ~CReturnAreaSmartObjectComponent() override = default;           // @ 0x004314C4

    void set_scenario_params(MemoryStream&) override {}              // @ 0x0039FB08
    void begin_play() override;                                      // it doesn't glow. @ 0x00431400
    void step(float delta) override;                                 // once it glows fully, that goes again. @ 0x004312AC
    void ride_begins() override;                                     // the level's script has the rest. @ 0x00431254
    void player_uses_it() override;                                  // @ 0x00431388

    float m_full[4]{0.8f, 1, 0, 1};                  // +0x108, its two colors
    float m_none[4]{0.1f, 0.25f, 0, 0};              // +0x118

 protected:
    void use(const StringId& action) override;       // @ 0x00430FD0
    bool is_in_use() const override;                 // @ 0x00430F48

 private:
    enum class Glow { kOfUse, kAround };             // which of its two materials
    void show(float seconds, Glow which, bool full); // it comes or goes in that time. @ 0x00431118
};

}  // namespace msr::game
