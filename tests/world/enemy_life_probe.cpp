// The life part of an enemy on the requests of tests/world/enemy_life.py, which has the original's side. stdin: a command to a line; stdout: what happened, the
// part, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/character_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/player_info.h"
#include "game/world/script_component.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

std::set<std::string> tags, actions;             // of the action at play, and those that its file has
ActionCall::Span hurt_tweak, death_tweak, block_tag;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Colliders : CComponent {
    void turned_off() override { std::puts("out of the space"); }
};
struct Told : CEnemyLifeComponent {
    void lost_all(float before, const Hit& hit) override { std::printf("lost all of %x %x\n", bits(before), bits(hit.m_damage)); }
    void died(CLifeComponent::State before, const Hit* hit) override { std::printf("died %d\n", int(before)), CEnemyLifeComponent::died(before, hit); }
    void came_alive(CLifeComponent::State before) override { std::printf("alive %d\n", int(before)), CEnemyLifeComponent::came_alive(before); }
};
struct Looks : CComponent {                      // a model of two materials
    resource::ModelMaterial of[2]{};
    DrawnModel drawn;
    Looks() {
        auto* const object = new ModelObject;
        for (int i = 0; i < 2; ++i) {
            Material& each = object->m_materials.emplace_back();
            each.m_from = &of[i];
            for (int which = 0; which < 3; ++which) each.m_mix[which] = of[i].colors.mix[which];
        }
        drawn.m_drawn = object;
    }
    DrawnModel* drawn_model() override { return &drawn; }
    float* mix(int i) { return const_cast<float*>(drawn.model()->m_materials[size_t(i)].m_mix[0]); }
};
template <class Moves> struct ByTag : Moves {       // it keeps its angles as the tag says
    bool keeps_its_angles() const override { return tags.contains("Ignore Rotation"); }
};
struct Ice : CFrozenComponent {
    HitResult hit(Hit&) override { return std::printf("asks the ice\n"), answer; }
    HitResult answer = HitResult::kNothing;
};
struct Shield : CEnemyShieldComponent {
    HitResult hit(const Hit&) override { return std::printf("asks the shield\n"), answer; }
    HitResult answer = HitResult::kNothing;
};
struct Minds : CCharClassAIComponent {
    bool harmless = false;
    bool ignores(const CEntity&, const Hit&) const override { return harmless; }
};
struct Mind : CAIComponent {
    void met_beam_burst(const Hit&, bool kept_off) override { std::printf("met the Beam Burst %d\n", kept_off); }
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return number(next()); }
    std::string text() {
        std::string its;
        return line >> its, its == "-" ? "" : its;
    }
};
void write_setting(std::vector<uint8_t>& to, const char* name, const char* text) {
    to.assign({1, 0, 0, 0});
    for (const char* const each : {name, "string", text}) to.insert(to.end(), each, each + std::string(each).size() + 1);
}

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) { return tags.contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) {
    return !tags.contains(tag) ? nullptr : std::string(tag) == "Tweak Impact Animation" ? &hurt_tweak : std::string(tag) == "Invulnerability" ? &block_tag : &death_tweak;
}
bool msr::game::has_action(const CEntity&, const char* name) { return actions.contains(name); }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) {
    std::printf("starts %s %x %d\n", name, flags, frame);
    return actions.contains(name);
}
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues& arguments, StringId* name) {
    String text;
    if (!arguments.get(name_hash("Action"), &text)) return false;
    *name = StringId(text.c_str());
    return true;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CTunableEnemyLifeComponent::s_tunable.death_phase_displacement_factor_override = 0.4f;
    CTunableCharClassAIComponent::s_tunable.hornoad = 200.0f;
    CEntity entity, hers, other;
    entity.on = true;
    CCharClassEnemyLifeComponent settings;
    CCharClassComponent effects_settings;
    effects_settings.name = StringId("FX");
    UnportedPart ai_settings("");
    ai_settings.name = StringId("AI");
    Minds minds;
    minds.name = StringId("AI");
    CComponent animation, unported;
    CFXComponent effects;
    std::unique_ptr<CAIComponent> ai;
    std::unique_ptr<CAINavigationComponent> navigation;
    CFactionComponent side, her_side;
    effects.entity = &entity, effects.settings = &effects_settings, unported.settings = &ai_settings;
    Colliders colliders;
    Ice ice;
    ice.entity = &entity, ice.m_flash_left = -7;
    Shield shield;
    CCharClassComponent shield_settings;
    shield_settings.name = StringId("ENEMYSHIELD");
    shield.entity = &entity, shield.settings = &shield_settings;
    Looks looks;
    ByTag<CCharacterMovement> any_moves;
    ByTag<CSideEnemyMovement> side_moves;
    Told her_life;
    any_moves.entity = side_moves.entity = &entity;
    CCharacterMovement* its_moves = &any_moves;
    hers.ways[size_t(Way::kLife)] = &her_life;
    entity.ways[size_t(Way::kModelUpdater)] = &looks;
    std::unique_ptr<Told> part;
    SoundsNoted sounds;
    lua_State* const L = lua::g_state = luaL_newstate();
    lua_createtable(L, 0, 0);
    for (const char* const each : {"LaunchDamageSound", "OnDead"}) {
        lua_pushstring(L, each);
        lua_pushcclosure(L, [](lua_State* in) { return std::printf("script %s\n", lua_tostring(in, lua_upvalueindex(1))), 0; }, 1);
        lua_setfield(L, -2, each);
    }
    lua_setfield(L, LUA_GLOBALSINDEX, "Its");
    CScriptComponent script;
    script.entity = &entity, script.m_name = String("Its");
    CCharClassAbilityComponent abilities;
    CAbilityComponent hers_are;
    abilities.name = StringId("ABILITY"), abilities.m_kill_effect = StringId("kill effect"), abilities.m_kill_sound = StringId("kill.wav");
    hers_are.entity = &hers, hers_are.settings = &abilities, hers.parts.append(&hers_are);
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            part = std::make_unique<Told>();
            effects.m_struck_left = 0;
            hers.place.put_at({0, 0, 0});
            part->entity = &entity, part->settings = &settings;
            ai = std::make_unique<Mind>(), navigation = std::make_unique<CAINavigationComponent>();
            ai->take_settings(&minds, false), ai->entity = navigation->entity = &entity;
            entity.place.take_angles({0, 0, 0}), entity.was_turned = entity.sleeps = false, entity.drift_factor = 1, any_moves.speed = side_moves.speed = {0, 0, 0};
            std::fill_n(looks.mix(0), 4, 0.0f), std::fill_n(looks.mix(1), 4, 0.0f);
        } else if (what == "names") {            // its six actions
            for (StringId* const each : {&part->m_hurt_action, &part->m_death_action, &part->m_hurt_back_action, &part->m_death_back_action, &part->m_death_air_action, &part->m_death_air_back_action})
                *each = StringId(words.text().c_str());
        } else if (what == "settings") {
            using C = CCharClassEnemyLifeComponent;
            for (float C::*const which : {&C::m_power_beam, &C::m_wave_beam, &C::m_spazer_beam, &C::m_plasma_beam, &C::m_ice_beam, &C::m_charge_beam, &C::m_weapon_boost, &C::m_missile,
                                          &C::m_super_missile, &C::m_bomb, &C::m_screw_attack, &C::m_spin_attack, &C::m_flash_for, &C::m_least_between_sounds, &C::m_most_between_sounds})
                settings.*which = words.real();
            const uint32_t how = words.next();
            settings.m_dies_of_power_bombs = how & 1, settings.m_immune_effect = how & 2, settings.m_never_turns = how & 4;
        } else if (what == "around") {           // what there is of it and of her, how it stands, the tags and actions
            const uint32_t how = words.next();
            entity.ways[size_t(Way::kCollision)] = how & 1 ? &colliders : nullptr;
            entity.ways[size_t(Way::kAudio)] = &sounds;
            entity.ways[size_t(Way::kScript)] = how & 2048 ? &script : nullptr;
            hers_are.settings = how & 1024 ? &abilities : nullptr;
            its_moves = how & 128 ? static_cast<CCharacterMovement*>(&side_moves) : &any_moves;
            entity.ways[size_t(Way::kMovement)] = how & 2 ? its_moves : nullptr;
            entity.ways[size_t(Way::kAnimation)] = &animation;
            its_moves->in_air = how & 4, its_moves->speed = {1, 2, 3};
            game_entities().m_player = EntityHandle(how & 8 ? &hers : nullptr);
            her_life.m_state = how & 16 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            entity.parts.clear();
            if (how & 32) entity.parts.append(&effects);
            entity.ways[size_t(Way::kFX)] = how & 32 ? &effects : nullptr, effects.m_struck_left = 0;
            entity.ways[size_t(Way::kAI)] = (how & 320) == 64 ? ai.get() : nullptr;
            if (how & 64) entity.parts.append(how & 256 ? &unported : ai.get());
            entity.drift_factor = how & 512 ? 0.4f : 1.0f;
            const float x = words.real();
            entity.place.put_at({x, 0, 0});
            entity.place.take_angles({0, words.real(), 0});
            const std::string named = words.text();
            write_setting(ai_settings.kept, "sLife", named.c_str()), minds.m_life = StringId(named.c_str());
            block_tag.arguments = std::make_unique<NamedValues>();
            const uint32_t block = words.next(), far = words.next();
            if (block & 1) block_tag.arguments->set(name_hash("Launch Block FX"), true);
            if (block & 4) block_tag.arguments->set(name_hash("Block FX Relative To Player"), (block & 2) != 0);
            if (block & 16) block_tag.arguments->set(name_hash("Block FX Relative To Player Radius"), int32_t(far));
            else if (block & 8) block_tag.arguments->set(name_hash("Block FX Relative To Player Radius"), number(far));
            entity.mC0 = words.real();
            const float her_y = words.real(), her_z = words.real();
            hers.place.put_at({hers.place.place().x, her_y, her_z});
            for (auto* const all : {&tags, &actions}) {
                all->clear();
                for (std::string each = words.text(); each != "."; each = words.text()) {
                    for (char& letter : each) if (letter == '~') letter = ' ';
                    all->insert(each);
                }
            }
            for (ActionCall::Span* const each : {&hurt_tweak, &death_tweak}) {
                each->arguments = std::make_unique<NamedValues>();
                if (const std::string action = words.text(); !action.empty()) each->arguments->set(name_hash("Action"), action.c_str());
            }
            if (const int32_t frame = int32_t(words.next())) death_tweak.arguments->set(name_hash("Frame"), frame);
        } else if (what == "minds") {            // whether its AI's settings say that hits do no harm, the boost, whether it sleeps, and how it and she stand to each other
            minds.harmless = words.next(), minds.m_dies_of_spider_boost = words.next(), entity.sleeps = words.next(), ai->m_may_sleep = true;
            entity.ways[size_t(Way::kAINavigation)] = words.next() ? navigation.get() : nullptr;
            side.m_side = Side(words.next()), her_side.m_side = Side(words.next());
            entity.ways[size_t(Way::kFaction)] = side.m_side == Side::kNone ? nullptr : &side;
            hers.ways[size_t(Way::kFaction)] = her_side.m_side == Side::kNone ? nullptr : &her_side;
            navigation->m_look.x = words.real(), navigation->m_look.y = words.real(), navigation->m_look.z = words.real();
            entity.was_turned = false;
        } else if (what == "ice") {
            entity.ways[size_t(Way::kFrozen)] = words.next() ? &ice : nullptr;
            ice.m_state = CFrozenComponent::State(words.next()), ice.answer = HitResult(words.next()), player_info().m_ice_first = words.next();
        } else if (what == "shield") {
            if (words.next()) entity.parts.append(&shield);
            shield.answer = HitResult(words.next());
        } else if (what == "poke") {
            CEnemyLifeComponent& p = *part;
            p.m_most = words.real(), p.m_life = words.real(), p.m44 = words.real(), p.m_cannot_be_hurt = words.next(), p.m_state = CLifeComponent::State(words.next());
            p.m_since_sound = words.real(), p.m_next_sound = words.real(), p.m_flash_left = words.real();
        } else if (what == "hit") {
            crt::seed_random(words.next());
            const uint32_t how = words.next();
            Hit hit;
            hit.m_damage = words.real(), hit.m_kinds = words.next();
            const float x = words.real();
            how & 1 ? hers.place.put_at({x, hers.place.place().y, hers.place.place().z}) : other.place.put_at({x, 0, 0});
            hit.m_effect = how & 32 ? HitEffect::kBlood : HitEffect::kUnknown;
            hit.m_by = how & 1 ? &hers : how & 2 ? &other : nullptr;
            hit.m_without_action = how & 4, hit.m_without_reaction = how & 8, hit.m_without_turn = how & 16;
            hit.m_action = StringId(words.text().c_str());
            hit.m_contact.m_says = words.next();
            hit.m_contact.m_at = {words.real(), 5, 6}, hit.m_contact.m_toward = {words.real(), 7, 8};
            const HitResult result = part->hit(hit);
            say_effects();
            say_sounds();
            std::printf("answers %d %x %x %x %d\n", int(result), bits(hit.m_damage), bits(hit.m6C), bits(hit.m70), hit.m_turned);
        } else if (what == "step") {
            part->step(words.real());
        } else if (what == "renew") {
            part->renew();
        } else if (what == "begins") {
            part->pre_begin_play();
        } else if (what == "colors") {           // of both materials
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 4; ++j) looks.mix(i)[j] = words.real();
        } else if (what == "random") {           // the first number after that seed
            crt::seed_random(words.next());
            std::printf("%x\n.\n", uint32_t(crt::random()));
            std::fflush(stdout);
            continue;
        }
        const CEnemyLifeComponent& p = *part;
        std::printf("part %x %x %x %d %x %x %x %d %d %x %x %x\n", bits(p.m_most), bits(p.m_life), bits(p.m44), int(p.m_state), bits(p.m_alive_for), bits(p.m_dead_for), p.m_died_of, p.m_died_specially,
                    p.m_died_charging, bits(p.m_since_sound), bits(p.m_next_sound), bits(p.m_flash_left));
        std::printf("hit at %x %x %x toward %x %x %x, drift %x speed %x\n", bits(p.m_hit_at.x), bits(p.m_hit_at.y), bits(p.m_hit_at.z), bits(p.m_hit_toward.x), bits(p.m_hit_toward.y),
                    bits(p.m_hit_toward.z), bits(entity.drift_factor), bits(its_moves->speed.y));
        const Vector3& look = navigation->m_look;
        std::printf("looks %x %d %d %x %x %x\n", bits(entity.place.angles().y), entity.was_turned, navigation->m_has_order, bits(look.x), bits(look.y), bits(look.z));
        std::printf("heard %d %x %d %d\n", ai->m_was_impacted, bits(ai->m_since_hurt), ai->m_may_sleep, entity.sleeps);
        bool yes = false;
        float so_far = 0;
        for (const char* const name : {"bDamaged", "bImpacted"}) if (ai->m_values.get(CAIComponent::section(), StringId(name), &yes)) std::printf("kept %s %d\n", name, yes);
        if (ai->m_values.get(CAIComponent::section(), StringId("fAccumulatedDamage"), &so_far)) std::printf("kept fAccumulatedDamage %x\n", bits(so_far));
        std::printf("ice %x struck %x\n", bits(std::exchange(ice.m_flash_left, -7.0f)), bits(effects.m_struck_left));
        std::printf("colors");
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 4; ++j) std::printf(" %x", bits(looks.mix(i)[j]));
        std::puts("\n.");
        std::fflush(stdout);
    }
    std::_Exit(0);                               // the parts lie on the stack
}
