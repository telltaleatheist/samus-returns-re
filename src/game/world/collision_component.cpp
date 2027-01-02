#include "game/world/collision_component.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/data/file_reader.h"
#include "game/engine/game_clock.h"
#include "game/file/devices.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"

namespace msr::game {

constinit CClass CCollisionComponent::s_class = a_class<CCollisionComponent, CComponent>("CCollisionComponent");
void CCollisionComponent::declare(Declare<CCollisionComponent>& d) { d.told<&CCollisionComponent::create_collider>("CreateCollider", "ssffff"); }
const file::Registry* CCollisionComponent::s_files = nullptr;

bool CCollisionComponent::test_shape(uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener) {
    std::vector<Collider*> all;
    for (const ColliderRow& row : m_rows) all.push_back(row.m_collider.get());
    return test_colliders(all, layers, shape, place, listener);
}

namespace {

void take_out(Collider& collider) {
    if (collider.m_space) collider.m_space->remove(collider);
}

}  // namespace

CCollisionComponent::~CCollisionComponent() {
    for (const ColliderRow& row : m_rows) take_out(*row.m_collider);
}

void CCollisionComponent::start() {
    if (!settings || !is_a(*settings, &CCharClassCollisionComponent::s_class)) return;
    const auto& its = static_cast<const CCharClassCollisionComponent&>(*settings);
    m_follows = its.m44;
    if (std::strcmp(its.shapes.c_str(), "Unassigned") == 0) return;
    file::FilePtr file;
    if (s_files && s_files->open_file(its.shapes.c_str(), &file)) read_colliders(file->bytes(), its.m45, m_rows);
    for (const ColliderRow& row : m_rows) row.m_collider->m_part = this, row.m_collider->m_whose = Whose::kEntitys;
}

void CCollisionComponent::renew() {
    if (settings && is_a(*settings, &CCharClassCollisionComponent::s_class)) m_follows = static_cast<const CCharClassCollisionComponent&>(*settings).m44;
    m_was_in_space = m_action_takes_out = false, m_action_says = nullptr;
    as_in_file();
}

void CCollisionComponent::as_in_file() {
    for (const ColliderRow& row : m_rows) row.m_collider->set_layers(row.m_layers);
    if (auto* const its = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement))) its->colliders_are_new();
}

void CCollisionComponent::begin_play() {
    drop_other_side();
    follow_action();
    place_all(true);
}

void CCollisionComponent::step(float delta) {
    CComponent::step(delta);
    follow_action();
    place_all(false);
}

void CCollisionComponent::follow_action() {
    if (!entity->way(Way::kAnimation)) return;
    const ActionCall::Span* says = is_frozen(*entity) ? action_tag(*entity, "Freeze In Frame") : nullptr;
    if (!says) says = action_tag(*entity, "Modify Collider State");
    if (says != m_action_says) {
        if (says && says->arguments) change_as(*says->arguments, m_action_says);
        else as_in_file();
        m_action_says = says;
    }
    if (!action_has(*entity, "Disable Colliders")) {
        if (!m_action_takes_out) return;
        m_action_takes_out = false;
        if (m_was_in_space) put_in_space();
        else turned_off();
    } else if (!m_action_takes_out) {
        m_action_takes_out = true;
        m_was_in_space = m_in_space;
        turned_off();
    } else if (m_in_space) {
        m_was_in_space = true;
        turned_off();
    }
}

// The colliders are named by their kind, with "," between them, and the layers with "|".
void CCollisionComponent::change_as(NamedValues& arguments, bool from_file) {
    struct Change {
        uint32_t kinds, layers;                              // what the two texts are called
        bool adds;
    };
    static const Change kChanges[] = {{name_hash("Colliders Enabled"), name_hash("Layers Enabled"), true},
                                      {name_hash("Colliders Disabled"), name_hash("Layers Disabled"), false},
                                      {name_hash("Colliders Enabled (2)"), name_hash("Layers Enabled (2)"), true},
                                      {name_hash("Colliders Disabled (2)"), name_hash("Layers Disabled (2)"), false}};
    std::vector<uint16_t> now;
    for (const ColliderRow& row : m_rows) now.push_back(from_file ? row.m_layers : row.m_collider->m_layers);
    // From the file's, the two that add go before the two that take away.
    for (const int each : from_file ? std::array{0, 2, 1, 3} : std::array{0, 1, 2, 3}) {
        const Change& change = kChanges[each];
        String kinds, names;
        if (!arguments.get(change.kinds, &kinds) || !arguments.get(change.layers, &names)) continue;   // FIX (A): the original reads through null
        const uint16_t layers = layers_of(names.c_str());
        for (std::string_view left = kinds.c_str(); !left.empty();) {
            const size_t end = std::min(left.find(','), left.size());
            for (size_t i = 0; i < m_rows.size(); ++i)
                if (left.substr(0, end) == m_rows[i].m_kind.c_str()) now[i] = static_cast<uint16_t>(change.adds ? now[i] | layers : now[i] & ~layers);
            left.remove_prefix(std::min(end + 1, left.size()));
        }
    }
    for (size_t i = 0; i < m_rows.size(); ++i)
        if (now[i] != m_rows[i].m_collider->m_layers) m_rows[i].m_collider->set_layers(now[i]);
}

void CCollisionComponent::turned_on() {
    put_in_space();
    follow_action();
    place_all(false);
}

// FIX (A): nothing without a level, where the original reads through null.
void CCollisionComponent::put_in_space() {
    if (m_in_space || !g_level_shapes) return;
    for (ColliderRow& row : m_rows) {
        place(row, true);
        g_level_shapes->m_space.add(*row.m_collider);
    }
    m_in_space = true;
}

void CCollisionComponent::turned_off() {
    if (!m_in_space) return;
    for (const ColliderRow& row : m_rows) take_out(*row.m_collider);
    m_in_space = false;
}

// FIX (A): the original goes on through null after a shape that it doesn't know. And it adds the collider to the space before it reads the last
// byte: if that changes where the space keeps it, it isn't found there when it goes.
void CCollisionComponent::create_collider(MemoryStream& given) {
    char texts[5][MemoryStream::kText + 1];
    given.move_to(0);
    for (char(&each)[MemoryStream::kText + 1] : texts) given.read_text(each);
    const auto& [name, kind, bone, layers, shape] = texts;
    ColliderRow row;
    row.m_name = StringId(name), row.m_kind = StringId(kind), row.m_bone = StringId(bone);
    row.m_layers = layers_of(layers);
    row.m_collider = std::make_unique<Collider>();
    Collider& collider = *row.m_collider;
    collider.m_part = this, collider.m_whose = Whose::kEntitys;
    collider.m_name = row.m_name;
    collider.m_in_tree = settings && is_a(*settings, &CCharClassCollisionComponent::s_class) && static_cast<const CCharClassCollisionComponent&>(*settings).m45;
    collider.m8A = true;
    collider.set_layers(row.m_layers);
    collider.m_shape = new_shape(shape);
    m_rows.push_back(std::move(row));
    std::vector<uint8_t> rest(given.size());
    rest.resize(given.read(rest.data(), given.size()));
    data::FileReader numbers(rest);
    if (collider.m_shape) collider.m_shape->read(numbers);
    if (numbers.good() && numbers.left()) {                  // a byte more. But 0x001D0E40 reads from the start again: it gets the name's first letter
        collider.m_in_tree = name[0] != 0;
        given.move_to(1);
    }
    if (enabled() && m_in_space && g_level_shapes) g_level_shapes->m_space.add(collider);
}

Collider& CCollisionComponent::add(const StringId& name, const StringId& kind, uint16_t layers, const char* shape, bool goes_along) {
    ColliderRow row{.m_name = name, .m_kind = kind, .m_goes_along = goes_along, .m_layers = layers, .m_collider = std::make_unique<Collider>()};
    Collider& collider = *row.m_collider;
    collider.m_part = this, collider.m_whose = Whose::kEntitys;
    collider.m_name = name;
    collider.m_shape = new_shape(shape);
    collider.m_in_tree = settings && is_a(*settings, &CCharClassCollisionComponent::s_class) && static_cast<const CCharClassCollisionComponent&>(*settings).m45;
    collider.m8A = true;
    collider.set_layers(layers);
    m_rows.push_back(std::move(row));
    if (enabled() && m_in_space && g_level_shapes) g_level_shapes->m_space.add(collider);
    return collider;
}

void CCollisionComponent::remove(const StringId& name) {
    const auto found = std::ranges::find(m_rows, name, &ColliderRow::m_name);
    if (found == m_rows.end()) return;
    if (found->m_collider->m_space) {
        take_out(*found->m_collider);
        found->m_collider->tell_of_change();
    }
    if (found != m_rows.end() - 1) *found = std::move(m_rows.back());   // the last takes its place
    m_rows.pop_back();
}

Collider* CCollisionComponent::find(const StringId& name) {
    const auto found = std::ranges::find(m_rows, name, &ColliderRow::m_name);
    if (found == m_rows.end()) return nullptr;
    if (found->m_goes_along) place(*found, false);
    return found->m_collider.get();
}

Collider* CCollisionComponent::find_kind(const StringId& kind) {
    const auto found = std::ranges::find(m_rows, kind, &ColliderRow::m_kind);
    if (found == m_rows.end()) return nullptr;
    if (found->m_goes_along) place(*found, false);
    return found->m_collider.get();
}

const StringId& CCollisionComponent::kind_of(const Collider& which) const {
    static const StringId kNone("");
    const auto found = std::ranges::find_if(m_rows, [&which](const ColliderRow& row) { return row.m_collider.get() == &which; });
    return found == m_rows.end() ? kNone : found->m_kind;
}

Collider* CCollisionComponent::find_marked(uint32_t layers) {
    const auto found = std::ranges::find_if(m_rows, [layers](const ColliderRow& row) { return row.m_collider->m8A && row.m_collider->m_layers & layers; });
    if (found == m_rows.end()) return nullptr;
    if (found->m_goes_along) place(*found, false);
    return found->m_collider.get();
}

std::vector<Collider*> CCollisionComponent::all_marked(uint32_t layers) {
    std::vector<Collider*> found;
    for (ColliderRow& row : m_rows) {
        if (!row.m_collider->m8A || !(row.m_collider->m_layers & layers)) continue;
        if (row.m_goes_along) place(row, false);
        found.push_back(row.m_collider.get());
    }
    return found;
}

Collider* CCollisionComponent::add_layers(const StringId& name, uint32_t layers) {
    const auto found = std::ranges::find(m_rows, name, &ColliderRow::m_name);   // the first alone
    if (found == m_rows.end()) return nullptr;
    found->m_collider->set_layers(static_cast<uint16_t>(found->m_collider->m_layers | layers));
    return found->m_collider.get();
}

void CCollisionComponent::take_layers(const StringId& name, uint32_t layers) {
    for (ColliderRow& row : m_rows)
        if (row.m_name == name) row.m_collider->set_layers(row.m_collider->m_layers & ~layers);
}

std::vector<Collider*> CCollisionComponent::all_of_kind(const StringId& kind) {
    std::vector<Collider*> found;
    for (ColliderRow& row : m_rows) {
        if (row.m_kind != kind) continue;
        if (row.m_goes_along) place(row, false);
        found.push_back(row.m_collider.get());
    }
    return found;
}

void CCollisionComponent::add_layers_of_kind(const StringId& kind, uint32_t layers) {
    for (ColliderRow& row : m_rows)
        if (row.m_kind == kind) row.m_collider->set_layers(static_cast<uint16_t>(row.m_collider->m_layers | layers));
}

void CCollisionComponent::take_layers_of_kind(const StringId& kind, uint32_t layers) {
    for (ColliderRow& row : m_rows)
        if (row.m_kind == kind) row.m_collider->set_layers(row.m_collider->m_layers & ~layers);
}

void CCollisionComponent::place(const Collider& which, bool always) {
    if (!always && !m_in_space) return;
    const auto found = std::ranges::find_if(m_rows, [&which](const ColliderRow& row) { return row.m_collider.get() == &which; });
    if (found != m_rows.end()) place(*found, always);
}

void CCollisionComponent::place_all(bool always) {
    if (!m_in_space || !(m_follows || always)) return;
    for (ColliderRow& row : m_rows)
        if (row.m_goes_along && row.m_collider->m_layers) place(row, always);
}

void CCollisionComponent::follow(bool on) {
    if (m_follows == on) return;
    m_follows = on;
    place_all(false);
}

void move_to(Collider& which, const Matrix& to) {
    if (std::memcmp(&to, &which.m_place, sizeof to) == 0) return;
    which.m_place = to;
    which.m_bounds_are_old = true;
}

void CCollisionComponent::place(ColliderRow& row, bool always) {
    if (!always && row.m_placed_at >= g_step_count) return;
    static const StringId kNone("");
    if (row.m_bone == kNone) {
        move_to(*row.m_collider, entity->place.matrix());
    } else if (CComponent* const model = entity->way(Way::kModelUpdater)) {
        DrawnModel* const drawn = model->drawn_model();
        if (Matrix bone; drawn && drawn->joint_place(row.m_bone, bone)) {   // @ 0x0019DFBC
            const Vector3 scale = scale_of(bone);
            if (scale.x != 0 && scale.y != 0 && scale.z != 0) make_rows_one_long(bone);
            move_to(*row.m_collider, bone);
        }
    }
    row.m_placed_at = g_step_count;
}

// A collider named for the side that the entity doesn't face is on no layer any more, and out of the space.
void CCollisionComponent::drop_other_side() {
    static const StringId kLeft("Left"), kRight("Right");
    const float faces = looks_to_x(entity->place.angles());
    if (!(faces > 0.5f || faces < -0.5f)) return;
    const StringId& other = faces > 0 ? kLeft : kRight;
    for (ColliderRow& row : m_rows) {
        if (row.m_name != other) continue;
        row.m_layers = 0;
        row.m_collider->set_layers(0);
        take_out(*row.m_collider);
    }
}

}  // namespace msr::game
