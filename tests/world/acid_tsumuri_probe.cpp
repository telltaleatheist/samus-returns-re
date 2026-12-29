// The acid tsumuri's trail and what its tree asks, on the requests of tests/world/acid_tsumuri.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/behavior/path_behaviors.h"
#include "game/engine/game_object.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/lua/script_garbage.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/continuous_drool.h"
#include "game/world/fx_component.h"
#include "game/world/trail_collision.h"
#include "game/world/tsumuri_ai.h"
namespace msr::game { const ActionCall::Span* none_of_the_actions(const CEntity&, const char*); }
#define action_tag none_of_the_actions               // this has its own
#include "spit_stand_ins.h"
#undef action_tag

extern "C" {
#include "lauxlib.h"
}

namespace {

constexpr int kTrails = 3;
ActionCall::Span said;
bool says = false;

// A trail of the store, with an effect but no file for one. It is in no group, so the effect only would be on.
struct Trail {
    CEntity* entity;
    CTrailCollision* line;
    HeldEffect& effect = *new HeldEffect;
    Trail(CEntity& its) : entity(&its), line(dynamic_cast<CTrailCollision*>(its.way(Way::kCollision))) {
        static_cast<EffectInPass&>(effect.m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
        auto effects = std::make_unique<CFXComponent>();
        effects->m_kept.push_back({.m_effect = &effect, .m_name = StringId("trail")});
        static CCharClassComponent settings;
        settings.name = StringId("FX"), effects->settings = &settings;
        its.add(std::move(effects));
    }
    void say() const {
        const Vector3 at = entity->place.place(), &began = line->m_began;
        std::printf("trail %x %x %x lasts %x %x began %x %x %x line", bits(at.x), bits(at.y), bits(at.z), bits(line->m_lasts), bits(line->m_goes_at), bits(began.x), bits(began.y), bits(began.z));
        for (const Polygon::Corner& each : line->m_line.m_corners) std::printf(" %x %x", bits(each.at.x), bits(each.at.y));
        std::printf(" speeds");
        for (const float each : line->m_speeds) std::printf(" %x", bits(each));
        std::printf(" '%s' on %d %d %d sleeps %d\n", line->m_effect.c_str(), dynamic_cast<const CFXComponent&>(*entity->way(Way::kFX)).m_kept[0].m_was_on, effect.m_object.particles()->m_emits, effect.m_object.m_can_be_unseen, entity->sleeps);
    }
};
struct Creature {                                    // the settings belong to it
    CCharClassContinuousDroolComponent settings;
    CContinuousDroolComponent drool;
    CTsumuriAIComponent ai;
    CCharClassEnemyMovement move_settings;
    CEnemyMovement moves;
    CHasSpaceInPathCondition space;
};

}  // namespace

const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return says && std::string(tag) == "Tsumuri Activate Acid" ? &said : nullptr; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file("drool");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    g_actor_classes = &classes;
    CCharClass& of = *classes.load(StringId("drool"), "memory:drool");
    of.is_stored = true, of.stored = kTrails;
    of.parts.clear();
    of.parts.push_back(std::make_unique<CCharClassComponent>());
    of.parts[0]->name = StringId("COLLISION"), of.parts[0]->component = StringId("CTsumuriAcidDroolCollision");
    CEntity entity;
    EntityStore* store = nullptr;
    std::vector<Trail> trails;
    std::unique_ptr<Creature> now;
    std::unique_ptr<CWaitForDistanceAction> waits;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto say = [&] {
            const CContinuousDroolComponent& its = now->drool;
            int which = -1;
            for (int i = 0; i < kTrails; ++i)
                if (its.m_trail.get() == trails[size_t(i)].entity) which = i;
            std::printf("drool %d %d", which, its.m_leaves);
            for (const float each : {its.m_began.x, its.m_began.y, its.m_began.z, its.m_angles.x, its.m_angles.y, its.m_angles.z, its.m_anew_in, its.m_goes_at, its.m_went_at, its.m_lasts, its.m_not_for}) std::printf(" %x", bits(each));
            std::puts("");
            const EntityStore::Kept& kept = *store->kept().find(of.name)->value;
            for (int i = 0; i < kTrails; ++i)
                if (!kept.rows[size_t(i)].at_rest) trails[size_t(i)].say();
        };
        if (what == "new") {
            entity.ways = {};
            now = std::make_unique<Creature>();
            for (CComponent* const each : {static_cast<CComponent*>(&now->drool), static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->settings.m_effect = StringId("trail"), now->settings.m_actor = StringId("drool"), now->settings.m_begins_anew_after = words.real();
            now->drool.m_its = &now->settings;
            now->moves.its = &now->move_settings, now->move_settings.along_ground = true;
            now->space.m_entity = &entity;
            trails.clear();
            store = new EntityStore(game_entities(), classes);   // the one before stays with all that it has
            store->make(of, false);
            for (const EntityStore::Row& row : store->kept().find(of.name)->value->rows) trails.emplace_back(*row.entity);
            say();
        } else if (what == "drools") {
            const float delta = words.real();
            const uint32_t how = words.next();
            const float speed = words.real(), wait = words.real();
            entity.place.put_at(words.vector()), entity.place.take_angles(words.vector());
            says = how & 1, entity.sleeps = how & 2;
            said.arguments = std::make_unique<NamedValues>();
            const auto give = [](const char* name, float value, bool is_there, bool is_whole) {
                if (is_there && is_whole) said.arguments->set(StringId(name), int32_t(value));
                else if (is_there) said.arguments->set(StringId(name), value);
            };
            give("DissolveSpeed", speed, how & 4, how & 16), give("WaitTime", wait, how & 8, how & 32);
            if (const CEntity* const trail = now->drool.m_trail.get(); trail && how & 64) const_cast<CEntity*>(trail)->sleeps = true;
            now->drool.step(delta);
            say();
        } else if (what == "away") {
            now->drool.put_away();
            say();
        } else if (what == "path") {
            GroundPath& path = now->ai.m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = path.lines(); left--;) path.m_lengths.append(words.real());
        } else if (what == "space") {
            const uint32_t how = words.next();
            now->moves.walk.m_onward = words.next(), now->moves.walk.m_goes_back = false;
            now->space.m_needed = words.real();
            const float x = words.real(), y = words.real();
            now->moves.walk.m_at = {x, y};
            entity.ways[size_t(Way::kAI)] = how & 1 ? &now->ai : nullptr;
            entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = how & 2 ? &now->moves : nullptr;
            std::printf("space %d\n", now->space.holds());
        } else {
            if (what == "waits") {
                waits = std::make_unique<CWaitForDistanceAction>();
                waits->m_entity = &entity;
                waits->m_distance = words.real(), waits->m_at_least_a_step = words.next();
                entity.place.put_at(words.vector());
                entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves;
                waits->begin();
            } else if (what == "goes") {
                entity.place.put_at(words.vector());
                std::printf("runs %d\n", int(waits->run(0)));
            } else if (what == "hears") {
                waits->stepped(StepListener::How(words.next()));
            } else if (what == "ends") {
                std::printf("aborts %d\n", int(waits->abort()));
                waits->ends(BehaviorStatus::kSuccess);
            }
            std::printf("left %x first %d last %x %x %x hears %d\n", bits(waits->m_left), waits->m_first, bits(waits->m_last.x), bits(waits->m_last.y), bits(waits->m_last.z), waits->m_moves.get() != nullptr);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
