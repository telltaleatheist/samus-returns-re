// The storm over the surface, on the requests of tests/world/ridley_storm.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
// What the storm asks of the level comes to the functions here: the storm's own file is taken in at the end, with other names for them.
#define scenery_color asked_scenery_color
#define set_light_strength asked_light_strength
#define turn_level_thing asked_level_thing
#define choose_look asked_look
#define look_there_is asked_look_there_is
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/graphics/surroundings.h"
#include "game/lua/script_garbage.h"
#include "game/world/entity_lists.h"
#include "game/world/placed_sound.h"
#include "game/world/ridley_storm.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const char* what, std::initializer_list<float> numbers) {
    std::printf("%s", what);
    for (const float each : numbers) std::printf(" %x", bits(each));
    std::puts("");
}
std::map<std::tuple<std::string, std::string, uint32_t>, std::array<float, 4>> colors;
SurroundingsPreset look;
bool has_look = true;
bool has_told_depth = false;

}  // namespace

// What the level is asked for.
namespace msr::game {
const float* scenery_color(const StringId& model, const StringId& material, uint32_t color) {
    const auto its = colors.find({model.c_str(), material.c_str(), color});
    return its == colors.end() ? nullptr : its->second.data();
}
void set_light_strength(uint32_t name, float strength) { std::printf("light %x %x\n", name, bits(strength)); }
void turn_level_thing(const StringId& name, bool on) { std::printf("turns %x %d\n", name.hash(), on); }
void choose_look(const StringId& name, bool again, bool at_once) { std::printf("look %s %d %d\n", name.c_str(), again, at_once); }
const SurroundingsPreset* look_there_is() { return has_told_depth = has_look, has_look ? &look : nullptr; }
}  // namespace msr::game

#include "game/world/ridley_storm.cpp"

int main() {
    crt::set_game_float_mode();
    CRidleyStormComponent::s_class.build();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // an entity collects the scripts' garbage
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));
    g_surroundings = new Surroundings;
    g_surroundings->m_name = StringId("storm");
    EntityTable& entities = game_entities().m_idle;
    CRidleyStormComponent& storm = *new CRidleyStormComponent;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        const auto text = [&] { std::string its; return words >> its, its == "-" ? std::string() : its; };
        const auto next = [&] { uint32_t value = 0; return words >> std::hex >> value, value; };
        const auto real = [&] { return std::bit_cast<float>(next()); };
        const auto tell = [&](const char* function, MemoryStream& given) {
            given.move_to(0);
            storm.get_class()->function(StringId(function))->told(storm, given);
        };
        const auto write = [](MemoryStream& to, const std::string& its) { to.write(its.c_str(), uint32_t(its.size()) + 1); };
        // The last thunder of each lightning stays known, so that it can be ended: without a player of sounds only the last eight things are.
        std::deque<AreaSoundAsked> known;
        for (const auto& each : storm.m_lightnings)
            for (const AreaSoundAsked& asked : g_area_sounds)
                if (each.m_sound && asked.m_sound.m_handle == each.m_sound && !asked.m_ends) known.push_back(asked);
        g_area_sounds = known;
        const std::string what = text();
        MemoryStream given;
        if (what == "constant") {
            write(given, text()), write(given, text());
            const uint32_t color = next();
            given.write(&color, 4), write(given, text());
            tell("AddConstant", given);
        } else if (what == "light" || what == "unlight") {
            write(given, text()), tell(what == "light" ? "AddLight" : "RemoveLight", given);
        } else if (what == "thunders") {
            const auto on = uint8_t(next());
            given.write(&on, 1), tell("SetSoundEnabled", given);
        } else if (what == "reset") {
            tell("ResetConstants", given);
        } else if (what == "on") {
            storm.turned_on();
        } else if (what == "off") {
            storm.turned_off();
        } else if (what == "above") {
            storm.m_thunders_above = real();
        } else if (what == "color") {
            const std::string model = text(), material = text();
            const uint32_t which = next();
            const bool has = next();
            colors.erase({model, material, which});
            if (has) colors[{model, material, which}] = {0.5f, 0.5f, 0.5f, real()};
        } else if (what == "looks") {
            has_look = next();
            for (float& each : look.m_depth_color) each = real();
            look.m_sky.x = real(), look.m_sky.y = real(), look.m_sky.z = real();
            g_drawer->m_depth_color[3] = real();
        } else if (what == "gone") {
            const StringId name(text().c_str());
            CEntity* const its = entities.find(name);
            if (its) entities.remove(name), delete its;
        } else if (what == "sound") {
            CEntity& its = *new CEntity;
            const StringId name(text().c_str());
            const bool has = next();
            const float x = real(), y = real();
            its.put_at({x, y, real()});
            if (has) {
                auto& sounds = *new CPositionalSoundComponent;
                its.ways[size_t(Way::kPositionalSound)] = &sounds, sounds.entity = &its;
                sounds.m_near = real(), sounds.m_far = real(), sounds.m_volume = real(), sounds.m_pitch = real();
                if (next()) sounds.m_sound1.set("a.wav");
                if (next()) sounds.m_sound2.set("b.wav");
                if (next()) sounds.m_sound3.set("c.wav");
                if (next()) sounds.m_sound4.set("d.wav");
            }
            entities.add(name, &its);
        } else if (what == "seed") {
            crt::seed_random(next());
        } else if (what == "step") {
            has_told_depth = false;
            storm.step(real());
            const float (&depth)[4] = g_drawer->m_depth_color;
            if (has_told_depth) say("depth", {depth[0], depth[1], depth[2], depth[3]}), say("sky", {g_drawer->m_sky.x, g_drawer->m_sky.y, g_drawer->m_sky.z});
        }
        for (size_t i = known.size(); i < g_area_sounds.size(); ++i) {
            const AreaSound& its = g_area_sounds[i].m_sound;
            if (g_area_sounds[i].m_ends) std::printf("ends %s\n", its.m_name.c_str());
            else std::printf("begins %s %x %x %x %x %x %x %x %x %d\n", its.m_name.c_str(), bits(its.m_at.x), bits(its.m_at.y), bits(its.m_at.z), bits(its.m_volume), bits(its.m_near), bits(its.m_far),
                             bits(its.m_pitch), bits(its.m_fade_in), its.m_repeats);
        }
        for (const auto& each : storm.m_lightnings)
            std::printf("lightning %s %s %x '%s' %d %x\n", each.m_material.c_str(), each.m_model.c_str(), unsigned(each.m_color), each.m_thunder.c_str(), each.m_sounds.get() != nullptr, bits(each.m_quiet_for));
        std::printf("storm");
        for (const StringId& each : storm.m_lights) std::printf(" %s", each.c_str());
        std::printf(" %d %x %x\n", storm.m_thunders, bits(storm.m_strength), bits(storm.m_thunders_above));
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
