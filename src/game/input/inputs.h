// The numbers of the game's inputs. docs/input.md.
#pragma once
#include <cstdint>

namespace msr::game {

// The game's inputs. The first twelve are the console's own bits; the rest are the game's. Those it has names for and this
// console no button (bits 12 to 19) are never held.
enum Input : uint64_t {
    kInputA = 1u << 0,
    kInputB = 1u << 1,
    kInputSelect = 1u << 2,      // never held: SELECT counts as START (merge_select_into_start)
    kInputStart = 1u << 3,
    kInputRight = 1u << 4,
    kInputLeft = 1u << 5,
    kInputUp = 1u << 6,
    kInputDown = 1u << 7,
    kInputR = 1u << 8,
    kInputL = 1u << 9,
    kInputX = 1u << 10,
    kInputY = 1u << 11,
    kInputR3 = 1u << 12,
    kInputL3 = 1u << 13,
    kInputZoomIn = 1u << 16,     // these three by the menus' names for them (0x001381B0)
    kInputZoomOut = 1u << 17,
    kInputSetDefault = 1u << 18,
    kInputPaused = 1u << 19,     // no button: tells a listener, once, that the game was paused (input_queue.h)
    kInputZR = 1u << 20,
    kInputZL = 1u << 21,
    kInputStickX = 1u << 22,     // the sticks past the game's own dead zone
    kInputStickY = 1u << 23,
    kInputSecondX = 1u << 24,
    kInputSecondY = 1u << 25,
    kInputCrossX = 1u << 26,     // the D-pad as an axis: right is 1, left -1
    kInputCrossY = 1u << 27,     // up is 1, down -1
    kInputStickXFull = 1u << 28,   // the sticks without it
    kInputStickYFull = 1u << 29,
    kInputSecondXFull = 1u << 30,
    kInputSecondYFull = 0xFFFFFFFF80000000,   // as the original has it: a signed 1 << 31
    kInputAny = 0xFFFFFFFF,      // any button but SELECT, ZL and ZR
};

constexpr uint32_t kAnyPad = 0xFE;

}  // namespace msr::game
