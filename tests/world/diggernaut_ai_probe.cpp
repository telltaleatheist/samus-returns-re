// The Diggernaut's AI, on the requests of tests/world/diggernaut_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/bomb_movement.h"
#include "game/world/callbacks_component.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_wall.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/player_life.h"
#include "game/world/scenario_entities.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kTags[] = {"Stunned", "Manic Miner Bot Allow Bomb Damage", "Manic Miner Bot Destroy Stun Bombs", "Manic Miner Bot Absorption Vortex", "Modify Collider State"};
constexpr const char* kControls[] = {"headringsmall", "headringbig", "leftarm01", "leftarm02", "leftarm03", "rightarm01", "rightarm02", "rightarm03"};
constexpr const char* kActions[] = {"stunstage1init", "stunstage1", "stunstage2initleft", "stunstage2left", "finalstuninit"};
struct Row { const char *name, *kind; bool box; };
constexpr Row kRows[] = {{"drillleftstundownin", "drillstundownin", true}, {"drillleftstundownin", "drillstundownin", false}, {"other", "drillstundownin", true}, {"drillrightstundownin", "drillstundownin", true},
                         {"drillleftstuninit", "drillstuninit", true}, {"drillrightstuninit", "drillstuninit", false}, {"drillleftstun", "drillstun", false}, {"drillrightstun", "drillstun", false},
                         {"stundamage001", "stundamage", false}, {"stundamage002", "stundamage", false}, {"head", "head", false}, {"drillleft", "drillleft", true}, {"drillright", "drillright", true},
                         {"drillleftcircle", "drillleftcircle", false}, {"drillrightcircle", "drillrightcircle", false}, {"manicminerbotstunnedhead", "manicminerbotstunnedhead", false}};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

uint32_t tags = 0;
bool goes_on = false;
const CEntity* wreck_plays = nullptr;

struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& of) override {
        return std::printf("sounds %s %x %x %x %x %d\n", of.sound.c_str(), bits(of.volume), bits(of.nearest), bits(of.farthest), bits(of.pitch), of.loops), 0;
    }
    void stop(const StringId&, float, float) override {}
    void stop_later(uint32_t, float, float) override {}
};

struct Bomb : CBombMovement {
    int which = 0;
    void go_off() override { m_went_off = true, std::printf("goes off %d\n", which); }
};

// The machine, with a tree that has only its controls.
struct Machine {
    CCharClassManicMinerBotAIComponent settings;
    CManicMinerBotAIComponent ai;
    CManicMinerBotAttackComponent attacks;
    CEnemyLifeComponent life;
    CCollisionComponent colliders;
    CAnimationComponent animation;
    Sounds sounds;
    AnimationTreeFile::Part parts[std::size(kControls)];
};

void show(const Machine& its, const std::vector<std::unique_ptr<CEntity>>& bombs) {
    const CManicMinerBotAIComponent& ai = its.ai;
    std::printf("is %d %d %x %x %x %x %d %d %x %x %x\nshares", int(ai.m_state), int(ai.m_wanted), bits(ai.m_head_life), bits(ai.m_stunned_for), uint32_t(ai.m_attacks_before_open), uint32_t(ai.m_attacks_begun), ai.m_lost_left,
                ai.m_lost_right, bits(ai.m_drills_pass_for), uint32_t(ai.m_last_stuns), uint32_t(ai.m_preset));
    for (const char* const each : std::span(kControls).subspan(2)) std::printf(" %x", bits(its.animation.m_tree->control(StringId(each))->m_control->m04));
    std::printf("\nlayers");
    for (const ColliderRow& row : its.colliders.m_rows) std::printf(" %x", row.m_collider->m_layers);
    std::printf("\ngone");
    for (size_t i = 0; i < bombs.size(); ++i)
        if (bombs[i]->is_going) std::printf(" %zu", i);
    std::puts("");
}

}  // namespace

// In place of the game's, whose start would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) {
    const auto* const at = std::ranges::find(kTags, std::string_view(tag), [](const char* each) { return std::string_view(each); });
    return at != std::end(kTags) && tags >> (at - kTags) & 1;
}
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t) {
    const bool is_wreck = &entity == wreck_plays;
    if (is_wreck && !entity.way(Way::kAnimation)) return false;
    return std::printf("plays %s %u%s\n", name, flags, is_wreck ? " by the wreck" : ""), true;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return goes_on; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    const AnimationTreeFile file(StringId("none"));
    CEntity entity, other;
    auto* const player = new CEntity;
    auto* const item = new CEntity;
    CPlayerLifeComponent her_life;
    her_life.entity = player;
    EntityLists& lists = game_entities();
    ScenarioEntities level(lists);
    lists.m_scenario = &level;
    lists.m_player = EntityHandle(player);
    CCharClassAttack attack_settings;
    CAttack attack;
    attack.m_its = &attack_settings;
    std::unique_ptr<Machine> now;
    std::vector<std::unique_ptr<CEntity>> bombs;
    std::vector<std::unique_ptr<Bomb>> bomb_moves;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {}, level.m_bombs.clear();
            for (auto& each : bombs) void(each.release());
            bombs.clear();
            now = std::make_unique<Machine>();
            now->settings.set_defaults(), now->settings.after_reading();
            now->settings.m_stunned_sound = StringId("stunned"), now->settings.m_bumped_effect = StringId("");
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : std::initializer_list<CComponent*>{&now->ai, &now->attacks, &now->life, &now->colliders, &now->animation, &now->sounds}) each->entity = &entity;
            for (const Row& each : kRows) {
                ColliderRow& row = now->colliders.m_rows.emplace_back();
                row.m_name = StringId(each.name), row.m_kind = StringId(each.kind), row.m_collider = std::make_unique<Collider>();
                row.m_collider->m_name = row.m_name, row.m_collider->m_part = &now->colliders, row.m_collider->m_bounds_are_old = false;
                if (each.box) row.m_collider->m_shape = std::make_unique<BoxShape>();
                else row.m_collider->m_shape = std::make_unique<CircleShape>();
            }
            now->animation.m_tree = new AnimationTree(file);
            for (size_t i = 0; i < std::size(kControls); ++i) {
                now->parts[i].name = StringId(kControls[i]);
                auto its = std::make_unique<CBoneControl>();
                its->m_part = &now->parts[i], its->m_control = std::make_unique<JointControl>();
                now->animation.m_tree->m_controls.push_back(std::move(its));
            }
            const std::pair<Way, CComponent*> ways[] = {{Way::kAI, &now->ai}, {Way::kAttack, &now->attacks}, {Way::kAIAttack, &now->attacks}, {Way::kLife, &now->life}, {Way::kEnemyLife, &now->life}, {Way::kCollision, &now->colliders},
                                                       {Way::kAnimation, &now->animation}, {Way::kAudio, &now->sounds}};
            for (const auto& [way, part] : ways) entity.ways[size_t(way)] = part;
        } else if (what == "random") {
            const uint32_t seed = words.next();
            crt::seed_random(seed);
            std::printf("%d\n", crt::random());
            crt::seed_random(seed);
        } else if (what == "settings") {
            CCharClassManicMinerBotAIComponent& its = now->settings;
            for (float* const each : {&its.m_head_life_1, &its.m_head_life_1_again, &its.m_head_life_2, &its.m_head_life_2_again, &its.m_head_life_3, &its.m_head_life_3_again, &its.m_spins, &its.m_spin_seconds}) *each = words.real();
            for (int32_t* const each : {&its.m_least_attacks_1, &its.m_most_attacks_1, &its.m_least_attacks_2, &its.m_most_attacks_2, &its.m_least_attacks_3, &its.m_most_attacks_3}) *each = int32_t(words.next());
            auto& all = CTunableCharClassManicMinerBotAIComponent::s_tunable;
            for (float* const each : {&all.head_plasma_beam, &all.head_plasma_beam_charge, &all.head_plasma_beam_boost, &all.head_plasma_beam_boost_phase, &all.head_missile, &all.head_super_missile, &all.head_bomb}) *each = words.real();
            g_time_speed = words.real();
            its.m_electrified_reaction = ElectrifiedReaction(words.next());
        } else if (what == "seconds") {
            auto* const all = new ActionGroup(StringId("Default"));   // the actions are the files' in the game: nobody frees them
            auto* const set = new ActionSet(StringId("FullBody"), 1, all);
            for (const char* const each : kActions) {
                const bool there = words.next();
                const float seconds = words.real();
                if (!there) continue;
                auto* const its = new Action(1);
                its->set = set, its->name = StringId(each), its->seconds = seconds;
                set->actions.add(its->name, its);
            }
            all->sets.add(set->name, set);
            now->animation.m_actions = all;
        } else if (what == "says") {
            tags = words.next(), goes_on = words.next();
            now->life.m_state = CLifeComponent::State(words.next());
        } else if (what == "is") {
            CManicMinerBotAIComponent& ai = now->ai;
            ai.m_state = CManicMinerBotAIComponent::State(words.next());
            ai.m_head_life = words.real(), ai.m_stunned_for = words.real(), ai.m_attacks_before_open = int32_t(words.next()), ai.m_attacks_begun = int32_t(words.next()), ai.m_lost_left = words.next(), ai.m_lost_right = words.next();
            ai.m_drills_pass_for = words.real(), ai.m_last_stuns = int32_t(words.next()), ai.m_preset = int32_t(words.next());
        } else if (what == "boxes") {
            for (const ColliderRow& row : now->colliders.m_rows) {
                Bounds2& box = row.m_collider->m_bounds;
                for (float* const each : {&box.least.x, &box.least.y, &box.most.x, &box.most.y}) *each = words.real();
            }
        } else if (what == "layers") {
            for (const ColliderRow& row : now->colliders.m_rows) row.m_collider->m_layers = uint16_t(words.next());
        } else if (what == "bombs") {
            level.m_bombs.clear(), bomb_moves.clear();
            for (auto& each : bombs) void(each.release());   // the game's list of those that go may still have them
            bombs.clear();
            for (uint32_t enabled; words.line >> std::hex >> enabled;) {
                CEntity& its = *bombs.emplace_back(std::make_unique<CEntity>());
                Bomb& moves = *bomb_moves.emplace_back(std::make_unique<Bomb>());
                moves.entity = &its, moves.is_enabled = enabled, moves.which = int(bombs.size()) - 1;
                its.waits_for_group = false, its.on = words.next(), moves.m_went_off = words.next();
                const float x = words.real(), y = words.real();
                its.place.put_at({x, y, 0});
                level.m_bombs.push_back(&moves);
            }
        } else if (what == "her") {
            const uint32_t life = words.next();
            player->ways[size_t(Way::kLife)] = life ? &her_life : nullptr;
            her_life.m_cannot_be_hurt = life == 2, her_life.m_not_hurt_for = life == 3 ? 1.0f : 0.0f;
        } else if (what == "place") {
            const float x = words.real(), y = words.real(), z = words.real();
            entity.place.put_at({x, y, z});
            entity.mCC.x = words.real(), entity.mCC.y = words.real(), entity.mCC.z = words.real(), entity.mD8 = words.real();
        } else if (what == "hit") {
            Hit hit;
            hit.m_kinds = words.next(), hit.m_damage = words.real();
            if (const uint32_t which = words.next(); which < std::size(kRows)) hit.m_touched = now->colliders.m_rows[which].m_collider.get();
            const uint32_t bomb = words.next();
            hit.m_by = bomb < bombs.size() ? bombs[bomb].get() : &entity;
            hit.m_damage_name = StringId(words.next() ? "fDamageManicMinerBotRotatingLaser" : "fDamageManicMinerBotGrab");
            std::printf("armor %d\n", int(now->settings.reaction_to_armor(hit)));
            const HitResult answer = now->ai.met_hit(hit);
            std::printf("answers %d %x\n", int(answer), bits(hit.m_damage));
            show(*now, bombs);
        } else if (what == "hurt") {
            Hit hit;
            if (const uint32_t which = words.next(); which < std::size(kRows)) hit.m_by_collider = now->colliders.m_rows[which].m_collider.get();
            now->ai.has_hurt(other, hit);
            const float x = words.real();
            other.place.put_at({x, 0, 0});
            const Vector3 turned = now->attacks.turns_to(other, hit);
            const HitResult answer = now->attacks.hurt(other, hit, hit.m_by_collider);
            std::printf("turns %x %x %x\nhurts %d %x\n", bits(turned.x), bits(turned.y), bits(turned.z), answer != HitResult::kCannotBeHurt, hit.m_kinds);
            show(*now, bombs);
        } else if (what == "attack") {
            attack_settings.m_name = StringId(words.text().c_str());
            now->ai.attack_begun(attack);
            show(*now, bombs);
        } else if (what == "step") {
            now->ai.step(words.real());
            show(*now, bombs);
        } else if (what == "box") {
            const Bounds3 box = now->settings.fight_box(entity);
            std::printf("box %x %x %x %x %x %x\n", bits(box.least.x), bits(box.least.y), bits(box.least.z), bits(box.most.x), bits(box.most.y), bits(box.most.z));
        } else if (what == "scene") {
            const bool there = words.next(), has_controller = words.next(), is_its = words.next(), plays = words.next(), collides = words.next();
            auto* const wreck = new CEntity;
            CManicMinerWallControllerComponent controller;
            CComponent other_part;
            CCharClassComponent named;
            named.name = StringId("WALLCONTROLLER"), controller.settings = other_part.settings = &named;
            CAnimationComponent animation;
            CCollisionComponent colliders;
            wreck_plays = wreck, wreck->name = StringId("LE_ManicMinerWall");
            if (has_controller) wreck->parts.append(is_its ? static_cast<CComponent*>(&controller) : &other_part);
            if (plays) wreck->ways[size_t(Way::kAnimation)] = &animation;
            if (collides) wreck->ways[size_t(Way::kCollision)] = &colliders;
            for (const char* const name : {"manicminerarm", "other", "manicminerarm"}) {
                ColliderRow& row = colliders.m_rows.emplace_back();
                row.m_name = StringId(name), row.m_collider = std::make_unique<Collider>(), row.m_collider->m_part = &colliders, row.m_collider->m_layers = uint16_t(words.next());
            }
            if (there) level.m_actors.emplace_back(wreck);
            her_life.m_only_reacts = words.next(), now->life.m_state = CLifeComponent::State::kAlive;
            entity.ways[size_t(Way::kLife)] = words.next() ? &now->life : nullptr;
            now->ai.dead_scene_ends();
            entity.ways[size_t(Way::kLife)] = &now->life;
            std::printf("scene %d %d %d", controller.m_machine.get() == &entity, her_life.m_only_reacts, int(now->life.m_state));
            for (const ColliderRow& row : colliders.m_rows) std::printf(" %x", row.m_collider->m_layers);
            std::puts("");
            if (there) level.m_actors.pop_back();
            wreck->parts.clear(), wreck->ways = {}, wreck_plays = nullptr;   // the parts are of this block
            delete wreck;
        } else if (what == "renew") {
            now->ai.renew();
            show(*now, bombs);
        } else if (what == "begin") {
            item->name = StringId("LE_PowerUp_Powerbomb"), item->on = true;
            if (!lists.find(item->name, EntityLists::kAsScripts)) level.m_actors.emplace_back(item);
            now->ai.begin_play();
            std::printf("item %d\n", item->on);
            show(*now, bombs);
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
