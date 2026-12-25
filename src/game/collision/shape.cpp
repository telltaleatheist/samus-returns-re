#include "game/collision/shape.h"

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
        const int32_t m10 = file.take<int32_t>();
        m_nodes.append({bounds(file), m10});
    }
}

std::unique_ptr<Shape> read_shape(data::FileReader& file) {
    const std::string_view name = file.text();
    std::unique_ptr<Shape> shape;
    if (name == "AABOX2D") shape = std::make_unique<BoxShape>();
    if (name == "SEGMENT2D") shape = std::make_unique<SegmentShape>();
    if (name == "CIRCLE") shape = std::make_unique<CircleShape>();
    if (name == "CAPSULE2D") shape = std::make_unique<CapsuleShape>();
    if (name == "COMPOUND2D") shape = std::make_unique<CompoundShape>();
    if (name == "OBOX2D") shape = std::make_unique<TurnedBoxShape>();
    if (name == "POLYCOLLECTION2D") shape = std::make_unique<PolygonsShape>();
    if (shape) shape->read(file);
    return shape;
}

}  // namespace msr::game
