// The platform that goes down under the player, on the requests of tests/world/platforms.py, which has the original's side. stdin: a request to a line, its parts apart by tabs; stdout: what it does and
// keeps, and a line with a dot.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/smart_object.h"
#include "game/world/usable_component.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kActions[] = {"press", "pressed", "release", "released"};
constexpr const Texture* kNoPictures[3]{};
const char* const kFinished = "entity_LE_Platform_finished";
std::set<std::string> g_plays;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Usable : CUsableComponent {
    bool may = false;
    bool may_be_used() const override { return may; }
    void prepare_use(CEntity&) override { std::puts("prepare"); }
    bool use(CEntity*) override { return std::puts("use"), true; }
    bool leave(CEntity*, const String& to) override { return std::printf("leave '%s'\n", to.c_str()), true; }
    void set_found(bool on) { m_was_found = on; }
};

struct Movement : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void round_done(const MoveRound&) override {}
    void let_run(bool) override {}
    void landed() override {}
    using CPlayerMovement::stand_on;
};

struct Updater : CComponent {
    DrawnModel model;
    DrawnModel* drawn_model() override { return &model; }
};

// One that plays an action, in a tree of its own.
struct Tree {
    explicit Tree(CAnimationComponent& of) : its(of), tree(file) {
        node.m_runs = true, node.m_playing.m28 = &action;
        tree.m_animated = {&node};
        tree.m_named.push_back(std::make_unique<AnimationTree::Named>(AnimationTree::Named{{&node}, StringId("FullBody")}));
        its.m_tree = &tree;
    }
    ~Tree() { its.m_tree = nullptr, tree.m_animated.clear(), tree.m_named.clear(), node.m_playing.m28 = nullptr; }
    CAnimationComponent& its;
    AnimationTreeFile file{StringId("t")};
    AnimationTree tree;
    Action action{0};
    CAnimatedNode node;
};

struct Level {
    Level() {
        for (CEntity* const each : {&player, &thing, &other}) each->on = true;
        thing.parts.append(&platform), platform.settings = &smart_its, smart_its.name = StringId("SMARTOBJECT");
        thing.name = StringId("LE_Platform"), other.name = StringId("other");
        platform.entity = &thing, usable.entity = &other, usable.settings = &usable_its, usable_its.name = StringId("USABLE");
        other.parts.append(&usable);
        for (auto [entity, animation] : {std::pair{&player, &animations[0]}, std::pair{&thing, &animations[1]}}) entity->ways[size_t(Way::kAnimation)] = animation, animation->entity = entity;
        thing.ways[size_t(Way::kCollision)] = &colliders, colliders.entity = &thing, colliders.m_in_space = true;
        for (const char* const kind : {"smartobject", "other"}) {
            ColliderRow& row = colliders.m_rows.emplace_back();
            row.m_kind = StringId(kind);
            row.m_collider = std::make_unique<Collider>();
            row.m_collider->m_layers = std::string(kind) == "other";
            row.m_collider->m_part = &colliders, row.m_collider->m_name = StringId(kind);
            auto shape = std::make_unique<BoxShape>();
            shape->m_least = {-120, -10}, shape->m_most = {120, 20};
            row.m_collider->m_shape = std::move(shape);
        }
        thing.ways[size_t(Way::kFX)] = &effects, effects.entity = &thing, effects.is_enabled = true;
        CFXComponent::Kept& kept = effects.m_kept.emplace_back();
        kept.m_effect = &dust, kept.m_name = StringId("dust");
        dust.m_object.m_on = false;
        thing.ways[size_t(Way::kModelUpdater)] = &updater, updater.entity = &thing;
        for (auto& row : from.colors.mix) std::copy_n(std::array{0.25f, 0.5f, 0.75f, 1.0f}.data(), 4, row);
        for (int i = 0; i < 3; ++i) model.m_materials.emplace_back(from, kNoPictures);
        updater.model.m_drawn = &model;
        auto own = std::make_unique<BoxShape>();
        hers = own.get(), collider.m_shape = std::move(own);
        movement.entity = &player, movement.m_usual = &collider;
        player.ways[size_t(Way::kMovement)] = &movement;
        input.entity = &player, player.ways[size_t(Way::kInput)] = &input;
        scenario.m_actors.push_back(EntityHandle(&other)), thing.listed_by = &scenario;
    }
    ~Level() {
        updater.model.m_drawn = nullptr, effects.m_kept.clear(), other.parts.clear(), thing.parts.clear();
        for (CEntity* const each : {&player, &thing, &other}) each->ways.fill(nullptr);
        game_entities().m_player = {}, game_entities().m_second_player = {};
    }

    CEntity player, thing, other;
    CAnimationComponent animations[2];
    Tree players_tree{animations[0]}, tree{animations[1]};
    CCollisionComponent colliders;
    CFXComponent effects;
    HeldEffect dust;
    resource::ModelMaterial from{};
    ModelObject model;
    Updater updater;
    Collider collider;
    BoxShape* hers;
    Movement movement;
    CInputComponent input;
    CCharClassComponent usable_its, smart_its;
    ScenarioEntities scenario{game_entities()};
    Usable usable;
    CWeightActivatedPlatformSmartObjectComponent platform;
};

void keep(uint32_t value) {
    NamedValues& kept = g_game->m_board.section(section_of_level()).values;
    kept.~NamedValues(), new (&kept) NamedValues;
    if (value < 2) g_game->m_board.set(section_of_level(), StringId(kFinished), value == 1);
}

// What is to be said after all it keeps.
std::string obey(Level& level, const std::vector<std::string>& given) {
    const std::string& what = given[0];
    const auto number = [&given](size_t i) { return uint32_t(std::stoul(given.at(i), nullptr, 16)); };
    const auto real = [&number](size_t i) { return std::bit_cast<float>(number(i)); };
    auto& platform = level.platform;
    CEntity &player = level.player, &thing = level.thing;
    if (what == "around") {
        game_entities().m_player = number(1) ? EntityHandle(&player) : EntityHandle();
        game_entities().m_second_player = number(2) ? EntityHandle(&player) : EntityHandle();
        player.place.m_matrix.rows[0][3] = real(3), player.place.m_matrix.rows[1][3] = real(4);
        level.hers->m_least = {0, 0}, level.hers->m_most = {real(5), real(6)};
        player.ways[size_t(Way::kSamusMovement)] = number(7) ? &level.movement : nullptr;
        level.movement.real_speed.x = real(8);
        level.usable.may = number(9), level.usable.set_found(number(10));
        g_plays.clear();
        for (size_t i = 0; i < std::size(kActions); ++i)
            if (number(11) >> i & 1) g_plays.insert(kActions[i]);
        level.tree.node.m_playing.m14 = int32_t(number(12)), level.tree.action.frames = number(13);
        level.players_tree.action.m04 = uint8_t(number(14)), level.players_tree.action.seconds = real(15), level.players_tree.node.m_playing.m10 = real(16), level.players_tree.node.m_runs = number(17);
        level.input.m_is_deaf = level.input.m_ignores_all = number(18);
        thing.place.m_matrix.rows[0][3] = real(19), thing.place.m_matrix.rows[1][3] = real(20);
        platform.m_wait = real(21);
    } else if (what == "link") platform.m_usable_name = StringId("other");
    else if (what == "make") platform.pre_begin_play();
    else if (what == "begin") keep(number(1)), platform.begin_play();
    else if (what == "reset") keep(number(1)), platform.player_is_reset(g_game->m_board);
    else if (what == "step") platform.step(real(1));
    else if (what == "event") level.smart_its.name = StringId(number(2) ? "SMARTOBJECT" : "OTHER"), level.movement.happened(int16_t(number(1)));
    else if (what == "stood" || what == "met") {
        Collider which;
        which.m_name = StringId(number(1) == 1 ? "other" : "smartobject"), which.m_part = number(1) == 2 ? nullptr : &level.colliders;
        if (what == "stood") return platform.stood_on(which) ? " 1" : " 0";
        level.smart_its.name = StringId(number(2) ? "SMARTOBJECT" : "OTHER");
        level.movement.stand_on(number(1) < 3 ? &which : nullptr);
    } else if (what == "start") {
        MemoryStream values;
        const std::string text = given.size() > 1 ? given[1] : "";
        if (text != "-") values.write(text.c_str(), uint32_t(text.size() + 1));
        values.move_to(0);
        platform.start_use(values);
    } else if (what == "ready") platform.player_is_ready();
    else if (what == "found") platform.usable_was_found();
    else if (what == "finish") platform.finish();
    return "";
}

}  // namespace

// In place of the game's, which would need the actions of a file.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char* name) { return g_plays.contains(name); }
bool start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("play '%s' %u\n", name, flags), true; }
bool has_action(const CEntity&, const char*) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_change_action) StringId;
    new (&g_game->m_level) String;
    new (&g_game->m_scenario) String;
    game_entities().m_player_is_stepping = true;       // so that Samus is only asked for
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> given;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) given.push_back(word);
        ++g_step_count;
        g_game->m_change = PlayerChange::kNone;
        std::string answer;
        if (given[0] == "new") keep(2), level.reset(), level = std::make_unique<Level>();
        else level->input.m_deaf_seconds = 0, answer = obey(*level, given);
        const auto& platform = level->platform;
        const auto& dust = dynamic_cast<const EffectInPass&>(level->dust.m_object);
        std::printf("state %u %x dust %d %d follows %d at %x deaf %x change %d", platform.state(), bits(platform.m_stood_for), dust.m_on, dust.m_off_at_end, level->colliders.m_follows,
                    bits(level->colliders.m_rows[1].m_collider->m_place.rows[0][3]), bits(level->input.m_deaf_seconds), int(g_game->m_change));
        if (g_game->m_change != PlayerChange::kNone) std::printf(" %d %d %d '%s' %d", g_game->m_change_to_place, g_game->m_change_is_forced, int(g_game->m_change_how), g_game->m_change_action.c_str(), g_game->m_change_tries_both);
        bool value = false;
        std::printf(" linked %d belongs %d kept %s uses %d%s\ncolors", bool(platform.m_usable), bool(level->usable.m_belongs_to), !g_game->m_board.get(section_of_level(), StringId(kFinished), &value) ? "-" : value ? "1" : "0", bool(level->movement.m_uses), answer.c_str());
        for (const auto [material, which] : {std::pair{0, 0}, std::pair{2, 1}})
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(level->model.m_materials[size_t(material)].m_mix[which][i]));
        std::puts("\n.");
        std::fflush(stdout);
    }
}
