// The Metroid Queen's mouth, on the requests of tests/world/queen_mouth.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/melee_camera.h"
#include "game/camera/queen_camera.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/queen_ai.h"
#include "game/world/special_energy_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};

const CEntity* queen = nullptr;

struct HerLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        std::printf("hit %x %x %d%d by her %d %s\n", bits(hit.m_damage), hit.m_kinds, hit.m_without_reaction, hit.m_without_turn, hit.m_by == queen, hit.m_damage_name.c_str());
        return HitResult::kNoHarm;
    }
};
struct Ability : CAbility {                          // nothing is shown and no script hears of it
    Ability(const AbilityKind& kind) : CAbility(kind) {
        for (uint32_t each = kLocked; each < kNoState; ++each) m_states.add({each, nullptr, nullptr, nullptr});
        ask(kReady);
    }
};
const AbilityKind kKinds[] = {{StringId("ScanningPulse"), StringId()}, {StringId("PhaseDisplacement"), StringId()}, {StringId("EnergyShield"), StringId()}};

bool plays(const char* name, uint32_t flags, float seconds) { return std::printf("plays %s %x %x\n", name, flags, bits(seconds)), true; }

}  // namespace

bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return plays(name, flags, -1); }
bool msr::game::start_action(const CEntity&, const ActionAsked& asked) { return plays(asked.name.c_str(), 0, asked.seconds); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    lua::hooks.print = [](const char* text) { std::fputs(text, stdout); };
    lua::g_state = lua::new_state();
    lua::open_libraries(lua::g_state);
    if (luaL_dostring(lua::g_state, "CurrentScenario = {LaunchQueenSpitCutscene = function() print('calls CurrentScenario.LaunchQueenSpitCutscene') end}")) return 1;

    CEntity &entity = *new CEntity, &samus = *new CEntity, &inside = *new CEntity, &filmed = *new CEntity, &bomb = *new CEntity;
    queen = &entity;
    auto& settings = *new CCharClassQueenAIComponent;
    auto& life = *new HerLife;
    auto& input = *new CInputComponent;
    auto& colliders = *new CCollisionComponent;
    auto& abilities = *new CAbilityComponent;
    auto& says = *new CCharClassAbilityComponent;
    says.name = StringId("ABILITY");
    abilities.settings = &says;
    auto& aeion = *new CSpecialEnergyComponent;
    auto& its = *new CCharClassComponent;
    its.name = StringId("SPECIALENERGY");
    aeion.settings = &its;
    for (const AbilityKind& each : kKinds) abilities.m_abilities.push_back(std::make_unique<Ability>(each)), abilities.m_abilities.back()->m_part = &abilities;
    abilities.m_can_be_used = true;
    entity.ways[size_t(Way::kCollision)] = &colliders, entity.ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    colliders.entity = &entity;
    for (CComponent* const each : std::initializer_list<CComponent*>{&life, &input, &abilities, &aeion}) each->entity = &samus;
    samus.ways[size_t(Way::kLife)] = &life, samus.ways[size_t(Way::kInput)] = &input;
    auto& camera = *new CCameraComponent;
    auto& watches = *new CQueenGrappleCameraCtrl;
    auto& blow = *new CSynchronizedBlockCameraCtrl;
    watches.m_name = StringId("QUEENGRAPPLE"), blow.m_name = StringId("SYNCRONIZEDBLOCK");
    watches.m_enabled = false;                       // so that it isn't begun
    camera.m_controllers.append(&watches), camera.m_controllers.append(&blow);
    camera.entity = &filmed, filmed.ways[size_t(Way::kCamera)] = &camera;
    game_entities().m_stepped.m_entities.append(&filmed);

    CQueenAIComponent* ai = nullptr;
    CMorphBallMovement* ball = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "numbers") {
            settings.m_shows_pull = words.next();
            for (float* const each : {&settings.m_most_grappled, &settings.m_most_stun_damage, &settings.m_most_stunned, &settings.m_inside_damage_every, &settings.m_most_inside, &CTunableCharClassAttackComponent::s_tunable.queen_inside}) *each = words.real();
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "new") {
            ai = new CQueenAIComponent;
            ai->take_settings(&settings, false);
            ai->entity = &entity, entity.ways[size_t(Way::kAI)] = ai;
            ai->m_inside = EntityHandle(&inside);
            ball = new CMorphBallMovement;
            ball->entity = &samus;
            ball->m_comes_down = 0;
            colliders.is_enabled = true, inside.on = false;
            watches.m_queen = EntityHandle(), watches.m_is_over = false, blow.m_time_left = 0;
            abilities.m_chosen = nullptr;
            for (const auto& each : abilities.m_abilities) each->make_available(true), each->m_is_on = each->m_can_be_chosen = true;
            inside.put_at({0, 0, 0}), inside.face({0, 0, 0});
            samus.put_at({0, 0, 0}), samus.face({0, 0, 0});
            input.ignore_nothing();
        } else if (what == "stands") {
            entity.place.put_at(words.place()), samus.place.put_at(words.place());
            const uint32_t who = words.next();
            ball->in_air = words.next();
            life.m_most = 99, life.set_life(words.real(), false);
            g_game->m_power_bomb = words.next() ? Handle<CEntity>(&bomb) : Handle<CEntity>();
            filmed.ways[size_t(Way::kCamera)] = words.next() ? &camera : nullptr;
            ai->m_stun_damage = words.real(), ai->m_ahead = int32_t(words.next());
            game_entities().m_player = who & 1 ? EntityHandle(&samus) : EntityHandle();
            game_entities().m_second_player = who & 2 ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kMorphBallMovement)] = who & 2 ? ball : nullptr;
            watches.m_queen = EntityHandle(), watches.m_is_over = false, blow.m_time_left = 1;
        } else if (what == "abilities") {
            samus.parts.clear();
            if (words.next()) samus.parts.append(&abilities), samus.parts.append(&aeion);
            const uint32_t which = words.next();
            abilities.m_chosen = which ? abilities.m_abilities[which - 1].get() : nullptr;
            aeion.m_amount = words.real();
            const uint32_t on = words.next();
            for (uint32_t i = 0; i < 3; ++i) abilities.m_abilities[i]->m_is_on = on >> i & 1;
            ball->moves_as = BallWay(words.next());
            input.ignore_nothing();
        } else if (what == "pull") {
            ai->pull_begins(samus);
        } else if (what == "stage") {
            const int32_t stage = int32_t(words.next());
            ai->pulled(samus, stage, int32_t(words.next()));
        } else if (what == "ends") {
            ai->pull_ends(samus, words.next());
        } else if (what == "push") {
            const float seconds = words.real();
            float across = words.real();
            ai->push_away(seconds, samus, across);
            std::printf("pushed %x\n", bits(across));
        } else if (what == "takes") {
            ai->takes_in();
        } else if (what == "lets") {
            ball->hold_inside(nullptr);
        } else if (what == "step") {
            ai->m_states.step(*ai, words.real());
        }
        const auto put = [](const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); };
        std::printf("is %u left %x drags %d %x hurts %x in %x ahead %d camera %d %x %d solid %d inside %d", ai->m_states.soon(), bits(ai->m_state_left), ai->m_drags, bits(ai->m_dragged_for), bits(ai->m_hurts_in), bits(ai->m_inside_for),
                    ai->m_ahead, watches.m_is_over, bits(blow.m_time_left), watches.m_queen.get() == &entity, colliders.is_enabled, inside.on);
        put(inside.place.place()), put(inside.place.angles());
        std::printf("\nball %d %d%d down %x at", ball->is_inside_queen(), ball->m_was_in, ball->m_is_led_in, bits(ball->m_comes_down));
        put(samus.place.place()), std::printf(" turned"), put(samus.place.angles());
        std::printf(" ignores %d rolls %d chosen '%s' before '%s'", input.m_ignored.anything(), ball->moves_as == BallWay::kRolls, abilities.m_chosen ? abilities.m_chosen->m_kind->m_name.c_str() : "", ball->m_ability_before.c_str());
        const char* const names[] = {"scan", "slow", "armor"};
        for (uint32_t i = 0; i < 3; ++i) std::printf(" %s %d%d%d", names[i], abilities.m_abilities[i]->m_can_be_chosen, abilities.m_abilities[i]->m_is_available, abilities.m_abilities[i]->m_is_on);
        std::puts("\n."), std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
