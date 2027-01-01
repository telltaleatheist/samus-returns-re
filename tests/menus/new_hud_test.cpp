// The new HUD's two corners with made-up values: nothing lies over anything else, everything begins at one edge and stays in the view, and the triangles cover what they should.
// Without a graphics card: the triangles are only looked at.
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ranges>
#include <set>
#include <string>
#include <string_view>

#include "rekit/sdl/theme.h"
#include "upgrades/hud/visor.h"
#include "upgrades/hud/words.h"
#include "upgrades/more_letters.h"

using namespace msr;
using namespace msr::hud;

namespace {

int failures = 0;
void check(bool good, const std::string& what) {
    if (!good && ++failures < 20) std::printf("WRONG: %s\n", what.c_str());
}

// How much the triangles cover, in pixels, each by its alpha.
struct Covered : gfx::Renderer {
    double all = 0;
    void clear(const gfx::ScreenClear&) override {}
    bool copy_picture(const gfx::PictureCopy&) override { return false; }
    void draw(const gfx::DrawSettings& s, const gfx::Draw& draw) override {
        const auto* const order = static_cast<const uint16_t*>(draw.indices);
        const auto at = [&](int input, uint32_t i) { return reinterpret_cast<const float*>(static_cast<const char*>(s.inputs[input].data) + size_t(order[i]) * s.inputs[input].stride); };
        for (uint32_t i = 0; i < draw.count; i += 3) {
            const float *const a = at(0, i), *const b = at(0, i + 1), *const c = at(0, i + 2);
            const double twice = double(b[0] - a[0]) * double(c[1] - a[1]) - double(b[1] - a[1]) * double(c[0] - a[0]);
            all += std::fabs(twice) / 2 * s.viewport.width * s.viewport.height / 4 * double(at(1, i)[3] + at(1, i + 1)[3] + at(1, i + 2)[3]) / 3;
        }
    }
};

HudValues given(int energy, int tanks, int most, int missiles, int kinds, bool abilities, int wants) {
    HudValues v;
    v.is_there = true, v.upper_seen = v.lower_seen = 1;
    v.energy = energy, v.tanks = tanks, v.most_tanks = most, v.metroids = 40, v.dna = 10;
    for (int i = 0; i < kinds; ++i) v.ammo[size_t(i)] = {true, false, i == 1, i == 0 ? missiles : 48};
    for (auto& each : v.reserve) each = {most > 4, tanks > 4};
    v.seal_wants = wants, v.seal_has = wants / 2;
    if (!abilities) return v;
    v.aeion_seen = v.abilities_seen = 1, v.aeion = 0.5f, v.aeion_before = 0.6f;
    for (auto& each : v.abilities) each = {true, &each == &v.abilities[0], false, false, {0, 1, 0, 0.6f}, 0};
    return v;
}

void nothing_overlaps(Canvas& canvas, const View& view, int size, const HudValues& values, const Moves& moves) {
    NewHudSettings settings;
    settings.size = size;
    const Corners corners = corners_of(values, moves, settings, float(view.width) / float(view.height));
    const float line = std::max(2.0f, 2 * unit_of(settings, view.height));     // half of one may lie outside
    Moves rests = moves;
    rests.both = rests.upper = {};
    canvas.begin(view.height);
    draw_visor(canvas, values, rests, {}, settings, view);
    for (const Canvas::Part& each : canvas.parts()) {
        const Box& a = each.box;
        if (each.name.empty() || a.right < a.left) continue;
        const Box whole = a.top < float(view.y) + float(view.height) / 2 ? corners.upper : corners.lower;
        const auto x = [&](float share) { return float(view.x) + share * float(view.width); };
        const auto y = [&](float share) { return float(view.y) + share * float(view.height); };
        check(a.left >= x(whole.left) - line && a.right <= x(whole.right) + line && a.top >= y(whole.top) - line && a.bottom <= y(whole.bottom) + line, std::string(each.name) + " is in the corner that gives way, at " + std::to_string(size) + " and " + std::to_string(view.height));
    }
    canvas.begin(view.height);
    draw_visor(canvas, values, moves, {U"Beam", U"Something rather long to say here"}, settings, view);
    const std::string where = std::to_string(view.width) + " by " + std::to_string(view.height) + " at " + std::to_string(size) + ", energy " + std::to_string(values.tanks) + " and " + std::to_string(values.energy) + ": ";
    static const std::set<std::string_view> kAtEdge{"energy", "energy bar", "upper line", "missiles", "aeion"};
    float edge = 0;
    for (const Canvas::Part& each : canvas.parts())
        if (each.name == "energy bar") edge = each.box.left;
    const auto& parts = canvas.parts();
    for (size_t i = 0; i < parts.size(); ++i) {
        const Box& a = parts[i].box;
        if (parts[i].name.empty() || a.right < a.left) continue;
        check(a.left >= float(view.x) && a.top >= float(view.y) && a.right <= float(view.x + view.width) && a.bottom <= float(view.y + view.height), where + std::string(parts[i].name) + " is outside");
        if (kAtEdge.contains(parts[i].name)) check(std::fabs(a.left - edge) <= 1.5f, where + std::string(parts[i].name) + " begins at " + std::to_string(a.left) + ", not " + std::to_string(edge));
        for (size_t k = 0; k < i; ++k) {
            const Box& b = parts[k].box;
            if (parts[k].name.empty() || parts[k].name == parts[i].name || parts[i].name == "upper line" || parts[k].name == "upper line") continue;   // that one is above and below all
            check(a.left >= b.right || b.left >= a.right || a.top >= b.bottom || b.top >= a.bottom, where + std::string(parts[i].name) + " lies over " + std::string(parts[k].name));
        }
    }
}

// What moves, step by step.
void moves_and_rests() {
    NewHudSettings settings;
    HudValues now = given(50, 2, 5, 20, 1, true, 4);
    now.beam = Beam::kIce;
    Motion motion(settings);
    const auto steps = [&](int count, bool goes = true) { for (int i = 0; i < count; ++i) motion.step(now, goes); };
    steps(1);
    check(motion.moves().trail == 0 && motion.moves().beam_name == 0 && motion.moves().ability_name == 0 && motion.moves().core.b == 1, "as it comes, all is as it is");
    steps(40);
    now.energy = 90, now.tanks = 1, now.shakes_for = 0.1f, now.beam = Beam::kPlasma, now.ammo[0].has = 19, now.dna = 11, now.lesson_top = 0.8f, now.abilities[0].is_chosen = false, now.abilities[2].is_chosen = true;
    steps(3);
    const Moves hit = motion.moves();
    check(hit.trail == 99 && hit.breaks[1] > 0 && hit.breaks[0] == 0 && hit.upper.x != 0 && hit.kicks[0] > 0 && hit.dna > 0 && hit.flash > 0 && hit.beam_name > 0 && hit.ability_name > 0 && hit.lift > 0 && hit.lift < 1 && hit.chosen[2] > 0, "a hit, a tank less, another beam, a missile, DNA, another ability and a lesson are seen");
    steps(20, false);
    check(std::memcmp(&hit, &motion.moves(), sizeof hit) == 0, "a pause holds it still");
    now.abilities_shake_for = 0.1f;
    steps(1);
    check(hit.cross.x == 0 && motion.moves().cross.x != 0 && motion.moves().cross.x == motion.moves().upper.x, "the cross of the abilities shakes by a blow that takes them, and by no other");
    now.shakes_for = now.abilities_shake_for = -1, now.lesson_top = 0;
    steps(150);
    const Moves rest = motion.moves();
    check(rest.trail <= 90 && rest.breaks[1] == 0 && rest.upper.x == 0 && rest.cross.x == 0 && rest.kicks[0] == 0 && rest.dna == 0 && rest.flash == 0 && rest.beam_name == 0 && rest.ability_name == 0 && rest.lift < 0.01f && rest.chosen[0] < 0.01f, "after a while it rests");
    now.tanks = 2;
    steps(2);
    check(motion.moves().fills[1] > 0, "a tank that is filled is seen");

    // Little energy: a pulse for each tone of the alarm, 0.41 seconds long, and none with more energy or a full tank.
    now.tanks = 0, now.energy = 31;
    steps(5);
    check(motion.moves().low == 0, "31 isn't little");
    now.energy = 29;
    float least = 1, most = 0;
    int peaks = 0;
    for (float before = 0, rises = 0; const int i : std::views::iota(0, 123)) {
        steps(1);
        const float low = motion.moves().low;
        peaks += low < before && rises > 0, rises = low - before, before = low;
        if (i) least = std::min(least, low), most = std::max(most, low);
    }
    check(peaks == 10 && least > 0.3f && least < 0.45f && most > 0.95f && most <= 1, "in 4.1 seconds the digits pulse ten times, not " + std::to_string(peaks) + ", and stay red");
    now.tanks = 1;
    steps(1);
    check(motion.moves().low == 0, "with a tank they don't");
    const GiveWayTo as_ever = give_way_to(Moves{}), nearly_dead = give_way_to(Moves{.low = 0.4f});
    check(as_ever.upper.samus && !as_ever.upper.fighters && as_ever.lower.samus && as_ever.lower.fighters, "the upper corner gives way to Samus alone, the lower one to creatures too");
    check(!nearly_dead.upper.samus && !nearly_dead.upper.fighters && nearly_dead.lower.samus && nearly_dead.lower.fighters, "as she is nearly dead the upper corner stays");

    // A beam that she finds in a scene, and one of another game.
    HudValues unseen = now;
    unseen.upper_seen = unseen.lower_seen = 0;
    motion.step(unseen, true);
    now.beam = Beam::kWave;
    steps(4);
    check(motion.moves().beam_name > 0 && motion.moves().flash == 0, "a beam found in a scene has its name shown after it");
    steps(90);
    motion.step({}, true);
    now.beam = Beam::kPower;
    steps(4);
    check(motion.moves().beam_name == 0, "another game's doesn't");

    settings.motion = false;
    now.beam = Beam::kPlasma;
    Motion still(settings);
    still.step(now, true);
    now.tanks = 0, now.shakes_for = 0.1f, now.place = {20, 0}, now.beam = Beam::kPower, now.ammo[0].has = 5, now.dna = 12, now.lesson_top = 0.8f;
    still.step(now, true);
    Moves wanted{.lift = 1, .lesson_top = 0.8f, .core = core_color(now, settings), .beam_name = 1, .low = 1};
    wanted.chosen[2] = 1;
    check(std::memcmp(&wanted, &still.moves(), sizeof wanted) == 0, "without motion only the name, the place above a lesson and the red of little energy come, at once");
}

double covered(Canvas& canvas, const auto& draw) {
    Covered covers;
    canvas.begin(400);
    draw();
    canvas.draw(covers, &canvas, 0, 0, 400, 400);
    return covers.all;
}

// A line with every sign and with letters of other languages, at two sizes: it is as long as it says, and each sign takes its room and stands on the line.
void words_in_line(const Letters& letters, Canvas& canvas) {
    check(can_write(letters, u"\u262F: pins, \u00C9t\u00E9 \u017C\u00F3\u0142w \uE043") && can_write(letters, u""), "signs, and letters of other languages that the font has, are written");
    check(!can_write(letters, u"Samus \u30B5") && !can_write(letters, u"\u0416") && !can_write(letters, u"\uE044"), "a line with one letter that it lacks isn't");
    std::u16string signs(1, u'\u26AD');
    for (char16_t c = 0x262E; c <= 0x2637; ++c) signs += c;
    for (char16_t c = 0xE040; c <= 0xE043; ++c) signs += c;
    for (const float capital : {12.0f, 24.0f}) {
        const auto box_of = [&](std::u16string_view line, float* ends) {
            canvas.begin(1440);
            canvas.part("line");
            *ends = write_line(canvas, 100, 200, capital, line, Tint{}, Tint{0, 0, 0, 1});
            return canvas.parts().back().box;
        };
        for (const char16_t each : signs) {
            float ends = 0;
            const Box its = box_of({&each, 1}, &ends);
            const std::string which = "the sign " + std::to_string(each) + " at " + std::to_string(capital);
            check(its.left >= 100 && its.right <= ends && its.right - its.left > capital, which + " keeps to its room");
            check(std::fabs((its.top + its.bottom) / 2 - (200 - capital / 2)) < 1 && its.bottom - its.top < 2 * capital, which + " is in the middle of the line");
        }
        float ends = 0;
        const std::u16string line = u"\u262F: pins   " + signs + u" L2 R2: zoom";
        const Box all = box_of(line, &ends);
        check(std::fabs(ends - 100 - width_of_line(canvas, capital, line)) < 1 && all.left >= 100 && all.right <= ends + 1, "a line is as long as it says");
    }
    const auto seen = [&](char16_t sign) { return covered(canvas, [&] { write_line(canvas, 100, 200, 100, {&sign, 1}, Tint{}, Tint{1, 1, 1, 0.5f}); }); };
    const double disc = 3.14159 * 72 * 72;
    for (const char16_t each : {u'\u2637', u'\uE040', u'\uE041', u'\uE042', u'\uE043'}) check(seen(each) > disc * 1.02 && seen(each) < disc * 1.2, "what is on the sign " + std::to_string(each) + " is drawn over its disc: " + std::to_string(seen(each) / disc));
}

// The names for a moment: in capitals, with letters that only the other font has once a player's table asks for it, and readable while their corner is dimmed.
void names_for_a_moment(Canvas& canvas) {
    check(name_in_capitals(u"blindaje el\u00E9ctrico #G#") == U"BLINDAJE EL\u00C9CTRICO" && name_in_capitals(u"no. # 1") == U"NO. # 1", "a mark of the game's isn't shown, a lone # is");
    check(name_in_capitals(u"\u017C\u00F3\u0142w \u010D\u013A\u0148 \u0131\u0219 \u00FF\u00DF\u00F7") == U"\u017B\u00D3\u0141W \u010C\u0139\u0147 I\u0218 \u0178\u00DF\u00F7", "Latin letters become capitals");
    check(name_in_capitals(u"\u03AC\u03B3\u03C2\u03CE \u0451\u0436\u044F\u0491\u0457 \u0139\u0416") == U"\u0391\u0393\u03A3\u03A9 \u0401\u0416\u042F\u0490\u0407 \u0139\u0416", "and so do Greek and Cyrillic ones");

    const rekit::sdl::Theme theme;
    Letters more({rekit::sdl::theme_font(theme, false), rekit::sdl::theme_font(theme, true), draw_more_letter});
    check(more.has(U'\u0416') && more.has(U'A') && !more.has(U'\u30B5') && can_write(more, u"\u0416 \u03A9"), "with the other font there are Cyrillic and Greek letters, and still no Japanese ones");
    for (const int size : {20, 60}) {
        const Letter own = more.letter(Weight::kBold, size, U'H'), other = more.letter(Weight::kBold, size, U'\u0416');
        check(std::abs(own.height - other.height) <= 1 && std::abs(own.top - other.top) <= 1 && other.advance > float(other.width) * 0.8f, "one of them is as high as the font's own and stands on the line");
    }

    Moves moves;
    moves.ability_name = 1;
    const auto seen = [&](const Names& names, float share) {
        return covered(canvas, [&] { draw_visor(canvas, given(99, 1, 1, 10, 1, true, 0), moves, names, NewHudSettings{.size = 150}, {0, 0, 400, 400}, {1, share}); });
    };
    const double bright = seen({U"", U"ARMOR"}, 1) - seen({}, 1), dimmed = seen({U"", U"ARMOR"}, 0.35f) - seen({}, 0.35f);
    check(bright > 0 && dimmed >= bright, "an ability's name doesn't dim with its corner");

    HudValues held = given(99, 1, 1, 10, 1, true, 0);
    double before = 0;
    for (const float share : {0.0f, 0.3f, 1.0f}) {
        held.ends_all = share;
        const double all = covered(canvas, [&] { draw_visor(canvas, held, Moves{}, {}, NewHudSettings{}, {0, 0, 400, 400}); });
        check(all > before + 1, "the red cross grows as the button is held");
        before = all;
    }
}

}  // namespace

int main() {
    const rekit::sdl::Theme theme;
    Letters letters({rekit::sdl::theme_font(theme, false), rekit::sdl::theme_font(theme, true)});   // the setup kit's, as the program has them
    check(letters.is_ready(), "the kit's letters are there");
    check(!Letters({{}, {1, 2, 3}}).is_ready(), "what is no font isn't taken for one");
    if (!letters.is_ready()) return 1;
    Canvas canvas(letters);

    Moves farthest{.both = {-7, 4.2f}, .upper = {-10, -4}, .lift = 1, .lesson_top = 0.83f, .beam_name = 1, .ability_name = 1};
    farthest.fills.fill(0.5f), farthest.chosen.fill(1);
    for (const View& view : {View{0, 0, 1278, 720}, View{1, 0, 2558, 1440}, View{160, 30, 1000, 600}})
        for (const int size : {60, 80, 140})
            for (const int energy : {0, 7, 11, 99})
                for (const int most : {0, 1, 5, 10})
                    for (const int wants : {0, 4, 10}) for (const Moves& moves : {Moves{}, farthest}) nothing_overlaps(canvas, view, size, given(energy, most / 2, most, most > 5 ? 250 : 24, most > 5 ? 3 : most > 1 ? 2 : 1, most > 0, wants), moves);

    for (const int height : {720, 1440}) {
        const View place{1000, 20, height * 284 / 1000, height * 15 / 100};
        canvas.begin(height);
        draw_map_frame(canvas, NewHudSettings{}, height, place, 1);
        const Box& its = canvas.parts().back().box;
        check(std::fabs(its.left - 1000) < 1 && std::fabs(its.top - 20) < 1 && std::fabs(its.right - float(1000 + place.width)) < 1 && std::fabs(its.bottom - float(20 + place.height)) < 1, "the map's frame is where the map is");
    }

    moves_and_rests();

    // A bar, a line, a disc, and a shape with a notch: as much as their outlines hold.
    const auto near = [](double got, double wanted, const char* what) { check(std::fabs(got - wanted) < wanted * 0.02 + 0.5, std::string(what) + " covers " + std::to_string(got) + ", not " + std::to_string(wanted)); };
    near(covered(canvas, [&] { canvas.bar(10, 10, 100, 20, Tint{}, 6); }), 2000, "a bar");
    near(covered(canvas, [&] { canvas.stroke({{10, 10}, {110, 10}, {110, 60}}, 4, Tint{}); }), 600, "a line");
    near(covered(canvas, [&] { canvas.stroke({{10, 10}, {110, 10}}, 0.5f, Tint{}); }), 50, "a thin line");
    near(covered(canvas, [&] { canvas.disc({200, 200}, 50, Tint{}); }), 7854, "a disc");
    near(covered(canvas, [&] { canvas.fill({{100, 100}, {200, 100}, {150, 130}, {200, 200}, {100, 200}}, Tint{}); }), 7500, "a shape with a notch");

    words_in_line(letters, canvas);
    names_for_a_moment(canvas);

    // A letter that the font lacks is seen all the same, and a full sheet begins anew with the next picture.
    const Letter unknown = letters.letter(Weight::kBold, 40, U'\u3042');
    check(unknown.width > 5 && unknown.height > 5, "a letter that it lacks leaves a box");
    for (int size = 100; size < 240; ++size)
        for (char32_t c = U'0'; c <= U'9'; ++c) letters.letter(Weight::kBold, size, c);
    const int side = letters.width();
    letters.begin_picture(400);
    check(letters.width() > side && letters.letter(Weight::kBold, 60, U'8').width > 0, "a full sheet grows");

    std::printf("new_hud: %d failed\n", failures);
    return failures ? 1 : 0;
}
