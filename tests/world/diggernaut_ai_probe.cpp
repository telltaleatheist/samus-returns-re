// The Diggernaut's AI, on the requests of tests/world/diggernaut_ai.py, diggernaut_ring.py and diggernaut_death.py, which have the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/class.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/callbacks_component.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_wall.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/player_change.h"
#include "game/world/player_life.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kTags[] = {"Stunned", "Manic Miner Bot Allow Bomb Damage", "Manic Miner Bot Destroy Stun Bombs", "Manic Miner Bot Absorption Vortex", "Modify Collider State", "Manic Miner Bot Stop Head Rotation"};
constexpr const char* kControls[] = {"headringsmall", "headringbig", "leftarm01", "leftarm02", "leftarm03", "rightarm01", "rightarm02", "rightarm03", "headringdc"};
constexpr const char* kEffects[] = {"headbombup", "headbombright", "headbombleft", "headlightning", "headexplosion", "headlightningfail", "elecrays", "drillbombleft", "drillbombright"};
constexpr const char* kMaterials[] = {"MP_ManicMtl00_07", "MP_ManicMtl00_08", "MP_ManicMtl00_09", "MP_ManicMtl00_12", "MP_ManicMtl00_13", "MP_ManicMtl00_14", "MP_ManicMtl00_15",
                                      "MP_ManicMtl00_16", "MP_ManicMtl00_17", "MP_ManicMtl00_18", "MP_ManicMtl00_21"};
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
int goes_on = 0;                                     // 1: "stunrelax", 2: "finalstun"
Matrix joints[2];                                    // of the small and the big ring
const CEntity* wreck_plays = nullptr;
const CEntity *item_plays = nullptr, *she_plays = nullptr;   // in the death's test

struct Sounds : EntitySounds {
    bool are_heard = false;
    uint32_t play(const SoundAsked& of) override {
        return std::printf("sounds %s %x %x %x %x %d\n", of.sound.c_str(), bits(of.volume), bits(of.nearest), bits(of.farthest), bits(of.pitch), of.loops), are_heard;
    }
    void stop(const StringId&, float, float) override {}
    void stop_later(uint32_t, float fade_out, float) override { std::printf("ends a sound %x\n", bits(fade_out)); }
};

struct Bomb : CBombMovement {
    int which = 0;
    void go_off() override { m_went_off = true, std::printf("goes off %d\n", which); }
};

struct Life : CEnemyLifeComponent {
    void die(bool with_action, bool by_player) override { std::printf("dies %d %d\n", with_action, by_player); }
};

// What the ring's test has besides: effects, and a model of which only materials' colors are there. These stay to the end.
struct Looks {
    CFXComponent& effects = *new CFXComponent;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    HeldModel& held = *new HeldModel;
    ModelObject& object = *new ModelObject;
    std::vector<resource::ModelMaterial>& materials = *new std::vector<resource::ModelMaterial>(std::size(kMaterials));

    explicit Looks(CEntity& of) {
        effects.entity = model.entity = &of;
        object.m_materials.reserve(materials.size());
        for (uint32_t i = 0; i < materials.size(); ++i) {
            materials[i].name = kMaterials[i], object.m_materials.emplace_back().m_from = &materials[i];
            object.m_materials[i].take_file_colors();
            object.set_mix_color(i, 0, {1, 1, 1, 1});
        }
        held.m_object.m_item->m_drawn = &object, model.m_held = &held;
        of.ways[size_t(Way::kFX)] = &effects, of.ways[size_t(Way::kModelUpdater)] = &model;
        of.on = true, of.waits_for_group = false;
    }
    void show() const {
        std::printf("effects");
        for (const CFXComponent::Kept& each : effects.m_kept) {
            auto& its = static_cast<EffectInPass&>(each.m_effect->m_object);
            const Vector3 at = its.m_place.place(), angles = its.m_place.angles();
            std::printf(" %s %d %d %x %x %x %x %x %x", each.m_name.c_str(), its.m_on, its.m_first, bits(at.x), bits(at.y), bits(at.z), bits(angles.x), bits(angles.y), bits(angles.z));
        }
        std::puts("");
        DrawnModel& drawn = *held.m_object.m_item;
        for (uint32_t i = 0; i < materials.size(); ++i)
            for (const MixChange& each : std::span(drawn.m_changes, drawn.m_change_count))
                if (each.m_material == i) {
                    std::printf("change %s", kMaterials[i]);
                    for (const float one : each.m_to) std::printf(" %x", bits(one));
                    std::printf(" %x\n", bits(each.m_seconds));
                }
        std::printf("colors");
        for (size_t i = 0; i < materials.size(); ++i)
            for (const float each : object.m_mix[i][0]) std::printf(" %x", bits(each));
        std::puts("");
    }
};

struct Steps : CAnimationComponent {
    void step(float delta) override { std::printf("steps %x\n", bits(delta)); }
};

struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

// The machine, with a tree that has only its controls.
struct Machine {
    CCharClassManicMinerBotAIComponent settings;
    CManicMinerBotAIComponent ai;
    CManicMinerBotAttackComponent attacks;
    Life life;
    CCollisionComponent colliders;
    CAnimationComponent animation;
    Sounds sounds;
    AnimationTreeFile::Part parts[std::size(kControls)];
};

void show(const Machine& its, const std::vector<std::unique_ptr<CEntity>>& bombs) {
    const CManicMinerBotAIComponent& ai = its.ai;
    std::printf("is %d %d %x %x %x %x %d %d %x %x %x\nshares", int(ai.m_state), int(ai.m_wanted), bits(ai.m_head_life), bits(ai.m_stunned_for), uint32_t(ai.m_attacks_before_open), uint32_t(ai.m_attacks_begun), ai.m_lost_left,
                ai.m_lost_right, bits(ai.m_drills_pass_for), uint32_t(ai.m_last_stuns), uint32_t(ai.m_preset));
    for (const char* const each : std::span(kControls).subspan(2, 6)) std::printf(" %x", bits(its.animation.m_tree->control(StringId(each))->m_control->m04));
    std::printf("\nlayers");
    for (const ColliderRow& row : its.colliders.m_rows) std::printf(" %x", row.m_collider->m_layers);
    std::printf("\ngone");
    for (size_t i = 0; i < bombs.size(); ++i)
        if (bombs[i]->is_going) std::printf(" %zu", i);
    std::puts("");
}

void show_ring(const Machine& its, const std::vector<std::unique_ptr<CEntity>>& bombs) {
    const DiggernautRing& ring = its.ai.m_ring;
    std::printf("ring %d %x", ring.m_camera_began, bits(ring.m_lightning_clock));
    for (const auto* const each : {&ring.m_small, &ring.m_big})
        for (const bool there : each->m_there) std::printf(" %d", there);
    std::printf("\nplaces");
    for (const auto* const each : {&ring.m_small, &ring.m_big})
        for (const Vector3& at : {each->m_at, each->m_toward[0], each->m_toward[1], each->m_toward[2]}) std::printf(" %x %x %x", bits(at.x), bits(at.y), bits(at.z));
    std::printf("\nturned %x %x %d %x %x %x\ndarkens", bits(ring.m_angle), bits(ring.m_rests_for), ring.m_is_stopped, uint32_t(ring.m_lightning_step), bits(ring.m_dies_in), bits(ring.m_bursts_in));
    for (const auto* const each : {&ring.m_small, &ring.m_big})
        for (const float left : each->m_darkens_in) std::printf(" %x", bits(left));
    std::printf("\nheard %d\nbombs", ring.m_sound != 0);
    for (const CEntity* const each : ring.m_bombs) std::printf(" %td", std::ranges::find(bombs, each, &std::unique_ptr<CEntity>::get) - bombs.begin());
    std::puts("");
    for (const char* const name : {"headringsmall", "headringbig", "headringdc"}) {
        const JointControl& each = *its.animation.m_tree->control(StringId(name))->m_control;
        std::printf("%s %x", name, bits(each.m04));
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column) std::printf(" %x", bits(each.m0C.rows[row][column]));
        std::puts("");
    }
}

}  // namespace

bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3*) { return false; }
bool msr::game::matrix_of_joint(const CEntity&, const StringId& name, Matrix* out) {
    const std::string which = name.c_str();
    if (which != "small" && which != "big") return false;
    return *out = joints[which == "big"], true;
}
const StringId* msr::game::second_joint(const CEntity&) { return nullptr; }

// In place of the game's, whose start would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) {
    const auto* const at = std::ranges::find(kTags, std::string_view(tag), [](const char* each) { return std::string_view(each); });
    return at != std::end(kTags) && tags >> (at - kTags) & 1;
}
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t) {
    const char* const by = &entity == wreck_plays ? " by the wreck" : &entity == item_plays ? " by the item" : &entity == she_plays ? " by her" : "";
    if (*by && !entity.way(Way::kAnimation)) return false;
    return std::printf("plays %s %u%s\n", name, flags, by), true;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId& name) { return goes_on && name == StringId(goes_on == 1 ? "stunrelax" : "finalstun"); }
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
    std::unique_ptr<Looks> looks;
    CComponent her_moves;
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
            tags = words.next(), goes_on = int(words.next());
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
            level.m_bombs.clear(), bomb_moves.clear(), now->ai.m_ring.m_bombs.clear();
            for (auto& each : bombs) void(each.release());   // the game's list of those that go may still have them
            bombs.clear();
            for (uint32_t enabled; words.line >> std::hex >> enabled;) {
                CEntity& its = *bombs.emplace_back(std::make_unique<CEntity>());
                Bomb& moves = *bomb_moves.emplace_back(std::make_unique<Bomb>());
                moves.entity = &its, moves.is_enabled = enabled, moves.which = int(bombs.size()) - 1;
                its.ways[size_t(Way::kMovement)] = &moves;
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
        } else if (what == "end") {                  // the death's test: a level of its own, with the wall, what the level remembers and where she is to stand
            const std::string which = words.text();
            Scenario room(lists, StringId("a"), StringId("b"));
            lists.m_scenario = &room, lists.m_player_is_stepping = true;   // so that a change of hers is only asked for
            std::construct_at(&g_game->m_board);
            for (const char* const each : {"manicMinerDead", "manicMinerDisassembled"})
                if (const uint32_t is = words.next()) g_game->m_board.set(section_of_level(), StringId(each), is == 2);
            const bool there = words.next(), has_controller = words.next(), plays = words.next(), collides = words.next(), has_action = words.next();
            auto* const wreck = new CEntity;
            CManicMinerWallControllerComponent controller;
            CCharClassComponent named;
            named.name = StringId("WALLCONTROLLER"), controller.settings = &named, controller.entity = wreck;
            CAnimationComponent animation, her_animation;
            Steps item_animation;
            CCollisionComponent colliders;
            Action action(1);
            action.seconds = words.real();
            AnimationTree tree(file);
            Node node;
            node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node, node.m_playing.m28 = has_action ? &action : nullptr, node.m_playing.m10 = -5;
            auto whole = std::make_unique<AnimationTree::Named>();
            whole->nodes.push_back(&node), whole->name = StringId("FullBody");
            tree.m_animated.push_back(&node), tree.m_named.push_back(std::move(whole)), animation.m_tree = &tree;
            wreck_plays = wreck, wreck->name = StringId("LE_ManicMinerWall");
            if (has_controller) wreck->parts.append(&controller);
            if (plays) wreck->ways[size_t(Way::kAnimation)] = &animation;
            if (collides) wreck->ways[size_t(Way::kCollision)] = &colliders;
            for (const char* const name : {"manicminerarm", "collisionfall", "manicminerarm", "other"}) {
                ColliderRow& row = colliders.m_rows.emplace_back();
                row.m_name = StringId(name), row.m_collider = std::make_unique<Collider>(), row.m_collider->m_part = &colliders, row.m_collider->m_layers = uint16_t(words.next());
            }
            if (there) room.m_actors.emplace_back(wreck);
            const uint32_t she = words.next();       // 0: isn't there, 1: as the ball, 2: as herself
            const bool she_plays_any = words.next();
            LevelPoint& point = room.m_points.emplace_back();
            point.name = StringId("LM_ManicMinerBotDeath");
            for (float* const each : {&point.at.x, &point.at.y, &point.at.z, &point.angles.x, &point.angles.y, &point.angles.z}) *each = words.real();
            CEntity ball_or_her, as_there;
            CInputComponent buttons;
            CMorphBallMovement rolls;
            buttons.entity = &ball_or_her, rolls.entity = &ball_or_her, ball_or_her.name = StringId("she");
            ball_or_her.ways[size_t(Way::kInput)] = &buttons, ball_or_her.group = nullptr;
            if (she == 1) ball_or_her.ways[size_t(Way::kMorphBallMovement)] = &rolls;
            if (she_plays_any) ball_or_her.ways[size_t(Way::kAnimation)] = &her_animation;
            she_plays = &ball_or_her, lists.m_player = she ? EntityHandle(&ball_or_her) : EntityHandle();
            as_there.face(point.angles), as_there.put_at(point.at);
            const uint32_t has_item = words.next();
            CEntity sphere;
            sphere.on = false, item_plays = &sphere;
            if (has_item == 2) sphere.ways[size_t(Way::kAnimation)] = &item_animation;
            now->ai.m_power_bomb = has_item ? EntityHandle(&sphere) : EntityHandle();
            lists.m_boss = EntityHandle(&entity);
            g_game->m_change = PlayerChange::kNone, g_game->m_change_to_place = g_game->m_change_is_forced = g_game->m_change_tries_both = false, g_game->m_change_how = StandsUp::kNothing;
            buttons.m_ignores_all = which == "be";
            if (which == "apart") now->ai.falls_apart();
            else if (which == "entered") controller.entered(room);
            else now->ai.happened(int16_t(std::strtol(which.c_str(), nullptr, 16)), nullptr);
            const auto kept = [](const char* name) {
                bool is = false;
                return !g_game->m_board.get(section_of_level(), StringId(name), &is) ? 0 : is ? 2 : 1;
            };
            const auto same = [](const Vector3& one, const Vector3& other) { return bits(one.x) == bits(other.x) && bits(one.y) == bits(other.y) && bits(one.z) == bits(other.z); };
            std::printf("end %d %d machine %d boss %d ignores %d there %d asks %d %d %d %d %d item %d time %x layers", kept("manicMinerDead"), kept("manicMinerDisassembled"), controller.m_machine.get() == &entity, lists.m_boss.get() != nullptr,
                        buttons.m_ignores_all, same(ball_or_her.place.place(), as_there.place.place()) && same(ball_or_her.place.angles(), as_there.place.angles()), g_game->m_change != PlayerChange::kNone, g_game->m_change_to_place, g_game->m_change_is_forced, int(g_game->m_change_how), g_game->m_change_tries_both, sphere.on,
                        bits(node.m_playing.m10));
            for (const ColliderRow& row : colliders.m_rows) std::printf(" %s %x", row.m_name.c_str(), row.m_collider->m_layers);
            std::puts("");
            if (there) room.m_actors.pop_back();
            wreck->parts.clear(), wreck->ways = {}, ball_or_her.ways = {}, sphere.ways = {}, animation.m_tree = nullptr;
            tree.m_animated.clear(), tree.m_named.clear();
            wreck_plays = item_plays = she_plays = nullptr, now->ai.m_power_bomb = EntityHandle(), lists.m_boss = EntityHandle();
            lists.m_player = EntityHandle(player), lists.m_scenario = &level, lists.m_player_is_stepping = false;
            std::destroy_at(&g_game->m_board);
            delete wreck;
        } else if (what == "ringed") {               // after "new": the ring's test
            looks = std::make_unique<Looks>(entity);
            now->settings.m_lightning_sound_1 = StringId("spark1"), now->settings.m_lightning_sound_2 = StringId("spark2"), now->settings.m_head_turns_sound = StringId("turns");
            for (size_t i : {0, 1}) static_cast<CBoneControl*>(now->animation.m_tree->m_controls[i].get())->m_joint = StringId(i ? "big" : "small");
        } else if (what == "effects") {
            const uint32_t there = words.next(), on = words.next();
            now->sounds.are_heard = words.next();
            for (float* const its : {now->ai.m_own_light, now->ai.m_own_ring_light})
                for (int i = 0; i < 4; ++i) its[i] = words.real();
            looks->effects.m_kept.clear();
            for (size_t i = 0; i < std::size(kEffects); ++i) {
                if (!(there >> i & 1)) continue;
                auto* const its = new HeldEffect;
                auto& object = static_cast<EffectInPass&>(its->m_object);
                object.m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));   // without any particles
                object.m_on = on >> i & 1, object.m_first = false;
                looks->effects.m_kept.push_back({.m_effect = its, .m_name = StringId(kEffects[i])});
            }
        } else if (what == "joints") {
            const auto read = [&words](Matrix& its) {
                its = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
                for (int i = 0; i < 12; ++i) its.rows[i / 4][i % 4] = words.real();
            };
            read(joints[0]), read(joints[1]);
            for (const char* const name : {"headringsmall", "headringbig"}) read(now->animation.m_tree->control(StringId(name))->m_control->m0C);
            now->animation.m_tree->control(StringId("headringdc"))->m_control->m04 = words.real();
        } else if (what == "ring") {
            DiggernautRing& ring = now->ai.m_ring;
            ring.m_camera_began = words.next(), ring.m_lightning_clock = words.real(), ring.m_lightning_step = int32_t(words.next());
            for (auto* const each : {&ring.m_small, &ring.m_big})
                for (bool& there : each->m_there) there = words.next();
            ring.m_angle = words.real(), ring.m_rests_for = words.real(), ring.m_is_stopped = words.next(), ring.m_dies_in = words.real(), ring.m_bursts_in = words.real();
            for (auto* const each : {&ring.m_small, &ring.m_big})
                for (float& left : each->m_darkens_in) left = words.real();
        } else if (what == "depth") {
            player->place.put_at({0, 0, words.real()});
        } else if (what == "laid") {
            CEntity& bomb = *bombs[words.next()];
            now->ai.bomb_laid(bomb);
            const Vector3 at = bomb.place.place();
            std::printf("lies %x %x %x\n", bits(at.x), bits(at.y), bits(at.z));
        } else if (what == "event") {
            const auto kind = int16_t(words.next());
            player->ways[size_t(Way::kSamusMovement)] = words.next() ? &her_moves : nullptr;
            player->place.put_at({words.real(), 0, player->place.place().z}), player->face({0, 0, 0});
            now->ai.happened(kind, nullptr);
            player->ways[size_t(Way::kSamusMovement)] = nullptr;
            if (const Vector3 now_at = player->place.angles(); now_at.y != 0) std::printf("faces %x %x %x\n", bits(now_at.x), bits(now_at.y), bits(now_at.z));
        } else if (what == "broken") {
            const char* const heads[] = {"C01_Head_Ch", "C01_HeadBroken_Ch", "C02_HeadCore_Ch"};
            CFXComponent effects;
            CModelUpdaterComponent model;
            auto* const object = new ModelObject;    // these stay to the end
            for (const char* const each : heads) object->m_ids.push_back({StringId(each)}), object->m_ids.back().m_shown = object->m_ids.size() == 1;
            model.m_held = new HeldModel, model.m_held->m_object.m_item->m_drawn = object;
            CCharClassEnemyLifeComponent settings;
            effects.entity = model.entity = &entity;
            now->ai.m_lost_left = words.next(), now->ai.m_lost_right = words.next();
            const uint32_t has_model = words.next(), has_effects = words.next();
            settings.m_flash_for = words.real();
            CCharClassComponent* const before = std::exchange(now->life.settings, &settings);
            CComponent* const ways[] = {entity.way(Way::kFX), entity.way(Way::kModelUpdater)};
            entity.ways[size_t(Way::kFX)] = has_effects ? &effects : nullptr, entity.ways[size_t(Way::kModelUpdater)] = has_model ? &model : nullptr;
            const bool was_on = std::exchange(entity.on, true), waited = std::exchange(entity.waits_for_group, false);
            now->ai.happened(70, nullptr);
            entity.on = was_on, entity.waits_for_group = waited;
            entity.ways[size_t(Way::kFX)] = ways[0], entity.ways[size_t(Way::kModelUpdater)] = ways[1];
            now->life.settings = before, now->ai.m_lost_left = now->ai.m_lost_right = false;
            std::printf("broken");
            for (const ObjectMeshId& each : object->m_ids) std::printf(" %d", each.m_shown);
            std::printf(" flashes %x\n", bits(effects.m_struck_left));
        } else if (what == "died") {
            now->ai.died(Hit{});
        } else if (what == "shown") {
            show(*now, bombs), show_ring(*now, bombs), looks->show();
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
