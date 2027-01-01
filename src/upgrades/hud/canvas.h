// Ours: shapes and letters for the new HUD, drawn as triangles whose edges fade over one pixel, so that they are smooth at any size. docs/new-hud.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "platform/gfx/draw_settings.h"
#include "upgrades/hud/letters.h"

namespace msr::hud {

struct Tint {
    float r = 1, g = 1, b = 1, a = 1;
    Tint faded(float by) const { return {r, g, b, a * by}; }
};
Tint mixed(const Tint& a, const Tint& b, float t);

struct Point {
    float x = 0, y = 0;
};
using Line = std::vector<Point>;

// One color, or two with an even change from the first place to the second.
struct Paint {
    Paint(const Tint& one) : from(one), to(one) {}
    Paint(const Tint& first, Point at, const Tint& second, Point end) : from(first), to(second), begin(at), finish(end) {}
    Tint at(Point where) const;
    Tint from, to;
    Point begin, finish;
};

struct Box {
    float left = 0, top = 0, right = 0, bottom = 0;
};

// All places and lengths are in the design's units: 1080 are the view's height at a size of 100 percent. What is drawn later lies over what came before.
class Canvas {
public:
    explicit Canvas(Letters& letters) : letters_(letters) {}

    void begin(int picture_height);
    void put(float x, float y, float scale, float seen);     // where the unit's origin is, in pixels; how many a unit has; how much is seen of what follows

    void fill(const Line& outline, const Paint& paint);      // a closed one that doesn't cross itself, either way around
    void stroke(const Line& line, float width, const Tint& color, bool closed = false, bool round = false);
    void disc(Point middle, float radius, const Tint& color);
    void ring(Point middle, float radius, float width, const Tint& color);
    struct Stop {
        float at, alpha;
    };
    void glow(Point middle, float radius, const Tint& color, std::initializer_list<Stop> stops);   // the alpha from the middle, 0, to the edge, 1
    void bar(float x, float y, float width, float height, const Paint& paint, float slant = 0);    // its upper and lower edges on whole pixels; slant: how far its top is to the right
    void pane(float x, float y, float width, float height, const Tint& color, std::initializer_list<Stop> stops, float fades = 0);   // the alpha from the left, 0, to the right, 1; above it comes over that length

    // `capital`: how high its capitals are. Where its left end is and its line. Each digit takes the same room, so that a number doesn't jump as it changes. Answers where it ends.
    float text(float x, float y, float capital, std::u32string_view text, const Tint& color, Weight weight = Weight::kBold);
    float width_of(float capital, std::u32string_view text, Weight weight = Weight::kBold);
    void letter(Point middle, float capital, char32_t which, const Tint& color);   // one alone, what is seen of it about that place
    float number(float x, float y, float capital, int value, int digits, const Tint& color);

    // What is drawn from here on is this part, for those who ask how large it came out; what only shines or darkens counts for none.
    struct Part {
        std::string_view name;
        Box box;             // in pixels
    };
    void part(std::string_view name) { parts_.push_back({name, {1e9f, 1e9f, -1e9f, -1e9f}}); }
    const std::vector<Part>& parts() const { return parts_; }
    size_t corners() const { return corners_.size(); }

    // `sheet`: the letters' picture, as the window has it. The view lies at x, y in the picture.
    void draw(gfx::Renderer& renderer, const void* sheet, int x, int y, int width, int height) const;

private:
    struct Corner {
        float place[2], uv[2], color[4];
    };
    Point to_pixels(Point p) const { return {x_ + p.x * scale_, y_ + p.y * scale_}; }
    uint16_t corner(Point pixel, const Tint& color);
    void triangle(uint16_t a, uint16_t b, uint16_t c) { indices_.insert(indices_.end(), {a, b, c}); }
    void fill_pixels(Line outline, const Paint& paint);
    void grow(Point pixel, float by);
    void stamp(const Letter& its, Point at, const Tint& color);
    float write(float x, float y, float capital, std::u32string_view text, const Tint& color, Weight weight, bool measure);

    Letters& letters_;
    float x_ = 0, y_ = 0, scale_ = 1, seen_ = 1;
    int picture_height_ = 0;
    std::vector<Corner> corners_;
    std::vector<uint16_t> indices_;
    std::vector<Part> parts_;
};

// Outlines out of the forms that a drawing program has.
Line arc(Point middle, float radius, float from, float to, int steps);    // angles in radians, from the right downwards
Line arc_over(Point from, Point to, float radius, int steps = 12);        // the shorter arc that goes up between them, from left to right
void curve(Line& line, Point control, Point end, int steps = 8);          // on from its last point
Line hexagon(Point middle, float radius);                                 // one corner up
std::vector<Line> dashes(const Line& closed, float on, float off, float from);

}  // namespace msr::hud
