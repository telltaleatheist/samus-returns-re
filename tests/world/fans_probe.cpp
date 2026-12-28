// Our fans that draw bombs in, on the requests of tests/world/fans.py, which has the original's side. stdin: a request to a line, numbers as their bits; stdout: what the fan asks for, what it and
// its bombs keep, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/model_file.h"
#include "game/world/bomb_fan.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kMaterials[] = {"MP_FXModelMtl02_Wind_00", "MP_Other", "MP_StandardMtl00_01"};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Effect : EffectInPass {
    bool begins = false, ends = false;
    void set_on(bool on) override { m_on = on; }
    void restart() override { begins = true; }
    void end_after_last() override { ends = true; }
};

struct Bomb {
    CEntity entity;
    std::unique_ptr<CBombMovement> moves;
};

struct Level {
    ScenarioEntities scenario{game_entities()};
    CEntity entity;
    CBombFanComponent fan;
    CCharClassBombFanComponent settings;
    CScriptComponent script;
    CFXComponent effects;
    CModelUpdaterComponent model;
    std::vector<resource::ModelMaterial> materials = std::vector<resource::ModelMaterial>(3);
    HeldModel& held = *new HeldModel;                    // stays, as the bombs' entities do
    ModelObject& looks = *new ModelObject;
    Effect& wind = *new Effect;
    std::vector<Bomb*> bombs;
    SoundsNoted sounds;

    explicit Level(const std::vector<uint32_t>& given) {
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        game_entities().m_going.clear(), game_entities().m_scenario = &scenario;
        entity.on = true, entity.waits_for_group = false;
        entity.place.put_at({number(0), number(1), number(2)}), entity.place.take_angles({number(3), number(4), number(5)});
        settings.m_length = number(6), entity.drift_factor = number(7);
        fan.entity = script.entity = effects.entity = model.entity = &entity, fan.settings = &settings;
        fan.m_works = given[8] != 0, fan.m_wind = StringId("wind");
        script.m_name = String("LE_Fan"), entity.ways[size_t(Way::kScript)] = &script;
        effects.m_kept.push_back({.m_effect = new HeldEffect(std::unique_ptr<EffectInPass>(&wind), HeldEffect::kOfParticles), .m_name = StringId("wind")});
        wind.m_on = false;
        looks.m_materials.reserve(3);
        for (int i = 0; i < 3; ++i) {
            materials[i].name = kMaterials[i];
            for (auto& color : materials[i].colors.mix) color[3] = -1;
            Material& each = looks.m_materials.emplace_back();
            each.m_from = &materials[i];
        }
        held.m_object.m_item->m_drawn = &looks, model.m_held = &held;
        entity.ways[size_t(Way::kAudio)] = &sounds;
        if (given[9] & 1) entity.ways[size_t(Way::kFX)] = &effects;
        if (given[9] & 2) entity.ways[size_t(Way::kModelUpdater)] = &model;
        forget_colors();
    }
    void forget_colors() {
        for (Material& each : looks.m_materials)
            for (int which = 0; which < 3; ++which) each.m_mix[which] = each.m_from->colors.mix[which];
    }
    void say() {
        if (wind.begins || wind.ends) std::printf(wind.ends ? "wind wind 0 1 over\n" : "wind wind %d 1\n", wind.m_on);
        wind.begins = wind.ends = false;
        for (const int i : {0, 2, 1})
            for (int which = 0; which < 3; ++which) {
                const float* const color = looks.m_materials[i].m_mix[which];
                if (color[3] != -1) std::printf("color %s %d %x %x %x %x\n", kMaterials[i], which, bits(color[0]), bits(color[1]), bits(color[2]), bits(color[3]));
            }
        forget_colors();
        for (const uint32_t each : script.m_missing) std::puts(each == name_hash("LE_Fan.OnBombSwallowed") ? "script OnBombSwallowed" : "script ?");
        script.m_missing.clear();                        // there is no such script here
        say_effects();
        say_sounds();
        const Vector3 at = entity.place.place();
        std::printf("fan %x %x %x %x %x %x %x %x\n", bits(fan.m_way.x), bits(fan.m_way.y), bits(fan.m_side.x), bits(fan.m_side.y), fan.m_works, bits(at.x), bits(at.y), bits(at.z));
        for (const Bomb* const each : bombs) {
            const CBombMovement& m = *each->moves;
            std::printf("bomb %x %x %x %x %x %x %x\n", each->entity.is_going, bits(m.speed.x), bits(m.speed.y), bits(m.speed.z), bits(m.m_waited), bits(m.m_stayed), bits(m.m_turns));
        }
        std::puts(".");
        std::fflush(stdout);
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = lua::new_state();
    Level* level = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        std::vector<uint32_t> given;
        for (uint32_t each; words >> each;) given.push_back(each);
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        const auto place = [&](size_t i) { return Vector3{number(i), number(i + 1), number(i + 2)}; };
        if (what == "new") {
            level = new Level(given);
        } else if (what == "begin") {
            level->fan.pre_begin_play();
        } else if (what == "works") {
            level->fan.set_working(given[0] != 0);
        } else if (what == "bomb") {
            Bomb& bomb = *level->bombs.emplace_back(new Bomb);
            bomb.moves = given[0] ? std::make_unique<CPowerBombMovement>() : std::make_unique<CBombMovement>();
            CBombMovement& its = *bomb.moves;
            its.entity = &bomb.entity, its.is_enabled = given[1] & 1;
            bomb.entity.ways[size_t(Way::kMovement)] = &its;
            bomb.entity.on = given[1] & 2, bomb.entity.waits_for_group = given[1] & 4, bomb.entity.group = given[1] & 8 ? &level->scenario : nullptr;
            bomb.entity.place.put_at(place(2)), its.speed = place(5), its.m_waited = number(8), its.m_stayed = number(9), its.m_turns = number(10);
            its.entered(level->scenario);
        } else if (what == "place") {
            level->bombs.at(given[0])->entity.place.put_at(place(1));
        } else {
            level->fan.step(number(0));
        }
        level->say();
    }
}
