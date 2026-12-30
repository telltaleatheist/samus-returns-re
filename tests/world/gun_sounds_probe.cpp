// Ours of tests/world/gun_sounds.py: first the classes of creatures' settings that there are, then for each line of numbers what is asked to be heard, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/random.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/reflection/class_table.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/ai_component.h"
#include "game/world/blocks.h"
#include "game/world/door_life.h"
#include "game/world/door_shield_life.h"
#include "game/world/entity.h"
#include "game/world/item_life.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

int main() {
    build_classes();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    listen_to_sounds();
    std::vector<CComponent*> creatures;
    for (const CClass* const each : all_classes()) {
        if (!each->code || !each->code->create || !std::string(each->name).ends_with("AIComponent") || !std::string(each->name).starts_with("CCharClass")) continue;
        CTypedObject* const made = each->code->create();
        if (!made || !is_a(*made, &CCharClassAIComponent::s_class)) continue;
        std::printf("%s:%d ", each->name, int(static_cast<CCharClassAIComponent*>(made)->m_follows));
        auto* const ai = new CComponent;
        ai->settings = static_cast<CCharClassComponent*>(made);
        creatures.push_back(ai);
    }
    std::puts(""), std::fflush(stdout);

    std::unique_ptr<CGun> guns[] = {std::make_unique<CPowerBeamGun>(), std::make_unique<CIceBeamGun>(), std::make_unique<CWaveBeamGun>(), std::make_unique<CPlasmaBeamGun>(),
                                    std::make_unique<CSpazerBeamGun>(), std::make_unique<CMissileGun>(), std::make_unique<CSuperMissileGun>()};
    CDoorLifeComponent door;
    CDoorShieldLifeComponent shield;
    CItemLifeComponent thing;
    CComponent* const lives[] = {&door, &shield, &thing};
    CCharClassComponent of_life;
    of_life.name = StringId("LIFE");
    for (CComponent* const each : lives) each->settings = &of_life;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream in(line);
        std::vector<uint32_t> given;
        for (uint32_t each; in >> std::hex >> each;) given.push_back(each);
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        const uint32_t whom = given.at(9);
        CEntity entity;
        entity.ways[size_t(Way::kAI)] = whom >= 5 ? creatures.at(whom - 5) : nullptr;
        if (whom != 1) entity.parts.append(lives[whom >= 2 && whom < 5 ? whom - 2 : 2]);
        CGun& gun = *guns[given[0]];
        g_block_rules.m_uncovers = Uncovers(given[4]);
        g_game->m_game_time = number(5), gun.m_hurt_at = number(6);
        CTunableGun::s_tunable.hit_missed_modifier_duration = number(7), CTunableGun::s_tunable.hit_missed_modifier_volume = number(8);
        const Vector3 at{number(10), number(11), number(12)};
        crt::seed_random(given[3]);
        const CEntity* const hit = whom ? &entity : nullptr;
        switch (given[1]) {
            case 0: gun.sound_of_wall(given[2], at); break;
            case 1: gun.sound_of_hurt(given[2], at, hit); break;
            case 2: gun.sound_of_no_harm(given[2], at, hit); break;
            case 3: gun.sound_of_nothing(given[2], at, hit); break;
        }
        say_sounds();
        std::printf("gun %x next %x\n.\n", std::bit_cast<uint32_t>(gun.m_hurt_at), uint32_t(crt::random()));
        std::fflush(stdout);
        entity.parts.clear();
    }
}
