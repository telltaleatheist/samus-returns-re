// A Zeta's attacks with fire, on the requests of tests/world/zeta_fire.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/base/memory_stream.h"
#include "game/collision/shape.h"
#include "game/collision/find_contact.h"
#include "game/combat/hit.h"
#include "game/file/devices.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/object_place.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/world/shared_animations.h"
#include "game/graphics/skeleton.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/item_life.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/start_point.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_fire.h"
#include "game/world/zeta_movement.h"

extern "C" {
#include "lauxlib.h"
#include "lualib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& it) { std::printf(" %x %x %x", bits(it.x), bits(it.y), bits(it.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x", action.name.c_str(), bits(seconds), flags), begins = true; }
    bool begins = false;
};
struct Moves : CZetaMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Ball : CZetaFireBallMovement {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) override {
        std::printf("shows '%s' at", name.c_str()), say(at), std::printf(" turned"), say(angles), std::printf(" by"), say(scale), std::puts("");
    }
    void flies(const Vector3& from, const Vector3& way, const Vector3& velocity) { m_way_from = from, m_way_there = way, m_velocity = velocity; }
    const Vector3& velocity() const { return m_velocity; }
};
struct Life : CItemLifeComponent {
    void has(float energy) { m_life = m_most = energy; }
};

// The files of the balls, each with its movement alone.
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
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("MOVEMENT"), text("CZetaFireBallMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{1});
        text("SetCollisionParams"), put(uint8_t{0}), put(uint8_t{0}), put(int32_t{1}), put(uint32_t{0xEF4FD486}), put('s'), text("GENERIC");
        put(int32_t{0});
        put(int32_t{0});                             // no actions
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

struct Creature {
    CCharClassZetaAIComponent settings;
    CZetaAIComponent ai;
    Moves moves;
    CAINavigationComponent navigation;
    CAIAttackComponent attacks;
    ZetaBurst& burst(uint32_t which) { return which == 1 ? ai.m_burst.m_burst : ai.m_ground_burst.m_burst; }
};

// A level with one box in it, or none.
struct Boxed {
    Collider wall;
    LevelShapes level;
    void has(bool there, Vector2 least, Vector2 most) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = least, box->m_most = most;
        wall.m_shape = std::move(box), wall.set_layers(0xFFFF), wall.m8A = wall.m_in_tree = true, wall.m_whose = Whose::kLevels;
        if (there) level.m_space.add(wall), level.m_space.sort();
    }
};

std::set<std::string> her_tags;
std::vector<int32_t> drawn;                          // what comes next of random numbers

const char* const kNames[] = {"CLOSEFIRE", "FIREBURST", "GROUNDFIREBURST", "FIREARC", "BOUNCINGFIRE"};

void show(const CCharClassAttack& its) {
    const auto* const zetas = dynamic_cast<const CCharClassZetaAttack*>(&its);
    std::printf("'%s' '%s' %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    if (zetas) std::printf(" %x %x %d %d %d", zetas->m_surfaces, zetas->m_on_wall, zetas->m_counts, zetas->m_is_fire, zetas->m_is_burst);
    else {
        const auto& ground = dynamic_cast<const CCharClassZetaGroundFireBurstAttack&>(its);
        std::printf(" %x", ground.m_surfaces);
    }
    std::puts("");
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far})
            std::printf(" %x", bits(value));
        std::printf(" %x %d %d %d\n", one.m_player_is, one.m_enabled, one.m_looks_to_target, one.m_looks_away);
    }
}

void show(const ZetaBurst::Aim& aim) {
    if (!aim.m_is_there) std::printf("not there");
    else std::printf("there"), say(aim.m_at), say(aim.m_way);
}

// An animation of 30 frames in which its first joint goes that far from a place.
KeptAnimation* moving_by(const Vector3& from, const Vector3& way) {
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(30), file[4] = 1, file[5] = StringId("DC_Shot").hash();
    const float begins[] = {from.x, from.y, from.z}, far[] = {way.x, way.y, way.z};
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, begins[axis], far[axis] / 30, far[axis] / 30, 30.0f, begins[axis] + far[axis], far[axis] / 30, far[axis] / 30}) file.push_back(bits(value));
    }
    static std::vector<std::vector<uint32_t>> kept;  // these stay to the end
    kept.push_back(std::move(file));
    auto* const read = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = read;
    return made;
}

int told(lua_State* L) {
    std::printf("tells 'Zeta.OnFireBallScenarioHitBounce' %016llx\n", static_cast<unsigned long long>(std::bit_cast<uint64_t>(double(lua_tonumber(L, 1)))));
    return 0;
}

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return game_entities().m_player.get() == &who && her_tags.contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_volatile_board) Blackboard;
    lua::g_state = luaL_newstate();
    lua_newtable(lua::g_state);
    lua_pushcfunction(lua::g_state, told);
    lua_setfield(lua::g_state, -2, "OnFireBallScenarioHitBounce");
    lua_setglobal(lua::g_state, "Zeta");
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    static const auto kResources = resource::start_resources(&files);
    static SharedAnimations shared(*kResources);
    g_shared_animations = &shared;
    auto& classes = *new ActorClasses(files);
    for (const char* const each : {"fireball", "arcfireball", "bouncingfireball"}) {
        classes.load(StringId(each), (std::string("memory:") + each).c_str());
        for (const auto& part : classes.find(StringId(each))->parts)
            if (auto* const its = dynamic_cast<CCharClassZetaFireBallMovement*>(part.get())) its->m_kind = CCharClassZetaFireBallMovement::Kind::kNormal;
    }

    CTunableZetaAIComponent::s_tunable.fire_arc_ball_speed = 900, CTunableZetaAIComponent::s_tunable.bouncing_fire_ball_speed = 450;
    CEntity& entity = *new CEntity;                  // these stay to the end
    auto* const player = new CEntity;
    auto& samus = *new CSamusMovement;
    auto& ball = *new CMorphBallMovement;
    samus.entity = ball.entity = player;
    auto& body = *new Collider;
    auto& ground = *new Collider;
    body.m_bounds_are_old = false;
    {
        auto circle = std::make_unique<CircleShape>();
        circle->m_radius = 60;
        body.m_shape = std::move(circle);
    }
    auto& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = new HeldModel;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(1);
    skeleton->m_settled = true;
    Joint& mouth = skeleton->m_joints[0];
    mouth.m_name = StringId("DC_Shot");
    object->m_skeleton.reset(skeleton);
    model.m_held->m_object.m_item->m_drawn = object;

    // An animation part that has its actions and tells what it begins.
    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Node;
    auto& group = *new ActionGroup{StringId("Default")};
    auto* const set = new ActionSet(StringId("FullBody"), 1, &group);
    AnimationTreeFile::Part whole_body;
    whole_body.name = set->name;
    group.sets.add(set->name, set);
    const auto add_action = [&](const std::string& name) {
        auto* const its = new Action(1);
        its->name = StringId(name.c_str()), its->set = set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
        set->actions.add(its->name, its);
        return its;
    };
    for (const std::string where : {"ground", "wall", "ceiling"}) {
        for (const std::string how : {"", "up", "down"})
            for (const char* const then : {"", "2charge", "end"}) add_action("attackfireburst" + where + how + then);
        for (const char* const then : {"init", "charge"}) add_action("attackfireburst" + where + then);
    }
    for (const char* const each : {"attackfirearcleftrightinit", "attackfirearcrightleftinit", "relaxceilingright", "exhausted", "attackbouncingfire", "attackbouncingfireend", "relax"}) add_action(each);
    Action* const sweeps[] = {add_action("attackfirearcrightleft"), add_action("attackfirearcleftright")};
    for (Action* const each : sweeps) each->animations.add(StringId("Default"), {nullptr, StringId("")});
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = &entity, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    animation.entity = &entity, animation.m_tree = &tree, animation.m_actions = &group;
    entity.on = player->on = true, entity.waits_for_group = false;
    const auto idle = [&] { node.m_playing.m28 = nullptr, node.m_playing.m10 = 0; };
    const auto played = [&] { if (std::exchange(node.begins, false)) std::printf(" 0\n"); };

    std::unique_ptr<Boxed> level;
    Creature* now = nullptr;
    auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
    // The one ball that was made, and that it is gone at once.
    const auto the_shot = [&](const std::string& more) {
        const CEntity* const made = !going.empty() ? going[0] : !waiting.empty() ? waiting[0] : nullptr;
        if (!made) std::puts("nothing");
        else {
            const auto& flies = dynamic_cast<const CProjectileMovement&>(*made->part(StringId("MOVEMENT")));
            std::printf("%s at", made->actor_class ? made->actor_class->name.c_str() : "?");
            if (made->is_going) std::printf(" -");   // at what it met
            else say(made->place.place());
            std::printf(" turned"), say(ObjectPlace(made->place).angles());
            std::printf(" his %d gone %d\nway", flies.m_shooter.get() == &entity, made->is_going), say(flies.way);
            std::printf(" speed %x falls %x %s\n", bits(flies.how_much), bits(flies.m_falls_by), more.c_str());
        }
        waiting.clear(), going.clear();              // those of before are left as they are
    };
    // Something where the ball begins, or nothing.
    const auto inside = [&](bool there, const Vector3& at) {
        level = std::make_unique<Boxed>();
        level->has(there, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});
        g_level_shapes = &level->level;
    };
    const auto mouth_at = [&] { return entity.way(Way::kModelUpdater) ? Vector3{mouth.m_in_model.rows[0][3], mouth.m_in_model.rows[1][3], 0} : entity.place.place(); };
    std::unique_ptr<Boxed> arena_level;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            now->settings.set_defaults(), now->settings.after_reading();
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->attacks)}) each->entity = &entity;
            now->navigation.pre_begin_play();
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            now->ai.m1A0 = now->ai.m_reached = true;
        } else if (what == "settings") {
            CCharClassZetaAIComponent& its = now->settings;
            its.m_fire_ball = StringId("fireball"), its.m_fire_ball_arc = StringId("arcfireball"), its.m_bouncing_fire_ball = StringId("bouncingfireball");
            const int32_t next = int32_t(words.next());
            for (const CCharClassAttack* const each : {static_cast<CCharClassAttack*>(&its.m_close_fire), static_cast<CCharClassAttack*>(&its.m_burst), static_cast<CCharClassAttack*>(&its.m_ground_burst),
                                                       static_cast<CCharClassAttack*>(&its.m_arc), static_cast<CCharClassAttack*>(&its.m_bouncing)})
                show(*each);
            drawn = {next};
            now->ai.take_settings(&its, false);
            now->ai.entity = &entity;
            drawn.clear();
            for (CAttack* const each : {static_cast<CAttack*>(&now->ai.m_close_fire), static_cast<CAttack*>(&now->ai.m_burst), static_cast<CAttack*>(&now->ai.m_ground_burst), static_cast<CAttack*>(&now->ai.m_arc),
                                        static_cast<CAttack*>(&now->ai.m_bouncing)})
                each->m_entity = &entity;
        } else if (what == "stands") {
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            entity.place.take_matrix(at);
            body.m_place = at;
            Bounds2& arena = now->ai.m_arena;
            arena.least.x = words.real(), arena.least.y = words.real(), arena.most.x = words.real(), arena.most.y = words.real();
            now->moves.look = words.three();
            body.m_bounds.least.x = words.real(), body.m_bounds.most.x = words.real();
            now->moves.has(words.next() ? &body : nullptr);
        } else if (what == "joint") {
            entity.ways[size_t(Way::kModelUpdater)] = words.next() ? &model : nullptr;
            mouth.m_in_model = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : mouth.m_in_model.rows[row]) each = words.real();
            const Vector3 from = mouth_at();
            for (Action* const each : sweeps) each->animations.first()->value.animation = moving_by({from.x, from.y, 10}, {each == sweeps[1] ? 150.0f : -150.0f, 20, 0});
        } else if (what == "level") {
            const bool there = words.next();
            const float x = words.real(), low = words.real(), high = words.real();
            arena_level = std::make_unique<Boxed>();
            arena_level->has(there, {x - 20, low}, {x + 20, high});
            g_level_shapes = &arena_level->level;
        } else if (what == "her") {
            const bool is_ball = words.next();
            CPlayerMovement& hers = is_ball ? static_cast<CPlayerMovement&>(ball) : samus;
            for (const Way each : {Way::kMovement, Way::kPlayerMovement}) player->ways[size_t(each)] = &hers;
            player->ways[size_t(Way::kSamusMovement)] = is_ball ? nullptr : &samus, player->ways[size_t(Way::kMorphBallMovement)] = is_ball ? &ball : nullptr;
            const float x = words.real(), y = words.real();
            player->place.put_at({x, y, 0});
            hers.real_speed = {words.real(), 0, 0}, hers.real_speed.y = words.real();
            hers.in_air = words.next(), hers.seconds_in_air = words.real();
            samus.space_jumps = int32_t(words.next());
            const uint32_t tags = words.next();
            her_tags.clear();
            if (tags & 1) her_tags.insert("Spin Jump");
            if (tags & 2) her_tags.insert("Hang");
            hers.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            hers.kept_touch.m_contact.m_toward.y = words.real(), hers.kept_touch.m_contact.m_at.y = words.real();
            game_entities().m_player = EntityHandle(player);
        } else if (what == "may") {
            now->settings.m_is_evolved = words.next();
            AttackAsked asked;
            asked.m_own = &entity, asked.m_near = asked.m_far = words.real();
            CZetaAIComponent& ai = now->ai;
            ai.m_fires_here = int32_t(words.next()), ai.m_bursts_here = int32_t(words.next()), ai.m_fired = int32_t(words.next());
            const uint32_t since = words.next();
            samus.spin_seconds = words.real(), ai.m_on_screen_for = words.real();
            ai.m_surface = now->moves.surface = now->moves.surface_before = now->moves.surface_now();
            g_game->m_game_time = 100;
            ai.m_done.clear();
            if (since != 0xFFFFFFFF) ai.m_done.append(AttackDone{&ai.m_ground_burst, std::bit_cast<float>(since)});
            asked.m_done = &ai.m_done;
            const CAttack* const all[] = {&ai.m_close_fire, &ai.m_burst, &ai.m_ground_burst, &ai.m_arc, &ai.m_bouncing};
            for (int i = 0; i < 5; ++i) std::printf("may %s %d\n", kNames[i], all[i]->may_be_chosen(asked, 0));
            ai.m_done.clear();
        } else if (what == "begun") {
            CZetaAIComponent& ai = now->ai;
            const CAttack* const all[] = {&ai.m_close_fire, &ai.m_burst, &ai.m_ground_burst, &ai.m_arc, &ai.m_bouncing};
            const uint32_t which = words.next();
            ai.m_fires_here = int32_t(words.next()), ai.m_bursts_here = int32_t(words.next()), ai.m_fired = int32_t(words.next());
            ai.m_surface = now->moves.surface = now->moves.surface_before = CZetaMovement::Surface::kCeiling;
            ai.attack_begun(*all[which]);
            std::printf("counts %d %d %d\n", ai.m_fires_here, ai.m_bursts_here, ai.m_fired);
        } else if (what == "burst") {
            ZetaBurst& burst = now->burst(words.next());
            game_entities().m_player = EntityHandle(words.next() ? player : nullptr);
            burst.begin(entity);
            if (burst.m_listened.get()) std::puts("listens"), burst.end();
            show(burst.m_aim), std::printf(" left %d\n", burst.m_left);
        } else if (what == "watches") {
            ZetaBurst& burst = now->burst(words.next());
            dynamic_cast<CMovementComponent*>(player->way(Way::kMovement))->real_speed = words.three();
            burst.step(entity);
        } else if (what == "aims") {
            const ZetaBurst& burst = now->burst(words.next());
            ball.gravity = words.real();
            show(burst.aim(entity)), std::puts("");
        } else if (what == "first") {
            for (int i = 0; i < 2; ++i) std::printf("begins with '%s'\n", ZetaBurst::first_action(entity).c_str());
        } else if (what == "ended") {
            ZetaBurst& burst = now->burst(words.next());
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            burst.m_left = int32_t(words.next());
            idle();
            const bool stays = burst.action_ended(ended);
            played();
            show(burst.m_aim), std::printf(" stays %d\n", stays);
        } else if (what == "shoots") {
            ZetaBurst& burst = now->burst(words.next());
            inside(words.next(), mouth_at());
            burst.shoot(entity);
            the_shot("left " + std::to_string(burst.m_left));
            g_level_shapes = &arena_level->level;
        } else if (what == "arc") {
            CZetaFireArcAttack& arc = now->ai.m_arc;
            arc.m_plan = CZetaFireArcAttack::Plan(words.next());
            drawn = {int32_t(words.next())};
            std::printf("begins with '%s'\n", arc.action(entity).c_str());
            arc.ends();
            std::printf("next %d\n", int(arc.m_plan));
        } else if (what == "sweeps") {
            CZetaFireArcAttack& arc = now->ai.m_arc;
            Action ended(1);
            const std::string name = words.text();
            ended.name = StringId(name.c_str());
            arc.m_plan = CZetaFireArcAttack::Plan(words.next()), arc.m_goes = CZetaFireArcAttack::Side(words.next()), arc.m_turned_back = int32_t(words.next());
            for (const float seconds = words.real(); Action* const each : sweeps) each->seconds = seconds;
            game_entities().m_player = EntityHandle(player);
            idle();
            const bool stays = arc.action_ended(ended);
            played();
            std::printf("stays %d goes %d back %d\n", stays, int(arc.m_goes), arc.m_turned_back);
            if (name.ends_with("init")) {
                std::printf("from");
                for (const Vector3& each : arc.m_from) say(each);
                std::printf("\nfirst"), say({arc.m_first, arc.m_apart, arc.m_between}), std::printf(" next %u\n", arc.m_ball);
            }
        } else if (what == "arcs") {
            CZetaFireArcAttack& arc = now->ai.m_arc;
            inside(words.next(), arc.m_ball < arc.m_from.size() ? arc.m_from[arc.m_ball] : Vector3{0, 0, 0});
            arc.event_142();
            the_shot("next " + std::to_string(arc.m_ball));
            g_level_shapes = &arena_level->level;
        } else if (what == "bounces") {
            CZetaBouncingFireAttack& bounces = now->ai.m_bouncing;
            bounces.m_ball = int32_t(words.next());
            now->ai.m_balls.clear();
            bounces.event_142();
            the_shot("next " + std::to_string(bounces.m_ball) + " balls " + std::to_string(now->ai.m_balls.size()));
            now->ai.m_balls.clear();
        } else if (what == "tired") {
            CZetaAIComponent& ai = now->ai;
            const std::string how = words.text();
            const uint32_t one = words.next();
            ai.m_grapple = CZetaAIComponent::Grapple(words.next()), ai.m_exhausted = words.next(), ai.m_exhausted_for = words.real(), ai.m_bouncing.m_exhausted_for = words.real();
            std::vector<CEntity*> balls;
            for (std::string left; words.line >> left;) {
                auto* const its = new CEntity;
                its->seconds_left = std::bit_cast<float>(uint32_t(std::stoul(left, nullptr, 16)));
                balls.push_back(its), ai.m_balls.push_back(EntityHandle(its));
            }
            std::vector<float> before;
            for (const CEntity* const each : balls) before.push_back(each->seconds_left);
            idle();
            if (how == "ended") {
                Action ended(1);
                ended.name = StringId(one ? "attackbouncingfireend" : "attackbouncingfire");
                ai.m_bouncing.action_ended(ended);
            } else if (how == "steps") {
                ai.m_bouncing.step(std::bit_cast<float>(one));
            } else if (how == "ends") {
                ai.m_bouncing.ends();
            } else {
                ai.begin_exhaustion(std::bit_cast<float>(one));
            }
            played();
            for (size_t i = 0; i < balls.size(); ++i) {
                if (balls[i]->is_going) std::printf("ball %zu goes\n", i);
                if (balls[i]->seconds_left != before[i]) std::printf("ball %zu goes in %x\n", i, bits(balls[i]->seconds_left));
            }
            std::printf("tired %d %x left %x balls %zu\n", ai.m_exhausted, bits(ai.m_exhausted_for), bits(ai.m_bouncing.m_exhausted_for), ai.m_balls.size());
            ai.m_balls.clear(), going.clear();
        } else if (what == "wall") {
            CEntity flying;
            Ball flies;
            CCharClassZetaFireBallMovement its;
            its.m_kind = CCharClassZetaFireBallMovement::Kind(words.next());
            flies.entity = &flying, flies.settings = &its;
            flying.is_going = words.next(), flying.seconds_left = words.real();
            Touch touch;
            touch.m_contact.m_says = words.next();
            const Vector3 from = words.three(), way = words.three(), velocity = words.three();
            flies.flies(from, way, velocity);
            touch.m_contact.m_normal = words.three(), touch.m_contact.m_share = words.real();
            const bool ends = flies.hit_wall(touch);
            std::printf("ends %d at", ends), say(flying.place.place()), std::printf(" flies"), say(flies.velocity()), std::puts("");
        } else if (what == "breaks") {
            CEntity flying;
            Ball flies;
            Life life;
            flies.entity = life.entity = &flying;
            flying.is_going = words.next();
            if (words.next()) flying.ways[size_t(Way::kLife)] = &life;
            life.has(words.real());
            Hit hit;
            hit.m_damage = words.real(), flies.m_shows_again = words.real(), hit.m_contact.m_says = words.next();
            hit.m_contact.m_at = words.three(), hit.m_contact.m_toward = words.three();
            const bool is_over = flies.breaks(hit);
            std::printf("breaks %d again %x\n", is_over, bits(flies.m_shows_again));
            flying.ways = {};
        } else if (what == "through") {
            CEntity flying;
            Ball flies;
            CEnemyMovement goes;
            Life life;
            life.entity = &flying;
            const uint32_t how = words.next();
            flying.ways[size_t(Way::kMovement)] = how == 0 ? nullptr : how == 1 ? static_cast<CComponent*>(&goes) : &flies;
            std::printf("through %d\n", life.lets_through(words.next(), nullptr) == Passes::kYes);
            flying.ways = {};
        } else if (what == "ask_line") {
            SegmentShape its;
            its.m_from.x = words.real(), its.m_from.y = words.real(), its.m_to.x = words.real(), its.m_to.y = words.real();
            NearestTouch wall({its.m_from.x, its.m_from.y, 0});
            const bool hit = g_level_shapes->m_space.test_shape(entity.m38 & 0xFFFF, its, place_and_scale({0, 0, 0}, {1, 1, 1}), &wall);
            std::printf("%d %x\n", hit, bits(hit ? wall.m_touch.m_contact.m_at.x : 0));
        } else if (what == "ask_way") {
            const float x = words.real(), y = words.real(), way_x = words.real(), way_y = words.real();
            std::printf("%d\n", g_level_shapes->m_space.test_way(now->moves.stopping, *body.m_shape, place_and_scale({x, y, 0}, {1, 1, 1}), {way_x, way_y}, nullptr));
        } else if (what == "ask_ground") {
            const Vector3 at = ground_under(*player, player->place.place());
            std::printf("%x %x %x\n", bits(at.x), bits(at.y), bits(at.z));
        } else if (what == "ask_sweeps") {
            const float seconds = words.real();
            const Action* const action = sweeps[words.next() ? 1 : 0];
            Matrix at = scale_matrix(1, 1, 1);
            const bool there = animation.joint_in(seconds, action, StringId("DC_Shot"), &at);
            std::printf("%d", there);
            for (const auto& row : at.rows)
                for (const float each : row) std::printf(" %x", bits(each));
            std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
