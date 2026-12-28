// What our blocks, missiles and things that break fire, on the requests of tests/world/fired_effects.py, which has the original's side. stdin: a request to a line, numbers as their bits; stdout: the effects, and a line
// that ends with a dot.
#include <bit>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/collision/contact.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/item_life.h"
#include "game/world/life_component.h"
#include "game/world/projectile_movement.h"
#include "no_actions.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Life : CLifeComponent {                       // it only answers, and may be dead after it
    HitResult answer = HitResult::kNothing;
    bool dies = false;
    HitResult hit(Hit&) override {
        if (dies) m_state = State::kDead;
        return answer;
    }
};

struct Rule : BreakRule {
    bool answer = false;
    bool breaks(Hit&) override { return answer; }
};

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() {
        const float x = real(), y = real();
        return {x, y, real()};
    }
    StringId name() {
        std::string its;
        return line >> its, StringId(its == "-" ? "" : its.c_str());
    }
};

}  // namespace

bool msr::game::action_has(const CEntity&, const char*) { return false; }

int main() {
    build_classes();
    listen_to_sounds();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "block") {
            Block block;
            block.m_kind = BlockKind(words.next());
            const auto was = BlockState(words.next());
            block.m_state = BlockState(words.next());
            const bool quiet = words.next();
            crt::seed_random(words.next());
            block.m_at.x = words.real(), block.m_at.y = words.real();
            show_block_change(block, was, quiet);
        } else if (what == "thing") {
            CEntity entity;
            CItemLifeComponent its;
            Rule rule;
            its.entity = &entity, its.m_open_to = 1, its.m_rule = &rule, its.m_state = CLifeComponent::State::kAlive, entity.on = true, entity.waits_for_group = false;
            its.m_end_effect = words.name(), rule.answer = words.next(), entity.drift_factor = words.real();
            const Vector3 at = words.place();
            entity.place.put_at(at), entity.place.take_angles(words.place());
            Hit hit;
            hit.m_damage = 1, hit.m_kinds = 1;
            its.hit(hit);
            game_entities().m_going.clear();
        } else {
            CEntity entity;
            std::unique_ptr<CProjectileMovement> its;
            if (words.next()) its = std::make_unique<CMissileMovement>(); else its = std::make_unique<CProjectileMovement>();
            its->entity = &entity;
            its->m_hit_effect = words.name(), its->m_no_harm_effect = words.name(), its->m_effect_turn = words.real(), its->m_effect_scale = words.real(), entity.drift_factor = words.real();
            if (what == "hit") {
                const StringId name = words.name();
                const Vector3 at = words.place(), angles = words.place();
                its->show_hit(at, angles, words.place(), name);
            } else if (what == "no_harm") {
                const Vector3 at = words.place();
                its->did_no_harm(at, words.place());
            } else if (what == "wall") {
                Touch touch;
                touch.m_contact.m_at = words.place(), touch.m_contact.m_normal = words.place();
                its->hit_wall(touch);
            } else {
                CEntity whom;
                CComponent minds;
                Life life;
                life.answer = HitResult(words.next()), life.m_state = CLifeComponent::State::kAlive;
                its->m_hit.m_kinds = words.next();
                whom.ways[size_t(Way::kAI)] = words.next() ? &minds : nullptr;
                life.dies = words.next();
                whom.ways[size_t(Way::kLife)] = &life;
                its->m_hit.m_contact.m_at = words.place(), its->m_hit.m_contact.m_toward = words.place();
                its->strike(whom);
            }
        }
        say_effects();
        say_sounds();
        if (what == "block") std::printf("draws %x\n", uint32_t(crt::random()));
        std::puts(".");
    }
}
