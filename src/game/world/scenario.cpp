#include "game/world/scenario.h"

#include <cstdio>
#include <cstring>

#include "crt/arm_float.h"
#include "game/collision/shape.h"
#include "game/data/file_reader.h"
#include "game/math/angles.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"

namespace msr::game {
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

// The points, the paths, two lists of shapes and one more, which come before the actors. Read and not kept.
void pass_over_the_rest(data::FileReader& from) {
    counted(from, [&] { from.text(), from.skip(6 * sizeof(float)); });
    counted(from, [&] {
        from.text();
        counted(from, [&] { counted(from, [&] { from.skip(3 * sizeof(float)); }); });
    });
    for (int i = 0; i < 2; ++i) counted(from, [&] {
            from.text();
            if (!read_shape(from)) from.spoil();
        });
    counted(from, [&] { from.text(), from.skip(7 * sizeof(float) + 1 + 3 * sizeof(float)), from.text(); });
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
    const auto radians = [](float angle) { return crt::canonical(angle * 0x1.1df46cp-6f); };
    const Vector3 angles{radians(degrees.x), radians(degrees.y), radians(degrees.z)};
    actor.place.put_at(at);
    actor.was_placed = true;
    actor.place.take_angles(within_half_turn(angles));
    actor.was_turned = true;
    if (CComponent* const model = actor.way(Way::kModelUpdater)) model->placed(at), model->turned(angles);
}

}  // namespace

// Left out: what is in it without being of its list is deleted too, but for the player (0x00158234).
Scenario::~Scenario() {
    const Handles inside = m_inside;
    for (const EntityHandle& handle : inside)
        if (CEntity* const entity = handle.get()) entity->enter(nullptr);
    for (const EntityHandle& handle : m_actors)
        if (CEntity* const actor = handle.get()) m_lists->delete_later(*actor);
    if (m_lists->m_scenario == this) m_lists->m_scenario = nullptr;
}

// Left out: it stops between two actors when the game is being quit (+0x1378 of the game object).
bool Scenario::read_actors(data::Bytes file, ActorClasses& classes) {
    data::FileReader from(file);
    from.skip(8);
    for (float& number : m318) number = from.take<float>();
    pass_over_the_rest(from);
    for (int list = 0; list < kActorLists; ++list)
        counted(from, [&] {
            CEntity* const actor = read_actor(from, classes);
            if (actor && (list == 5 || list == 6 || list == 8)) actor->steps_with_enemies = true;
        });
    return from.good();
}

CEntity* Scenario::read_actor(data::FileReader& from, ActorClasses& classes) {
    const char* const name = from.text();
    const char* const file = from.text();
    const Vector3 at = vector(from), degrees = vector(from);
    if (!from.good()) return nullptr;
    // The original's flag 0x08 too, which takes one out of the store.
    CEntity* const actor = make_entity(*m_lists, name, use(StringId(file), classes), kWaitsForGroup);
    // FIX (A): the original goes on with null.
    if (!actor) std::fprintf(stderr, "An actor of the level isn't made, as its file can't be read: %s of %s\n", name, file);
    if (actor) {
        stand(*actor, at, degrees);
        m_actors.emplace_back(actor);                    // 0x001BB3A8, which also notes at the actor's +0xF0 whose it is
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

}  // namespace msr::game
