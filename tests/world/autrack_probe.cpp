// The autracks, on the requests of tests/world/autrack.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/skeleton.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/autrack_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"

using namespace msr;
using namespace msr::game;

// A player of sounds with one that is heard or not, without a file.
struct msr::sound::SoundPlayerLook {
    static void hears(SoundPlayer& in, size_t which, SoundId id, bool yes) {
        SoundPlayer::Handle& handle = in.m_handles[which];
        handle.used = yes, handle.sound = &in.m_pool[which], handle.id = id;
        in.m_pool[which].used = yes, in.m_pool[which].pitch = -1;
    }
};

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(std::initializer_list<float> numbers) {
    for (const float each : numbers) std::printf(" %x", bits(each));
}
void say(const Vector3& at) { say({at.x, at.y, at.z}); }
sound::SoundPlayer* player = nullptr;
bool flies = false;
Vector2 corner{0, 0};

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

struct Sounds : EntitySounds {                       // the hum is 7, what is heard of the head 8, and a shot 9
    static size_t place(uint32_t which) { return which - 7; }
    uint32_t play(const SoundAsked& a) override {
        std::printf("sound %s %x %x %x %x %x %d %d\n", a.sound.c_str(), bits(a.volume), bits(a.nearest), bits(a.farthest), bits(a.pitch), bits(a.fade_in), a.loops, a.stops_with_action);
        const std::string file = a.sound.c_str();
        const uint32_t which = file.find("move") != file.npos ? 8 : file.find("shoot") != file.npos ? 9 : 7;
        sound::SoundPlayerLook::hears(*player, place(which), which, true);
        return which;
    }
    void stop(const StringId& file, float fade_out, float) override { std::printf("stops %s %x\n", file.c_str(), bits(fade_out)); }
    void stop_later(uint32_t which, float fade_out, float seconds) override {
        std::printf("stops %x %x %x\n", which, bits(fade_out), bits(seconds));
        sound::SoundPlayerLook::hears(*player, place(which), 0, false);
    }
};

struct Life : CLifeComponent {
    HitResult hit(Hit& hit) override {
        const Contact& at = hit.m_contact;
        std::printf("hurts %x %d '%s' %x %x %d", bits(hit.m_damage), hit.m_by == by, hit.m_damage_name.c_str(), hit.m_kinds, hit.m_edge, hit.m_whatever);
        say(at.m_at), say(at.m_toward), say(at.m_normal), say({at.m_share});
        std::printf(" %x\n", unsigned(at.m_says));
        return HitResult::kNothing;
    }
    const CEntity* by = nullptr;
};
struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

}  // namespace

// In place of the game's, which would need the actions of a file, and a camera.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return flies && std::string(tag) == "Flying"; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3& at) {
    const int32_t x = crt::to_s32(at.x - corner.x), y = crt::to_s32(at.y - corner.y);
    return x >= 0 && x <= 400 && y >= 0 && y <= 240;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    audio::Mixer mixer;
    sound::SoundPlayer heard(mixer);
    player = g_sounds = &heard;
    CEntity &entity = *new CEntity, &hers = *new CEntity;   // all of these stay to the end
    entity.on = true, entity.waits_for_group = false;
    Sounds& sounds = *new Sounds;
    Life& her_life = *new Life;
    Hers& her_moves = *new Hers;
    CSideEnemyMovement& moves = *new CSideEnemyMovement;
    CAnimationComponent& animation = *new CAnimationComponent;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CFXComponent& effects = *new CFXComponent;
    her_life.by = &entity;
    Collider& box = *new Collider;
    her_moves.m_hittable = &box;
    game_entities().m_player = EntityHandle(&hers);

    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action& aims = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    animation.m_tree = &tree;

    ModelObject& looks = *new ModelObject;
    auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
    std::construct_at(&bones->m_joints, 1);
    bones->m_settled = true;
    looks.m_skeleton.reset(bones);
    HeldModel& held = *new HeldModel;
    held.m_object.m_item->m_drawn = &looks;
    model.m_held = &held;

    constexpr const char* kEffects[] = {"lasertarget", "charge", "maxcharge", "laser"};
    HeldEffect* fires[4];
    for (size_t i = 0; i < 4; ++i) {
        fires[i] = new HeldEffect(std::make_unique<EffectInPass>(), HeldEffect::kOfParticles);
        fires[i]->m_object.m_on = false;
        effects.m_kept.push_back({.m_effect = fires[i], .m_name = StringId(kEffects[i])});
    }
    for (CComponent* const each : {static_cast<CComponent*>(&sounds), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&animation), static_cast<CComponent*>(&model),
                                   static_cast<CComponent*>(&effects)})
        each->entity = &entity;

    std::unique_ptr<CCharClassAutrackAIComponent> settings;
    std::unique_ptr<CAutrackAIComponent> ai;
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Collider> round;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        CAutrackEnergyShotAttack* const shot = ai ? &ai->m_shot : nullptr;
        if (what == "new") {
            entity.ways = {};
            ai.reset();
            for (HeldEffect* const each : fires) each->m_object.m_on = false, each->m_object.set_scale({1, 1, 1});
            if (words.next()) settings = std::make_unique<CCharClassAutrackBlackAIComponent>(), ai = std::make_unique<CAutrackBlackAIComponent>();
            else settings = std::make_unique<CCharClassAutrackAIComponent>(), ai = std::make_unique<CAutrackAIComponent>();
            settings->set_defaults();
            CCharClassAutrackAIComponent& s = *settings;
            for (float* const each : {&s.m_turns, &s.m_turns_slowed, &s.m_charges_for, &s.m_waits_unseen, &s.m_waits_off_screen, &s.m_until_charging, &s.m_shot_shows, &s.m_shot_damage})
                *each = words.real();
            s.m_damage = String("fDamageAutrackShot");
            s.add_attacks();
            ai->take_settings(&s, false);
            ai->entity = &entity;
            CAutrackEnergyShotAttack& its_shot = ai->m_shot;
            its_shot.m_entity = &entity;
            const CCharClassAutrackEnergyShotAttack& its = s.m_shot;
            std::printf("'%s' '%s' %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            std::printf("numbers");
            say({its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance,
                 its.m_most_distance, its.m_closed, its.m_turns, its.m_turns_slowed, its.m_charges_for, its.m_waits_unseen, its.m_waits_off_screen, its.m_until_charging, its.m_shot_shows,
                 its.m_hit.m_damage});
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            std::printf(" '%s'\npreset", its.m_damage.c_str());
            say({preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far});
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d %d%d%d%d\n", its.m_presets.size(), ai->m_attacks.size(), ai->m_attacks.begin()[0] == &its_shot, its_shot.m_its == &its, its_shot.m_its_own == &its, s.m_leaves_path,
                        s.m_same_from_both_sides, s.m_struck_only_ahead_hanging, int(s.m_follows));
        } else if (what == "around") {
            const uint32_t how = words.next();
            entity.ways = {};
            entity.ways[size_t(Way::kAI)] = ai.get(), entity.ways[size_t(Way::kAudio)] = &sounds, entity.ways[size_t(Way::kAnimation)] = &animation;
            entity.ways[size_t(Way::kModelUpdater)] = &model;
            if (how & 1) entity.ways[size_t(Way::kFX)] = &effects;
            if (how & 2) entity.ways[size_t(Way::kMovement)] = &moves;
            hers.ways[size_t(Way::kPlayerMovement)] = &her_moves;
            hers.ways[size_t(Way::kLife)] = how & 4 ? &her_life : nullptr;
            bones->m_joints[0].m_name = StringId(how & 8 ? "DC_Shot" : "another");
            node.m_playing.m28 = how & 16 ? &aims : nullptr;
            held.m_object.m_unseen = how & 128, flies = how & 32, g_time_speed = how & 64 ? 0.3f : 1.0f;
            aims.seconds = words.real(), entity.drift_factor = words.real();
            entity.place.put_at(words.vector()), entity.place.take_angles(words.vector());
            Matrix joint = scale_matrix(1, 1, 1);
            for (size_t row = 0; row < 3; ++row)
                for (float& each : joint.rows[row]) each = words.real();
            bones->m_joints[0].m_in_model = joint;
            hers.place.put_at(words.vector());
            box.m_bounds.least = {words.real(), words.real()}, box.m_bounds.most = {words.real(), words.real()}, box.m_bounds_are_old = false;
            corner = {words.real(), words.real()};
            entity.mCC.x = words.real(), entity.mCC.y = words.real(), entity.mD8 = words.real();
        } else if (what == "wall") {
            ai->entity = &entity;
            level = std::make_unique<LevelShapes>();
            g_level_shapes = level.get();
            round = std::make_unique<Collider>();
            auto shape = std::make_unique<CircleShape>();
            round->m_layers = uint16_t(words.next());
            const float x = words.real(), y = words.real();
            shape->m_radius = words.real();
            round->m_shape = std::move(shape), round->m8A = true, round->m_place.rows[0][3] = x, round->m_place.rows[1][3] = y;
            level->m_space.add(*round);
        } else if (what == "may") {
            static const CCharClassAttack plain;     // that all attacks ask for is asked in vain
            shot->m_its = &plain, ai->m_on_screen_for = 5;
            const AttackAsked asked{.m_own = &entity, .m_done = &ai->m_done};
            std::printf("may %d\n", shot->may_be_chosen(asked, 0));
            shot->m_its = &settings->m_shot;
        } else if (what == "screen") {
            std::printf("stands %d partly %d mostly %d all %d\n", stands_on_screen(entity), is_partly_on_screen(entity), is_mostly_on_screen(entity), is_all_on_screen(entity));
        } else if (what == "struck") {
            Hit hit;
            hit.m_damage_name = StringId(words.text().c_str());
            settings->m_electrified_reaction = ElectrifiedReaction(words.next());
            std::printf("struck %d %d reaction %d\n", int(settings->struck(entity)), int(settings->struck_for(entity, hit)), int(settings->reaction_to_armor(hit)));
        } else if (what == "met") {                  // the black one alone: a robot's is in tests/world/wallfires.py
            Hit hit;
            entity.sleeps = words.next(), ai->m_may_sleep = words.next();
            const int answers = int(dynamic_cast<CAutrackBlackAIComponent&>(*ai).met_hit(hit));
            std::printf("answers %d sleeps %d %d\n", answers, entity.sleeps, ai->m_may_sleep), entity.sleeps = false;
        } else if (what == "goes") {
            std::printf("goes %d\n", ai->goes_by_motion_speed());
        } else {
            for (HeldEffect* const each : fires) each->m_object.m_fade_seconds = -1, each->m_object.set_can_be_unseen(true);
            node.m_playing.m10 = -5;
            sound::SoundPlayer::Sound* const hum = const_cast<sound::SoundPlayer::Sound*>(look_at_sound(shot->m_hums));
            if (hum) hum->pitch = -1;
            if (what == "begins") shot->begins();
            else if (what == "ends") shot->ends();
            else crt::seed_random(words.next()), shot->step(words.real());
            say_effects();
            std::printf("phase");
            say({shot->m_charged, shot->m_without, shot->m_since_shot, shot->m_shows_shot, shot->m_target.x, shot->m_target.y}), say(shot->m_angles), say({shot->m_looks});
            std::printf(" %d %d %d held %d set %d on", shot->m_laser == fires[0], look_at_sound(shot->m_hums) != nullptr, look_at_sound(shot->m_moves) != nullptr, node.m_playing.m04 < 0, node.m_playing.m10 != -5);
            for (HeldEffect* const each : fires) std::printf(" %d", each->m_object.m_on);
            if (const auto* const now = look_at_sound(shot->m_hums); now && now->pitch != -1) std::printf(" pitch %x", bits(now->pitch));
            std::printf("\nline");
            say(fires[0]->m_object.m_place.scale());
            std::printf("\nshot");
            EffectObject& last = fires[3]->m_object;
            say(last.m_place.scale());
            if (last.m_fade_seconds != -1) say({last.m_fade_seconds, last.m_fade_to, last.m_fade_from}), std::printf(" %d %d", last.m_off_after_fade, last.m_can_be_unseen);
            std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
