// The guns of Samus's gun part on the requests of tests/world/guns.py, which has the original's side. stdin: a command to a line; stdout: after each the part, its
// guns, and a line with a dot.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/tunables/weapon_tunables.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/world/actor_classes.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_shapes.h"
#include "game/world/fire_component.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/grab_component.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/script_component.h"
#include "panels_noted.h"
#include "tanks_noted.h"

#include <optional>

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

// The trail of a shot: the colors that it is given.
struct Trail : EffectObject {
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    void set_mix_color(uint32_t which, const float (&color)[4]) override {
        char text[80];
        std::snprintf(text, sizeof text, "trail %u %x %x %x %x\n", which, std::bit_cast<uint32_t>(color[0]), std::bit_cast<uint32_t>(color[1]), std::bit_cast<uint32_t>(color[2]), std::bit_cast<uint32_t>(color[3]));
        said += text;
    }
    std::string said;
};

const char* const kParts[] = {"C01_Missile_Ch", "C01_MuzzleClosed_Ch", "C01_MuzzleOpened_Ch", "C01_SuperMissile_Ch"};

// Her model: four parts that can be shown, and one of another name.
struct Model : CComponent {
    DrawnModel item;
    bool has_joints = true;                          // without, what is fired leaves from where she is
    Model() {
        auto* const object = new ModelObject;
        for (const char* const each : kParts) object->m_ids.push_back({StringId(each)});
        item.m_drawn = object;
    }
    DrawnModel* drawn_model() override { return has_joints ? &item : nullptr; }
};

struct Gun : CGunComponent {
    using CGunComponent::hold_charge;
};
// Her action has one tag, or none.
struct Acts {
    CAnimatedNode node;
    ActionGroup group{StringId("Default")};
    ActionSet set{StringId(""), 1, &group};
    Action action{0};
    CAnimationComponent plays;
    Acts() {
        ActionCall& call = action.calls.emplace_back();
        call.name = StringId("Gun Unpossess Check Cant Fire"), call.whole = true, call.spans.emplace_back();
        action.set = &set, node.m_runs = true, node.m_playing.m28 = &action;
        plays.m_tree = new AnimationTree(AnimationTreeFile{StringId("made up")});   // the part deletes it
        plays.m_tree->m_animated.push_back(&node);
    }
};

// A wall all around where a missile leaves.
struct Wall {
    LevelShapes level;
    Collider box;
    explicit Wall(const Vector3& at) {
        auto its = std::make_unique<BoxShape>();
        its->m_least = {at.x - 8, at.y - 8}, its->m_most = {at.x + 8, at.y + 8};
        box.m_shape = std::move(its), box.set_layers(0xFFFF), box.m_whose = Whose::kLevels, box.m8A = box.m_in_tree = true;
        level.m_space.add(box), level.m_space.sort();
        g_level_shapes = &level;
    }
    ~Wall() { g_level_shapes = nullptr; }
};

struct Two {
    CEntity her, other;
    CInventoryComponent hers, others;
    CCharClassComponent settings;
    CInputComponent input;
    Gun gun, balls;
    Model model;
    CMovementComponent moves;
    CFireComponent fires;
    CAimComponent its_aim;                           // only for what the Grapple Beam's gun asks of it
    CScriptComponent script;
    CGrabComponent grabs;
    CEntity beam_actor;                              // the Grapple Beam, at rest
    CCharClassComponent of_beam;
    CGrappleBeamComponent beam;
    explicit Two(bool has_inventory) {
        if (has_inventory) her.ways[static_cast<size_t>(Way::kInventory)] = &hers;
        other.ways[static_cast<size_t>(Way::kInventory)] = &others;
        gun.entity = &her, gun.settings = &settings;
        balls.entity = &other, balls.settings = &settings;
        her.ways[static_cast<size_t>(Way::kGun)] = &gun;
        her.ways[static_cast<size_t>(Way::kInput)] = &input;
        her.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        her.ways[static_cast<size_t>(Way::kMovement)] = &moves;
        other.ways[static_cast<size_t>(Way::kGun)] = &balls;
        script.entity = &her, script.m_name.set("Heard"), her.ways[static_cast<size_t>(Way::kScript)] = &script;
        grabs.entity = &her, her.ways[static_cast<size_t>(Way::kGrab)] = &grabs;
        its_aim.entity = fires.entity = &her, gun.m_fire = &fires;
        settings.name = StringId("GUN"), other.parts.append(&balls);
        of_beam.name = StringId("MOVEMENT"), beam.settings = &of_beam, beam.entity = &beam_actor, beam_actor.parts.append(&beam);
        beam.rest();
        game_entities().m_first_player = EntityHandle(&her);
        game_entities().m_second_player = EntityHandle(&other);
    }
    // They aren't the entities' to delete, nor is the beam's actor the gun's.
    ~Two() {
        if (auto* const its = dynamic_cast<CGrappleBeamGun*>(gun.gun_of(StringId("grapplebeam")))) its->m_beam = {};
        other.parts.remove_at(0), beam_actor.parts.remove_at(0);
    }
};

void put_text(MemoryStream& to, const std::string& what) { to.write(what.c_str(), static_cast<uint32_t>(what.size() + 1)); }

// An actor file, kept in store, one of it, with the movement of a missile or a Super Missile and no settings.
struct Actor : file::Storage {
    std::vector<uint8_t> data;
    explicit Actor(const std::string& movement) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        put_text(to, "MSAD123"), put_text(to, "shot"), put_text(to, "");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        put_text(to, "Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        put_text(to, "MOVEMENT"), put_text(to, movement);
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                                 // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
    }
    file::Status read(const std::string&, std::vector<uint8_t>* out) override { return *out = data, file::Status::Ok; }
    file::Status size(const std::string&, uint64_t* out) override { return *out = data.size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

std::string called;   // scripts and who listens, in their order

void listen_to_all() {
    lua_newtable(lua::g_state);
    for (const char* const each : {"OnPlayerSecondaryGunsChanged", "OnPlayerSecondaryGunLoop", "OnPlayerSecondaryGunFire"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* state) { return called += std::string(" ") + lua_tostring(state, lua_upvalueindex(1)), 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "guicallbacks");
    lua_newtable(lua::g_state);                  // her own script, which gets her entity first
    lua_pushcclosure(lua::g_state, [](lua_State* state) { return called += lua_toboolean(state, 2) ? " a beam by itself" : " a beam", 0; }, 0);
    lua_setfield(lua::g_state, -2, "OnBeamWeaponChanged");
    lua_pushcclosure(lua::g_state, [](lua_State*) { return called += " a missile", 0; }, 0);
    lua_setfield(lua::g_state, -2, "OnMissileWeaponChanged");
    for (const char* const each : {"OnMissileOpen", "OnMissileClose", "OnBombWeaponChanged"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* state) { return called += std::string(" ") + lua_tostring(state, lua_upvalueindex(1)), 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "Heard");
    static Listeners<>::Listener hears{nullptr, [](void*) { return called += " listeners", true; }};
    g_game->m_second_gun_listeners.add(hears);
}

void show(const CGunComponent& part) {
    std::string in_use = "none";
    for (size_t g = 0; g < part.m_groups.size(); ++g)
        for (size_t i = 0; i < part.m_groups[g].size(); ++i)
            if (part.m_groups[g][i].get() == part.m_gun) in_use = std::to_string(g) + " " + std::to_string(i);
    for (size_t i = 0; i < part.m_seconds.size(); ++i)
        if (part.m_seconds[i].get() == part.m_second) in_use += " " + std::to_string(i);
    std::printf("part %s %d %d %x %d %d %d %d %d %x %d %d %d %d %d %d %s %s\n", in_use.c_str(), part.m_uses_first, part.m_first_asked, std::bit_cast<uint32_t>(part.mA8), part.mAC, part.mB0, part.mC8, part.mDA, part.m_charge_waits, std::bit_cast<uint32_t>(part.m_charge),
                part.m_charge_stays, part.m_charge_given, part.m_charge_shows, part.m_second_readied, part.m_second_chosen,
                static_cast<int>(part.m_chosen_by), part.m_gun_before.empty() ? "-" : part.m_gun_before.c_str(), part.m_gun_waits.empty() ? "-" : part.m_gun_waits.c_str());
    for (size_t g = 0; g < part.m_groups.size(); ++g)
        for (const auto& gun : part.m_groups[g])
            std::printf("gun %zu %s %s %x %x %d %d %d %d %x %x %x %x\n", g, gun->m_name.c_str(), gun->m_item.empty() ? "-" : gun->m_item.c_str(), std::bit_cast<uint32_t>(gun->m_between),
                        std::bit_cast<uint32_t>(gun->m_fired_at), gun->m_charges, gun->m_in_use, gun->m_group, gun->m_rank,
                        std::bit_cast<uint32_t>(gun->m_color[0]), std::bit_cast<uint32_t>(gun->m_color[1]), std::bit_cast<uint32_t>(gun->m_color[2]), std::bit_cast<uint32_t>(gun->m_color[3]));
    for (const auto& gun : part.m_seconds) {
        if (part.entity) std::printf("second %s %s %s %s %x %x %d %d %x %x\n", gun->m_name.c_str(), gun->m_actor.c_str(), gun->m_item.empty() ? "-" : gun->m_item.c_str(), gun->m_left_item.c_str(),
            std::bit_cast<uint32_t>(gun->m_between), std::bit_cast<uint32_t>(gun->m_fired_at), gun->m_in_use, gun->can_fire(), std::bit_cast<uint32_t>(gun->left()), std::bit_cast<uint32_t>(gun->most()));
    }
    std::printf("what is called:%s\n", called.c_str());
    called.clear();
    ModelObject* const model = part.entity->way(Way::kModelUpdater)->drawn_model()->model();
    std::printf("shown");
    for (const char* const each : kParts) std::printf(" %d", model->find_id(name_hash(each))->m_shown);
    std::puts("");
    say_tanks();
    std::puts(".");
    std::fflush(stdout);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    lua::g_state = luaL_newstate();              // making an entity collects the scripts' garbage
    listen_to_all();
    Actor file("CMissileMovement"), super_file("CSuperMissileMovement");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    files.add(std::make_unique<file::StorageDevice>(StringId("other"), &super_file))->open();
    ActorClasses classes(files);
    EntityStore& store = *new EntityStore(game_entities(), classes);   // stays to the end, as does its class
    for (const auto& [name, where] : {std::pair{"shot", "memory:shot"}, std::pair{"super", "other:super"}}) store.make(*classes.load(StringId(name), where), false);
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end, too
    CSamusBaseAnimationNode& top = *new CSamusBaseAnimationNode;   // her upper half, which says where she aims
    CAnimationComponent& plays = *new CAnimationComponent;
    plays.m_tree = &tree;
    CAimComponent& aim = *new CAimComponent;
    tree.m_by_name.add(StringId("Top"), &top);
    std::unique_ptr<Two> two;
    Blackboard kept;
    Acts& acts = *new Acts;                          // these stay to the end, too
    CAnimationComponent& of_shot = *new CAnimationComponent;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, name, type, item;
        words >> what;
        if (what == "new") {
            bool has = false;
            words >> has;
            two.reset();
            two = std::make_unique<Two>(has);
            g_game->m_scenario_is_loading = false;
            take_tanks(0, 0, 0, 0, 0);
        } else if (what == "add") {
            uint32_t between = 0;
            int32_t group = 0, rank = 0;
            words >> name >> type >> item >> std::hex >> between >> std::dec >> group >> rank;
            MemoryStream given;
            put_text(given, name), put_text(given, type), put_text(given, "third"), given.write(&between, 4), put_text(given, item == "-" ? "" : item);
            for (const char* const each : {"burst", "charge", "", "", "sound"}) put_text(given, each);
            given.write(&group, 4), given.write(&rank, 4);
            for (uint32_t color = 0; words >> std::hex >> color;) given.write(&color, 4);
            given.move_to(0);
            two->gun.add_primary_gun(given);
            if (auto* const its = dynamic_cast<CGrappleBeamGun*>(two->gun.gun_of(StringId(name.c_str())))) its->m_beam = EntityHandle(&two->beam_actor);
        } else if (what == "select") {
            words >> name;
            MemoryStream given;
            put_text(given, name), given.write("\1", 1);
            two->gun.select_gun(given);
        } else if (what == "has") {
            int whose = 0;
            float amount = 0;
            words >> whose >> item >> amount;
            (whose == 1 ? two->hers : two->others).set(StringId(item.c_str()), amount);
        } else if (what == "tanks") {
            std::array<uint32_t, 5> given{};
            for (uint32_t& each : given) words >> std::hex >> each;
            const auto number = [&](size_t i) { return std::bit_cast<float>(given[i]); };
            take_tanks(given[0], number(1), number(2), number(3), number(4));
        } else if (what == "add2") {
            uint32_t between = 0;
            std::string left;
            words >> name >> type >> item >> left >> std::hex >> between;
            MemoryStream given;
            put_text(given, name), put_text(given, type), put_text(given, type == "CSuperMissileGun" ? "super" : "shot"), given.write(&between, 4), put_text(given, item == "-" ? "" : item), put_text(given, left), put_text(given, "burst"), put_text(given, "told");
            given.move_to(0);
            two->gun.add_secondary_gun(given);
        } else if (what == "select2") {
            words >> name;
            MemoryStream given;
            put_text(given, name), given.write("\0", 1);
            two->gun.select_gun(given);
        } else if (what == "use" || what == "next") {     // told to her own part or to the ball's
            bool balls = false, second = false;
            words >> balls >> second;
            CGunComponent& part = balls ? two->balls : two->gun;
            what == "use" ? part.use_second(second) : part.next_gun();
        } else if (what == "count") {
            static_cast<CMissileBaseGun*>(two->gun.m_second)->count_one();
        } else if (what == "fire") {                      // where she is and how she moves, the missile's three numbers, where she aims, and her turn
            std::array<uint32_t, 11> given{};
            for (uint32_t& each : given) words >> std::hex >> each;
            const auto number = [&](size_t i) { return std::bit_cast<float>(given[i]); };
            two->her.place.put_at({number(0), number(1), number(2)}), two->moves.real_speed = {number(3), number(4), number(5)};
            CTunableMissile& numbers = CTunableMissile::s_tunable;
            numbers.damage = number(6), numbers.source.kinds = given[7], numbers.heat = number(8);
            CTunableSuperMissile& others = CTunableSuperMissile::s_tunable;
            others.damage = number(8), others.source.kinds = given[7] ^ 0x100, others.heat = number(6);
            auto& kept_ones = *store.kept().find(two->gun.m_second->m_actor)->value;
            const int32_t at_rest = kept_ones.at_rest;
            two->her.place.take_angles({0, number(10), 0});
            top.m_aims = uint8_t(given[9]);
            aim.entity = &two->her;
            two->her.ways[static_cast<size_t>(Way::kAnimation)] = &plays, two->her.ways[static_cast<size_t>(Way::kAim)] = &aim;
            two->model.has_joints = false;
            CEntity& flown = *kept_ones.rows[0].entity;
            HeldEffect trail(std::make_unique<Trail>(), HeldEffect::kOfParticles | kNoPass);
            CFXComponent effects;
            effects.entity = &flown, effects.m_kept.push_back({.m_effect = &trail, .m_name = StringId("trail")});
            CComponent* const own = std::exchange(flown.ways[static_cast<size_t>(Way::kFX)], &effects);
            bool at_wall = false;
            words >> std::dec >> at_wall;
            std::optional<Wall> wall;
            if (at_wall) wall.emplace(two->her.place.place()), static_cast<CMissileMovement*>(flown.way(Way::kMovement))->m_layers = 1;
            CComponent* const plays_own = std::exchange(flown.ways[static_cast<size_t>(Way::kAnimation)], at_wall ? &of_shot : nullptr);
            CSecondaryGun* const fired = two->gun.m_second;
            const bool left = two->gun.m_second->fire({});
            if (at_wall) wall.reset(), static_cast<CMissileMovement*>(flown.way(Way::kMovement))->m_layers = 0;
            flown.ways[static_cast<size_t>(Way::kAnimation)] = plays_own;
            if (std::exchange(flown.is_going, false)) called += " deleted", std::erase(game_entities().m_going, &flown);
            flown.ways[static_cast<size_t>(Way::kFX)] = own, effects.m_kept.clear();
            two->model.has_joints = true;
            if (two->gun.m_second != fired) fired->put_away(), two->gun.m_second->show_taken(two->gun);   // after the last one: the parts, which weren't there to be shown
            two->her.ways[static_cast<size_t>(Way::kAnimation)] = two->her.ways[static_cast<size_t>(Way::kAim)] = nullptr;
            std::printf("fires %d\n%s", left, static_cast<Trail&>(trail.m_object).said.c_str());
            CEntity& shot = *kept_ones.rows[0].entity;
            if (left) {
                const auto& its = *static_cast<const CMissileMovement*>(shot.way(Way::kMovement));
                std::printf("shot %d", its.m_shooter.get() == &two->her);
                const Vector3 at = at_wall ? Vector3{} : shot.place.place();   // where it met the wall is missiles_among_shapes's
                for (const Vector3& v : {at, shot.place.angles(), its.way, its.m_added_speed, its.m_shooter_was_at}) std::printf(" %x %x %x", std::bit_cast<uint32_t>(v.x), std::bit_cast<uint32_t>(v.y), std::bit_cast<uint32_t>(v.z));
                std::printf(" %x %x %x %x %x\n", its.m_breaks, std::bit_cast<uint32_t>(its.m_hit.m_damage), its.m_hit.m_kinds, std::bit_cast<uint32_t>(its.m_hit.m6C), std::bit_cast<uint32_t>(its.m_hit.m70));
                store.put_back(shot);
            }
            kept_ones.at_rest = at_rest;
        } else if (what == "hear") {                      // whether she is deaf, and the messages: an action and what became of it
            int action = 0, event = 0;
            words >> two->input.m_is_deaf;
            static int heard = 0;                    // every seventh time the HUD's panels are locked
            ++heard;
            begin_panels();
            panels().m_is_locked = heard % 7 == 1;
            g_game->m_first_fade.m_rectangle->m_is_fading = heard % 5 == 2;
            while (words >> action >> event) two->gun.m_hears.m_messages.push_back({PlayerAction(action), InputEvent(event)});
            two->her.ways[static_cast<size_t>(Way::kAim)] = &two->its_aim;
            two->gun.step(0);
            two->her.ways[static_cast<size_t>(Way::kAim)] = nullptr;
        } else if (what == "step") {
            two->her.ways[static_cast<size_t>(Way::kAim)] = &two->its_aim;
            two->gun.in_use()->step_in_use();
            two->her.ways[static_cast<size_t>(Way::kAim)] = nullptr;
        } else if (what == "choose") {
            int why = 0, at_once = 0;
            words >> name >> why >> at_once;
            two->gun.choose(StringId(name.c_str()), GunChosenBy(why), at_once);
        } else if (what == "no_more") {
            words >> name;
            two->gun.choose_no_more(StringId(name.c_str()));
        } else if (what == "aims") {                      // at what the Grapple Beam takes hold of, locked on someone, with a shot of that gun about to leave, and while a level is read
            bool locked = false, fires = false;
            words >> two->its_aim.m_takes_hold >> locked >> fires >> g_game->m_scenario_is_loading;
            two->its_aim.m_locked_on = EntityHandle(locked ? &two->other : nullptr);
            two->fires.m_gun = fires ? two->gun.gun_of(StringId("grapplebeam")) : nullptr;
        } else if (what == "begin") {
            words >> two->balls.m_first_asked >> two->balls.mDA;
            two->gun.begins_to_play(&two->other);
        } else if (what == "there") {                     // the time, and how many are at rest
            int32_t at_rest = 0;
            words >> g_game->m_game_time >> at_rest;
            for (const char* const each : {"shot", "super"}) store.kept().find(StringId(each))->value->at_rest = at_rest;
        } else if (what == "grabs") {
            int with = 0;
            words >> with >> two->grabs.m_grab.m_ends_shots >> two->grabs.m_grab.m18;
            two->grabs.m_target = with == 1 ? EntityHandle(&two->other) : EntityHandle(), two->grabs.m_holder = with == 2 ? EntityHandle(&two->other) : EntityHandle();
        } else if (what == "charge") {
            uint32_t seconds = 0;
            words >> std::hex >> seconds >> two->gun.m_charge_stays >> two->gun.m_charge_given;
            two->gun.mC8 = true, two->gun.m_charge = std::bit_cast<float>(seconds);
        } else if (what == "may_charge") {
            bool may = false;
            words >> may;
            two->gun.hold_charge(may);
        } else if (what == "charges") {
            words >> name;
            MemoryStream given;
            for (const std::string& each : {name, std::string("one"), std::string("two"), std::string("three"), std::string("four")}) put_text(given, each);
            two->gun.set_charge(given);
        } else if (what == "reset") {
            two->gun.player_is_reset(kept);
        } else if (what == "gets") {                      // an item, and the part is told of it
            float amount = 0;
            words >> item >> amount;
            if (!two->gun.m_hears_items.m_who) two->gun.begin_play();
            two->hers.set(StringId(item.c_str()), amount);
            g_game->m_item_listeners.tell({name_hash(item.c_str()), amount});
        } else if (what == "renew") {
            two->gun.renew();
        } else if (what == "lets_go") {
            bool fires = false;
            words >> fires;
            CFireComponent& asked = *two->gun.m_fire;
            asked.m_gun = nullptr;
            two->gun.end_charge_by_action(fires);
            if (asked.m_gun) std::printf("asks %d %d %d %d %d\n", asked.m_gun == two->gun.m_gun, asked.m_second, asked.m_how.m_kind, asked.m_how.m_charged, asked.m_how.m5);
            else std::puts("asks nothing");
        } else if (what == "puts_down") {
            bool second = false, lets = false;
            words >> second >> lets;
            CFireComponent& asked = *two->gun.m_fire;
            asked.m_gun = nullptr;
            acts.node.m_runs = lets;
            two->her.ways[static_cast<size_t>(Way::kAnimation)] = &acts.plays;
            two->gun.use_second(second);
            two->her.ways[static_cast<size_t>(Way::kAnimation)] = nullptr;
            if (asked.m_gun) std::printf("asks %d %d %d %d %d\n", asked.m_gun == two->gun.m_gun, asked.m_second, asked.m_how.m_kind, asked.m_how.m_charged, asked.m_how.m5);
            else std::puts("asks nothing");
        } else if (what == "stops") {
            two->gun.stops_playing(&two->other);
        } else {
            two->gun.mA8 = 0.5f, two->gun.mDA = true;
        }
        show(two->gun);
    }
}
