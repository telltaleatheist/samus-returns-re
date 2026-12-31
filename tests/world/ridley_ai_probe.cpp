// What hurts Ridley, how he looks as he loses his life and how he flies after Samus, on the requests of tests/world/ridley_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/ridley_behaviors.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/reflection/class_table.h"
#include "game/resource/model_file.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/model_component.h"
#include "game/world/ridley_ai.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
};

const char* const kTags[] = {"Flying", "Landing", "Turn", "Attack", "Ridley Lock To Ground", "Ridley Allow Flying Chase Back", "Ignore Color Change", "Ridley Tail Attack"};
const char* const kKinds[] = {"head", "chest", "firesweephead", "tail"};
const char* const kMaterials[] = {"MP_CharacterMtl00_01", "MP_CharacterMtl00_02", "MP_CharacterMtl00_03", "MP_RidleyMtl00_01"};
uint32_t tags = 0;
uint32_t next_random[2];                             // what comes next of random numbers

struct Settings : CCharClassRidleyAIComponent {
    using CCharClassRidleyAIComponent::m_presets;
};
struct Ridley : CRidleyAIComponent {
    using CRidleyAIComponent::ignored_changed;
    using CRidleyAIComponent::show_loss;
    using CRidleyAIComponent::step_looks;
};
struct HerLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        std::printf("hurts %x %x turns ", hit.m_kinds, bits(hit.m_damage));
        if (const auto& to = hit.m_turns_to) std::printf("%x %x %x\n", bits(to->x), bits(to->y), bits(to->z));
        else std::puts("-");
        return HitResult::kNoHarm;
    }
};
struct Chase : CRidleyFlyingChaseTargetAction {
    using CRidleyFlyingChaseTargetAction::goes_on;
};

}  // namespace

int32_t msr::crt::random() { return int32_t(std::exchange(next_random[0], next_random[1])); }
void msr::crt::seed_random(uint32_t) {}
bool msr::game::action_has(const CEntity&, const char* tag) {
    for (size_t i = 0; i < std::size(kTags); ++i)
        if (std::string(tag) == kTags[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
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
    auto& tunable = CTunableCharClassRidleyAIComponent::s_tunable;
    Settings& settings = *new Settings;
    settings.m_presets = 3, settings.m_hurt_sound_1 = StringId("cry1"), settings.m_hurt_sound_2 = StringId("cry2");
    Ridley& ai = *new Ridley;
    ai.take_settings(&settings, false);
    ai.m_fights = true, ai.m_placeholder = false;
    auto& life = *new CEnemyLifeComponent;
    auto& life_settings = *new CCharClassEnemyLifeComponent;
    life.settings = &life_settings;
    auto& moves = *new CEnemyMovement;
    auto& moves_settings = *new CCharClassEnemyMovement;
    moves.take_settings(&moves_settings, false);
    auto& navigation = *new CAINavigationComponent;
    auto& colliders = *new CCollisionComponent;
    auto& attack = *new CRidleyAttackComponent;
    auto& updater = *new CModelUpdaterComponent;
    auto& hers = *new HerLife;
    auto& grab = *new CGrabComponent;
    for (CComponent* const each : std::initializer_list<CComponent*>{&ai, &life, &moves, &navigation, &colliders, &attack, &updater}) each->entity = &entity;
    for (CComponent* const each : std::initializer_list<CComponent*>{&hers, &grab}) each->entity = &samus;
    navigation.pre_begin_play();
    for (const Way each : {Way::kLife, Way::kEnemyLife}) entity.ways[size_t(each)] = &life;
    for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &moves;
    entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kAINavigation)] = &navigation, entity.ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    entity.ways[size_t(Way::kAudio)] = new SoundsNoted, entity.ways[size_t(Way::kModelUpdater)] = &updater;
    samus.ways[size_t(Way::kLife)] = &hers;
    hers.m_most = 99, hers.set_life(99, false);
    Collider &collider = colliders.add(StringId("part"), StringId("head"), 0, "SPHERE"), &usual = *new Collider, &flying = *new Collider;
    ai.m_usual = &usual, ai.m_flying = &flying;
    HeldModel& held = *new HeldModel;
    ModelObject& object = *new ModelObject;
    std::vector<resource::ModelMaterial> materials(std::size(kMaterials));
    object.m_materials.reserve(materials.size());
    for (resource::ModelMaterial& each : materials) object.m_materials.emplace_back().m_from = &each, object.m_materials.back().take_file_colors();
    DrawnModel& drawn = *held.m_object.m_item;
    drawn.m_drawn = &object, updater.m_held = &held;
    Chase& chase = *new Chase;
    chase.m_entity = &entity;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto orders = [&](bool all) {
            const NavigationOrder& its = navigation.mode()->m_order;
            const auto* const stands = dynamic_cast<const StandingMode*>(navigation.mode());
            const Vector3 look = its.look.value_or(Vector3{}), at = stands->m_to_stand.place.value_or(Vector3{});
            std::printf("stands %d looks %x %x %x much %x at %x %x %x\n", all, bits(look.x), bits(look.y), bits(look.z), bits(stands->m_to_stand.how_much.value_or(-7.0f)), bits(at.x), bits(at.y), bits(at.z));
        };
        if (what == "numbers") {
            for (float* const each : {&tunable.plasma_beam, &tunable.plasma_beam_charge, &tunable.plasma_beam_boost, &tunable.plasma_beam_boost_phase, &tunable.ice_beam, &tunable.charged_ice_beam, &tunable.missile, &tunable.super_missile,
                                      &tunable.bomb, &tunable.power_bomb, &tunable.spider_impulse, &tunable.grab_plasma_beam, &tunable.grab_plasma_beam_charge, &tunable.grab_plasma_beam_boost, &tunable.grab_plasma_beam_boost_phase,
                                      &tunable.grab_ice_beam, &tunable.grab_charged_ice_beam, &tunable.grab_missile, &tunable.grab_super_missile, &tunable.grab_bomb, &tunable.grab_power_bomb, &tunable.grab_spider_impulse,
                                      &settings.m_least_chase, &settings.m_most_chase, &settings.m_least_flying, &settings.m_most_flying, &settings.m_least_flying_high, &settings.m_most_flying_high, &settings.m_high_from,
                                      &settings.m_flies_at, &settings.m_stage_2_from, &settings.m_stage_3_from, &settings.m_least_between_sounds, &settings.m_most_between_sounds, &life_settings.m_flash_for})
                *each = words.real();
            std::puts("."), std::fflush(stdout);
            continue;
        }
        if (what == "stands") {
            entity.place.put_at(words.three()), entity.place.take_angles({0, words.real(), 0}), samus.place.put_at(words.three());
            ai.m_room.least.y = words.real(), tags = words.next(), entity.mCC = words.three(), entity.mD8 = words.real();
            entity.was_turned = false;
            game_entities().m_player = words.next() ? EntityHandle(&samus) : EntityHandle();
            life.m_most = words.real(), life.m_life = words.real(), life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            ai.m_preset = int32_t(words.next()), ai.m_shown_loss = words.real(), ai.m_speed_factor = 1;
            ai.m_cries_again_in = words.real(), ai.m_flashes_for = words.real(), ai.m_flashed_for = words.real();
            moves.use_collider(words.next() ? &usual : &flying);
            moves.state = CEnemyMovement::State(words.next());
            const uint32_t there = words.next();
            for (float (*const each)[4] : {ai.m_unhurt, ai.m_colors})
                for (int i = 0; i < 8; ++i) each[i / 4][i % 4] = words.real();
            drawn.m_change_count = 0;
            for (uint32_t i = 0; i < materials.size(); ++i) {
                materials[i].name = there >> i & 1 ? kMaterials[i] : "another";
                for (const uint32_t which : {0u, 2u}) {
                    float mix[4];
                    for (float& each : mix) each = words.real();
                    object.set_mix_color(i, which, mix);
                }
            }
            std::puts("."), std::fflush(stdout);
            continue;
        }
        if (what == "met") {
            Hit hit;
            hit.m_kinds = words.next(), hit.m_damage = words.real(), hit.m_touched = words.next() ? &collider : nullptr;
            entity.ways[size_t(Way::kCollision)] = words.next() ? &colliders : nullptr;
            colliders.m_rows.front().m_kind = StringId(kKinds[words.next()]);
            grab.m_holder = words.next() ? EntityHandle(&samus) : EntityHandle();
            entity.ways[size_t(Way::kGrab)] = &grab;
            g_time_speed = words.real();
            const HitResult answer = ai.met_hit(hit);
            std::printf("met %d %x\n", int(answer), bits(hit.m_damage));
        } else if (what == "cries") {
            for (uint32_t& each : next_random) each = words.next();
            ai.was_hurt(Hit{});
            say_sounds();
        } else if (what == "shows") {
            ai.show_loss(words.next());
        } else if (what == "flashes") {
            ai.flashes(words.real());
        } else if (what == "steps") {
            ai.step_looks(words.real());
        } else if (what == "tells") {
            ai.happened(int16_t(words.next()), nullptr);
        } else if (what == "colors") {
            ai.color_as_own(entity);
        } else if (what == "ignores") {
            ai.m_ignored = words.next();
            ai.ignored_changed();
            if (!ai.m_ignored) orders(true);
        } else if (what == "strikes") {
            grab.m_state = CGrabComponent::State(words.next());
            const uint32_t asked = words.next();
            grab.m_asked = asked ? EntityHandle(asked == 1 ? &entity : &samus) : EntityHandle();
            grab.m_holder = words.next() ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kGrab)] = words.next() ? &grab : nullptr;
            entity.ways[size_t(Way::kCollision)] = &colliders;
            Hit hit;
            hit.m_kinds = words.next(), hit.m_damage = words.real();
            const HitResult answer = attack.hurt(samus, hit, &collider);
            std::printf("answers %d\n", answer == HitResult::kCannotBeHurt ? 7 : 0);
        } else if (what == "asks") {
            float least = 0, most = 0;
            settings.chase_distances(entity, &least, &most);
            const uint32_t which = words.next();
            CComponent*& part = entity.ways[size_t(Way::kAIAttack)];
            attack.m_attack = which == 0 ? nullptr : which == 1 ? static_cast<CAttack*>(&ai.m_fire_sweep) : &ai.m_swipe;
            CComponent* const was = std::exchange(part, &attack);
            const Bounds3 box = settings.fight_box(entity);
            part = was, attack.m_attack = nullptr;
            std::printf("distances %x %x\nturns by %s\n", bits(least), bits(most), settings.turn_action(entity).c_str());
            std::printf("box %x %x %x %x %x %x\nby its speed %d\n", bits(box.least.x), bits(box.least.y), bits(box.least.z), bits(box.most.x), bits(box.most.y), bits(box.most.z), ai.goes_by_motion_speed());
        } else if (what == "chases") {
            chase.m_how_much = words.real(), chase.m_look = words.three(), chase.m_goal = words.three();
            chase.m_does = CChaseTargetAction::Does(words.next()), moves.shows = uint8_t(words.next());
            if (game_entities().m_player.get()) chase.goes_on(ai, samus.place.place(), navigation, moves), orders(false);
            std::printf("node %x %x %x %x %x %x %x\n", bits(chase.m_how_much), bits(chase.m_look.x), bits(chase.m_look.y), bits(chase.m_look.z), bits(chase.m_goal.x), bits(chase.m_goal.y), bits(chase.m_goal.z));
        } else if (what == "ends") {
            ai.m_speed_factor = words.real();
            chase.ends(BehaviorStatus::kSuccess);
        }
        for (uint32_t i = 0; i < materials.size(); ++i)
            for (const MixChange& each : std::span(drawn.m_changes, drawn.m_change_count))
                if (each.m_material == i) std::printf("change %s %d %x %x %x %x %x\n", kMaterials[i], each.m_which, bits(each.m_to[0]), bits(each.m_to[1]), bits(each.m_to[2]), bits(each.m_to[3]), bits(each.m_seconds));
        drawn.m_change_count = 0;
        std::printf("is %x %d loss %x colors", bits(entity.place.angles().y), entity.was_turned, bits(ai.m_shown_loss));
        for (const auto& each : ai.m_colors) std::printf(" %x %x %x %x", bits(each[0]), bits(each[1]), bits(each[2]), bits(each[3]));
        std::printf(" times %x %x %x speed %x mix", bits(ai.m_cries_again_in), bits(ai.m_flashes_for), bits(ai.m_flashed_for), bits(ai.m_speed_factor));
        for (uint32_t i = 0; i < materials.size(); ++i)
            for (const uint32_t which : {0u, 2u})
                if (materials[i].name == kMaterials[i])
                    for (int k = 0; k < 4; ++k) std::printf(" %x", bits(object.m_materials[i].m_mix[which][k]));
        std::puts("\n.");
        std::fflush(stdout);
    }
}
