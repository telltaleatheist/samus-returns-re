// The machine that chases Samus in Area 4, on the requests of tests/world/diggernaut_chase.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/scene.h"
#include "game/reflection/class.h"
#include "game/sound/game_music.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_chase.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/player_life.h"
#include "game/world/scenario.h"
#include "sounds_noted.h"

namespace {

constexpr uint32_t kBlocks = 8;                      // that can be broken

std::vector<Touch> met_by_drill;
std::optional<Touch> met_by_other;
float path_rate;
Vector3 goes;
bool fights, dies;

struct Machine : CManicMinerBotHiddenMovement {
    std::vector<bool> emits = std::vector<bool>(kImpacts);
    float path_seconds(float seconds) const override {
        std::printf("path from %x for %x\n", bits(m_at), bits(seconds));
        return crt::canonical(seconds * path_rate);
    }
    Vector3 path_way(float seconds) const override { return std::printf("goes from %x for %x\n", bits(m_at), bits(seconds)), goes; }
    bool touches(const Collider&, uint32_t layers, TouchListener& told) const override {
        std::printf("looks in %x\n", layers);
        if (layers != 0x20) {
            for (const Touch& each : met_by_drill) told.touched(each);
            return !met_by_drill.empty();
        }
        if (met_by_other) told.touched(*met_by_other);
        return met_by_other.has_value();
    }
    void emit(HeldEffect& effect, bool on) override { emits[size_t(std::ranges::find(m_impacts, &effect) - m_impacts.begin())] = on; }
    void ask_music(sound::MusicState state, float in) override { std::printf("music %u %x\n", uint32_t(state), bits(in)); }
    bool music_fights() const override { return fights; }
    void tell_level(int32_t stage, bool alive) override { std::printf("stage %d is over %d\n", stage, alive); }
};

struct Follows : CMetroidCameraCtrl {
    float distance = 0;
    Vector3 eye_offset() const override { return {0, 0, distance}; }
};

struct Seen : CComponent {
    void set_visible(bool visible) override { std::printf("shown %d\n", visible); }
};

struct Drill : Shape {
    Bounds3 of;
    ShapeKind kind() const override { return ShapeKind::kPolygons; }
    Bounds3 box(const Matrix&) override { return of; }
    std::unique_ptr<Shape> copy() const override { return nullptr; }
};

struct Life : CPlayerLifeComponent {
    const CEntity* machine = nullptr;
    HitResult hit(Hit& by) override {
        std::printf("hit %x by it %d %d%d%d turned %d for %x edge %x at", bits(by.m_damage), by.m_by == machine, by.m_always_reacts, by.m_whatever, by.m_without_turn, by.m_turns_to.has_value(), by.m_kinds, by.m_edge);
        say(by.m_contact.m_at), say(by.m_contact.m_toward), say(by.m_contact.m_normal), std::printf(" %x %x looks", bits(by.m_contact.m_share), by.m_contact.m_says);
        say(by.m_turns_to.value_or(Vector3{9, 9, 9})), std::puts("");
        if (dies) m_state = State::kDead;
        return HitResult::kHurt;
    }
};

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    g_frame_drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));   // without a pass, from which the effects would be taken
    g_frame_drawing->m_scene = static_cast<Scene*>(std::calloc(1, sizeof(Scene)));
    auto& actions = *new ActionGroup(StringId("Default"));   // it stays to the end, as all of these
    constexpr const char* kActions[] = {"walkright", "walkleft", "path1", "path2", "path3"};
    ActionSet* const set = fill(actions, kActions);
    CEntity &entity = *new CEntity, &hers = *new CEntity, &other = *new CEntity, &camera = *new CEntity;
    new Player(entity, "it", actions);
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    game_entities().m_player = game_entities().m_first_player = EntityHandle(&hers);
    entity.parts.append(new Seen);
    entity.ways[size_t(Way::kAudio)] = new SoundsNoted;
    auto& effects = *new CFXComponent;
    effects.entity = &entity;
    entity.ways[size_t(Way::kFX)] = &effects;
    auto& cameras = *new CCameraComponent;
    auto& follows = *new Follows;
    follows.m_name = StringId("METROID");
    cameras.m_controllers.append(&follows);
    camera.ways[size_t(Way::kCamera)] = &cameras;
    game_entities().m_waiting.push_back(&camera);
    for (const auto& [name, field] : {std::pair{"CAM_ManicMinerBotRun", 1.0f}, std::pair{"CAM_Default", 2.0f}}) {
        CLogicCamera& its = level.m_cameras.emplace_back();
        its.name = StringId(name), its.fov_x = field;
    }
    auto& colliders = *new CCollisionComponent;
    auto& drill_shape = *new Drill;
    for (const char* const name : {"Drill", "DrillPlayer"}) {
        auto& row = colliders.m_rows.emplace_back();
        row.m_name = StringId(name), row.m_goes_along = false, row.m_collider = std::make_unique<Collider>();
        row.m_collider->m_name = row.m_name;
    }
    Collider& drill = *colliders.m_rows[0].m_collider;
    drill.m_shape.reset(&drill_shape), drill.m_bounds_are_old = false;
    entity.ways[size_t(Way::kCollision)] = &colliders;
    auto& life = *new Life;
    life.entity = &hers, life.machine = &entity;
    hers.ways[size_t(Way::kPlayerLife)] = &life;
    g_level_shapes = new LevelShapes;
    g_level_blocks = new Blocks(g_level_shapes->m_space);
    std::vector<Block*> blocks;
    for (uint32_t i = 0; i < kBlocks; ++i) blocks.push_back(g_level_blocks->hide_item(BlockKind::kPowerBeam, {100.0f * float(i), 0, 0}, StringId()));
    // By number: nobody's, the level's, of blocks but none of them, hers, another's, and from 8 on the blocks.
    CCollisionComponent &part_of_her = *new CCollisionComponent, &part_of_other = *new CCollisionComponent;
    part_of_her.entity = &hers, part_of_other.entity = &other;
    std::vector<std::unique_ptr<Collider>> met;
    for (const Whose whose : {Whose::kNobodys, Whose::kLevels, Whose::kBlocks, Whose::kEntitys, Whose::kEntitys}) met.push_back(std::make_unique<Collider>()), met.back()->m_whose = whose;
    met[3]->m_part = &part_of_her, met[4]->m_part = &part_of_other;

    auto& settings = *new CCharClassManicMinerBotHiddenMovement;
    Machine* machine = nullptr;
    const StringId kStage("ManicMinerBotChaseStageIdx"), kOver("ChaseFinished"), kPlayer("PLAYER");
    Blackboard& board = g_game->kept(GameObject::Kept::kNow);
    const uint32_t section = section_of_level();
    const auto touch = [&](Words& in) {
        Touch its;
        const uint32_t whose = in.next();
        its.m_collider = whose < 8 ? met[whose].get() : &blocks[whose - 8]->m_group->m_collider;
        its.m_edge = in.next();
        its.m_contact.m_at = in.vector(), its.m_contact.m_toward = in.vector(), its.m_contact.m_normal = in.vector();
        its.m_contact.m_share = in.real(), its.m_contact.m_says = in.next();
        return its;
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        cameras.m_field = 0, fights = false;
        if (what == "new") {
            machine = new Machine;
            machine->take_settings(&settings, false);
            machine->entity = &entity;
            for (int32_t i = 0; i < CManicMinerBotHiddenMovement::kImpacts; ++i) machine->m_impacts.push_back(new HeldEffect);
            entity.ways[size_t(Way::kMovement)] = machine;
            board.remove(section);
            life.m_state = CLifeComponent::State::kAlive;
            auto& t = CTunableManicMinerBotHiddenMovement::s_tunable;
            for (float* const each : {&t.camera_extra_z_distance, &t.camera_safe_zone, &t.rubber_band_min_distance, &t.rubber_band_max_distance, &t.rubber_band_min_distance_speed_factor, &t.rubber_band_max_distance_speed_factor})
                *each = in.real();
            for (CLogicCamera& each : level.m_cameras) each.min_extra_z_distance = each.max_extra_z_distance = 0;
            follows.m_target_ends = follows.m_eye_ends = {};
            level.m_points.clear();
            for (const char* const name : {"LM_Stage1Start", "LM_Stage2Start", "LM_Stage3Start"})
                if (in.next()) {
                    LevelPoint& its = level.m_points.emplace_back();
                    its.name = StringId(name), its.at = in.vector(), its.angles = in.vector();
                }
            for (const char* const name : {"path1", "path2", "path3"}) const_cast<Action*>(set->find(StringId(name), 0))->seconds = in.real();
            entity.place = {}, goes = {0, 0, 0};
        } else if (what == "begin") {
            const uint32_t over = in.next(), stage = in.next();
            board.remove(section);
            if (over) board.set(section, kOver, over == 2);
            if (stage) board.set(section, kStage, int32_t(stage) - 2);
            fights = in.next();
            machine->begin_play();
        } else if (what == "script") {
            const float stage = in.real();
            const auto again = uint8_t(in.next());
            fights = in.next();
            MemoryStream given;
            given.write(&stage, sizeof stage), given.write(&again, sizeof again);
            life.m_state = CLifeComponent::State::kAlive;
            machine->start_stage(given);
        } else if (what == "safe") {
            machine->player_is_safe();
        } else if (what == "dead") {
            machine->player_is_dead();
        } else if (what == "goes") {
            const float delta = in.real();
            entity.place.take_angles({0, 0, 0}), entity.place.take_angles(in.vector());
            goes = in.vector();
            machine->take_step(delta);
        } else if (what == "renew") {
            machine->renew();
        } else if (what == "away") {
            machine->put_away();
        } else if (what == "step") {
            const float delta = in.real();
            path_rate = in.real(), fights = in.next(), dies = in.next();
            if (in.next()) life.m_state = CLifeComponent::State::kDead;
            hers.place.put_at(in.vector());
            drill.m_bounds.least = {in.real(), in.real()}, drill.m_bounds.most = {in.real(), in.real()};
            drill_shape.of.least.y = in.real(), drill_shape.of.most.y = in.real();
            follows.distance = in.real(), follows.m_now.field = in.real();
            met_by_drill.clear(), met_by_other.reset();
            for (uint32_t left = in.next(); left; --left) met_by_drill.push_back(touch(in));
            if (in.next()) met_by_other = touch(in);
            machine->step(delta);
            for (uint32_t i = 0; i < kBlocks; ++i)
                if (blocks[i]->m_state == BlockState::kBroken) std::printf("broken %u\n", i), g_level_blocks->set_state(*blocks[i], BlockState::kStanding, false);
        }
        say_sounds();
        if (cameras.m_field != 0) std::printf("camera %s\n", cameras.m_field == 1 ? "CAM_ManicMinerBotRun" : "CAM_Default");
        String key(""), start("");
        if (board.get(kPlayer.hash(), StringId("CheckPointKey"), &key)) board.get(kPlayer.hash(), StringId("StartPoint"), &start), std::printf("keeps %s at %s\n", key.c_str(), start.c_str());
        board.remove(kPlayer.hash());
        int32_t kept = -9;
        board.get(section, kStage, &kept);
        std::printf("=kept %d far %x %x\n", kept, bits(level.m_cameras[0].min_extra_z_distance), bits(level.m_cameras[0].max_extra_z_distance));
        std::printf("=stage %d safe %d dead %d chases %d open %d sound '%s' %x\n", machine->m_stage, machine->m_player_is_safe, machine->m_player_is_dead, machine->m_chases, machine->m_span_is_open, machine->m_sound_file.c_str(),
                    bits(machine->m_sound_since));
        std::printf("=at %x", bits(machine->m_stage < 0 && what == "new" ? 0.0f : machine->m_at)), say(entity.place.place()), say(entity.place.angles()), std::puts("");
        std::printf("=ends %x %x %x %x\n", bits(follows.m_target_ends.least), bits(follows.m_target_ends.most), bits(follows.m_eye_ends.least), bits(follows.m_eye_ends.most));
        std::printf("=looks");
        for (const float ahead : {-900.0f, -50.0f, 0.0f, 700.0f, std::numeric_limits<float>::quiet_NaN()}) std::printf(" %x %x", bits(follows.m_target_ends.hold(ahead)), bits(follows.m_eye_ends.hold(ahead)));
        std::printf("\n");
        std::printf("=spans");
        for (const auto& each : machine->m_spans) std::printf(" %x %x", bits(each.from), bits(each.to));
        std::printf("\n=shows %d\n", machine->m_shown);
        for (size_t i = 0; i < machine->m_impacts.size(); ++i) {
            const HeldEffect& its = *machine->m_impacts[i];
            std::printf("=impact %zu on %d %d", i, its.m_object.m_on, int(machine->emits[i])), say(its.m_object.m_place.place()), std::puts("");
        }
        std::puts("."), std::fflush(stdout);
    }
}
