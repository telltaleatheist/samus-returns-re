// The wallfires and the shield of the black ones, on the requests of tests/world/wallfires.py, which has the original's side. stdin: a command to a line; stdout: what
// came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/behavior/wallfire_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/resource/model_file.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_shield.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/callbacks_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/wallfire_ai.h"

using namespace msr;
using namespace msr::game;

// A player of sounds with one that is heard or not, without a file.
struct msr::sound::SoundPlayerLook {
    static void hears(SoundPlayer& in, size_t which, SoundId id, bool yes) {
        SoundPlayer::Handle& handle = in.m_handles[which];
        handle.used = yes, handle.sound = &in.m_pool[which], handle.id = id;
        in.m_pool[which].used = yes, in.m_pool[which].volume = -1;
    }
};

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::string plays;                                   // the action
sound::SoundPlayer* player = nullptr;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};

struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& a) override {
        std::printf("sound %s %x %x %x %x %x %d %d\n", a.sound.c_str(), bits(a.volume), bits(a.nearest), bits(a.farthest), bits(a.pitch), bits(a.fade_in), a.loops, a.stops_with_action);
        const bool breaks = a.sound == StringId("actors/samus/wb_heatbreak.wav");
        sound::SoundPlayerLook::hears(*player, breaks, 7 + breaks, true);
        return 7 + breaks;
    }
    void stop(const StringId&, float, float) override { std::puts("stops"); }
    void stop_later(uint32_t which, float fade_out, float seconds) override {
        std::printf("stops %x %x\n", bits(fade_out), bits(seconds));
        sound::SoundPlayerLook::hears(*player, which == 8, 0, false);
    }
};

struct Fire : EffectInPass {
    explicit Fire(const char* its) : name(its) {}
    void set_on(bool on) override { std::printf("effect %s %d\n", name, on); }
    const char* name;
};

struct Creature {
    std::unique_ptr<CCharClassWallfireFlameAIComponent> settings;
    std::unique_ptr<CWallfireFlameAIComponent> ai;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return plays == name; }
bool msr::game::action_goes_on(const CEntity&, const StringId& name) { return plays == name.c_str(); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    audio::Mixer mixer;
    sound::SoundPlayer heard(mixer);
    player = g_sounds = &heard;
    CEntity entity, hers;
    Sounds sounds;
    CSideEnemyMovement moves;
    CFrozenComponent frozen;
    CEnemyLifeComponent life;
    CEnemyShieldComponent shield;
    CWallfireFlameAttackComponent part;
    Creature now;
    for (CComponent* const each : {static_cast<CComponent*>(&sounds), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&frozen), static_cast<CComponent*>(&life),
                                   static_cast<CComponent*>(&shield), static_cast<CComponent*>(&part)})
        each->entity = &entity;

    CFXComponent effects;
    effects.entity = &entity;
    for (const char* const each : {"flamethrower", "shortflamethrower"})
        effects.m_kept.push_back({.m_effect = new HeldEffect(std::make_unique<Fire>(each), HeldEffect::kOfParticles), .m_name = StringId(each)});

    CCollisionComponent colliders;                   // the fire's, long and short, and its body's
    colliders.entity = &entity;
    for (const char* const each : {"Flame", "ShortFlame", "body"}) {
        ColliderRow& row = colliders.m_rows.emplace_back();
        row.m_name = StringId(each), row.m_goes_along = false;
        row.m_collider = std::make_unique<Collider>();
        row.m_collider->m_name = row.m_name;
    }

    std::vector<resource::ModelMaterial> materials(1);
    ModelObject looks;
    looks.m_materials.emplace_back().m_from = materials.data();
    HeldModel held;
    held.m_object.m_item->m_drawn = &looks;
    CModelUpdaterComponent model;
    model.entity = &entity, model.m_held = &held;

    CAnimationComponent animation;
    ActionGroup group(StringId("Default"));
    group.sets.add(StringId("FullBody"), nullptr);
    auto* const set_at = group.sets.find(StringId("FullBody"));
    CTunableEnemyShield& all = CTunableEnemyShield::s_tunable;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        CWallfireFlameAttack* const flame = now.ai ? &now.ai->m_flame : nullptr;
        const auto say_flame = [&] {
            const Collider* const fire = flame->m_fire;
            std::printf("phase %d %x %x %x '%s' %s %d\n", int(flame->m_phase), bits(flame->m_prepares_for), bits(flame->m_lasts), bits(flame->m_burns_after), flame->m_flame.c_str(),
                        fire ? fire->m_name.c_str() : "-", fire && fire->m8A);
        };
        if (what == "new") {
            const bool is_black = words.next();
            entity.ways = {};
            if (is_black) now = {std::make_unique<CCharClassWallfireFlameBlackAIComponent>(), std::make_unique<CWallfireFlameBlackAIComponent>()};
            else now = {std::make_unique<CCharClassWallfireFlameAIComponent>(), std::make_unique<CWallfireFlameAIComponent>()};
            now.settings->set_defaults();
            now.settings->m_lasts = words.real(), now.settings->m_burns_after = words.real(), now.settings->m_short = words.real();
            now.settings->m_bump_effect = StringId(words.text().c_str());
            now.settings->add_attacks();
            now.ai->take_settings(now.settings.get(), false);
            now.ai->entity = &entity;
            now.ai->m_flame.m_entity = &entity;
            now.ai->m_flame.m_flame = StringId("");
            const CCharClassWallfireFlameAttack& its = now.settings->m_flame;
            std::printf("'%s' '%s' %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            std::printf("numbers");
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance, its.m_prepares_for, its.m_lasts, its.m_burns_after})
                std::printf(" %x", bits(each));
            std::printf("\npreset");
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium,
                                     preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d\n", its.m_presets.size(), now.ai->m_attacks.size(), now.ai->m_attacks.begin()[0] == flame || now.ai->m_attacks.begin()[0] == &now.ai->m_flame,
                        now.ai->m_flame.m_its == &its, now.ai->m_flame.m_its_flame == &its);
        } else if (what == "around") {
            const uint32_t how = words.next();
            plays = words.text();
            entity.ways = {};
            entity.place.put_at(words.vector()), entity.place.take_angles(words.vector()), entity.drift_factor = words.real();
            hers.place.put_at(words.vector()), moves.real_speed = words.vector();
            entity.ways[size_t(Way::kAI)] = now.ai.get(), entity.ways[size_t(Way::kAudio)] = &sounds, entity.ways[size_t(Way::kAnimation)] = &animation;
            if (how & 1) entity.ways[size_t(Way::kCollision)] = &colliders;
            if (how & 2) entity.ways[size_t(Way::kFX)] = &effects;
            if (how & 4) entity.ways[size_t(Way::kEnemyMovement)] = &moves;
            entity.sleeps = how & 8, now.ai->m_may_sleep = how & 16, now.ai->m_is_short = how & 32;
            for (ColliderRow& row : colliders.m_rows) row.m_collider->m8A = false;
            game_entities().m_player = EntityHandle(&hers);
        } else if (what == "goes") {
            static std::unique_ptr<LevelShapes> level;
            level = std::make_unique<LevelShapes>();
            g_level_shapes = level.get();
            static std::unique_ptr<Collider> round;
            round = std::make_unique<Collider>();
            auto shape = std::make_unique<CircleShape>();
            round->m_layers = uint16_t(words.next());
            const float x = words.real(), y = words.real();
            shape->m_radius = words.real();
            round->m_shape = std::move(shape), round->m8A = true, round->m_place.rows[0][3] = x, round->m_place.rows[1][3] = y;
            level->m_space.add(*round);
            now.ai->begin_play();
            std::printf("short %d\n", now.ai->m_is_short);
        } else if (what == "begins") {
            flame->begins(), say_flame();
        } else if (what == "event") {
            flame->event_142(), say_flame();
        } else if (what == "step") {
            const float delta = words.real();
            plays = words.text();
            flame->step(delta), say_flame();
        } else if (what == "ends") {
            flame->ends(), say_flame();
        } else if (what == "pause") {
            flame->m_pause = words.real();
            std::printf("pause %x\n", bits(flame->pause_after(entity, 0)));
        } else if (what == "met" || what == "hurts" || what == "bumps") {
            Hit hit;
            hit.m_kinds = words.next();
            const std::string by = words.text(), kind = words.text();
            for (ColliderRow& row : colliders.m_rows)
                if (row.m_name == StringId(by.c_str())) row.m_kind = StringId(kind.c_str()), hit.m_by_collider = row.m_collider.get();
            now.ai->m_values.set(CAIComponent::section(), StringId("bEntityImpacted"), false);
            const uint32_t seed = words.next();
            crt::seed_random(seed);
            if (what == "met") std::printf("answer %d sleeps %d %d\n", int(now.ai->met_hit(hit)), entity.sleeps, now.ai->m_may_sleep);
            else if (what == "hurts") now.ai->has_hurt(hers, hit);
            else now.ai->bumped(hers, hit);
            bool impacted = false;
            now.ai->m_values.get(CAIComponent::section(), StringId("bEntityImpacted"), &impacted);
            std::printf("impacted %d\n", impacted);
            say_effects();
        } else if (what == "blocked") {
            now.ai->m_values.set(CAIComponent::section(), StringId("bImpacted"), false);
            now.ai->blocked(hers);
            bool impacted = false;
            now.ai->m_values.get(CAIComponent::section(), StringId("bImpacted"), &impacted);
            std::printf("impacted %d\n", impacted);
        } else if (what == "fire") {
            Hit hit;
            hit.m_kinds = words.next();
            const std::string by = words.text();
            for (ColliderRow& row : colliders.m_rows)
                if (row.m_name == StringId(by.c_str())) hit.m_by_collider = row.m_collider.get();
            entity.ways = {};
            CEntity nobody;
            part.hurt(nobody, hit, nullptr);
            std::printf("kinds %x\n", hit.m_kinds);
        } else if (what == "frequency") {
            static std::vector<std::unique_ptr<Action>> actions;
            CSetWallfireFrequency node;
            node.m_entity = words.next() ? &entity : nullptr;
            node.m_attack = String(words.text().c_str());
            node.m_seconds = words.real(), flame->m_pause = words.real();
            now.settings->m_flame.m_prepares_for = words.real(), now.settings->m_flame.m_lasts = words.real();
            const std::string named = words.text();
            node.m_seconds_name = StringId(named.c_str());
            now.ai->m_values.set(CAIComponent::section(), StringId("fAttackFrequency"), words.real());
            static ActionSet* own = nullptr;
            own = new ActionSet(StringId("FullBody"), 8, &group);
            set_at->value = own;
            for (const char* const name : {"attackflameopen", "attackflameinit", "attackflameend", "attackflameclose"}) {
                const uint32_t length = words.next();
                if (length == 0xFFFFFFFF) continue;
                actions.push_back(std::make_unique<Action>(1));
                actions.back()->name = StringId(name), actions.back()->seconds = std::bit_cast<float>(length);
                own->actions.add(StringId(name), actions.back().get());
            }
            animation.m_actions = &group;
            node.begin();
            std::printf("status %d %x\n", int(node.run(0)), bits(flame->m_pause));
        } else if (what == "playing") {
            CCurrentActionCondition node;
            node.m_entity = words.next() ? &entity : nullptr, node.m_action = StringId(words.text().c_str());
            plays = words.text();
            std::printf("holds %d\n", node.holds());
        } else if (what == "shield") {
            shield.m_heat = words.real(), shield.m_most = words.real(), shield.m_was_hit = words.next(), shield.m_is_through = words.next(), shield.m_factor = words.real();
            const uint32_t hears = words.next();
            shield.m_hums = hears & 1 ? 7 : 0, shield.m_breaks = hears & 2 ? 8 : 0;
            sound::SoundPlayerLook::hears(heard, 0, 7, hears & 1), sound::SoundPlayerLook::hears(heard, 1, 8, hears & 2);
            frozen.m_state = CFrozenComponent::State(words.next()), life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            all.heat_recovered_per_second = words.real(), all.max_color = words.real();
            all.heat_curve = String(words.text().c_str());
            entity.ways = {};
            entity.ways[size_t(Way::kAudio)] = &sounds, entity.ways[size_t(Way::kFrozen)] = &frozen, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kLife)] = &life;
        } else if (what == "heats" || what == "cools" || what == "renews") {
            float* const color = materials[0].colors.mix[1];
            color[3] = -1, looks.m_materials[0].m_mix[1] = color;
            if (what == "heats") {
                Hit hit;
                hit.m6C = words.real(), hit.m70 = words.real();
                std::printf("answer %d\n", int(shield.hit(hit)));
            } else if (what == "cools") {
                shield.step(words.real());
            } else {
                shield.renew();
            }
            if (const float* const is = looks.m_materials[0].m_mix[1]; is[3] != -1) std::printf("color %x %x %x %x\n", bits(is[0]), bits(is[1]), bits(is[2]), bits(is[3]));
            if (const auto* const hum = look_at_sound(shield.m_hums); hum && hum->volume != -1) std::printf("loud %x\n", bits(hum->volume));
            sound::SoundPlayerLook::hears(heard, 0, 7, look_at_sound(shield.m_hums));
            std::printf("heat %x %x %d %d %d %d\n", bits(shield.m_heat), bits(shield.m_most), shield.m_was_hit, shield.m_is_through, shield.m_hums != 0, shield.m_breaks != 0);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
