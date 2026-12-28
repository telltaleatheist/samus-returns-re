// Arachnus while he is rolled up, on the requests of tests/world/arachnus_ball.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/string_id.h"
#include "game/behavior/arachnus_behaviors.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/reflection/class.h"
#include "game/resource/model_file.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus_ball.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/shared_animations.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kActions[] = {"relax", "intro", "attackraminit", "attackramwall", "attackramwallback", "attackramloop", "mb2relax", "mb2turn", "mb2stunned", "mb2stunnedback", "jumpfront", "impacthard"};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    Matrix matrix() {
        Matrix its;
        for (auto& row : its.rows)
            for (float& each : row) each = real();
        return its;
    }
    std::string text() { std::string its; return line >> its, its; }
};

struct Shake : CCameraFX {
    void start() override { std::printf("shakes '%s'", id.c_str()), say(direction), std::puts(""); }
};

// An animation of 30 frames in which its first joint goes that far.
KeptAnimation* moving_by(const Vector3& way) {
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(30), file[4] = 1, file[5] = name_hash("DC_RootMotion");
    const float far[] = {way.x, way.y, way.z};
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, 0.0f, far[axis] / 30, far[axis] / 30, 30.0f, far[axis], far[axis] / 30, far[axis] / 30}) file.push_back(bits(value));
    }
    static std::deque<std::vector<uint32_t>> kept;   // these stay to the end
    kept.push_back(std::move(file));
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    return made;
}

// One who can play all of the actions, and says which begins.
struct Player {
    struct Node : CAnimatedNode {
        const char* m_whose = "";
        void play(float seconds, const Action& action, uint32_t flags) override { std::printf("%s plays '%s' %x %u\n", m_whose, action.name.c_str(), bits(seconds), flags); }
    };

    Player(CEntity& of, const char* whose, ActionGroup& actions) : tree(file()) {
        static AnimationTreeFile::Part kPart;
        kPart.name = StringId("FullBody");
        node.m_whose = whose, node.m_part = &kPart, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
        tree.m_animated.push_back(&node);
        auto whole = std::make_unique<AnimationTree::Named>();
        whole->nodes.push_back(&node), whole->name = StringId("FullBody");
        tree.m_named.push_back(std::move(whole));
        component.entity = &of, component.m_actions = &actions, component.m_tree = &tree;
        of.ways[size_t(Way::kAnimation)] = &component;
        tree.belong_to(of);
    }
    static const AnimationTreeFile& file() {
        static const AnimationTreeFile kNone{StringId("made up")};
        return kNone;
    }
    void now(const char* action, bool busy) {
        const Action* const its = component.find_action(StringId("FullBody"), StringId(action), false);
        const_cast<Action*>(its)->m08 = busy;
        node.m_playing.m28 = its, node.m94 = StringId();
    }

    AnimationTree tree;
    Node node;
    CAnimationComponent component;
};

std::unique_ptr<Collider> circle(float x, float radius) {
    auto made = std::make_unique<Collider>();
    auto shape = std::make_unique<CircleShape>();
    shape->m_middle = {x, 0}, shape->m_radius = radius;
    shape->m_place = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    made->m_shape = std::move(shape);
    return made;
}

const StringId kRam("RAM"), kRams("NumRams"), kNext("NextAttack");

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    auto& actions = *new ActionGroup(StringId("Default"));   // these stay to the end
    auto* const set = new ActionSet(StringId("FullBody"), 16, &actions);
    actions.sets.add(set->name, set);
    for (const char* const name : kActions) {
        auto* const action = new Action(1);
        action->set = set, action->name = StringId(name), action->seconds = 1, action->frames = 30, action->m04 = Action::kStays, action->m14 = -1;
        action->events.resize(31);
        set->actions.add(action->name, action);
    }
    CEntity &entity = *new CEntity, &other = *new CEntity, &hers = *new CEntity, &statue = *new CEntity, &camera = *new CEntity, &point = *new CEntity;
    Player &plays = *new Player(entity, "ball", actions), &other_plays = *new Player(other, "feet", actions), &statue_plays = *new Player(statue, "statue", actions);
    camera.ways[size_t(Way::kCamera)] = new CCameraComponent;
    game_entities().m_waiting.push_back(&camera);
    g_camera_presets.push_back(new Shake);
    g_camera_presets.back()->id = StringId("ARACHNUS_RAM_WALL_COLLISON");
    auto& spawns = *new CSpawnPointComponent;
    auto& named = *new CCharClassComponent;
    named.name = StringId("SPAWNPOINT");
    spawns.settings = &named, spawns.entity = &point, point.name = entity.made_by = StringId("a point"), point.parts.append(&spawns);
    game_entities().m_waiting.push_back(&point);
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    LevelShape& within = level.m_shapes.emplace_back();
    within.name = StringId("within"), within.shape = std::make_unique<CircleShape>();
    within.shape->m_place = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    g_level_shapes = new LevelShapes;
    Collider& her_shape = *circle(0, 10).release();
    her_shape.m_layers = 0x20, her_shape.m8A = true;
    g_level_shapes->m_space.add(her_shape);

    auto& settings = *new CCharClassArachnusBallAIComponent;
    settings.set_defaults();
    settings.add_attacks();
    auto& ai = *new CArachnusBallAIComponent;
    ai.take_settings(&settings, false);
    ai.s_stays_asleep = false, ai.entity = ai.m_ram.m_entity = &entity, ai.is_enabled = false;
    entity.ways[size_t(Way::kAI)] = &ai;
    auto& moves = *new CArachnusBallMovement;
    moves.entity = &entity;
    entity.ways[size_t(Way::kMovement)] = &moves;
    auto& colliders = *new CCollisionComponent;
    colliders.entity = &entity;
    auto& row = colliders.m_rows.emplace_back();
    row.m_name = row.m_kind = StringId("check"), row.m_goes_along = false, row.m_collider = circle(0, 100);
    auto& touched = colliders.m_rows.emplace_back();
    touched.m_goes_along = false, touched.m_collider = circle(0, 1);
    entity.ways[size_t(Way::kCollision)] = &colliders;
    auto& chase = *new CArachnusBallChaseTargetAction;
    chase.m_entity = &entity;

    auto& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = new HeldModel;
    DrawnModel& drawn = *model.m_held->m_object.m_item;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(3);
    skeleton->m_settled = true;
    Joint* const joints = skeleton->m_joints.data();
    joints[0].m_name = StringId("C01_Master_SKN"), joints[1].m_name = StringId("between"), joints[2].m_name = StringId("C01_Ball_SKN"), joints[2].m_parent = &joints[1];
    object->m_skeleton.reset(skeleton);
    drawn.m_drawn = object, drawn.m_motion = new ModelMotion;
    drawn.m_motion->m_pose.m_places.resize(1), drawn.m_motion->m_pose.m_names = {name_hash("C01_Ball_SKN")};

    std::unique_ptr<CAINavigationComponent> navigation;
    const auto creatures = [&] {
        for (const auto& [name, its] : {std::pair{"ball", &entity}, std::pair{"feet", &other}}) {
            std::printf("%s %d at", name, its->on), say(its->place.place()), std::printf(" turned"), say(its->place.angles());
            std::puts("");
        }
    };
    // What the navigation was told since the last time, if anything.
    const auto ordered = [&] {
        const auto* const mode = dynamic_cast<const StandingMode*>(navigation->mode());
        if (!navigation->m_has_order || !mode) return;
        navigation->m_has_order = false;
        std::printf("order 1 look"), say(mode->m_order.look.value_or(Vector3{0, 0, 0})), std::printf(" how %x place", bits(mode->m_order.how_much.value_or(0)));
        if (mode->m_to_stand.place) say(*mode->m_to_stand.place);
        else std::printf(" ");
        std::printf(" when %d\n", !mode->m_order.when_there ? 0 : *mode->m_order.when_there ? 2 : 1);
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        bool shows = false;
        if (what == "new") {
            const Vector3 way = in.vector();
            for (const char* const name : {"attackramwall", "jumpfront"}) {
                auto* const its = const_cast<Action*>(set->find(StringId(name), 0));
                its->animations.clear();
                its->animations.add(StringId("Default"), {moving_by(way), StringId("")});
            }
            const Matrix moved = plays.component.motion(0, 1, set->find(StringId("jumpfront"), 0), false, true, kMotionPlace);
            std::printf("%x %x %x\n", bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
        } else if (what == "settings") {
            const CCharClassArachnusBallRamAttack& its = settings.m_ram;
            const auto& preset = dynamic_cast<const CAttackPreset_Default&>(*its.preset(0));
            std::printf("'%s' '%s' %d %x presets %u\npreset", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), bits(its.m_after_fight_began), uint32_t(its.m_presets.size()));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_abuse_time, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away);
        } else if (what == "scene") {
            const uint32_t action = in.next();
            const bool busy = in.next();
            const Vector3 at = in.vector();
            const float angle = in.real();
            const bool target = in.next();
            const float her_x = in.real();
            const bool has_statue = in.next();
            for (const char* const name : kActions) const_cast<Action*>(set->find(StringId(name), 0))->m08 = 0;
            plays.now(kActions[action], busy), other_plays.now("relax", false), statue_plays.now("relax", false);
            if (busy) const_cast<Action*>(set->find(StringId(kActions[action]), 0))->m08 = 1;
            entity.place = other.place = hers.place = {};
            entity.place.put_at(at), entity.place.take_angles({0, angle, 0}), hers.place.put_at({her_x, 0, 0});
            entity.on = true, other.on = false;
            game_entities().m_player = target ? EntityHandle(&hers) : EntityHandle();
            std::erase(game_entities().m_waiting, &statue);
            statue.name = StringId("LE_StatueArachnus");
            if (has_statue) game_entities().m_waiting.push_back(&statue);
            navigation = std::make_unique<CAINavigationComponent>();
            navigation->entity = &entity;
            navigation->pre_begin_play();
            NavigationOrder before;
            before.kind = NavigationOrder::Kind::kStand, before.look = Vector3{9, 9, 9}, before.how_much = 9.0f, before.place = Vector3{7, 7, 7}, before.when_there = [](CEntity&) {};
            navigation->order(before, true);
            navigation->m_has_order = false;
            entity.ways[size_t(Way::kAINavigation)] = navigation.get();
            entity.ways[size_t(Way::kModelUpdater)] = nullptr;
        } else if (what == "around") {
            const uint32_t there = in.next();
            ai.m_other = there ? EntityHandle(&other) : EntityHandle();
            other.ways[size_t(Way::kAnimation)] = there == 2 ? nullptr : &other_plays.component;
            spawns.m_route = in.next() ? StringId("within") : StringId();
            const float least = in.real(), most = in.real();
            auto& shape = static_cast<CircleShape&>(*within.shape);
            shape.m_middle = {(least + most) / 2, 0}, shape.m_radius = (most - least) / 2;
            const bool left = in.next(), right = in.next();
            const float left_x = in.real(), right_x = in.real();
            ai.m_arena_left.reset(), ai.m_arena_right.reset();
            if (left) ai.m_arena_left = Vector3{left_x, 0, 0};
            if (right) ai.m_arena_right = Vector3{right_x, 0, 0};
        } else if (what == "begins") {
            ai.m_ram.begins();
            ordered(), shows = true;
            std::printf("rams %d goes back", ai.m_ram.m_rams), say(ai.m_ram.m_bounce), std::puts("");
        } else if (what == "rams") {
            ai.m_ram.ram(entity);
            ordered();
        } else if (what == "there") {
            const auto* const mode = navigation->mode();
            if (mode->m_order.when_there && *mode->m_order.when_there) (*mode->m_order.when_there)(entity);
        } else if (what == "met") {
            ai.m_ram.m_bounce = {in.real(), 0, 0};
            ai.m_ram.met(entity, Touch{});
            ordered(), shows = true;
        } else if (what == "over") {
            ai.m_target_inside = in.next(), ai.m_ram.m_rams = int32_t(in.next());
            ai.m_values.set(kRam.hash(), kRams, int32_t(in.next()));
            ai.m_ram.event_148();
            ordered(), shows = true;
            std::printf("rams %d\n", ai.m_ram.m_rams);
        } else if (what == "ends") {
            const int32_t asked = int32_t(in.next());
            ai.m_values.set(kRam.hash(), kRams, asked), ai.m_values.set(CAIComponent::section(), kNext, String("RAM"));
            ai.m_ram.ends();
            int32_t now = asked;
            String next;
            ai.m_values.get(kRam.hash(), kRams, &now), ai.m_values.get(CAIComponent::section(), kNext, &next);
            if (now != asked) std::printf("sets NumRams %x in RAM\n", uint32_t(now));
            if (std::strcmp(next.c_str(), "RAM")) std::printf("sets NextAttack %s in Params\n", next.c_str());
        } else if (what == "arena") {
            std::printf("in the arena %d\n", ai.target_in_arena());
        } else if (what == "feet") {
            ai.get_on_feet(in.next() ? StringId("mb2stunned") : StringId());
            shows = true;
        } else if (what == "event") {
            ai.happened(int16_t(in.next()), nullptr);
            shows = true;
        } else if (what == "hit" || what == "ignores") {
            const uint32_t kind = in.next();
            touched.m_kind = kind == 0 ? StringId() : StringId(kind == 1 ? "intro" : "Character");
            ai.m_is_awake = in.next();
            Hit hit;
            hit.m_kinds = in.next();
            hit.m_by = in.next() ? &hers : nullptr;
            hers.place.put_at({in.real(), 0, 0});
            moves.in_air = in.next();
            hit.m_touched = in.next() ? touched.m_collider.get() : nullptr;
            if (what == "hit") {
                std::string answer = "answer " + std::to_string(int(ai.met_hit(hit)));
                std::printf("%s\nawake %d\n", answer.c_str(), ai.m_is_awake);
                shows = true;
            } else {
                std::printf("ignores %d\n", settings.ignores(entity, hit));
            }
        } else if (what == "step") {
            ai.m_is_awake = in.next();
            const float there = in.real();
            her_shape.m_place.rows[0][3] = there, her_shape.m_bounds_are_old = true, her_shape.tell_of_change();
            ai.step(1.0f / 30);
            std::printf("awake %d\n", ai.m_is_awake);
        } else if (what == "box") {
            entity.mCC = in.vector(), entity.mD8 = in.real();
            const Bounds3 box = settings.fight_box(entity);
            std::printf("box"), say(box.least), say(box.most), std::puts("");
        } else if (what == "roll") {
            moves.m_looked = in.real();
            const float before = in.real();
            entity.mC0 = in.real();
            moves.m_rolled = in.vector();
            const Matrix master = in.matrix(), place = in.matrix(), parent = in.matrix();
            joints[1].m_in_model = parent;
            drawn.m_place = {}, drawn.m_place.take_matrix(place);
            joints[0].m_in_model = product(inverse(place), master);
            entity.ways[size_t(Way::kModelUpdater)] = &model;
            moves.origin.x = before, moves.is_enabled = false;
            moves.roll();
            std::printf("rolled"), say(moves.m_rolled), std::printf(" %x\n~", bits(moves.m_looked));
            for (const auto& each : drawn.m_motion->m_pose.m_places[0].rows)
                for (const float value : each) std::printf("%x ", bits(value));
            std::puts("");
        } else if (what == "chase") {
            const auto name = [&in] {
                const uint32_t which = in.next();
                return which == 0 ? StringId() : StringId(which == 1 ? "jumpfront" : "nothing");
            };
            chase.m_jump_long = name(), chase.m_jump = name(), chase.m_jump_short = name();
            chase.begin();
            std::printf("ways"), say(chase.m_way_long), say(chase.m_way), say(chase.m_way_short), std::puts("");
        }
        if (shows) creatures();
        std::puts("."), std::fflush(stdout);
    }
}
