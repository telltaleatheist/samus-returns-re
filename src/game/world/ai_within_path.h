// A creature stays within a path of the level, as near to Samus as that lets it: its navigation's mode 3. docs/ai.md, "Within a path".
#pragma once
#include "game/world/ai_navigation.h"

namespace msr::game {

// It keeps to the path's first line and goes along it to be level with her, by left and right or by height, or to a place that is given. vtable 0x006DE1E4. @ 0x0042C048
class WithinMode : public NavigationMode {
 public:
    WithinMode() : NavigationMode(Kind::kWithinPath) {}
    void begins(Kind) override { find_place(); }                     // @ 0x0042BF30
    void step(float) override { find_place(); }                      // it takes over nothing of the order for all modes. @ 0x0042BF24
    void take(const NavigationOrder& order, bool all) override;      // @ 0x0042BE34, 0x0042BF3C

    std::optional<float> m_wanted;                   // +0x78, the share of its speed, of the orders of its own kind, as the next
    WithinOrder m_within;                            // +0x90
    // +0xB8 not kept, 1 byte: whether it is level with her, not at an end; nothing found reads it

 private:
    void find_place();                               // and how fast to go there. vtable +0x30. @ 0x0042B93C
};

}  // namespace msr::game
