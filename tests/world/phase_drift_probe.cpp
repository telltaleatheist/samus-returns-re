// The Phase Drift beside a Scan Pulse on the requests of tests/world/phase_drift.py, which has the original's side. stdin: a command to a line; stdout: what it leaves, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_pool.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/boss_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/phase_drift.h"
#include "game/world/scanning_pulse.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"
#include "panels_noted.h"
#include "sounds_noted.h"
#include "tanks_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

bool ignores = false, sound_goes_on = false;
float pitch_of_all = 1;

// The kind of the crossing, which only a level's sub-areas set.
template <auto kMember>
struct Reached {
    friend SubAreas::Crossing& crossing_of(SubAreas& of) { return of.*kMember; }
};
SubAreas::Crossing& crossing_of(SubAreas& of);
template struct Reached<&SubAreas::m_crossing>;

const AbilityKind& kind(uint32_t which) {
    static const AbilityKind kKinds[] = {{StringId("ScanningPulse"), StringId("ITEM_SPECIAL_ENERGY_SCANNING_PULSE")}, {StringId("PhaseDisplacement"), StringId("ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT")}};
    return kKinds[which];
}

}  // namespace

// In place of the game's, which would need her actions.
bool msr::game::action_has(const CEntity&, const char* tag) { return ignores && std::string(tag) == "Ignore Ability Activation"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

// The pulse's pictures without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t) {
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

namespace msr::game {
sound::SoundPlayer* g_sounds = nullptr;
void (*on_sound_asked)(const sound::Effect&, const Vector3*, float, float) = nullptr;
sound::SoundId begin_sound(const sound::Effect& what) { return on_sound_asked(what, nullptr, 0, 0), sound_goes_on = true, 1; }
sound::SoundId begin_sound_at(const sound::Effect&, const Vector3&, float, float) { return 0; }
bool sound_is_heard(sound::SoundId sound) { return sound && sound_goes_on; }
const sound::SoundPlayer::Sound* look_at_sound(sound::SoundId) { return nullptr; }
uint32_t sounds_heard_of(const StringId&) { return 0; }
void stop_sound(sound::SoundId) {}
void fade_sound_out(sound::SoundId, float seconds, float after) { sounds_asked += "fades", add_sound_number(after), add_sound_number(seconds), sounds_asked += "\n"; }
void set_sound_pitch(sound::SoundId, float) {}
void set_pitch_of_sounds(float pitch) { pitch_of_all = pitch; }
void keep_sound_pitch(sound::SoundId) {}
void set_sound_loudness(sound::SoundId, float volume) { sounds_asked += "loudness", add_sound_number(volume), sounds_asked += "\n"; }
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
    g_frame_drawing = new FrameDrawing;
    lua::g_state = luaL_newstate();
    lua_newtable(lua::g_state);
    for (const char* const each : {"OnAbilityPDBegin", "OnAbilityPDEnd"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* state) { return sounds_asked += std::string("script ") + lua_tostring(state, lua_upvalueindex(1)) + "\n", 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "Heard");
    listen_to_sounds();
    g_sub_areas = new SubAreas;
    auto& numbers = CTunableAbilityPhaseDisplacement::s_tunable;
    numbers.energy_per_second = 100, numbers.alpha_energy_per_second = 90, numbers.gamma_energy_per_second = 80, numbers.zeta_energy_per_second = 70, numbers.omega_energy_per_second = 60;
    numbers.queen_energy_per_second = 50.5f, numbers.ridley_energy_per_second = 200, numbers.manic_miner_bot_energy_per_second = 101;
    auto& pulse_numbers = CTunableAbilityScanningPulse::s_tunable;
    pulse_numbers.energy_on_activation = 300, pulse_numbers.discovered_tiles_time = 6, pulse_numbers.discovered_tiles_distance = 1500, pulse_numbers.charging_time = 0.5f;
    CTunableAbilityComponent::s_tunable.hold_to_start_deactivating_all = 0.25f;
    CTunableAbilityComponent::s_tunable.hold_to_complete_deactivating_all = 1;
    CCharClassComponent ability_settings, aeion_settings, slows_settings;
    ability_settings.name = StringId("ABILITY"), aeion_settings.name = StringId("SPECIALENERGY"), slows_settings.name = StringId("PHASEDISPLACEMENT");
    CEntity* entity = nullptr;
    CInputComponent* input = nullptr;
    CInventoryComponent* items = nullptr;
    CSpecialEnergyComponent* aeion = nullptr;
    CAbilityComponent* part = nullptr;
    CScriptComponent* script = nullptr;
    CPhaseDisplacementComponent* slows = nullptr;
    CAbilityPhaseDisplacement* drift = nullptr;
    CEntity boss;
    CBossAIComponent ai;
    CComponent other;
    CCharClass its_class;
    boss.actor_class = &its_class;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        bool is_hers = true;                         // of what is hers all is told
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {                         // the one before stays, as nothing here takes it apart
            begin_panels();
            entity = new CEntity;
            entity->name = StringId("samus"), entity->on = true, entity->waits_for_group = false;
            input = new CInputComponent, items = new CInventoryComponent, aeion = new CSpecialEnergyComponent, part = new CAbilityComponent, script = new CScriptComponent, slows = new CPhaseDisplacementComponent;
            script->m_name.set("Heard"), entity->ways[size_t(Way::kScript)] = script, slows->settings = &slows_settings;
            for (CComponent* const each : std::initializer_list<CComponent*>{input, items, aeion, part, script, slows}) each->entity = entity, entity->parts.append(each);
            entity->ways[size_t(Way::kInput)] = input, entity->ways[size_t(Way::kInventory)] = items;
            aeion->settings = &aeion_settings, part->settings = &ability_settings;
            aeion->m_most = aeion->m_amount = 1000;
            game_entities().m_player = EntityHandle(entity);
            ignores = false, g_game->m_scenario_is_loading = false, g_game->m13CC = true;
            part->m_abilities.push_back(std::make_unique<CAbilityScanningPulse>(kind(0)));
            part->m_abilities.push_back(std::make_unique<CAbilityPhaseDisplacement>(kind(1)));
            drift = static_cast<CAbilityPhaseDisplacement*>(part->m_abilities[1].get());
            g_frame_drawing->m_effect = PictureEffect::kBloom;
            g_time_speed = pitch_of_all = 1, sound_goes_on = false, crossing_of(*g_sub_areas) = SubAreas::Crossing::kNone, game_entities().m_boss = {};
            for (const auto& each : part->m_abilities) each->begin(*part);
            sounds_asked.clear();
        } else if (what == "item") {
            const uint32_t which = next();
            items->set(kind(which).m_item, float(next()));
        } else if (what == "aeion") {
            aeion->set_amount(real());
        } else if (what == "disable") {
            part->disable_for(real());
        } else if (what == "unlock") {
            CAbility& its = *part->m_abilities[next()];
            its.unlock(next());
        } else if (what == "step") {
            ignores = next(), input->m_is_deaf = next(), g_game->m_scenario_is_loading = next(), g_game->m13CC = next();
            const float delta = real();
            part->m_hears.m_messages.clear();
            for (uint32_t left = next(); left; --left) {
                PlayerActionMessage message{};
                message.action = PlayerAction(next()), message.event = InputEvent(next()), message.value = real();
                part->m_hears.m_messages.push_back(message);
            }
            part->step(delta);
        } else if (what == "any") {
            part->choose_any();
        } else if (what == "off") {
            part->turn_all_off(next());
        } else if (what == "level") {
            part->level_changed();
        } else if (what == "turned") {
            part->turned_off();
        } else if (what == "begins") {
            part->cutscene_begins();
        } else if (what == "over") {
            part->cutscene_is_over();
        } else {
            is_hers = false;
            if (what == "boss") {
                std::string name;
                words >> name;
                its_class.name = StringId(name.c_str());
                game_entities().m_boss = next() ? EntityHandle(&boss) : EntityHandle();
                boss.ways[size_t(Way::kAI)] = next() ? static_cast<CComponent*>(&ai) : &other;
                ai.m_fights = next();
            } else if (what == "factor") {
                slows->m_factor = real(), slows->m_pitch = real();
            } else if (what == "crossing") {
                crossing_of(*g_sub_areas) = SubAreas::Crossing(next());
            } else if (what == "silent") {
                sound_goes_on = false;
            } else if (what == "mode") {
                std::string name;
                words >> name;
                slows->mode_changed(String(name.c_str()), String(name.c_str()));
            } else if (what == "renew") {
                drift->renew();
            }
        }
        const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
        if (is_hers) {
            const CAbilityComponent& p = *part;
            const int chosen = p.m_chosen == p.m_abilities[0].get() ? 0 : p.m_chosen ? 1 : -1;
            std::printf("part %d %d %x %d %x %d %d %d %d disabled %x aeion %x\n", chosen, p.m_was_refused, bits(p.m_refused_for), p.m_button_is_down, bits(p.m_button_seconds), p.m_aims, p.m_is_allowed,
                        p.m_can_be_used, p.m_began_to_aim, bits(p.m_disabled_for), bits(aeion->m_amount));
            for (const auto& each : p.m_abilities) std::printf("ability %d %d %x\n", int(each->state()), each->m_is_on, bits(each->m_seconds));
            const auto& pulse = static_cast<const CAbilityScanningPulse&>(*p.m_abilities[0]);
            std::printf("pulse %x %x %x\n", bits(pulse.m_left), bits(pulse.m_shows_for), bits(pulse.m_screams_in));
            say_tanks();
            say_panels();
        }
        std::printf("drift %d %x\nslows %x %x", drift->m_has_begun, bits(drift->m_price), bits(slows->m_factor), bits(slows->m_pitch));
        for (const auto& each : {slows->m_speed, slows->m_sounds})
            for (const float value : {each.now, each.from, each.to, each.whole, each.passed}) std::printf(" %x", bits(value));
        std::printf("\ntime %x pitch %x look %d\n", bits(g_time_speed), bits(pitch_of_all), int(g_frame_drawing->m_effect));
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
