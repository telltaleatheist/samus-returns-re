// Which way our drops may leave, on the requests of tests/world/drop_directions.py, which has the original's side. stdin: a creature to a line, numbers as their bits; stdout: the eight directions.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/reflection/class_table.h"
#include "game/world/door_shield_life.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/flying_drops.h"

using namespace msr;
using namespace msr::game;

int main() {
    build_classes();
    crt::set_game_float_mode();
    CEnemyLifeComponent life;
    CDoorShieldLifeComponent shield;
    Collider collider;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        words >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        CEntity creature;
        CCharClassDropComponent settings;
        CCharClassEnemyMovement how_it_moves;
        CEnemyMovement moves;
        moves.its = &how_it_moves;
        const uint32_t has = next();                 // bits: 1 the part, 2 its settings, 4 a movement, 8 a shield's life, 16 any life
        if (has & 1) {
            auto part = std::make_unique<CDropComponent>();
            settings.name = StringId("DROP"), part->settings = has & 2 ? &settings : nullptr;
            creature.add(std::move(part));
        }
        if (has & 4) creature.ways[size_t(Way::kEnemyMovement)] = &moves;
        if (has & 16) creature.ways[size_t(Way::kLife)] = has & 8 ? static_cast<CComponent*>(&shield) : &life;
        settings.m_not_into_ground = next(), how_it_moves.along_ground = next();
        moves.walk.m_normal.x = real(), moves.walk.m_normal.y = real();
        if (next()) moves.kept_touch.m_collider = Handle<Collider>(&collider);
        moves.kept_touch.m_contact.m_says = next();
        moves.kept_touch.m_contact.m_toward.x = real(), moves.kept_touch.m_contact.m_toward.y = real();
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        creature.place.put_at(three()), creature.place.take_angles(three()), creature.place.take_scale(three());
        Drops how;
        how.m_side = DropSide(next()), how.m_only_that_side = next();
        for (const uint32_t each : open_directions(creature, how).m_used) std::printf("%x ", each);
        std::printf("\n");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
