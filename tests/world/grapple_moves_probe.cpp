// The Grapple Beam's movable blocks, on the requests of tests/world/grapple_moves.py, which has the original's side. stdin: a block to a line; stdout: where it is after play begins and after each pull, what the save has of it, and where its dust would be seen.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/reflection/class.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/grapple_point.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"

using namespace msr;
using namespace msr::game;

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::construct_at(&g_game->m_board);
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        words >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { Vector3 its; return its.x = real(), its.y = real(), its.z = real(), its; };
        CEntity block, samus;
        CCollisionComponent body;
        CCharClassGrapplePointComponent says;
        CGrapplePointComponent point;
        LevelShapes level;
        g_level_shapes = &level;
        says.m_kind = GrappleKind::kMovable, says.m_glows = false, point.settings = &says, point.entity = &block;
        block.ways[size_t(Way::kCollision)] = &body, body.entity = &block;
        block.name = StringId("block");
        const uint32_t used = next();
        block.place.put_at(three()), block.place.take_angles({0, real(), 0});
        CInterpolationComponent seen;
        const uint32_t how = next();
        seen.m_how = CInterpolationComponent::How(how);
        if (how < 3) block.ways[size_t(Way::kInterpolation)] = &seen;
        const auto collider = [&](Collider& one) {
            auto box = std::make_unique<BoxShape>();
            box->m_least.x = real(), box->m_least.y = real(), box->m_most.x = real(), box->m_most.y = real();
            box->m_place.rows[0][3] = real(), box->m_place.rows[1][3] = real();
            one.m_shape = std::move(box);
            one.m_place = place_and_scale(three(), {1, 1, 1});
            one.m_layers = uint16_t(next()), one.m8A = next();
        };
        for (const char* const name : {"GrapplePoint", "CollisionHitLeft", "CollisionHitRight"}) {
            ColliderRow row;
            row.m_collider = std::make_unique<Collider>();
            row.m_collider->m_name = row.m_name = StringId(name), row.m_collider->m_part = &body;
            collider(*row.m_collider), row.m_goes_along = false;
            body.m_rows.push_back(std::move(row));
        }
        Collider wall;
        collider(wall);
        for (const ColliderRow& each : body.m_rows) level.m_space.add(*each.m_collider);
        level.m_space.add(wall), level.m_space.sort();
        point.pre_begin_play();
        g_game->m_board.set(section_of_level(), point.m_used_name, int32_t(used));
        point.begin_play();
        const auto say = [](const Vector3& at, const char* end) { std::printf("%x %x %x%s", std::bit_cast<uint32_t>(at.x), std::bit_cast<uint32_t>(at.y), std::bit_cast<uint32_t>(at.z), end); };
        say(block.place.place(), ""), std::printf(" %d %x\n", point.m_used, std::bit_cast<uint32_t>(point.m_bottom));
        for (uint32_t left = next(); left; --left) {
            samus.place.put_at(three());
            const bool finished = next();
            const Vector3 from = block.place.place();
            point.pull_ends(samus, finished);
            const Vector3 now = block.place.place();
            int32_t kept = 0;
            g_game->m_board.get(section_of_level(), point.m_used_name, &kept);
            say(now, " "), std::printf("%d %d", point.m_used, kept);
            if (how < 3) std::printf(" glides %x %x %x %x", std::bit_cast<uint32_t>(seen.m_place_seconds), uint32_t(seen.m_how), uint32_t(seen.m_how_after), std::bit_cast<uint32_t>(seen.m_speed));
            if (now.x != from.x) std::printf(" dust "), say(point.grabbed_at(from, now.x > from.x ? 1.0f : -1.0f), ""), std::printf(" %x", std::bit_cast<uint32_t>(point.grabbed_turn(0, now.x > from.x ? 1.0f : -1.0f)));
            std::printf("\n");
        }
        std::printf(".\n"), std::fflush(stdout);
        while (level.m_space.m_colliders.size()) level.m_space.remove(*level.m_space.m_colliders.front());
        g_level_shapes = nullptr;
    }
}
