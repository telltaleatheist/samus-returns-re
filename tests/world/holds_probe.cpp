// The part by which one entity holds another, on the requests of tests/world/holds.py, which has the original's side. stdin: a request to a line, its parts apart by tabs; stdout: what is told and kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/drawer.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/ability.h"
#include "game/world/ability_component.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/baby_creation.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"
#include "game/world/zeta_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Character : CCharacterMovement {
    void round_done(const MoveRound&) override {}
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};
struct Between : CComponent {};

ActionGroup actions{StringId("Default")};
ActionSet* the_set = nullptr;
AnimationTreeFile tree_file{StringId("one")};
Collider collider;

struct Ability : CAbility {                          // nothing is shown and no script hears of it
    Ability(const AbilityKind& kind, bool on) : CAbility(kind) {
        for (uint32_t each = kLocked; each < kNoState; ++each) m_states.add({each, nullptr, nullptr, nullptr});
        ask(kReady);
        m_is_on = on;
    }
};
const AbilityKind kKinds[] = {{StringId("PhaseDisplacement"), StringId()}, {StringId("ScanningPulse"), StringId()}, {StringId("EnergyShield"), StringId()}, {StringId("EnergyWave"), StringId()}};
CAbilityComponent* the_abilities = nullptr;

void give_abilities(CEntity& whom, uint32_t there, uint32_t on, uint32_t chosen, float amount) {
    static auto& says = *new CCharClassAbilityComponent;
    static auto& energy = *new CCharClassComponent;
    says.name = StringId("ABILITY"), energy.name = StringId("SPECIALENERGY");
    auto& abilities = *new CAbilityComponent;                // these stay
    auto& aeion = *new CSpecialEnergyComponent;
    abilities.settings = &says, aeion.settings = &energy, abilities.entity = aeion.entity = &whom;
    for (uint32_t i = 0; i < 4; ++i) {
        if (!(there >> i & 1)) continue;
        abilities.m_abilities.push_back(std::make_unique<Ability>(kKinds[i], on >> i & 1));
        abilities.m_abilities.back()->m_part = &abilities;
        if (chosen == i + 1) abilities.m_chosen = abilities.m_abilities.back().get();
    }
    abilities.m_can_be_used = false, aeion.m_amount = amount;   // so they need no tanks
    whom.parts.append(&abilities), whom.parts.append(&aeion);
    the_abilities = &abilities;
}

struct One {
    One(int number, const std::vector<std::string>& given, size_t from, bool samus) {
        const auto whole = [&](size_t i) { return uint32_t(std::stoul(given.at(from + i), nullptr, 16)); };
        const auto real = [&](size_t i) { return std::bit_cast<float>(whole(i)); };
        entity.name = StringId(number ? "thing" : "Samus");
        entity.on = true, entity.waits_for_group = false;
        entity.place.take_angles({0, real(2), 0});
        entity.put_at({real(0), real(1), 0});
        entity.seconds_left = whole(3) ? 1.0f : -1.0f;
        life.m_state = CLifeComponent::State(whole(4));
        model.entity = &entity, model.m_floor = real(9), entity.ways[size_t(Way::kModelUpdater)] = &model;
        animation.entity = &entity, animation.m_actions = &actions;
        entity.ways[size_t(Way::kAnimation)] = &animation;
        animation.m_tree = new AnimationTree(tree_file);
        animation.m_tree->belong_to(entity);
        grab.entity = &entity, grab.m_link = CGrabComponent::Link(whole(8)), entity.ways[size_t(Way::kGrab)] = &grab;
        if (whole(4)) entity.ways[size_t(Way::kLife)] = &life;
        if (const uint32_t kind = whole(5)) {
            if (kind == 1) movement = std::make_unique<CMovementComponent>();
            else movement = std::make_unique<Character>();
            if (auto* const its = dynamic_cast<CCharacterMovement*>(movement.get())) its->stopping = 9, its->stopping_too = 0x55, its->m_usual = kind > 2 ? &collider : nullptr;
            movement->entity = &entity, movement->push = {real(10), real(11), 0}, movement->push_leaves = {0, 0, 0}, movement->push_seconds = real(12);
            entity.ways[size_t(Way::kMovement)] = movement.get();
        }
        script.m_name.set(number ? "S1" : "S0"), script.entity = &entity;
        if (whole(6)) entity.ways[size_t(Way::kScript)] = &script;
        between.entity = &entity;
        if (whole(7)) entity.ways[size_t(Way::kInterpolation)] = &between;
        play(given.at(from + 13));
        if (samus) {
            her = std::make_unique<CSamusMovement>();
            her->entity = &entity, entity.ways[size_t(Way::kSamusMovement)] = her.get();
            her->m_hears.m_messages.resize(2);
        }
    }
    ~One() { entity.ways.fill(nullptr); }
    void play(const std::string& name) { animation.play(StringId(name.c_str()), -1.0f, kAgain); }

    CEntity entity;
    CAnimationComponent animation;
    CModelUpdaterComponent model;
    CGrabComponent grab;
    Life life;
    Between between;
    CScriptComponent script;
    std::unique_ptr<CMovementComponent> movement;
    std::unique_ptr<CSamusMovement> her;
};

struct Level {
    explicit Level(const std::vector<std::string>& given) : ones{One(0, given, 4, given[1] == "1"), One(1, given, 18, false)} {
        auto& all = game_entities().m_stepped.m_entities;
        all.clear();
        for (int i = 0; i < 4; ++i) {
            CEntity& its = i < 2 ? ones[i].entity : by[i - 2];
            if (i > 1) {
                its.name = StringId(i == 2 ? "by2" : "by3"), its.on = true, its.waits_for_group = false;
                const std::string& kind = given[size_t(i)];
                models[i - 2].entity = &its, models[i - 2].is_enabled = kind == "1";
                if (kind != "2") its.ways[size_t(Way::kModelUpdater)] = &models[i - 2];
            }
            if (std::stoul(given[32], nullptr, 16) == size_t(i) && i < 2) {
                auto zeta = std::make_unique<CZetaAIComponent>();
                const auto real = [&given](size_t which) { return std::bit_cast<float>(uint32_t(std::stoul(given[which], nullptr, 16))); };
                zeta->m_arena.least.x = real(33), zeta->m_arena.most.x = real(34);
                minds[i] = std::move(zeta);
            } else {
                minds[i] = std::make_unique<CAIComponent>();
            }
            minds[i]->entity = &its, minds[i]->is_enabled = true, its.ways[size_t(Way::kAI)] = minds[i].get();
            all.append(&its);
        }
        g_game->m_ai_is_on = false;
        g_drawer->m_slanted_view = std::bit_cast<float>(uint32_t(std::stoul(given[36], nullptr, 16)));
        if (std::stoul(given[35], nullptr, 16)) {
            of_baby.name = StringId("BABYHATCHLINGCREATION"), has_baby.settings = &of_baby, has_baby.entity = &ones[0].entity, has_baby.m_baby = EntityHandle(&by[0]);
            ones[0].entity.parts.append(&has_baby);
            game_entities().m_first_player = EntityHandle(&ones[0].entity);
        }
    }
    ~Level() {
        game_entities().m_first_player = {}, has_baby.m_baby = {};
        for (One& each : ones) each.entity.parts.clear();
        the_abilities = nullptr;
        game_entities().m_stepped.m_entities.clear();
        for (CEntity& each : by) each.ways.fill(nullptr);
    }
    One ones[2];
    CEntity by[2];
    CCharClassComponent of_baby;
    CBabyHatchlingCreationComponent has_baby;
    CModelUpdaterComponent models[2];
    std::unique_ptr<CAIComponent> minds[4];
};

std::string who(const Level& level, const EntityHandle& which) {
    const CEntity* const its = which.get();
    return !its ? "-" : its == &level.ones[0].entity ? "0" : "1";
}

void show(Level& level) {
    for (One& one : level.ones) {
        const CGrabComponent& part = one.grab;
        const Grab& its = part.m_grab;
        std::printf("part %u %s %s %s %u '%s' '%s' %x %d %d %d %d %d %u %x %x %x %x %x %x %x %x\n", unsigned(part.m_state), who(level, part.m_holder).c_str(), who(level, part.m_target).c_str(), who(level, part.m_asked).c_str(), unsigned(its.m_leads),
                    its.m_action.c_str(), its.m_target_action.c_str(), bits(its.m_seconds), its.m_level_with, its.m_not_by_melee, its.m_turns, its.m_ends_shots, its.m18, unsigned(part.m_joins), bits(part.m_joins_seconds), bits(part.m_joins_from.x),
                    bits(part.m_joins_from.y), bits(part.m_joins_from.z), bits(part.m_joins_lasts), bits(part.m_free_seconds), bits(part.m_push), bits(part.m_push_for));
        const auto& playing = one.animation.m_tree->m_animated[0]->m_playing;
        std::printf("plays %s %x %d\n", playing.m28 ? playing.m28->name.c_str() : "-", bits(playing.m10), playing.m04 < 0);
        const ObjectPlace& place = one.entity.place;
        std::printf("at %u", place.m_known);
        for (int i = 0; i < 16; ++i)
            if (place.m_known & 4 || (i % 4 == 3 && i < 12)) std::printf(" %x", bits(place.m_matrix.rows[i / 4][i % 4]));
        if (place.m_known & 1) std::printf(" by %x %x %x", bits(place.m_angles.x), bits(place.m_angles.y), bits(place.m_angles.z));
        std::puts("");
        if (const CMovementComponent* const moves = one.movement.get()) std::printf("moves %d %x %x %x %x", moves->is_enabled, bits(moves->look.x), bits(moves->look.y), bits(moves->look.z), bits(moves->push_seconds));
        else std::printf("moves -");
        if (one.entity.way(Way::kInterpolation)) std::printf(" between %d", one.between.is_enabled);
        else std::printf(" between -");
        std::printf(" slanted %x %x\n", bits(one.grab.m_slanted_view_before), bits(g_drawer->m_slanted_view));
    }
    if (the_abilities) {
        std::printf("abilities ");
        for (size_t i = 0; const auto& each : the_abilities->m_abilities) std::printf("%s%d%d%d", i++ ? " " : "", each->m_is_available, each->m_can_be_chosen, each->m_is_on);
        std::printf(" '%s' ", the_abilities->m_chosen ? the_abilities->m_chosen->m_kind->m_name.c_str() : "");
    }
    for (const One& one : level.ones) std::printf("'%s' %d ", one.grab.m_ability_before.c_str(), one.grab.keeps_from_charging());
    if (const CSamusMovement* const her = level.ones[0].her.get()) std::printf("samus %d %zu ", her->hears_nothing, her->m_hears.m_messages.size());
    std::printf("minds");
    for (const auto& each : level.minds) std::printf(" %d", each->is_enabled);
    std::printf(" %d\n", g_game->m_ai_is_on);
}

void add_calls(lua_State* L, const char* table) {
    lua_newtable(L);
    for (const char* const function : {"OnStartGrab", "OnGrabbedBy", "OnEndGrab", "OnEndGrabbedBy"}) {
        lua_pushfstring(L, "%s %s", table, function);
        lua_pushcclosure(L, [](lua_State* state) {
            std::printf("%s", lua_tostring(state, lua_upvalueindex(1)));
            for (int i = 1; i <= lua_gettop(state); ++i)
                if (lua_type(state, i) == LUA_TSTRING) std::printf(" %s", lua_tostring(state, i));
            std::puts("");
            return 0;
        }, 1);
        lua_setfield(L, -2, function);
    }
    lua_setglobal(L, table);
}

}  // namespace

struct Shows : CCameraCtrl { void jump_next() override { std::puts("the camera jumps"); } };

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only one number of it is looked at
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_free_camera_step = 1.0f / 32;
    static GameClock clock;
    g_clock = &clock;
    lua::g_state = lua::new_state();
    add_calls(lua::g_state, "S0"), add_calls(lua::g_state, "S1");
    LevelShapes nothing;
    g_level_shapes = &nothing;
    collider.m_shape = std::make_unique<CapsuleShape>();
    the_set = new ActionSet(StringId("FullBody"), 16, &actions);
    actions.sets.add(StringId("FullBody"), the_set);
    tree_file.root = StringId("FullBody"), tree_file.animated = 1;
    tree_file.nodes.emplace_back().name = StringId("FullBody"), tree_file.nodes.back().type = StringId("CSimpleSkeletalAnimationNode");
    ScenarioEntities entities(game_entities());
    CEntity eye;
    auto* const camera = new CCameraComponent;           // it stays, as its end asks for more than there is here
    camera->m_at_play.append(new Shows), eye.ways[size_t(Way::kCamera)] = camera;
    game_entities().m_waiting.push_back(&eye);
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> given;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) given.push_back(word);
        const std::string& what = given[0];
        const auto number = [&given](size_t i) { return uint32_t(std::stoul(given.at(i), nullptr, 16)); };
        const auto real = [&number](size_t i) { return std::bit_cast<float>(number(i)); };
        if (what == "action") {
            auto* const its = new Action(1);
            its->set = the_set, its->name = StringId(given[1].c_str()), its->frames = number(2), its->seconds = real(3);
            its->m04 = number(4) ? Action::kRepeats : Action::kStays;
            for (size_t i = 5; i < given.size(); ++i) {
                ActionCall& call = its->calls.emplace_back();
                call.name = StringId(given[i].c_str()), call.whole = true, call.spans.emplace_back();
            }
            the_set->actions.add(its->name, its);
            std::puts("."), std::fflush(stdout);
            continue;
        }
        if (what == "new") level.reset(), level = std::make_unique<Level>(given);
        else if (what == "ask") {
            const uint32_t which = number(1);
            Grab its;
            its.m_leads = Grab::Leads(number(2)), its.m_action = StringId(given[3].c_str());
            if (given[4] != "-") its.m_target_action = StringId(given[4].c_str());
            its.m_seconds = real(5), its.m_turns = number(6), its.m_ends_shots = number(7), its.m18 = number(8);
            level->ones[which].grab.ask(its, level->ones[1 - which].entity);
        } else if (what == "abilities") give_abilities(level->ones[number(1)].entity, number(2), number(3), number(4), real(5));
        else if (what == "choose") the_abilities ? the_abilities->choose_if_there(StringId(given[1].c_str())) : void();
        else if (what == "step") level->ones[number(1)].grab.step(real(2));
        else if (what == "renew") level->ones[number(1)].grab.renew();
        else if (what == "off") level->ones[number(1)].grab.left(entities);
        else if (what == "pushes") {
            NamedValues its;
            for (size_t i = 0; i < 2; ++i) {
                const std::string& kind = given[3 + 2 * i];
                const uint32_t name = name_hash(i ? "OffsetX" : "Time");
                if (kind == "f") its.set(name, real(4 + 2 * i));
                if (kind == "i") its.set(name, int32_t(number(4 + 2 * i)));
            }
            level->ones[number(1)].grab.happened(int16_t(number(2)), its);
        } else if (what == "plays") level->ones[number(1)].play(given[2]);
        show(*level);
        std::puts("."), std::fflush(stdout);
    }
}
