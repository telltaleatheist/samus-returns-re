// Our side of tests/world/dna_taking.py. stdin: a request to a line; stdout: what it does, all that the part keeps and what it changed, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "game/lua/lua_config.h"
#include "lauxlib.h"
#include "lua.h"

#include "../audio/asked_music.h"
#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/dna_camera.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene_layers.h"
#include "game/lua/script_garbage.h"
#include "game/minimap/minimap.h"
#include "game/reflection/class_table.h"
#include "game/tunables/world_tunables.h"
#include "game/world/ai_component.h"
#include "game/world/dna_movement.h"
#include "game/world/dna_seal.h"
#include "game/world/dna_taking.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading_steps.h"
#include "game/world/enemy_life.h"
#include "game/world/life_component.h"
#include "game/world/player_change.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"
#include "made_up_actions.h"
#include "panels_noted.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

template <List<SubAreaState> SubAreas::* kIts> struct Rooms {
    friend List<SubAreaState> SubAreas::* rooms() { return kIts; }
};
List<SubAreaState> SubAreas::* rooms();
template struct Rooms<&SubAreas::m_states>;

struct Follows : CADNCameraCtrl {
    void begin(CameraObject&) override {}
    void end() override {}
    void came() override { std::puts("the camera begins"); }
    void aim(float delta, bool jumps) override { std::printf("the camera aims %x %d\n", bits(delta), jumps); }
};
struct Filmed : CAnimatedCameraCtrl {
    void end() override {}
    void went() override {}
};
struct Moves : CSamusMovement {
    void ground_changed() override { std::puts("the ground changed"); }
    void stop(bool starts) override { std::printf("stops %d\n", starts); }
    void input_ends() override {}
    void stand_at(const Vector3& place) override { entity->place.put_at(place); }
    void input_begins() override {}
};
struct Usable : CMetroidDNAUsableComponent {
    void find() override { m_was_found = true, std::puts("the seal is found"); }
    void take_found(bool found) { m_was_found = found; }
};

// Two effects of hers, each of particles or of none.
struct Effects : CFXComponent {
    void make(CEntity& of, bool particles, std::initializer_list<const char*> names) {
        entity = &of;
        for (const char* const each : names) {
            auto* const its = new HeldEffect;
            its->m_marks = particles ? HeldEffect::kOfParticles : kNoPass;
            if (particles) static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
            its->m_object.set_on(false);
            Kept& kept = m_kept.emplace_back();
            kept.m_effect = its, kept.m_name = StringId(each);
        }
    }
};

int print_call(lua_State* state) {
    std::printf("script %s", lua_tostring(state, lua_upvalueindex(1)));
    for (int i = 1; i <= lua_gettop(state); ++i) {
        if (lua_isboolean(state, i)) std::printf(" %d", lua_toboolean(state, i));
        else if (lua_isnumber(state, i)) std::printf(" %x", bits(float(lua_tonumber(state, i))));
    }
    std::puts("");
    return 0;
}
void hears(const char* table, std::initializer_list<const char*> names) {
    lua_State* const L = lua::g_state;
    lua_newtable(L);
    for (const char* const each : names) {
        lua_pushstring(L, (std::string(table) + "." + each).c_str());
        lua_pushcclosure(L, print_call, 1);
        lua_setfield(L, -2, each);
    }
    lua_setfield(L, LUA_GLOBALSINDEX, table);
}

// Everything that a round of requests goes on with. What the one before had stays to the end, as nothing here takes it apart.
struct Round {
    CEntity her, creature, dna, seal, start_point, group, point;
    CADNScannerUserComponent takes;
    MadeUpActions actions{her, {"recievedna", "relaxanalogwidedna", "relaxanalogwidednapull", "relaxshot", "recievednalastinitleft", "recievednalastinitright", "recievednalastendleft", "recievednalastendright", "other"}};
    bool is_filmed = false;                            // another camera is at play
    std::string begun;                                 // what her actions begin with, before each request
    CEnemyLifeComponent life, its_life;
    CInputComponent input;
    CInventoryComponent items;
    CScriptComponent script;
    CAIComponent ai;
    CCharClassAIComponent its_ai;
    CADNMovementComponent flies;
    Usable* usable = new Usable;
    CSpawnPointComponent spawns;
    CSpawnGroupComponent spawn_group;
    Moves moves;
    Effects effects, its_effects;
    CCharClassComponent named[4];
    CCharClassMovementComponent flight;
    CCameraComponent camera_part;
    CameraObject view;
    Follows follows;
    Filmed filmed;
    KeptCameraAnimation film;
    SubAreas areas;
    SubArea room;
    Minimap map;
};
Round* now = nullptr;

void give(CEntity& to, CComponent& part, CCharClassComponent& settings, const char* name) {
    settings.name = StringId(name);
    part.take_settings(&settings, false), part.entity = &to, to.parts.append(&part);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    g_clock = new GameClock;
    make_scenario(String("a level"), String("a level"));
    listen_to_sounds();
    lua::g_state = luaL_newstate();
    hears("Scenario", {"ActivateDefaultCamera"}), hears("CurrentScenario", {"OnDNAScanningFinished"}), hears("guicallbacks", {"OnFadeOutStart"});
    hears("FirstTimeDNAStatueHint", {"OnEnterWithDNA", "SetHintUseDNAExecuted"}), hears("Dna", {"StartADNAbsorb", "FinishADNAbsorb", "IncrementADN"});
    CEntity camera;                                    // one for all, which the lists remember
    camera.name = StringId("the camera"), camera.on = true, camera.waits_for_group = false;
    sound::MusicStates& music = music_that_is_asked();
    const StringId kGame("GAME"), kPlayer("PLAYER"), kSeal("CurrentDNAMechID"), kLevel("CurrentDNAMechScenario"), kWants("CurrentDNAMechMax"), kDefeated("DEFEATED_ENEMIES");
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto text = [&words] { std::string its; return words >> its, its == "-" ? std::string() : its; };
        if (what == "new") {
            begin_panels();
            g_game->m_board.clear();
            ScreenFade& fade = g_game->m_first_fade;
            fade.m_fade_in_waits = false, fade.m_delay = fade.m_seconds = fade.m_alpha = fade.m_rectangle->m_length = 0;
            const uint32_t has = next();
            now = new Round;
            Round& r = *now;
            EntityLists& lists = game_entities();
            lists.m_player_is_stepping = true;         // what she is to become waits, and is told of here
            lists.m_player = lists.m_first_player = EntityHandle(&r.her);
            for (CEntity* const each : {&r.her, &r.creature, &r.dna, &r.seal}) each->on = true, each->waits_for_group = false;
            give(r.her, r.takes, r.named[0], "ADNSCANNERUSER");
            auto top = std::make_unique<AnimationTree::Named>();
            top->nodes.push_back(&r.actions.m_node), top->name = StringId("Top");
            r.actions.m_tree.m_named.push_back(std::move(top));
            r.life.entity = &r.her, r.input.entity = &r.her, r.items.entity = &r.her, r.moves.entity = &r.her;
            const auto with = [&](uint32_t bit, CEntity& whose, Way way, CComponent& its) { its.entity = &whose, whose.ways[size_t(way)] = has & bit ? &its : nullptr; };
            with(1, r.her, Way::kAnimation, r.actions.m_part), with(2, r.her, Way::kLife, r.life), with(4, r.her, Way::kInput, r.input), with(8, r.her, Way::kInventory, r.items);
            with(0x10, r.her, Way::kPlayerMovement, r.moves), with(0x20, r.her, Way::kFX, r.effects), with(0x40, r.creature, Way::kAI, r.ai), with(0x80, r.creature, Way::kLife, r.its_life);
            with(0x200, r.dna, Way::kScript, r.script);
            r.flight.name = StringId("ADN");
            r.flies.take_settings(&r.flight, false), r.flies.entity = &r.dna;
            if (has & 0x100) r.dna.parts.append(&r.flies);
            r.script.m_name.set("Dna");
            r.effects.make(r.her, has & 0x800, {"dnadata_catch", "dna_absorb"});
            if (has & 0x800) r.its_effects.make(r.dna, true, {"leak"}), r.its_effects.m_kept[0].m_effect->m_object.set_on(true);
            with(0x400, r.dna, Way::kFX, r.its_effects);
            r.ai.take_settings(&r.its_ai, false), r.ai.entity = &r.creature;
            if (has & 0x1000) r.camera_part.m_controllers.append(&r.follows);
            r.follows.m_name = StringId("ADN"), r.follows.m_part = &r.camera_part;
            r.camera_part.m_camera = &r.view;
            camera.ways[size_t(Way::kCamera)] = has & 0x2000 ? &r.camera_part : nullptr;
            r.room.m_name = StringId("collision_camera_004");
            (r.areas.*rooms()).append(SubAreaState{});
            (r.areas.*rooms()).begin()->m_area = &r.room;
            g_sub_areas = &r.areas;
            g_minimap = has & 0x4000 ? &r.map : nullptr;
            r.filmed.m_animation = has & 0x8000 ? &r.film : nullptr;
            r.seal.name = StringId("LE_ChozoUnlockAreaDNA");
            if (has & 0x10000) give(r.seal, *r.usable, r.named[1], "USABLE");
            r.point.name = StringId("a point"), r.group.name = StringId("SG_a_group");
            give(r.point, r.spawns, r.named[2], "SPAWNPOINT"), give(r.group, r.spawn_group, r.named[3], "SPAWNGROUP");
            r.start_point.name = StringId("ST_a_group_Checkpoint");
            lists.m_stepped = EntityTable(), lists.m_idle = EntityTable();
            for (CEntity* const each : {&r.point, &r.group, &camera}) lists.m_stepped.add(each->name, each);
            if (has & 0x20000) lists.m_stepped.add(r.seal.name, &r.seal);
            if (has & 0x40000) lists.m_stepped.add(r.start_point.name, &r.start_point);
            sound::MusicStatesLook::begin(music, sound::MusicState::kRelax);
            r.takes.pre_begin_play();
        }
        Round& r = *now;
        CADNScannerUserComponent& t = r.takes;
        Blackboard& board = g_game->m_board;
        if (what == "level") {
            g_game->m_scenario = StringId(text().c_str());
        } else if (what == "board") {                  // what is known of the seal that is next, how many she has, and the dead of that kind
            board.set(kGame.hash(), kSeal, String(text().c_str())), board.set(kGame.hash(), kLevel, String(text().c_str())), board.set(kGame.hash(), kWants, int32_t(next()));
            for (const char* const level : {"s000_surface", "s010_area1"})
                for (const char* const seal : {"LE_ChozoUnlockAreaDNA", "LE_Other"}) board.set(StringId(level).hash(), StringId((std::string("entity_") + seal + "_usedDNA").c_str()), int32_t(next()));
            r.items.set(StringId("ITEM_ADN"), real());
        } else if (what == "poke") {
            t.m_for = real(), t.m_creature_gone_for = real(), t.m_takes_for = real(), t.m_near = real(), t.m_seal_for = real(), t.m_seal_seconds = real(), t.m_ends_in = real(), t.m_goes_in = real();
            t.m_camera_is_back = next(), t.m_took = next(), t.m_draws = next(), t.m_music_stays = next(), t.m_seal_is_known = next(), t.m_counted = next(), t.m_seal_step = int32_t(next());
        } else if (what == "around") {
            auto& settings = CTunableADNScannerUserComponent::s_tunable;
            settings.follow_camera_exit_interp_in_scene_time = real(), settings.first_time_fade_step_time = real(), settings.first_time_faded_idle_time = real();
            for (CEntity* const each : {&r.her, &r.creature, &r.dna}) {
                const float x = real(), y = real(), z = real();
                each->place.put_at({x, y, z});
            }
            const float x = real(), y = real();
            r.her.place.take_angles({x, y, 0});
            r.her.drift_factor = real();
            r.moves.on_ground = next();
            music.m_is_kept = next();
            r.film.m_seconds = real();
            r.begun = text();
            const float seconds = real();
            for (auto* each = r.actions.m_set->actions.first(); each; each = each->next) each->value->seconds = seconds;
            r.is_filmed = next();
            r.ai.m_tells_point = next();
            r.its_ai.m_defeated_class = StringId(text().c_str());
            r.creature.made_by = StringId(next() ? "a point" : "");
            r.spawns.m_group = EntityHandle(next() ? &r.group : nullptr);
            t.m_places.m_she_stays = next();
            t.m_places.m_hers = {7, 7, 7};
            g_game->m_first_fade.m_fade_in_waits = next(), g_game->m_first_fade.m_rectangle->m_is_fading = next();
            r.usable->take_found(next());
        } else if (what == "creature") {
            t.m_creature = EntityHandle(next() == 1 ? &r.creature : nullptr);
        } else if (what == "dna") {
            t.m_dna = EntityHandle(next() == 1 ? &r.dna : nullptr);
        }
        const auto before = r.her.place.place();
        r.camera_part.m_at_play.clear();
        if (r.is_filmed) r.camera_part.m_at_play.append(&r.filmed);
        r.actions.now_plays(r.begun);
        r.actions.m_node.m_playing.m04 = r.actions.m_node.m_playing.m10 = 0;
        r.flies.m_state = CADNMovementComponent::State::kHangs, r.flies.m_way = {9, 9, 9};
        r.its_life.mB0 = false, r.dna.is_going = false, game_entities().m_going.clear();
        r.follows.m_is_over = r.follows.m_goes_back = false, r.follows.m_dna = EntityHandle();
        r.map.m_follows_camera = false, r.map.m_moves_for = 0;
        board.set(kPlayer.hash(), StringId("CheckPointKey"), String("none")), board.set(kPlayer.hash(), StringId("StartPoint"), String("none"));
        board.set(StringId("Legend").hash(), StringId("systemmechdnaoff"), 0);
        g_game->m_change = PlayerChange::kNone;
        if (what == "dies") {
            CTypedObject* const given[] = {&r.creature, &r.creature, &t, nullptr, nullptr, nullptr};
            if (const uint32_t which = next()) t.get_class()->function(StringId("OnADNGeneratingEnemyDeathStart"))->with_object(t, given[which]);
            else t.begin_for(r.creature);
        }
        else if (what == "comes") t.dna_is_there(r.dna);
        else if (what == "came") t.dna_came();
        else if (what == "renew") t.renew();
        else if (what == "happened") t.happened(int16_t(next()));
        else if (what == "let_go") t.let_go();
        else if (what == "enough") std::printf("enough %d\n", t.has_enough(int32_t(next())));
        else if (what == "step") t.step(real());
        else if (what == "off") r.her.on = !next();

        std::printf("state %d %d %d at %x %x %x %x %x %x %d%d%d%d%d has %d%d '%s'\n", int(t.m_state), int(t.m_next), t.m_steps, bits(t.m_for), bits(t.m_creature_gone_for), bits(t.m_takes_for), bits(t.m_near), bits(t.m_ends_in),
                    bits(t.m_goes_in), t.m_camera_is_back, t.m_took, t.m_draws, t.m_music_stays, t.m_counted, bool(t.m_creature), bool(t.m_dna), t.m_defeated.c_str());
        std::printf("seal %d %x %x %d\n", t.m_seal_step, bits(t.m_seal_for), bits(t.m_seal_seconds), t.m_seal_is_known);
        std::printf("her %d%d ground %d ignores %d %x\n", r.life.m_cannot_be_hurt, r.life.m_only_reacts, r.moves.on_ground, r.input.m_ignores_all, bits(r.input.m_deaf_seconds));
        if (g_game->m_change != PlayerChange::kNone) std::printf("becomes %d %d %d %d '%s' %d\n", int(g_game->m_change), g_game->m_change_to_place, g_game->m_change_is_forced, int(g_game->m_change_how), g_game->m_change_action.c_str(), g_game->m_change_tries_both);
        say_panels();
        std::printf("menu %d %d\n", panels().m_message.m_dna_comes, panels().m_enough_step);
        panels().m_enough_step = 0;
        std::printf("music %s\n", sound::MusicStatesLook::asked(music).c_str());
        const bool kept_music = music.m_is_kept;
        sound::MusicStatesLook::begin(music, sound::MusicState::kRelax), music.m_is_kept = kept_music;
        std::printf("held %d at %x\n", r.actions.m_node.m_playing.m04 != 0, bits(r.actions.m_node.m_playing.m10));
        std::printf("camera %d%d%d\n", r.follows.m_is_over, r.follows.m_goes_back, r.follows.m_dna.get() == &r.dna);
        std::printf("dna %d%d going %d told %d moved %d leaks %d\n", r.flies.m_state == CADNMovementComponent::State::kFlies, r.flies.m_way.x != 9, r.dna.is_going, r.its_life.mB0, r.her.place.place().x == 7, r.its_effects.m_kept.empty() || r.its_effects.m_kept[0].m_effect->m_object.m_on);
        if (!r.its_effects.m_kept.empty()) r.its_effects.m_kept[0].m_effect->m_object.set_on(true);
        r.her.place.put_at(before);
        for (const auto& each : r.effects.m_kept) {
            const EffectObject& its = each.m_effect->m_object;
            std::printf("effect %d %d %d %x\n", its.m_on, const_cast<EffectObject&>(its).particles() ? const_cast<EffectObject&>(its).particles()->m_emits : 0, its.m_with_scene, bits(its.m_least_speed));
        }
        const SubAreaState& room = *(r.areas.*rooms()).begin();
        std::printf("room %x %x map %d %x\n", room.m_is_on, room.m_kept, r.map.m_follows_camera, bits(r.map.m_moves_for));
        const ScreenFade& fade = g_game->m_first_fade;
        std::printf("fade %d %x %x %x %x\n", fade.m_fade_in_waits, bits(fade.m_delay), bits(fade.m_seconds), bits(fade.m_alpha), bits(fade.m_rectangle->m_length));
        g_game->m_first_fade.m_rectangle->m_length = 0;
        String seal(""), level(""), key(""), start("");
        int32_t wants = 0, dead = 0, metroids = 0, legend = 0;
        board.get(kGame.hash(), kSeal, &seal), board.get(kGame.hash(), kLevel, &level), board.get(kGame.hash(), kWants, &wants), board.get(kDefeated.hash(), StringId("ALPHA"), &dead);
        board.get(kPlayer.hash(), StringId("CheckPointKey"), &key), board.get(kPlayer.hash(), StringId("StartPoint"), &start), board.get(StringId("Legend").hash(), StringId("systemmechdnaoff"), &legend);
        metroids = r.items.whole_amount(StringId("ITEM_METROID_COUNT"));
        std::printf("board '%s' '%s' %d %d has %x %d kept '%s' '%s' %d\n", seal.c_str(), level.c_str(), wants, dead, bits(r.items.amount(StringId("ITEM_ADN"))), metroids, key.c_str(), start.c_str(), legend);
        std::istringstream asked(std::exchange(sounds_asked, {}));
        for (std::string its; std::getline(asked, its);)
            if (its.find("eggfound") != std::string::npos) std::puts("the find is heard");
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
