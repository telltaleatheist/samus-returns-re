#include "game/world/dna_movement.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/dna_taking.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"

namespace msr::game {
namespace {

using crt::canonical;

struct Range {
    float from, to;
    float at(float share) const { return canonical(from + canonical(canonical(to - from) * share)); }
    float share(float of) const { return within_one(canonical(canonical(of - from) / canonical(to - from))); }
    static float within_one(float x) { return x <= 0 ? 0 : x >= 1.0f ? 1.0f : x; }
};
constexpr Range kSpeeds{10.0f, 1000.0f}, kTurns{1.0f, 10.0f};        // by its speed so many radians in a second. @ 0x006C550C to 0x006C5518
constexpr Range kFlown{50.0f, 500.0f}, kFlies{200.0f, 1200.0f};      // by how far it has come so fast. @ 0x006C551C to 0x006C5528
constexpr float kThere = 50.0f;                      // so near it is taken
constexpr float kGains = 40.0f;                      // of what it lacks of that speed, in a second

float product(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float length(const Vector3& of) { return canonical(std::sqrt(product(of, of))); }

CADNScannerUserComponent* hers() {
    const CEntity* const samus = game_entities().m_first_player.get();
    return samus ? dna_taking_of(*samus) : nullptr;
}

Vector3 way_to(const Vector3& to, const CEntity& from) {
    const Vector3 at = from.place.place();
    return {canonical(to.x - at.x), canonical(to.y - at.y), canonical(to.z - at.z)};
}

}  // namespace

constinit CClass CADNMovementComponent::s_class = a_class<CADNMovementComponent, CMovementComponent>("CADNMovementComponent");

CADNMovementComponent* dna_movement_of(const CEntity* dna) {
    return dna ? dynamic_cast<CADNMovementComponent*>(dna->part(StringId("ADN"))) : nullptr;
}

void CADNMovementComponent::begin_play() {
    if (CADNScannerUserComponent* const samus = hers()) samus->dna_is_there(*entity);
}

void CADNMovementComponent::renew() {
    CMovementComponent::renew();
    m_state = State::kHangs;
}

void CADNMovementComponent::turned_on() { flying_drops().m_grow_old = false; }
void CADNMovementComponent::turned_off() { flying_drops().m_grow_old = true; }

void CADNMovementComponent::find_way() {
    const CADNScannerUserComponent* const samus = hers();
    if (!samus) return;
    m_way = way_to(samus->hand(), *entity);
    const float by = canonical(1.0f / canonical(length(m_way) + 0x1.a36e2ep-14f));   // 0.0001
    m_way = {canonical(m_way.x * by), canonical(m_way.y * by), canonical(m_way.z * by)};
}

void CADNMovementComponent::go() {
    if (m_state == State::kFlies) return;
    m_state = State::kFlies;
    find_way();
    if (const CADNScannerUserComponent* const samus = hers()) m_far = length(way_to(samus->hand(), *entity));
}

void CADNMovementComponent::fly(float delta) {
    CADNScannerUserComponent* const samus = hers();
    if (!samus) return;
    const Vector3 hand = samus->hand(), way = way_to(hand, *entity);
    const float left = length(way);
    if (std::bit_cast<int32_t>(left) > std::bit_cast<int32_t>(kThere) && product(m_way, way) > 0) {
        const float wanted = kFlies.at(kFlown.share(canonical(m_far - left)));
        const auto faster = [&](float now, float along) { return canonical(now + canonical(canonical(canonical(canonical(along * wanted) - now) * delta) * kGains)); };
        return set_speed({faster(speed.x, m_way.x), faster(speed.y, m_way.y), faster(speed.z, m_way.z)});
    }
    samus->dna_came();
    m_state = State::kIsThere;
    const auto before = [](float to, float along) { return canonical(to - canonical(along * 10.0f)); };
    entity->put_at({before(hand.x, m_way.x), before(hand.y, m_way.y), before(hand.z, m_way.z)});
    set_speed({0, 0, 0});
}

void CADNMovementComponent::take_step(float delta) {
    CMovementComponent::take_step(delta);
    if (m_state == State::kFlies) fly(delta);
    const Vector3 at = entity->place.place();
    Vector3 angles = entity->place.angles();
    angles.y = canonical(angles.y + canonical(kTurns.at(kSpeeds.share(length(speed))) * delta));
    entity->place.put_at({canonical(at.x + canonical(speed.x * delta)), canonical(at.y + canonical(speed.y * delta)), canonical(at.z + canonical(speed.z * delta))});
    entity->place.take_angles(angles);
    entity->was_placed = entity->was_turned = true;
}

}  // namespace msr::game
