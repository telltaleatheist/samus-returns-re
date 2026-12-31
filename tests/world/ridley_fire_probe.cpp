// Ridley's balls and his sweep of fire, on the requests of tests/world/ridley_fire.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "crt/random.h"
#include "effects_noted.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/object_place.h"
#include "game/graphics/skeleton.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/shock_wave.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::string row(std::initializer_list<float> them) {
    std::string its;
    for (const float each : them) add_number(its, each);
    return its;
}
std::string row(const Vector3& it) { return row({it.x, it.y, it.z}); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string word() { std::string value; return line >> value, value; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x\n", action.name.c_str(), bits(seconds), flags); }
};
struct Neck : CLookAtPosControl {
    Neck() { m_control = std::make_unique<JointControl>(); }
    void started() override { m_control->m04 = 1, std::puts("neck turned on"); }
    void stopped() override { m_control->m04 = 0, std::puts("neck turned off"); }
};

// The files of what he shoots, each with its movement alone, and of the wave.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        const bool is_wave = path.find("shockwave") != std::string::npos;
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text(is_wave ? "SHOCKWAVE" : "MOVEMENT"), text(is_wave ? "CShockWaveComponent" : path.find("sweep") != std::string::npos ? "CRidleyFireSweepBallMovement" : "CRidleyFireBallMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{!is_wave});
        if (!is_wave) text("SetCollisionParams"), put(uint8_t{0}), put(uint8_t{0}), put(int32_t{1}), put(uint32_t{0xEF4FD486}), put('s'), text("GENERIC");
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

// Where a ball begins there is a wall, or nothing.
struct Boxed {
    Collider wall;
    LevelShapes level;
    Boxed(bool there, const Vector3& at) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = {at.x - 5, at.y - 5}, box->m_most = {at.x + 5, at.y + 5};
        wall.m_shape = std::move(box), wall.set_layers(0xFFFF), wall.m8A = wall.m_in_tree = true, wall.m_whose = Whose::kLevels;
        if (there) level.m_space.add(wall), level.m_space.sort();
    }
};

bool spins = false;
uint32_t next_random = 0;

struct Settings : CCharClassRidleyAIComponent {
    using CCharClassRidleyAIComponent::m_presets;
};
struct Ball : CRidleyFireBallMovement {
    const Hit& hit() const { return m_hit; }
};

}  // namespace

int32_t msr::crt::random() { return int32_t(next_random); }
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return game_entities().m_player.get() == &who && std::string(tag) == "Spin Jump" && spins; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    lua::g_state = lua::new_state();
    listen_to_sounds();
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    auto& classes = *new ActorClasses(files);
    for (const char* const each : {"ridleyfireball", "ridleyfireballbig", "ridleyfiresweepball", "floorshockwave"}) classes.load(StringId(each), (std::string("memory:") + each).c_str());

    CEntity &his = *new CEntity, &hers = *new CEntity;
    his.on = hers.on = true, his.waits_for_group = hers.waits_for_group = false;
    auto& settings = *new Settings;
    settings.m_presets = 3;
    auto& ai = *new CRidleyAIComponent;
    ai.take_settings(&settings, false);
    auto& samus = *new CSamusMovement;
    auto& ball = *new CMorphBallMovement;
    ai.entity = &his, samus.entity = ball.entity = &hers;
    auto& model = *new CModelUpdaterComponent;
    model.entity = &his, model.m_held = new HeldModel;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(1);
    skeleton->m_settled = true;
    Joint& mouth = skeleton->m_joints[0];
    mouth.m_name = StringId("C01_Head_SKN");
    object->m_skeleton.reset(skeleton);
    model.m_held->m_object.m_item->m_drawn = object;

    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Node;
    auto& group = *new ActionGroup{StringId("Default")};
    auto* const set = new ActionSet(StringId("FullBody"), 1, &group);
    AnimationTreeFile::Part whole_body;
    whole_body.name = set->name;
    group.sets.add(set->name, set);
    const auto add_action = [&](const char* name) {
        auto* const its = new Action(1);
        its->name = StringId(name), its->set = set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
        set->actions.add(its->name, its);
        return its;
    };
    Action* const ended[] = {add_action("attackfiresweepside"), add_action("airrelax")};
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = &his, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    auto& neck = *new Neck;
    static const AnimationTreeFile::Part its_neck{.name = StringId("neck")};
    neck.m_part = &its_neck;
    tree.m_controls.push_back(std::unique_ptr<CBoneControl>(&neck));
    animation.entity = &his, animation.m_tree = &tree, animation.m_actions = &group;
    auto& life = *new CEnemyLifeComponent;
    life.entity = &his, life.m_most = 100, ai.m_preset = 2;
    his.ways[size_t(Way::kLife)] = &life, his.ways[size_t(Way::kAI)] = &ai, his.ways[size_t(Way::kAnimation)] = &animation;

    CCharClassRidleyFireBallsAttack its_balls;
    CCharClassRidleyFireSweepAttack its_sweep;
    CRidleyFireBallsAttack& balls = ai.m_fire_balls_air;
    CRidleyFireSweepAttack& sweep = ai.m_fire_sweep;
    balls.m_entity = sweep.m_entity = &his;
    balls.take_settings(&its_balls), sweep.take_settings(&its_sweep);

    // Of neither kind of the Zeta's balls, his own part is all that comes of a hit.
    const auto are = [&classes](CCharClassZetaFireBallMovement::Kind kind) {
        for (const char* const each : {"ridleyfireball", "ridleyfireballbig", "ridleyfiresweepball"})
            for (const auto& part : classes.find(StringId(each))->parts)
                if (auto* const its = dynamic_cast<CCharClassZetaFireBallMovement*>(part.get())) its->m_kind = kind;
    };
    std::unique_ptr<Boxed> level;
    auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
    // What was made, by its text, as one that is gone at once waits elsewhere.
    const auto shots = [&] {
        std::vector<std::string> said;
        for (const bool gone : {false, true})
            for (const CEntity* const made : gone ? going : waiting) {
                if (!gone && made->is_going) continue;
                const auto& flies = dynamic_cast<const CProjectileMovement&>(*made->part(StringId("MOVEMENT")));
                said.push_back(std::string(made->actor_class->name.c_str()) + " at" + (gone ? " its hit" : row(made->place.place())) + " turned" + row(ObjectPlace(made->place).angles()) + " way" + row(flies.way) + " speed" +
                               row({flies.how_much, flies.m_falls_by}) + " his " + std::to_string(flies.m_shooter.get() == &his) + " gone " + std::to_string(gone));
            }
        std::ranges::sort(said);
        for (const std::string& each : said) std::puts(each.c_str());
        waiting.clear(), going.clear();              // those of before are left as they are
        sounds_asked.clear(), noted.clear();         // of what one met at once
    };
    const auto say_balls = [&] {
        std::printf("looks %d level %d shot %d at%s neck%s %x\n", balls.m_looks, balls.m_shoots_level, balls.m_has_shot, row(balls.m_at).c_str(),
                    row({neck.m28, neck.m2C, neck.m40[0], neck.m40[1], neck.m40[2], neck.m5C[3], neck.m5C[4], neck.m5C[5], neck.m78}).c_str(), uint32_t(neck.m58) | uint32_t(neck.m5A) << 16);
    };
    const auto say_sweep = [&] { std::printf("sweeps %d of %d far %x to %x\n", sweep.m_sweeps, sweep.m_all_sweeps, bits(sweep.m_far), bits(sweep.m_wants_far)); };

    Ball* fire = nullptr;                            // the one that meets something
    CRidleyFireSweepBallMovement* fire_down = nullptr;
    CEntity* flying = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.word();
        if (what == "stands") {
            his.place.put_at(words.three()), his.place.take_angles({0, words.real(), 0});
            hers.place.put_at(words.three());
            ai.m_room.least.x = words.real(), ai.m_room.most.x = words.real(), ai.m_target_stands_for = words.real(), ai.m_target_high_for = words.real();
            const uint32_t as = words.next();        // nothing, herself, or as a ball
            const float speed = words.real();
            samus.real_speed.x = ball.real_speed.x = speed;
            spins = words.next(), samus.space_jumps = spins;
            hers.ways[size_t(Way::kMovement)] = as == 1 ? static_cast<CComponent*>(&samus) : as == 2 ? &ball : nullptr;
            hers.ways[size_t(Way::kSamusMovement)] = as == 1 ? &samus : nullptr, hers.ways[size_t(Way::kMorphBallMovement)] = as == 2 ? &ball : nullptr;
            ball.moves_as = BallWay(words.next()), ball.kept_touch.m_contact.m_normal.x = words.real();
            game_entities().m_player = words.next() ? EntityHandle(&hers) : EntityHandle();
        } else if (what == "mouth") {
            his.ways[size_t(Way::kModelUpdater)] = words.next() ? &model : nullptr;
            const Vector3 at = words.three();
            mouth.m_in_model = scale_matrix(1, 1, 1);
            mouth.m_in_model.rows[0][3] = at.x, mouth.m_in_model.rows[1][3] = at.y, mouth.m_in_model.rows[2][3] = at.z;
            are(CCharClassZetaFireBallMovement::Kind::kNormal);
            level = std::make_unique<Boxed>(words.next(), at);
            g_level_shapes = &level->level;
        } else if (what == "his_balls") {
            its_balls.m_flying = CCharClassAttack::Flying(words.next()), its_balls.m_balls = CCharClassRidleyFireBallsAttack::Balls(words.next()), its_balls.m_speed = words.real();
            its_balls.m_most_up = words.real(), its_balls.m_most_down = words.real(), its_balls.m_head_turned = words.real();
        } else if (what == "balls") {
            const uint32_t does = words.next();
            does == 0 ? balls.begins() : does == 1 ? balls.event_148() : balls.ends();
            say_balls(), shots();
        } else if (what == "sweep") {
            const uint32_t does = words.next();
            node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
            if (does == 0) {
                its_sweep.m_least_sweeps = int32_t(words.next()), its_sweep.m_most_sweeps = int32_t(words.next()), next_random = words.next();
                ai.m_has_swept_fire = false;
                sweep.begins();
                std::printf("has swept %d\n", ai.m_has_swept_fire);
            } else if (does == 1) sweep.step(words.real());
            else if (does == 2) {
                const Action& now_over = *ended[words.next()];
                const uint32_t drain = words.next();
                life.m_life = drain ? 0 : life.m_most, ai.m_was_drained[0] = drain == 2;
                std::printf("goes on %d\n", sweep.action_ended(now_over));
            }
            else {
                LevelShapes* const here = std::exchange(g_level_shapes, nullptr);   // a wall doesn't end this one
                sweep.event_148();
                g_level_shapes = here;
            }
            say_sweep(), shots();
        } else if (what == "flies") {
            const bool down = words.next();
            flying = make_entity(game_entities(), "one", classes.find(StringId(down ? "ridleyfiresweepball" : "ridleyfireball")), kListed);
            waiting.clear();
            auto* const its = static_cast<CProjectileMovement*>(flying->part(StringId("MOVEMENT")));
            fire = down ? nullptr : static_cast<Ball*>(its), fire_down = down ? static_cast<CRidleyFireSweepBallMovement*>(its) : nullptr;
            are(CCharClassZetaFireBallMovement::Kind::kNone);
            flying->drift_factor = words.real(), flying->seconds_left = words.real();
            if (words.next()) its->set_shooter(&his);
            CTunableCharClassAttackComponent::s_tunable.ridley_fire_sweep_shockwave = words.real();
            if (down) {
                const_cast<CCharClassRidleyFireSweepBallMovement&>(dynamic_cast<const CCharClassRidleyFireSweepBallMovement&>(*its->settings)).m_shock_wave_effect = StringId(words.word().c_str());
                fire_down->pre_begin_play();
                std::printf("ahead %s\n", fire_down->m_made_ahead.c_str());
            }
        } else if (what == "meets") {
            const bool wall = words.next();
            Touch touch;
            touch.m_contact.m_at = words.three();
            CProjectileMovement& its = fire ? static_cast<CProjectileMovement&>(*fire) : *fire_down;
            std::printf("ends %d\n", wall ? its.hit_wall(touch) : its.hit_entity(touch, hers));
            if (fire && !wall) std::printf("turns %s\n", fire->hit().m_turns_to ? row(*fire->hit().m_turns_to).c_str() : "none");
            if (fire_down) std::printf("burst %d left %x\n", fire_down->m_has_burst, bits(flying->seconds_left));
            for (const CEntity* const made : waiting) {
                const ShockWave& so = static_cast<const CShockWaveComponent&>(*made->part(StringId("SHOCKWAVE"))).m_so;
                std::printf("sends %s '%s'%s at%s side %x all %d floor %d%s '%s' from %d aeion %d off %d\n", so.m_actor.c_str(), so.m_hit.m_damage_name.c_str(), row({so.m_hit.m_damage}).c_str(), row(so.m_at).c_str(), so.m_side,
                            so.m_reaches_all, so.m_on_floor, row({so.m_most, so.m_wide, so.m_tilt, so.m_seconds, so.m_stays, so.m_speed, so.m_goes, so.m_right, so.m_left}).c_str(), so.m_effect.c_str(), so.m_from.get() != nullptr,
                            so.m_aeion.has_value(), so.m_disables_for.has_value());
            }
            waiting.clear();
            say_sounds(), say_effects();
        } else if (what == "renews") {
            fire_down->renew();
            std::printf("burst %d\n", fire_down->m_has_burst);
        }
        std::puts("."), std::fflush(stdout);
    }
}
