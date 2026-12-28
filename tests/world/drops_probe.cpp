// Our drops on the requests of tests/world/drops.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: what is asked to fly out, then what is kept.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/tunables/world_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t seed = 0;
bool crazy = false;
DropDirections opened;

uint32_t bits(float x) { return std::bit_cast<uint32_t>(crt::canonical(x)); }
void say(const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); }

struct Moves : CEnemyMovement {
    Collider* usual_collider() override { return other; }
    Collider* other = nullptr;
};

struct Dropper {
    CEntity entity;
    CCharClassDropComponent settings;
    CDropComponent* part = nullptr;
    CEnemyLifeComponent life;
    CAIComponent minds;
    CAIAttackComponent attacks;
    Moves moves;
    Collider collider;
    Dropper() {
        auto its = std::make_unique<CDropComponent>();
        part = its.get(), part->settings = &settings;
        settings.name = StringId("DROP");
        entity.add(std::move(its));
        life.entity = minds.entity = moves.entity = &entity;
        entity.ways[size_t(Way::kLife)] = &life, entity.ways[size_t(Way::kAIAttack)] = &attacks;
    }
};

void show(const Dropper& of) {
    const CDropComponent& part = *of.part;
    const Drops& d = part.m_usual;
    const auto numbers = [](auto... each) { (std::printf(" %x", uint32_t(each)), ...); };
    std::printf("part %s", d.m_joint.c_str());
    numbers(bits(d.m_life), bits(d.m_big_life), bits(d.m_missile), bits(d.m_super_missile), bits(d.m_power_bomb), bits(d.m_aeion), bits(d.m_dna), bits(d.m_nothing));
    numbers(d.m_least_aeion, d.m_most_aeion, d.m_least_big_aeion, d.m_most_big_aeion, d.m_count, bits(d.m_least_distance), bits(d.m_most_distance), bits(d.m_depth));
    say(d.m_offset), numbers(d.m_side, d.m_only_that_side), say(d.m_raw_offset), numbers(d.m_attracted, d.m_aeion_without_abilities, d.m_out, d.m_taken_at_once, d.m_least_of_kind, d.m_most_of_kind);
    numbers(bits(part.m_width), part.m_times_charging);
    std::printf("\nlimits");
    for (const DropLimits::Each& each : {drop_limits().m_most, drop_limits().m_fallen}) numbers(each.big_life, each.missile, each.super_missile, each.power_bomb);
    std::printf("\ndrew %x\n.\n", seed);
    std::fflush(stdout);
}

}  // namespace

// In place of the game's.
int32_t msr::crt::random() { return static_cast<int32_t>(seed = (seed * 1103515245u + 12345u) & 0x7FFFFFFFu); }
void msr::crt::seed_random(uint32_t) {}
bool msr::game::action_has(const CEntity&, const char* tag) { return crazy && std::string(tag) == "Crazy"; }
DropDirections msr::game::open_directions(const CEntity&, const Drops& how) {
    std::printf("leaves by %x %x\n", uint32_t(how.m_side), how.m_only_that_side);
    return opened;
}
void msr::game::fly_out(const DropAsked& asked) {
    std::printf("flies %d %s", int(asked.kind), asked.joint.c_str());
    say(asked.toward), std::printf(" %x %x", bits(asked.distance), bits(asked.seconds)), say(asked.offset), say(asked.raw_offset);
    std::printf(" %x %x %x\n", asked.attracted, asked.taken_at_once, asked.fades);
}
void msr::game::fly_out_from(const DropAsked& asked, const Vector3& place, const Vector3&) {
    std::printf("flies %d from", int(asked.kind));
    say(asked.toward), std::printf(" %x %x", bits(asked.distance), bits(asked.seconds)), say(place), std::printf(" %x\n", asked.fades);
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity player;
    CPlayerLifeComponent energy;
    CInventoryComponent has;
    player.ways[size_t(Way::kPlayerLife)] = &energy, player.ways[size_t(Way::kInventory)] = &has;
    game_entities().m_player = EntityHandle(&player);
    std::unique_ptr<Dropper> dropper;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, side, joint;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {
            seed = 0, drop_limits() = {};
            dropper = std::make_unique<Dropper>();
            CCharClassDropComponent& s = dropper->settings;
            for (float* const each : {&s.m_nothing, &s.m_life, &s.m_big_life, &s.m_aeion, &s.m_missile, &s.m_super_missile, &s.m_power_bomb, &s.m_dna, &s.m_least_distance, &s.m_most_distance, &s.m_depth, &s.m_offset.x,
                                      &s.m_offset.y, &s.m_offset.z})
                *each = real();
            for (int32_t* const each : {&s.m_least_aeion, &s.m_most_aeion, &s.m_least_big_aeion, &s.m_most_big_aeion, &s.m_count, &s.m_least_boosted_aeion, &s.m_most_boosted_aeion, &s.m_least_boosted_big_aeion,
                                        &s.m_most_boosted_big_aeion, &s.m_least_of_kind, &s.m_most_of_kind, &s.m_least_super_missiles, &s.m_most_super_missiles})
                *each = int32_t(next());
            for (bool* const each : {&s.m_on_death, &s.m_items_on_death, &s.m_aeion_on_death, &s.m_items_by_melee, &s.m_aeion_by_melee, &s.m_items_by_electric_melee, &s.m_aeion_by_electric_melee, &s.m_only_that_side,
                                     &s.m_taken_at_once})
                *each = next();
            words >> side >> joint;
            s.m_side.set(side.c_str()), s.m_joint = StringId(joint == "-" ? "" : joint.c_str());
            dropper->part->start();
        } else if (what == "width") {
            const uint32_t kind = next();
            const Vector2 one{real(), real()};
            const float third = real(), fourth = real();
            if (kind & 1) {
                auto circle = std::make_unique<CircleShape>();
                circle->m_middle = one, circle->m_radius = third;
                dropper->collider.m_shape = std::move(circle);
            } else {
                auto box = std::make_unique<BoxShape>();
                box->m_least = one, box->m_most = {third, fourth};
                dropper->collider.m_shape = std::move(box);
            }
            dropper->moves.m_usual = kind >> 1 == 1 ? &dropper->collider : nullptr;
            dropper->moves.other = kind >> 1 != 3 ? &dropper->collider : nullptr;
            dropper->entity.ways[size_t(Way::kEnemyMovement)] = kind >> 1 ? &dropper->moves : nullptr;
            dropper->part->begin_play();
        } else if (what == "renew") {
            dropper->part->m_times_charging = 3;
            dropper->part->renew();
        } else if (what == "around") {
            const uint32_t how = next();
            CEnemyLifeComponent& life = dropper->life;
            dropper->entity.ways[size_t(Way::kEnemyLife)] = how & 1 ? &life : nullptr;
            dropper->entity.ways[size_t(Way::kAI)] = how & 2 ? &dropper->minds : nullptr;
            life.m_state = how & 4 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            life.m_died_specially = how & 8, life.m_died_charging = how & 16, crazy = how & 32;
            Blackboard board;                        // as it is read when she goes back to a checkpoint
            board.set(StringId("s000_surface").hash(), StringId("FirstTimeDNAStatuePlayed"), bool(how & 64));
            read_first_statue(board);
            dropper->part->is_enabled = how & 128;
            life.m_died_of = next();
            for (const char* const each : {"MISSILE", "SUPER_MISSILE", "POWER_BOMB"})
                for (const char* const which : {"_CURRENT", "_MAX"}) has.set(StringId(("ITEM_WEAPON_" + std::string(each) + which).c_str()), real());
            energy.m_life = real(), energy.m_most = real();
            for (uint32_t& each : opened.m_used) each = next();
            auto& numbers = CTunableDroppableBillboard::s_tunable;
            numbers.time_spawning = real(), numbers.time_spawning_melee = real();
            auto& more = CTunableDropComponent::s_tunable;
            more.drop_energy_when_no_abilities_mode = int32_t(next()), more.fade_energy_when_no_abilities = next(), more.use_crazy_weapon_boost = next();
            seed = next();
        } else if (what == "action") {
            dropper->part->happened(87, nullptr);
        } else if (what == "asks") {
            const int16_t kind = int16_t(next());
            dropper->minds.m_thrown_by = next(), dropper->attacks.m_countered_by = next();
            auto& numbers = CTunableDropComponent::s_tunable;
            numbers.crazy_min_energy = int32_t(next()), numbers.crazy_max_energy = int32_t(next()), numbers.crazy_min_big_energy = int32_t(next()), numbers.crazy_max_big_energy = int32_t(next());
            const float turn = real(), x = real(), y = real(), z = real();
            dropper->entity.place.take_angles({0, turn, 0}), dropper->entity.place.put_at({x, y, z});
            const float to_x = real(), to_y = real(), to_z = real();
            player.place.put_at({to_x, to_y, to_z});
            NamedValues with;
            for (std::string name, type, value; words >> name >> type >> value;) {
                for (char& each : name) each = each == '_' ? ' ' : each;
                const StringId id(name.c_str());
                const uint32_t whole = type == "s" ? 0 : uint32_t(std::stoul(value, nullptr, 16));
                if (type == "s") with.set(id, value.c_str());
                if (type == "b") with.set(id, whole != 0);
                if (type == "i") with.set(id, int32_t(whole));
                if (type == "f") with.set(id, std::bit_cast<float>(whole));
            }
            dropper->part->happened(kind, &with);
        } else if (what == "falls") {
            dropper->part->fall(dropper->part->m_usual);
        } else if (what == "places") {               // a creature of a swarm
            const float x = std::bit_cast<float>(next()), y = std::bit_cast<float>(next()), z = std::bit_cast<float>(next());
            dropper->part->m_usual.m_aeion_without_abilities = next();
            dropper->part->fall_from({x, y, z});
        } else if (what == "thing") {
            Hit hit;
            hit.m_kinds = next();
            dropper->part->fall_from_thing(hit);
        }
        show(*dropper);
    }
    std::_Exit(0);
}
