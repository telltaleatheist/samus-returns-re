// A Gamma's lightning, on the requests of tests/world/gamma_lightning.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_electric_pulse.h"
#include "game/world/gamma_movement.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char *kEffects[] = {"lightningfangc", "lightningfangl", "lightningfangr", "lightninghead", "coreprotected", "bombmodel", "bombparticles"}, *kShell[] = {"MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01"};
constexpr float kRadius = 10.0f;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its; }
    bool more() { return bool(line >> std::ws) && !line.eof(); }
};
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

std::set<std::string> her_tags;
ActionCall::Span spans[2];
const ActionCall::Span *mouth = nullptr, *shell = nullptr;

struct Neck : CLookAtPosControl {
    Neck() { m_control = std::make_unique<JointControl>(); }
    void started() override { m_control->m04 = 1, std::puts("neck turned on"); }
    void stopped() override { m_control->m04 = 0, std::puts("neck turned off"); }
};
struct Life : CLifeComponent {
    uint32_t number = 0, answer = 0;
    HitResult hit(Hit& hit) override { return std::printf("hits %u %x %s\n", number, bits(hit.m_damage), hit.m_damage_name.c_str()), HitResult(answer); }
    void set_life(float life, bool) override { m_life = life; }
};

// Every actor file: the pulse's, with that part alone.
struct Actor : file::Storage {
    static std::vector<uint8_t> made() {
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text("gammaelectricpulse"), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("ELECTRICPULSE"), text("CGammaElectricPulse");
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                             // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string&, std::vector<uint8_t>* out) override { return *out = made(), file::Status::Ok; }
    file::Status size(const std::string&, uint64_t* out) override { return *out = made().size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// What the space has of one who may be hurt, or not.
struct Body {
    CEntity& entity = *new CEntity;
    CCollisionComponent& part = *new CCollisionComponent;
    Life& life = *new Life;
    Collider collider;
    Body(float x, bool hittable, uint32_t kind) {
        auto shape = std::make_unique<CircleShape>();
        shape->m_radius = kRadius;
        collider.m_place = Matrix{{{1, 0, 0, x}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
        shape->m_place = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
        collider.m_shape = std::move(shape);
        collider.m8A = true;
        collider.m_layers = hittable ? kHittablePlayer : kHittableEnemy;
        part.entity = life.entity = &entity;
        if (kind) collider.m_part = &part, collider.m_whose = Whose::kEntitys;
        if (kind > 1) entity.ways[size_t(Way::kLife)] = &life;
        g_level_shapes->m_space.add(collider);
    }
    ~Body() { g_level_shapes->m_space.remove(collider); }
};

// These stay to the end, but for the Gamma's own.
struct Scene {
    CEntity &gamma = *new CEntity, &her = *new CEntity, &ball = *new CEntity;
    CCharClassGammaAIComponent& settings = *new CCharClassGammaAIComponent;
    CGammaAIComponent& ai = *new CGammaAIComponent;
    CSamusMovement& hers = *new CSamusMovement;
    CAnimationComponent& animation = *new CAnimationComponent;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CScriptComponent& script = *new CScriptComponent;
    CFXComponent &effects = *new CFXComponent, &ball_effects = *new CFXComponent;
    CGammaElectricPulse& pulse = *new CGammaElectricPulse;
    CCharClassComponent& of_part = *new CCharClassComponent;
    Life& life = *new Life;
    HeldModel& held = *new HeldModel;
    ModelObject& object = *new ModelObject;
    std::array<resource::ModelMaterial, 2>& materials = *new std::array<resource::ModelMaterial, 2>;
    Neck* neck = new Neck;
    std::vector<HeldEffect*> all;
    std::vector<std::unique_ptr<Body>> bodies;

    explicit Scene(AnimationTree& tree) {
        for (CEntity* const each : {&gamma, &her, &ball}) each->on = true, each->waits_for_group = false;
        settings.set_defaults();
        ai.take_settings(&settings, false);
        ai.entity = &gamma, hers.entity = &her, animation.entity = model.entity = script.entity = effects.entity = &gamma, ball_effects.entity = pulse.entity = life.entity = &ball;
        for (CAttack* const each : {static_cast<CAttack*>(&ai.m_discharge), static_cast<CAttack*>(&ai.m_aimed_discharge), static_cast<CAttack*>(&ai.m_aimed_discharge_air), static_cast<CAttack*>(&ai.m_pulse),
                                    static_cast<CAttack*>(&ai.m_pulse_air)})
            each->m_entity = &gamma;
        gamma.ways[size_t(Way::kAI)] = &ai;
        pulse.settings = &of_part;
        script.m_name = String("LE_Gamma");
        animation.m_tree = &tree;
        for (const char* const each : kEffects) {
            const bool is_model = std::string(each) == "bombmodel";
            auto* const its = is_model ? new HeldEffect(std::make_unique<ModelEffectInPass>(), HeldEffect::kModel) : new HeldEffect;
            its->m_object.m_on = false;
            if (!is_model) static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem)), its->m_object.particles()->m_emits = true;   // without any particles
            all.push_back(its);
            (each[0] == 'b' ? ball_effects : effects).m_kept.push_back({.m_effect = its, .m_name = StringId(each)});
        }
        object.m_materials.reserve(2);
        for (uint32_t i = 0; i < 2; ++i) {
            materials[i].name = kShell[i], object.m_materials.emplace_back().m_from = &materials[i];
            object.m_materials[i].take_file_colors();
            object.set_mix_color(i, 0, {1, 1, 1, 1});
        }
        object.m_ids.push_back({StringId("C01_Electricity_Ch"), true});
        held.m_object.m_item->m_drawn = &object, held.m_object.m_shown = true, model.m_held = &held;
        pulse.m_damage = StringId("fDamageGammaElectricPulse"), pulse.m_model_name = StringId("bombmodel"), pulse.m_particles_name = StringId("bombparticles");
        static const AnimationTreeFile::Part named{.name = StringId("neck")};
        neck->m_part = &named;
        tree.m_controls.clear();
        tree.m_controls.push_back(std::unique_ptr<CBoneControl>(neck));
    }

    void show() {
        std::printf("effects");
        for (size_t i = 0; i < all.size(); ++i) {
            EffectObject& its = all[i]->m_object;
            std::printf("%s %s %d", i ? "," : "", kEffects[i], its.m_on);
            if (its.particles()) std::printf(" %d %d at", its.particles()->m_emits, static_cast<EffectInPass&>(its).m_off_at_end);
            else std::printf(" %x at", bits(its.m_alpha));
            say(its.m_place.place()), say(its.m_place.scale());
        }
        std::printf("\nmix");
        for (const Material& each : object.m_materials)
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(each.m_mix[0][i]));
        std::printf(" part %d\n", object.m_ids[0].m_shown);
        DrawnModel& drawn = *held.m_object.m_item;
        for (uint32_t i = 0; i < drawn.m_change_count; ++i) {
            const MixChange& each = drawn.m_changes[i];
            std::printf("change %u to", each.m_material);
            for (const float one : each.m_to) std::printf(" %x", bits(one));
            std::printf(" in %x\n", bits(each.m_seconds));
        }
        drawn.m_change_count = 0;
        std::string calls = "scripts";
        for (const char* const each : {"OnBombFire", "OnFXMouthEnd", "OnFXMouthStart", "OnFXShellEnd", "OnFXShellStart"})
            if (std::ranges::count(script.m_missing, name_hash((std::string("LE_Gamma.") + each).c_str()))) calls += std::string(" ") + each;
        script.m_missing.clear();
        if (calls == "scripts") calls += " ";
        std::printf("%s\nseen for %x protected %x %d\n", calls.c_str(), bits(ai.m_shell_seen_for), bits(ai.m_core_protected_for), ai.m_protects_core);
    }
};

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return game_entities().m_player.get() == &who && her_tags.contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string(tag) == "Gamma FX Mouth" ? mouth : std::string(tag) == "Gamma FX Shell" ? shell : nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();
    g_level_shapes = new LevelShapes;
    Actor file;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    g_actor_classes = new ActorClasses(files);
    g_actor_classes->load(StringId("gammaelectricpulse"), "memory:gammaelectricpulse");
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Scene* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "new") {
            if (now) now->bodies.clear();
            now = new Scene(tree);
            mouth = shell = nullptr;
        } else if (what == "settings") {
            now->settings.add_attacks();
        } else if (what == "parts") {
            now->gamma.ways[size_t(Way::kFX)] = nullptr;
            const bool fx = in.next(), model = in.next(), script = in.next(), animation = in.next();
            now->gamma.ways[size_t(Way::kFX)] = fx ? &now->effects : nullptr, now->ball.ways[size_t(Way::kFX)] = fx ? &now->ball_effects : nullptr;
            now->gamma.ways[size_t(Way::kModelUpdater)] = model ? &now->model : nullptr;
            now->gamma.ways[size_t(Way::kScript)] = script ? &now->script : nullptr;
            now->gamma.ways[size_t(Way::kAnimation)] = animation ? &now->animation : nullptr;
        } else if (what == "lightning") {
            const uint32_t at_mouth = in.next(), at_shell = in.next();
            const float delta = in.real();
            for (uint32_t i = 0; i < 2; ++i) {
                float color[4];
                for (float& one : color) one = in.real();
                now->object.set_mix_color(i, 0, color);
            }
            mouth = at_mouth ? &spans[at_mouth - 1] : nullptr, shell = at_shell ? &spans[at_shell - 1] : nullptr;
            now->ai.step_mouth();
            now->ai.step_shell(delta);
            now->show();
        } else if (what == "off") {
            now->ai.m_protects_core = in.next(), now->ai.m_core_protected_for = in.real(), now->ai.m_shell_seen_for = in.real();
            now->ai.turned_off();
            now->show();
        } else if (what == "happens") {
            const auto kind = int16_t(in.next());
            const bool has = in.next(), is_float = in.next();
            NamedValues values;
            values.set(StringId("Other"), 1.0f);
            const uint32_t value = in.next();
            if (has && is_float) values.set(StringId("Time"), std::bit_cast<float>(value));
            else if (has) values.set(StringId("Time"), int32_t(value));
            now->ai.m_core_protected_for = in.real();
            now->ai.happened(kind, &values);
            std::printf("protected %x\n", bits(now->ai.m_core_protected_for));
        } else if (what == "discharge") {
            auto& its = now->ai.m_discharge;
            const uint32_t does = in.next();
            its.m_is_on = in.next(), its.m_on_for = in.real();
            now->settings.m_discharge.m_lasts = in.real();
            does == 0 ? its.begins() : does == 1 ? its.event_148() : its.step(in.real());
            std::printf("on %d for %x\n", its.m_is_on, bits(its.m_on_for));
        } else if (what == "aimed") {
            const bool in_air = in.next();
            auto& its = in_air ? now->ai.m_aimed_discharge_air : now->ai.m_aimed_discharge;
            auto& own = in_air ? now->settings.m_aimed_discharge_air : now->settings.m_aimed_discharge;
            const uint32_t does = in.next();
            its.m_is_on = in.next(), its.m_looks = in.next(), its.m_on_for = in.real();
            own.m_lasts = in.real();
            const float delta = in.real();
            own.m_end = StringId(in.next() ? "itsend" : "");
            now->neck->m_control->m04 = in.next() ? 1.0f : 0.0f;
            game_entities().m_player = EntityHandle(in.next() ? &now->her : nullptr);
            does == 0 ? its.begins() : does == 1 ? its.event_148() : does == 2 ? its.step(delta) : its.ends();
            std::printf("on %d looks %d for %x\nneck", its.m_is_on, its.m_looks, bits(its.m_on_for));
            const Neck& n = *now->neck;
            for (const float each : {n.m28, n.m2C, n.m40[0], n.m40[1], n.m40[2], n.m40[3], n.m40[4], n.m40[5]}) std::printf(" %x", bits(each));
            std::printf(" %x %x %x %x %x\n", uint32_t(n.m58) | uint32_t(n.m5A) << 16, bits(n.m5C[3]), bits(n.m5C[4]), bits(n.m5C[5]), bits(n.m78));
        } else if (what == "her") {
            const uint32_t kind = in.next(), tags = in.next();
            her_tags.clear();
            for (uint32_t i = 0; i < 3; ++i)
                if (tags >> i & 1) her_tags.insert(std::array{"Spin Jump", "Grapple", "Hang"}[i]);
            now->her.ways[size_t(Way::kSamusMovement)] = kind == 0 ? &now->hers : nullptr;
            now->hers.space_jumps = int32_t(in.next()), now->hers.space_jump_seconds = in.real(), now->hers.in_air = in.next();
            now->hers.real_speed_length = in.real(), now->hers.real_speed.y = in.real();
        } else if (what == "places") {
            for (CEntity* const each : {&now->gamma, &now->her, &now->ball}) each->place.put_at(in.vector());
        } else if (what == "leaves") {
            const bool in_air = in.next();
            auto& own = in_air ? now->settings.m_pulse_air : now->settings.m_pulse_attack;
            own.m_waits = in.real(), own.m_reach = in.real(), own.m_goes_out_for = in.real();
            auto& waiting = game_entities().m_waiting;
            waiting.clear();
            (in_air ? now->ai.m_pulse_air : now->ai.m_pulse).event_148();
            for (CEntity* const each : waiting) {
                const auto& its = dynamic_cast<const CGammaElectricPulse&>(*each->part(StringId("ELECTRICPULSE")));
                std::printf("left"), say(each->place.place());
                std::printf(" %x %x %x '%s' %d\n", bits(its.m_waits), bits(its.m_reach), bits(its.m_goes_out_for), its.m_damage.c_str(), its.m_whose.get() == &now->gamma);
            }
            now->show();
        } else if (what == "begins") {
            now->pulse.m_whose = in.next() ? EntityHandle(&now->gamma) : EntityHandle();
            now->pulse.m_waits = in.real(), now->pulse.m_reach = in.real(), now->pulse.m_goes_out_for = in.real();
            now->pulse.renew();
            now->pulse.m_damage = StringId("fDamageGammaElectricPulse");
            now->ai.m_pulse_out = EntityHandle();
            now->pulse.m_model = now->pulse.m_particles = nullptr;
            now->pulse.begin_play();
            std::printf("out %d\n", now->ai.m_pulse_out.get() == &now->ball);
            now->show();
        } else if (what == "bodies") {
            CTunableCharClassAttackComponent::s_tunable.gamma_electric_pulse = in.real();
            now->bodies.clear();
            while (in.more()) {
                const float x = in.real();
                const bool hittable = in.next();
                now->bodies.push_back(std::make_unique<Body>(x, hittable, in.next()));
                now->bodies.back()->life.number = uint32_t(now->bodies.size() - 1), now->bodies.back()->life.answer = in.next();
            }
            g_level_shapes->m_space.sort();
        } else if (what == "step") {
            now->pulse.step(in.real());
            if (now->ball.is_going) std::puts("goes");
            now->ball.is_going = false, game_entities().m_going.clear();
            std::printf("for %x\n", bits(now->pulse.m_for));
            now->show();
        } else if (what == "breaks") {
            now->life.m_life = in.real(), now->ball.is_going = in.next();
            now->ball.ways[size_t(Way::kLife)] = in.next() ? &now->life : nullptr;
            Hit hit;
            hit.m_damage = in.real();
            const bool breaks = now->pulse.breaks(hit);
            std::printf("breaks %d %x\n", breaks, bits(now->life.m_life));
            now->ball.is_going = false, now->ball.ways[size_t(Way::kLife)] = nullptr;
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
