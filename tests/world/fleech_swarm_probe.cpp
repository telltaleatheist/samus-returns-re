// The fleech swarm on the requests of tests/world/fleech_swarm.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/swarm_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/class_table.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/callbacks_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fleech_swarm.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

bool held_by_action = false, seen = false, death_lives = false, there_is_death = false;
HeldEffect* death = nullptr;

struct Mist : EffectInPass {
    bool lives = true, is_death = false;
    int restarts = 0;
    void restart() override { ++restarts; }
    bool is_alive() const override { return is_death ? death_lives : lives; }
};
HeldEffect* new_mist() {
    auto* const its = new HeldEffect(std::make_unique<Mist>(), HeldEffect::kOfParticles);
    static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
    its->m_object.particles()->m_emits = true, its->m_object.m_on = false;
    return its;
}
void say_mist(const char* name, HeldEffect& of) {
    Mist& its = static_cast<Mist&>(of.m_object);
    std::printf("%s %d %d %d %d\n", name, its.m_on, its.particles()->m_emits, its.m_off_at_end, std::exchange(its.restarts, 0) > 0);   // twice at once is as good as once
}

struct Sounds : EntitySounds {
    static inline uint32_t last = 0;
    uint32_t play(const SoundAsked& a) override {
        std::printf("sound %s '%s' %s %x %x %x %x %x %x %d%d%d%d%d\n", a.sound.c_str(), a.joint.c_str(), a.group.c_str(), bits(a.volume), bits(a.nearest), bits(a.farthest), bits(a.pitch), bits(a.fade_in),
                    bits(a.fade_out), a.loops, a.stops_with_action, a.follows, a.stops_with_entity, a.ends_far_off);
        return ++last;
    }
    void stop(const StringId&, float, float) override { std::puts("stop by name"); }
    void stop_later(uint32_t which, float fade_out, float seconds) override { std::printf("ends %u %x %x\n", which, bits(fade_out), bits(seconds)); }
};
struct Life : CEnemyLifeComponent {
    HitResult answer = HitResult::kHurt;
    HitResult hit(Hit& hit) override {
        std::printf("hit %x %d %d %d %d %d %d %x\n", bits(hit.m_damage), hit.m_by == entity, hit.m_always_reacts, hit.m_whatever, hit.m_without_reaction, hit.m_without_turn, hit.m_without_action, hit.m_kinds);
        return answer;
    }
    void die(bool with_action, bool by_player) override { std::printf("dies %d %d\n", with_action, by_player); }
};
struct Moves : CFleechSwarmMovement {
    using CFleechSwarmMovement::place_by_speed;
};
struct Mode : NavigationMode {
    Mode() : NavigationMode(Kind::kStand) {}
    void step(float delta) override { std::printf("mode %x\n", bits(delta)); }
    void released(const Vector3& speed) override { std::printf("released"), say(speed), std::puts(""); }
};
struct Way_ : CFleechSwarmNavigationComponent {
    using CAINavigationComponent::m_mode;
};

struct World {
    CEntity samus, ball, swarm, point, group;
    Sounds sounds, own_sounds;
    CFXComponent samus_fx, ball_fx, swarm_fx;
    Life life, own_life;
    CInventoryComponent items;
    CFleechSwarmEffectsComponent leeches;
    CCharClassFleechSwarmMovement settings;
    CCharClassComponent of_leeches, of_group;
    Moves moves;
    Way_ way;
    Mode mode;
    CFleechSwarmAIComponent ai;
    CFleechSwarmSpawnPointComponent nest;
    CSpawnGroupComponent its_group;
    CFleechSwarmDamageAction damage;
    CParticleEnableEmission emission;
    HeldEffect *of_samus = new_mist(), *of_ball = new_mist(), *of_swarm = new_mist(), *old = new_mist();

    World() {
        const auto keep = [](CFXComponent& in, const char* name, HeldEffect* its) { in.m_kept.push_back({.m_effect = its, .m_name = StringId(name)}); };
        keep(samus_fx, "swarm", of_samus), keep(samus_fx, "swarmdeath", old), keep(ball_fx, "swarm", of_ball), keep(swarm_fx, "swarm", of_swarm);
        for (CEntity* const each : {&samus, &ball, &swarm, &point, &group}) each->on = true, each->waits_for_group = false;
        for (CComponent* const each : std::initializer_list<CComponent*>{&sounds, &samus_fx, &life, &items, &leeches}) each->entity = &samus;
        ball_fx.entity = &ball;
        moves.take_settings(&settings, false);
        for (CComponent* const each : std::initializer_list<CComponent*>{&own_sounds, &swarm_fx, &own_life, &moves, &way, &ai}) each->entity = &swarm;
        nest.entity = &point, its_group.entity = &group;
        of_leeches.name = StringId("FLEECHSWARMEFFECTS"), of_group.name = StringId("SPAWNGROUP"), leeches.settings = &of_leeches, its_group.settings = &of_group;
        leeches.is_enabled = false;
        samus.parts.append(&leeches), group.parts.append(&its_group);
        nest.m_group = EntityHandle(&group), nest.m_not_before = 5;
        swarm.ways[size_t(Way::kAudio)] = &own_sounds, swarm.ways[size_t(Way::kFX)] = &swarm_fx, swarm.ways[size_t(Way::kLife)] = &own_life;
        swarm.ways[size_t(Way::kModelUpdater)] = &own_sounds;   // any: only that there is one
        damage.belong_to(&swarm), emission.belong_to(&swarm);
        game_entities().m_first_player = EntityHandle(&samus), game_entities().m_second_player = EntityHandle(&ball), game_entities().m_player = EntityHandle(&samus);
        Sounds::last = 0, death = nullptr;
    }
    void say_state() {
        std::printf("leeches %d %d %d %d %x %x %u %u %u\n", int(leeches.m_state), leeches.m_begins, leeches.is_enabled, leeches.m_death != nullptr, bits(leeches.m_ended_at), bits(leeches.m_until_next), leeches.m_pursuit, leeches.m_tear,
                    leeches.m_alarm);
        say_mist("samus", *of_samus), say_mist("ball", *of_ball), say_mist("own", *of_swarm), say_mist("old", *old);
        if (death) std::printf("death"), say(death->m_object.m_place.place()), std::puts(""), say_mist("death", *death);
    }
};

}  // namespace

// In place of the game's, which would need the actions of a file, the screen and the pools of effects.
bool msr::game::action_has(const CEntity&, const char* tag) { return held_by_action && std::string(tag) == "Ignore AI Navigation"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3& at) { return seen && at.x > 0; }

namespace msr::game {

EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::fire(const StringId&, const Vector3&, const Vector3&, float, const Vector3&) { return nullptr; }
HeldEffect* SharedEffects::take(const StringId& name, bool ahead, EffectKind kind) {
    std::printf("makes %s %d %d\n", name.c_str(), ahead, int(kind));
    if (!there_is_death) return nullptr;
    death = new_mist(), static_cast<Mist&>(death->m_object).is_death = true;
    return death;
}
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) { std::puts("gives it back"), death = nullptr; }
void SharedEffects::begin(HeldEffect*) {}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects effects;
    return effects;
}
void end_shared_effects() {}

}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    auto& numbers = CTunableCharClassAttackComponent::s_tunable;
    CFleechSwarmSound::s_tunable.relax = String("relax"), CFleechSwarmSound::s_tunable.pursuit = String("pursuit");
    auto& of_her = CFleechSwarmEffectsSound::s_tunable;
    of_her.death_1 = String("death_1"), of_her.death_2 = String("death_2"), of_her.tear = String("tear"), of_her.pursuit = String("of_her");
    World* now = nullptr;
    ScenarioEntities level{game_entities()};
    Collider* const area = new Collider;             // from 0 to 100, either way
    {
        auto shape = std::make_unique<PolygonsShape>();
        Polygon square;
        square.m_closed = true;
        for (const Vector2 corner : {Vector2{0, 0}, Vector2{0, 100}, Vector2{100, 100}, Vector2{100, 0}}) square.m_corners.append({corner, 1});
        shape->m_polygons.append(square), area->m_shape = std::move(shape);
    }
    CEntity made_it;
    made_it.name = StringId("nest");
    CSpawnPointComponent maker;
    CCharClassComponent of_maker;
    of_maker.name = StringId("SPAWNPOINT"), maker.settings = &of_maker, maker.entity = &made_it, maker.m_area.reset(area);
    made_it.parts.append(&maker);
    game_entities().add(&made_it), game_entities().settle();

    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "new") {
            now = new World;                         // the last one stays: handles point to it
            now->swarm.made_by = StringId("nest");
            numbers.fleech_swarm_default = real(), numbers.fleech_swarm_rate = real();
            now->settings.m_top_speed = real(), now->settings.m_speed_up = real();
            g_game->m_game_time = 0, g_game->m_waters = 0;
            crt::seed_random(next());
            std::puts("."), std::fflush(stdout);
            continue;
        }
        World& w = *now;
        CFleechSwarmEffectsComponent& leeches = w.leeches;
        if (what == "scene") {                       // who plays, water, the time, her life, and what sounds have ended
            const uint32_t plays = next();
            game_entities().m_player = EntityHandle(plays == 0 ? &w.samus : plays == 1 ? &w.ball : nullptr);
            g_game->m_waters = int32_t(next()), g_game->m_game_time = real();
            const uint32_t lives = next();           // 0: no part, 1: she lives, 2: she is dead
            w.samus.ways[size_t(Way::kLife)] = lives ? &w.life : nullptr;
            w.life.m_state = decltype(w.life.m_state)(lives == 2 ? 2 : 0), w.life.answer = next() ? HitResult::kHurt : HitResult::kCannotBeHurt;
            const uint32_t ended = next();
            if (ended & 1) leeches.m_pursuit = 0;
            if (ended & 2) leeches.m_tear = 0;
            if (ended & 4) leeches.m_alarm = 0;
            if (ended & 8) w.ai.m_sound = 0;
            const uint32_t effects = next();
            w.samus.ways[size_t(Way::kFX)] = effects & 1 ? &w.samus_fx : nullptr, w.ball.ways[size_t(Way::kFX)] = effects & 2 ? &w.ball_fx : nullptr;
            w.samus.ways[size_t(Way::kAudio)] = &w.sounds;
            there_is_death = effects & 4, death_lives = effects & 8;
            static_cast<Mist&>(w.of_swarm->m_object).lives = effects & 16;
            const Vector3 at = three();
            w.samus.place.put_at(at), w.ball.place.put_at(at);
        } else if (what == "begins") {
            leeches.begin();
        } else if (what == "steps") {
            leeches.step(real());
        } else if (what == "enters") {
            leeches.entered(level);
        } else if (what == "leaves") {
            leeches.left(level);
        } else if (what == "changes") {
            leeches.stops_playing(next() ? &w.ball : &w.samus);
        } else if (what == "since") {
            std::printf("since %x\n", bits(leeches.since_end()));
        } else if (what == "sounds") {               // the creature's own step; its base does nothing without settings
            w.ai.step(real());
            std::printf("pursues %d %u\n", w.ai.m_pursues, w.ai.m_sound);
        } else if (what == "struck") {
            Hit hit;
            w.swarm.sleeps = next();
            std::printf("answer %d sleeps %d\n", int(w.ai.met_hit(hit)), w.swarm.sleeps);
        } else if (what == "moves" || what == "there") {
            Moves& m = w.moves;
            m.how_much = real(), m.m_change = real(), m.m_asked_much = real(), m.origin = three(), m.m_there = three(), m.way = three(), m.look = three(), m.real_speed = three();
            m.was_asked = false;
            const uint32_t which = next();
            const Vector3 way = three(), look = three(), place = three();
            const float much = real(), delta = real();
            if (what == "there") m.ask_to_go_there(way, look, much, place);
            else m.ask_to_go(which & 1 ? &way : nullptr, which & 2 ? &look : nullptr, which & 4 ? &much : nullptr);
            const Vector3 to = m.place_by_speed(delta);
            std::printf("to"), say(to), std::printf(" much %x %x %x", bits(m.how_much), bits(m.m_change), bits(m.m_asked_much));
            say(m.m_there), say(m.way), say(m.look), say(m.real_speed), std::printf(" %x %d\n", bits(m.real_speed_length), m.was_asked);
        } else if (what == "hangs") {
            const uint32_t on = next();
            CEntity* const all[] = {&w.samus, &w.ball, &w.group};
            w.moves.m_on = on < 3 ? EntityHandle(all[on]) : EntityHandle();
            w.swarm.on = false;
            w.moves.step(0);
            w.swarm.on = true;
            CEntity* const its = w.moves.m_on.get();
            std::printf("on %d\n", its == &w.samus ? 0 : its == &w.ball ? 1 : its ? 2 : 3);
        } else if (what == "way") {
            Way_& n = w.way;
            const uint32_t how = next();
            n.m_has_order = how & 1, n.m_is_held = how & 2, held_by_action = how & 4;
            w.own_life.m_state = decltype(w.own_life.m_state)(how & 8 ? 2 : 0);
            n.m_mode = how & 16 ? &w.mode : nullptr;
            w.swarm.ways[size_t(Way::kMovement)] = &w.moves;
            w.moves.how_much = real(), w.moves.was_asked = false, w.moves.m_there = {0, 0, 0};
            n.m_place = three(), n.m_way = three(), n.m_look = three(), n.m_how_much = real();
            w.mode.m_place = three(), w.mode.m_look = three(), w.mode.m_how_much = real();
            w.swarm.place.put_at(three());
            w.moves.m_change = 0;
            n.step(real());
            std::printf("held %d", n.m_is_held), say(n.m_place), say(n.m_way), say(n.m_look), std::printf(" %x moves", bits(n.m_how_much));
            if (w.moves.was_asked) say(w.moves.way), say(w.moves.look), std::printf(" %x", bits(w.moves.m_asked_much)), say(w.moves.m_there);
            std::puts("");
        } else if (what == "nest") {
            const uint32_t how = next();
            const float amount = real(), pause = real(), since = real();
            CFleechSwarmSpawnPointComponent& nest = w.nest;
            w.items.set(StringId("ITEM_GRAVITY_SUIT"), amount);
            w.samus.ways[size_t(Way::kInventory)] = how & 1 ? &w.items : nullptr;
            nest.is_enabled = how & 2, w.point.on = how & 4;
            nest.m_group = how & 8 ? EntityHandle(&w.group) : EntityHandle();
            if (how & 16) nest.prepare();
            else nest.m_leeches = ObjectRef();
            w.its_group.m_pause = pause, w.its_group.m_again = false, nest.m_died = false;
            const bool may = nest.may_make(since);
            std::printf("may %d on %d\n", may, nest.is_enabled);
        } else if (what == "goes_over") {
            const uint32_t how = next();
            game_entities().m_going.clear();
            w.swarm.is_going = false, w.swarm.ways[size_t(Way::kMovement)] = &w.moves, w.moves.m_on = EntityHandle();
            if (how & 1) w.damage.begin();
            if (how & 2) std::printf("runs %d\n", int(w.damage.run(0)));
            if (how & 4) w.damage.ends(BehaviorStatus::kSuccess);
            CEntity* const its = w.moves.m_on.get();
            std::printf("on %d going %d\n", its == &w.samus ? 0 : its == &w.ball ? 1 : its ? 2 : 3, w.swarm.is_going);
        } else if (what == "emits") {
            CParticleEnableEmission& e = w.emission;
            const uint32_t how = next();
            e.m_name = StringId(how & 1 ? "swarm" : how & 2 ? "other" : ""), e.m_on = how & 4, e.m_then_off = how & 8, e.m_waits = how & 16;
            e.begin();
            std::printf("runs %d %d\n", int(e.run(0)), int(e.abort()));
        } else if (what == "asks") {
            const uint32_t how = next();
            CIsMarkedToDelete marked;
            CIsPlayerInWater water;
            CIsEntityInFrustum view;
            w.swarm.is_going = how & 1, seen = how & 2, view.m_target = how & 4;
            for (CBaseCondition* const each : std::initializer_list<CBaseCondition*>{&marked, &water, &view}) each->belong_to(&w.swarm);
            w.swarm.place.put_at({how & 8 ? 1.0f : -1.0f, 0, 0});
            std::printf("asks %d %d %d\n", marked.holds(), water.holds(), view.holds());
            w.swarm.is_going = false;
        }
        w.say_state();
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
