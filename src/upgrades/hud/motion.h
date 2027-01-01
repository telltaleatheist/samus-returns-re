// Ours: what moves in the new HUD, by the game's own steps: a pause holds it. It goes by how the values change and knows nothing of the game. docs/new-hud.md, "What moves".
#pragma once
#include <array>
#include <cstddef>
#include <optional>

#include "platform/settings/settings.h"
#include "upgrades/hud/values.h"

namespace msr::hud {

constexpr int kMostTanks = 10;

// What she fires now in its color: the beam, or the missiles that are readied in its place.
Tint core_color(const HudValues& values, const NewHudSettings& settings);

// As it is made here nothing moves. Shares go from 1, when it happens, to 0, lengths are in the design's units.
struct Moves {
    Point both, upper;                        // how far the corners are from their places, and the upper one besides
    Point cross;                              // and the cross of the abilities
    float lift = 0, lesson_top = 0;           // 0 to 1: the lower corner is above a lesson's window, whose upper edge is there, in parts of the view
    float turn = 0;                           // of the core's ring
    float breath = 0, flash = 0;              // the core's: how much larger than at rest; a shot
    Tint core;                                // its color, on the way to another one's
    float trail = 0;                          // energy that was there until just now, as much as is shown behind the bar's end, 0 to 99
    std::array<float, kMostTanks> breaks{}, fills{};
    std::array<float, 3> kicks{};             // a missile goes
    float light = -1;                         // where it runs in the bar of Aeion, in units from its beginning; below 0: none
    std::array<float, 4> chosen{};            // 0 to 1, this one
    std::array<float, 4> starts{};            // an ability is chosen or goes on
    float dna = 0, place = 0;                 // one more that she carries, and one more in the seal
    float beam_name = 0, ability_name = 0;    // how much is seen of them
    float low = 0;                            // how red the digits are, as she has little energy left
};

class Motion {
public:
    explicit Motion(const NewHudSettings& settings) : settings_(settings) {}

    // Once a step of the game. `goes`: its time does.
    void step(const HudValues& now, bool goes);
    const Moves& moves() const { return moves_; }

private:
    void stand(const HudValues& now);
    void see_changes(const HudValues& now);
    void follow(const HudValues& now);
    void make_room(const HudValues& now);
    void warn(const HudValues& now);

    const NewHudSettings& settings_;
    HudValues before_;
    bool has_before_ = false;
    std::optional<Beam> last_beam_;           // that was in her hand when this was last seen in this game
    Moves moves_;
    float seconds_ = 0;                       // for what goes around; begins anew after a while
    float trail_ = 0, trail_waits_ = 0;       // all of her energy, hundreds too
    Point drift_;
    float beam_name_ = 0, ability_name_ = 0;  // seconds left
    float alarm_ = -1;                        // seconds since the game's alarm began; below 0: it is silent
};

}  // namespace msr::hud
