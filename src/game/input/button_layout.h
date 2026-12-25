// Which button does what for Samus: her actions, and the inputs that are for each. docs/input.md, "What a button does".
#pragma once
#include <cstdint>
#include <vector>

#include "game/input/input_listener.h"

namespace msr::game {

// By the names that the scripts have for them (0x002D8DA4). There is none with the bit 8.
enum class PlayerAction : uint16_t {
    kMove = 0x0001,                // the stick to the sides
    kLook = 0x0002,                // and up and down
    kFire = 0x0004,
    kSwitchGunMode = 0x0010,
    kJump = 0x0020,
    kAim = 0x0040,
    kMelee = 0x0080,
    kActivateAbility = 0x0100,
    kSelectAbilityLeftRight = 0x0200,
    kSelectAbilityUpDown = 0x0400,
    kSwitchGun = 0x0800,
    kAimX = 0x1000,
    kAimY = 0x2000,
    kLoosingInputs = 0x4000,       // the game was paused
    kConvert = 0x8000,
};
constexpr uint32_t kPlayerActions = 15;
constexpr uint16_t bit_of(PlayerAction action) { return static_cast<uint16_t>(action); }

struct ButtonLayout {
    struct Row {
        PlayerAction action;
        uint32_t inputs;
    };
    const char* name;
    Row rows[kPlayerActions];      // from the lowest action to the highest

    // The actions that an input is for, the lowest first. @ 0x00230610, with 0x0059FF40
    std::vector<PlayerAction> actions_of(uint64_t input) const;
};

// The two that the game makes, and the one it takes. @ 0x00115674
extern const ButtonLayout kDigitalLayout;   // never used; preserved
extern const ButtonLayout kAnalogLayout;
inline const ButtonLayout& layout_in_use() { return kAnalogLayout; }

// What her input part tells whoever hears her actions.
struct PlayerActionMessage {
    PlayerAction action{};         // +0x00
    InputEvent event{};            // +0x02
    float time = 0;                // +0x04, of the input's message
    bool is_blocked = false;       // +0x08
    float delta = 0;               // +0x0C, the step's
    bool m10 = true;               // +0x10; every one has it
    float value = 0;               // +0x14
};

}  // namespace msr::game
