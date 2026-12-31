// What Samus does in a spin, on the requests of tests/world/spin_attack.py, which has the original's side. stdin: a command to a line; stdout: what happened, how her gun part and her effect
// are, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/resource/model_file.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/billboard_parts.h"
#include "game/world/boss_ai.h"
#include "game/world/callbacks_component.h"
#include "game/world/collision_component.h"
#include "game/world/damage_component.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity.h"
#include "game/world/player_info.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/robot_ai.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

const CEntity* hers_is = nullptr;
bool spins = false;
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Life : CLifeComponent {
    uint32_t number = 0, answer = 0, lets = 0;
    float after = 0;
    HitResult hit(Hit& by) override {
        const Contact& at = by.m_contact;
        std::printf("hit %u %x %d %d%d%d%d%d %s %x", number, bits(by.m_damage), by.m_by == hers_is, by.m_always_reacts, by.m_whatever, by.m_without_reaction, by.m_without_turn, by.m_turns_to_collider,
                    by.m_touched ? by.m_touched->m_name.c_str() : "-", by.m_edge);
        say(at.m_at), say(at.m_toward), say(at.m_normal);
        std::printf(" %x %x %x\n", bits(at.m_share), at.m_says, by.m_kinds);
        m_life = after;
        return HitResult(answer);
    }
    Passes lets_through(uint32_t kinds, const Collider* touched) const override {
        std::printf("lets %u 1 %x %s\n", number, kinds, touched ? touched->m_name.c_str() : "-");
        return Passes(lets);
    }
};
struct Attack : CAttackComponent {
    uint32_t number = 0;
    bool has_hurt() override { return std::printf("has hurt %u\n", number), false; }
};
// What else a creature has: of these at most one.
struct Robot : CRobotAIComponent {
    void bumped(CEntity& who, const Hit&) override { std::printf("bumped by %d\n", &who == hers_is); }
};
struct Flies : CProjectileMovement {
    uint32_t answer = 0;
    bool said = false;
    bool hit_entity(const Touch& touch, CEntity& whom) override {
        std::printf("flies at %d %s\n", &whom == hers_is, touch.m_collider ? touch.m_collider->m_name.c_str() : "-");
        said |= answer;
        return answer;
    }
};
struct Moves : CSamusMovement {
    void thrown(const Vector3& way, const CEntity*) override { std::printf("thrown"), say(way), std::puts(""); }
};
struct Thing {
    CEntity entity;
    std::unique_ptr<CCollisionComponent> body;
    CBossAIComponent boss;
    Robot robot;
    Flies flies;
    CEnemyShieldComponent shield;
    CCharClassComponent of_shield;
    bool deleted = false;
    CCharClassAttackComponent settings;
    Attack attack;
    Life life;
};
struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("starts '%s' %x %x 0\n", action.name.c_str(), bits(seconds), flags); }
};
struct Effect : EffectObject {
    ParticleSystem system;
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    void set_on(bool on) override { m_on = on; }
    void restart() override { ++restarts; }
    int restarts = 0;
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return &system; }
};
float sounds_at = 0;                                 // the pitch of what she is heard with
bool is_heard = false;
const StringId& loop() { static const StringId kLoop("actors/samus/screwattack_loop.wav"); return kLoop; }
struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& a) override {   // the charge's isn't of this test
        if (a.sound != loop()) return 0;
        std::printf("begins %s '%s' %s %x %x %x %x %x %x %d%d%d%d%d\n", a.sound.c_str(), a.joint.c_str(), a.group.c_str(), bits(a.volume), bits(a.nearest), bits(a.farthest), bits(a.pitch), bits(a.fade_in),
                    bits(a.fade_out), a.loops, a.stops_with_action, a.follows, a.stops_with_entity, a.ends_far_off);
        sounds_at = a.pitch, is_heard = true;
        return 7;
    }
    void stop(const StringId& sound, float fade_out, float after) override { if (sound == loop()) std::printf("ends %s %x %x\n", sound.c_str(), bits(fade_out), bits(after)); }
    void stop_later(uint32_t, float, float) override {}
};
std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> all;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) all.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return all;
}

template <class G, class T>
void of_gun(std::unique_ptr<CGun>& gun, T& numbers, float damage, float factor, uint32_t kinds) {
    gun = std::make_unique<G>();
    numbers.damage = damage, numbers.source.kinds = kinds;
    if constexpr (requires { numbers.charge_damage_factor; }) numbers.charge_damage_factor = factor;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return &entity == hers_is && spins && std::string(tag) == "Spin Jump"; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

namespace msr::game {
sound::SoundPlayer* g_sounds = nullptr;
void (*on_sound_asked)(const sound::Effect&, const Vector3*, float, float) = nullptr;
sound::SoundId begin_sound(const sound::Effect&) { return 0; }
sound::SoundId begin_sound_at(const sound::Effect&, const Vector3&, float, float) { return 0; }
bool sound_is_heard(sound::SoundId sound) { return sound == 7 && is_heard; }
const sound::SoundPlayer::Sound* look_at_sound(sound::SoundId sound) {
    static sound::SoundPlayer::Sound its;
    its.pitch = sounds_at;
    return sound_is_heard(sound) ? &its : nullptr;
}
uint32_t sounds_heard_of(const StringId&) { return 0; }
void stop_sound(sound::SoundId) {}
void fade_sound_out(sound::SoundId, float, float) {}
void set_sound_pitch(sound::SoundId, float to) { sounds_at = to, std::printf("pitch %x\n", bits(to)); }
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
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));

    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end
    AnimationTreeFile::Part of_node;
    of_node.name = StringId("Whole");
    Node& node = *new Node;
    node.m_part = &of_node, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    ActionGroup& actions = *new ActionGroup(StringId("Default"));
    auto* const set = new ActionSet(StringId("Whole"), 1, &actions);
    for (const char* const name : {"fall", "relax"}) {
        auto* const action = new Action(1);
        action->set = set, action->name = StringId(name), action->seconds = 4, action->frames = 120;
        action->events.resize(121);
        set->actions.add(action->name, action);
    }
    actions.sets.add(set->name, set);
    CAnimationComponent animation;
    animation.m_tree = &tree, animation.m_actions = &actions;

    const std::unique_ptr<resource::ModelMaterial> file(static_cast<resource::ModelMaterial*>(std::calloc(1, sizeof(resource::ModelMaterial))));
    auto owned = std::make_unique<Effect>();
    Effect& effect = *owned;
    effect.system.m_materials.resize(3);
    for (Material& each : effect.system.m_materials) each.m_from = file.get();
    HeldEffect held(std::move(owned), HeldEffect::kOfParticles | kNoPass);

    const auto look = [&] { for (Material& each : effect.system.m_materials) each.m_mix[0] = file->colors.mix[0]; };   // the file's own

    std::unique_ptr<LevelShapes> level;
    std::vector<std::unique_ptr<Thing>> things, gone;   // the first is hers
    std::unique_ptr<CDamageComponent> part;
    std::unique_ptr<CSamusGunComponent> gun;
    std::unique_ptr<CGun> in_use;
    CFXComponent effects;
    effects.m_kept.push_back({.m_effect = &held, .m_name = StringId("spinattack")});
    auto of_screw = std::make_unique<Effect>();
    Effect& screw = *of_screw;
    HeldEffect held_too(std::move(of_screw), HeldEffect::kOfParticles | kNoPass);
    effects.m_kept.push_back({.m_effect = &held_too, .m_name = StringId("screwattack")});
    Sounds sounds;
    CCharClassComponent settings;
    CInventoryComponent items;
    CMovementComponent moves;
    Moves samus_moves;
    for (std::string line; std::getline(std::cin, line);) {
        node.m_playing.m28 = nullptr;                // as if nothing played
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "level") {
            for (auto& each : things) gone.push_back(std::move(each));   // the lists keep whom something deletes
            things.clear(), hers_is = nullptr;
            effect.m_on = screw.m_on = is_heard = false, screw.restarts = 0, samus_moves.m220 = 0, samus_moves.look = {1, 0, 0}, g_game->m_game_time = 0, look(), std::ranges::fill(file->colors.mix[0], 0.0f);
            part = std::make_unique<CDamageComponent>(), gun = std::make_unique<CSamusGunComponent>();
            gun->m_spin_effect = StringId("spinattack"), gun->m_screw_effect = StringId("screwattack"), gun->settings = &settings;
            level = std::make_unique<LevelShapes>(), g_level_shapes = level.get();
            words >> text;
            if (!level->read_walls(bytes_of(text))) return 1;
        } else if (what == "thing") {
            Thing& its = *things.emplace_back(std::make_unique<Thing>());
            const auto number = uint32_t(things.size()) - 1;
            words >> text;
            const std::string data = text;
            const uint32_t has = next();
            its.body = has == 6 ? std::make_unique<CBillboardCollisionComponent>() : std::make_unique<CCollisionComponent>();
            its.of_shield.name = StringId("ENEMYSHIELD"), its.shield.settings = &its.of_shield, its.flies.answer = has != 5;
            its.shield.entity = its.boss.entity = its.robot.entity = its.flies.entity = &its.entity;
            if (has == 1 || has == 5) its.entity.parts.append(&its.shield);
            if (has == 2) its.entity.ways[size_t(Way::kAI)] = &its.boss;
            if (has == 3) its.entity.ways[size_t(Way::kAI)] = &its.robot;
            if (has == 4 || has == 5) its.entity.ways[size_t(Way::kMovement)] = &its.flies;
            read_colliders(bytes_of(data), false, its.body->m_rows);
            for (const ColliderRow& row : its.body->m_rows) {
                row.m_collider->m_part = its.body.get(), row.m_collider->m_whose = Whose::kEntitys;
                level->m_space.add(*row.m_collider);
            }
            its.body->entity = &its.entity;
            its.life.number = its.attack.number = number;
            its.settings.m_source.kinds = next();
            its.attack.take_settings(&its.settings, false);   // that begins it anew
            its.attack.entity = &its.entity;
            its.entity.ways[size_t(Way::kCollision)] = its.body.get();
            its.entity.ways[size_t(Way::kLife)] = &its.life;
            if (next()) its.entity.ways[size_t(Way::kAttack)] = &its.attack;
            if (number == 0) {
                hers_is = &its.entity;
                part->entity = gun->entity = effects.entity = animation.entity = tree.m_entity = &its.entity;
                its.entity.ways[size_t(Way::kAnimation)] = &animation;
                its.entity.ways[size_t(Way::kFX)] = &effects;
                its.entity.ways[size_t(Way::kGun)] = gun.get();
                its.entity.ways[size_t(Way::kAudio)] = &sounds, sounds.entity = &its.entity;
                its.entity.on = true, its.entity.waits_for_group = false;
            }
        } else if (what == "at") {
            Collider& its = *things[next()]->body->m_rows[next()].m_collider;
            for (auto& row : its.m_place.rows) row[3] = &row == &its.m_place.rows[3] ? 1.0f : real();
            its.m_bounds_are_old = true;
            level->m_space.sort();
        } else if (what == "usual") {
            part->m_own_layers = kHittablePlayer, part->m_their_layers = kDamage, part->m_name = StringId("Body");
        } else if (what == "life") {
            Thing& its = *things[next()];
            its.life.m_state = CLifeComponent::State(next());
            its.life.m_life = real(), its.life.after = real(), its.life.answer = next(), its.life.lets = next();
            its.deleted |= its.entity.is_going && its.flies.said;   // for good
            its.entity.is_going = next() || its.deleted;
            its.entity.place.put_at({real(), 0, 0});
        } else if (what == "gun") {
            const uint32_t which = next();
            const float damage = real(), factor = real();
            const uint32_t kinds = next();
            const auto take = [&]<class G>(auto& numbers) { of_gun<G>(in_use, numbers, damage, factor, kinds); };
            switch (which) {
                case 0: take.operator()<CPowerBeamGun>(CTunablePowerBeam::s_tunable); break;
                case 1: take.operator()<CIceBeamGun>(CTunableIceBeam::s_tunable); break;
                case 2: take.operator()<CWaveBeamGun>(CTunableWaveBeam::s_tunable); break;
                case 3: take.operator()<CPlasmaBeamGun>(CTunablePlasmaBeam::s_tunable); break;
                case 4: take.operator()<CSpazerBeamGun>(CTunableSpazerBeam::s_tunable); break;
                case 5: take.operator()<CBombGun>(CTunableBomb::s_tunable); break;
                case 6: take.operator()<CPowerBombGun>(CTunablePowerBomb::s_tunable); break;
                case 7: take.operator()<CMissileGun>(CTunableMissile::s_tunable); break;
                default: take.operator()<CSuperMissileGun>(CTunableSuperMissile::s_tunable); break;
            }
            for (int i = 0; i < 3; ++i) in_use->m_color[i] = real();
            CTunableSamusGunComponent::s_tunable.screw_attack_damage = real();
            // Whichever kind it is, it is the one that fires.
            gun->m_gun = dynamic_cast<CPrimaryGun*>(in_use.get()), gun->m_second = dynamic_cast<CSecondaryGun*>(in_use.get());
            gun->m_uses_first = gun->m_gun;
            in_use->m_entity = &things[0]->entity;
        } else if (what == "look") {
            look();
            for (float& each : file->colors.mix[0]) each = real();
        } else if (what == "hers") {
            CEntity& hers = things[0]->entity;
            const uint32_t has = next();
            spins = next();
            items.set(StringId("ITEM_SCREW_ATTACK"), real());
            hers.ways[size_t(Way::kSamusMovement)] = has & 1 ? &samus_moves : nullptr;
            hers.ways[size_t(Way::kInventory)] = has & 2 ? &items : nullptr;
            hers.ways[size_t(Way::kMovement)] = has & 4 ? &moves : nullptr;
            moves.in_air = next();
            gun->m_charged_spin = effect.m_on = next();
            gun->mC8 = next(), gun->m_charge = real(), gun->m_charge_full_at = real(), gun->m_charge_stays = next();
            gun->m_screw = screw.m_on = next();
            if (!next()) is_heard = false;
            g_game->m_game_time = crt::canonical(g_game->m_game_time + real());
        } else if (what == "step") {
            gun->step(real());
        } else if (what == "hurts") {
            part->step(real());
        } else if (what == "touch") {
            Thing& its = *things[next()];
            const uint32_t whose = next();
            Collider* const theirs = whose ? (whose == 1 ? *things[0] : its).body->m_rows[0].m_collider.get() : nullptr;
            Touch touch;
            touch.m_collider = Handle<Collider>(its.body->m_rows[0].m_collider.get());
            touch.m_contact.m_at = three(), touch.m_contact.m_toward = three(), touch.m_contact.m_normal = three();
            touch.m_contact.m_share = real(), touch.m_contact.m_says = next();
            std::printf("answers %d\n", int(its.attack.touched(things[0]->entity, touch, theirs, next())));
        } else if (what == "renew") {
            gun->renew();
        } else if (what == "stops") {
            gun->stops_playing(nullptr);
        } else if (what == "cutscene") {
            gun->cutscene_begins();
        } else if (what == "holds") {            // whether a Metroid has hold of her
            static CEntity one;
            player_info().m_held_by = next() ? &one : nullptr;
        } else if (what == "waits") {
            g_game->m_game_time = crt::canonical(g_game->m_game_time + real());
        }
        if (!things.empty() && what != "usual") {
            std::printf("gun %d %d charge %d %x %d %d %d\ncolors", gun->m_charged_spin, effect.m_on, gun->mC8, bits(gun->m_charge), gun->m_charge_shows, gun->m_charge_stays, gun->m_charge_given);
            for (const Material& each : effect.system.m_materials)
                for (int i = 0; i < 4; ++i) std::printf(" %x", bits(each.m_mix[0] ? each.m_mix[0][i] : 0));
            std::printf("\nscrew %d %d %d struck %zu %x", gun->m_screw, screw.m_on, screw.restarts, gun->m_struck.size(), bits(samus_moves.m220)), say(samus_moves.look);
            for (const auto& each : things) std::printf(" %d", each->entity.is_going);
            std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
