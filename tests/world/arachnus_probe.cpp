// Arachnus on his feet, on the requests of tests/world/arachnus.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iterator>
#include <new>

#include "arachnus_parts.h"
#include "lauxlib.h"
#include "lua.h"
#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/arachnus_behaviors.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/drawer.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/lua/script_garbage.h"
#include "game/minimap/minimap.h"
#include "game/base/memory_stream.h"
#include "game/reflection/class.h"
#include "game/resource/resource_manager.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_ball.h"
#include "game/world/attack.h"
#include "game/world/collision_component.h"
#include "game/world/death_scene.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace {

constexpr const char* kActions[] = {"relax", "relax2mb", "attack", "turn", "drop", "jumpfront"};
const std::string* does = nullptr;                   // which of them he does

// To be in a room without going into it, which would turn on what a level has.
template <SubAreaState* SubAreas::* kIts>
struct Reach {
    friend SubAreaState* SubAreas::* room_now() { return kIts; }
};
SubAreaState* SubAreas::* room_now();
template struct Reach<&SubAreas::m_now>;

struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return HitResult::kNothing; }
};
struct BallLife : Life {
    void die(bool with_action, bool by_player) override { std::printf("the ball dies %d %d\n", with_action, by_player); }
};
struct Feet : CArachnusAIComponent {
    void change() { fight_changed(); }
};
struct Ball : CArachnusBallAIComponent {
    void change() { fight_changed(); }
};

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

// The requests of tests/world/arachnus_pair.py: he on his feet and the ball know each other.
class Pair {
 public:
    Pair(CEntity& feet, CArachnusAIComponent& his_ai, CEntity& ball, Ball& balls_ai, CCharClassArachnusBallAIComponent& balls_settings, CEntity& player, CEntity& spring_ball)
        : he(feet), his(his_ai), it(ball), its(balls_ai), settings(balls_settings), her(player), prize(spring_ball) {
        files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
        auto part = std::make_unique<CCharClassArachnusAIComponent>();
        part->set_defaults(), part->name = StringId("AI"), part->component = StringId("CArachnusAIComponent");
        (new ActorClasses(files))->load(StringId("feet"), "memory:feet")->parts.push_back(std::move(part));
        input.entity = &her;
        MinimapData all;
        all.m_name = all.m_levels[0] = StringId("here"), all.m_square_size = {kSquare, kSquare}, all.m_columns = all.m_rows = 4, all.m_high = {4 * kSquare, 4 * kSquare};
        for (int i = 0; i < 16; ++i) {
            MinimapSquare& each = all.m_squares.emplace_back();
            each.m_column = uint8_t(i % 4), each.m_row = uint8_t(i / 4);
            each.m_low = {float(i % 4) * kSquare, float(i / 4) * kSquare}, each.m_high = {each.m_low.x + kSquare, each.m_low.y + kSquare};
            each.m_signs.emplace_back().m_kind = String("a sign");
        }
        map.m_maps.emplace_back(std::move(all));
        g_game->m_scenario = StringId("here");
    }
    void run(const std::string& what, Words& in) {
        he.ways[size_t(Way::kAI)] = &his, it.ways[size_t(Way::kAI)] = &its;
        if (what == "pair") {
            knows = in.next(), kind = in.next(), going = in.next(), level = in.next();
            return;
        }
        its.m_other = knows ? EntityHandle(&he) : EntityHandle();
        he.ways[size_t(Way::kAI)] = kind == 0 ? nullptr : kind == 1 ? static_cast<CComponent*>(&his) : &input;
        game_entities().m_going.clear();             // where a level that ends leaves him
        he.is_going = going;
        Scenario here(game_entities(), StringId("a"), StringId("b"));
        game_entities().m_scenario = level ? &here : nullptr;
        const auto is_in_it = [&] { if (!here.m_inside.empty() && here.m_inside.back().get() == &he) std::puts("he is in it 1"); };
        if (what == "shares") {
            its.m_fights = in.next(), his.m_fights = in.next();
            its.change();
            std::printf("he fights %d\n", his.m_fights);
        } else if (what == "away") {
            its.put_away();
            if (he.is_going && !going) std::puts("he goes 1");
            std::printf("it knows him %d\n", its.m_other.get() != nullptr);
            game_entities().m_going.clear();
        } else if (what == "enters") {
            its.entered(here), is_in_it();
        } else if (what == "leaves") {
            its.left(here), is_in_it();
        } else if (what == "camera") {
            its.m_camera = String("arena"), his.m_camera = String("");
            its.begin_play();
            if (*his.m_camera.c_str()) std::printf("his camera '%s'\n", his.m_camera.c_str());
        } else if (what == "point") {
            it.made_by = StringId("a point"), he.made_by = StringId();
            its.came_from_point();
            std::printf("he is of '%s'\n", he.made_by.c_str());
        } else if (what == "on") {
            game_entities().m_boss = {};
            its.turned_on();
            std::printf("the boss %d\n", game_entities().m_boss.get() == &it);
        } else if (what == "makes") {
            const bool named = in.next(), made = in.next();
            settings.m_other = StringId(!named ? "" : made ? "feet" : "nobody");
            its.m_other = {}, its.m_is_awake = true;
            its.renew();
            const CEntity* const other = its.other();
            std::printf("awake %d made %d", its.m_is_awake, other != nullptr);
            if (other) {
                const auto& ai = static_cast<const CArachnusAIComponent&>(*other->way(Way::kAI));
                std::printf(" on %d knows it %d stands for another %d", other->on, ai.m_ball.get() == &it, ai.m_placeholder);
            }
            std::puts("");
            settings.m_other = StringId();
        } else if (what == "forgets") {
            his.m_attacks_made = int32_t(in.next());
            his.renew();
            std::printf("made %d\n", his.m_attacks_made);
        } else if (what == "attacks") {
            Ball ball;
            ball.take_settings(&settings, false);
            CCharClassArachnusAIComponent own;
            CArachnusAIComponent feet;
            feet.take_settings(&own, false);
            const auto say_all = [](const CAIComponent& of, std::initializer_list<std::pair<const CAttack*, const CCharClassAttack*>> all) {
                std::printf("attacks %u", of.m_attacks.size());
                uint32_t i = 0;
                for (const auto& [attack, its_own] : all) std::printf(" %d %d", of.m_attacks.begin()[i++] == attack, attack->m_its == its_own);
                std::puts("");
            };
            say_all(ball, {{&ball.m_ram, &settings.m_ram}, {&ball.m_jump, &settings.m_jump}, {&ball.m_stomp, &settings.m_stomp}});
            say_all(feet, {{&feet.m_wave, &own.m_wave}, {&feet.m_fire, &own.m_fire}, {&feet.m_stomp, &own.m_stomp}});
        } else if (what == "stomps") {
            static const StringId kWants("WantsLaunchStomp");
            const uint32_t has = in.next();
            const bool value = in.next();
            const uint32_t his_ai = in.next();
            he.is_going = false;
            he.ways[size_t(Way::kAI)] = his_ai == 0 ? nullptr : his_ai == 1 ? static_cast<CComponent*>(&his) : &input;
            its.m_values.clear();
            if (has == 1) its.m_values.set(CAIComponent::section(), kWants, value);
            if (has == 2) its.m_values.set(CAIComponent::section(), kWants, int32_t(value));
            his.m_stomp.m_entity = &he;
            his.m_stomp.event_148();
            bool wants = false;
            its.m_values.get(CAIComponent::section(), kWants, &wants);
            std::printf("wants to stomp %d\n", wants);
        } else if (what == "shown") {
            static const StringId kBeaten("BattleFinished"), kColumn("springballiconX"), kRow("springballiconY");
            const uint32_t section = name_hash("s020_area2"), has = in.next();
            const bool value = in.next(), she = in.next(), there = in.next();
            const uint32_t has_map = in.next(), square = in.next();
            g_game->m_board.clear();
            if (has == 1) g_game->m_board.set(section, kBeaten, value);
            if (has == 2) g_game->m_board.set(section, kBeaten, int32_t(value));
            game_entities().m_player = she ? EntityHandle(&her) : EntityHandle();
            her.ways[size_t(Way::kInput)] = &input;
            input.ignore_all(true, false);
            g_drawer->m_slanted_view = in.real();
            CArachnusAIComponent::death_begins();         // which keeps that
            input.ignore_all(true, false);
            g_drawer->m_slanted_view = 5;
            const float x = in.real(), y = in.real();
            prize.place.put_at({x, y, 0});
            std::erase(game_entities().m_waiting, &prize);
            if (there) game_entities().m_waiting.push_back(&prize);
            g_minimap = has_map == 1 ? nullptr : &map;
            map.m_shown = has_map == 2 ? nullptr : &map.m_maps[0];
            // A map without that square has no cell for it, and a cell may be without one.
            MinimapScenario& shown = map.m_maps[0];
            shown.m_data.m_levels[0] = StringId(square == 1 ? "elsewhere" : "here");
            MinimapCell& at = *shown.cell(int32_t(x / kSquare), int32_t(y / kSquare));
            MinimapSquare* const before = at.m_square;
            before->m_signs[0].m_has_picture = true, before->m_signs[0].m_is_shown = false;
            at.m_state = MinimapCell::kBeenThere;
            if (square == 2) at.m_square = nullptr;
            CArachnusAIComponent::death_was_shown();
            at.m_square = before;
            if (!input.is_input_ignored()) std::puts("she hears nothing 0 0");
            bool beaten = false;
            g_game->m_board.get(section, kBeaten, &beaten);
            if (int32_t column = 0; g_game->m_board.get(section, kColumn, &column)) std::printf("springballiconX %d\n", column);
            if (int32_t row = 0; g_game->m_board.get(section, kRow, &row)) std::printf("springballiconY %d\n", row);
            if (before->m_signs[0].m_is_shown) std::puts("updates 1");
            std::printf("beaten %d slanted %x\n", beaten, bits(g_drawer->m_slanted_view));
            her.ways[size_t(Way::kInput)] = nullptr;
        }
        he.is_going = false, he.ways[size_t(Way::kAI)] = &his;
        game_entities().m_scenario = nullptr;
    }

 private:
    static constexpr float kSquare = 200;

    CEntity& he;
    CArachnusAIComponent& his;
    CEntity& it;
    Ball& its;
    CCharClassArachnusBallAIComponent& settings;
    CEntity &her, &prize;
    CInputComponent input;
    Minimap map;
    Actors storage;
    file::Registry files;
    bool knows = true, going = false, level = false;
    uint32_t kind = 1;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) { return does && ((*does == "attack" && !std::strcmp(tag, "Ignore Attack")) || (*does == "turn" && !std::strcmp(tag, "Turn"))); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only one number of it is looked at
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_volatile_board) Blackboard;
    lua_State* const L = lua::g_state = luaL_newstate();
    lua_newtable(L);
    lua_pushcfunction(L, [](lua_State*) {
        std::puts("the usual camera");
        return 0;
    });
    lua_setfield(L, -2, "ActivateDefaultCamera");
    lua_setglobal(L, "Scenario");
    static const file::Registry kNoFiles;
    static const auto kResources = resource::start_resources(&kNoFiles);
    static SharedAnimations shared(*kResources);
    g_shared_animations = &shared;
    auto& actions = *new ActionGroup(StringId("Default"));   // these stay to the end
    ActionSet* const set = fill(actions, kActions);
    auto& others_actions = *new ActionGroup(StringId("Default"));
    fill(others_actions, kActions);
    CEntity &entity = *new CEntity, &other = *new CEntity, &hers = *new CEntity, &left = *new CEntity, &camera = *new CEntity;
    Player &plays = *new Player(entity, "feet", actions), &other_plays = *new Player(other, "ball", others_actions), &left_plays = *new Player(left, "left", others_actions);
    auto& cameras = *new CCameraComponent;
    auto& by_file = *new CAnimatedCameraCtrl;
    by_file.m_name = StringId("ANIMATED"), by_file.m_enabled = false;
    cameras.m_controllers.append(&by_file);
    camera.ways[size_t(Way::kCamera)] = &cameras;
    game_entities().m_waiting.push_back(&camera);
    left.name = StringId("LE_PowerUp_Springball");
    other.waits_for_group = false;                   // only what is in play turns red

    auto& settings = *new CCharClassArachnusAIComponent;
    settings.set_defaults();
    auto& ai = *new Feet;
    ai.take_settings(&settings, false);
    ai.entity = &entity, ai.is_enabled = false;
    entity.ways[size_t(Way::kAI)] = &ai;
    auto& others_settings = *new CCharClassArachnusBallAIComponent;
    others_settings.set_defaults(), others_settings.add_attacks();
    auto& others = *new Ball;
    others.take_settings(&others_settings, false);
    others.entity = &other, others.is_enabled = false;
    auto& life = *new Life;
    auto& others_life = *new BallLife;
    life.entity = &entity, others_life.entity = &other;
    entity.ways[size_t(Way::kLife)] = &life, other.ways[size_t(Way::kLife)] = &others_life;
    auto& attacks = *new CAIAttackComponent;
    attacks.entity = &entity;
    auto &effects = *new CFXComponent, &others_effects = *new CFXComponent;
    effects.entity = &entity, others_effects.entity = &other;
    entity.ways[size_t(Way::kFX)] = &effects, other.ways[size_t(Way::kFX)] = &others_effects;
    auto& navigation = *new CAINavigationComponent;
    navigation.entity = &entity;
    navigation.pre_begin_play();
    entity.ways[size_t(Way::kAINavigation)] = &navigation;
    auto& colliders = *new CCollisionComponent;
    colliders.entity = &entity;
    auto& touched = colliders.m_rows.emplace_back();
    touched.m_goes_along = false, touched.m_collider = std::make_unique<Collider>();
    entity.ways[size_t(Way::kCollision)] = &colliders;
    auto& chase = *new CArachnusChaseTargetAction;
    chase.m_entity = &entity;

    auto& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = new HeldModel;
    DrawnModel& drawn = *model.m_held->m_object.m_item;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(1);
    skeleton->m_settled = true;
    Joint& mouth = skeleton->m_joints[0];
    mouth.m_name = StringId("C01_Fang_SKN");
    object->m_skeleton.reset(skeleton);
    drawn.m_drawn = object;

    // Two rooms, his and another.
    std::unique_ptr<SubAreas> areas;
    auto* const rooms = new SubArea[2];
    rooms[0].m_name = StringId("collision_camera_007"), rooms[1].m_name = StringId("collision_camera_006");
    auto* const states = new SubAreaState[2];
    states[0].m_area = &rooms[0], states[1].m_area = &rooms[1];

    const Collider* shapes[2]{};
    std::string doing;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        bool shows = true;
        if (what == "new") {
            const Vector3 way = in.vector();
            auto* const its = const_cast<Action*>(set->find(StringId("jumpfront"), 0));
            its->animations.clear();
            its->animations.add(StringId("Default"), {moving_by(way), StringId("")});
            const Matrix moved = plays.component.motion(0, 1, its, false, true, kMotionPlace);
            std::printf("%x %x %x\n", bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
            shows = false;
        } else if (what == "random") {
            const uint32_t seed = in.next();
            crt::seed_random(seed), std::printf("%x\n", uint32_t(crt::random())), crt::seed_random(seed);
            shows = false;
        } else if (what == "made") {
            CCharClassArachnusAIComponent its;
            its.set_defaults();
            std::printf("%d %x %x follows %d ahead %d", its.m_attacks_to_ball, bits(its.m_least_to_stomp), bits(its.m_most_to_stomp), int(its.m_follows), its.m_chooses_ahead);
            its.after_reading();
            std::printf(" then %d\n", its.m_chooses_ahead);
            shows = false;
        } else if (what == "settings") {
            settings.m_to_ball = in.next() ? StringId("relax2mb") : StringId("none");
            settings.m_attacks_to_ball = int32_t(in.next()), settings.m_least_to_stomp = in.real(), settings.m_most_to_stomp = in.real();
            settings.m_least_chase = in.real(), settings.m_most_chase = in.real();
            settings.m_camera_from = int32_t(in.next()), settings.m_camera_comes_for = in.real(), settings.m_camera_goes_for = in.real();
            settings.m_death_camera = StringId("afar"), settings.m_death_close_camera = StringId("close");
            settings.name_death_cameras();
            shows = false;
        } else if (what == "scene") {
            const uint32_t action = in.next();
            const bool busy = in.next();
            const Vector3 at = in.vector();
            const float angle = in.real();
            const uint32_t target = in.next();
            const Vector3 her_at = in.vector();
            hers.mC0 = in.real();
            for (const char* const name : kActions) const_cast<Action*>(set->find(StringId(name), 0))->m08 = 0;
            other_plays.now("turn", false), left_plays.now("relax", false), plays.now(kActions[action], busy);
            doing = kActions[action], does = &doing;
            entity.place = other.place = hers.place = left.place = {};
            entity.place.put_at(at), entity.place.take_angles({0, angle, 0}), hers.place.put_at(her_at);
            entity.on = hers.on = true, other.on = false, left.on = true;
            game_entities().m_player = target ? EntityHandle(&hers) : EntityHandle();
            static CSamusMovement her_movement;
            hers.ways[size_t(Way::kSamusMovement)] = target == 2 ? &her_movement : nullptr;
            chase.m_way = {}, chase.m_goal = {};
            shows = false;
        } else if (what == "his") {
            const uint32_t there = in.next();
            ai.m_ball = there ? EntityHandle(&other) : EntityHandle();
            other.ways[size_t(Way::kAI)] = there == 2 ? nullptr : &others;
            other.ways[size_t(Way::kAnimation)] = there == 2 ? nullptr : &other_plays.component;
            life.m_state = in.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            others_life.m_state = CLifeComponent::State::kAlive;
            const uint32_t attack = in.next();
            entity.ways[size_t(Way::kAIAttack)] = attack ? &attacks : nullptr, attacks.m_attacks = attack == 2;
            ai.m810 = int32_t(in.next()), ai.m_until_stomp = in.real(), ai.m_attacks_made = int32_t(in.next());
            ai.m_target_inside = in.next(), ai.m_reached = in.next(), ai.m_unreached_for = in.real();
            effects.m_hurt_left = in.real(), others_effects.m_hurt_left = 0;
            ai.m_spring_ball = in.next() ? EntityHandle(&left) : EntityHandle();
            const bool has_mouth = in.next();
            const Vector3 fang = in.vector();
            drawn.m_place = {}, drawn.m_place.take_matrix(Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}});
            entity.ways[size_t(Way::kModelUpdater)] = has_mouth ? &model : nullptr;
            mouth.m_in_model = Matrix{{{1, 0, 0, fang.x}, {0, 1, 0, fang.y}, {0, 0, 1, fang.z}, {0, 0, 0, 1}}};
            const bool has_left = in.next(), has_right = in.next();
            const float left_x = in.real(), right_x = in.real();
            ai.m_arena_left.reset(), ai.m_arena_right.reset();
            if (has_left) ai.m_arena_left = Vector3{left_x, 0, 0};
            if (has_right) ai.m_arena_right = Vector3{right_x, 0, 0};
            const uint32_t room = in.next();
            areas = std::make_unique<SubAreas>(), g_sub_areas = areas.get();
            areas.get()->*room_now() = room ? &states[room - 1] : nullptr;
            const float before = ai.m_until_stomp;
            ai.m_fights = in.next(), others.m_fights = in.next();
            ai.m_until_stomp = before;
        } else if (what == "begins") {
            const bool there = in.next();
            const int32_t deaths = int32_t(in.next());
            std::erase(game_entities().m_waiting, &left);
            if (there) game_entities().m_waiting.push_back(&left);
            g_game->m_board.set(section_of_level(), StringId("entity_SG_Arachnus_001_deaths"), deaths);
            ai.m_spring_ball = {};
            ai.begin_play();
            std::printf("knows it %d\n", ai.m_spring_ball.get() == &left);
        } else if (what == "step") {
            ai.step(in.real());
        } else if (what == "ended") {
            const uint32_t which = in.next();
            CCharClassAttack its;
            its.m_name = StringId(which == 2 ? "STOMP" : "FIRE");
            CAttack attack;
            attack.m_its = &its;
            const int32_t turned = ai.m810;
            ai.attack_ended(which ? &attack : nullptr);
            ai.m810 = turned;                        // what every creature does
        } else if (what == "event") {
            ai.happened(int16_t(in.next()), nullptr);
            Vector3 kept{0, 0, 0};
            g_game->m_board.get(section_of_level(), StringId("SpringBallPosition"), &kept);
            std::printf("kept %x %x %x\n", bits(kept.x), bits(kept.y), bits(kept.z));
            g_game->m_board.set(section_of_level(), StringId("SpringBallPosition"), Vector3{0, 0, 0});
        } else if (what == "dies") {
            by_file.m_file = StringId();
            Hit hit;
            ai.died(hit);
            const std::string file = by_file.m_file.c_str();
            const DeathCameras& its = settings.death_cameras(entity);
            std::printf("plays %s, first %d, then %d", file.c_str(), by_file.m_first == &CArachnusAIComponent::death_begins, by_file.m_then == &CArachnusAIComponent::death_was_shown);
            for (const auto& [name, held] : death_camera_options(its, file == "close" ? its.m_close : its.m_from_afar).values) {
                std::printf(" %s ", name.c_str());
                if (const auto* const text = std::get_if<std::string>(&held)) std::printf("'%s'", text->c_str());
                else if (const auto* const number = std::get_if<float>(&held)) std::printf("%x", bits(*number));
                else if (const auto* const whole = std::get_if<int32_t>(&held)) std::printf("%d", *whole);
                else std::printf("%s", std::get<bool>(held) ? "yes" : "no");
            }
            std::puts("");
        } else if (what == "camera") {
            CInputComponent& input = *new CInputComponent;   // it stays to the end
            input.entity = &hers, hers.ways[size_t(Way::kInput)] = &input;
            g_drawer->m_slanted_view = in.real();
            CArachnusAIComponent::death_begins();
            if (input.is_input_ignored()) std::puts("she hears nothing 1 0");
            hers.ways[size_t(Way::kInput)] = nullptr;
            std::printf("slanted %x, before ", bits(g_drawer->m_slanted_view));
            CArachnusAIComponent::death_was_shown();   // gives it back
            std::printf("%x\n", bits(g_drawer->m_slanted_view));
            shows = false;
        } else if (what == "hit") {
            const uint32_t kind = in.next();
            touched.m_kind = kind == 0 ? StringId() : StringId(kind == 1 ? "Back" : "Front");
            Hit hit;
            hit.m_kinds = in.next();
            hit.m_touched = in.next() ? touched.m_collider.get() : nullptr;
            std::printf("ignores %d", settings.ignores(entity, hit));
            std::printf(" answer %d\n", int(ai.met_hit(hit)));
        } else if (what == "fight") {
            ai.change();
            std::printf("the ball fights %d\n", others.m_fights);
        } else if (what == "box") {
            entity.mCC = in.vector(), entity.mD8 = in.real();
            const Bounds3 box = settings.fight_box(entity);
            std::printf("box"), say(box.least), say(box.most), std::puts("");
        } else if (what == "spawn") {                // a point of his own or not, and the ball's
            const uint32_t there = in.next();
            ai.m_ball = there ? EntityHandle(&other) : EntityHandle();
            other.ways[size_t(Way::kAI)] = there == 2 ? nullptr : &others;
            other.ways[size_t(Way::kLife)] = there == 3 ? nullptr : &others_life;
            for (const uint32_t which : {0, 1}) {
                static CEntity* const makers[] = {new CEntity, new CEntity};
                static CSpawnPointComponent* const points[] = {new CSpawnPointComponent, new CSpawnPointComponent};
                static const char* const kNames[] = {"his", "its"};
                const bool has = in.next(), has_shape = in.next();
                CEntity& maker = *makers[which];
                if (maker.name.empty()) {
                    maker.name = StringId(kNames[which]), game_entities().m_waiting.push_back(&maker);
                    auto& called = *new CCharClassComponent;   // it stays to the end
                    called.name = StringId("SPAWNPOINT"), points[which]->settings = &called;
                    points[which]->entity = &maker, maker.parts.append(points[which]);
                }
                points[which]->m_area = has_shape ? std::make_unique<Collider>() : nullptr, points[which]->m_route = StringId(kNames[which]);
                (which ? other : entity).made_by = has ? maker.name : StringId();
                shapes[which] = points[which]->m_area.get();
            }
            const Collider* const its = ai.spawn_shape();
            std::printf("shape %s, route '%s'\n", !its ? "none" : its == shapes[0] ? "his" : "its", ai.spawn_route().c_str());
            other.ways[size_t(Way::kLife)] = &others_life;
            shows = false;
        } else if (what == "on") {
            game_entities().m_boss = {};
            ai.turned_on();
            std::printf("the boss %d\n", game_entities().m_boss.get() == &entity);
        } else if (what == "chase") {
            const uint32_t jump = in.next();
            chase.m_jump = jump == 0 ? StringId() : StringId(jump == 1 ? "jumpfront" : "nothing");
            chase.begin();
            std::printf("way"), say(chase.m_way), std::puts("");
            const int how = int(chase.run(1.0f / 30));
            std::printf("goal %x\nhow %d\n", bits(chase.m_goal.x), how);
        }
        else if (what.starts_with("pair_")) {
            static Pair pair(entity, ai, other, others, others_settings, hers, left);
            pair.run(what.substr(5), in);
            shows = what == "pair_stomps";
        }
        if (shows) {
            for (const auto& [name, its] : {std::pair{"feet", &entity}, std::pair{"ball", &other}, std::pair{"she", &hers}, std::pair{"left", &left}}) {
                std::printf("%s %d at", name, its->on), say(its->place.place()), std::printf(" turned"), say(its->place.angles());
                std::puts("");
            }
            std::printf("made %x until %x round %d hurt %x %x\n", uint32_t(ai.m_attacks_made), bits(ai.m_until_stomp), ai.m810, bits(effects.m_hurt_left), bits(others_effects.m_hurt_left));
        }
        std::puts("."), std::fflush(stdout);
    }
}
