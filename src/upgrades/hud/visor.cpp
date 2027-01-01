#include "upgrades/hud/visor.h"

#include <algorithm>
#include <cmath>

#include "upgrades/hud/signs.h"

namespace msr::hud {

namespace {

constexpr float kDesignHeight = 1080;
constexpr float kThin = 3, kThick = 8;            // the lines
constexpr float kSlant = 0.28f;                   // of bars and tanks: how far the top is to the right, in heights

// The upper corner, from its upper left: the beam's core, and everything else from one edge at its right.
constexpr float kEdge = 132, kLong = 430, kUpperHeight = 200;
constexpr Point kCore{57, 95};
constexpr float kCoreRadius = 66;
constexpr float kNumberTop = 22, kNumberHeight = 64;
constexpr float kTankGap = 7, kLargestTank = 34;
constexpr int kMostTanks = 10;
constexpr float kEnergyBar = 99, kEnergyBarHeight = 7;
constexpr float kAmmoLine = 154, kAmmoHeight = 27, kAmmoEach = 142, kAmmoSign = 22;
constexpr float kAeion = 170, kAeionHeight = 15;
constexpr float kFaint = 0.6f;                    // what a shot doesn't use up now, as in the original

// The lower corner, upwards from the line at its bottom.
constexpr Point kCross{120, -124};
constexpr float kCrossAcross = 82.5f, kCrossDown = 69.3f, kCrossSign = 36.3f;
constexpr float kInfo = 292, kInfoAlone = 30;     // the middle of the signs: right of the cross, or without one
constexpr float kMetroidRow = -160, kDnaRow = -80;
constexpr float kInfoText = 42;
constexpr int kInRow = 5;                         // of a seal's places

Tint tint_of(uint32_t color, float alpha = 1) {
    return {float(color >> 16 & 0xFF) / 255, float(color >> 8 & 0xFF) / 255, float(color & 0xFF) / 255, alpha};
}

struct Visor {
    Canvas& canvas;
    const HudValues& has;
    const NewHudSettings& set;
    Tint white = tint_of(set.text), ground = tint_of(set.ground);

    Tint beam_color() const {
        const uint32_t colors[] = {set.power_beam, set.ice_beam, set.wave_beam, set.spazer_beam, set.plasma_beam, set.grapple_beam};
        return tint_of(colors[size_t(has.beam)]);
    }
    Tint ammo_color(size_t kind) const { return tint_of(kind == 0 ? set.missiles : kind == 1 ? set.super_missiles : set.power_bombs); }
    void ammo_sign(size_t kind, Point at, float size, const Tint& color) const { kind == 2 ? bomb(canvas, at, size, color) : rocket(canvas, at, size, color); }

    // What she fires now: the beam, or the kind that is readied in its place.
    void core() const {
        canvas.part("core");
        const auto readied = std::ranges::find_if(has.ammo, &HudValues::Ammo::is_readied);
        const bool is_readied = readied != has.ammo.end();
        const size_t kind = size_t(readied - has.ammo.begin());
        const float seen = has.is_ball && !is_readied ? 0.4f : 1;
        const Tint color = (is_readied ? ammo_color(kind) : beam_color()).faded(seen);
        canvas.fill(hexagon(kCore, kCoreRadius), ground.faded(0.85f));
        canvas.part("");
        canvas.glow(kCore, kCoreRadius * 1.1f, color, {{0, 0.5f}, {0.5f, 0.2f}, {1, 0}});
        if (is_readied) {
            ammo_sign(kind, {kCore.x - 2, kCore.y + 2}, 1.55f, color);
        } else {
            canvas.disc(kCore, kCoreRadius * 0.46f, color);
            canvas.glow(kCore, kCoreRadius * 0.58f, white.faded(seen), {{0, 0.95f}, {0.35f, 0.35f}, {1, 0}});
        }
        canvas.part("core");
        canvas.stroke(hexagon(kCore, kCoreRadius), kThin, white.faded(0.85f), true);
        for (const Line& each : dashes(hexagon(kCore, kCoreRadius * 0.78f), 26, 16, 0)) canvas.stroke(each, kThin, color);
    }

    void energy() const {
        const auto hit = [&](const Tint& c) { return Tint{c.r * has.energy_color.r, c.g * has.energy_color.g, c.b * has.energy_color.b, 1}; };
        const Tint color = hit(white), tank_color = hit(tint_of(set.tank));
        canvas.part("energy");
        canvas.number(kEdge, kNumberTop + kNumberHeight, kNumberHeight, has.energy, 2, color);
        const float from = kEdge + canvas.width_of(kNumberHeight, U"00") + 12, slant = kSlant * kNumberHeight;
        const float tank = std::min(kLargestTank, (kEdge + kLong - slant - from - float(kMostTanks - 1) * kTankGap) / float(kMostTanks));
        canvas.part("tanks");
        for (int i = 0; i < std::min(has.most_tanks, kMostTanks); ++i) {
            canvas.bar(from + float(i) * (tank + kTankGap), kNumberTop, tank, kNumberHeight, i < has.tanks ? tank_color : white.faded(0.2f), slant);
        }
        canvas.part("energy bar");
        canvas.bar(kEdge, kEnergyBar, kLong, kEnergyBarHeight, white.faded(0.18f));
        canvas.bar(kEdge, kEnergyBar, kLong * float(has.energy) / 99, kEnergyBarHeight, color);
        canvas.part("upper line");
        canvas.bar(kEdge, 0, kLong, kThin, color), canvas.bar(kEdge, 0, 150, kThick, color);
        canvas.bar(kEdge, kUpperHeight, kLong, kThin, white.faded(0.7f));
    }

    void ammo() const {
        static constexpr const char* kNames[] = {"missiles", "super missiles", "power bombs"};
        float x = kEdge;
        for (size_t i = 0; i < has.ammo.size(); ++i) {
            const HudValues::Ammo& its = has.ammo[i];
            if (!its.is_there) continue;
            const float seen = its.is_readied ? 1 : kFaint;
            canvas.part(kNames[i]);
            ammo_sign(i, {x + kAmmoSign, kAmmoLine - kAmmoHeight / 2}, i == 2 ? 0.9f : 0.85f, ammo_color(i).faded(its.is_readied ? 1 : 0.8f));
            canvas.number(x + kAmmoSign + 21, kAmmoLine, kAmmoHeight, its.has, 2, (its.is_full ? tint_of(set.full) : white).faded(std::max(seen, 0.75f)));
            x += kAmmoEach;
        }
    }

    void aeion() const {
        if (has.aeion_seen <= 0) return;
        const Tint from = tint_of(set.aeion, has.aeion_seen), to = tint_of(set.aeion_end, has.aeion_seen);
        canvas.part("aeion");
        canvas.bar(kEdge, kAeion, kLong, kAeionHeight, white.faded(0.18f * has.aeion_seen));
        canvas.bar(kEdge, kAeion, kLong * has.aeion_before, kAeionHeight, tint_of(set.spent, has.aeion_seen));
        canvas.bar(kEdge, kAeion, kLong * has.aeion, kAeionHeight, {from, {kEdge, 0}, to, {kEdge + kLong, 0}});
    }

    // Each at the right of what it fills.
    void reserve() const {
        const Tint colors[] = {tint_of(set.tank), tint_of(set.missiles), tint_of(set.aeion)};
        constexpr float kRows[] = {kEnergyBar + kEnergyBarHeight / 2, kAmmoLine - kAmmoHeight / 2, kAeion + kAeionHeight / 2};
        canvas.part("reserve tanks");
        for (size_t i = 0; i < has.reserve.size(); ++i) {
            if (!has.reserve[i].is_there) continue;
            const Line its = hexagon({kEdge + kLong + 26, kRows[i]}, 12);
            if (has.reserve[i].is_full) canvas.fill(its, colors[i]);
            canvas.stroke(its, 2.5f, has.reserve[i].is_full ? white : colors[i].faded(0.8f), true);
        }
    }

    void upper() const {
        canvas.part("");
        canvas.pane(0, 0, 720, kUpperHeight + kThin, ground, {{0, 0}, {0.08f, 0.4f}, {0.18f, 0.7f}, {0.7f, 0.45f}, {1, 0}});
        core(), energy(), ammo(), aeion(), reserve();
    }

    void cross() const {
        constexpr Point kPlaces[] = {{0, -kCrossDown}, {-kCrossAcross, 0}, {kCrossAcross, 0}, {0, kCrossDown}};
        for (size_t i = 0; i < has.abilities.size(); ++i) {
            const HudValues::Ability& its = has.abilities[i];
            const Point at{kCross.x + kPlaces[i].x, kCross.y + kPlaces[i].y};
            const Line outline = hexagon(at, kCrossSign);
            const float seen = has.abilities_seen;
            if (its.glow > 0) canvas.part(""), canvas.glow(at, kCrossSign * 1.7f, its.color, {{0, its.glow * seen}, {0.6f, its.glow * seen}, {1, 0}});
            canvas.part("abilities");
            canvas.fill(outline, ground.faded(0.8f * seen));
            const bool can_start = its.is_there && its.color.a < 1 && !its.changes;   // in the original a faint sign is one that is ready
            const bool filled = its.is_on || (its.is_chosen && can_start);
            if (its.is_on) canvas.fill(outline, its.color.faded(seen));
            else if (filled) canvas.fill(outline, tint_of(set.chosen, seen));
            canvas.stroke(outline, its.is_chosen ? 4 : 2.5f, (its.is_chosen && !filled ? tint_of(set.chosen) : white).faded(seen * (its.is_chosen ? 1 : its.is_there ? 0.75f : 0.3f)), true);
            if (!its.is_there) continue;
            const Tint sign = filled ? ground.faded(seen) : its.changes ? its.color.faded(seen) : can_start ? Tint{its.color.r, its.color.g, its.color.b, 0.9f * seen} : mixed(its.color, white, 0.25f).faded(seen);
            ability(canvas, i, at, 1.14f, sign);
        }
    }

    void metroids(float x) const {
        const Point sign{x, kMetroidRow};
        canvas.part("");
        if (has.detector_light.a > 0) canvas.glow(sign, 62, has.detector_light, {{0, 0.75f}, {0.4f, 0.4f}, {1, 0}});
        canvas.part("metroids");
        metroid(canvas, sign, 1.45f, tint_of(set.metroids, has.detector_still));
        if (has.detector.a > 0) metroid(canvas, sign, 1.45f, has.detector);
        canvas.number(x + kInfoText, kMetroidRow + 18, 36, has.metroids, 1, white);
    }

    // What she carries, and while a seal is in use its places: as many as it wants, and those filled that have got one.
    void dna(float x) const {
        const Tint green = tint_of(set.dna);
        canvas.part("dna");
        helix(canvas, {x, kDnaRow}, 1.25f, green);
        canvas.number(x + kInfoText, kDnaRow + 18, 36, has.dna, 1, white);
        if (has.seal_wants <= 0) return;
        canvas.part("seal");
        const int rows = (has.seal_wants + kInRow - 1) / kInRow, across = (has.seal_wants + rows - 1) / rows;
        const float radius = rows > 1 ? 12 : 14, each = radius * 2.15f, down = radius * 1.85f;
        const float from = x + kInfoText + canvas.width_of(36, U"00") + 12 + radius;
        for (int i = 0; i < has.seal_wants; ++i) {
            const int row = i / across;
            const Line place = hexagon({from + (float(i % across) + (row % 2 ? 0.5f : 0)) * each, kDnaRow + (float(row) - float(rows - 1) / 2) * down}, radius);
            canvas.fill(place, i < has.seal_has ? green : ground.faded(0.6f));
            canvas.stroke(place, 2.5f, white.faded(i < has.seal_has ? 1 : 0.7f), true);
        }
    }

    void lower(float lower_seen, float upper_seen, const auto& put) const {
        const bool has_cross = has.abilities_seen > 0;
        const float x = has_cross ? kInfo : kInfoAlone, height = has_cross ? 250 : 212, wide = has_cross ? 610 : 350;
        put(lower_seen);
        canvas.part("");
        canvas.pane(0, -height, wide, height, ground, {{0, 0.7f}, {0.6f, 0.45f}, {1, 0}}, 70);
        canvas.part("lower line");
        canvas.bar(0, 0, wide - 76, kThin, white.faded(0.7f)), canvas.bar(0, 0, 110, kThick, white);
        metroids(x), dna(x);
        put(upper_seen);                          // the cross is in the original's upper panel
        if (has_cross) cross();
    }
};

}  // namespace

void draw_visor(Canvas& canvas, const HudValues& values, const NewHudSettings& settings, const View& view) {
    const Visor visor{canvas, values, settings};
    const float scale = float(view.height) / kDesignHeight * float(settings.size) / 100;
    const float left = std::round(float(view.x) + float(view.width * settings.across) / 100), down = std::round(float(view.height * settings.down) / 100);
    canvas.put(left, float(view.y) + down, scale, values.upper_seen);
    if (values.upper_seen > 0) visor.upper();
    const float bottom = float(view.y + view.height) - down - std::round(kThick * scale);
    visor.lower(values.lower_seen, values.upper_seen, [&](float seen) { canvas.put(left, bottom, scale, seen); });
}

}  // namespace msr::hud
