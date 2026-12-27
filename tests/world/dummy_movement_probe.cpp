// Our movement of a thing that only its action moves, on the requests of tests/world/dummy_movement.py, which has the original's side. stdin: a request to a line, numbers as their bits; stdout: all
// that it keeps, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/reflection/class_table.h"
#include "game/world/chute_leech_ai.h"
#include "game/world/dummy_movement.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

void say(const char* what, std::initializer_list<uint32_t> all) {
    std::printf("%s", what);
    for (const uint32_t each : all) std::printf(" %x", each);
    std::puts("");
}

struct Thing {
    CEntity entity, other;
    CCharClassDummyMovement settings;
    CDummyMovement moves;

    void show() {
        const CDummyMovement& m = moves;
        const Vector3 at = entity.place.place();
        say("at", {bits(at.x), bits(at.y), bits(at.z)});
        say("from", {bits(m.origin.x), bits(m.origin.y), bits(m.origin.z), bits(m.origin_angles.x), bits(m.origin_angles.y), bits(m.origin_angles.z)});
        say("speeds", {bits(m.real_speed.x), bits(m.real_speed.y), bits(m.real_speed.z), bits(m.real_speed_length), bits(m.speed.x), bits(m.speed.y), bits(m.speed.z)});
        say("air", {m.in_air, m.was_in_air, bits(m.seconds_in_air), bits(m.seconds_on_ground)});
        say("hangs", {m.m_on.get() == &other, bits(m.m_off.x), bits(m.m_off.y), bits(m.m_off.z)});
        say("began", {bits(m.m_began_at.x), bits(m.m_began_at.y), bits(m.m_began_at.z)});
        std::puts(".");
        std::fflush(stdout);
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    Thing* thing = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        std::vector<uint32_t> given;
        for (uint32_t each; words >> each;) given.push_back(each);
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        const auto three = [&](size_t i) { return Vector3{number(i), number(i + 1), number(i + 2)}; };
        const auto stands = [&](size_t i) { thing->entity.place.put_at(three(i)), thing->entity.place.take_angles(three(i + 3)); };
        if (what == "new") {
            thing = new Thing;
            thing->moves.entity = &thing->entity, thing->moves.settings = &thing->settings;
            thing->entity.ways[size_t(Way::kMovement)] = &thing->moves;
            thing->settings.m_can_fall = given[0] != 0, thing->settings.friction = number(1);
            stands(2);
        } else if (what == "place") {
            stands(0);
        } else if (what == "other") {
            thing->other.place.put_at(three(0));
        } else if (what == "begin") {
            thing->moves.begin_play();
        } else if (what == "renew") {
            thing->moves.renew();
        } else if (what == "struck") {
            CCharClassChuteLeechAIComponent leech;
            CFrozenComponent frozen;
            CEnemyLifeComponent life;
            CEntity own;
            frozen.m_state = decltype(frozen.m_state)(given[0] >> 1), leech.m_struck_frozen = Struck(given[2]);
            if (given[0]) own.ways[size_t(Way::kFrozen)] = &frozen;
            if (given[1]) own.ways[size_t(Way::kEnemyLife)] = &life;
            const Struck answer = leech.struck(own);
            std::printf("struck %d %d\n.\n", int(answer), life.m_died_specially);
            std::fflush(stdout);
            continue;
        } else if (what == "speeds") {
            thing->moves.real_speed = three(0), thing->moves.speed = three(3), thing->moves.in_air = given[6] != 0;
        } else if (what == "hang") {
            const Vector3 off = three(1);
            thing->moves.hang_on(thing->other, given[0] ? &off : nullptr);
        } else {
            const Vector3 motion = three(2);
            thing->moves.go(number(0), given[1] ? &motion : nullptr);
        }
        thing->show();
    }
}
