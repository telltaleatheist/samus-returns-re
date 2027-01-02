// The Grapple Beam and its gun on the requests of tests/world/grapple_beam.py, which has the original's side. stdin: a command to a line; stdout: what happened and the beam after it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/math/matrix.h"
#include "game/reflection/class.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t tags = 0;                                   // what her action says
std::string out;

void add(uint32_t value) {
    char text[12];
    std::snprintf(text, sizeof text, " %x", value);
    out += text;
}
void add(float value) { add(std::bit_cast<uint32_t>(value)); }
void add(const Vector3& of) { add(of.x), add(of.y), add(of.z); }

struct Told : EffectObject {                         // an effect that is only on or off
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
};
struct Life : CLifeComponent {
    uint32_t passes = 0;
    HitResult hit(Hit&) override { return HitResult::kNothing; }
    Passes lets_through(uint32_t, const Collider*) const override { return Passes(passes); }
};
struct Thing {
    CEntity entity;
    CCollisionComponent body;
    Life life;
    uint32_t hurts = 0;
    CCharClassGrapplePointComponent says;
    CGrapplePointComponent point;
    ~Thing() { while (entity.parts.size()) entity.parts.remove_at(0); }   // they aren't the entity's to delete
};
std::vector<std::unique_ptr<Thing>> things;

struct Flying : CGrappleBeamComponent {
    HitResult strike(CEntity& whom) override {
        const size_t which = size_t(std::find_if(things.begin(), things.end(), [&](const auto& each) { return &each->entity == &whom; }) - things.begin());
        out += "hurts " + std::to_string(which) + "\n";
        return HitResult(things[which]->hurts);
    }
};
struct Model : CComponent {
    DrawnModel thing;
    DrawnModel* drawn_model() override { return &thing; }
};

struct Her {
    CEntity entity, actor;
    CSamusMovement moves;
    CInputComponent input;
    CAimComponent aim;
    CAnimationComponent plays;
    CSamusGunComponent guns;
    CFireComponent fires;
    CFXComponent effects, its_effects;
    Model model;
    Collider body;
    CCharClassComponent says;
    std::unique_ptr<HeldEffect> first, end;
    CSamusBaseAnimationNode& top = *new CSamusBaseAnimationNode;   // these three stay to the end
    std::unique_ptr<Flying> beam = std::make_unique<Flying>();
    CGrappleBeamGun* gun = nullptr;

    Her() {
        const auto way = [](CEntity& of, Way which, CComponent& part) { of.ways[size_t(which)] = &part, part.entity = &of; };
        way(entity, Way::kMovement, moves), way(entity, Way::kSamusMovement, moves), way(entity, Way::kInput, input), way(entity, Way::kAim, aim), way(entity, Way::kAnimation, plays);
        way(entity, Way::kGun, guns), way(entity, Way::kFX, effects), way(entity, Way::kModelUpdater, model), way(actor, Way::kFX, its_effects);
        static const AnimationTreeFile no_file{StringId("made up")};
        plays.m_tree = new AnimationTree(no_file);
        plays.m_tree->m_by_name.add(StringId("Top"), &top);
        auto* const object = new ModelObject;
        auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
        std::construct_at(&bones->m_joints, 2);
        object->m_skeleton.reset(bones);
        object->m_skeleton->m_joints[0].m_name = StringId("DC_Shot"), object->m_skeleton->m_joints[1].m_name = StringId("DC_FXMuzzle");
        object->m_skeleton->m_settled = true;
        model.thing.m_drawn = object;
        const auto keep = [](CFXComponent& in, std::unique_ptr<HeldEffect>& effect, const char* name) {
            effect = std::make_unique<HeldEffect>(std::make_unique<Told>(), HeldEffect::kOfParticles | kNoPass);
            effect->m_object.m_on = false;
            in.m_kept.push_back({.m_effect = effect.get(), .m_name = StringId(name)});
        };
        keep(effects, first, "inigrapplebeam"), keep(its_effects, end, "end");
        entity.on = actor.on = true, entity.waits_for_group = actor.waits_for_group = false;
        guns.m_groups.resize(1);
        guns.m_groups[0].push_back(std::make_unique<CPowerBeamGun>());
        auto its = std::make_unique<CGrappleBeamGun>();
        gun = its.get(), guns.m_groups[0].push_back(std::move(its));
        guns.m_groups[0][0]->m_name = StringId("PowerBeam"), gun->m_name = StringId("grapplebeam");
        for (const auto& each : guns.m_groups[0]) each->m_entity = &entity;
        guns.m_gun = gun, guns.m_fire = &fires;
        says.name = StringId("MOVEMENT"), beam->settings = &says, beam->entity = &actor, actor.parts.append(beam.get());
        beam->m_samus = EntityHandle(&entity), beam->m_gun = gun, gun->m_beam = EntityHandle(&actor);
        moves.m_usual = &body;
        beam->pre_begin_play();
    }
    ~Her() {
        gun->m_beam = {};
        actor.parts.remove_at(0);
        effects.m_kept.clear(), its_effects.m_kept.clear();
        guns.m_gun = nullptr, guns.m_fire = nullptr;
    }
};

std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> all;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) all.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return all;
}

}  // namespace

// In place of src/game/world/action_tags.cpp.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char* tag) {
    static const char* const kTags[] = {"Spin Jump", "Ignore Grapple Abort", "Cant Fire", "Gun Check Back Hang Distance", "Gun Check Back Analog Distance", "Gun Check Back Analog Fall Distance"};
    for (size_t i = 0; i < std::size(kTags); ++i)
        if (std::string(kTags[i]) == tag) return tags >> i & 1;
    return false;
}
bool has_action(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char*) { return false; }
bool action_goes_on(const CEntity&, const StringId&) { return false; }
bool start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Her> her;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { Vector3 its; return its.x = real(), its.y = real(), its.z = real(), its; };
        out.clear();
        if (what == "level") {
            her.reset(), things.clear();
            level = std::make_unique<LevelShapes>(), g_level_shapes = level.get();
            words >> text;
            if (!level->read_walls(bytes_of(text))) return 1;
            for (const ColliderRow& row : level->m_walls) level->m_space.add(*row.m_collider);
            level->m_space.sort();
            CTunableGrappleBeamComponent& numbers = CTunableGrappleBeamComponent::s_tunable;
            numbers.max_length = real(), numbers.advance_speed = real(), numbers.retract_speed = real();
            CTunableGun& behind = CTunableGun::s_tunable;
            behind.check_back_default_distance = real(), behind.check_back_analog_distance = real(), behind.check_back_analog_fall_distance = real(), behind.check_back_hang_distance = real();
            her = std::make_unique<Her>();
            auto box = std::make_unique<BoxShape>();
            box->m_least.x = real(), box->m_least.y = real(), box->m_most.x = real(), box->m_most.y = real();
            her->body.m_shape = std::move(box);
            continue;
        }
        if (what == "thing") {
            Thing& its = *things.emplace_back(std::make_unique<Thing>());
            words >> text;
            its.says.m_kind = GrappleKind(next()), its.life.passes = next(), its.hurts = next();
            its.entity.place.put_at(three());
            its.body.entity = its.life.entity = its.point.entity = &its.entity;
            its.entity.ways[size_t(Way::kCollision)] = &its.body;
            its.says.name = StringId("GRAPPLEPOINT"), its.point.settings = &its.says;
            if (text == "point") its.entity.parts.append(&its.point);
            else its.entity.ways[size_t(Way::kLife)] = &its.life;
            const Whose whose = text == "block" ? Whose::kBlocks : Whose::kEntitys;
            for (uint32_t i = next(); i > 0; --i) {
                words >> text;
                ColliderRow row;
                row.m_kind = StringId(next() ? "swingpointhelper" : "other"), row.m_collider = std::make_unique<Collider>();
                Collider& one = *row.m_collider;
                one.m_name = row.m_name = StringId(text.c_str()), one.m_layers = row.m_layers = uint16_t(next());
                const bool round = next();
                const float numbers[] = {real(), real(), real(), real()};
                if (round) {
                    auto circle = std::make_unique<CircleShape>();
                    circle->m_middle = {numbers[0], numbers[1]}, circle->m_radius = numbers[2], one.m_shape = std::move(circle);
                } else {
                    auto box = std::make_unique<BoxShape>();
                    box->m_least = {numbers[0], numbers[1]}, box->m_most = {numbers[2], numbers[3]}, one.m_shape = std::move(box);
                }
                one.m_place = place_and_scale(three(), {1, 1, 1});
                one.m_part = &its.body, one.m_whose = whose, one.m8A = true;
                row.m_goes_along = false;
                level->m_space.add(one);
                its.body.m_rows.push_back(std::move(row));
            }
            level->m_space.sort();
            continue;
        }
        Flying& beam = *her->beam;
        CGrappleBeamGun& gun = *her->gun;
        bool went_back = false;
        if (what == "her") {
            her->entity.place.put_at(three());
            auto& joints = her->model.thing.model()->m_skeleton->m_joints;
            for (Joint* const joint : {&joints[0], &joints[1]}) joint->m_in_model = place_and_scale(three(), {1, 1, 1});
            three();                                 // the way that she aims: here her upper half and the side that she faces say it
            her->moves.real_speed = three(), her->moves.speed = three();
            her->input.m_x = real(), her->input.m_y = real();
            tags = next(), her->moves.in_air = next();
            her->top.m_aims = uint8_t(next());
            her->entity.place.take_angles({0, next() == 1 ? 1.5707964f : -1.5707964f, 0});
        } else if (what == "gun") {
            her->guns.m_gun_before = next() ? StringId("PowerBeam") : StringId();
            her->guns.m_chosen_by = GunChosenBy(next());
            her->aim.m_locked_on = next() ? &her->entity : nullptr, her->aim.m_takes_hold = next();
            gun.m_between = real(), gun.m_fired_at = real(), g_game->m_game_time = real();
        } else if (what == "seed") {
            crt::seed_random(next());
        } else if (what == "step") {
            her->end->set_place({0, 0, 0});
            beam.step(real());
        } else if (what == "pieces") {
            if (beam.m_seen_length > 0)
                for (const Matrix& each : beam.places_of_pieces()) {
                    std::string its = "piece";
                    std::swap(its, out);
                    for (int row = 0; row < 3; ++row)
                        for (const float value : each.rows[row]) add(value);
                    std::swap(its, out);
                    out += its + "\n";
                }
        } else if (what == "fire") {
            gun.fire({});
        } else if (what == "let_go_of_grapple") {
            const bool at_once = next();
            next() ? her->moves.let_go_of_grapple(at_once) : her->guns.let_go_of_grapple(at_once);
        } else if (what == "come_back") {
            beam.come_back();
        } else if (what == "pressed") {
            gun.pressed();
        } else if (what == "let_go") {
            gun.let_go();
        } else if (what == "jump") {
            gun.jump_pressed();
        } else if (what == "landed" || what == "in_use") {
            const StringId before = her->guns.m_gun_before;
            what == "landed" ? gun.landed() : gun.step_in_use();
            went_back = her->guns.m_gun != &gun;
            if (went_back) her->guns.m_gun = &gun, her->guns.m_gun_before = before;
        } else if (what == "turns") {
            gun.turns();
        } else if (what == "put_away") {
            gun.put_away();
        }
        for (Noted& each : noted) out += each.line.replace(6, each.line.find(".bcptl"), "grapple impact") + "\n";
        noted.clear();
        const int answers[] = {gun.may_change(), gun.holds_laser(), gun.can_fire()};
        int held = 0, count = 0;
        std::string who = "held by";
        for (const auto& each : things) {
            if (!each->entity.parts.size()) continue;
            ++count;
            if (beam.held() == &each->point) held = count;
            who += each->point.m_holder.get() ? " 1" : " 0";
        }
        char text_of[96];
        std::snprintf(text_of, sizeof text_of, "beam %d %d %d %d %d %d", int(beam.m_state), int(beam.m_wanted), beam.m_steps, beam.m_has_met, beam.m_lets_go, held);
        out += text_of, add(beam.m_length), add(beam.m_seen_length), add(beam.m_held_for), add(beam.way);
        out += "\nat", add(her->actor.place.place());
        out += "\n" + who + "\n";
        std::snprintf(text_of, sizeof text_of, "gun %d %d may %d %d %d\neffects %d %d", gun.m_is_kept, went_back, answers[0], answers[1], answers[2], her->first->m_object.m_on, her->end->m_object.m_on);
        out += text_of, add(her->end->m_object.m_place.place()), out += "\n";
        std::printf("%s.\n", out.c_str());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
