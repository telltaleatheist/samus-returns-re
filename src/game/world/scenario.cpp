#include "game/world/scenario.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/shape.h"
#include "game/data/file_reader.h"
#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"

namespace msr::game {

constinit CClass CLogicCamera::s_class = a_class<CLogicCamera, CTypedObject>("CLogicCamera");
namespace {

constexpr int kActorLists = 19;

Vector3 vector(data::FileReader& from) {
    const auto x = from.take<float>(), y = from.take<float>();
    return {x, y, from.take<float>()};
}

// So many times as the file says.
template <class Pass> void counted(data::FileReader& from, Pass pass) {
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) pass();
}

float radians(float degrees) { return crt::canonical(degrees * 0x1.1df46cp-6f); }
Vector3 radians(const Vector3& degrees) { return {radians(degrees.x), radians(degrees.y), radians(degrees.z)}; }

// One of a name that is there already is dropped.
template <class T> void keep(ByName<T>& all, T one) {
    if (!find(all, one.name)) all.push_front(std::move(one));
}

// Each value has its letter before it, as a number. Of another letter nothing is read.
void read_argument(data::FileReader& from, MemoryStream& to) {
    switch (from.take<int32_t>()) {
        case 'b': {
            const uint8_t value = from.flag();
            to.write(&value, sizeof value);
            break;
        }
        case 'i': {
            const auto value = from.take<int32_t>();
            to.write(&value, sizeof value);
            break;
        }
        case 'f': {
            const float value = crt::to_f32(crt::to_f64(from.take<float>()));
            to.write(&value, sizeof value);
            break;
        }
        case 's': {
            const char* const value = from.text();
            to.write(value, static_cast<uint32_t>(std::strlen(value)) + 1);
            break;
        }
        default: break;
    }
}

// Unlike put_at and face it tells only the model's part, and that one the angles as they are in the file.
void stand(CEntity& actor, const Vector3& at, const Vector3& degrees) {
    const Vector3 angles = radians(degrees);
    actor.place.put_at(at);
    actor.was_placed = true;
    actor.place.take_angles(within_half_turn(angles));
    actor.was_turned = true;
    if (CComponent* const model = actor.way(Way::kModelUpdater)) model->placed(at), model->turned(angles);
}

}  // namespace

// What came into it from elsewhere is deleted too, but for the players.
void Scenario::empty() {
    const auto delete_foreign = [this](CEntity& entity) {
        if (!entity.is_going && entity.listed_by != this && !m_lists->is_a_player(entity)) m_lists->delete_later(entity);
    };
    const Pointers inside = m_inside, unlisted = m_unlisted, arriving = m_arriving;
    for (const EntityHandle& handle : inside)
        if (CEntity* const entity = handle.get()) entity->enter(nullptr), delete_foreign(*entity);
    // FIX (A): the original forgets these, which then say that they are in a scenario that is gone.
    for (const EntityHandle& handle : unlisted)
        if (CEntity* const entity = handle.get()) entity->enter(nullptr);
    for (const EntityHandle& handle : arriving)
        if (CEntity* const entity = handle.get()) delete_foreign(*entity);
    for (Pointers* const list : {&m_inside, &m_unlisted, &m_arriving}) list->clear();   // the store may use them again before the scenario goes
    for (const EntityHandle& handle : m_actors)
        if (CEntity* const actor = handle.get()) m_lists->delete_later(*actor);
    m_actors.clear();
}

Scenario::~Scenario() {
    empty();
    for (const StringId& sound : m_sounds) unload_sound(sound);
    if (m_lists->m_scenario == this) m_lists->m_scenario = nullptr;
}

Bounds3 LevelPath::bounds(size_t line) const {
    constexpr float kMost = 0x1.fffffep127f;
    Bounds3 its{{kMost, kMost, kMost}, {-kMost, -kMost, -kMost}};
    for (const Vector3& at : lines[line]) {
        its.least = {lesser(its.least.x, at.x), lesser(its.least.y, at.y), lesser(its.least.z, at.z)};
        its.most = {greater(its.most.x, at.x), greater(its.most.y, at.y), greater(its.most.z, at.z)};
    }
    return its;
}

using crt::canonical;

namespace {

Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }

// As square_to_line() of ground_path.cpp, with all three axes. @ 0x00522B90, 0x0053B5E0
Vector3 nearest_between(const Vector3& from, const Vector3& to, const Vector3& place) {
    const Vector3 way = less(to, from);
    const float square = dot(way, way);
    if (square == 0) return from;
    const float gone = canonical(canonical(canonical(way.y * from.y) + canonical(way.z * from.z)) + canonical(-dot(place, way) + canonical(way.x * from.x)));
    if (-gone <= 0) return from;
    if (-gone > square) return to;
    const Vector3 along = scaled(scaled(way, -gone), canonical(1.0f / square));
    return {canonical(from.x + along.x), canonical(from.y + along.y), canonical(from.z + along.z)};
}

}  // namespace

LevelPath::Nearest LevelPath::nearest(const Vector3& to) const {
    constexpr int32_t kNone = 0x34000000;            // a length this short, by its bits, is none
    Nearest found;
    float least = 0x1.fffffep127f;
    for (size_t line = 0; line < lines.size(); ++line) {
        for (size_t node = 0; node + 1 < lines[line].size(); ++node) {
            const Vector3 &a = lines[line][node], &b = lines[line][node + 1];
            const Vector3 at = nearest_between(a, b, to), off = less(to, at);
            const float square = dot(off, off);
            if (!(square < least)) continue;
            const Vector3 whole = less(b, a), part = less(at, a);
            const float length = canonical(std::sqrt(dot(whole, whole)));
            least = square;
            found = {static_cast<int32_t>(line), static_cast<int32_t>(node), std::bit_cast<int32_t>(length) <= kNone ? 0 : canonical(canonical(std::sqrt(dot(part, part))) / length), square};
        }
    }
    return found;
}

// Left out: it stops before the shapes, after a camera and between two actors when +0x1378 of the game object is set (docs/level-loading.md).
bool Scenario::read_list(data::Bytes file, ActorClasses& classes) {
    data::FileReader from(file);
    from.skip(8);
    for (float& number : m318) number = from.take<float>();
    read_named(from);
    for (int list = 0; list < kActorLists; ++list)
        counted(from, [&] {
            CEntity* const actor = read_actor(from, classes);
            if (actor && (list == 5 || list == 6 || list == 8)) actor->steps_with_enemies = true;
        });
    read_groups(from);
    collect_script_garbage();
    return from.good();
}

void Scenario::read_named(data::FileReader& from) {
    counted(from, [&] {
        const StringId name(from.text());
        const Vector3 at = vector(from), degrees = vector(from);
        if (from.good()) keep(m_points, LevelPoint{name, at, within_half_turn(radians(degrees))});
    });
    counted(from, [&] {
        LevelPath path{StringId(from.text()), {}};
        counted(from, [&] {
            auto& line = path.lines.emplace_back();
            counted(from, [&] { line.push_back(vector(from)); });
        });
        if (from.good()) keep(m_paths, std::move(path));
    });
    for (int i = 0; i < 2; ++i) counted(from, [&] {
            LevelShape one{StringId(from.text()), read_shape(from)};
            if (!one.shape) from.spoil();                // FIX (A): the original reads through null
            if (!from.good()) return;
            if (one.shape->kind() == ShapeKind::kPolygons) static_cast<PolygonsShape&>(*one.shape).m_solid = true;
            m_shapes.push_front(std::move(one));         // unlike the others also when the name is there
        });
    counted(from, [&] {
        CLogicCamera camera;
        camera.name = StringId(from.text());
        camera.position = vector(from), camera.direction = vector(from);
        camera.fov_x = from.take<float>();
        camera.is_static = from.flag();
        camera.min_extra_z_distance = from.take<float>(), camera.max_extra_z_distance = from.take<float>();
        camera.default_interpolation = from.take<float>();
        camera.controller = StringId(from.text());
        if (from.good()) keep(m_cameras, std::move(camera));
    });
}

// A name that none of its actors has is passed over. A group takes the place of one with its name.
void Scenario::read_groups(data::FileReader& from) {
    counted(from, [&] {
        Handles& group = make_group(StringId(from.text()));
        counted(from, [&] {
            if (CEntity* const actor = find(StringId(from.text()))) group.emplace_back(actor);
        });
    });
}

CEntity* Scenario::read_actor(data::FileReader& from, ActorClasses& classes) {
    const char* const name = from.text();
    const char* const file = from.text();
    const Vector3 at = vector(from), degrees = vector(from);
    if (!from.good()) return nullptr;
    CEntity* const actor = make_entity(*m_lists, name, use(StringId(file), classes), kFromStore | kWaitsForGroup);
    // FIX (A): the original goes on with null.
    if (!actor) std::fprintf(stderr, "An actor of the level isn't made, as its file can't be read: %s of %s\n", name, file);
    if (actor) {
        stand(*actor, at, degrees);
        m_actors.emplace_back(actor);                    // 0x001BB3A8
        actor->listed_by = this;
    }
    counted(from, [&] {
        FunctionCall call;
        call.part = StringId(from.text());
        call.function = StringId(from.text());
        call.m30 = true;
        counted(from, [&] { read_argument(from, call.arguments); });
        call.arguments.move_to(0);
        if (actor && from.good()) actor->call(call);
    });
    if (actor) actor->pre_begin_play();
    return actor;
}

CCharClass* Scenario::use(const StringId& name, ActorClasses& classes) {
    for (CCharClass* const known : m_classes)
        if (known->name == name) return known;
    CCharClass* const found = classes.use(name);
    if (found) m_classes.append(found);
    return found;
}

const LevelPoint* point_of_level(const char* name) {
    const auto* const here = static_cast<const Scenario*>(game_entities().m_scenario);
    return here ? find(here->m_points, StringId(name)) : nullptr;
}

}  // namespace msr::game
