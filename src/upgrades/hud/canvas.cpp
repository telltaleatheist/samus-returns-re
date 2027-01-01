#include "upgrades/hud/canvas.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace msr::hud {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kLongestMiter = 3;   // a sharp corner's, in half widths

Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, float by) { return {a.x * by, a.y * by}; }
float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
float cross(Point a, Point b) { return a.x * b.y - a.y * b.x; }
float length(Point a) { return std::sqrt(dot(a, a)); }
Point unit(Point a) {
    const float its = length(a);
    return its > 1e-6f ? a * (1 / its) : Point{0, 0};
}
Point left_of(Point way) { return {way.y, -way.x}; }   // seen along it, as y goes down

// From a corner to the line beside both of its edges, one pixel away from them.
Point miter(Point before, Point at, Point after) {
    Point a = left_of(unit(at - before)), b = left_of(unit(after - at));
    if (dot(a, a) == 0) a = b;
    if (dot(b, b) == 0) b = a;
    const Point half = unit(a + b);
    const float share = dot(half, a);
    return share > 1 / kLongestMiter ? half * (1 / share) : half * kLongestMiter;
}

float area(const Line& outline) {
    float twice = 0;
    for (size_t i = 0; i < outline.size(); ++i) twice += cross(outline[i], outline[(i + 1) % outline.size()]);
    return twice / 2;
}

bool is_inside(Point p, Point a, Point b, Point c) { return cross(b - a, p - a) >= 0 && cross(c - b, p - b) >= 0 && cross(a - c, p - c) >= 0; }

}  // namespace

Tint mixed(const Tint& a, const Tint& b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }

Tint Paint::at(Point where) const {
    const Point way = finish - begin;
    const float all = dot(way, way);
    return all > 0 ? mixed(from, to, std::clamp(dot(where - begin, way) / all, 0.0f, 1.0f)) : from;
}

void Canvas::begin(int picture_height) {
    letters_.begin_picture(picture_height);
    picture_height_ = picture_height;
    corners_.clear(), indices_.clear(), parts_.clear();
    put(0, 0, 1, 1);
}

void Canvas::put(float x, float y, float scale, float seen) { x_ = x, y_ = y, scale_ = scale, seen_ = seen; }

uint16_t Canvas::corner(Point pixel, const Tint& color) {
    corners_.push_back({{pixel.x, pixel.y}, {Letters::kSpot, Letters::kSpot}, {color.r, color.g, color.b, color.a * seen_}});
    return uint16_t(corners_.size() - 1);
}

void Canvas::grow(Point pixel, float by) {
    if (parts_.empty() || parts_.back().name.empty()) return;
    Box& box = parts_.back().box;
    box.left = std::min(box.left, pixel.x - by), box.right = std::max(box.right, pixel.x + by);
    box.top = std::min(box.top, pixel.y - by), box.bottom = std::max(box.bottom, pixel.y + by);
}

void Canvas::fill(const Line& outline, const Paint& paint) {
    Line pixels;
    for (const Point p : outline) pixels.push_back(to_pixels(p));
    Paint there = paint;
    there.begin = to_pixels(paint.begin), there.finish = to_pixels(paint.finish);
    fill_pixels(std::move(pixels), there);
}

// The inside is cut into triangles ear by ear, half a pixel within the outline; around it goes a ribbon of one pixel that fades.
void Canvas::fill_pixels(Line outline, const Paint& paint) {
    Line apart;
    for (const Point p : outline)
        if (apart.empty() || length(p - apart.back()) > 1e-3f) apart.push_back(p);
    while (apart.size() > 1 && length(apart.front() - apart.back()) < 1e-3f) apart.pop_back();
    outline = std::move(apart);
    const size_t count = outline.size();
    if (count < 3) return;
    if (area(outline) < 0) std::ranges::reverse(outline);   // so that left_of looks out of it
    const auto first = uint16_t(corners_.size());
    Line inner;
    for (size_t i = 0; i < count; ++i) {
        const Point at = outline[i], out = miter(outline[(i + count - 1) % count], at, outline[(i + 1) % count]) * 0.5f;
        const Tint color = paint.at(at);
        inner.push_back(at - out);
        corner(at - out, color), corner(at + out, color.faded(0));
        grow(at, 0);
    }
    for (size_t i = 0; i < count; ++i) {
        const auto a = uint16_t(first + 2 * i), b = uint16_t(first + 2 * ((i + 1) % count));
        triangle(a, uint16_t(a + 1), b), triangle(b, uint16_t(a + 1), uint16_t(b + 1));
    }
    std::vector<uint16_t> left;
    for (size_t i = 0; i < count; ++i) left.push_back(uint16_t(i));
    for (size_t i = 0, tried = 0; left.size() > 3 && tried < left.size();) {
        const size_t n = left.size();
        const uint16_t a = left[(i + n - 1) % n], b = left[i % n], c = left[(i + 1) % n];
        bool is_ear = cross(inner[b] - inner[a], inner[c] - inner[b]) > 0;
        for (size_t k = 0; is_ear && k < n; ++k)
            if (left[k] != a && left[k] != b && left[k] != c && is_inside(inner[left[k]], inner[a], inner[b], inner[c])) is_ear = false;
        if (!is_ear) {
            ++i, ++tried;
            continue;
        }
        triangle(uint16_t(first + 2 * a), uint16_t(first + 2 * b), uint16_t(first + 2 * c));
        left.erase(left.begin() + std::ptrdiff_t(i % n));
        tried = 0;
    }
    for (size_t i = 1; i + 1 < left.size(); ++i) triangle(uint16_t(first + 2 * left[0]), uint16_t(first + 2 * left[i]), uint16_t(first + 2 * left[i + 1]));
}

// A ribbon with four corners at each point: nothing, all, all, nothing. One thinner than a pixel is a pixel wide and fainter.
void Canvas::stroke(const Line& line, float width, const Tint& color, bool closed, bool round) {
    Line at;
    for (const Point p : line) {
        const Point pixel = to_pixels(p);
        if (at.empty() || length(pixel - at.back()) > 1e-3f) at.push_back(pixel);
    }
    if (closed && at.size() > 1 && length(at.front() - at.back()) < 1e-3f) at.pop_back();
    const size_t count = at.size();
    if (count < 2) return;
    const float wide = width * scale_, half = std::max(wide, 1.0f) / 2;
    const Tint full = color.faded(std::min(wide, 1.0f)), none = full.faded(0);
    const float inner = half - 0.5f, outer = half + 0.5f;
    const auto across = [&](Point where, Point out, const Tint& middle) {
        const uint16_t first = corner(where + out * outer, none);
        corner(where + out * inner, middle), corner(where - out * inner, middle), corner(where - out * outer, none);
        return first;
    };
    const auto join = [&](uint16_t a, uint16_t b) {
        for (uint16_t i = 0; i < 3; ++i) triangle(uint16_t(a + i), uint16_t(a + i + 1), uint16_t(b + i)), triangle(uint16_t(b + i), uint16_t(a + i + 1), uint16_t(b + i + 1));
    };
    const auto cap = [&](Point end, Point way) {                 // `way`: out of the line
        if (!round) return;
        const float turn = std::atan2(way.y, way.x);
        const int steps = std::max(4, int(half * 2));
        const uint16_t middle = corner(end, full);
        uint16_t before = 0;
        for (int i = 0; i <= steps; ++i) {
            const float angle = turn - kPi / 2 + kPi * float(i) / float(steps);
            const Point out{std::cos(angle), std::sin(angle)};
            const uint16_t now = corner(end + out * inner, full);
            corner(end + out * outer, none);
            if (i) triangle(middle, before, now), triangle(before, uint16_t(before + 1), now), triangle(now, uint16_t(before + 1), uint16_t(now + 1));
            before = now;
        }
    };
    uint16_t first = 0, before = 0;
    for (size_t i = 0; i < count; ++i) {
        const bool starts = !closed && i == 0, ends = !closed && i + 1 == count;
        const Point out = miter(starts ? at[i] : at[(i + count - 1) % count], at[i], ends ? at[i] : at[(i + 1) % count]);
        const Point way = starts ? unit(at[1] - at[0]) : unit(at[i] - at[(i + count - 1) % count]);
        grow(at[i], half);
        uint16_t now;
        if (starts && !round) {
            const uint16_t edge = across(at[i] - way * 0.5f, out, none);
            now = across(at[i] + way * 0.5f, out, full);
            join(edge, now);
        } else {
            now = across(ends && !round ? at[i] - way * 0.5f : at[i], out, full);
        }
        if (i == 0) first = now;
        else join(before, now);
        before = now;
        if (ends && !round) join(now, across(at[i] + way * 0.5f, out, none));
        if (starts) cap(at[i], way * -1);
        if (ends) cap(at[i], way);
    }
    if (closed) join(before, first);
}

void Canvas::disc(Point middle, float radius, const Tint& color) {
    Line outline = arc(middle, radius, 0, 2 * kPi, std::clamp(int(radius * scale_), 12, 64));
    outline.pop_back();
    fill(outline, color);
}

void Canvas::ring(Point middle, float radius, float width, const Tint& color) {
    Line outline = arc(middle, radius, 0, 2 * kPi, std::clamp(int(radius * scale_), 16, 64));
    outline.pop_back();
    stroke(outline, width, color, true);
}

void Canvas::glow(Point middle, float radius, const Tint& color, std::initializer_list<Stop> stops) {
    constexpr int kSteps = 32;
    const Point at = to_pixels(middle);
    uint16_t before = 0;
    bool any = false;
    for (const Stop& stop : stops) {
        const auto first = uint16_t(corners_.size());
        for (int i = 0; i < kSteps; ++i) {
            const float angle = 2 * kPi * float(i) / kSteps;
            corner(at + Point{std::cos(angle), std::sin(angle)} * (radius * scale_ * stop.at), color.faded(stop.alpha));
        }
        for (int i = 0; any && i < kSteps; ++i) {
            const int next = (i + 1) % kSteps;
            triangle(uint16_t(before + i), uint16_t(first + i), uint16_t(before + next)), triangle(uint16_t(before + next), uint16_t(first + i), uint16_t(first + next));
        }
        before = first, any = true;
    }
}

void Canvas::bar(float x, float y, float width, float height, const Paint& paint, float slant) {
    if (width <= 0) return;
    const Point from = to_pixels({x, y}), to = to_pixels({x + width, y + height});
    const float top = std::round(from.y), bottom = std::max(top + 1, std::round(to.y)), over = slant * scale_;
    const float left = std::round(from.x), right = slant == 0 ? std::max(left + 1, std::round(to.x)) : left + width * scale_;
    Paint there = paint;
    there.begin = to_pixels(paint.begin), there.finish = to_pixels(paint.finish);
    fill_pixels({{left + over, top}, {right + over, top}, {right, bottom}, {left, bottom}}, there);
}

void Canvas::pane(float x, float y, float width, float height, const Tint& color, std::initializer_list<Stop> stops, float fades) {
    const float top = std::round(y_ + y * scale_), bottom = std::round(y_ + (y + height) * scale_);
    uint16_t before = 0;
    bool any = false;
    for (const Stop& stop : stops) {
        const float across = x_ + (x + width * stop.at) * scale_;
        const uint16_t now = corner({across, top}, color.faded(fades > 0 ? 0 : stop.alpha));
        corner({across, top + fades * scale_}, color.faded(stop.alpha)), corner({across, bottom}, color.faded(stop.alpha));
        for (uint16_t i = 0; any && i < 2; ++i)
            triangle(uint16_t(before + i), uint16_t(before + i + 1), uint16_t(now + i)), triangle(uint16_t(now + i), uint16_t(before + i + 1), uint16_t(now + i + 1));
        before = now, any = true;
    }
}

void Canvas::stamp(const Letter& its, Point at, const Tint& color) {
    const auto first = uint16_t(corners_.size());
    for (int k = 0; k < 4; ++k) {
        const float right = float(k & 1), down = float(k >> 1);
        const Point pixel = at + Point{right * float(its.width), down * float(its.height)};
        corner(pixel, color);
        corners_.back().uv[0] = float(its.x) + right * float(its.width), corners_.back().uv[1] = float(its.y) + down * float(its.height);
        grow(pixel, 0);
    }
    triangle(first, uint16_t(first + 2), uint16_t(first + 1)), triangle(uint16_t(first + 1), uint16_t(first + 2), uint16_t(first + 3));
}

void Canvas::letter(Point middle, float capital, char32_t which, const Tint& color) {
    const Letter& its = letters_.letter(Weight::kBold, letters_.size_for(Weight::kBold, capital * scale_), which);
    const Point at = to_pixels(middle) - Point{float(its.width), float(its.height)} * 0.5f;
    if (its.width > 0) stamp(its, {std::round(at.x), std::round(at.y)}, color);
}

float Canvas::write(float x, float y, float capital, std::u32string_view text, const Tint& color, Weight weight, bool measure) {
    const int size = letters_.size_for(weight, capital * scale_);
    const auto is_digit = [](char32_t c) { return c >= U'0' && c <= U'9'; };
    float room = 0;
    for (char32_t c = U'0'; c <= U'9'; ++c) room = std::max(room, letters_.letter(weight, size, c).advance);
    const float line = std::round(y_ + y * scale_), start = std::round(x_ + x * scale_);
    float pen = start;
    for (size_t i = 0; i < text.size(); ++i) {
        const Letter& its = letters_.letter(weight, size, text[i]);
        if (i == 0) pen -= float(is_digit(text[i]) ? letters_.letter(weight, size, U'0').left : its.left);   // the first one's ink is at the edge; the digits after it stand as behind a 0
        else if (!is_digit(text[i]) || !is_digit(text[i - 1])) pen += letters_.kerning(weight, size, text[i - 1], text[i]);
        const float wider = is_digit(text[i]) ? room - its.advance : 0;
        if (!measure && its.width > 0) {
            const Point at{i == 0 ? start : std::round(pen + wider / 2) + float(its.left), line + float(its.top)};
            stamp(its, at, color);
        }
        pen += its.advance + wider;
    }
    return (pen - start) / scale_;
}

float Canvas::text(float x, float y, float capital, std::u32string_view text, const Tint& color, Weight weight) { return x + write(x, y, capital, text, color, weight, false); }
float Canvas::width_of(float capital, std::u32string_view text, Weight weight) { return write(0, 0, capital, text, {}, weight, true); }

float Canvas::number(float x, float y, float capital, int value, int digits, const Tint& color) {
    std::u32string text;
    for (int left = std::max(value, 0); left > 0 || int(text.size()) < std::max(digits, 1); left /= 10) text.insert(text.begin(), char32_t(U'0' + left % 10));
    return this->text(x, y, capital, text, color);
}

void Canvas::draw(gfx::Renderer& renderer, const void* sheet, int x, int y, int width, int height) const {
    if (indices_.empty() || !sheet) return;
    std::vector<Corner> there = corners_;
    for (Corner& each : there) {
        each.place[0] = (each.place[0] - float(x)) / float(width) * 2 - 1, each.place[1] = 1 - (each.place[1] - float(y)) / float(height) * 2;
        each.uv[0] /= float(letters_.width()), each.uv[1] /= float(letters_.height());
    }
    gfx::DrawSettings s = {};
    s.changed = ~0u;
    s.program = "shader_hud_ctr";
    s.viewport = {uint32_t(x), uint32_t(picture_height_ - y - height), uint32_t(width), uint32_t(height)};
    s.blend = {0, 0, 6, 0, 7, 1, {}};                            // by its alpha; what is below hides as it did
    s.alpha_test.compare = 1;
    s.depth = {false, false, 1, 15};
    s.target_writes = {true, false, false};
    s.textures[0].texels = sheet;
    s.textures[0].width = s.textures[0].height = 8;              // its true size is the texture's to know
    s.textures[0].magnify_linear = true;
    s.textures[0].minify = 3;
    for (gfx::Stage& stage : s.stages) stage.color_sources[0] = stage.alpha_sources[0] = 15;   // the stage before
    gfx::Stage& first = s.stages[0];
    first.color_sources[0] = first.alpha_sources[0] = 0;         // the corners' color
    first.combine[1] = 1, first.alpha_sources[1] = 3;            // its alpha times the texture's
    s.numbers.rows[25][1] = -1;                                  // as GameWindow puts the screens together
    s.numbers.rows[26][0] = 1;
    const auto bytes = static_cast<uint32_t>(there.size() * sizeof(Corner));
    s.inputs[0] = {2, 3, there[0].place, sizeof(Corner), bytes, {}};
    s.inputs[1] = {4, 3, there[0].color, sizeof(Corner), bytes - uint32_t(offsetof(Corner, color)), {}};
    s.inputs[2] = {2, 3, there[0].uv, sizeof(Corner), bytes - uint32_t(offsetof(Corner, uv)), {}};
    renderer.draw(s, {indices_.data(), static_cast<uint32_t>(indices_.size()), true});
}

Line arc(Point middle, float radius, float from, float to, int steps) {
    Line out;
    for (int i = 0; i <= steps; ++i) {
        const float angle = from + (to - from) * float(i) / float(steps);
        out.push_back(middle + Point{std::cos(angle), std::sin(angle)} * radius);
    }
    return out;
}

Line arc_over(Point from, Point to, float radius, int steps) {
    const Point half = (to - from) * 0.5f;
    const float down = std::sqrt(std::max(0.0f, radius * radius - dot(half, half)));
    const Point middle = from + half - left_of(unit(half)) * down;
    const auto angle = [&](Point p) { return std::atan2(p.y - middle.y, p.x - middle.x); };
    float first = angle(from), last = angle(to);
    if (last < first) last += 2 * kPi;
    return arc(middle, radius, first, last, steps);
}

void curve(Line& line, Point control, Point end, int steps) {
    const Point start = line.back();
    for (int i = 1; i <= steps; ++i) {
        const float t = float(i) / float(steps), u = 1 - t;
        line.push_back(start * (u * u) + control * (2 * u * t) + end * (t * t));
    }
}

Line hexagon(Point middle, float radius) {
    Line out = arc(middle, radius, kPi / 6, kPi / 6 + 2 * kPi, 6);
    out.pop_back();
    return out;
}

std::vector<Line> dashes(const Line& closed, float on, float off, float from) {
    std::vector<Line> out;
    float at = std::fmod(from, on + off);
    if (at < 0) at += on + off;
    bool draws = at < on;
    float left = draws ? on - at : on + off - at;
    if (draws) out.push_back({closed[0]});
    for (size_t i = 0; i < closed.size(); ++i) {
        const Point a = closed[i], b = closed[(i + 1) % closed.size()];
        const float all = length(b - a);
        float done = 0;
        while (all - done > left) {
            done += left;
            const Point here = a + (b - a) * (done / all);
            if (draws) out.back().push_back(here);
            else out.push_back({here});
            draws = !draws;
            left = draws ? on : off;
        }
        left -= all - done;
        if (draws) out.back().push_back(b);
    }
    return out;
}

}  // namespace msr::hud
