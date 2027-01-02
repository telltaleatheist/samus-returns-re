// Samus's abilities on the requests of tests/world/abilities.py, which has the original's side. stdin: a command to a line; stdout: her part, both abilities, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/scene.h"
#include "game/lua/script_garbage.h"
#include "game/menus/hud.h"
#include "game/reflection/class_table.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/scanning_pulse.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"
#include "panels_noted.h"
#include "sounds_noted.h"
#include "tanks_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

bool ignores = false;
std::string scripts_called;                          // a line for each

const AbilityKind& kind(uint32_t which) {
    static const AbilityKind kKinds[] = {{StringId("ScanningPulse"), StringId("ITEM_SPECIAL_ENERGY_SCANNING_PULSE")}, {StringId("EnergyWave"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_WAVE")}};
    return kKinds[which];
}

// What is seen of her or of the ball: effects without particles, and a model of one part. They stay to the end.
constexpr const char* kEffects[] = {"sedebuf", "sedebufpart", "sereset"};
struct Looks {
    CFXComponent* effects = new CFXComponent;
    HeldModel* model = new HeldModel;
    explicit Looks(CEntity& of) {
        of.ways[size_t(Way::kFX)] = effects, effects->entity = &of;
        auto* const part = new CModelUpdaterComponent;
        of.ways[size_t(Way::kModelUpdater)] = part, part->entity = &of, part->m_held = model;
        auto* const object = new ModelObject;
        object->m_ids.push_back({StringId("C01_SPEnergy")});
        model->m_object.m_item->m_drawn = object;
        for (const char* const each : kEffects) {
            auto* const its = new HeldEffect;
            its->m_marks = kNoPass;
            static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
            its->m_object.set_on(false);
            CFXComponent::Kept& kept = effects->m_kept.emplace_back();
            kept.m_effect = its, kept.m_name = StringId(each);
        }
    }
    void say() const {
        std::printf(" %x %d", std::bit_cast<uint32_t>(effects->m_weak_in), static_cast<ModelObject*>(model->m_object.m_item->m_drawn)->m_ids[0].m_shown);
        for (const auto& each : effects->m_kept) {
            EffectObject& its = each.m_effect->m_object;
            std::printf(" %d%d%d %x", its.m_on, its.particles()->m_emits, its.m_with_scene, std::bit_cast<uint32_t>(its.m_least_speed));
        }
    }
};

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

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    listen_to_sounds();
    lua::g_state = luaL_newstate();
    lua_newtable(lua::g_state);
    for (const char* const each : {"OnAbilityTypeChanged", "OnAbilitySPBegin", "OnBeginAbilitiesDisabled", "OnResetAbilitiesDisabled", "OnEndAbilitiesDisabled"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* state) { return scripts_called += std::string("script ") + lua_tostring(state, lua_upvalueindex(1)) + "\n", 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "Heard");
    auto& pulse_numbers = CTunableAbilityScanningPulse::s_tunable;
    pulse_numbers.energy_on_activation = 300, pulse_numbers.discovered_tiles_time = 6, pulse_numbers.discovered_tiles_distance = 1500, pulse_numbers.charging_time = 0.5f;
    CTunableAbilityComponent::s_tunable.hold_to_start_deactivating_all = 0.25f;
    CTunableAbilityComponent::s_tunable.hold_to_complete_deactivating_all = 1;
    CCharClassComponent ability_settings, aeion_settings;
    ability_settings.name = StringId("ABILITY"), aeion_settings.name = StringId("SPECIALENERGY");
    CEntity* entity = nullptr;
    CInputComponent* input = nullptr;
    CInventoryComponent* items = nullptr;
    CSpecialEnergyComponent* aeion = nullptr;
    CAbilityComponent* part = nullptr;
    CInputComponent* ball_input = nullptr;
    CEntity* ball = nullptr;
    Looks *hers = nullptr, *its_own = nullptr;
    CGrabComponent* holds = nullptr;
    CMorphBallMovement* rolls = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        int answer = -1;
        if (what == "places") {                      // which of the pulse's blocks are still there, 1 for one that is
            static const Block kBlock{};
            std::string taken;
            words >> taken;                          // a dash: there are none
            std::vector<const Block*> blocks;
            for (const char each : taken)
                if (each != '-') blocks.push_back(each == '1' ? &kBlock : nullptr);
            CAbilityScanningPulse::keep_empty_place(blocks);
            std::printf("%zu %zu\n.\n", blocks.size(), size_t(std::ranges::find(blocks, nullptr) - blocks.begin())), std::fflush(stdout);
            continue;
        }
        if (what == "new") {                         // the one before stays, as nothing here takes it apart
            begin_panels();
            panels().m_composition = new CHUD;   // without its icons
            take_tanks(0, 0, 0, 0, 0);
            entity = new CEntity;
            entity->name = StringId("samus"), entity->on = true, entity->waits_for_group = false;
            input = new CInputComponent, items = new CInventoryComponent, aeion = new CSpecialEnergyComponent, part = new CAbilityComponent;
            auto* const script = new CScriptComponent;
            script->m_name.set("Heard"), script->entity = entity, entity->ways[size_t(Way::kScript)] = script;
            for (CComponent* const each : std::initializer_list<CComponent*>{input, items, aeion, part}) each->entity = entity, entity->parts.append(each);
            entity->ways[size_t(Way::kInput)] = input, entity->ways[size_t(Way::kInventory)] = items;
            holds = new CGrabComponent, rolls = new CMorphBallMovement;
            entity->ways[size_t(Way::kGrab)] = holds, entity->ways[size_t(Way::kMorphBallMovement)] = rolls;
            aeion->settings = &aeion_settings, part->settings = &ability_settings;
            aeion->m_most = aeion->m_amount = 1000;
            ball = new CEntity, ball_input = new CInputComponent;
            ball_input->entity = ball, ball->ways[size_t(Way::kInput)] = ball_input;
            ball->on = true, ball->waits_for_group = false;
            hers = new Looks(*entity), its_own = new Looks(*ball);
            game_entities().m_player = game_entities().m_first_player = EntityHandle(entity), game_entities().m_second_player = EntityHandle(ball);
            ignores = false, g_game->m_scenario_is_loading = false, g_game->m13CC = true;
            part->m_abilities.push_back(std::make_unique<CAbilityScanningPulse>(kind(0)));
            part->m_abilities.push_back(std::make_unique<CAbility>(kind(1)));
            part->m_abilities[1]->m_cost = 100;
            for (const auto& each : part->m_abilities) each->begin(*part);
        }
        holds->m_ability_before = rolls->m_ability_before = StringId("EnergyWave");
        if (what == "item") {
            const uint32_t which = next();
            items->set(kind(which).m_item, float(next()));
        } else if (what == "aeion") {
            aeion->set_amount(real());
        } else if (what == "tanks") {
            const uint32_t those = next();
            const float life = real(), energy = real(), missiles = real(), supers = real();
            take_tanks(those, life, energy, missiles, supers);
        } else if (what == "scream") {
            static_cast<CAbilityScanningPulse&>(*part->m_abilities[0]).m_screams_in = real();
            crt::seed_random(next());
        } else if (what == "disable") {
            part->disable_for(real());
        } else if (what == "drift") {
            entity->drift_factor = real();
        } else if (what == "reset") {
            Blackboard none;
            part->player_is_reset(none);
        } else if (what == "begin") {
            part->begin_play();
        } else if (what == "unlock") {
            CAbility& its = *part->m_abilities[next()];
            its.unlock(next());
        } else if (what == "script") {
            static constexpr const char* kNames[] = {"ScanningPulse", "EnergyWave", "Nothing"};
            std::string way;
            words >> way;
            const char* const name = kNames[next()];
            const uint32_t first = next(), second = next();
            if (way == "unlock") part->unlock_ability(name, first);
            else answer = way == "active" ? part->is_ability_active(name) : way == "has" ? part->has_any_ability() : part->choose_ability(name, first, second);
        } else if (what == "available") {
            CAbility& its = *part->m_abilities[next()];
            its.make_available(next());
        } else if (what == "prepares") {
            part->prepare();
        } else if (what == "changes") {
            part->stops_playing(next() ? ball : entity);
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
        }
        const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
        const CAbilityComponent& p = *part;
        const int chosen = p.m_chosen == p.m_abilities[0].get() ? 0 : p.m_chosen ? 1 : -1;
        std::printf("part %d %d %x %d %x %d %d %d %d disabled %x aeion %x\n", chosen, p.m_was_refused, bits(p.m_refused_for), p.m_button_is_down, bits(p.m_button_seconds), p.m_aims, p.m_is_allowed,
                    p.m_can_be_used, p.m_began_to_aim, bits(p.m_disabled_for), bits(aeion->m_amount));
        for (const auto& each : p.m_abilities) std::printf("ability %d %d %x\n", int(each->state()), each->m_is_on, bits(each->m_seconds));
        const auto& pulse = static_cast<const CAbilityScanningPulse&>(*p.m_abilities[0]);
        std::printf("pulse %x %x %x\n", bits(pulse.m_left), bits(pulse.m_shows_for), bits(pulse.m_screams_in));
        say_tanks();
        std::printf("seen"), hers->say(), its_own->say(), std::printf(" %d %d heard", !holds->m_ability_before.empty(), !rolls->m_ability_before.empty());
        for (const CInputComponent* const each : {input, ball_input}) std::printf(" %d", int(std::ranges::count(each->m_hearers, &part->m_hears)));
        std::puts("");
        if (what == "script") std::printf("answer %d %d\n", answer >= 0, std::max(answer, 0));
        std::istringstream asked(std::exchange(sounds_asked, {}));
        for (std::string its; std::getline(asked, its);)
            if (its.find("scream") != std::string::npos || its.find("no_energy") != std::string::npos || its.find("autoad_deactiv_cannot") != std::string::npos) std::puts(its.c_str());
        std::fputs(scripts_called.c_str(), stdout), scripts_called.clear();
        say_panels();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
