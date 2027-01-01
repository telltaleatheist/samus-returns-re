// Ours: what the new HUD shows, read from the game's own HUD as that has it just now: the numbers as they count, the colors as they fade. Nothing of the game is changed. docs/new-hud.md.
#pragma once
#include <array>
#include <cstddef>
#include <string>

#include "upgrades/hud/canvas.h"

namespace msr::hud {

enum class Beam { kPower, kIce, kWave, kSpazer, kPlasma, kGrapple, kCount };

struct HudValues {
    bool is_there = false;                      // a game goes on, with a HUD, seen or not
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
    float ends_all = 0;                         // 0 to 1, how long the button has been held that ends them all
    float abilities_shake_for = -1;             // as shakes_for, by a blow that takes them from her
    int metroids = 0;
    float detector_still = 1;                   // how much of its color at rest is left
    Tint detector{1, 1, 1, 0}, detector_light{1, 1, 1, 0};   // over that, and the light behind it
    Point place;                                // where she is in the level
    float shot_at = 0;                          // the game's time, when her beam last fired
    float shakes_for = -1;                      // seconds since a hit that she reacts to; below 0: none shakes the HUD now
    float lesson_top = 0;                       // the upper edge of a lesson's window at the bottom, in parts of the view; 0: none is there, or it goes
    int dna = 0, seal_has = 0, seal_wants = 0;  // what she carries; of the seal in use, 0: none is
};

HudValues read_hud();

// In the game's language and in capitals. An ability's is the game's own text; a beam has none there, so ours is from the table of texts.
std::u32string name_of(Beam beam);
std::u32string name_of_ability(size_t which);

}  // namespace msr::hud
