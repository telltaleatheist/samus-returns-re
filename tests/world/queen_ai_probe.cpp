// What hurts the Metroid Queen, her staggers and her stages, on the requests of tests/world/queen_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
};

const char* const kTags[] = {"Stagger", "Can Be Staggered", "Stunned", "Can Be Staggered By Spider Impulse", "Queen Ignore Mouth Damage", "Queen Roar Attack", "Queen Ignore Plasma Arc Damage", "Ignore Air Movement"};
const char* const kKinds[] = {"mouth", "mouthup", "mouthdown", "head", "core", "plasmaarc", "", "body"};
uint32_t tags = 0;
bool starts = false, quiet = false;               // quiet: her state is only set

struct Settings : CCharClassQueenAIComponent {
    using CCharClassQueenAIComponent::m_presets;
};
struct Queen : CQueenAIComponent {
    using CQueenAIComponent::life_gone;
    using CQueenAIComponent::preset_changed;
};
struct HerLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        const bool turns = hit.m_turns_to && hit.m_turns_to->x == 0 && hit.m_turns_to->y == -std::numbers::pi_v<float> / 2 && hit.m_turns_to->z == 0;
        std::printf("hurts %x %x '%s' turns %d\n", hit.m_kinds, bits(hit.m_damage), hit.m_damage_name.c_str(), turns);
        return HitResult::kNoHarm;
    }
};
struct Armor : CAbilityEnergyShield {
    using CAbilityEnergyShield::CAbilityEnergyShield;
    void is(State state) {                           // nothing is shown and no script hears of it
        m_states.add({state, nullptr, nullptr, nullptr});
        ask(state);
    }
};

const AbilityKind& kind() {
    static const AbilityKind kKind{StringId("EnergyShield"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD")};
    return kKind;
}

bool plays(const char* name, uint32_t flags, float seconds) { return quiet || (std::printf("plays %s %x %x\n", name, flags, bits(seconds)), starts); }

}  // namespace

bool msr::game::action_has(const CEntity&, const char* tag) {
    for (size_t i = 0; i < std::size(kTags); ++i)
        if (std::string(tag) == kTags[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return plays(name, flags, -1); }
bool msr::game::start_action(const CEntity&, const ActionAsked& asked) { return plays(asked.name.c_str(), 0, asked.seconds); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    CEntity &entity = *new CEntity, &samus = *new CEntity;
    entity.on = samus.on = true, entity.waits_for_group = samus.waits_for_group = false;
    auto& tunable = CTunableCharClassQueenAIComponent::s_tunable;
    Settings& settings = *new Settings;
    Queen& ai = *new Queen;
    ai.take_settings(&settings, false);
    ai.m_fights = true, ai.m_placeholder = false;
    settings.m_gets_angry = true;
    settings.m_missile_sound_chance = 0;
    tunable.stage_2_life_share = 0.85f, tunable.stage_3_life_share = 0.5f;
    settings.m_presets = 0;
    settings.add_presets();
    for (CAttack* const each : ai.m_attacks) each->m_entity = &entity;
    settings.add_attacks();
    auto& life = *new CEnemyLifeComponent;
    auto& hers = *new HerLife;
    auto& ball = *new CMorphBallMovement;
    auto& moves = *new CSamusMovement;
    auto& input = *new CInputComponent;
    auto& colliders = *new CCollisionComponent;
    auto& attack = *new CQueenAttackComponent;
    auto& abilities = *new CAbilityComponent;
    auto& says = *new CCharClassAbilityComponent;
    says.name = StringId("ABILITY");
    abilities.settings = &says;
    abilities.m_abilities.push_back(std::make_unique<Armor>(kind()));
    Armor& armor = static_cast<Armor&>(*abilities.m_abilities[0]);
    for (CComponent* const each : std::initializer_list<CComponent*>{&ai, &life, &colliders, &attack}) each->entity = &entity;
    for (CComponent* const each : std::initializer_list<CComponent*>{&hers, &ball, &moves, &input, &abilities}) each->entity = &samus;
    entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kLife)] = entity.ways[size_t(Way::kEnemyLife)] = &life, entity.ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    samus.ways[size_t(Way::kLife)] = &hers, samus.ways[size_t(Way::kInput)] = &input;
    hers.m_most = 99, hers.set_life(99, false);
    CQueenCombo& combo = *new CQueenCombo;
    CQueenComboAttack& at_play = *new CQueenComboAttack;
    Collider& collider = colliders.add(StringId("part"), StringId("head"), 0, "SPHERE");
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "numbers") {
            for (float* const each : {&tunable.ice_beam, &tunable.charged_ice_beam, &tunable.missile, &tunable.super_missile, &tunable.boost, &tunable.boost_phase, &tunable.bomb, &tunable.power_bomb, &tunable.stagger_ice_beam,
                                      &tunable.stagger_charged_ice_beam, &tunable.stagger_missile, &tunable.stagger_super_missile, &tunable.stagger_boost, &tunable.stagger_boost_phase, &tunable.stunned_ice_beam,
                                      &tunable.stunned_charged_ice_beam, &tunable.stunned_missile, &tunable.stunned_super_missile, &tunable.stunned_boost, &tunable.stunned_boost_phase, &tunable.final_stagger_life})
                *each = words.real();
            tunable.final_stagger_max_bites = int32_t(words.next()), tunable.life_feedback_by_stages = words.next();
            settings.m_time_to_fail = words.real(), settings.m_life_stagger_value = words.real(), settings.m_life_stagger_factor = words.real();
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "stands") {
            Vector3 at, place, there;
            for (Vector3* const each : {&at, &place, &there}) each->x = words.real(), each->y = words.real(), each->z = words.real();
            entity.place.put_at(at), samus.place.put_at(there), ai.m_place = place;
            entity.was_placed = false;
            ai.m_has_place = words.next(), ai.m_ahead = int32_t(words.next()), ai.m_staggered_last = words.next(), ai.m_bites = int32_t(words.next()), ai.m_fails_for = words.real();
            ai.m_angry_at = int32_t(words.next()), quiet = true, ai.m_states.ask(ai, words.next()), quiet = false;
            at_play.m_abort_when_hit = words.next();
            ai.m_combos.m_combo = &combo, ai.m_combos.m_attack = &at_play, ai.m_combos.m_last = nullptr;
            ai.m_combos.m_aborts = ai.m_combos.m_samus_was_hit = false, ai.m_combos.m_since_hit = words.real();
            ai.m1A4 = 1;
            ai.m_preset = int32_t(words.next());
            life.m_most = words.real(), life.set_life(words.real(), false);
            life.m_is_being_hit = words.next(), tags = words.next(), starts = words.next();
            const uint32_t who = words.next();
            game_entities().m_player = who & 1 ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kMorphBallMovement)] = who & 2 ? &ball : nullptr;
            samus.ways[size_t(Way::kSamusMovement)] = who & 4 ? &moves : nullptr;
        } else if (what == "met" || what == "hurt") {
            Hit hit;
            hit.m_kinds = words.next(), hit.m_damage = words.real();
            hit.m_touched = words.next() ? &collider : nullptr;
            entity.ways[size_t(Way::kCollision)] = words.next() ? &colliders : nullptr;
            colliders.m_rows.front().m_kind = StringId(kKinds[words.next()]);
            g_time_speed = words.real();
            if (what == "hurt") {
                const int32_t angry = std::exchange(ai.m_angry_at, -1);   // her parent's part of this isn't asked
                ai.was_hurt(hit);
                ai.m_angry_at = angry;
            } else {
                const HitResult answer = ai.met_hit(hit);
                std::printf("met %d %x\n", int(answer), bits(hit.m_damage));
            }
        } else if (what == "changes") {
            ai.preset_changed();
        } else if (what == "tells") {
            ai.happened(int16_t(words.next()), nullptr);
        } else if (what == "countered") {
            ai.countered(samus);
        } else if (what == "gone") {
            std::printf("gone %x\n", bits(ai.life_gone()));
        } else if (what == "took" || what == "arc" || what == "touches" || what == "strikes") {
            const float much = words.real();
            colliders.m_rows.front().m_kind = StringId(kKinds[words.next()]);
            entity.ways[size_t(Way::kCollision)] = words.next() ? &colliders : nullptr;
            const uint32_t wears = words.next();
            samus.parts.clear();
            if (wears) samus.parts.append(&abilities), armor.is(wears == 2 ? CAbility::kActive : CAbility::kReady);
            hers.m_cannot_be_hurt = words.next();
            input.m_ignored.to_right = words.next(), input.m_ignored.to_left = words.next();
            Hit hit;
            hit.m_kinds = words.next(), hit.m_damage = much, hit.m_by_collider = &collider;
            Touch touch;
            touch.m_collider = Handle<Collider>(&collider);
            const EntityHandle player = std::exchange(game_entities().m_player, EntityHandle(&samus));   // the armor is the player's
            if (what == "took") ai.took_life(much, samus, hit);
            else if (what == "arc") ai.arc_took_life(much, samus);
            else if (what == "touches") std::printf("throws %d\n", attack.throws_back(samus, touch));
            else attack.hurt(samus, hit, &collider);
            game_entities().m_player = player;
        } else if (what == "roars") {
            at_play.m_seconds = words.real();
            if (!words.next()) ai.m_combos.m_attack = nullptr;
            ai.m_combos.m_since_hit = words.real();
            ai.m_roar.m_seconds = words.real();
            ai.m_roar.step(words.real());
            std::printf("roared %x\n", bits(ai.m_roar.m_seconds));
        }
        const Vector3 is = entity.place.place();
        const QueenCombos& all = ai.m_combos;
        std::printf("is %x %x %x %d ahead %d last %d %d fails %x angry %d state %d combo %d%d%d %d %d %x %x\n.\n", bits(is.x), bits(is.y), bits(is.z), entity.was_placed, ai.m_ahead, ai.m_staggered_last, ai.m_bites, bits(ai.m_fails_for),
                    ai.m_angry_at, int(ai.m_states.soon()), all.m_combo != nullptr, all.m_attack != nullptr, all.m_last != nullptr, all.m_aborts, all.m_samus_was_hit, bits(all.m_since_hit), bits(ai.m1A4));
        std::fflush(stdout);
    }
}
