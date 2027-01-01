#include "upgrades/sharp_sheet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <optional>

#include "upgrades/jura.h"

namespace msr {
namespace {

constexpr float kSeen = 0.1f;         // less of a pixel than that is empty
constexpr float kLying = 0.78f;       // in the thick fonts, how thick a line that lies is beside one that stands, so that an e stays open
constexpr float kThick = 1.5f;        // from there on a font is one of those, in pixels
constexpr float kStandsFor = 0.4f;    // what the original has for a letter is lower than that part of it: only a dot for one that the font lacks
constexpr float kSignGray = 95.0f / 255;

struct Point {
    float x, y;
};
struct Box {   // in the original's pixels, within a letter's place
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float width() const { return x1 - x0; }
    float height() const { return y1 - y0; }
};

struct Pen {
    float stands = 1, lies = 1;   // how thick a font's lines are
};

float length(float x, float y) { return std::sqrt(x * x + y * y); }
float from_line(Point p, Point a, Point b) {
    const float across = b.x - a.x, down = b.y - a.y, all = across * across + down * down;
    const float along = all > 0 ? std::clamp(((p.x - a.x) * across + (p.y - a.y) * down) / all, 0.0f, 1.0f) : 0;
    return length(p.x - a.x - along * across, p.y - a.y - along * down);
}
float from_lines(Point p, std::initializer_list<Point> points) {
    float nearest = 1e6f;
    for (const Point* each = points.begin(); each + 1 < points.end(); ++each) nearest = std::min(nearest, from_line(p, each[0], each[1]));
    return nearest;
}
// Below 0 inside.
float from_box(Point p, const Box& box, float round) {
    const float x = std::abs(p.x - (box.x0 + box.x1) / 2) - box.width() / 2 + round, y = std::abs(p.y - (box.y0 + box.y1) / 2) - box.height() / 2 + round;
    return std::min(std::max(x, y), 0.0f) + length(std::max(x, 0.0f), std::max(y, 0.0f)) - round;
}
// What is in both, its corners a little round.
float in_both(float a, float b, float round) { return std::min(std::max(a + round, b + round), 0.0f) + length(std::max(a + round, 0.0f), std::max(b + round, 0.0f)) - round; }

// One letter's place, `times` as fine.
class Cell {
 public:
    Cell(int width, int height, int times) : times_(times), width_(width * times), height_(height * times), covered_(size_t(width_) * size_t(height_)) {}

    // `from_edge` gives how far a point is from the shape's edge, in the original's pixels, below 0 inside.
    template <typename Shape>
    void add(const Shape& from_edge) {
        each_point([&](Point p, float& covered) { covered = std::max(covered, std::clamp(0.5f - from_edge(p) * float(times_), 0.0f, 1.0f)); });
    }
    template <typename Work>
    void each_point(const Work& work) {
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x) work(Point{(float(x) + 0.5f) / float(times_), (float(y) + 0.5f) / float(times_)}, covered_[size_t(y * width_ + x)]);
    }
    void empty_row(int row) { std::fill_n(covered_.begin() + ptrdiff_t(row) * times_ * width_, size_t(width_) * size_t(times_), 0.0f); }

    int times() const { return times_; }
    int width() const { return width_; }
    int height() const { return height_; }
    float& at(int x, int y) { return covered_[size_t(y * width_ + x)]; }

 private:
    int times_, width_, height_;
    std::vector<float> covered_;
};

// What the original has in a letter's place.
struct Original {
    int width, height;
    std::vector<float> alpha;
    float at(int x, int y) const { return alpha[size_t(y * width + x)]; }
    float most_in_row(int y) const { return *std::max_element(alpha.begin() + ptrdiff_t(y) * width, alpha.begin() + ptrdiff_t(y + 1) * width); }

    // What is seen in those rows: a pixel that is partly covered counts as much as it is.
    std::optional<Box> seen(int from, int to) const {
        std::vector<float> columns(size_t(width), 0.0f), rows(size_t(height), 0.0f);
        for (int y = std::max(from, 0); y < std::min(to, height); ++y)
            for (int x = 0; x < width; ++x) columns[size_t(x)] = std::max(columns[size_t(x)], at(x, y)), rows[size_t(y)] = std::max(rows[size_t(y)], at(x, y));
        const auto ends = [](const std::vector<float>& of, float* first, float* last) {
            const auto is_seen = [](float each) { return each > kSeen; };
            const auto begins = std::find_if(of.begin(), of.end(), is_seen);
            if (begins == of.end()) return false;
            const auto after = std::find_if(of.rbegin(), of.rend(), is_seen);
            *first = float(begins - of.begin()) + 1 - *begins, *last = float(of.rend() - after) - 1 + *after;
            return *last > *first;
        };
        Box box;
        return ends(columns, &box.x0, &box.x1) && ends(rows, &box.y0, &box.y1) ? std::optional(box) : std::nullopt;
    }
    std::optional<Box> seen() const { return seen(0, height); }
};

Original original_of(const LetterSheet& sheet, const SheetLetter& its) {
    Original out{its.width, its.height, {}};
    out.alpha.reserve(size_t(its.width) * size_t(its.height));
    for (int y = 0; y < its.height; ++y)
        for (int x = 0; x < its.width; ++x) out.alpha.push_back(float(sheet.rgba[(size_t(its.y + y) * size_t(sheet.width) + size_t(its.x + x)) * 4 + 3]) / 255);
    return out;
}

const SheetLetter* find(const std::vector<SheetLetter>& font, char16_t which) {
    const auto found = std::ranges::find(font, which, &SheetLetter::which);
    return found == font.end() ? nullptr : &*found;
}

struct Style {
    Pen pen;
    Box capital;   // its H
};

Style style_of(const LetterSheet& sheet, const std::vector<SheetLetter>& font) {
    const SheetLetter* const its = find(font, u'H');
    if (!its) return {};
    const Original h = original_of(sheet, *its);
    const std::optional<Box> box = h.seen();
    if (!box) return {};
    std::vector<float> rows;
    for (int y = 0; y < h.height; ++y) {
        float all = 0;
        for (int x = 0; x < h.width; ++x) all += h.at(x, y);
        if (all > 0.5f) rows.push_back(all);
    }
    if (rows.empty()) return {};
    std::ranges::sort(rows);
    const float stem = rows[rows.size() / 2] / 2;
    return {{stem, stem > kThick ? stem * kLying : stem}, *box};
}

// How thick the lines of Jura's H are, in its units.
Pen jura_pen() {
    static const Pen its = [] {
        constexpr float kScale = 0.25f;
        const JuraPicture h = draw_jura(u'H', kScale, kScale), t = draw_jura(u'T', kScale, kScale);
        Pen pen;
        float across = 0, down = 0;
        for (int x = 0; x < h.width; ++x) across += float(h.covered[size_t(h.height / 4 * h.width + x)]) / 255;
        for (int y = 0; y < t.height; ++y) down += float(t.covered[size_t(y * t.width + t.width / 6)]) / 255;
        pen.stands = across / 2 / kScale, pen.lies = down / kScale;
        return pen;
    }();
    return its;
}

// Widens what is covered by so many pixels to the right and downwards.
void widen(std::vector<uint8_t>& covered, int width, int height, int across, int down) {
    const auto run = [&](size_t start, size_t step, int count, int more) {
        int left = 0;
        for (int i = 0; i < count; ++i) {
            uint8_t& each = covered[start + size_t(i) * step];
            if (each) left = more;
            else if (left > 0) --left, each = 1;
        }
    };
    if (across > 0)
        for (int y = 0; y < height; ++y) run(size_t(y) * size_t(width), 1, width, across);
    if (down > 0)
        for (int x = 0; x < width; ++x) run(size_t(x), size_t(width), height, down);
}

// How large a letter is drawn that is to be `wanted` long once its lines are as thick as the pen, and how much they are then widened.
struct Fit {
    float drawn, wider;
};
Fit fit(float wanted, float pen, float units, float line, float usual) {
    if (units < 1.8f * line) {   // nothing but a line: as an I, a period
        const float wider = std::max(0.0f, wanted - units * usual);
        return {wanted - wider, wider};
    }
    const float wider = pen - line * (wanted - pen) / (units - line);
    return wider > 0 && wider < wanted ? Fit{wanted - wider, wider} : Fit{wanted, 0};
}

// Jura's letter in that box, with lines as thick as the pen. False: it hasn't got it.
bool add_jura(Cell& cell, char16_t which, const Box& box, const Pen& pen, const Box& capital) {
    const JuraBox units = jura_box(which), h = jura_box(u'H');
    if (units.width <= 0 || units.height <= 0 || h.width <= 0 || box.width() <= 0 || box.height() <= 0) return false;
    const Pen line = jura_pen();
    const Fit across = fit(box.width(), pen.stands, float(units.width), line.stands, std::max(0.0f, capital.width() - pen.stands) / (float(h.width) - line.stands));
    const Fit down = fit(box.height(), pen.lies, float(units.height), line.lies, std::max(0.0f, capital.height() - pen.lies) / (float(h.height) - line.lies));
    const int steps = cell.times() > 4 ? 4 : 8, fine = cell.times() * steps;   // for each pixel of ours, and of the original's
    const JuraPicture its = draw_jura(which, across.drawn * float(fine) / float(units.width), down.drawn * float(fine) / float(units.height));
    const int wider = int(std::lround(across.wider * float(fine))), higher = int(std::lround(down.wider * float(fine)));
    const int width = its.width + wider, height = its.height + higher, left = int(std::lround(box.x0 * float(fine))), top = int(std::lround(box.y0 * float(fine)));
    std::vector<uint8_t> covered(size_t(width) * size_t(height));
    for (int y = 0; y < its.height; ++y)
        for (int x = 0; x < its.width; ++x) covered[size_t(y * width + x)] = its.covered[size_t(y * its.width + x)] > 127;
    widen(covered, width, height, wider, higher);
    const float one = 1.0f / float(steps * steps);
    for (int y = 0; y < height && top + y < cell.height() * steps; ++y)
        for (int x = 0; x < width && left + x < cell.width() * steps; ++x)
            if (covered[size_t(y * width + x)]) cell.at((left + x) / steps, (top + y) / steps) += one;
    return true;
}

// Accents.

enum class Mark : uint8_t { kGrave, kAcute, kHat, kTilde, kDots, kRing, kTail };
struct Marked {
    char16_t which, letter;
    Mark mark;
};
constexpr Marked kMarked[] = {
    {0xC0, u'A', Mark::kGrave}, {0xC1, u'A', Mark::kAcute}, {0xC2, u'A', Mark::kHat}, {0xC3, u'A', Mark::kTilde}, {0xC4, u'A', Mark::kDots}, {0xC5, u'A', Mark::kRing}, {0xC7, u'C', Mark::kTail},
    {0xC8, u'E', Mark::kGrave}, {0xC9, u'E', Mark::kAcute}, {0xCA, u'E', Mark::kHat}, {0xCB, u'E', Mark::kDots}, {0xCC, u'I', Mark::kGrave}, {0xCD, u'I', Mark::kAcute}, {0xCE, u'I', Mark::kHat},
    {0xCF, u'I', Mark::kDots}, {0xD1, u'N', Mark::kTilde}, {0xD2, u'O', Mark::kGrave}, {0xD3, u'O', Mark::kAcute}, {0xD4, u'O', Mark::kHat}, {0xD5, u'O', Mark::kTilde}, {0xD6, u'O', Mark::kDots},
    {0xD9, u'U', Mark::kGrave}, {0xDA, u'U', Mark::kAcute}, {0xDB, u'U', Mark::kHat}, {0xDC, u'U', Mark::kDots}, {0xDD, u'Y', Mark::kAcute},
    {0xE0, u'a', Mark::kGrave}, {0xE1, u'a', Mark::kAcute}, {0xE2, u'a', Mark::kHat}, {0xE3, u'a', Mark::kTilde}, {0xE4, u'a', Mark::kDots}, {0xE5, u'a', Mark::kRing}, {0xE7, u'c', Mark::kTail},
    {0xE8, u'e', Mark::kGrave}, {0xE9, u'e', Mark::kAcute}, {0xEA, u'e', Mark::kHat}, {0xEB, u'e', Mark::kDots}, {0xEC, u'i', Mark::kGrave}, {0xED, u'i', Mark::kAcute}, {0xEE, u'i', Mark::kHat},
    {0xEF, u'i', Mark::kDots}, {0xF1, u'n', Mark::kTilde}, {0xF2, u'o', Mark::kGrave}, {0xF3, u'o', Mark::kAcute}, {0xF4, u'o', Mark::kHat}, {0xF5, u'o', Mark::kTilde}, {0xF6, u'o', Mark::kDots},
    {0xF9, u'u', Mark::kGrave}, {0xFA, u'u', Mark::kAcute}, {0xFB, u'u', Mark::kHat}, {0xFC, u'u', Mark::kDots}, {0xFD, u'y', Mark::kAcute}, {0xFF, u'y', Mark::kDots}};

void add_mark(Cell& cell, Mark mark, const Box& box, float pen) {
    const float middle = (box.x0 + box.x1) / 2, height = box.height();
    const auto lines = [&](float thick, std::initializer_list<Point> points) { cell.add([&, thick](Point p) { return from_lines(p, points) - thick / 2; }); };
    const float line = std::min({pen, height * 0.7f, box.width() * 0.6f}), x0 = box.x0 + line / 2, x1 = box.x1 - line / 2, y0 = box.y0 + line / 2, y1 = box.y1 - line / 2;
    switch (mark) {
        case Mark::kGrave: return lines(line, {{x0, y0}, {x1, y1}});
        case Mark::kAcute: return lines(line, {{x1, y0}, {x0, y1}});
        case Mark::kHat: return lines(line, {{x0, y1}, {middle, y0}, {x1, y1}});
        case Mark::kTilde: {
            const float thin = std::min(line, height * 0.55f), high = (height - thin) / 2, down = (box.y0 + box.y1) / 2, from = box.x0 + thin / 2, wide = box.width() - thin;
            return cell.add([&](Point p) {
                float nearest = 1e6f;
                Point last{};
                for (int i = 0; i <= 16; ++i) {
                    const float along = float(i) / 16;
                    const Point next{from + along * wide, down - high * std::sin(along * 2 * std::numbers::pi_v<float>)};
                    if (i) nearest = std::min(nearest, from_line(p, last, next));
                    last = next;
                }
                return nearest - thin / 2;
            });
        }
        case Mark::kDots: {
            const float wide = std::min(std::max(pen, 1.0f), box.width() * 0.4f);
            return cell.add([&](Point p) { return std::min(from_box(p, {box.x0, box.y0, box.x0 + wide, box.y1}, 0.2f * wide), from_box(p, {box.x1 - wide, box.y0, box.x1, box.y1}, 0.2f * wide)); });
        }
        case Mark::kRing: {
            const float radius = std::min(box.width(), height) / 2, thin = std::min(pen, radius * 0.6f);
            return cell.add([&](Point p) { return std::abs(length(p.x - middle, p.y - (box.y0 + box.y1) / 2) - radius + thin / 2) - thin / 2; });
        }
        case Mark::kTail: {
            const float thin = std::min(line, height * 0.45f), low = box.y1 - thin / 2, turn = box.y0 + height * 0.35f, right = box.x1 - thin / 2;
            return lines(thin, {{middle, box.y0 - thin / 2}, {middle, turn}, {right, (turn + low) / 2}, {middle, low}, {box.x0 + thin / 2, low}});
        }
    }
}

// Letters of ours.

void add_flat_a(Cell& cell, const Box& box, const Pen& pen) {
    const float round = std::min(0.3f * box.width(), 0.3f * box.height()), ends = 0.2f * pen.stands, middle = box.y0 + 0.58f * box.height();
    const Box outer{box.x0, box.y0, box.x1, box.y1 + 2 * round}, inner{box.x0 + pen.stands, box.y0 + pen.lies, box.x1 - pen.stands, box.y1 + 2 * round};
    cell.add([&](Point p) {
        const float line = std::max(from_box(p, outer, round), -from_box(p, inner, std::max(0.0f, round - pen.stands)));
        return std::min(in_both(line, p.y - box.y1, ends), from_box(p, {box.x0 + pen.stands / 2, middle - pen.lies / 2, box.x1 - pen.stands / 2, middle + pen.lies / 2}, 0));
    });
}

void add_round_w(Cell& cell, const Box& box, const Pen& pen) {
    const float middle = (box.x0 + box.x1) / 2, half = pen.stands / 2, round = std::min(0.36f * (middle + half - box.x0), 0.3f * box.height()), ends = 0.2f * pen.stands;
    const auto foot = [&](Point p, float x0, float x1) {
        const Box outer{x0, box.y0 - 2 * round, x1, box.y1}, inner{x0 + pen.stands, box.y0 - 2 * round, x1 - pen.stands, box.y1 - pen.lies};
        return in_both(std::max(from_box(p, outer, round), -from_box(p, inner, std::max(0.0f, round - pen.stands))), box.y0 - p.y, ends);
    };
    cell.add([&](Point p) { return std::min(foot(p, box.x0, middle + half), foot(p, middle - half, box.x1)); });
}

void add_angles(Cell& cell, const Box& box, const Pen& pen, bool to_right) {
    const float thin = std::min({pen.stands, box.width() * 0.19f, box.height() * 0.3f}), each = box.width() * 0.46f;
    for (const float left : {box.x0, box.x1 - each}) {
        const float back = (to_right ? left : left + each) + (to_right ? thin : -thin) / 2, tip = (to_right ? left + each : left) + (to_right ? -thin : thin) / 2;
        cell.add([&](Point p) { return from_lines(p, {{back, box.y0 + thin / 2}, {tip, (box.y0 + box.y1) / 2}, {back, box.y1 - thin / 2}}) - thin / 2; });
    }
}

bool add_plain(Cell& cell, char16_t which, const Box& box, const Style& style) {
    if (g_letters_like_games && which == u'A') return add_flat_a(cell, box, style.pen), true;
    if (g_letters_like_games && (which == u'w' || which == u'W')) return add_round_w(cell, box, style.pen), true;
    return add_jura(cell, which == u'0' ? u'O' : which, box, style.pen, style.capital);   // Jura's 0 has a dot in it
}

bool add_marked(Cell& cell, const Marked& marked, const LetterSheet& sheet, const std::vector<SheetLetter>& font, const Original& its, const Box& box, const Style& style) {
    const SheetLetter* const plain = find(font, marked.letter == u'i' ? u'x' : marked.letter);   // as high as it is without its dot
    const std::optional<Box> alone = plain ? original_of(sheet, *plain).seen() : std::nullopt;
    if (!alone) return false;
    const bool is_below = marked.mark == Mark::kTail;
    const int parted = int(std::lround(is_below ? box.y0 + alone->height() : box.y1 - alone->height()));
    const std::optional<Box> letter = is_below ? its.seen(0, parted) : its.seen(parted, its.height), mark = is_below ? its.seen(parted, its.height) : its.seen(0, parted);
    if (!letter || !mark) return false;
    if (!add_plain(cell, marked.letter == u'i' ? u'I' : marked.letter, *letter, style)) return false;
    add_mark(cell, marked.mark, *mark, style.pen.stands);
    return true;
}

bool add_letter(Cell& cell, char16_t which, const LetterSheet& sheet, const std::vector<SheetLetter>& font, const Original& its, const Style& style) {
    const std::optional<Box> box = its.seen();
    if (!box) return true;
    if (box->height() * float(jura_box(u'H').height) < kStandsFor * style.capital.height() * float(jura_box(which).height)) return false;
    if (const auto* const marked = std::ranges::find(kMarked, which, &Marked::which); marked != std::end(kMarked) && add_marked(cell, *marked, sheet, font, its, *box, style)) return true;
    if (which == 0xAB || which == 0xBB) return add_angles(cell, *box, style.pen, which == 0xBB), true;
    if (which != u'i' && which != u'l') return add_plain(cell, which, *box, style);
    if (!add_jura(cell, u'I', *box, style.pen, style.capital)) return false;
    if (which == u'i')
        for (int y = int(box->y0) + 1; y < int(box->y1); ++y)
            if (its.most_in_row(y) < 0.3f) cell.empty_row(y);   // below its dot
    return true;
}

// Buttons: a light plate, a little darker at its lower edge, with a sign in gray.

enum class Plate : uint8_t { kDisc, kShoulder, kPad };
enum class Sign : uint8_t { kLetter, kDot, kNone, kCross, kCircle, kSquare, kTriangle };
struct Button {
    char16_t which;
    Plate plate;
    Sign sign;
    char16_t letter = 0;
    Point to = {};   // the way that the pad is pressed
};
constexpr Button kButtons[] = {{0x26AD, Plate::kShoulder, Sign::kLetter, u'R'}, {0x262E, Plate::kShoulder, Sign::kLetter, u'L'}, {0x262F, Plate::kDisc, Sign::kLetter, u'A'}, {0x2630, Plate::kDisc, Sign::kLetter, u'B'},
                               {0x2635, Plate::kDisc, Sign::kLetter, u'Y'}, {0x2636, Plate::kDisc, Sign::kLetter, u'X'}, {0x2631, Plate::kPad, Sign::kDot, 0, {0, -1}}, {0x2632, Plate::kPad, Sign::kDot, 0, {0, 1}},
                               {0x2633, Plate::kPad, Sign::kDot, 0, {1, 0}}, {0x2634, Plate::kPad, Sign::kDot, 0, {-1, 0}}, {0x2637, Plate::kDisc, Sign::kNone}, {0xE040, Plate::kDisc, Sign::kCross},
                               {0xE041, Plate::kDisc, Sign::kCircle}, {0xE042, Plate::kDisc, Sign::kSquare}, {0xE043, Plate::kDisc, Sign::kTriangle}};

void add_button(Cell& plate, Cell& sign, const Button& button, const Box& box) {
    const Point middle{(box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2};
    const float radius = std::min(box.width(), box.height()) / 2, line = 0.17f * radius;
    const auto at = [&](float x, float y) { return Point{middle.x + x * radius, middle.y + y * radius}; };
    const auto around = [&](float x, float y) { return Box{middle.x - x * radius, middle.y - y * radius, middle.x + x * radius, middle.y + y * radius}; };
    if (button.plate == Plate::kDisc) plate.add([&](Point p) { return length(p.x - middle.x, p.y - middle.y) - radius; });
    if (button.plate == Plate::kShoulder) plate.add([&](Point p) { return from_box(p, box, 0.28f * radius); });
    if (button.plate == Plate::kPad) plate.add([&](Point p) { return std::min(from_box(p, around(0.37f, 1), 0.12f * radius), from_box(p, around(1, 0.37f), 0.12f * radius)); });
    switch (button.sign) {
        case Sign::kLetter: {
            const JuraBox units = jura_box(button.letter), h = jura_box(u'H');
            const float high = 0.58f, wide = units.height ? high * float(units.width) / float(units.height) : high;
            const Box capital = around(high * float(h.width) / float(std::max(h.height, 1)), high);
            add_jura(sign, button.letter, around(wide, high), {line, line}, capital);
            break;
        }
        case Sign::kDot: sign.add([&](Point p) { return length(p.x - middle.x - button.to.x * 0.6f * radius, p.y - middle.y - button.to.y * 0.6f * radius) - 0.27f * radius; }); break;
        case Sign::kCross: sign.add([&](Point p) { return std::min(from_line(p, at(-0.43f, -0.43f), at(0.43f, 0.43f)), from_line(p, at(-0.43f, 0.43f), at(0.43f, -0.43f))) - line / 2; }); break;
        case Sign::kCircle: sign.add([&](Point p) { return std::abs(length(p.x - middle.x, p.y - middle.y) - 0.5f * radius) - line / 2; }); break;
        case Sign::kSquare: sign.add([&](Point p) { return std::abs(from_box(p, around(0.42f, 0.42f), 0)) - line / 2; }); break;
        case Sign::kTriangle: sign.add([&](Point p) { return from_lines(p, {at(0, -0.58f), at(0.54f, 0.36f), at(-0.54f, 0.36f), at(0, -0.58f)}) - line / 2; }); break;
        case Sign::kNone: break;
    }
}

uint8_t byte_of(float part) { return uint8_t(std::lround(std::clamp(part, 0.0f, 1.0f) * 255)); }

}  // namespace

int sharp_sheet_sizes(int times) {
    int sizes = 1;
    while (times >> sizes) ++sizes;
    return sizes;
}

std::vector<uint8_t> draw_sharp_sheet(const LetterSheet& from, int times, const std::atomic<bool>* stop) {
    const int width = from.width * times, height = from.height * times, sizes = sharp_sheet_sizes(times);
    size_t bytes = 0;
    for (int i = 0; i < sizes; ++i) bytes += size_t(width >> i) * size_t(height >> i) * 4;
    std::vector<uint8_t> out(bytes);
    for (int y = 0; y < height; ++y) {
        uint8_t* const row = out.data() + size_t(y) * size_t(width) * 4;
        if (y % times) {
            std::copy_n(row - size_t(width) * 4, size_t(width) * 4, row);
            continue;
        }
        for (int x = 0; x < width; ++x) std::copy_n(from.rgba.data() + (size_t(y / times) * size_t(from.width) + size_t(x / times)) * 4, 4, row + size_t(x) * 4);
    }
    for (const auto& font : from.fonts) {
        const Style style = style_of(from, font);
        if (!(style.pen.stands > 0) || style.capital.width() <= 0) continue;
        for (const SheetLetter& each : font) {
            if (stop && *stop) return {};
            if (each.width <= 0 || each.height <= 0 || each.x < 0 || each.y < 0 || each.x + each.width > from.width || each.y + each.height > from.height) continue;
            const Original its = original_of(from, each);
            Cell covered(each.width, each.height, times), sign(each.width, each.height, times);
            const auto* const button = std::ranges::find(kButtons, each.which, &Button::which);
            const std::optional<Box> box = its.seen();
            const bool is_button = button != std::end(kButtons) && box;
            if (is_button) add_button(covered, sign, *button, *box);
            else if (!add_letter(covered, each.which, from, font, its, style)) continue;
            const float middle = is_button ? (box->y0 + box->y1) / 2 : 0, half = is_button ? box->height() / 2 : 1;
            for (int y = 0; y < covered.height(); ++y)
                for (int x = 0; x < covered.width(); ++x) {
                    uint8_t* const pixel = out.data() + (size_t(each.y * times + y) * size_t(width) + size_t(each.x * times + x)) * 4;
                    const float lower = is_button ? std::clamp(((float(y) + 0.5f) / float(times) - middle) / half, 0.0f, 1.0f) * 0.12f : 0;
                    pixel[0] = pixel[1] = pixel[2] = byte_of(std::lerp(1 - lower, kSignGray, std::min(sign.at(x, y), 1.0f)));
                    pixel[3] = byte_of(covered.at(x, y));
                }
        }
    }
    const uint8_t* larger = out.data();
    uint8_t* to = out.data() + size_t(width) * size_t(height) * 4;
    for (int i = 1; i < sizes; ++i) {
        const int before = width >> (i - 1);
        for (int y = 0; y < height >> i; ++y)
            for (int x = 0; x < width >> i; ++x)
                for (int part = 0; part < 4; ++part) {
                    const uint8_t* const four = larger + (size_t(2 * y) * size_t(before) + size_t(2 * x)) * 4 + part;
                    *to++ = uint8_t((four[0] + four[4] + four[size_t(before) * 4] + four[size_t(before) * 4 + 4] + 2) / 4);
                }
        larger += size_t(before) * size_t(height >> (i - 1)) * 4;
    }
    return out;
}

}  // namespace msr
