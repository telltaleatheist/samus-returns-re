// Ours: what the new HUD shows, read from the game's own HUD as that has it just now: the numbers as they count, the colors as they fade. Nothing of the game is changed. docs/new-hud.md.
#pragma once
#include <array>

#include "upgrades/hud/canvas.h"

namespace msr::hud {

enum class Beam { kPower, kIce, kWave, kSpazer, kPlasma, kGrapple, kCount };

struct HudValues {
    float upper_seen = 0, lower_seen = 0;       // 0 to 1, of the original's upper and lower panel
    int energy = 0, tanks = 0, most_tanks = 0;  // the last two digits, and the hundreds
    Tint energy_color;                          // red and back after a hit
    struct Ammo {
        bool is_there = false, is_full = false, is_readied = false;
        int has = 0;
    };
    std::array<Ammo, 3> ammo;                   // missiles, Super Missiles, Power Bombs
    float aeion_seen = 0;
    float aeion = 0, aeion_before = 0;          // in parts of the most that she can have; what was there until just now
    struct Reserve {
        bool is_there = false, is_full = false;
    };
    std::array<Reserve, 3> reserve;             // of energy, missiles, Aeion, as they lie beside those
    Beam beam = Beam::kPower;
    bool is_ball = false;
    struct Ability {
        bool is_there = false, is_chosen = false, is_on = false, changes = false;   // the last: its color fades or blinks
        Tint color;
        float glow = 0;
    };
    float abilities_seen = 0;
    std::array<Ability, 4> abilities;           // at the top, the left, the right, below
    int metroids = 0;
    float detector_still = 1;                   // how much of its color at rest is left
    Tint detector{1, 1, 1, 0}, detector_light{1, 1, 1, 0};   // over that, and the light behind it
    int dna = 0, seal_has = 0, seal_wants = 0;  // what she carries; of the seal in use, 0: none is
};

HudValues read_hud();

}  // namespace msr::hud
