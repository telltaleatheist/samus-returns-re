// The Lightning Armor on the requests of tests/world/lightning_armor.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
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
#include "effects_noted.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/ability_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/blocking_plant_ai.h"
#include "game/world/callbacks_component.h"
#include "game/world/enemy_life.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/projectile_movement.h"
#include "game/world/special_energy_component.h"
#include "game/world/swarm_controller.h"
#include "game/world/fleech_swarm.h"
#include "game/world/trigger_component.h"
#include "game/world/tsumuri_ai.h"
#include "game/world/tsumuri_trail.h"
#include "game/world/wallfire_ai.h"
#include "tanks_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

enum How : uint32_t { kAnimated = 1, kElectrified = 2, kDead = 4, kIsTrigger = 8, kIsWeapon = 16, kIsDrool = 32, kNoAi = 64, kHasAttacks = 128, kIsSwarm = 256 };

struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& asked) override {
        std::printf("sound %s %x %x %x %x %x %d\n", asked.sound.c_str(), bits(asked.volume), bits(asked.nearest), bits(asked.farthest), bits(asked.pitch), bits(asked.fade_in), asked.loops);
        return 0;
    }
    void stop(const StringId& sound, float fade_out, float) override { std::printf("ends %s %x\n", sound.c_str(), bits(fade_out)); }
    void stop_later(uint32_t, float, float) override {}
};

// What is done to one who hits: that it is asked for.
struct Mind : CBlockingPlantAIComponent {            // as good as any
    int number = 0;
    void armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) override { say("pushes", by, seconds, damage, touch); }
    void armor_throws(CEntity& by) override { std::printf("throws %d %d\n", number, &by == game_entities().m_player.get()); }
    void shocked(CEntity& by, float seconds, float damage, const Touch& touch) override { say("shocks", by, seconds, damage, touch); }
    void say(const char* what, CEntity& by, float seconds, float damage, const Touch& touch) const {
        const Contact& at = touch.m_contact;
        std::printf("%s %d %d %x %x %d %x", what, number, &by == game_entities().m_player.get(), bits(seconds), bits(damage), touch.m_collider.get() != nullptr, touch.m_edge);
        for (const Vector3& each : {at.m_at, at.m_toward, at.m_normal}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
        std::printf(" %x %x\n", bits(at.m_share), uint32_t(at.m_says));
    }
};
const Hit* hit_now = nullptr;
struct Leader : CSwarmControllerComponent {
    void meets_armor(CEntity& her, const Hit& hit) override { std::printf("swarm %d %d %d\n", number, &her == game_entities().m_player.get(), &hit == hit_now); }
    int number = 0;
};
struct Other {                                       // one who hits
    CEntity entity;
    uint32_t how = 0;
    ActionCall::Span tag, says;                      // of the armor, and of its own damage
    CAttackComponent attacks;
    CCharClassAttackComponent attack_settings;
    CAnimationComponent animation;
    CEnemyLifeComponent life;
    CColliderTriggerComponent trigger;
    Mind ai;
    std::unique_ptr<CCharClassAIComponent> settings;
    CProjectileMovement shot;
    CCharClassProjectileMovement shot_settings;
    CTsumuriAcidDroolCollision drool;
    CCharClassComponent leader_settings;
    Leader leader;
};
std::map<const CEntity*, Other*> others;

std::unique_ptr<CCharClassAIComponent> settings_of(const std::string& kind) {
    if (kind == "moheek") return std::make_unique<CCharClassMoheekAIComponent>();
    if (kind == "tsumuri") return std::make_unique<CCharClassTsumuriAIComponent>();
    if (kind == "wallfire") return std::make_unique<CCharClassWallfireFlameAIComponent>();
    return std::make_unique<CCharClassBehaviorTreeAIComponent>();
}

const AbilityKind& kind() {
    static const AbilityKind kKind{StringId("EnergyShield"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD")};
    return kKind;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) {
    const auto its = others.find(&who);
    return its != others.end() && its->second->how & kElectrified && its->second->how & kAnimated && std::string(tag) == "Electrified";
}
const ActionCall::Span* msr::game::action_tag(const CEntity& who, const char* tag) {
    const auto its = others.find(&who);
    if (its == others.end()) return nullptr;
    if (std::string(tag) == "Modify Damage") return its->second->says.arguments ? &its->second->says : nullptr;
    return std::string(tag) == "Lightning Armor Behavior" ? &its->second->tag : nullptr;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity& who, const char* name, uint32_t flags, int32_t frame) {
    return who.way(Way::kAnimation) && std::printf("plays %s bf800000 %x %d\n", name, flags, frame);
}
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = luaL_newstate();                  // without scripts, so nobody hears what is called
    CTunableAbilityEnergyShield& numbers = CTunableAbilityEnergyShield::s_tunable;
    static const char* const kDamages[] = {"", "fDamageAlphaDefault", "fDamageTsumuriAlternativeAcidDrool", "fDamageOfNobody"};
    numbers.melee_alpha_default = 0.375f, numbers.melee_tsumuri_alternative_acid_drool = 1.75f, numbers.alpha_default = 0.5f, numbers.tsumuri_alternative_acid_drool = 3;
    CCharClassComponent ability_settings, aeion_settings;
    ability_settings.name = StringId("ABILITY"), aeion_settings.name = StringId("SPECIALENERGY");
    CEntity* her = nullptr;
    CInventoryComponent* items = nullptr;
    CSpecialEnergyComponent* aeion = nullptr;
    CAbilityComponent* part = nullptr;
    CFleechSwarmEffectsComponent* leeches = nullptr;
    CCharClassComponent of_leeches;
    of_leeches.name = StringId("FLEECHSWARMEFFECTS");
    CAbilityEnergyShield* armor = nullptr;
    std::vector<Other*> met;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, answer = "-";
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {                         // the ones before stay, as nothing here takes them apart
            float* const all[] = {&numbers.varia_suit_consumption_factor, &numbers.gravity_suit_consumption_factor, &numbers.not_enough_energy_damage_factor, &numbers.damage_on_electrified_push,
                                  &numbers.damage_on_electrified_overlap, &numbers.electrified_overlap_consumption, &numbers.default_impact_consumption, &numbers.brambles_impact_consumption,
                                  &numbers.fleech_swarm_impact_consumption, &numbers.absorbing_impact_consumption, &numbers.inside_queen_impact_consumption,
                                  &numbers.tsumuri_acid_drool_impact_consumption, &numbers.tsumuri_alternative_acid_drool_impact_consumption};
            for (float* const each : all) *each = real();
            met.clear(), others.clear();
            her = new CEntity;
            her->name = StringId("samus"), her->on = true, her->waits_for_group = false, her->drift_factor = 1;
            items = new CInventoryComponent, aeion = new CSpecialEnergyComponent, part = new CAbilityComponent, leeches = new CFleechSwarmEffectsComponent;
            leeches->settings = &of_leeches;
            auto* const life = new CEnemyLifeComponent;
            auto* const sounds = new Sounds;
            for (CComponent* const each : std::initializer_list<CComponent*>{items, aeion, part, leeches, life, sounds}) each->entity = her;
            for (CComponent* const each : std::initializer_list<CComponent*>{items, aeion, part, leeches}) her->parts.append(each);
            her->ways[size_t(Way::kInventory)] = items, her->ways[size_t(Way::kLife)] = life, her->ways[size_t(Way::kAudio)] = sounds;
            aeion->settings = &aeion_settings, part->settings = &ability_settings;
            aeion->m_most = aeion->m_amount = 1000;
            game_entities().m_player = EntityHandle(her);
            take_tanks(0, 0, 0, 0, 0);
            g_game->m_scenario_is_loading = false, g_game->m13CC = true, g_game->m_game_time = 0;
            items->set(kind().m_item, 1);
            part->m_abilities.push_back(std::make_unique<CAbilityEnergyShield>(kind()));
            armor = static_cast<CAbilityEnergyShield*>(part->m_abilities[0].get());
            armor->begin(*part);
            std::puts("."), std::fflush(stdout);
            continue;
        }
        if (what == "meets") {
            Other& one = *new Other;
            one.how = next(), one.ai.number = int(met.size());
            std::string says, its;
            words >> std::dec >> says >> its >> std::hex;
            const int32_t reaction = int32_t(std::strtol(says.c_str(), nullptr, 16));
            if (reaction >= 0) one.tag.arguments = std::make_unique<NamedValues>(), one.tag.arguments->set(StringId("Reaction"), reaction);
            one.settings = settings_of(its);
            one.settings->m_electrified_reaction = ElectrifiedReaction(next());
            one.shot_settings.m_lightning = CCharClassWeaponMovement::LightningReaction(next());
            const char* const damage = kDamages[next()];
            one.shot_settings.set_damage_name(damage), one.attack_settings.m_damage = String(damage), one.attacks.m_its = &one.attack_settings;
            if (const uint32_t said = next()) one.says.arguments = std::make_unique<NamedValues>(), one.says.arguments->set(StringId("Damage ID"), kDamages[said]);
            for (CComponent* const each : std::initializer_list<CComponent*>{&one.animation, &one.life, &one.trigger, &one.ai, &one.shot, &one.drool, &one.attacks}) each->entity = &one.entity;
            one.ai.take_settings(one.settings.get(), false), one.shot.settings = &one.shot_settings;
            auto& ways = one.entity.ways;
            if (one.how & kAnimated) ways[size_t(Way::kAnimation)] = &one.animation;
            if (!(one.how & kNoAi)) ways[size_t(Way::kAI)] = &one.ai;
            if (one.how & kHasAttacks) ways[size_t(Way::kAttack)] = &one.attacks;
            if (one.how & kIsSwarm) one.leader_settings.name = StringId("CONTROLLER"), one.leader.settings = &one.leader_settings, one.leader.number = int(met.size()), one.entity.parts.append(&one.leader);
            if (one.how & kIsTrigger) ways[size_t(Way::kTrigger)] = &one.trigger;
            if (one.how & kIsWeapon) ways[size_t(Way::kMovement)] = &one.shot;
            if (one.how & kIsDrool) ways[size_t(Way::kCollision)] = &one.drool;
            ways[size_t(Way::kLife)] = &one.life;
            if (one.how & kDead) one.life.m_state = CLifeComponent::State::kDead;
            others[&one.entity] = &one, met.push_back(&one);
        } else if (what == "time") {
            g_game->m_game_time = real();
        } else if (what == "leeches") {
            leeches->m_state = CFleechSwarmEffectsComponent::State(next());
        } else if (what == "aeion") {
            aeion->set_amount(real());
        } else if (what == "tanks") {
            const uint32_t those = next();
            const float life = real(), energy = real(), missiles = real(), supers = real();
            take_tanks(those, life, energy, missiles, supers);
        } else if (what == "suits") {
            const float varia = float(next());
            items->set(StringId("ITEM_VARIA_SUIT"), varia), items->set(StringId("ITEM_GRAVITY_SUIT"), float(next()));
        } else if (what == "on") {
            armor->turn_on();
        } else if (what == "off") {
            armor->turn_off(next());
        } else if (what == "usable") {
            part->m_can_be_used = next(), armor->settle();
        } else if (what == "step") {
            armor->step(real());
        } else if (what == "costs") {
            part->m_electric_costs = next();
        } else if (what == "blow") {
            armor->struck(met[next()]->entity);
        } else if (what == "counters") {
            const CEntity& who = met[next()]->entity;
            const bool came = next();
            Hit hit;
            hit.m_damage_name = StringId(kDamages[next()]);
            armor->countered(who, came ? &hit : nullptr);
        } else if (what == "reacted") {
            answer = armor_had_reaction() ? "1" : "0";
        } else if (what == "hit" || what == "again" || what == "gives") {
            static const char* const kColliders[] = {"", "Body", "electrify", "Flame", "ShortFlame"};
            Hit hit;
            Collider by;
            hit.m_damage = real(), hit_now = &hit;
            const uint32_t who = next(), flags = next();
            hit.m_by = who ? &met[who - 1]->entity : nullptr;
            hit.m_always_reacts = flags & 1, hit.m_whatever = flags & 2, hit.m_without_reaction = flags & 4;
            hit.m_contact.m_says = next();
            const uint32_t collider = next();
            hit.m_kinds = next(), hit.m_damage_name = StringId(kDamages[next()]);
            for (Vector3* const each : {&hit.m_contact.m_at, &hit.m_contact.m_normal}) each->x = real(), each->y = real(), each->z = real();
            for (auto& row : {0, 1, 2}) by.m_place.rows[row][3] = real();
            if (collider) by.m_name = StringId(kColliders[collider]), hit.m_by_collider = &by;
            const int came = what == "hit" ? int(armor->keep_off(hit)) : what == "again" ? armor->was_just_hit_by(hit) : armor_gives_back(*her, hit);
            char text[80];
            std::snprintf(text, sizeof text, "%d %x %d %d", came, bits(hit.m_damage), hit.m_always_reacts, hit.m_without_reaction);
            answer = text;
        }
        say_effects();
        say_tanks();
        size_t number = 0;
        for (size_t i = 0; i < met.size(); ++i)
            if (armor->m_hit_by.get() == &met[i]->entity) number = i + 1;
        const CAbilityEnergyShield& a = *armor;
        std::printf("answer %s\narmor %u %d %x %d %x %x %x by %zu %x %x %d %d aeion %x\n.\n", answer.c_str(), a.state(), a.m_is_on, bits(a.m_seconds), a.m_hit_without_reaction, bits(a.m_flash_left),
                    a.m_flash_steps, bits(a.m_effect_left), number, bits(a.m_hit_at), bits(a.m_reaction_at), a.m_is_seen, a.m_crackle != 0, bits(aeion->m_amount));
        std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
