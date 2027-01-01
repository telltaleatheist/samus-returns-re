// The new HUD's two corners with made-up values: nothing lies over anything else, everything begins at one edge and stays in the view, and the triangles cover what they should.
// Without a graphics card: the triangles are only looked at.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <string_view>

#include "rekit/sdl/theme.h"
#include "upgrades/hud/visor.h"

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
    v.upper_seen = v.lower_seen = 1;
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
    now.shakes_for = -1, now.lesson_top = 0;
    steps(150);
    const Moves rest = motion.moves();
    check(rest.trail <= 90 && rest.breaks[1] == 0 && rest.upper.x == 0 && rest.kicks[0] == 0 && rest.dna == 0 && rest.flash == 0 && rest.beam_name == 0 && rest.ability_name == 0 && rest.lift < 0.01f && rest.chosen[0] < 0.01f, "after a while it rests");
    now.tanks = 2;
    steps(2);
    check(motion.moves().fills[1] > 0, "a tank that is filled is seen");

    settings.motion = false;
    Motion still(settings);
    still.step(now, true);
    now.tanks = 0, now.shakes_for = 0.1f, now.place = {20, 0}, now.beam = Beam::kPower, now.ammo[0].has = 5, now.dna = 12, now.lesson_top = 0.8f;
    still.step(now, true);
    Moves wanted{.lift = 1, .lesson_top = 0.8f, .core = core_color(now, settings), .beam_name = 1};
    wanted.chosen[2] = 1;
    check(std::memcmp(&wanted, &still.moves(), sizeof wanted) == 0, "without motion only the name and the place above a lesson come, at once");
}

double covered(Canvas& canvas, const auto& draw) {
    Covered covers;
    canvas.begin(400);
    draw();
    canvas.draw(covers, &canvas, 0, 0, 400, 400);
    return covers.all;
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
        for (const int size : {60, 80, 100})
            for (const int energy : {0, 7, 11, 99})
                for (const int most : {0, 1, 5, 10})
                    for (const int wants : {0, 4, 10}) for (const Moves& moves : {Moves{}, farthest}) nothing_overlaps(canvas, view, size, given(energy, most / 2, most, most > 5 ? 250 : 24, most > 5 ? 3 : most > 1 ? 2 : 1, most > 0, wants), moves);

    moves_and_rests();

    // A bar, a line, a disc, and a shape with a notch: as much as their outlines hold.
    const auto near = [](double got, double wanted, const char* what) { check(std::fabs(got - wanted) < wanted * 0.02 + 0.5, std::string(what) + " covers " + std::to_string(got) + ", not " + std::to_string(wanted)); };
    near(covered(canvas, [&] { canvas.bar(10, 10, 100, 20, Tint{}, 6); }), 2000, "a bar");
    near(covered(canvas, [&] { canvas.stroke({{10, 10}, {110, 10}, {110, 60}}, 4, Tint{}); }), 600, "a line");
    near(covered(canvas, [&] { canvas.stroke({{10, 10}, {110, 10}}, 0.5f, Tint{}); }), 50, "a thin line");
    near(covered(canvas, [&] { canvas.disc({200, 200}, 50, Tint{}); }), 7854, "a disc");
    near(covered(canvas, [&] { canvas.fill({{100, 100}, {200, 100}, {150, 130}, {200, 200}, {100, 200}}, Tint{}); }), 7500, "a shape with a notch");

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
