// The guns of Samus's gun part on the requests of tests/world/guns.py, which has the original's side. stdin: a command to a line; stdout: after each the part, its
// guns, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Two {
    CEntity her, other;
    CInventoryComponent hers, others;
    CCharClassComponent settings;
    CGunComponent gun;
    explicit Two(bool has_inventory) {
        if (has_inventory) her.ways[static_cast<size_t>(Way::kInventory)] = &hers;
        other.ways[static_cast<size_t>(Way::kInventory)] = &others;
        gun.entity = &her, gun.settings = &settings;
        game_entities().m_first_player = EntityHandle(&her);
        game_entities().m_second_player = EntityHandle(&other);
    }
};

void text(MemoryStream& to, const std::string& what) { to.write(what.c_str(), static_cast<uint32_t>(what.size() + 1)); }

void show(const CGunComponent& part) {
    std::string in_use = "none";
    for (size_t g = 0; g < part.m_groups.size(); ++g)
        for (size_t i = 0; i < part.m_groups[g].size(); ++i)
            if (part.m_groups[g][i].get() == part.m_gun) in_use = std::to_string(g) + " " + std::to_string(i);
    std::printf("part %s %d %x %d %d %d %d\n", in_use.c_str(), part.m_uses_first, std::bit_cast<uint32_t>(part.mA8), part.mAC, part.mB0, part.mC8, part.mDA);
    for (size_t g = 0; g < part.m_groups.size(); ++g)
        for (const auto& gun : part.m_groups[g])
            std::printf("gun %zu %s %s %x %x %d %d %d\n", g, gun->m_name.c_str(), gun->m_item.empty() ? "-" : gun->m_item.c_str(), std::bit_cast<uint32_t>(gun->m_between),
                        std::bit_cast<uint32_t>(gun->m_fired_at), gun->m_in_use, gun->m_group, gun->m_rank);
    std::printf(".\n");
    std::fflush(stdout);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<Two> two;
    Blackboard kept;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, name, type, item;
        words >> what;
        if (what == "new") {
            bool has = false;
            words >> has;
            two.reset();
            two = std::make_unique<Two>(has);
        } else if (what == "add") {
            uint32_t between = 0;
            int32_t group = 0, rank = 0;
            words >> name >> type >> item >> std::hex >> between >> std::dec >> group >> rank;
            MemoryStream given;
            text(given, name), text(given, type), text(given, "third"), given.write(&between, 4), text(given, item == "-" ? "" : item);
            for (const char* const each : {"burst", "charge", "", "", "sound"}) text(given, each);
            given.write(&group, 4), given.write(&rank, 4), given.move_to(0);
            two->gun.add_primary_gun(given);
        } else if (what == "select") {
            words >> name;
            MemoryStream given;
            text(given, name), given.write("\1", 1);
            two->gun.select_gun(given);
        } else if (what == "has") {
            int whose = 0;
            float amount = 0;
            words >> whose >> item >> amount;
            (whose == 1 ? two->hers : two->others).set(StringId(item.c_str()), amount);
        } else if (what == "reset") {
            two->gun.player_is_reset(kept);
        } else if (what == "renew") {
            two->gun.renew();
        } else {
            two->gun.mA8 = 0.5f, two->gun.mDA = true;
        }
        show(two->gun);
    }
}
