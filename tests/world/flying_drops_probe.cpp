// Our drops that fly out, and are taken, on the requests of tests/world/flying_drops.py and drops_taken.py, which have the original's side. stdin: a command to a line, numbers as their bits; stdout: how many the group counts, then each place that is used.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/lua/lua_api.h"
#include "game/reflection/class_table.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/world_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/flying_drops.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_life.h"
#include "game/world/special_energy_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

bool in_melee = false;
int told = 0;                                        // how often the menus were told of her missiles

uint32_t bits(float x) { return std::bit_cast<uint32_t>(crt::canonical(x)); }

struct Moves : CEnemyMovement {
    Collider* usual_collider() override { return other; }
    Collider* other = nullptr;
};

// A model with one joint, "some", or with none.
struct Model : CComponent {
    DrawnModel item;
    Joint* joint;
    Model() {
        auto* const object = new ModelObject;
        auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // else it takes a model's file
        new (&skeleton->m_joints) std::vector<Joint>(1);
        skeleton->m_settled = true;
        object->m_skeleton.reset(skeleton);
        item.m_drawn = object, joint = skeleton->m_joints.data();
    }
    DrawnModel* drawn_model() override { return &item; }
};

struct Life : CPlayerLifeComponent {
    void set_life(float life, bool) override { m_life = life; }
};
struct Gun : CGunComponent {};

// How she stands for a drop.
struct Samus {
    Life life;
    CInventoryComponent items;
    CAimComponent aims;
    CGunComponent* gun = nullptr;
    CSpecialEnergyComponent* aeion = nullptr;
    CCharClassComponent gun_settings, fire_settings, aeion_settings;
};

const char* const kItems[] = {"ITEM_A", "ITEM_A_MOST", "ITEM_B", "ITEM_B_MOST", "ITEM_C", "ITEM_C_MOST"};

struct World {
    CEntity creature, with_part, player;
    CCharClassDropComponent settings;
    Moves moves;
    Collider colliders[2];
    Model model;
    CSpawnGroupComponent* group = nullptr;
    Samus samus;
};

void show(const World& of) {
    const FlyingDrops& all = flying_drops();
    std::printf("%d %x %d %d", of.group->m_others, bits(of.group->m_since_made), all.m_effects_left, told);
    std::printf(" %x", bits(of.samus.life.m_life));
    for (const char* const each : kItems) std::printf(" %x", bits(of.samus.items.amount(StringId(each))));
    std::printf(" %x", bits(of.samus.aeion->m_amount));
    std::printf("\n");
    for (size_t i = 0; i < FlyingDrops::kCount; ++i) {
        const FlyingDrop& d = all.m_drops[i];
        if (!d.m_used) continue;
        const auto numbers = [](auto... each) { (std::printf(" %x", uint32_t(each)), ...); };
        const auto three = [&numbers](const Vector3& v) { numbers(bits(v.x), bits(v.y), bits(v.z)); };
        std::printf("%zx", i);
        numbers(d.m_kind, d.m_flies_out), three(d.m_toward), numbers(bits(d.m_to_go), bits(d.m_seconds_out), bits(d.m_age), bits(d.m_speed)), three(d.m_way);
        numbers(d.m_in_rock, d.m_shown, bits(d.m_amount)), three(d.m_at), three(d.m_aims_at);
        numbers(d.m_attracted, d.m_fades, bits(d.m_opacity), bits(d.m_size), d.m_taken_at_once, d.m_group.get() == of.group);
        std::printf("\n");
    }
    std::printf(".\n");
    std::fflush(stdout);
}

// The walls: a line up and down at x 0.
void make_wall() {
    auto shape = std::make_unique<PolygonsShape>();
    Polygon line;
    for (const float y : {-8000.0f, 8000.0f}) line.m_corners.append({{0, y}, 1});
    shape->m_polygons.append(line);
    auto* const wall = new Collider;
    wall->m_shape = std::move(shape);
    g_level_shapes = new LevelShapes;
    wall->m_in_tree = wall->m8A = true;
    g_level_shapes->m_space.add(*wall);
    g_level_shapes->m_space.sort();
}

}  // namespace

// What her action says of itself, in place of src/game/world/action_tags.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) { return in_melee && std::string(tag) == "Melee Camera Allowed"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    listen_to_sounds();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    World& world = *new World;
    auto* const part = new CDropComponent;
    part->settings = &world.settings, world.settings.name = StringId("DROP");
    world.with_part.add(std::unique_ptr<CComponent>(part));
    world.moves.entity = nullptr;

    CCharClassComponent point_settings, group_settings;  // the entity "some" is its point, and has the group too
    point_settings.name = StringId("SPAWNPOINT"), group_settings.name = StringId("SPAWNGROUP");
    auto* const place = new CEntity;
    place->name = StringId("some");
    auto* const point = new CSpawnPointComponent;
    world.group = new CSpawnGroupComponent;
    point->settings = &point_settings, world.group->settings = &group_settings;
    place->add(std::unique_ptr<CComponent>(point)), place->add(std::unique_ptr<CComponent>(world.group));
    point->m_group = EntityHandle(place);
    game_entities().add(place);
    game_entities().settle();

    make_wall();
    lua::g_state = luaL_newstate();
    lua_createtable(lua::g_state, 0, 1);
    lua_pushcclosure(lua::g_state, [](lua_State*) { return ++told, 0; }, 0);
    lua_setfield(lua::g_state, -2, "OnPlayerSecondaryGunsFire");
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "guicallbacks");
    Samus& samus = world.samus;
    auto* const gun = new Gun;
    auto* const fires = new CFireComponent;
    samus.gun = gun, gun->settings = &samus.gun_settings, fires->settings = &samus.fire_settings;
    world.player.add(std::unique_ptr<CComponent>(gun)), world.player.add(std::unique_ptr<CComponent>(fires));

    samus.aeion = new CSpecialEnergyComponent, samus.aeion->settings = &samus.aeion_settings;
    world.player.add(std::unique_ptr<CComponent>(samus.aeion));

    CEntity* from = &world.creature;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        const auto matrix = [&real](Matrix& to) { for (auto& row : to.rows) for (float& each : row) each = real(); };
        if (what == "new") {
            auto& numbers = CTunableDroppableBillboard::s_tunable;
            for (float* const each : {&numbers.life_amount, &numbers.life_big_amount, &numbers.missile_amount, &numbers.super_missile_amount, &numbers.power_bomb_amount, &numbers.energy_amount, &numbers.energy_big_amount})
                *each = real();
            flying_drops() = {}, world.group->m_others = 0, world.group->m_since_made = world.group->m_pause = 0, world.group->m_waits_for_others = false;
            flying_drops().read_amounts();
        } else if (what == "around") {
            const uint32_t how = next();
            from = how & 128 ? &world.with_part : &world.creature;
            const Vector3 at = three(), angles = three();
            from->place.m_matrix.rows[0][3] = at.x, from->place.m_matrix.rows[1][3] = at.y, from->place.m_matrix.rows[2][3] = at.z;
            from->place.m_angles = angles;
            world.player.place.m_matrix.rows[2][3] = real();
            game_entities().m_player = EntityHandle(how & 1 ? &world.player : from);
            matrix(world.model.joint->m_in_model);
            world.model.joint->m_name = StringId(how & 64 ? "some" : "another");
            for (Collider& each : world.colliders) {
                auto shape = std::make_unique<CircleShape>();
                matrix(each.m_place), matrix(shape->m_place);
                if (how & 16) each.m_shape = std::move(shape);
                else each.m_shape.reset();
            }
            world.moves.entity = from;
            world.moves.m_usual = how & 4 ? &world.colliders[0] : nullptr, world.moves.other = how & 8 ? &world.colliders[1] : nullptr;
            from->ways[size_t(Way::kEnemyMovement)] = how & 2 ? &world.moves : nullptr;
            from->ways[size_t(Way::kModelUpdater)] = how & 32 ? &world.model : nullptr;
            world.settings.m_drop_offset = three();
            from->made_by = StringId(how & 256 ? "some" : "");
        } else if (what == "tunables") {
            auto& numbers = CTunableDroppableBillboard::s_tunable;
            for (float* const each : {&numbers.spawn_speed_factor, &numbers.max_spawn_velocity, &numbers.max_time_alive, &numbers.time_to_start_blinking, &numbers.blink_period, &numbers.max_squared_distance_to_absorb,
                                      &numbers.time_to_be_collectible, &CTunableDropComponent::s_tunable.time_to_fade, &flying_drops().m_attraction_radius, &flying_drops().m_attraction_acceleration})
                *each = real();
            numbers.missile_current = StringId(kItems[0]), numbers.missile_max = StringId(kItems[1]), numbers.super_missile_current = StringId(kItems[2]);
            numbers.super_missile_max = StringId(kItems[3]), numbers.power_bomb_current = StringId(kItems[4]), numbers.power_bomb_max = StringId(kItems[5]);
            flying_drops().m_grow_old = next(), flying_drops().m_attracts = next();
        } else if (what == "group") {
            world.group->m_waits_for_others = next(), world.group->m_pause = real(), world.group->m_since_made = real();
        } else if (what == "samus") {
            const uint32_t how = next();
            const Vector3 at = three();
            for (int i = 0; i < 3; ++i) world.player.place.m_matrix.rows[i][3] = (&at.x)[i];
            game_entities().m_player = EntityHandle(how & 1 ? &world.player : nullptr);
            samus.life.m_state = how & 2 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            world.player.ways[size_t(Way::kLife)] = &samus.life;
            world.player.ways[size_t(Way::kInventory)] = how & 4 ? &samus.items : nullptr;
            world.player.ways[size_t(Way::kAim)] = how & 8 ? &samus.aims : nullptr;
            samus.aims.m_state = how & 16 ? AimState::kLocked : AimState::kUsual;
            samus.gun_settings.name = StringId(how & 32 ? "GUN" : "other"), samus.fire_settings.name = StringId(how & 64 ? "FIRE" : "other");
            in_melee = how & 128, samus.gun->m_charge_shows = how & 256;
            samus.gun->m_charge_fires_at = real(), samus.gun->m_charge_full_at = real(), samus.gun->m_charge = real();
            samus.life.m_life = real(), samus.life.m_most = real();
            for (const char* const each : kItems) samus.items.set(StringId(each), real());
            samus.aeion_settings.name = StringId(how & 512 ? "SPECIALENERGY" : "other"), samus.aeion->m_amount = real(), samus.aeion->m_most = real();
        } else if (what == "poke") {
            FlyingDrop& d = flying_drops().m_drops[next()];
            d.m_flies_out = next(), d.m_toward = three(), d.m_to_go = real(), d.m_seconds_out = real(), d.m_age = real(), d.m_speed = real(), d.m_way = three(), d.m_in_rock = next();
            d.m_at = three(), d.m_aims_at = three(), d.m_attracted = next(), d.m_fades = next(), d.m_opacity = real(), d.m_size = real(), d.m_taken_at_once = next();
        } else if (what == "step") {
            const float delta = real();
            flying_drops().m_keeps_to_slow_motion = next(), g_game->m_speed = real();
            flying_drops().step(delta);
        } else if (what == "quiet") {
            flying_drops().m_taken = 0;
        } else if (what == "all") {
            flying_drops().take_all(next());
        } else if (what == "forget") {
            flying_drops().forget();
        } else {
            DropAsked asked{};
            asked.kind = DropKind(next()), asked.from = from, asked.joint = StringId(next() ? "some" : "");
            asked.toward = three(), asked.distance = real(), asked.offset = three(), asked.raw_offset = three(), asked.seconds = real();
            asked.attracted = next(), asked.taken_at_once = next(), asked.fades = next();
            const Vector3 at = three(), angles = three();
            if (what == "fly") fly_out(asked);
            else if (what == "turned") fly_out_from(asked, at, angles);
            else fly_out_from(asked, at);
        }
        if (what == "step" || what == "all") std::printf("brings %d\n", int(flying_drops().m_brings != 0)), say_sounds();
        show(world);
    }
    std::_Exit(0);
}
