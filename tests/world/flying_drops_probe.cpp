// Our drops that fly out, on the requests of tests/world/flying_drops.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: how many the group counts, then each place that is used.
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
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/reflection/class_table.h"
#include "game/tunables/world_tunables.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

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

struct World {
    CEntity creature, with_part, player;
    CCharClassDropComponent settings;
    Moves moves;
    Collider colliders[2];
    Model model;
    CSpawnGroupComponent* group = nullptr;
};

void show(const World& of) {
    const FlyingDrops& all = flying_drops();
    std::printf("%d %d\n", of.group->m_others, all.m_effects_left);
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

}  // namespace

int main() {
    build_classes();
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
            flying_drops() = {}, world.group->m_others = 0;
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
        show(world);
    }
    std::_Exit(0);
}
