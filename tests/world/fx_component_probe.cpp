// Our effects of an entity, told what to do by tests/world/fx_component.py: a letter and four numbers for each step, then what the step needs. An event gets a length and a text back: the effects that it shows, numbers
// as their bits.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/data/file_reader.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/skeleton.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/world/ability_component.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#define private public                               // how it gets cold is asked for by itself
#include "game/world/frozen_component.h"
#undef private

using namespace said_shapes;

namespace {

enum Has : uint32_t { kModel = 2, kShown = 4, kGoing = 8, kHasJoint = 16, kLevel = 32, kForIce = 64 };

struct Taken {
    std::string name;
    std::unique_ptr<HeldEffect> held;
    bool begun = false, was_along = false;
};
std::vector<Taken> effects;
struct Cover {
    std::string name;
    HeldEffect* held;                                // it stays to the end
};
std::vector<Cover> covers;                           // the first is what all share who were hurt
constexpr float kBefore = 5.0f;                      // what the clock of a material's animation says until it begins anew

// Of its file it has a material, as what it lies on is asked for, and one animation with a clock.
struct Clock : MaterialAnimation {
    explicit Clock(const resource::ModelMaterialAnimation& from) : MaterialAnimation(from) { m_time = kBefore; }
    void step(float) override {}
};
HeldEffect* cover(const std::string& name, bool in_pass) {
    static auto& material = *static_cast<Material*>(std::calloc(1, sizeof(Material)));
    static const auto& from = *static_cast<const resource::ModelMaterialAnimation*>(std::calloc(1, sizeof(resource::ModelMaterialAnimation)));
    auto* const held = new HeldEffect(std::make_unique<CoverInPass>(), HeldEffect::kCover);
    CoverItem& its = held->m_object.cover()->m_item;
    its.m_model = std::make_unique<ModelObject>();
    its.m_model->m_material_animations.push_back(std::make_unique<Clock>(from));
    its.m_cover.m_material = &material, its.m_cover.m_color[3] = 1.0f;
    put_in_pass(held->m_marks, held->m_object, in_pass ? kPassWorld : -1);
    covers.push_back({name, held});
    return held;
}
std::string went;                                    // what became of those that nobody keeps any more

template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}
std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}

// An entity with a model of one joint. It stays to the end.
struct Someone {
    CEntity entity;
    CModelUpdaterComponent model;
    Joint* joint = nullptr;
    Someone() {
        auto* const object = new ModelObject;
        object->m_skeleton.reset(static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton))));   // it is made from a file otherwise
        object->m_skeleton->m_joints = std::vector<Joint>(1);
        object->m_skeleton->m_settled = true;
        joint = &object->m_skeleton->m_joints[0];
        for (const char* const part : {"C01_Body_Ch", "C01_Chest_Ch"}) object->m_ids.push_back({StringId(part)});
        model.m_held = new HeldModel;
        model.m_held->m_object.m_item->m_drawn = object;
    }
    void stand(uint32_t how, float drift, const std::array<Matrix, 3>& places) {
        entity.place = {}, entity.place.m_matrix = places[0], entity.place.m_known = 6;   // its angles are worked out
        entity.is_going = how & kGoing, entity.drift_factor = drift;
        entity.ways[size_t(Way::kModelUpdater)] = how & kModel ? &model : nullptr;
        ModelInPass& object = model.m_held->m_object;
        object.m_place = {}, object.m_place.take_matrix(places[1]), object.m_shown = how & kShown;
        object.m_item->m_place = {}, object.m_item->m_place.take_matrix(places[2]);   // whose own place is 0, 0, 0 in it
        joint->m_name = StringId(!(how & kHasJoint) ? "another" : how & kForIce ? "DC_Ice" : "DC_Joint");
    }
};

void say_effects() {
    for (Taken& each : effects) {
        EffectObject& object = each.held->m_object;
        said += each.name;
        if (each.was_along |= each.held->m_attachment.m_carrier != nullptr) {
            said += " along";
            for (const auto& row : object.m_place.m_matrix.rows)
                for (const float number : row) say(number);
            const Vector3& scale = object.m_place.m_scale;
            say(scale.x, scale.y, scale.z);
            said += "\n";
            continue;
        }
        const Vector3 place = object.m_place.place(), angles = object.m_place.angles(), scale = object.m_place.scale();
        for (const Vector3& v : {place, angles, scale}) say(v.x, v.y, v.z);
        say(object.m_with_scene, object.m_least_speed, object.m_on);
        said += each.begun ? "\n" : " not begun\n";
    }
}

// What it is told, how it fades, how often it lies on a model, whether it is in a pass, and whether it has begun anew since the last time.
void say_cover(HeldEffect* held) {
    if (!held) return void(said += "none\n");
    const auto at = std::ranges::find(covers, held, &Cover::held);
    CoverInPass& its = *held->m_object.cover();
    float& clock = its.m_item.m_model->m_material_animations[0]->m_time;
    said += at->name;
    for (const bool flag : {its.m_on, its.m_shown, its.m_can_be_unseen, its.m_off_after_fade, its.m_with_scene, (held->m_marks & kNoPass) != kNoPass, clock == 0.0f}) said += flag ? " 1" : " 0";
    clock = kBefore;
    said += " " + std::to_string(its.m_item.m_cover.m_covered.size());
    for (const CoveredModel& each : its.m_item.m_cover.m_covered) said += "/", said += each.m_part.c_str();
    say(its.m_fade_to, its.m_fade_seconds, its.m_fade_left, its.m_fade_from, its.m_least_speed, its.m_item.m_cover.m_color[3]);
    said += "\n";
}

// The two materials that it dissolves in, and whether it is lit up as one that was hurt.
void say_lit(const CFXComponent& part) {
    said += "dissolves ", say_cover(part.m_dissolving);
    said += "and ", say_cover(part.m_dissolving_too);
    said += "hurt", say(part.m_hurt_left), said += part.m_hurt_model ? " 1 " : " 0 ", say_cover(covers[0].held);
    said += "loses", say(part.m_loss_in), said += part.m_loss_model ? " 1 weak" : " 0 weak", say(part.m_weak_in), said += "\n";
    said += "struck", say(part.m_struck_for, part.m_struck_in, part.m_struck_left), said += part.m_struck_model ? " 1\n" : " 0\n";
    for (int i = 1; i < 4; ++i) said += "in ", say_cover(covers[i].held);
}

// Those that the part keeps, in its order, with what was done to each since the last time; and what became of others.
void say_kept(CFXComponent& part) {
    said += went, went.clear();
    for (const CFXComponent::Kept& each : part.m_kept) {
        EffectObject& object = each.m_effect->m_object;
        auto* const particles = dynamic_cast<EffectInPass*>(&object);
        said += each.m_name.c_str();
        if (object.cover()) {
            for (const bool flag : {each.m_was_on, each.m_was_shown, each.m_lasts, each.m_starts_off}) said += flag ? " 1" : " 0";
            said += " ", say_cover(each.m_effect);
            continue;
        }
        for (const bool flag : {each.m_was_on, each.m_was_shown, each.m_lasts, each.m_starts_off, object.m_on, object.m_shown, particles && particles->m_first, particles && particles->m_off_at_end, object.m_can_be_unseen, object.m_off_after_fade,
                                particles && particles->m_item->effect()->m_emits, each.m_effect->m_attachment.m_carrier != nullptr})
            said += flag ? " 1" : " 0";
        const Vector3 scale = each.m_effect->m_attachment.m_carrier ? object.m_place.m_scale : object.m_place.scale();   // of what goes along as it is kept, worked out or not
        say(scale.x, scale.y, scale.z);
        say(object.m_fade_to, object.m_fade_seconds, object.m_fade_left, object.m_fade_from);
        if (!each.m_effect->m_attachment.m_carrier)
            for (const Vector3& v : {object.m_place.place(), object.m_place.angles()}) say(v.x, v.y, v.z);
        said += "\n";
        if (particles) particles->m_first = false;
    }
    say_lit(part);
}

void went_away(HeldEffect* effect, const char* how) {
    for (const Taken& each : effects)
        if (each.held.get() == effect) went += how + each.name + "\n";
    for (const Cover& each : covers)
        if (each.held == effect) went += how + each.name + "\n";
}

}  // namespace

namespace msr::game {   // in place of src/game/graphics/shared_effects.cpp

EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::take(const StringId& name, bool made_ahead, EffectKind kind) {
    if (kind == EffectKind::kCover) return cover(name.c_str(), true);
    if (kind == EffectKind::kModel) {                                         // it stands where it is made
        Taken& its = effects.emplace_back(name.c_str() + std::string(" model"), std::make_unique<HeldEffect>(std::make_unique<ModelEffectInPass>(), HeldEffect::kModel));
        its.held->m_marks = kNoPass;
        return its.held.get();
    }
    Taken& its = effects.emplace_back(name.c_str() + std::string(made_ahead ? "" : " its own"), std::make_unique<HeldEffect>());
    its.held->m_marks = kNoPass;
    EffectObject& object = its.held->m_object;
    object.m_place.put_at({1, 2, 3}), object.m_place.take_angles({0.5f, 0.25f, 0.125f}), object.m_place.take_scale({2, 2, 2});
    static_cast<EffectInPass&>(object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));   // without any particles; it stays
    return its.held.get();
}
HeldEffect* SharedEffects::make_cover(const StringId& name, bool in_pass) { return cover(name.c_str(), in_pass); }
HeldEffect* SharedEffects::hurt_cover() { return covers[0].held; }
HeldEffect* SharedEffects::loss_cover(bool from_right) { return covers[from_right ? 3 : 2].held; }
HeldEffect* SharedEffects::struck_cover() { return covers[1].held; }
void SharedEffects::begin(HeldEffect* effect) { effect->set_on(true), let_fly(effect); }
void SharedEffects::let_fly(HeldEffect* effect) {
    for (Taken& each : effects)
        if (each.held.get() == effect) each.begun = true;
    went_away(effect, "flies ");
}
void SharedEffects::give_back(HeldEffect* effect) { went_away(effect, "is given back "), end_following(*effect); }
HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale) {
    HeldEffect* const its = take(name);
    EffectObject& object = its->m_object;
    object.set_place(place), object.set_angles(angles), object.set_scale(scale), object.m_with_scene = speed != 1.0f, object.m_least_speed = speed;
    begin(its);
    return its;
}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects its;
    return its;
}
void end_shared_effects() {}

}  // namespace msr::game

int main() {
    build_classes();
    lua::g_state = luaL_newstate();
    lua_newtable(lua::g_state);
    lua_pushcclosure(lua::g_state, [](lua_State*) { return went += "script fxcallbacks.OnPlayerChange\n", 0; }, 0);
    lua_setfield(lua::g_state, -2, "OnPlayerChange");
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "fxcallbacks");
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_frame_drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));   // one pass, which nothing draws
    g_frame_drawing->m_scene = static_cast<Scene*>(std::calloc(1, sizeof(Scene)));
    auto* const pass = static_cast<ScenePass*>(std::calloc(1, sizeof(ScenePass)));
    new (&pass->m_objects) List<PassObject*>{0x200, 0x20}, new (&g_frame_drawing->m_scene->m_passes) List<ScenePass*>;
    g_frame_drawing->m_scene->m_passes.append(pass);
    std::unique_ptr<LevelShapes> level;
    std::vector<Collider*> all;
    auto& who = *new std::array<Someone, 3>;       // the one with the effects, the player, and another
    who[2].entity.name = StringId("other");
    game_entities().m_stepped.add(StringId("other"), &who[2].entity);
    game_entities().m_player = EntityHandle(&who[1].entity);
    game_entities().m_first_player = EntityHandle(&who[0].entity);
    static CAbilityComponent abilities;                      // of who plays; it stays to the end
    static CCharClassComponent of_abilities;
    of_abilities.name = StringId("ABILITY"), abilities.settings = &of_abilities, who[1].entity.parts.append(&abilities);
    std::unique_ptr<CFXComponent> part;
    CCharClassComponent settings;
    std::vector<std::unique_ptr<PartCall>> told;
    CAnimationComponent animation;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end
    CAnimatedNode& node = *new CAnimatedNode;
    tree.m_animated.push_back(&node), node.m_runs = true, animation.m_tree = &tree;
    who[0].entity.ways[size_t(Way::kAnimation)] = &animation;
    std::deque<Action> actions;
    struct Life : CLifeComponent {
        HitResult hit(Hit&) override { return HitResult::kNothing; }
    } life;
    life.entity = &who[0].entity;
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        Collider* const c = step.which < all.size() ? all[step.which] : nullptr;
        said.clear();
        switch (step.what) {
            case 'f':                                        // the level's two files
                all.clear();
                level = std::make_unique<LevelShapes>();
                if (!level->read_walls(bytes(step.a)) || !level->read_cameras(bytes(step.b))) return 1;
                for (ColliderRow& row : level->m_walls) all.push_back(row.m_collider.get());
                continue;
            case 'k': bytes(step.a), level->use_walls(StringId("collision")); continue;
            case 'p': c->m_place = read_one<Matrix>(), c->m_bounds_are_old = true; continue;
            case 't': c->m_in_tree = step.a != 0; continue;
            case 'c': if (const float by = read_one<float>(); c->m_shape) c->m_shape->scale(by); continue;
            case 'a': level->m_space.add(*c); continue;
            case 's': level->m_space.sort(); continue;
            case 'N': {                                      // a new part. which: it is told to dissolve, by the texts
                part.reset();
                covers.clear();
                cover("hurt", true), cover("struck", true), cover("loss", true), cover("loss from the right", true);
                part = std::make_unique<CFXComponent>();
                node.m_playing.m28 = nullptr;
                part->entity = &who[0].entity, part->settings = &settings;
                who[2].entity.ways[size_t(Way::kFX)] = part.get();
                who[0].entity.on = false;
                who[0].entity.ways[size_t(Way::kLife)] = nullptr;
                went.clear();
                const auto texts = bytes(step.a);
                if (!step.which) continue;
                FunctionCall given;
                given.function = StringId("InitDisolveFX"), given.m30 = true;
                if (!texts.empty()) given.arguments.write(texts.data(), step.a);
                given.arguments.move_to(0);
                if (part->call(given) != 1) return 1;
                continue;
            }
            case 'S':                                        // how all three are and stand
                for (Someone& each : who) each.stand(step.which, std::bit_cast<float>(step.a), read_one<std::array<Matrix, 3>>());
                g_level_shapes = step.which & kLevel ? level.get() : nullptr;
                continue;
            case 'C': {                                      // which: from a file, 1, and it lasts, 2. a: how long the function's name is, and b: its arguments
                const auto function = bytes(step.a), given = bytes(step.b);
                PartCall& its = *told.emplace_back(std::make_unique<PartCall>());
                its.lasts = step.which & 2;
                its.arguments = std::make_unique<NamedValues>();
                data::FileReader from(given);
                its.arguments->read(from, false);
                its.call.function = StringId(reinterpret_cast<const char*>(function.data()));
                its.call.arguments.write(its.arguments->values()), its.call.arguments.move_to(0);
                its.call.from = step.which & 1 ? &its : nullptr, its.call.m30 = true;
                if (its.call.function == StringId("SetAllEffectsActive")) part->set_all_active(its.call.arguments);
                else if (its.call.function == StringId("SetEffectActive")) part->set_active(its.call.arguments);
                else if (its.call.function == StringId("SetEffectEnabled")) part->set_enabled(its.call.arguments);
                else part->call(its.call);
                say_kept(*part);
                break;
            }
            case 'H': {                                      // an event, as E, for those that it keeps
                const auto given = bytes(step.a);
                data::FileReader from(given);
                NamedValues values;
                values.read(from, false);
                part->happened(static_cast<int16_t>(step.which), values);
                say_kept(*part);
                break;
            }
            case 'W':                                        // a: is it in play, which `on` alone says here. Then it is turned on or off, put away, renewed, stepped, or nothing. b: whether it is seen, or its effects are alive
                who[0].entity.on = step.a != 0, who[0].entity.waits_for_group = false;
                for (const CFXComponent::Kept& each : part->m_kept)
                    if (ParticleSystem* const its = each.m_effect->m_object.particles()) its->m_alive = step.b != 0;
                if (step.which == 'Y') part->entered(*static_cast<ScenarioEntities*>(nullptr));
                if (step.which == 'B') abilities.m_disabled_for = float(step.b) - 1, part->begins_to_play(&who[2].entity);
                if (step.which == 'C') {                     // it freezes, or is frozen anew
                    CFrozenComponent ice;
                    ice.entity = &who[0].entity;
                    who[0].entity.ways[size_t(Way::kFX)] = part.get();
                    ice.begin_cold();
                    who[0].entity.ways[size_t(Way::kFX)] = nullptr;
                }
                if (step.which == 'I') part->turned_on();
                if (step.which == 'O') part->turned_off();
                if (step.which == 'A') part->put_away();
                if (step.which == 'R') part->renew();
                if (step.which == 'V') part->set_visible(step.b != 0);
                if (step.which == 'S') part->step(0.25f);
                if (step.which == 'S')                       // as if each that is on had faded halfway by itself
                    for (const Cover& each : covers)
                        if (each.held->m_object.m_on) each.held->m_object.cover()->m_item.m_cover.m_color[3] = each.held->m_object.m_alpha = 0.5f;
                say_kept(*part);
                break;
            case 'F':                                        // she loses Aeion. which: anew, a: how soon it is seen, b: to which side
                part->show_loss(std::bit_cast<float>(step.a), {std::bit_cast<float>(step.b), 0.5f, 0.25f}, step.which != 0);
                say_kept(*part);
                break;
            case 'K':                                        // it was struck. which: seen in any case, or 2: no longer, a: for how long, b: how soon
                if (step.which == 2) part->end_struck();
                else part->show_struck(std::bit_cast<float>(step.a), std::bit_cast<float>(step.b), step.which != 0);
                say_kept(*part);
                break;
            case 'Q':                                        // her abilities are gone, or are back
                if (step.which) part->show_weak(std::bit_cast<float>(step.a));
                else part->end_weak();
                say_kept(*part);
                break;
            case 'T': {                                      // another action. which: it switches effects, by the names in what follows
                const auto given = bytes(step.a);
                node.m_playing.m28 = nullptr;
                if (!step.which) continue;
                data::FileReader from(given);
                ActionCall& call = actions.emplace_back(0u).calls.emplace_back();
                call.name = StringId("FX Control"), call.whole = true;
                call.spans.emplace_back().arguments = std::make_unique<NamedValues>();
                call.spans[0].arguments->read(from, false);
                node.m_playing.m28 = &actions.back();
                continue;
            }
            case 'D':                                        // its life part: none, in play, dead, or not in play
                life.is_enabled = step.which != 3, life.m_state = step.which == 2 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
                who[0].entity.ways[size_t(Way::kLife)] = step.which ? &life : nullptr;
                continue;
            case 'O': part->turned_off(); continue;
            case 'A': part->put_away(); continue;
            case 'V': part->set_visible(step.a != 0); continue;
            case 'E': {
                const auto given = bytes(step.a);
                data::FileReader from(given);
                NamedValues values;
                values.read(from, false);
                for (Taken& each : effects)
                    if (auto* const its = dynamic_cast<EffectInPass*>(&each.held->m_object)) its->m_item->m_drawn = nullptr;
                shared_effects().m_followers.clear();
                effects.clear();
                part->happened(static_cast<int16_t>(step.which), values);
                say_effects();
                say_lit(*part);
                break;
            }
            case 'L':                                        // what hangs lets go, and all go along
                for (Taken& each : effects) each.held->m_attachment.let_go();
                [[fallthrough]];
            case 'G':
                for (Someone& each : who) each.model.m_held->m_attachment.carry();
                say_effects();
                say_lit(*part);
                break;
            default: return 1;
        }
        const auto size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
    std::_Exit(0);
}
