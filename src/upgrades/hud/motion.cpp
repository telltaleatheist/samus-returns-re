#include "upgrades/hud/motion.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace msr::hud {

namespace {

constexpr float kStep = 1.0f / 30;
constexpr float kRound = 60;                       // seconds, a whole number of turns of everything that goes around
constexpr float kTurn = 42.0f * 26 / kRound;       // the ring's way in a second: whole dashes in a round
constexpr float kBreathsEach = 2;                  // seconds
constexpr float kLightEach = 5, kLightWay = 170;   // it comes every so many seconds, and how far it gets in one
constexpr float kTrailWaits = 0.35f;
constexpr float kNameSeconds = 2.2f, kNameComes = 0.15f, kNameGoes = 0.5f;
constexpr float kRunsAt = 1000, kFarthest = 7;     // her speed in the game's units a second, and how far the HUD is then
constexpr float kLeaps = 3000;                     // faster than she ever is: she is somewhere else
constexpr float kShakes = 0.5f;                    // seconds, the original's
constexpr int kAlarmBelow = 50;                    // the game's alarm is heard from there on (0x16A0A8)
constexpr float kAlarmEach = 6561.0f / 16000;      // seconds: its two sounds are both so long, and begin again at once
constexpr float kLeastRed = 0.35f;                 // between two of its tones

Tint tint_of(uint32_t color) { return {float(color >> 16 & 0xFF) / 255, float(color >> 8 & 0xFF) / 255, float(color & 0xFF) / 255, 1}; }
void near(float& now, float wanted, float each_second) { now += (wanted - now) * std::min(1.0f, each_second * kStep); }
void down(float& now, float seconds) { now = std::max(0.0f, now - kStep / seconds); }
int energy_of(const HudValues& values) { return values.tanks * 100 + values.energy; }

}  // namespace

Tint core_color(const HudValues& values, const NewHudSettings& set) {
    const uint32_t ammo[] = {set.missiles, set.super_missiles, set.power_bombs};
    for (size_t i = 0; i < values.ammo.size(); ++i)
        if (values.ammo[i].is_readied) return tint_of(ammo[i]);
    const uint32_t beams[] = {set.power_beam, set.ice_beam, set.wave_beam, set.spazer_beam, set.plasma_beam, set.grapple_beam};
    return tint_of(beams[size_t(values.beam)]);
}

void Motion::stand(const HudValues& now) {
    const Moves were = moves_;
    moves_ = {.lift = were.lift, .lesson_top = were.lesson_top, .beam_name = were.beam_name, .ability_name = were.ability_name};
    moves_.core = core_color(now, settings_);
    trail_ = float(energy_of(now)), trail_waits_ = 0, drift_ = {};
    for (size_t i = 0; i < now.abilities.size(); ++i) moves_.chosen[i] = now.abilities[i].is_chosen ? 1 : 0;
}

void Motion::see_changes(const HudValues& now) {
    const int lost = energy_of(before_) - energy_of(now);
    if (lost > 0) trail_waits_ = kTrailWaits;
    for (int i = now.tanks; i < std::min(before_.tanks, kMostTanks); ++i) moves_.breaks[size_t(i)] = 1, moves_.fills[size_t(i)] = 0;
    for (int i = before_.tanks; i < std::min(now.tanks, kMostTanks); ++i) moves_.fills[size_t(i)] = 1, moves_.breaks[size_t(i)] = 0;
    for (size_t i = 0; i < now.ammo.size(); ++i)
        if (now.ammo[i].is_there && now.ammo[i].has < before_.ammo[i].has) moves_.kicks[i] = 1;
    if (now.shot_at != before_.shot_at && now.beam == before_.beam && !now.is_ball) moves_.flash = 1;
    if (now.beam != before_.beam) beam_name_ = kNameSeconds, moves_.flash = 1;
    for (size_t i = 0; i < now.abilities.size(); ++i) {
        const HudValues::Ability &its = now.abilities[i], &was = before_.abilities[i];
        if (its.is_chosen && !was.is_chosen) ability_name_ = kNameSeconds, moves_.starts[i] = 1;
        if (its.is_on && !was.is_on) moves_.starts[i] = 1;
    }
    if (now.dna > before_.dna) moves_.dna = 1;
    if (now.seal_wants == before_.seal_wants && now.seal_has > before_.seal_has) moves_.place = 1;
}

void Motion::follow(const HudValues& now) {
    seconds_ = std::fmod(seconds_ + kStep, kRound);
    moves_.turn = seconds_ * kTurn;
    moves_.breath = 0.06f * std::sin(2 * std::numbers::pi_v<float> * seconds_ / kBreathsEach);
    moves_.light = now.aeion > 0 ? std::fmod(seconds_, kLightEach) * kLightWay : -1;
    down(moves_.flash, 0.25f), down(moves_.dna, 0.8f), down(moves_.place, 0.8f);
    for (float& each : moves_.breaks) down(each, 0.6f);
    for (float& each : moves_.fills) down(each, 0.5f);
    for (float& each : moves_.kicks) down(each, 0.2f);
    for (float& each : moves_.starts) down(each, 0.3f);
    for (size_t i = 0; i < now.abilities.size(); ++i) near(moves_.chosen[i], now.abilities[i].is_chosen ? 1 : 0, 13);
    const Tint color = core_color(now, settings_);
    near(moves_.core.r, color.r, 9), near(moves_.core.g, color.g, 9), near(moves_.core.b, color.b, 9);

    trail_waits_ = std::max(0.0f, trail_waits_ - kStep);
    const auto all = float(energy_of(now));
    if (trail_waits_ <= 0) near(trail_, all, 5);
    if (trail_ < all + 0.5f) trail_ = all;
    moves_.trail = std::clamp(trail_ - float(now.tanks * 100), 0.0f, 99.0f);

    const float across = (now.place.x - before_.place.x) / kStep, up = (now.place.y - before_.place.y) / kStep;
    const bool leaps = std::abs(across) > kLeaps || std::abs(up) > kLeaps;
    const auto wanted = [&](float speed) { return leaps ? 0 : std::clamp(speed / kRunsAt, -1.0f, 1.0f) * kFarthest; };
    near(drift_.x, -wanted(across), 4), near(drift_.y, wanted(up) * 0.6f, 4);
    const auto shaken = [](float since) {
        const float left = 1 - since / kShakes;
        return since >= 0 && left > 0 ? Point{left * 10 * std::sin(70 * since + 1), left * 4 * std::cos(55 * since)} : Point{};
    };
    moves_.both = drift_, moves_.upper = shaken(now.shakes_for), moves_.cross = shaken(now.abilities_shake_for);
}

// Names come and go and the corner makes room for a lesson, also where nothing moves: at once then.
void Motion::make_room(const HudValues& now) {
    const auto seen = [&](float& left) {
        left = std::max(0.0f, left - kStep);
        return settings_.motion ? std::clamp(std::min(left / kNameGoes, (kNameSeconds - left) / kNameComes), 0.0f, 1.0f) : left > 0 ? 1.0f : 0.0f;
    };
    moves_.beam_name = seen(beam_name_), moves_.ability_name = seen(ability_name_);
    if (now.lesson_top > 0) moves_.lesson_top = now.lesson_top;
    near(moves_.lift, now.lesson_top > 0 ? 1 : 0, settings_.motion ? 8 : 1 / kStep);
}

// One pulse for each tone of the alarm, from when that begins: the brightest as the tone is the loudest, in its middle.
void Motion::warn(const HudValues& now) {
    const int all = energy_of(now);
    alarm_ = all < 1 || all >= kAlarmBelow ? -1 : alarm_ < 0 ? 0 : std::fmod(alarm_ + kStep, kAlarmEach);
    const bool is_low = all > 0 && all < settings_.low_energy;
    const float tone = std::sin(std::numbers::pi_v<float> * std::max(0.0f, alarm_) / kAlarmEach);
    moves_.low = !is_low ? 0 : settings_.motion ? std::lerp(kLeastRed, 1.0f, tone * tone) : 1;
}

void Motion::step(const HudValues& now, bool goes) {
    if (!now.is_there) last_beam_.reset();
    if (now.upper_seen <= 0 && now.lower_seen <= 0) return void(has_before_ = false);
    if (!has_before_) {
        stand(now);
        moves_.lift = now.lesson_top > 0 ? 1 : 0, moves_.lesson_top = now.lesson_top;
        beam_name_ = ability_name_ = moves_.beam_name = moves_.ability_name = 0;
        if (last_beam_ && *last_beam_ != now.beam) beam_name_ = kNameSeconds;   // she found it in a scene
    } else if (!goes) {
        return;
    } else {
        see_changes(now);
        settings_.motion ? follow(now) : stand(now);
        make_room(now);
    }
    warn(now);
    before_ = now, has_before_ = true, last_beam_ = now.beam;
}

}  // namespace msr::hud
