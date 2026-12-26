// What our reader makes of a level's .bmsnd, and what its placed sounds ask for, on the requests of tests/world/level_sounds.py. stdin: a command to a line.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/area_components.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_sounds.h"
#include "game/world/placed_sound.h"
#include "game/world/scenario.h"

using namespace msr;
using namespace msr::game;

namespace {

float game_time = 0;
size_t told = 0;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(crt::canonical(value)); }
template <class... Ts> void say(Ts... values) { (std::printf(" %x", bits(values)), ...); }

void show_part(const CComponent& part) {
    std::printf("part %s %s %d", part.settings->name.c_str(), part.settings->component.c_str(), part.order);
    say(part.interval, part.m14);
    std::printf(" %d\n", part.is_enabled);
    if (const auto* const its = dynamic_cast<const CPositionalSoundComponent*>(&part)) {
        std::printf("placed '%s' '%s' '%s' '%s'", its->m_sound1.c_str(), its->m_sound2.c_str(), its->m_sound3.c_str(), its->m_sound4.c_str());
        say(its->m_near, its->m_far, its->m_every, its->m_volume, its->m_pitch, its->m_waited, its->m_fade_in, its->m_across, its->m_up);
        std::printf(" %d %d %d\n", its->m_repeats, its->m_loop != 0, its->m_once != 0);
    }
    const auto* const area = dynamic_cast<const CColliderTriggerComponent*>(&part);
    if (const auto* const its = dynamic_cast<const CAreaSoundComponent*>(&part)) {
        std::printf("sound '%s' '%s' '%s'", its->m_loop_sound.c_str(), its->m_enter_sound.c_str(), its->m_exit_sound.c_str());
        say(its->m_volume, its->m_pitch, its->m_fade_in, its->m_fade_out);
        std::puts("");
    }
    if (const auto* const its = dynamic_cast<const CAreaMusicComponent*>(&part))
        std::printf("music '%s' %d %d\n", its->m_preset.c_str(), int(its->m_enter_change), int(its->m_exit_change));
    if (!area) return;
    said_shapes::said.clear();
    said_shapes::say_shape(area->m_collider->m_shape.get());
    std::printf("layers %x\n%s", unsigned(area->m_collider->m_layers), said_shapes::said.c_str());
}

void show(const CEntity& e, const Scenario& scenario) {
    std::printf("entity %s %d %d %d %d %d", e.name.c_str(), e.waits_for_group, e.on, e.was_placed, e.listed_by == &scenario, e.steps_with_enemies);
    for (int row = 0; row < 3; ++row)
        for (const float number : e.place.m_matrix.rows[row]) say(number);
    std::puts("");
    for (const CComponent* const part : e.parts) show_part(*part);
}

// What was asked for since.
void show_asked() {
    for (; told < g_area_sounds.size(); ++told) {
        const AreaSoundAsked& each = g_area_sounds[told];
        const AreaSound& its = each.m_sound;
        std::printf("%s %s", each.m_ends ? "ends" : "begins", its.m_name.c_str());
        if (!each.m_ends) {
            say(its.m_at.x, its.m_at.y, its.m_at.z, its.m_volume, its.m_near, its.m_far, its.m_pitch, its.m_fade_in);
            std::printf(" %d %d", its.m_repeats, its.m_everywhere);
        }
        std::puts("");
    }
    g_area_sounds.clear(), told = 0;
}

void show_loops() {
    for (const AreaSound& each : g_area_loops) std::printf("loop %s", each.m_name.c_str()), say(each.m_at.x, each.m_at.y, each.m_at.z), std::puts("");
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<EntityLists> lists;
    std::unique_ptr<Scenario> scenario;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, more;
        words >> what;
        const auto real = [&] { return words >> more, std::bit_cast<float>(uint32_t(std::stoul(more, nullptr, 16))); };
        const auto vector = [&] { const float x = real(), y = real(); return Vector3{x, y, real()}; };
        const auto part = [&] {
            size_t which = 0;
            words >> which;
            return dynamic_cast<CPositionalSoundComponent*>(scenario->m_actors[which].get()->way(Way::kPositionalSound));
        };
        if (what == "file" || what == "damaged") {
            scenario.reset();
            lists = std::make_unique<EntityLists>(game_time);
            scenario = std::make_unique<Scenario>(*lists, StringId("level"), StringId("scenario"));
            g_area_loops.clear(), g_area_sounds.clear(), g_ear = {0, 0, 0};
            words >> more;
            const size_t size = more.size() / 2;
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[size]);   // a sanitizer sees a read past it
            for (size_t i = 0; i < size; ++i) exact[i] = static_cast<uint8_t>(std::stoi(more.substr(2 * i, 2), nullptr, 16));
            const bool good = read_level_sounds({exact.get(), size}, *lists, *scenario);
            if (what == "damaged") {
                std::printf("damaged %d\n", good);
                continue;
            }
            std::printf("read %d\nnames", good);
            for (const StringId& name : scenario->m_sounds) std::printf(" '%s'", name.c_str());
            std::puts("");
            for (const EntityHandle& handle : scenario->m_actors) show(*handle.get(), *scenario);
        }
        if (what == "seed") crt::seed_random(1);
        if (what == "ear") g_ear = vector();
        if (what == "between") {
            const Vector3 camera = vector(), player = vector();
            place_ear(camera, player, real());
            std::printf("ear"), say(g_ear.x, g_ear.y, g_ear.z), std::puts("");
        }
        if (what == "step") {
            auto* const its = part();
            its->step(real()), show_asked(), show_part(*its);
        }
        if (what == "turn") {
            int on = 0;
            auto* const its = part();
            words >> on;
            its->entity->turn(on), show_asked(), show_part(*its);
        }
        if (what == "put") {
            auto* const its = part();
            its->entity->place.put_at(vector());
        }
        if (what == "call") {
            auto* const its = part();
            FunctionCall given;
            std::string function, data;
            words >> function >> given.m30 >> data;
            given.function = StringId(function.c_str());
            for (size_t i = 1; i + 1 < data.size(); i += 2) {
                const auto byte = static_cast<uint8_t>(std::stoi(data.substr(i, 2), nullptr, 16));
                given.arguments.write(&byte, 1);
            }
            given.arguments.move_to(0);
            std::printf("answer %d\n", its->call(given)), show_part(*its);
        }
        if (what == "end") {
            scenario.reset();
            lists->settle();
        }
        show_asked(), show_loops();
    }
}
