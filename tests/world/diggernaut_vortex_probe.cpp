// The Diggernaut's vortex, on the requests of tests/world/diggernaut_vortex.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_vortex.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_change.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario_entities.h"
#include "made_up_actions.h"
#include "made_up_joints.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() { const float x = real(), y = real(); return {x, y, real()}; }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

void say(const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); }
void say(const Contact& contact) {
    say(contact.m_at), say(contact.m_toward), say(contact.m_normal);
    std::printf(" %x %x", bits(contact.m_share), contact.m_says);
}

bool draws = false;
CEntity* machine_is = nullptr;

struct Life : CLifeComponent {
    explicit Life(const char* whose) : m_whose(whose) {}
    HitResult hit(Hit& hit) override {
        std::printf("hurts %s by %d with %x %x %s, %d %d %x", m_whose, hit.m_by == machine_is, bits(hit.m_damage), hit.m_kinds, hit.m_damage_name.c_str(), hit.m_touched != nullptr, hit.m_by_collider != nullptr, hit.m_edge);
        say(hit.m_contact);
        std::puts("");
        return HitResult::kHurt;
    }
    const char* m_whose;
};

struct Bomb : CBombMovement {
    void go_off() override { m_went_off = true, std::printf("goes off %d\n", m_number); }
    int m_number = 0;
};
template <typename Its>
struct Shot {
    Shot(int number, const Vector3& at, float radius) {
        entity.on = true, entity.waits_for_group = false;
        entity.ways[size_t(Way::kMovement)] = &its, its.entity = &entity;
        entity.place.put_at(at), entity.mC0 = radius, entity.was_placed = false;
        if constexpr (requires { its.m_number; }) its.m_number = number;
    }
    CEntity entity;
    Its its;
};

struct Listener : TouchListener {
    uint32_t touched(const Touch& touch) override {
        const auto at = std::ranges::find(*m_things, touch.m_collider.get(), [](const auto& each) { return each.get(); });
        std::printf("%d %x", int(at - m_things->begin()), touch.m_edge);
        say(touch.m_contact);
        std::printf(" %x\n", touch.m_surface);
        return kTouched;
    }
    const std::vector<std::unique_ptr<Collider>>* m_things = nullptr;
};

template <typename Shots>
int number_of(const EntityHandle& which, const Shots& of) {
    for (size_t i = 0; i < of.size(); ++i)
        if (&of[i]->entity == which.get()) return int(i);
    return -1;
}

}  // namespace

bool msr::game::action_has(const CEntity& who, const char* tag) { return draws && &who == machine_is && !std::strcmp(tag, "Manic Miner Bot Absorption Vortex"); }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    // All of these stay to the end.
    CEntity &machine = *new CEntity, &hers = *new CEntity, &other = *new CEntity;
    machine_is = &machine;
    machine.on = hers.on = other.on = true;
    MadeUpActions& actions = *new MadeUpActions(machine, {"relax", "l2rinit", "l2r", "l2rend", "r2linit", "r2l", "r2lend"});
    actions.m_node.m_who = "machine ";
    MadeUpJoints& body = *new MadeUpJoints({"C01_Mouth_SKN"});
    body.m_part.entity = &machine;
    machine.ways[size_t(Way::kAnimation)] = &actions.m_part;
    Life &its_life = *new Life("it"), &her_life = *new Life("her");
    CManicMinerBotAIComponent& ai = *new CManicMinerBotAIComponent;
    ai.entity = &machine;
    CCollisionComponent &its_part = *new CCollisionComponent, &her_part = *new CCollisionComponent, &other_part = *new CCollisionComponent, &nobodys_part = *new CCollisionComponent;
    its_part.entity = &machine, her_part.entity = &hers, other_part.entity = &other;
    ColliderRow& row = its_part.m_rows.emplace_back();
    row.m_goes_along = false, row.m_collider = std::make_unique<Collider>();
    Collider& reach = *row.m_collider;
    CCharClassGrabComponent& kinds = *new CCharClassGrabComponent;
    CGrabComponent &its_grab = *new CGrabComponent, &her_grab = *new CGrabComponent;
    its_grab.settings = &kinds, its_grab.entity = &machine, her_grab.entity = &hers;
    CMorphBallMovement& ball = *new CMorphBallMovement;
    LevelShapes& level = *new LevelShapes;
    ScenarioEntities& scenario = *new ScenarioEntities(game_entities());
    std::vector<std::unique_ptr<Collider>> things;
    std::vector<Shot<Bomb>*> bombs;
    std::vector<Shot<CMissileMovement>*> missiles;
    CCharClassManicMinerBotAbsorptionVortexAttack& settings = *new CCharClassManicMinerBotAbsorptionVortexAttack;
    settings.m_from_left = StringId("l2rinit"), settings.m_to_right = StringId("l2r"), settings.m_ends_left = StringId("l2rend");
    settings.m_from_right = StringId("r2linit"), settings.m_to_left = StringId("r2l"), settings.m_ends_right = StringId("r2lend");
    CManicMinerBotAbsorptionVortexAttack& vortex = *new CManicMinerBotAbsorptionVortexAttack;
    vortex.m_entity = &machine;
    vortex.take_settings(&settings);
    game_entities().m_player_is_stepping = true;     // so a change of hers is only asked for
    const auto shots = [&] {
        for (size_t i = 0; i < bombs.size(); ++i) {
            std::printf("bomb %zu", i), say(bombs[i]->entity.place.place());
            std::printf(" %d %d %d\n", std::exchange(bombs[i]->entity.was_placed, false), bombs[i]->its.m_is_held, bombs[i]->its.m_went_off);
        }
        for (size_t i = 0; i < missiles.size(); ++i) {
            CEntity& its = missiles[i]->entity;
            std::printf("missile %zu", i), say(its.place.place()), say(its.place.angles());
            std::printf(" %d %d %d\n", std::exchange(its.was_placed, false), missiles[i]->its.m_stands_still, its.is_going);
        }
        std::printf("draws");
        for (const EntityHandle& each : vortex.m_bombs) std::printf(" %d", number_of(each, bombs));
        std::printf(",");
        for (const EntityHandle& each : vortex.m_missiles) std::printf(" %d", number_of(each, missiles));
        std::puts("");
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        actions.now_plays("relax");
        if (what == "new") {
            const CCharClassManicMinerBotAbsorptionVortexAttack its;
            for (const StringId* const each : {&its.m_from_left, &its.m_to_right, &its.m_ends_left, &its.m_from_right, &its.m_to_left, &its.m_ends_right}) std::printf("%s ", each->c_str());
            std::printf("%d %x\n", its.m_times, bits(its.m_speed));
        } else if (what == "settings") {
            settings.m_times = int32_t(words.next()), settings.m_speed = words.real();
        } else if (what == "shots") {                // new ones; those before are only not in the level any more
            scenario.m_bombs.clear(), scenario.m_missiles.clear(), bombs.clear(), missiles.clear();
            for (uint32_t left = words.next(), i = 0; left; --left, ++i) {
                const Vector3 at = words.place();
                auto* const its = bombs.emplace_back(new Shot<Bomb>(int(i), at, words.real()));
                its->its.m_is_held = words.next(), its->its.m_went_off = words.next();
                scenario.m_bombs.push_back(&its->its);
            }
            for (uint32_t left = words.next(), i = 0; left; --left, ++i) {
                const Vector3 at = words.place();
                auto* const its = missiles.emplace_back(new Shot<CMissileMovement>(int(i), at, words.real()));
                its->its.m_stands_still = words.next(), its->its.m_bounces = words.next();
                scenario.m_missiles.push_back(&its->its);
            }
        } else if (what == "around") {
            draws = words.next();
            const uint32_t there = words.next(), how = words.next();   // the ball's way, 0 for Samus
            game_entities().m_player = EntityHandle(there ? &hers : nullptr);
            hers.ways[size_t(Way::kMorphBallMovement)] = how ? &ball : nullptr;
            ball.moves_as = BallWay(how);
            g_level_shapes = words.next() ? &level : nullptr;
            game_entities().m_scenario = &scenario;
            machine.ways[size_t(Way::kModelUpdater)] = words.next() ? &body.m_part : nullptr;
            const uint32_t shape = words.next();     // 0: it has no such collider; 1: a circle; 2: a box
            machine.ways[size_t(Way::kCollision)] = words.next() ? &its_part : nullptr;
            machine.ways[size_t(Way::kGrab)] = words.next() ? &its_grab : nullptr;
            hers.ways[size_t(Way::kGrab)] = &her_grab;
            row.m_kind = StringId(shape ? "absorptionvortex" : "head");
            reach.m_place = scale_matrix(1, 1, 1);
            reach.m_place.rows[0][3] = words.real(), reach.m_place.rows[1][3] = words.real(), reach.m_place.rows[2][3] = words.real();
            const float radius = words.real();
            if (shape == 2) {
                reach.m_shape = std::make_unique<BoxShape>();
            } else {
                auto circle = std::make_unique<CircleShape>();
                circle->m_radius = radius, reach.m_shape = std::move(circle);
            }
            reach.m_shape->m_place = scale_matrix(1, 1, 1);
            reach.m_shape->m_place.rows[0][3] = words.real();
            reach.m_bounds_are_old = true;
            machine.place.put_at(words.place()), hers.place.put_at(words.place());
            body.place([&] { return words.real(); });
        } else if (what == "goes_off_itself") {
            if (const uint32_t which = words.next(); which < bombs.size()) bombs[which]->its.m_went_off = true;
        } else if (what == "kinds") {
            kinds.m_kinds.clear();
            for (uint32_t left = words.next(); left; --left) kinds.m_kinds.emplace_back().m_action = StringId(words.text().c_str()), kinds.m_kinds.back().m_seconds = float(kinds.m_kinds.size());
        } else if (what == "things") {
            for (const auto& each : things) level.m_space.remove(*each);
            things.clear();
            for (uint32_t left = words.next(); left; --left) {
                Collider& its = *things.emplace_back(std::make_unique<Collider>());
                const uint32_t whose = words.next();
                its.m_whose = whose == 0 ? Whose::kNobodys : whose == 1 ? Whose::kLevels : Whose::kEntitys;
                its.m_part = whose < 2 ? nullptr : whose == 2 ? &other_part : whose == 3 ? &her_part : &nobodys_part;
                its.m_layers = uint16_t(words.next()), its.m8A = true;
                auto shape = std::make_unique<CircleShape>();
                its.m_place.rows[0][3] = words.real(), its.m_place.rows[1][3] = words.real(), shape->m_radius = words.real();
                its.m_shape = std::move(shape);
                level.m_space.add(its);
            }
        } else if (what == "circle") {               // which the other side asks for, so that both are told of the same
            Listener tells;
            tells.m_things = &things;
            level.m_space.test_shape(words.next(), *reach.m_shape, reach.m_place, &tells);
        } else if (what == "side") {
            machine.place.put_at(words.place());
            game_entities().m_player = EntityHandle(words.next() ? &hers : nullptr);
            hers.place.put_at(words.place());
            std::printf("%s\n", settings.action(machine).c_str());
        } else if (what == "begins") {
            vortex.m_done = 7;
            vortex.begins();
            std::printf("listens %d, %d\n", vortex.m_listened.get() != nullptr, vortex.m_done);
            shots();
        } else if (what == "ended") {
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            vortex.m_done = int32_t(words.next());
            const bool stays = vortex.action_ended(ended);
            std::printf("stays %d, %d\n", stays, vortex.m_done);
        } else if (what == "step") {
            const float delta = words.real();
            machine.ways[size_t(Way::kLife)] = words.next() ? &its_life : nullptr;
            for (size_t i = 0; i < bombs.size(); ++i) bombs[i]->its.m_hit = {}, bombs[i]->its.m_hit.m_damage = float(i + 10), bombs[i]->its.m_hit.m_kinds = kBomb;
            her_grab.m_state = CGrabComponent::State::kNone;
            g_game->m_change = PlayerChange::kNone;
            vortex.step(delta);
            shots();
            if (g_game->m_change != PlayerChange::kNone)
                std::printf("asks for Samus %d %d %d %s %d\n", g_game->m_change_to_place, g_game->m_change_is_forced, int(g_game->m_change_how), *g_game->m_change_action.c_str() ? g_game->m_change_action.c_str() : "-", g_game->m_change_tries_both);
            if (her_grab.m_state == CGrabComponent::State::kIsAsked) std::printf("takes hold with %s %d of it %d\n", her_grab.m_grab.m_action.c_str(), int(her_grab.m_grab.m_seconds), her_grab.m_asked.get() == &machine);
        } else if (what == "ends") {
            vortex.ends();
            std::printf("listens %d\n", vortex.m_listened.get() != nullptr);
            shots();
        } else if (what == "grabbed") {
            game_entities().m_player = EntityHandle(words.next() ? &hers : nullptr);
            hers.ways[size_t(Way::kLife)] = words.next() ? &her_life : nullptr;
            CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_grab = words.real();
            ai.happened(158, nullptr);
        }
        std::erase_if(game_entities().m_going, [](const auto&) { return true; });
        std::puts(".");
        std::fflush(stdout);
    }
}
