// How bosses begin, die and are put away, on the requests of tests/world/bosses_begin.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/mover.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/alpha_ai.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/door_life.h"
#include "game/world/enemy_life.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_movement.h"
#include "game/world/larva_ai.h"
#include "game/world/model_component.h"
#include "game/world/nav_mesh.h"
#include "game/world/queen_ai.h"
#include "game/world/ridley_ai.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/tutorial_message.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_movement.h"
#include "made_up_actors.h"
#include "sounds_noted.h"

using Surface = CZetaMovement::Surface;

namespace {

Collider* fronts[2];                                 // a Gamma's, by the order in which they move
Moved next_moved[2];

// What a level's shape is: a box that is said, or nothing but of another kind.
struct Box : Shape {
    explicit Box(const Bounds3& its) : m_its(its) {}
    ShapeKind kind() const override { return ShapeKind::kBox; }
    Bounds3 box(const Matrix&) override { return m_its; }
    std::unique_ptr<Shape> copy() const override { return std::make_unique<Box>(m_its); }
    Bounds3 m_its;
};

struct Zeta : CZetaAIComponent {
    using CZetaAIComponent::angry_action;
};
struct Gamma : CGammaMovement {
    using CGammaMovement::move_front;
};
constexpr const char* kValues[] = {"fGroundToCeilProb", "fCeilToGroundProb", "fFloorWallCeilProb", "fCeilWallCeilProb"};

}  // namespace

Moved msr::game::move(const MoveOptions& options, const Motion& motion, MoveState*, MoveListener*) {
    const int which = options.m_thing == fronts[1];
    std::printf("front %d moves %x %d %d %x %x %x %d %x %x %x down", which, options.m_rounds, options.m_leaves_ground, options.m_all_contacts, bits(options.m_margin), options.m0C, options.m_other_spaces,
                options.m_in_level, options.m_layers, options.m_pushing, options.m_pushing_last);
    say(options.m_down);
    std::printf(" for %x", bits(motion.m_seconds));
    for (const Vector3& each : {motion.m_place, motion.m_angles, motion.m_more_speed, motion.m_speed, motion.m_added, motion.m40, motion.m_carried}) say(each);
    std::printf(" %x\n", bits(motion.m_flattest));
    return next_moved[which];
}
bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t how, int32_t) { return std::printf("plays '%s' %x\n", name, how), true; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = lua::new_state();
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();

    CEntity &entity = *new CEntity, &baby = *new CEntity, &samus = *new CEntity, &place = *new CEntity, &room = *new CEntity;   // all of these stay to the end
    const auto part = [](CEntity& of, CComponent& its, const char* name) {
        auto& named = *new CCharClassComponent;
        named.name = StringId(name);
        its.settings = &named, its.entity = &of, of.parts.append(&its);
    };
    auto& point = *new CSpawnPointComponent;
    auto& group = *new CSpawnGroupComponent;
    part(place, point, "SPAWNPOINT"), part(room, group, "SPAWNGROUP");
    place.name = StringId("the point"), room.name = StringId("the group"), baby.name = StringId("Baby Hatchling");
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    auto& life = *new CEnemyLifeComponent;
    auto& life_settings = *new CCharClassEnemyLifeComponent;
    life.settings = &life_settings, life.entity = &entity, life.m_most = 100, life.m_life = 0, life.m_state = CLifeComponent::State::kDead;

    static const char* const kMaterials[] = {"MP_TransCubeMtl00_00", "MP_CharacterMtl00_01", "MP_CharacterMtl00_03"};
    static resource::ModelMaterial materials[3];
    auto& object = *new ModelObject;
    object.m_materials.reserve(3);
    for (int i = 0; i < 3; ++i) {
        materials[i].name = kMaterials[i];
        object.m_materials.emplace_back().m_from = &materials[i], object.m_materials.back().take_file_colors();
    }
    auto &model = *new CModelUpdaterComponent, &babys_model = *new CModelUpdaterComponent;
    model.m_held = new HeldModel, babys_model.m_held = new HeldModel;
    model.m_held->m_object.m_item->m_drawn = &object;
    model.entity = &entity, babys_model.entity = &baby;

    const auto of = [&](auto& ai, auto& its) {
        its.set_defaults(), its.after_reading(), ai.take_settings(&its, false), ai.entity = &entity;
    };
    auto& alpha = *new CAlphaAIComponent;
    auto& alpha_so = *new CCharClassAlphaAIComponent;
    of(alpha, alpha_so);
    auto& zeta = *new Zeta;
    of(zeta, *new CCharClassZetaAIComponent);
    auto& zeta_moves = *new CZetaMovement;
    of(zeta_moves, *new CCharClassZetaMovement);
    auto& ridley = *new CRidleyAIComponent;
    of(ridley, *new CCharClassRidleyAIComponent);
    auto& gamma = *new Gamma;
    auto& gamma_so = *new CCharClassGammaMovement;
    of(gamma, gamma_so);
    auto& queen = *new CQueenAIComponent;
    of(queen, *new CCharClassQueenAIComponent);
    auto& larva = *new CMetroidAIComponent;
    of(larva, *new CCharClassMetroidAIComponent);

    auto& babys_mind = *new CBabyHatchlingAIComponent;
    babys_mind.entity = &baby;
    auto& other_mind = *new CMetroidAIComponent;
    other_mind.entity = &baby;
    auto& has_baby = *new CBabyHatchlingCreationComponent;
    auto& babys_actions = *new CAnimationComponent;
    babys_actions.entity = &baby, babys_actions.m_default = StringId("relax");
    auto& moves = *new CEnemyMovement;
    of(moves, *new CCharClassEnemyMovement);
    auto& sounds = *new SoundsNoted;

    CEntity* doors[3];
    for (int i = 0; i < 3; ++i) {
        doors[i] = new CEntity;
        doors[i]->name = StringId(("door" + std::to_string(i)).c_str());
        auto& its = *new CDoorLifeComponent;
        its.entity = doors[i], doors[i]->ways[size_t(Way::kLife)] = &its;
        part(*doors[i], *new CSpawnPointComponent, "SPAWNPOINT");
        game_entities().m_idle.add(doors[i]->name, doors[i]);
    }
    auto& plain = *new CEntity;                      // it has neither
    plain.name = StringId("plain"), game_entities().m_idle.add(plain.name, &plain);
    plain.ways[size_t(Way::kLife)] = &life;

    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        entity.ways = {}, baby.ways = {};
        entity.place = {}, baby.place = {};
        entity.made_by = StringId();
        for (CEntity* const each : {&baby, &place}) game_entities().m_idle.forget(*each);
        const auto color = [&](int which, uint32_t of) {
            float mix[4];
            for (float& each : mix) each = in.real();
            object.set_mix_color(uint32_t(which), of, mix);
        };
        const auto comes_from = [&](uint32_t how) {  // 0: from no point, 1: from one without a group, 2: from one with a group
            if (!how) return;
            game_entities().m_idle.add(place.name, &place), entity.made_by = place.name;
            point.m_group = how == 2 ? EntityHandle(&room) : EntityHandle();
        };
        const auto say_color = [](const char* name, const float (&its)[4]) { std::printf("%s %x %x %x %x\n", name, bits(its[0]), bits(its[1]), bits(its[2]), bits(its[3])); };
        if (what == "alpha") {
            const uint32_t uses = in.next(), mesh = in.next(), from = in.next(), has_model = in.next();
            delete g_nav_mesh, g_nav_mesh = nullptr;
            if (mesh) {
                g_nav_mesh = new NavMesh;
                g_nav_mesh->m_floors.append(NavFloors{StringId("another")});
                if (mesh == 2) g_nav_mesh->m_floors.append(NavFloors{StringId("the group")});
            }
            comes_from(from);
            color(0, 2);
            if (has_model) entity.ways[size_t(Way::kModelUpdater)] = &model;
            static const NavFloors kBefore{StringId("before")};
            alpha.m_uses_group_edges = uses, alpha.m_floors = &kBefore;
            std::fill_n(alpha.m_own_color, 4, 9.0f);
            alpha.begin_play();
            std::printf("floors '%s'\n", alpha.m_floors ? alpha.m_floors->m_name.c_str() : "-");
            say_color("own", alpha.m_own_color);
        } else if (what == "quiet") {
            entity.ways[size_t(Way::kAudio)] = &sounds;
            alpha.m_ice_sound = in.next() % 2;       // 2: it is over
            alpha_so.m_type = CCharClassAlphaAIComponent::Type(in.next());
            g_tutorial_message = TutorialMessage::kMelee;
            alpha.put_away();
            std::printf("heard %d message %d\n", alpha.m_ice_sound != 0, g_tutorial_message != TutorialMessage::kNone);
        } else if (what == "layers") {
            level.m_shapes.clear(), alpha.m_layers.m_shapes.clear();
            const uint32_t kind = in.next(), count = in.next();
            LevelShape& its = level.m_shapes.emplace_back();
            its.name = StringId("there");
            auto polygons = std::make_unique<PolygonsShape>();
            for (uint32_t i = 0; i < count; ++i) polygons->m_polygons.append(Polygon());
            const Polygon* const first = polygons->m_polygons.begin();
            if (kind) its.shape = std::move(polygons);
            else its.shape = std::make_unique<CircleShape>();
            for (uint32_t i = in.next(); i-- > 0;) {
                const float layer = float(in.next());
                alpha.set_layer_shape(layer, in.text().c_str());
                std::printf("layers");
                for (const Polygon* const each : alpha.m_layers.m_shapes) std::printf(" %d", !each ? 0 : each == first ? 1 : 2);
                std::puts("");
            }
        } else if (what == "bursts") {
            auto& effects = *new CFXComponent;
            effects.entity = &entity;
            const uint32_t has = in.next();
            for (int i = 0; i < 2; ++i)
                if (has >> i & 1) effects.m_kept.push_back({.m_effect = new HeldEffect, .m_was_on = true, .m_name = StringId(i ? "other" : "initfireburst")});
            if (in.next()) entity.ways[size_t(Way::kFX)] = &effects;
            zeta.died(Hit{});
            std::printf("keeps");
            for (const auto& each : effects.m_kept) std::printf(" %s", each.m_name.c_str());
            std::puts("");
        } else if (what == "zeta") {
            zeta.m_placeholder = in.next();
            const uint32_t named = in.next(), there = in.next();
            zeta.m_arena_shape = StringId(named ? "there" : "");
            level.m_shapes.clear();
            LevelShape& its = level.m_shapes.emplace_back();
            its.name = StringId(there ? "there" : "elsewhere");
            const Vector3 least = in.vector(), most = in.vector();
            its.shape = std::make_unique<Box>(Bounds3{least, most});
            zeta.m_arena = {{9, 9}, {9, 9}}, zeta.m_since_attack_here = 9;
            for (const char* const each : kValues) zeta.m_values.set(CAIComponent::section(), StringId(each), 9.0f);
            zeta.begin_play();
            std::printf("arena %x %x %x %x since %x chances", bits(zeta.m_arena.least.x), bits(zeta.m_arena.least.y), bits(zeta.m_arena.most.x), bits(zeta.m_arena.most.y), bits(zeta.m_since_attack_here));
            for (const char* const each : kValues) {
                float value = 0;
                zeta.m_values.get(CAIComponent::section(), StringId(each), &value);
                std::printf(" %x", bits(value));
            }
            std::puts("");
        } else if (what == "angry") {
            entity.ways[size_t(Way::kEnemyMovement)] = &zeta_moves;
            zeta_moves.surface = Surface(in.next());
            std::printf("angry '%s'\n", zeta.angry_action().c_str());
        } else if (what == "surface") {
            zeta_moves.surface = Surface(in.next()), zeta_moves.surface_before = Surface(in.next()), zeta_moves.off_floor_for = in.real();
            constexpr float kHalf = 0x1.921fb6p+0f;
            entity.place.take_angles({kHalf * float(in.next() - 1), 0, 0});   // upright, on a wall, upside down
            zeta_moves.step(in.real());
            std::printf("surface %d before %d off %x\n", int(zeta_moves.surface), int(zeta_moves.surface_before), bits(zeta_moves.off_floor_for));
        } else if (what == "unhurt") {
            const uint32_t has_model = in.next();
            color(1, 0), color(2, 0);
            if (has_model) entity.ways[size_t(Way::kModelUpdater)] = &model;
            std::fill_n(ridley.m_unhurt[0], 8, 9.0f);
            ridley.pre_begin_play();
            say_color("first", ridley.m_unhurt[0]), say_color("second", ridley.m_unhurt[1]);
        } else if (what == "drops" || what == "ridley") {
            const uint32_t there = in.next(), has_model = in.next();
            if (there) game_entities().m_idle.add(baby.name, &baby);
            if (has_model) baby.ways[size_t(Way::kModelUpdater)] = &babys_model;
            babys_model.m_held->m_object.m_item->m_drawn = &object;
            baby.place.take_angles({0, 0.5f, 0});
            baby.place.take_scale(in.vector());
            babys_model.m_held->set_scale({7, 7, 7});
            ridley.m_babys_scale = in.vector();
            if (what == "drops") {
                babys_model.m_hangs_on = in.next() ? ObjectRef(&model) : ObjectRef();
                if (in.next()) baby.ways[size_t(Way::kAnimation)] = &babys_actions;
                ridley.put_away();
                if (there && has_model) std::printf("hangs %d\n", babys_model.m_hangs_on.get() != nullptr);
            } else {
                comes_from(in.next());
                const uint32_t has_area = in.next(), old = in.next(), colliders = in.next(), moving = in.next();
                if (has_area) {
                    point.m_area = std::make_unique<Collider>();
                    const Vector3 least = in.vector(), most = in.vector();
                    point.m_area->m_shape = std::make_unique<Box>(Bounds3{least, most});   // it is there once the bounds are found anew
                    point.m_area->m_bounds = Bounds2{{1, 2}, {3, 4}};
                    point.m_area->m_bounds_are_old = old;
                } else {
                    point.m_area = nullptr;
                }
                entity.ways[size_t(Way::kLife)] = &life;
                auto& its = *new CCollisionComponent;
                its.entity = &entity;
                Collider* const usual = colliders & 1 ? &its.add(StringId("Character"), StringId("damage"), 1, "AABOX2D", true) : nullptr;
                Collider* const flying = colliders & 2 ? &its.add(StringId("Character_Flying"), StringId("damage"), 1, "AABOX2D", true) : nullptr;
                if (colliders < 4) entity.ways[size_t(Way::kCollision)] = &its;
                if (moving) entity.ways[size_t(Way::kMovement)] = &moves;
                moves.use_collider(nullptr);
                ridley.m_usual = ridley.m_flying = nullptr, ridley.m_room = {{9, 9}, {9, 9}};
                ridley.begin_play();
                std::printf("colliders %d %d moves with %d\n", ridley.m_usual && ridley.m_usual == usual, ridley.m_flying && ridley.m_flying == flying, moving && flying && moves.collider() == flying);
                std::printf("room %x %x %x %x\n", bits(ridley.m_room.least.x), bits(ridley.m_room.least.y), bits(ridley.m_room.most.x), bits(ridley.m_room.most.y));
            }
            std::printf("kept"), say(ridley.m_babys_scale), std::printf(" is"), say(baby.place.scale()), std::printf(" shown"), say(babys_model.m_held->m_object.m_place.scale()), std::puts("");
        } else if (what == "rests") {
            const uint32_t player = in.next(), has = in.next(), mind = in.next();
            game_entities().m_player = player ? EntityHandle(&samus) : EntityHandle();
            samus.parts.clear();
            if (has == 1) part(samus, has_baby, "BABYHATCHLINGCREATION");
            if (has == 2) part(samus, *new CMetroidAIComponent, "BABYHATCHLINGCREATION");
            has_baby.m_baby = in.next() ? EntityHandle(&baby) : EntityHandle();
            if (mind) baby.ways[size_t(Way::kAI)] = mind == 1 ? static_cast<CComponent*>(&babys_mind) : &other_mind;
            babys_mind.is_enabled = true;
            entity.ways[size_t(Way::kLife)] = &life, entity.ways[size_t(Way::kModelUpdater)] = &model;
            ridley.m_preset = 0, ridley.m_shown_loss = 0;
            ridley.died(Hit{});
            std::printf("shows %d goes on %d\n", ridley.m_shown_loss > 0, babys_mind.is_enabled);
            game_entities().m_player = {};
        } else if (what == "front") {
            const uint32_t has = in.next();
            auto& its = *new CCollisionComponent;
            its.entity = &entity;
            fronts[0] = has & 1 ? &its.add(StringId("CharacterFront002"), StringId("damage"), 1, "AABOX2D", true) : nullptr;
            fronts[1] = has & 2 ? &its.add(StringId("CharacterFront001"), StringId("damage"), 1, "AABOX2D", true) : nullptr;
            if (has < 4) entity.ways[size_t(Way::kCollision)] = &its;
            gamma_so.stops_in_last_round = in.next(), gamma.stopping = uint16_t(in.next());
            StepFrame frame;
            frame.seconds = in.real();
            frame.from.put_at(in.vector()), frame.from.take_angles(in.vector());
            frame.to = frame.from;
            frame.carried = in.vector();
            gamma.more_speed = in.vector(), gamma.speed = in.vector(), gamma.added = in.vector();
            for (Moved& each : next_moved) each.m_place = in.vector(), each.m_speed = in.vector(), each.m_added = in.vector();
            MoveState state;
            gamma.move_front(frame, state);
            std::printf("goes to"), say(frame.to.place()), say(gamma.speed), say(gamma.added), std::puts("");
        } else if (what == "queen") {
            delete g_actor_classes, g_actor_classes = nullptr;
            g_actor_classes = new ActorClasses(files);
            if (in.next()) g_actor_classes->load(StringId("queeninside"), "memory:queeninside");
            entity.place.put_at(in.vector());
            g_block_rules.m_hits_are_locked = queen.m_has_place = false;
            queen.m_inside = {};
            game_entities().m_waiting.clear();       // those of before are left as they are
            queen.begin_play();
            std::printf("locked %d has %d", g_block_rules.m_hits_are_locked, queen.m_has_place), say(queen.m_place);
            const CEntity* const made = game_entities().m_waiting.empty() ? nullptr : game_entities().m_waiting[0];
            std::printf(" inside %d", made && queen.m_inside.get() == made);
            if (made) std::printf(" on %d", made->on);
            std::puts("");
        } else if (what == "lists") {
            const uint32_t points = in.next();
            larva.m_doors.clear(), larva.m_points.clear();
            for (uint32_t i = in.next(); i-- > 0;) {
                const std::string name = in.text();
                points ? larva.add_point(name.c_str()) : larva.add_door(name.c_str());
                std::printf("has");
                for (const EntityHandle& each : points ? larva.m_points : larva.m_doors) std::printf(" %s", each.get()->name.c_str());
                std::puts("");
            }
        }
        say_sounds();
        std::puts(".");
    }
    std::_Exit(0);
}
