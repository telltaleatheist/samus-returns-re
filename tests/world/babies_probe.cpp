// The Baby Metroid's AI, its flight and its nodes, on the requests of tests/world/babies.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/baby_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/screen_point.h"
#include "game/world/aim_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/ai_steering.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_movement.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"
#include "game/world/nav_mesh.h"
#include "game/world/ridley_room.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/smart_object.h"
#include "made_up_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

struct Looks : CComponent {
    bool out = false;
    bool is_out_of_view() const override { return out; }
};
// It says what it is asked for.
struct Moves : CBabyHatchlingMovement {
    void ask_to_go(const Vector3* way, const Vector3* look, const float* much) override {
        std::printf("asks");
        for (const float each : {way->x, way->y, way->z, look->x, look->y, look->z, *much}) std::printf(" %x", bits(each));
        std::puts("");
    }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};

// The joints that there are, where the picture is, and who has the joint of an elevator.
const CEntity *samus = nullptr, *elevator = nullptr;
bool has_hand = false, has_place = false;
Vector3 hand{0, 0, 0}, in_elevator{0, 0, 0};
int32_t seen_from[2] = {0, 0};
std::optional<Bounds2> room;                         // of Ridley

void tag(MadeUpActions& of, const char* name, bool on) {
    auto* const action = const_cast<Action*>(of.m_node.m_playing.m28);
    if (!on || !action) return;
    ActionCall& call = action->calls.emplace_back();
    call.name = StringId(name), call.whole = true;
    call.spans.emplace_back().last = 1000;
    call.spans.back().arguments = std::make_unique<NamedValues>();
}

struct World {
    CEntity baby, usable;
    CEntity &her = *new CEntity, &object = *new CEntity;   // these stay to the end
    CCharClassBabyHatchlingAIComponent settings;
    CBabyHatchlingAIComponent ai;
    Moves moves;
    CCharClassEnemyMovement moves_so;
    CCharClassAINavigationComponent goes_so;
    CAINavigationComponent navigation;
    Life life;
    Looks looks;
    CSamusMovement& stands = *new CSamusMovement;
    CMorphBallMovement& rolls = *new CMorphBallMovement;
    CAimComponent& aims = *new CAimComponent;
    MadeUpActions plays{baby, {"relax", "run", "relaxspecial0", "relaxspecial1", "relaxspecial2", "turn0l", "turn0r", "turn1l", "turn1r", "turn2l", "turn2r", "teleportinit", "teleportend", "relaxinteract0", "ridleystage2special0", "ridleystage2special1", "ridleystage2special2"}};
    MadeUpActions hers{her, {"stand", "useinit", "usecharge", "usechargeinit", "usechargeend", "useplatform", "useplatformend", "useplatforminit", "useteleporterend", "useteleporterinit", "useelevator"}};
    Collider own_body, her_body, touched, rock;
    CCollisionComponent touched_part, colliders;
    Collider& circle = *new Collider;                // the row's
    CSmartObjectComponent& smart = *new CSmartObjectComponent;
    CCharClassComponent named;
    LevelShapes cave;
    NavMesh mesh;
    CBabyHatchlingFollowAction follows;
    CBabyHatchlingChangeSnap snaps;
    CBabyHatchlingDistanceToTargetPointLessThan near;
    CBabyHatchlingIsSamusUsingCondition uses;
    CBabyHatchlingNavigateToTargetBlock flies;
    CBabyHatchlingDestroyTargetBlock eats;
    CBabyHatchlingLockTargetBlock locks;
    CBabyHatchlingHasTargetBlock has;
    CBabyHatchlingOnUseAction helps;
    CBabyHatchlingSamusShipAction sails;
    Scenario& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    CGrabComponent& holds = *new CGrabComponent;
    Space walls{StringId("blocks")};                                     // of the blocks, which its circle isn't to meet
    Blocks blocks{walls};

    World() {
        samus = &her, elevator = &usable;
        g_nav_mesh = &mesh, g_level_shapes = &cave;
        settings.set_defaults();
        ai.take_settings(&settings, false), navigation.take_settings(&goes_so, false), moves.settings = &moves_so;
        for (CComponent* const each : {static_cast<CComponent*>(&ai), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&navigation), static_cast<CComponent*>(&life), static_cast<CComponent*>(&looks),
                                       static_cast<CComponent*>(&colliders)})
            each->entity = &baby;
        for (CComponent* const each : {static_cast<CComponent*>(&stands), static_cast<CComponent*>(&rolls), static_cast<CComponent*>(&aims)}) each->entity = &her;
        baby.ways[size_t(Way::kAI)] = &ai, baby.ways[size_t(Way::kMovement)] = baby.ways[size_t(Way::kEnemyMovement)] = &moves, baby.ways[size_t(Way::kAINavigation)] = &navigation;
        baby.ways[size_t(Way::kLife)] = &life, baby.ways[size_t(Way::kModelUpdater)] = &looks, baby.ways[size_t(Way::kCollision)] = &colliders;
        her.ways[size_t(Way::kAnimation)] = &hers.m_part, her.ways[size_t(Way::kMorphBallMovement)] = &rolls;
        ai.is_enabled = moves.is_enabled = false;    // so that the steps that others compare do nothing
        moves.m_usual = &own_body;
        game_entities().m_player = EntityHandle(&her);
        touched.m_part = &touched_part, touched_part.entity = &object;
        named.name = StringId("SMARTOBJECT"), smart.settings = &named, smart.entity = &object;
        rock.m_shape = std::make_unique<PolygonsShape>(), rock.m_layers = 1, rock.m8A = true, cave.m_space.add(rock);
        circle.m_shape = std::make_unique<CircleShape>(), circle.m_name = StringId("SteeringRepulsion"), circle.m_part = &colliders;
        colliders.m_rows.emplace_back(), colliders.m_rows.back().m_name = circle.m_name, colliders.m_rows.back().m_collider.reset(&circle);
        for (CBehavior* const each : {static_cast<CBehavior*>(&follows), static_cast<CBehavior*>(&snaps), static_cast<CBehavior*>(&near), static_cast<CBehavior*>(&uses),
                                      static_cast<CBehavior*>(&flies), static_cast<CBehavior*>(&eats), static_cast<CBehavior*>(&locks), static_cast<CBehavior*>(&has), static_cast<CBehavior*>(&helps), static_cast<CBehavior*>(&sails)}) each->m_entity = &baby;
        navigation.pre_begin_play();
    }

    void begin(Words& in) {
        crt::seed_random(in.next());
        settings.m_through_blocks = in.next();
        std::vector<uint8_t> bytes;
        const std::string text = in.text();
        for (size_t i = 0; i + 1 < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
        if (!mesh.read(bytes, nullptr)) std::puts("no polygons");
        for (uint32_t left = in.next(); left--;) mesh.m_polygons[in.next()].m_open = false;
        settings.m_beside = in.real(), settings.m_over = in.real();
        ai.m_flies_about = in.next(), ai.m_fly_period = in.real(), ai.m_fly_height = in.real(), ai.m_fly_width = in.real();
        const bool has_depth = in.next();
        const float depth = in.real();
        if (has_depth) ai.m_values.set(CAIComponent::section(), StringId("fSnapZ"), depth);
        const float half = in.real(), high = in.real();
        own_body.m_bounds.least = {-half, -high}, own_body.m_bounds.most = {half, high}, own_body.m_bounds_are_old = false;
        baby.ways[size_t(Way::kAnimation)] = in.next() ? &plays.m_part : nullptr;
        plays.now_plays("relax"), plays.m_node.m_playing.m14 = 0;
        CBabyHatchlingFollowAction& f = follows;
        f.m_speed = in.real(), f.m_reached = in.real(), f.m_far = in.real(), f.m_turn_speed = in.real(), f.m_special_chance = in.real(), f.m_turn_chance = in.real();
        f.m_specials = int32_t(in.next()), f.m_turns = int32_t(in.next());
        near.m_near = in.real(), near.m_to_block = in.next();
        auto& polygons = static_cast<PolygonsShape&>(*rock.m_shape);
        polygons.m_polygons.append(Polygon{});
        Polygon& one = polygons.m_polygons.begin()[0];
        one.m_closed = true;
        for (uint32_t left = in.next(); left--;) {
            Polygon::Corner corner;
            corner.at.x = in.real(), corner.at.y = in.real();
            one.m_corners.append(corner);
        }
        polygons.m_bounds_are_old = rock.m_bounds_are_old = true, rock.find_bounds(), cave.m_space.sort();
        static_cast<CircleShape&>(*circle.m_shape).m_radius = in.real();
        flies.m_far = in.real(), flies.m_stops = in.next(), flies.m_least_speed = in.real(), flies.m_speed = in.real(), flies.m_reached = in.real();
        eats.m_waits = in.next(), has.m_for = in.real();
        helps.m_speed = in.real(), helps.m_exception_speed = in.real(), moves_so.motion_speed = in.real(), helps.m_special = StringId("relaxinteract"), sails.m_path = StringId("path");
        make_blocks(in);
    }

    void make_blocks(Words& in) {
        g_level_blocks = &blocks;
        for (uint32_t left = in.next(); left;) {
            const bool on = in.next();
            const Vector3 at = in.three();
            const uint32_t columns = in.next(), rows = in.next(), count = in.next();
            BlockGroup& group = *blocks.m_groups.emplace_back(std::make_unique<BlockGroup>(uint32_t(blocks.m_groups.size() + 1), count));
            group.m_on = on, group.m_origin = at, group.m_columns = columns, group.m_rows = rows;
            group.m_grid.assign(size_t(columns) * rows, BlockGroup::kNone);
            for (uint32_t i = 0; i < count; ++i) {
                Block& block = group.m_blocks.emplace_back();
                block.m_kind = BlockKind(in.next()), block.m_column = in.next(), block.m_row = in.next(), block.m_state = BlockState(in.next());
                block.m_at = {crt::canonical(at.x + 100.0f * float(block.m_column)), crt::canonical(at.y + 100.0f * float(block.m_row))}, block.m_group = &group;
                group.m_grid[block.m_row * columns + block.m_column] = i;
            }
            left -= 7 + 4 * count;
        }
    }

    void sail(Words& in) {
        const bool has_room = in.next();
        Bounds2 its;
        its.least.x = in.real(), its.least.y = in.real(), its.most.x = in.real(), its.most.y = in.real();
        room = has_room ? std::optional(its) : std::nullopt;
        std::vector<Vector3> places(in.next() / 3);
        for (Vector3& each : places) each = in.three();
        level.m_paths.clear();
        level.m_paths.push_back({StringId("path"), {places}});
        game_entities().m_scenario = &level;
        sails.begin();
        game_entities().m_scenario = nullptr;
    }

    int number_of(const Block& block) const {
        int before = 0;
        for (const auto& group : blocks.m_groups) {
            if (group.get() == block.m_group) return before + int(&block - group->m_blocks.data());
            before += int(group->m_blocks.size());
        }
        return -1;
    }

    // How all is around it.
    void around(Words& in) {
        baby.place.put_at(in.three());
        baby.place.take_angles({0, in.real(), 0});
        her.place.put_at(in.three());
        her.place.take_angles({0, in.real(), 0});
        circle.m_place.rows[0][3] = baby.place.place().x, circle.m_place.rows[1][3] = baby.place.place().y;
        moves.real_speed_length = in.real(), looks.out = in.next();
        const uint32_t way = in.next();              // 0: none, 1: she stands, 2: the ball
        CCharacterMovement* const now = way == 2 ? static_cast<CCharacterMovement*>(&rolls) : &stands;
        her.ways[size_t(Way::kPlayerMovement)] = way ? now : nullptr;
        her.ways[size_t(Way::kMovement)] = now;
        now->in_air = in.next(), now->real_speed_length = in.real();
        stands.m_usual = rolls.m_usual = in.next() ? &her_body : nullptr;
        her_body.m_bounds.least.x = in.real(), her_body.m_bounds.least.y = in.real(), her_body.m_bounds.most.x = in.real(), her_body.m_bounds.most.y = in.real(), her_body.m_bounds_are_old = false;
        const uint32_t touches = in.next();          // 0: nothing, 1: something else, 2: what can be used, 3: with the part that is
        stands.kept_touch.m_collider = touches ? Handle<Collider>(&touched) : Handle<Collider>();
        object.parts.clear();
        if (touches > 1) object.parts.append(&smart);
        smart.m_usable = touches > 2 ? EntityHandle(&usable) : EntityHandle();
        rolls.moves_as = in.next() ? BallWay::kHolds : BallWay::kRolls;
        rolls.kept_touch.m_collider = in.next() ? Handle<Collider>(&touched) : Handle<Collider>();
        rolls.kept_touch.m_contact.m_normal = in.three(), rolls.look = in.three();
        const uint32_t aim = in.next();
        her.ways[size_t(Way::kAim)] = aim ? &aims : nullptr, aims.m_state = aim == 2 ? AimState::kFree : AimState::kUsual;
        if (const std::string name = in.text(); !name.empty()) plays.now_plays(name), plays.m_node.m_playing.m14 = 0;
        if (hers.m_node.m_playing.m28) const_cast<Action*>(hers.m_node.m_playing.m28)->calls.clear();
        hers.now_plays(in.text()), hers.m_node.m_playing.m14 = 0;
        tag(hers, "Hang", in.next()), tag(hers, "Climbing", in.next());
        has_hand = in.next(), hand = in.three(), has_place = in.next(), in_elevator = in.three();
        g_game->m_time_played = in.real(), g_time_speed = in.real();
        seen_from[0] = int32_t(in.next()), seen_from[1] = int32_t(in.next());
        const uint32_t held = in.next();             // 1: neither way, 2: she holds, 3: she is held
        her.ways[size_t(Way::kGrab)] = held ? &holds : nullptr;
        holds.m_target = held == 2 ? EntityHandle(&object) : EntityHandle(), holds.m_holder = held == 3 ? EntityHandle(&object) : EntityHandle();
    }

    void show() const {
        const Vector3& at = baby.place.place();
        std::printf("helps %x %x %d sails %x %d", bits(helps.m_goal.x), bits(helps.m_goal.y), helps.m_played, bits(sails.m_at), sails.m_last);
        for (const float value : {sails.m_room.least.x, sails.m_room.least.y, sails.m_room.most.x, sails.m_room.most.y}) std::printf(" %x", bits(value));
        for (const float value : sails.m_parts) std::printf(" %x", bits(value));
        std::printf("\nat %x %x %x drifts %x depth %x %x %x\n", bits(at.x), bits(at.y), bits(at.z), bits(baby.drift_factor), bits(moves.m_depth), bits(moves.m_depth_to), bits(moves.m_depth_speed));
        std::printf("goal %d %x %x moved %x %x uses %d right %d other %d smooths %d waits %d\n", ai.m_has_goal, bits(ai.m_goal.x), bits(ai.m_goal.y), bits(ai.m_goal_moved.x), bits(ai.m_goal_moved.y), ai.m_she_uses,
                    ai.m_right_side, ai.m_other_side, ai.m_smooths, ai.m_to_goal);
        const CBabyHatchlingFollowAction& f = follows;
        std::printf("follows %d told %d from %x %x to %x %x in %x %x", int(f.m_state), f.m_may_choose, bits(f.m_from.x), bits(f.m_from.y), bits(f.m_goal.x), bits(f.m_goal.y), f.m_own_polygon, f.m_goal_polygon);
        for (const float value : {f.m_speed_now, f.m_away, f.m_hurries_for, f.m_both_chances}) std::printf(" %x", bits(value));
        std::printf(" slow %d last %d %d way", f.m_time_is_slow, f.m_turned_last, f.m_last);
        for (const auto& line : f.m_way.lines)
            for (size_t i = 0; i < line.size(); ++i) std::printf(" %x %x %d", bits(line[i].x), bits(line[i].y), int(f.m_way.narrow.at(i)));
        std::puts("");
        std::printf("goes %d", navigation.m_has_order);
        const NavigationMode* const mode = navigation.mode();
        for (const Vector3& each : {navigation.m_place, navigation.m_look}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
        std::printf(" %x by %d", bits(navigation.m_how_much), mode ? int(mode->m_kind) : 0);
        if (const auto* const steers = dynamic_cast<const SteeringMode*>(mode)) {
            const auto place = [](int32_t number) { return number == FollowingMode::kNowhere ? std::string("none") : std::to_string(number); };
            std::printf(" on %s %s %d %d narrow %d", place(steers->m_at).c_str(), place(steers->m_at == FollowingMode::kNowhere ? steers->m_at : steers->m_before).c_str(), steers->m_way, steers->m_has_next, steers->m_is_narrow);
            for (const float value : {steers->m_to.x, steers->m_to.y, steers->m_speed.x, steers->m_speed.y, steers->m_wanted_speed.x, steers->m_wanted_speed.y}) std::printf(" %x", bits(value));
        }
        std::printf("\nblock %s keeps %d for %x flies %d %x %x way", ai.m_block ? std::to_string(number_of(*ai.m_block)).c_str() : "none", ai.m_keeps_block, bits(ai.m_block_for), int(flies.m_goes), bits(flies.m_goal.x), bits(flies.m_goal.y));
        if (ai.m_block)
            for (const auto& line : ai.m_block_way.lines)
                for (size_t i = 0; i < line.size(); ++i) std::printf(" %x %x %d", bits(line[i].x), bits(line[i].y), int(ai.m_block_way.narrow.at(i)));
        std::printf("\nplays %s %d\n", plays.m_node.m94.c_str(), plays.m_node.m_playing.m14);
    }
};

}  // namespace

bool msr::game::place_of_joint(const CEntity& entity, const StringId& name, Vector3* out) {
    const bool is_her = &entity == samus && name == StringId("DC_Grab"), is_its = &entity == elevator && name == StringId("DC_Baby");
    if (!(is_her && has_hand) && !(is_its && has_place)) return false;
    *out = is_her ? hand : in_elevator;
    return true;
}
const msr::StringId* msr::game::second_joint(const CEntity&) { return nullptr; }
std::optional<msr::game::Bounds2> msr::game::ridleys_room() { return room; }
msr::game::ScreenPoint msr::game::on_screen(const CameraView&, const PassView&, const Vector3&) { return {}; }
bool msr::game::is_on_screen(const Vector3&) { return true; }
// A picture without depth: four units to a point.
bool msr::game::find_on_screen(const Vector3& at, uint32_t, ScreenPoint& out) {
    out.x = int32_t(std::floor((double(at.x) - seen_from[0]) / 4)) + 200, out.y = 120 - int32_t(std::floor((double(at.y) - seen_from[1]) / 4));
    return true;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard, new (&g_game->m_scenario) StringId("a");
    World* world = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "circle") {                      // asked by the other side, so that both are told of the same: what its own meets
            ShortTouchList touches;
            world->cave.m_space.test_shape(uint16_t(in.next()), *world->circle.m_shape, world->circle.m_place, &touches);
            for (uint32_t i = 0; i < touches.m_count; ++i) {
                const Contact& its = touches.m_touches[i].m_contact;
                std::printf("0 %x", touches.m_touches[i].m_edge);
                for (const float value : {its.m_at.x, its.m_at.y, its.m_at.z, its.m_normal.x, its.m_normal.y, its.m_normal.z}) std::printf(" %x", bits(value));
                std::printf(" %x\n", unsigned(its.m_says));
            }
            std::puts("."), std::fflush(stdout);
            continue;
        }
        if (what == "new") {
            world = new World;                       // the last one stays, as others may know of it
            world->begin(in);
        } else if (what == "around") {
            world->around(in);
        } else if (what == "enters") {
            world->ai.m_to_goal = true;
        } else if (what == "step") {
            world->ai.step(in.real());
        } else if (what == "goes") {
            world->navigation.step(in.real());
        } else if (what == "moves") {
            world->moves.step(in.real());
        } else if (what == "jumps") {
            std::printf("jumps %d\n", world->ai.jump_out_of_view());
        } else if (what == "begins") {
            world->follows.begin();
        } else if (what == "told") {
            world->follows.happened(0, nullptr);
        } else if (what == "runs") {
            std::printf("runs %d\n", int(world->follows.run(in.real())));
        } else if (what == "ends") {
            world->follows.ends(BehaviorStatus::kAborted);
        } else if (what == "snaps") {
            CBabyHatchlingChangeSnap& its = world->snaps;
            its.m_depth = in.real(), its.m_depth_name = StringId(in.text().c_str()), its.m_speed = in.real();
            its.begin();
            std::printf("snaps %x %d\n", bits(its.m_to), int(its.m_goes));
        } else if (what == "helps") {
            world->helps.begin();
        } else if (what == "helping") {
            std::printf("helping %d\n", int(world->helps.run(in.real())));
        } else if (what == "leaves") {
            world->helps.ends(BehaviorStatus::kAborted);
        } else if (what == "sails") {
            world->sail(in);
        } else if (what == "sailing") {
            std::printf("sailing %d\n", int(world->sails.run(in.real())));
        } else if (what == "locks") {
            world->locks.m_locks = in.next();
            world->locks.begin();
            std::printf("locks %d\n", int(world->locks.run(0)));
        } else if (what == "flies") {
            world->flies.begin();
        } else if (what == "flying") {
            std::printf("flying %d\n", int(world->flies.run(in.real())));
        } else if (what == "lands") {
            world->flies.ends(BehaviorStatus::kAborted);
        } else if (what == "eats") {
            const Block* const block = world->ai.m_block;
            const bool stood = block && block->m_state != BlockState::kBroken;
            world->eats.begin();
            if (stood && block->m_state == BlockState::kBroken) std::printf("breaks %d\n", world->number_of(*block));
            std::printf("eats %d\n", int(world->eats.run(0)));
            crt::seed_random(in.next());
        } else if (what == "closes") {           // or opens: a polygon; whether the ways of what follows her and to a block are good, and how many hear of the next
            NavPolygon& its = world->mesh.m_polygons[in.next()];
            its.set_open(in.next());
            std::printf("heard %d %d %zu\n", world->follows.m_way.is_good, world->ai.m_block_way.is_good, world->mesh.m_told.size());
        } else if (what == "asks") {
            std::printf("holds %d %d %d %d\n", world->near.holds(), world->uses.holds(), int(world->snaps.run(0)), world->has.holds());
        }
        world->show();
        std::puts("."), std::fflush(stdout);
    }
}
