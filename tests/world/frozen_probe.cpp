// The part of a creature that freezes on the requests of tests/world/frozen.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part,
// and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/behaviors.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_pieces.h"
#include "game/world/frozen_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

std::set<std::string> tags, actions;             // of the action at play, and those that its file has
const ActionCall::Span kSpan;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

template <class Movement> struct Moves : Movement {
    void turned_on() override { std::puts("moves"); }
    void turned_off() override { std::puts("stops"); }
    void air_changed() override { std::puts("falls"); }
};
// Which action ends which tag, the test says.
struct Ends : CSetEndAnimAction {
    const char* end_action() const override { return action.c_str(); }
    const char* allowed_by() const override { return tag.c_str(); }
    std::string action, tag;
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return number(next()); }
    std::string text() {
        std::string its;
        line >> its;
        for (char& letter : its) if (letter == '~') letter = ' ';
        return its == "-" ? "" : its;
    }
    void texts(std::set<std::string>& all) {
        all.clear();
        for (std::string each = text(); each != "."; each = text()) all.insert(each);
    }
};

}  // namespace

// In place of the game's, which would need an actor file.
bool msr::game::action_has(const CEntity& of, const char* tag) { return of.way(Way::kAnimation) && tags.contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return tags.contains(tag) ? &kSpan : nullptr; }
bool msr::game::has_action(const CEntity& of, const char* name) { return of.way(Way::kAnimation) && actions.contains(name); }
bool msr::game::plays_action(const CEntity& of, const char* name) {
    const CAnimationComponent* const its = animation_of(of);
    if (its)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28 && node->m_playing.m28->name == StringId(name)) return true;
    return false;
}
bool msr::game::start_action(const CEntity& of, const char* name, uint32_t flags, int32_t frame) { return of.way(Way::kAnimation) && (std::printf("starts '%s' %x %d\n", name, flags, frame), !tags.contains("Refuses")); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

void msr::game::fly_off_in_pieces(const CEntity&, const StringId& actor, int count, const Vector3& least, const Vector3& most) {
    std::printf("pieces %s %d", actor.c_str(), count);
    for (const Vector3& each : {least, most}) std::printf(" %x %x %x", std::bit_cast<uint32_t>(each.x), std::bit_cast<uint32_t>(each.y), std::bit_cast<uint32_t>(each.z));
    std::printf("\n");
}

// Without files: a model of ice that shows nothing.
HeldModel::~HeldModel() = default;
void HeldModel::show_part(const StringId&, bool) {}
HeldModel* msr::game::make_held_model(const StringId& model, const StringId&) { return model == StringId("broken") ? nullptr : new HeldModel; }
HeldModel* msr::game::hold_model(resource::Resource*) { return nullptr; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity& entity = *new CEntity;                  // all of these stay to the end
    CEntity& other = *new CEntity;
    entity.place.move_to({3, 4, 5});
    CCharClass& creature = *new CCharClass;
    ScenarioEntities* const group = reinterpret_cast<ScenarioEntities*>(&other);   // only whether there is one counts
    entity.actor_class = &creature;
    CCharClassFrozenComponent& settings = *new CCharClassFrozenComponent;
    CCharClassAIComponent& minds = *new CCharClassAIComponent;
    CAIComponent& ai = *new CAIComponent;
    ai.take_settings(&minds, false);
    CCharClassEnemyMovement& how_it_moves = *new CCharClassEnemyMovement;
    auto& any_moves = *new Moves<CEnemyMovement>;
    auto& side_moves = *new Moves<CSideEnemyMovement>;
    any_moves.its = side_moves.its = &how_it_moves;
    CEnemyLifeComponent& life = *new CEnemyLifeComponent;
    CCollisionComponent& colliders = *new CCollisionComponent;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CAnimationComponent& animation = *new CAnimationComponent;
    SoundsNoted& sounds = *new SoundsNoted;
    AnimationTree& tree = *new AnimationTree(*new AnimationTreeFile(StringId("made up")));
    CAnimatedNode* const nodes[] = {new CAnimatedNode, new CAnimatedNode};
    Action* const plays[] = {new Action(1), new Action(1)};
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->name = StringId("FullBody");
    for (int i = 0; i < 2; ++i) {
        nodes[i]->m_tree = &tree, nodes[i]->m_playing.m30 = nodes[i];
        tree.m_animated.push_back(nodes[i]), whole->nodes.push_back(nodes[i]);
    }
    tree.m_named.push_back(std::move(whole));
    animation.m_tree = &tree;
    auto& file = *new ActionGroup(StringId("Default"));
    auto& set = *new ActionSet(StringId("FullBody"), 1, &file);
    Action& thaws = *new Action(1);
    set.actions.add(StringId("unfreeze"), &thaws), file.sets.add(StringId("FullBody"), &set);
    for (CComponent* const each : {static_cast<CComponent*>(&any_moves), static_cast<CComponent*>(&side_moves), static_cast<CComponent*>(&ai), static_cast<CComponent*>(&life),
                                   static_cast<CComponent*>(&colliders), static_cast<CComponent*>(&model), static_cast<CComponent*>(&animation)})
        each->entity = &entity;
    ModelObject& looks = *new ModelObject;            // of three materials, the last two with names
    static resource::ModelMaterial from[3]{};
    from[0].name = "body", from[1].name = "Extra", from[2].name = "eyes";
    for (resource::ModelMaterial& each : from) each.shader = "";
    static const Texture* const kNoPictures[3]{};
    looks.m_materials.reserve(3);
    for (const resource::ModelMaterial& each : from) looks.m_materials.emplace_back(each, kNoPictures);
    looks.m_material_animations.resize(3);
    looks.m_skeleton.reset(static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton))));   // of one joint, and no file
    looks.m_skeleton->m_joints.resize(1), looks.m_skeleton->m_settled = true;
    Joint& joint = looks.m_skeleton->m_joints[0];
    joint.m_in_model = {{{0.6f, -0.8f, 0, 10}, {0.8f, 0.6f, 0, 20}, {0, 0, 1, 30}, {0, 0, 0, 1}}};
    model.m_held = new HeldModel;
    model.m_held->m_object.m_item->m_drawn = &looks;
    g_frame_drawing = new FrameDrawing;
    g_frame_drawing->m_scene = new Scene;
    for (float* each = &CTunableFrozenComponent::s_tunable.default_color_r; each <= &CTunableFrozenComponent::s_tunable.default_color_a; ++each) *each = 0;
    std::unique_ptr<CFrozenComponent> part;
    CEnemyMovement* moves = &any_moves;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        colliders.m_action_takes_out = false;
        crt::seed_random(5);
        const int32_t first = crt::random();
        crt::seed_random(5);
        if (what == "first") {
            std::printf("%d\n.\n", first), std::fflush(stdout);
            continue;
        }
        if (what == "new") {
            part = std::make_unique<CFrozenComponent>();
            part->entity = &entity, part->settings = &settings;
            moves = &any_moves, moves->is_enabled = moves->in_air = false, model.m_shakes_for = model.m_shakes_by = model.m_since_shake = 0;
            entity.place.take_angles({0, 0, 0});
            for (CAnimatedNode* const node : nodes) node->m_playing.m04 = node->m_playing.m10 = 0;
            creature.name = StringId(words.text().c_str());
            part->m_restores_action = words.next(), settings.m_absorbs_ice = words.next(), settings.m_goes_to_pieces = words.next(), settings.m_thaws_by_action = words.next();
            settings.m_keeps_damage = words.next(), settings.m_shakes_for = words.real(), settings.m_shakes_by = words.real();
            for (float* each = &CTunableFrozenComponent::s_tunable.charged_color_r; each <= &CTunableFrozenComponent::s_tunable.spider_impulse_damage_factor; ++each) *each = words.real();
            settings.m_ice_scale = words.real(), settings.m_ice_model = StringId(words.text().c_str()), settings.m_charged_ice_model = StringId(words.text().c_str());
            settings.m_extra_material = StringId(words.text().c_str());
            for (float* each = &settings.m_extra_charged_color_r; each <= &settings.m_extra_usual_color_acc1; ++each) *each = words.real();
            for (uint32_t i = 0; i < 9; ++i) looks.set_mix_color(i / 3, i % 3, {0.5f, 0.5f, 0.5f, 0.5f});
        } else if (what == "around") {
            const uint32_t how = words.next();
            moves = how & 8 ? static_cast<CEnemyMovement*>(&side_moves) : &any_moves;
            entity.ways = {};
            entity.ways[size_t(Way::kFrozen)] = part.get(), entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kAudio)] = &sounds;
            if (how & 1) entity.ways[size_t(Way::kAnimation)] = &animation;
            if (how & 2) entity.ways[size_t(Way::kMovement)] = moves;
            if (how & 2 && how & 16) entity.ways[size_t(Way::kEnemyMovement)] = moves;
            if (how & 32) entity.ways[size_t(Way::kLife)] = &life;
            if (how & 128) entity.ways[size_t(Way::kCollision)] = &colliders;
            if (how & 256) entity.ways[size_t(Way::kModelUpdater)] = &model;
            moves->in_air = how & 4, moves->is_enabled = how & 0x4000;
            life.m_state = how & 64 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            entity.on = how & 512, entity.waits_for_group = how & 1024, entity.group = how & 0x8000 ? group : nullptr, part->is_enabled = how & 2048;
            joint.m_name = StringId(how & 0x10000 ? "DC_Ice" : "DC_Root");
            model.m_pass = int32_t(how >> 17 & 3) - 1;
            how_it_moves.moves_when_frozen = how & 4096;
            minds.m_follows = how & 8192 ? CCharClassAIComponent::Follows::kWalls : CCharClassAIComponent::Follows::kNothing;
            const float x = words.real(), y = words.real(), z = words.real();
            entity.place.take_angles({x, y, z});
            model.m_shakes_for = words.real(), model.m_shakes_by = 0, model.m_since_shake = 5;
            words.texts(tags), words.texts(actions);
            animation.m_actions = actions.contains("unfreeze") ? &file : nullptr, thaws.seconds = words.real();
            for (int i = 0; i < 2; ++i) {
                nodes[i]->m_runs = words.next();
                plays[i]->name = StringId(words.text().c_str()), plays[i]->m04 = uint8_t(words.next()), plays[i]->seconds = words.real(), plays[i]->frames = 1000;
                nodes[i]->m_playing.m28 = plays[i]->name.empty() ? nullptr : plays[i];
                nodes[i]->m_playing.m10 = words.real(), nodes[i]->m94 = StringId(words.text().c_str());
                nodes[i]->m_playing.m04 = 7, nodes[i]->m_playing.m14 = 11 + i;
            }
        } else if (what == "poke") {
            part->m_state = CFrozenComponent::State(words.next()), part->m_for = words.real(), part->m_was_charged = words.next();
            part->m_thaw_seconds = words.real(), part->m_seconds_charged = words.real(), part->m_seconds = words.real();
        } else if (what == "hit") {
            Hit hit;
            hit.m_damage = words.real(), hit.m_kinds = words.next(), hit.m_by = words.next() ? &other : nullptr;
            const HitResult result = part->hit(hit);
            if (std::exchange(colliders.m_action_takes_out, false)) std::puts("colliders");
            std::printf("answers %d %x %d %d %d\n", int(result), bits(hit.m_damage), hit.m_without_action, hit.m_without_reaction, hit.m_without_turn);
        } else if (what == "frozen?") {
            CIsFrozen node;
            node.m_entity = &entity;
            std::printf("holds %d\n", node.holds());
        } else if (what == "sets" || what == "ends") {
            CSetAnimAction sets;
            Ends ends;
            animation.m_place = words.next();
            sets.m_forced = ends.m_forced = words.next(), sets.m_waits_for_end = ends.m_waits_for_end = words.next(), sets.m_waits_if_frozen = ends.m_waits_if_frozen = words.next();
            sets.m_goes_on_from = ends.m_goes_on_from = words.next(), sets.m_updates_model = words.next(), ends.action = words.text(), sets.m_action = StringId(ends.action.c_str());
            if (what == "ends") ends.tag = words.text();
            else sets.m_least_suffix = int32_t(words.next()), sets.m_most_suffix = int32_t(words.next());
            CBaseAction& node = what == "ends" ? static_cast<CBaseAction&>(ends) : sets;
            node.m_entity = &entity;
            node.begin();
            for (int i = 0; i < 2; ++i) std::printf("runs %d\n", int(node.run(0)));
            std::printf("node %d %d\n", what == "ends" ? ends.m_started : sets.m_started, sets.m_suffix);
        } else if (what == "step") {
            part->step(words.real());
        } else if (what == "flash") {
            part->flash(words.real());
        } else if (what == "away") {
            part->put_away();
        } else if (what == "off") {
            part->turned_off();
        } else if (what == "renew") {
            part->renew();
        } else if (what == "begins") {
            part->pre_begin_play();
        }
        if (colliders.m_action_takes_out) std::puts("colliders");
        std::printf("drew %d gone %d\n", crt::random() != first, entity.is_going);
        if (entity.is_going) game_entities().m_going.clear(), entity.is_going = false;
        const CFrozenComponent& p = *part;
        std::printf("part %d %x %x %x %x %d '%s' %x\n", int(p.m_state), bits(p.m_for), bits(p.m_thaw_seconds), bits(p.m_seconds_charged), bits(p.m_seconds), p.m_was_charged,
                    p.m_action_before.c_str(), bits(p.m_seconds_before));
        const Vector3 angles = entity.place.angles();
        std::printf("around %d %d %x %x %x model %x %x %x\n", moves->is_enabled, moves->in_air, bits(angles.x), bits(angles.y), bits(angles.z), bits(model.m_shakes_for), bits(model.m_shakes_by),
                    bits(model.m_since_shake));
        std::printf("look %x %x", bits(p.m_flash_left), bits(p.m_extra_cover));
        for (const auto* const color : {&p.m_color, &p.m_extra_color}) for (const float each : color->of) std::printf(" %x", bits(each));
        for (const Material& each : looks.m_materials) for (uint32_t i = 0; i < 12; ++i) std::printf(" %x", bits(each.m_mix[i / 4][i % 4]));
        std::puts("");
        for (const HeldModel* const ice : p.m_ice) {
            if (!ice) {
                std::puts("no ice");
                continue;
            }
            ObjectPlace place = ice->m_object.m_place;
            const Vector3 at = place.place(), turned = place.angles(), size = place.scale();
            std::printf("ice %x %x %x %x %x %x %x\n", bits(at.x), bits(at.y), bits(at.z), bits(turned.z), bits(size.x), ice->m_object.m_on, ice->m_object.m_shown);
        }
        std::printf("passes");
        for (const ScenePass* const pass : g_frame_drawing->m_scene->m_passes) std::printf(" %u", uint32_t(pass->m_objects.size()));
        std::puts("");
        std::printf("nodes");
        for (const CAnimatedNode* const node : nodes) std::printf(" %x %x", bits(node->m_playing.m04), bits(node->m_playing.m10));
        std::puts("");
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
