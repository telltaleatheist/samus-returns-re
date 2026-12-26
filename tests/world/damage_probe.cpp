// Who touches one who can be hurt, on the requests of tests/world/damage.py, which has the original's side. stdin: a command to a line; stdout: what happened, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/damage_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Attack : CAttackComponent {
    uint32_t number = 0, answer = 0;
    HitResult touched(CEntity&, const Touch& touch, Collider* theirs, bool whatever) override {
        const Contact& at = touch.m_contact;
        std::printf("touch %u %s %s %x", number, touch.m_collider->m_name.c_str(), theirs->m_name.c_str(), at.m_says);
        say(at.m_at), say(at.m_toward);
        std::printf(" %d\n", whatever);
        return HitResult(answer);
    }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return HitResult::kNothing; }
};
struct Thing {
    CEntity entity;
    CCollisionComponent body;
    Attack attack;
    Life life;
};
std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> all;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) all.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return all;
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::unique_ptr<LevelShapes> level;
    std::vector<std::unique_ptr<Thing>> things;      // the first is hers
    auto made = std::make_unique<CDamageComponent>();
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "level") made = std::make_unique<CDamageComponent>();
        CDamageComponent& part = *made;
        if (what == "level") {
            things.clear();
            level = std::make_unique<LevelShapes>(), g_level_shapes = level.get();
            words >> text;
            if (!level->read_walls(bytes_of(text))) return 1;
        } else if (what == "thing") {                // its colliders, its parts, and what its attack part answers
            Thing& its = *things.emplace_back(std::make_unique<Thing>());
            words >> text;
            read_colliders(bytes_of(text), false, its.body.m_rows);
            for (const ColliderRow& row : its.body.m_rows) {
                row.m_collider->m_part = &its.body, row.m_collider->m_whose = Whose::kEntitys;
                level->m_space.add(*row.m_collider);
            }
            its.body.entity = &its.entity;
            const uint32_t how = next();
            its.entity.ways[size_t(Way::kCollision)] = &its.body;
            if (how & 1) its.entity.ways[size_t(Way::kAttack)] = &its.attack;
            if (how & 2) its.entity.ways[size_t(Way::kLife)] = &its.life;
            its.life.m_state = CLifeComponent::State(how & 4 ? 2 : 1);
            its.entity.is_going = how & 8;
            its.life.m_only_reacts = how & 16;
            its.attack.number = uint32_t(things.size()) - 1, its.attack.answer = next();
            part.entity = &things[0]->entity;
        } else if (what == "at") {
            Collider& its = *things[next()]->body.m_rows[next()].m_collider;
            for (auto& row : its.m_place.rows) row[3] = &row == &its.m_place.rows[3] ? 1.0f : real();
            its.m_bounds_are_old = true;
            level->m_space.sort();
        } else if (what == "layers") {
            MemoryStream given;
            for (int i = 0; i < 3 && words >> text; ++i) {
                if (text == "-") text.clear();
                given.write(text.c_str(), uint32_t(text.size()) + 1);
            }
            part.set_layers(given);
        } else if (what == "usual") {
            part.m_own_layers = kHittablePlayer, part.m_their_layers = kDamage, part.m_name = StringId("Body");
        } else if (what == "step") {
            part.step(real());
        }
        std::printf("part %x %x '%s'\n.\n", part.m_own_layers, part.m_their_layers, part.m_name.c_str());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
