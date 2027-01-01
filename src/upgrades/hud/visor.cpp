#include "upgrades/hud/visor.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "upgrades/hud/signs.h"

namespace msr::hud {

namespace {

constexpr float kDesignHeight = 1080;
constexpr float kThin = 3, kThick = 8;            // the lines
constexpr float kSlant = 0.28f;                   // of bars and tanks: how far the top is to the right, in heights

// The upper corner, from its upper left: the beam's core, and everything else from one edge at its right.
constexpr float kEdge = 132, kLong = 430, kUpperHeight = 200;
constexpr float kUpperWidth = kEdge + kLong + 38;     // with the Reserve Tanks
constexpr Point kCore{57, 95};
constexpr float kCoreRadius = 66;
constexpr float kNumberTop = 22, kNumberHeight = 64;
constexpr float kTankGap = 7, kLargestTank = 34;
constexpr float kEnergyBar = 99, kEnergyBarHeight = 7;
constexpr float kAmmoLine = 154, kAmmoHeight = 32, kAmmoEach = 142, kAmmoSign = 24;
constexpr float kAeion = 170, kAeionHeight = 15;
constexpr float kFaint = 0.6f;                    // what a shot doesn't use up now, as in the original

// The lower corner, upwards from the line at its bottom.
constexpr Point kCross{120, -124};
constexpr float kCrossAcross = 82.5f, kCrossDown = 69.3f, kCrossSign = 36.3f;
constexpr float kInfo = 292, kInfoAlone = 30;     // the middle of the signs: right of the cross, or without one
constexpr float kMetroidRow = -160, kDnaRow = -80;
constexpr float kInfoText = 42, kCount = 40;      // the numbers there
constexpr float kName = 22, kNameSlides = 24;     // of a beam or an ability, for a moment
constexpr int kInRow = 5;                         // of a seal's places

Tint tint_of(uint32_t color, float alpha = 1) {
    return {float(color >> 16 & 0xFF) / 255, float(color >> 8 & 0xFF) / 255, float(color & 0xFF) / 255, alpha};
}

Point lower_size(const HudValues& has) { return has.abilities_seen > 0 ? Point{610, 250} : Point{350, 212}; }

// Where the corners are at rest: their left edge, the top of the upper one and the bottom line of the lower one, in pixels.
struct Places {
    float scale, left, top, bottom;
};
Places places_of(const Moves& moves, const NewHudSettings& settings, const View& view) {
    Places at{};
    at.scale = unit_of(settings, view.height);
    at.left = std::round(float(view.x) + float(view.width * settings.across) / 100);
    const float down = std::round(float(view.height * settings.down) / 100);
    at.top = float(view.y) + down;
    const float bottom = float(view.y + view.height) - down - std::round(kThick * at.scale);
    const float over_lesson = float(view.y) + float(view.height) * moves.lesson_top - 2 * kThick * at.scale;
    at.bottom = bottom - std::round(std::max(0.0f, bottom - over_lesson) * moves.lift);
    return at;
}

struct Visor {
    Canvas& canvas;
    const HudValues& has;
    const Moves& moves;
    const Names& names;
    const NewHudSettings& set;
    Tint white = tint_of(set.text), ground = tint_of(set.ground);

    Tint ammo_color(size_t kind) const { return tint_of(kind == 0 ? set.missiles : kind == 1 ? set.super_missiles : set.power_bombs); }
    void ammo_sign(size_t kind, Point at, float size, const Tint& color) const { kind == 2 ? bomb(canvas, at, size, color) : rocket(canvas, at, size, color); }

    // What she fires now: the beam, or the kind that is readied in its place.
    void core() const {
        canvas.part("core");
        const auto readied = std::ranges::find_if(has.ammo, &HudValues::Ammo::is_readied);
        const bool is_readied = readied != has.ammo.end();
        const size_t kind = size_t(readied - has.ammo.begin());
        const float seen = has.is_ball && !is_readied ? 0.4f : 1;
        const Tint color = moves.core.faded(seen);
        const float larger = 1 + moves.breath + 0.25f * moves.flash;
        canvas.fill(hexagon(kCore, kCoreRadius), ground.faded(0.85f));
        canvas.part("");
        canvas.glow(kCore, kCoreRadius * 1.1f * larger, color, {{0, 0.5f + 0.3f * moves.flash}, {0.5f, 0.2f + 0.15f * moves.flash}, {1, 0}});
        if (is_readied) {
            ammo_sign(kind, {kCore.x - 2 + 12 * moves.kicks[kind], kCore.y + 2 - 12 * moves.kicks[kind]}, 1.55f, color);
        } else {
            canvas.disc(kCore, kCoreRadius * 0.46f * larger, color);
            canvas.glow(kCore, kCoreRadius * 0.58f * larger, white.faded(seen), {{0, 0.95f}, {0.35f, 0.35f}, {1, 0}});
        }
        canvas.part("core");
        canvas.stroke(hexagon(kCore, kCoreRadius), kThin, white.faded(0.85f), true);
        for (const Line& each : dashes(hexagon(kCore, kCoreRadius * 0.78f), 26, 16, -moves.turn)) canvas.stroke(each, kThin, color);
    }

    void energy() const {
        const auto hit = [&](const Tint& c) { return Tint{c.r * has.energy_color.r, c.g * has.energy_color.g, c.b * has.energy_color.b, 1}; };
        const Tint color = hit(white), tank_color = hit(tint_of(set.tank));
        canvas.part("energy");
        canvas.number(kEdge, kNumberTop + kNumberHeight, kNumberHeight, has.energy, 2, mixed(color, tint_of(set.low), moves.low));
        const float from = kEdge + canvas.width_of(kNumberHeight, U"00") + 12, slant = kSlant * kNumberHeight;
        const float tank = std::min(kLargestTank, (kEdge + kLong - slant - from - float(kMostTanks - 1) * kTankGap) / float(kMostTanks));
        canvas.part("tanks");
        for (int i = 0; i < std::min(has.most_tanks, kMostTanks); ++i) {
            const float x = from + float(i) * (tank + kTankGap), fills = moves.fills[size_t(i)], share = 1 - fills * fills;
            const bool is_full = i < has.tanks;
            if (!is_full || share < 1) canvas.bar(x, kNumberTop, tank, kNumberHeight, white.faded(0.2f), slant);
            if (is_full) canvas.bar(x, kNumberTop + kNumberHeight * (1 - share), tank, kNumberHeight * share, mixed(tank_color, white, fills), slant * share);
        }
        canvas.part("");
        for (int i = 0; i < kMostTanks; ++i) {       // in two halves
            const float left = moves.breaks[size_t(i)], gone = 1 - left, x = from + float(i) * (tank + kTankGap), half = kNumberHeight / 2;
            if (left <= 0) continue;
            const Tint color_of_it = mixed(tank_color, white, left).faded(left);
            canvas.bar(x + slant / 2 + 26 * gone, kNumberTop - 30 * gone, tank, half, color_of_it, slant / 2);
            canvas.bar(x + 10 * gone, kNumberTop + half + 26 * gone * gone, tank, half, color_of_it, slant / 2);
        }
        canvas.part("energy bar");
        canvas.bar(kEdge, kEnergyBar, kLong, kEnergyBarHeight, white.faded(0.18f));
        if (moves.trail > float(has.energy)) canvas.bar(kEdge, kEnergyBar, kLong * moves.trail / 99, kEnergyBarHeight, tint_of(set.spent));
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
            ammo_sign(i, {x + kAmmoSign + 7 * moves.kicks[i], kAmmoLine - kAmmoHeight / 2 - 7 * moves.kicks[i]}, i == 2 ? 1 : 0.93f, ammo_color(i).faded(its.is_readied ? 1 : 0.8f));
            canvas.number(x + kAmmoSign + 24, kAmmoLine, kAmmoHeight, its.has, 2, (its.is_full ? tint_of(set.full) : white).faded(std::max(seen, 0.75f)));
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
        constexpr float kHalf = 34;                  // of the light, which is brightest in its middle and ends with the bar
        for (const float way : {-1.0f, 1.0f}) {
            const float middle = kEdge + moves.light, end = middle + way * kHalf, most = kEdge + kLong * has.aeion;
            const float left = std::clamp(std::min(middle, end), kEdge, most), right = std::clamp(std::max(middle, end), kEdge, most);
            if (moves.light >= 0 && right > left) canvas.bar(left, kAeion, right - left, kAeionHeight, {white.faded(0.6f * has.aeion_seen), {middle, 0}, white.faded(0), {end, 0}});
        }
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

    void name(float x, float y, std::u32string_view text, float seen, float most, const Tint& color, bool on_dark) const {
        if (seen <= 0 || text.empty()) return;
        const float wide = canvas.width_of(kName, text), capital = kName * std::min(1.0f, most / wide), from = x - (1 - seen) * kNameSlides;
        canvas.part("");
        if (on_dark) canvas.pane(x - 30, y - kName - 10, std::min(wide, most) + 80, kName + 20, ground, {{0, 0}, {0.15f, 0.55f * seen}, {0.7f, 0.45f * seen}, {1, 0}});
        canvas.part("name");
        canvas.text(from, y, capital, text, color.faded(seen));
    }

    void upper() const {
        canvas.part("");
        canvas.pane(0, 0, 720, kUpperHeight + kThin, ground, {{0, 0}, {0.08f, 0.4f}, {0.18f, 0.7f}, {0.7f, 0.45f}, {1, 0}});
        core(), energy(), ammo(), aeion(), reserve();
        name(kEdge, kUpperHeight + 44, names.beam, moves.beam_name, kLong, mixed(moves.core, white, 0.25f), true);
    }

    // Grows out between the four while the button is held that ends them all.
    void ends_all(Point middle) const {
        constexpr float kAcross = 54, kDown = 45;
        canvas.part("abilities");
        for (const float way : {-1.0f, 1.0f})
            canvas.stroke({{middle.x - kAcross * has.ends_all, middle.y - way * kDown * has.ends_all}, {middle.x + kAcross * has.ends_all, middle.y + way * kDown * has.ends_all}}, 10, tint_of(set.low, has.abilities_seen), false, true);
    }

    void cross() const {
        constexpr Point kPlaces[] = {{0, -kCrossDown}, {-kCrossAcross, 0}, {kCrossAcross, 0}, {0, kCrossDown}};
        const Point middle{kCross.x + moves.cross.x, kCross.y + moves.cross.y};
        if (has.ends_all > 0) ends_all(middle);
        for (size_t i = 0; i < has.abilities.size(); ++i) {
            const HudValues::Ability& its = has.abilities[i];
            const Point at{middle.x + kPlaces[i].x, middle.y + kPlaces[i].y};
            const float larger = 1 + 0.15f * moves.starts[i], chosen = moves.chosen[i];
            const Line outline = hexagon(at, kCrossSign * larger);
            const float seen = has.abilities_seen;
            if (its.glow > 0) canvas.part(""), canvas.glow(at, kCrossSign * 1.7f, its.color, {{0, its.glow * seen}, {0.6f, its.glow * seen}, {1, 0}});
            canvas.part("abilities");
            canvas.fill(outline, ground.faded(0.8f * seen));
            const bool can_start = its.is_there && its.color.a < 1 && !its.changes;   // in the original a faint sign is one that is ready
            const float filled = its.is_on ? 1 : can_start ? chosen : 0;
            if (its.is_on) canvas.fill(outline, its.color.faded(seen));
            else if (filled > 0) canvas.fill(outline, tint_of(set.chosen, seen * filled));
            canvas.stroke(outline, 2.5f + 1.5f * chosen, mixed(white, tint_of(set.chosen), filled > 0 ? 0 : chosen).faded(seen * std::lerp(its.is_there ? 0.75f : 0.3f, 1.0f, chosen)), true);
            if (!its.is_there) continue;
            const Tint at_rest = its.changes ? its.color.faded(seen) : can_start ? Tint{its.color.r, its.color.g, its.color.b, 0.9f * seen} : mixed(its.color, white, 0.25f).faded(seen);
            ability(canvas, i, at, 1.14f * larger, mixed(at_rest, ground.faded(seen), filled));
        }
    }

    void metroids(float x) const {
        const Point sign{x, kMetroidRow};
        canvas.part("");
        if (has.detector_light.a > 0) canvas.glow(sign, 62, has.detector_light, {{0, 0.75f}, {0.4f, 0.4f}, {1, 0}});
        canvas.part("metroids");
        metroid(canvas, sign, 1.45f, tint_of(set.metroids, has.detector_still));
        if (has.detector.a > 0) metroid(canvas, sign, 1.45f, has.detector);
        canvas.number(x + kInfoText, kMetroidRow + kCount / 2, kCount, has.metroids, 1, white);
    }

    // What she carries, and while a seal is in use its places: as many as it wants, and those filled that have got one.
    void dna(float x) const {
        const Tint green = tint_of(set.dna);
        canvas.part("dna");
        if (moves.dna > 0) canvas.part(""), canvas.glow({x, kDnaRow}, 62, green, {{0, 0.8f * moves.dna}, {0.5f, 0.3f * moves.dna}, {1, 0}}), canvas.part("dna");
        helix(canvas, {x, kDnaRow}, 1.25f + 0.4f * moves.dna, mixed(green, white, moves.dna));
        canvas.number(x + kInfoText, kDnaRow + kCount / 2, kCount, has.dna, 1, white);
        if (has.seal_wants <= 0) return;
        canvas.part("seal");
        const int rows = (has.seal_wants + kInRow - 1) / kInRow, across = (has.seal_wants + rows - 1) / rows;
        const float radius = rows > 1 ? 12 : 14, each = radius * 2.15f, down = radius * 1.85f;
        const float from = x + kInfoText + canvas.width_of(kCount, U"00") + 12 + radius;
        for (int i = 0; i < has.seal_wants; ++i) {
            const int row = i / across;
            const Line place = hexagon({from + (float(i % across) + (row % 2 ? 0.5f : 0)) * each, kDnaRow + (float(row) - float(rows - 1) / 2) * down}, radius + (i == has.seal_has - 1 ? 7 * moves.place : 0));
            canvas.fill(place, i < has.seal_has ? mixed(green, white, i == has.seal_has - 1 ? moves.place : 0) : ground.faded(0.6f));
            canvas.stroke(place, 2.5f, white.faded(i < has.seal_has ? 1 : 0.7f), true);
        }
    }

    void lower(float left, const auto& put) const {
        const bool has_cross = has.abilities_seen > 0;
        const float x = has_cross ? kInfo : kInfoAlone;
        const auto [wide, height] = lower_size(has);
        put(has.lower_seen * left);
        canvas.part("");
        canvas.pane(0, -height, wide, height, ground, {{0, 0.7f}, {0.6f, 0.45f}, {1, 0}}, 70);
        canvas.part("lower line");
        canvas.bar(0, 0, wide - 76, kThin, white.faded(0.7f)), canvas.bar(0, 0, 110, kThick, white);
        metroids(x), dna(x);
        put(has.lower_seen);                      // what she just chose can be read in a fight too
        name(x - 24, -16, names.ability, moves.ability_name, wide - 76 - x + 24, tint_of(set.chosen), left < 1);
        put(has.upper_seen * left);               // the cross is in the original's upper panel
        if (has_cross) cross();
    }
};

}  // namespace

void draw_visor(Canvas& canvas, const HudValues& values, const Moves& moves, const Names& names, const NewHudSettings& settings, const View& view, const Shares& left) {
    const Visor visor{canvas, values, moves, names, settings};
    const Places at = places_of(moves, settings, view);
    const auto moved = [&](float units) { return std::round(units * at.scale); };      // everything of a corner by the same pixels
    const float aside = at.left + moved(moves.both.x), below = moved(moves.both.y);
    canvas.put(aside + moved(moves.upper.x), std::max(float(view.y), at.top + below + moved(moves.upper.y)), at.scale, values.upper_seen * left.upper);
    if (values.upper_seen > 0) visor.upper();
    visor.lower(left.lower, [&](float seen) { canvas.put(aside, at.bottom + below, at.scale, seen); });
}

GiveWayTo give_way_to(const Moves& moves) { return {{.samus = moves.low <= 0, .fighters = false}, {.samus = true, .fighters = true}}; }

Corners corners_of(const HudValues& values, const Moves& moves, const NewHudSettings& settings, float aspect) {
    const View view{0, 0, int(std::lround(kDesignHeight * aspect)), int(kDesignHeight)};
    const Places at = places_of(moves, settings, view);
    const auto part = [&](float top, float bottom, float wide) { return Box{at.left / float(view.width), top / float(view.height), (at.left + wide * at.scale) / float(view.width), bottom / float(view.height)}; };
    const Point lower = lower_size(values);
    return {part(at.top, at.top + (kUpperHeight + kThin) * at.scale, kUpperWidth), part(at.bottom - lower.y * at.scale, at.bottom + kThick * at.scale, lower.x)};
}

float unit_of(const NewHudSettings& settings, int view_height) { return float(view_height) / kDesignHeight * float(settings.size) / 100; }

void draw_map_frame(Canvas& canvas, const NewHudSettings& settings, int view_height, const View& place, float left) {
    const float unit = unit_of(settings, view_height), wide = float(place.width) / unit, high = float(place.height) / unit;
    const Tint white = tint_of(settings.text), faint = white.faded(0.7f);
    constexpr float kAcross = 110, kDown = 60;       // of the thick part, in its upper right corner
    canvas.put(float(place.x), float(place.y), unit, left);
    canvas.part("map");
    canvas.bar(0, 0, wide - kAcross, kThin, faint), canvas.bar(0, kThin, kThin, high - kThin, faint), canvas.bar(kThin, high - kThin, wide - kMapCut - kThin, kThin, faint);
    canvas.bar(wide - kThin, kDown, kThin, high - kMapCut - kDown, faint);
    canvas.stroke({{wide - kMapCut, high - kThin / 2}, {wide - kThin / 2, high - kMapCut}}, kThin, faint);
    canvas.bar(wide - kAcross, 0, kAcross, kThick, white), canvas.bar(wide - kThick, kThick, kThick, kDown - kThick, white);
}

}  // namespace msr::hud
