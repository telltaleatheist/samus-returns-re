// When a blob thrower lets a swarm out, on the requests of tests/world/blob_thrower_attack.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_model.h"
#include "game/graphics/screen_point.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/blob_thrower_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity_lists.h"
#include "game/world/item_life.h"
#include "game/world/model_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/player_movement.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/wallfire_ball.h"

namespace {

bool seen = false, attacks = false;

// The file of an actor without parts.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0}), put(int32_t{0});
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

}  // namespace

// In place of the game's, which would need the actions of a file, a camera and a model.
bool msr::game::action_has(const CEntity& of, const char* tag) { return of.way(Way::kAnimation) && attacks && std::string(tag) == "Attack"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity& of, const char* name, uint32_t flags, int32_t) {
    return of.way(Way::kAnimation) && (std::printf("plays '%s' %x %u\n", name, bits(-1), flags), true);
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3&) { return seen; }
HeldModel::~HeldModel() = default;
void HeldModel::show_part(const StringId& name, bool shown) { std::printf("'%s' %d\n", name.c_str(), shown); }
HeldModel* msr::game::make_held_model(const StringId&, const StringId&) { return new HeldModel; }
HeldModel* msr::game::hold_model(resource::Resource*) { return nullptr; }

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = lua::new_state();                 // what is made collects its garbage
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    (new ActorClasses(files))->load(StringId("bees"), "memory:bees");

    CEntity &entity = *new CEntity, &hers = *new CEntity, &points = *new CEntity, &groups = *new CEntity;   // these stay to the end
    entity.name = StringId("it"), points.name = StringId("its point");
    static constexpr const char* kActions[] = {"attack", "relax"};
    auto& actions = *new ActionGroup(StringId("Default"));
    fill(actions, kActions);
    Player& plays = *new Player(entity, "", actions);
    plays.component.find_action(StringId("FullBody"), StringId("attack"), false);
    auto& settings = *new CCharClassBlobThrowerAIComponent;
    settings.set_defaults(), settings.add_attacks();
    auto& ai = *new CBlobThrowerAIComponent;
    ai.take_settings(&settings, false);
    ai.entity = &entity, ai.m_attack.m_entity = &entity;
    ai.m1A0 = true, ai.m_on_screen_for = 9, ai.m2C4 = ai.m2C8 = ai.m2CC = ai.m_electrified_for = 9, ai.m_reached = true;
    CAttack& attack = ai.m_attack;
    auto& paused = *new CAIAttackComponent;          // while it pauses no attack may begin
    paused.entity = &entity, paused.mD8 = 1;
    auto& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = new HeldModel;
    auto& life = *new CItemLifeComponent;
    life.entity = &entity;
    CCharClassComponent of_point, of_group;
    of_point.name = StringId("SPAWNPOINT"), of_group.name = StringId("SPAWNGROUP");
    auto* const point = new CSpawnPointComponent;
    auto* const group = new CSpawnGroupComponent;
    point->settings = &of_point, group->settings = &of_group;
    points.add(std::unique_ptr<CComponent>(point)), groups.add(std::unique_ptr<CComponent>(group));
    game_entities().m_stepped.add(points.name, &points);
    game_entities().m_player = EntityHandle(&hers);

    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        entity.ways = {};
        entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kAnimation)] = &plays.component, entity.ways[size_t(Way::kLife)] = &life;
        const auto stand = [&] {
            const Vector3 at = in.vector();
            entity.place = {}, entity.place.put_at(at), hers.place = {}, hers.place.put_at({in.real(), 0, 0});
        };
        if (what == "begins") {
            static const StringId kPeaceful("bPeaceful");
            settings.m_between_swarms = in.real();
            const uint32_t has = in.next();
            const bool value = in.next();
            if (!in.next()) entity.ways[size_t(Way::kModelUpdater)] = nullptr;
            ai.m_values.clear();
            if (has == 1) ai.m_values.set(CAIComponent::section(), kPeaceful, value);
            if (has == 2) ai.m_values.set(CAIComponent::section(), kPeaceful, int32_t(value));
            ai.m_without = 7;
            ai.begin_play();
            std::printf("without %x\n", bits(ai.m_without));
        } else if (what == "may") {
            attacks = in.next();
            if (!in.next()) entity.ways[size_t(Way::kAIAttack)] = &paused;
            const uint32_t kind = in.next();
            static CAIComponent other;
            other.entity = &entity;
            entity.ways[size_t(Way::kAI)] = kind == 0 ? nullptr : kind == 1 ? static_cast<CComponent*>(&ai) : &other;
            if (!in.next()) entity.ways[size_t(Way::kAnimation)] = nullptr;
            settings.m_between_swarms = in.real(), ai.m_without = in.real();
            const AttackAsked asked{.m_own = &entity, .m_done = &ai.m_done};
            static const CCharClassAttack plain;     // that all attacks ask for is asked in vain
            attack.m_its = &plain;
            std::printf("may %d\n", attack.may_be_chosen(asked, 0));
            attack.m_its = &settings.m_attack;
            attacks = false;
        } else if (what == "action") {
            if (!in.next()) entity.ways[size_t(Way::kAnimation)] = nullptr;
            stand();
            std::printf("'%s'\n", attack.action(entity).c_str());
        } else if (what == "sends") {
            seen = in.next();
            if (!in.next()) entity.ways[size_t(Way::kLife)] = nullptr;
            entity.made_by = in.next() ? points.name : StringId();
            point->m_group = in.next() ? EntityHandle(&groups) : EntityHandle();
            if (!in.next()) entity.ways[size_t(Way::kAI)] = nullptr;
            settings.m_attack.m_swarm = StringId(in.next() ? "bees" : "none");
            stand();
            entity.place.take_angles({0, in.real(), 0});
            settings.m_left = in.vector(), settings.m_right = in.vector();
            plays.now("attack", false);
            const_cast<Action*>(plays.node.m_playing.m28)->m24 = StringId("relax");
            game_entities().m_waiting.clear(), group->m_belongings.clear();   // those of before are left as they are
            ai.m_swarm = {};
            attack.event_148();
            if (const auto& waiting = game_entities().m_waiting; !waiting.empty()) {
                CEntity& made = *waiting[0];
                std::printf("swarm '%s'\nit comes to", made.name.c_str()), say(made.place.place()), std::printf("\nturned"), say(made.place.angles());
                std::printf("\nthe group has it %d\nit has it %d\nmade by '%s'\n", !group->m_belongings.empty() && group->m_belongings[0].get() == &made, ai.m_swarm.get() == &made, made.made_by.c_str());
            }
        } else if (what == "burst") {
            if (!in.next()) entity.ways[size_t(Way::kAnimation)] = nullptr;
            ai.met_beam_burst(Hit(), false);
        } else if (what == "away") {
            ai.m_without = 1, ai.m_side = 2;
            ai.put_away();
            std::printf("without %x side %x\n", bits(ai.m_without), bits(ai.m_side));
        } else if (what == "takes") {
            CBlobThrowerAIComponent another;
            another.take_settings(&settings, false);
            const auto& its = another.m_attack;
            std::printf("attacks %u its own %d by %d %d settings %d\n", another.m_attacks.size(), another.m_attacks.begin()[0] == &its, its.m_its == &settings.m_attack, its.m_its_own == &settings.m_attack,
                        another.m_its_own == &settings);
        } else if (what == "thawed") {
            const uint32_t kind = in.next();
            static CMoheekAIComponent moheek;
            static CCharClassEnemyMovement so;
            CSideEnemyMovement moves;
            moheek.entity = moves.entity = &entity, moves.its = &so, moves.looks_for_ground = false;
            entity.ways[size_t(Way::kMovement)] = kind == 0 ? nullptr : kind == 1 ? static_cast<CComponent*>(&moves) : &life;
            moheek.thawed();
            if (moves.looks_for_ground) std::puts("looks for its path");
        } else if (what == "decides") {
            const uint32_t kind = in.next();
            CWallfireFireBall ball;
            ball.entity = &entity;
            life.m_rule = nullptr;
            entity.ways[size_t(Way::kLife)] = kind == 0 ? nullptr : kind == 1 ? static_cast<CComponent*>(&life) : &ai;
            ball.pre_begin_play();
            std::printf("decides %d\n", life.m_rule != nullptr);
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
