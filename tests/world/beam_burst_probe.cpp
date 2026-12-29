// The Beam Burst on the requests of tests/world/beam_burst.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "sounds_noted.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/energy_wave.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/samus_model.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

bool cant_fire = false, sound_goes_on = false;

// One of particles, which counts how often it begins anew.
struct Particles : EffectObject {
    ParticleSystem system;
    int restarts = 0;
    bool off_at_end = false;
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    void set_on(bool on) override { m_on = on, off_at_end = false, m_until_turned = 0; }
    void restart() override { ++restarts; }
    void end_after_last() override { off_at_end = off_at_end || m_on; }
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return &system; }
    void set_mix_color(uint32_t which, const float (&color)[4]) override {
        for (uint32_t i = 0; i < system.m_materials.size(); ++i) system.set_mix_color(i, which, color);
    }
};

const char* const kEffects[] = {"its_particles", "its_model", "its_fire"};
const char* const kOfGuns[] = {"burst0", "burst1", "charged", "boosted", "grows", "full", "ends", "lasts"};

// What an entity shows: the three, as its actor file has them, and those of the guns that it has, a bit for each.
struct Shown {
    CFXComponent part;
    std::vector<std::unique_ptr<HeldEffect>> held;
    explicit Shown(CEntity& whose, bool has_fire, uint32_t of_guns) {
        part.entity = &whose;
        whose.ways[size_t(Way::kFX)] = &part;
        static auto* const file = static_cast<resource::ModelMaterial*>(std::calloc(1, sizeof(resource::ModelMaterial)));
        std::vector<const char*> names(kEffects, kEffects + (has_fire ? 3 : 2));
        for (int i = 0; i < 8; ++i)
            if (of_guns >> i & 1) names.push_back(kOfGuns[i]);
        for (const char* const name : names) {
            if (name == kEffects[1]) {
                auto its = std::make_unique<ModelEffectInPass>();
                auto* const model = new ModelObject;
                model->m_materials.resize(1), model->m_materials[0].m_from = file;
                model->m_materials[0].m_mix[0] = model->m_mix[0][0];
                for (int c = 0; c < 4; ++c) model->m_mix[0][0][c] = 0.25f * float(c + 1);
                its->m_item->m_drawn = model;
                held.push_back(std::make_unique<HeldEffect>(std::move(its), HeldEffect::kModel | kNoPass));
            } else {
                auto its = std::make_unique<Particles>();
                its->system.m_materials.resize(2);
                for (Material& each : its->system.m_materials) each.m_from = file, each.m_mix[0] = file->colors.mix[0];
                held.push_back(std::make_unique<HeldEffect>(std::move(its), HeldEffect::kOfParticles | kNoPass));
            }
            held.back()->m_object.m_on = false;
            part.m_kept.push_back({.m_effect = held.back().get(), .m_name = StringId(name)});
        }
    }
    void say() const {
        for (const auto& each : held) {
            const EffectObject& its = each->m_object;
            std::printf("effect %d %x %x %x %x %d", its.m_on, bits(its.m_fade_to), bits(its.m_fade_seconds), bits(its.m_fade_left), bits(its.m_fade_from), its.m_off_after_fade);
            if (const auto* const of = dynamic_cast<const Particles*>(&its)) {
                std::printf(" %d %d %d %x %d %d %x", of->system.m_emits, of->off_at_end, of->restarts, bits(its.m_until_turned), its.m_turned_on, its.m_with_scene, bits(its.m_least_speed));
                for (const Material& material : of->system.m_materials)
                    for (int c = 0; c < 4; ++c) std::printf(" %x", bits(material.m_mix[0][c]));
            } else {
                for (int c = 0; c < 4; ++c) std::printf(" %x", bits(static_cast<const ModelEffectInPass&>(its).m_item->model()->m_materials[0].m_mix[0][c]));
                ObjectPlace place = its.m_place;
                const Vector3 size = place.scale();
                std::printf(" %x %x %x", bits(size.x), bits(size.y), bits(size.z));
            }
            std::puts("");
        }
    }
};

void text(MemoryStream& to, const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); }

// Her script, and who listens.
void listen() {
    lua_newtable(lua::g_state);
    for (const char* const each : {"OnAbilityEWBegin", "OnAbilityEWEnd", "OnAbilityChargeCharged", "OnBeamWeaponChanged"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* state) { return std::printf("script %s\n", lua_tostring(state, lua_upvalueindex(1))), 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "Heard");
    static Listeners<>::Listener hears{nullptr, [](void*) { return std::puts("told of the burst"), true; }};
    g_game->m_burst_listeners.add(hears);
}

// Her model, of which only the arm cannon's material is there.
struct Looks : CSamusModelUpdaterComponent {
    resource::ModelMaterial cannon{};
    DrawnModel drawn;
    Looks() {
        cannon.name = "MP_SamusMtl00_31";
        auto* const object = new ModelObject;
        Material& its = object->m_materials.emplace_back();
        its.m_from = &cannon;
        for (int which = 0; which < 3; ++which) its.m_mix[which] = cannon.colors.mix[which];
        drawn.m_drawn = object;
    }
    DrawnModel* drawn_model() override { return &drawn; }
};

struct One {
    CEntity samus, ball;
    CInventoryComponent items;
    CSpecialEnergyComponent aeion;
    CAbilityComponent abilities;
    CSamusGunComponent guns;
    CInputComponent input;
    CFireComponent fires;
    CAimComponent aim;
    CAnimationComponent plays;
    CScriptComponent script;
    SoundsNoted sounds;
    Shown hers, balls;
    Looks looks;
    CAbilityEnergyWave* burst;

    One(AnimationTree& tree, bool has_fire, uint32_t shows) : hers(samus, has_fire, shows), balls(ball, true, 0) {
        static CCharClassComponent of_guns, of_aeion, of_abilities;
        of_guns.name = StringId("GUN"), of_aeion.name = StringId("SPECIALENERGY"), of_abilities.name = StringId("ABILITY");
        for (CEntity* const each : {&samus, &ball}) {
            each->name = StringId("samus"), each->on = true, each->waits_for_group = false;
            each->ways[size_t(Way::kInventory)] = &items, each->ways[size_t(Way::kScript)] = &script, each->ways[size_t(Way::kAudio)] = &sounds;
            each->parts.append(&aeion), each->parts.append(&abilities);
        }
        for (CComponent* const each : std::initializer_list<CComponent*>{&items, &aeion, &abilities, &guns, &input, &fires, &aim, &plays, &script, &sounds}) each->entity = &samus;
        script.m_name.set("Heard");
        plays.m_tree = &tree;
        guns.settings = &of_guns, aeion.settings = &of_aeion, abilities.settings = &of_abilities;
        guns.m_fire = &fires;
        samus.ways[size_t(Way::kGun)] = &guns, samus.ways[size_t(Way::kInput)] = &input, samus.ways[size_t(Way::kAnimation)] = &plays, samus.ways[size_t(Way::kAim)] = &aim;
        looks.entity = &samus, samus.ways[size_t(Way::kModelUpdater)] = &looks;
        aeion.m_most = aeion.m_amount = 1000;
        game_entities().m_first_player = game_entities().m_player = EntityHandle(&samus), game_entities().m_second_player = EntityHandle(&ball);
        items.set(StringId("ITEM_SPECIAL_ENERGY_ENERGY_WAVE"), 1), items.set(StringId("ITEM_WEAPON_CHARGE_BEAM"), 1);
    }
};

}  // namespace

// In place of the game's, which would need her actions.
bool msr::game::action_has(const CEntity&, const char* tag) { return cant_fire && std::string(tag) == "Cant Fire"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

// One sound at a time: it is heard until a request ends it.
namespace msr::game {
sound::SoundPlayer* g_sounds = nullptr;
void (*on_sound_asked)(const sound::Effect&, const Vector3*, float, float) = nullptr;
sound::SoundId begin_sound(const sound::Effect&) { return 0; }
sound::SoundId begin_sound_at(const sound::Effect&, const Vector3&, float, float) { return 0; }
bool sound_is_heard(sound::SoundId sound) { return sound && sound_goes_on; }
const sound::SoundPlayer::Sound* look_at_sound(sound::SoundId sound) {
    static sound::SoundPlayer::Sound its;
    return sound_is_heard(sound) ? &its : nullptr;
}
uint32_t sounds_heard_of(const StringId&) { return 0; }
void stop_sound(sound::SoundId) {}
void fade_sound_out(sound::SoundId, float, float) {}
void set_sound_pitch(sound::SoundId, float) {}
void set_pitch_of_sounds(float) {}
void keep_sound_pitch(sound::SoundId) {}
void set_sound_loudness(sound::SoundId, float) {}
void place_sound(sound::SoundId, const Vector3&) {}
void silence_effects() {}
void end_muffling() {}
Vector3 sound_ear() { return {0, 0, 0}; }
void place_sound_ear(const Vector3&, const Vector3&) {}
void load_sound(const StringId&) {}
void unload_sound(const StringId&) {}
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = luaL_newstate();
    listen();
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    One* one = nullptr;
    static const AbilityKind kBurst{StringId("EnergyWave"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_WAVE")};
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto name = [&words] { std::string its; words >> its; return its; };
        if (what == "new") {                             // the one before stays, as nothing here takes it apart
            const uint32_t has_fire = next();
            CTunableSamusGunComponent::s_tunable.boost_burst_rate_of_fire = int32_t(next());
            one = new One(tree, has_fire, next());
            auto& wave = CTunableWaveBeam::s_tunable;
            auto& plasma = CTunablePlasmaBeam::s_tunable;
            auto& spazer = CTunableSpazerBeam::s_tunable;
            for (float* const each : {&wave.boost_energy, &wave.boost_energy_with_phase, &plasma.boost_energy, &plasma.boost_energy_with_phase, &spazer.boost_energy, &spazer.boost_energy_with_phase}) *each = real();
            cant_fire = false, sound_goes_on = true, g_time_speed = 1;
            one->abilities.m_abilities.push_back(std::make_unique<CAbilityEnergyWave>(kBurst));
            one->burst = static_cast<CAbilityEnergyWave*>(one->abilities.m_abilities[0].get());
            one->burst->begin(one->abilities);
            FunctionCall given;
            for (const char* const each : kEffects) text(given.arguments, each);
            given.arguments.move_to(0);
            one->burst->take_arguments(given);
        } else if (what == "gun") {                      // its name, class and group; how it bursts, unless nothing is said of that; whether it can charge
            const std::string its = name(), type = name();
            const int32_t group = int32_t(next()), rank = 0;
            const uint32_t says = next(), bursts = next(), rate = next(), charges = next(), old = next(), unnamed = next();
            const float none = 0;
            MemoryStream given;
            text(given, its), text(given, type), text(given, "third"), given.write(&none, 4), text(given, "");
            for (const char* const each : {"burst", "charged", "boosted", ""}) text(given, unnamed ? "" : each);
            text(given, its + "_charges"), given.write(&group, 4), given.write(&rank, 4);
            for (int i = 0; i < 3; ++i) { const uint32_t color = next(); given.write(&color, 4); }
            if (!old) text(given, its + "_fires"), text(given, its + "_ends");
            given.move_to(0);
            one->guns.add_primary_gun(given);
            if (says) {
                MemoryStream boost;
                text(boost, its), boost.write(&bursts, 1), boost.write(&rate, 4);
                one->guns.set_boost(boost);
            }
            if (charges) {
                MemoryStream charge;
                text(charge, its);
                for (const char* const each : {"grows", "full", "ends", "lasts"}) text(charge, unnamed ? "" : each);
                one->guns.set_charge(charge);
            }
        } else if (what == "fired") {
            FireKind how;
            how.m_kind = int32_t(next()), how.m_charged = next();
            one->guns.m_gun->fired(how);
        } else if (what == "filled") {
            one->guns.fill_charge(real());
        } else if (what == "stops") {
            one->guns.stops_playing(&one->ball);
        } else if (what == "drift") {
            one->samus.drift_factor = real();
        } else if (what == "cannon") {
            const std::string its = name();
            one->looks.m_gun = StringId(its == "-" ? "" : its.c_str());
            one->looks.update_gun_color();
        } else if (what == "first") {
            one->guns.use_strongest();
        } else if (what == "select") {
            one->guns.select(StringId(name().c_str()));
        } else if (what == "next") {
            one->guns.next_gun();
        } else if (what == "on") {
            one->burst->turn_on();
        } else if (what == "off") {
            one->burst->turn_off(false);
        } else if (what == "usable") {
            one->abilities.m_can_be_used = next(), one->burst->settle();
        } else if (what == "aeion") {
            one->aeion.m_amount = real();
        } else if (what == "slow") {
            g_time_speed = real();
        } else if (what == "cant") {
            cant_fire = next();
        } else if (what == "sounds") {
            sound_goes_on = next();
        } else if (what == "ability") {
            one->burst->step(real());
        } else if (what == "plays") {
            CEntity* const who = next() ? &one->ball : &one->samus;
            if (who != game_entities().m_player.get()) one->burst->stops_playing(who), one->abilities.entity = who, game_entities().m_player = EntityHandle(who);
        } else if (what == "level") {
            one->burst->renew();
        } else if (what == "made_new") {
            one->guns.renew();
        } else if (what == "cutscene") {
            one->guns.cutscene_begins();
        } else if (what == "step") {
            const float delta = real();
            one->input.m_is_deaf = next();
            for (uint32_t left = next(); left; --left) {
                PlayerActionMessage message{};
                message.action = PlayerAction(next()), message.event = InputEvent(next());
                one->guns.m_hears.m_messages.push_back(message);
            }
            one->guns.step(delta);
        }
        say_sounds();
        const CSamusGunComponent& g = one->guns;
        const auto said = [](const StringId& each) { return each.empty() ? "-" : each.c_str(); };
        std::printf("fires %s %d %d %d %d\n", one->fires.m_gun ? one->fires.m_gun->m_name.c_str() : "-", one->fires.m_second, one->fires.m_how.m_kind, one->fires.m_how.m_charged, one->fires.m_how.m5);
        one->fires.m_gun = nullptr, one->fires.m_second = false, one->fires.m_how = {};
        std::printf("gun %s %d %d %x %x %x %d %d %d %d %d %d %s %d %d\n", g.m_gun ? g.m_gun->m_name.c_str() : "-", g.mB0, g.mC8, bits(g.m_charge), bits(g.m_charge_fires_at), bits(g.m_charge_full_at), g.m_charge_shows,
                    g.m_charge_stays, g.m_charge_given, g.mDA, g.m_charge_heard != 0, g.m_burst_sounds, said(g.m_burst_end_sound), g.m_ice_comes_back, g.m_until_burst_shot);
        std::printf("cannon");
        for (int c = 0; c < 4; ++c) std::printf(" %x", bits(one->looks.drawn.model()->m_materials[0].m_mix[0][c]));
        std::puts("");
        std::printf("ability %u %d %x aeion %x\n", one->burst->state(), one->burst->m_is_on, bits(one->burst->m_seconds), bits(one->aeion.m_amount));
        one->hers.say(), one->balls.say();
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
