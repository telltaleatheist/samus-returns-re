// What Samus's blows strike, on the requests of tests/world/melee_hits.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class_table.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gullugg_ai.h"
#include "game/world/gun_component.h"
#include "game/world/hornoad_ai.h"
#include "game/world/item_life.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

enum Scene { kSays = 1, kInAir = 2, kHasBack = 4, kLocks = 8, kNoSamus = 16, kHasAction = 32, kKeeps = 64, kGun = 128 };
enum Its { kAI = 1, kThing = 4, kDead = 8, kOpen = 16, kNoMovement = 32, kNoLife = 64 };
uint32_t scene = 0;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct One;
std::array<std::unique_ptr<One>, 4>* all;
CEntity* hers_is;
Collider* melee;

struct ThingLife : CItemLifeComponent {
    HitResult hit(Hit& hit) override;
};
struct CreatureLife : CCharacterLifeComponent {
    HitResult hit(Hit&) override { return std::puts("a creature is hit"), HitResult::kHurt; }
};
struct Says : CCharClassAIComponent {
    uint32_t answer = 0;
    Struck struck(const CEntity&) const override { return Struck(answer); }
};
struct One {
    CEntity entity;
    CCollisionComponent body;
    Collider collider;
    ThingLife thing;
    CreatureLife creature;
    CAIComponent ai;
    CMovementComponent moves;
    Says says;
    CCharClassHornoadAIComponent hornoad;
    CCharClassGulluggAIComponent gullugg;
    CCharClassAIComponent any;
    uint32_t tags = 0;
    One() {
        collider.m_part = &body;
        for (CComponent* const each : std::initializer_list<CComponent*>{&body, &thing, &creature, &ai, &moves}) each->entity = &entity;
    }
};
uint32_t hers = 0;

HitResult ThingLife::hit(Hit& hit) {
    const auto which = [](const Collider* of) { return int(std::ranges::find_if(*all, [of](const auto& each) { return &each->collider == of; }) - all->begin()); };
    const int own = int(std::ranges::find_if(*all, [this](const auto& each) { return &each->thing == this; }) - all->begin());
    std::printf("hit %d %x %d %d %x", own, bits(hit.m_damage), hit.m_by == hers_is, which(hit.m_touched), hit.m_edge);
    const Contact& at = hit.m_contact;
    for (const Vector3& each : {at.m_at, at.m_toward, at.m_normal}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
    std::printf(" %x %x %d %x\n", bits(at.m_share), uint32_t(at.m_says), hit.m_by_collider == melee, hit.m_kinds);
    return HitResult::kHurt;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& entity, const char* tag) {
    const std::string its = tag;
    if (&entity == hers_is) return (its == "Hang" && hers & 1) || (its == "Allow Crazy" && hers & 2);
    for (const auto& each : *all)
        if (&each->entity == &entity) return (its == "Ignore Melee Hit" && each->tags & 1) || (its == "Allow Crazy" && each->tags & 2) || (its == "Flying" && each->tags & 4);
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) {
    static ActionCall::Span its;
    if (std::string(tag) != "Melee Success Action" || !(scene & kSays)) return nullptr;
    its.arguments = std::make_unique<NamedValues>();
    if (scene & kHasAction) its.arguments->set(name_hash("Action"), "wins");
    if (scene & kKeeps) its.arguments->set(name_hash("Maintain Frame"), true);
    return &its;
}
bool msr::game::has_action(const CEntity&, const char* name) { return std::string(name) == "winsback" && scene & kHasBack; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays '%s' %x %d\n", name, flags, frame), true; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity entity;
    hers_is = &entity;
    CSamusMovement moves;
    CGunComponent gun;
    CPowerBeamGun beam;
    CCollisionComponent colliders;
    Collider blow;
    melee = &blow;
    beam.m_charges = true, gun.m_gun = &beam, beam.m_entity = &entity;
    CCharClassAbilityComponent settings;
    for (CComponent* const each : std::initializer_list<CComponent*>{&moves, &gun, &colliders}) each->entity = &entity;
    entity.ways[size_t(Way::kMovement)] = &moves, entity.ways[size_t(Way::kGun)] = &gun, entity.ways[size_t(Way::kCollision)] = &colliders;
    std::unique_ptr<CAbilityComponent> part;
    std::array<std::unique_ptr<One>, 4> theirs;
    all = &theirs;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return number(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "new") {
            part = std::make_unique<CAbilityComponent>();
            part->entity = &entity, part->settings = &settings;
            for (auto& each : theirs) each = std::make_unique<One>();
        } else {
            scene = next(), hers = next();
            entity.place.put_at(three());
            entity.place.take_angles({0, real(), 0});
            entity.ways[size_t(Way::kSamusMovement)] = scene & kNoSamus ? nullptr : &moves;
            moves.in_air = scene & kInAir, settings.m_locks_on = scene & kLocks, gun.mB0 = scene & kGun ? 1 : 2;
            gun.end_charge(false), gun.m_charge_given = false;
            for (auto& each : theirs) {
                const uint32_t is = next();
                each->tags = next();
                const uint32_t answer = next();
                each->entity.place.put_at(three());
                next(), next(), next();
                const uint32_t ahead = next();
                each->entity.ways[size_t(Way::kLife)] = is & kNoLife ? nullptr : is & kThing ? static_cast<CComponent*>(&each->thing) : &each->creature;
                each->entity.ways[size_t(Way::kAI)] = is & kAI ? &each->ai : nullptr;
                each->entity.ways[size_t(Way::kMovement)] = is & kNoMovement ? nullptr : &each->moves;
                for (CLifeComponent* const life : std::initializer_list<CLifeComponent*>{&each->thing, &each->creature}) life->m_state = is & kDead ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
                each->thing.m_open_to = is & kOpen ? 0x800 : 0x7FF;
                each->says.answer = answer;
                CCharClassAIComponent* const own = answer == 0x100 ? &each->hornoad : answer == 0x101 ? &each->gullugg : answer == 0x102 ? &each->any : static_cast<CCharClassAIComponent*>(&each->says);
                own->m_struck_only_ahead = ahead & 1, own->m_struck_only_ahead_hanging = ahead & 2;
                each->ai.m_own = own, each->ai.m2CC = -1;
            }
            EightTouches touches;
            touches.m_count = next();
            for (uint32_t i = 0; i < touches.m_count; ++i) {
                Touch& touch = touches.m_touches[i];
                touch.m_collider = Handle<Collider>(&theirs[next()]->collider);
                touch.m_edge = next();
                touch.m_contact.m_at = three(), touch.m_contact.m_toward = three(), touch.m_contact.m_normal = three();
                touch.m_contact.m_share = real(), touch.m_contact.m_says = decltype(touch.m_contact.m_says)(next());
                next();
            }
            part->m_struck_at = 5, part->m_blow = 1;
            if (touches.m_count) part->strike_all(blow, touches);
            if (gun.m_charge_given) std::puts("a full charge");
            std::printf("struck");
            for (const CEntity* const who : part->m_struck) std::printf(" %d", int(std::ranges::find_if(theirs, [who](const auto& each) { return &each->entity == who; }) - theirs.begin()));
            std::printf("%s at %x blocked", part->m_struck.empty() ? " " : "", bits(part->m_struck_at));
            for (const auto& each : theirs) std::printf(" %d", each->ai.m2CC == 0);
            std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
