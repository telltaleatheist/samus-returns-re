#include "game/collision/shape.h"

#include <cmath>
#include <string_view>

#include "crt/arm_float.h"
#include "crt/float_math.h"

namespace msr::game {
namespace {

float number(data::FileReader& file) { return file.take<float>(); }

Vector2 pair(data::FileReader& file) {
    const float x = number(file);
    return {x, number(file)};
}

float times(float value, float by) { return crt::canonical(value * by); }

Bounds2 bounds(data::FileReader& file) {
    const Vector2 least = pair(file);
    return {least, pair(file)};
}

float plus(float a, float b) { return crt::canonical(a + b); }
float minus(float a, float b) { return crt::canonical(a - b); }

// Where the place puts the point, without its turn and scale.
Vector2 moved(const Vector2& point, const Matrix& place) { return {plus(point.x, place.rows[0][3]), plus(point.y, place.rows[1][3])}; }
Bounds3 flat(const Bounds2& b, float z) { return {{b.least.x, b.least.y, z}, {b.most.x, b.most.y, z}}; }

// The angle, less whole turns: from about -3.14 to 3.14. @ 0x0020DB0C
float within_a_turn(float angle) {
    constexpr float kRound = 0x1.921fb6p2f;
    const float turns = std::floor(times(angle, 0x1.45f306p-3f));
    angle = minus(angle, times(turns, kRound));
    return angle > 0x1.921fb6p1f ? minus(angle, kRound) : angle;
}

}  // namespace

void Shape::read(data::FileReader& file) {
    for (int i = 0; i < 3; ++i) m_place.rows[i][3] = crt::canonical(m_place.rows[i][3] + number(file));
}

void SegmentShape::read(data::FileReader& file) {
    m_from = pair(file);
    m_to = pair(file);
}

void CircleShape::read(data::FileReader& file) {
    Shape::read(file);
    m_middle = {0, 0};
    m_radius = number(file);
}

void BoxShape::read(data::FileReader& file) {
    Shape::read(file);
    const Vector2 size = pair(file);
    m_least = {times(size.x, -0.5f), times(size.y, -0.5f)};
    m_most = {times(size.x, 0.5f), times(size.y, 0.5f)};
}

void CapsuleShape::read(data::FileReader& file) {
    Shape::read(file);
    m_middle = {0, 0};
    m_radius = number(file);
    m_half_length = times(number(file), 0.5f);
}

void TurnedBoxShape::read(data::FileReader& file) {
    Shape::read(file);
    m_middle = {0, 0};
    m_angle = times(times(number(file), 0x1.921fb6p1f), 0x1.6c16c2p-8f);   // from degrees: pi, 1/180
    const float cosine = crt::f32_cos(m_angle), sine = crt::f32_sin(m_angle);
    m_across = {cosine, sine};
    m_up = {-sine, cosine};
    m_size = pair(file);
    m68 = 0;
}

void CompoundShape::read(data::FileReader& file) {
    Shape::read(file);
    if (file.take<int32_t>() > 0) file.spoil();   // FIX (A): the original goes back to the file's start and on from there, out of step
}

void PolygonsShape::read(data::FileReader& file) {
    Shape::read(file);
    read_polygons(file);
    m_has_nodes = file.flag();
    if (m_has_nodes) read_nodes(file);
}

// FIX (A): these grow as the file is read; the original makes room at once for any number the file gives.
void PolygonsShape::read_polygons(data::FileReader& file) {
    m_polygons.clear();
    const uint32_t count = file.take<uint32_t>();
    for (uint32_t i = 0; i < count && file.good(); ++i) {
        m_polygons.resize(i + 1);
        Polygon& polygon = m_polygons[i];
        const uint32_t corners = file.take<uint32_t>();
        polygon.m18 = number(file);
        polygon.m_closed = file.flag();
        for (uint32_t j = 0; j < corners && file.good(); ++j) {
            const Vector2 at = pair(file);
            polygon.m_corners.append({at, file.take<uint32_t>()});
        }
        polygon.m_bounds = bounds(file);
        polygon.m_bounds_are_old = false;
    }
    m_bounds = bounds(file);
    m_bounds_are_old = false;
}

void PolygonsShape::read_nodes(data::FileReader& file) {
    const uint32_t count = file.take<uint32_t>();
    for (uint32_t i = 0; i < count && file.good(); ++i) {
        const uint32_t next = file.take<uint32_t>();
        m_nodes.append({bounds(file), next});
    }
}

Bounds3 SegmentShape::box(const Matrix& place) {
    const Vector2 from = moved(m_from, place), to = moved(m_to, place);
    return flat({{lesser(from.x, to.x), lesser(from.y, to.y)}, {greater(from.x, to.x), greater(from.y, to.y)}}, place.rows[2][3]);
}

Bounds3 CircleShape::box(const Matrix& place) {
    const Vector2 middle = moved(m_middle, place);
    const float half = times(times(m_radius, 2.0f), 0.5f);
    return flat({{minus(middle.x, half), minus(middle.y, half)}, {plus(middle.x, half), plus(middle.y, half)}}, place.rows[2][3]);
}
void CircleShape::scale(float by) { m_radius = times(m_radius, by); }

Bounds3 BoxShape::box(const Matrix& place) { return flat({moved(m_least, place), moved(m_most, place)}, place.rows[2][3]); }
void BoxShape::scale(float by) {
    const Vector2 middle{times(plus(m_least.x, m_most.x), 0.5f), times(plus(m_least.y, m_most.y), 0.5f)};
    const auto scaled = [&](const Vector2& p) {
        return Vector2{plus(times(minus(p.x, middle.x), by), middle.x), plus(times(minus(p.y, middle.y), by), middle.y)};
    };
    m_least = scaled(m_least);
    m_most = scaled(m_most);
}

Bounds3 CapsuleShape::box(const Matrix& place) {
    const Vector2 middle = moved(m_middle, place);
    const float high = plus(m_half_length, m_radius);
    return flat({{minus(middle.x, m_radius), minus(middle.y, high)}, {plus(middle.x, m_radius), plus(middle.y, high)}}, place.rows[2][3]);
}
void CapsuleShape::scale(float by) {
    m_radius = times(m_radius, by);
    m_half_length = times(m_half_length, by);
}

float TurnedBoxShape::angle_at(const Matrix& place) const { return plus(within_a_turn(plus(0.0f, angles_of(place).z)), m_angle); }
float TurnedBoxShape::angle_at(const Matrix& place, const Matrix& then) const {
    return plus(within_a_turn(plus(within_a_turn(plus(0.0f, angles_of(place).z)), angles_of(then).z)), m_angle);
}
Bounds3 TurnedBoxShape::box(const Matrix& place) {
    const Vector2 middle = moved(m_middle, place);
    const float angle = angle_at(place);
    const float cosine = crt::f32_cos(angle), sine = crt::f32_sin(angle);
    const Vector2 across{times(times(cosine, 0.5f), m_size.x), times(times(sine, 0.5f), m_size.x)};
    const Vector2 up{times(times(-sine, 0.5f), m_size.y), times(times(cosine, 0.5f), m_size.y)};
    Bounds2 bounds;                                               // 0x005CE184, with the corners of 0x002139E8
    bounds = around(bounds, Vector2{minus(minus(middle.x, across.x), up.x), minus(minus(middle.y, across.y), up.y)});
    bounds = around(bounds, Vector2{minus(plus(middle.x, across.x), up.x), minus(plus(middle.y, across.y), up.y)});
    bounds = around(bounds, Vector2{plus(plus(middle.x, across.x), up.x), plus(plus(middle.y, across.y), up.y)});
    bounds = around(bounds, Vector2{plus(minus(middle.x, across.x), up.x), plus(minus(middle.y, across.y), up.y)});
    return flat(bounds, place.rows[2][3]);
}
void TurnedBoxShape::scale(float by) { m_size = {times(m_size.x, by), times(m_size.y, by)}; }

Bounds3 PolygonsShape::box(const Matrix& place) {
    if (m_bounds_are_old) find_bounds();
    return flat({moved(m_bounds.least, place), moved(m_bounds.most, place)}, plus(0.0f, place.rows[2][3]));
}

void PolygonsShape::find_bounds() {
    m_bounds = {};
    for (Polygon& polygon : m_polygons) {
        if (polygon.m_bounds_are_old) {
            polygon.m_bounds = {};
            for (const Polygon::Corner& corner : polygon.m_corners) polygon.m_bounds = around(polygon.m_bounds, corner.at);
            polygon.m_bounds_are_old = false;
        }
        m_bounds = around(m_bounds, polygon.m_bounds);
    }
    m_bounds_are_old = false;
}

const Polygon* polygon_of(const PolygonsShape& polygons, uint32_t edge) {
    const uint32_t number = edge >> 16 & 0x7FFF;
    return number < polygons.m_polygons.size() ? polygons.m_polygons.begin() + number : nullptr;
}

std::unique_ptr<Shape> new_shape(std::string_view name) {
    if (name == "AABOX2D") return std::make_unique<BoxShape>();
    if (name == "SEGMENT2D") return std::make_unique<SegmentShape>();
    if (name == "CIRCLE") return std::make_unique<CircleShape>();
    if (name == "CAPSULE2D") return std::make_unique<CapsuleShape>();
    if (name == "COMPOUND2D") return std::make_unique<CompoundShape>();
    if (name == "OBOX2D") return std::make_unique<TurnedBoxShape>();
    if (name == "POLYCOLLECTION2D") return std::make_unique<PolygonsShape>();
    return nullptr;
}

std::unique_ptr<Shape> read_shape(data::FileReader& file) {
    std::unique_ptr<Shape> shape = new_shape(file.text());
    if (shape) shape->read(file);
    return shape;
}

}  // namespace msr::game
