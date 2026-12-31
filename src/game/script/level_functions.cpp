// The native functions for who plays, for a level's entities and their sounds, for its sub-areas and for what the blackboard keeps of it. As in
// item_functions.cpp, some give back 1 without a value pushed when there is no such entity.
#include <string_view>

#include "game/camera/camera_presets.h"
#include "game/combat/shots.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/menus/ingame_menu.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/sound/game_sounds.h"
#include "game/world/actor_class.h"
#include "game/world/aim_component.h"
#include "game/world/audio_component.h"
#include "game/world/callbacks_component.h"
#include "game/world/cutscene.h"
#include "game/world/dna_seal.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/hazardous_pool.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_info.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "game/world/sub_areas.h"
#include "game/world/teleporter_component.h"
#include "game/world/trigger_component.h"

namespace msr::script {

namespace {

int push_one(lua_State* L, CTypedObject* its) {
    if (!its) return 0;
    push_object(L, *its);
    return 1;
}

game::CEntity* find(const char* name) { return game::game_entities().find(StringId(name), game::EntityLists::kAsScripts); }

template <class Part>
Part* part_of(const char* entity, const char* name) {
    const game::CEntity* const its = find(entity);
    game::CComponent* const part = its ? its->part(StringId(name)) : nullptr;
    return part && is_a(*part, &Part::s_class) ? static_cast<Part*>(part) : nullptr;
}

// Does that with the part of the entity that the script names.
template <class Part, class Does>
int with_part(lua_State* L, const char* name, Does does) {
    const char* entity = nullptr;
    if (!read_arguments(L, "s", &entity)) return 0;
    Part* const its = part_of<Part>(entity, name);
    if (!its) return 1;
    does(*its);
    return 0;
}

}  // namespace

int toggle_pause(lua_State*) {
    if (game::g_game->m_mode) game::g_game->m_mode->toggle_pause();
    return 0;
}

int set_game_mode_start_button_forbidden(lua_State* L) {
    const char* name = nullptr;
    bool forbidden = false;
    if (!read_arguments(L, "sb", &name, &forbidden)) return 0;
    if (game::GameMode* const mode = game::g_game->find_mode(String(name))) mode->m_start_is_forbidden = forbidden;
    return 0;
}

int player(lua_State* L) { return push_one(L, game::game_entities().m_player.get()); }
int default_player(lua_State* L) { return push_one(L, game::game_entities().m_first_player.get()); }
int secondary_player(lua_State* L) { return push_one(L, game::game_entities().m_second_player.get()); }
int boss(lua_State* L) { return push_one(L, game::game_entities().m_boss.get()); }
int player_info(lua_State* L) { return push_one(L, &game::player_info()); }

int scenario_blackboard_section(lua_State* L) {
    const char* scenario = nullptr;
    if (!read_arguments(L, "s", &scenario)) return 0;
    lua_pushstring(L, game::GameObject::blackboard_section_of(StringId(scenario)).c_str());
    return 1;
}

namespace {
int push_amount(lua_State* L, const char* item) {
    const game::CEntity* const its = game::game_entities().m_player.get();
    const auto* const has = its ? dynamic_cast<const game::CInventoryComponent*>(its->way(game::Way::kInventory)) : nullptr;
    return push_values(L, {has ? has->amount(StringId(item)) : 0.0f});
}
}  // namespace

int varia_suit_on(lua_State* L) { return push_amount(L, "ITEM_VARIA_SUIT"); }
int gravity_suit_on(lua_State* L) { return push_amount(L, "ITEM_GRAVITY_SUIT"); }

// --- a level's entities ---

int enable_entity(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    game::CEntity* const its = find(name);
    if (!its) return 1;
    its->turn(true);
    return 0;
}

int delete_entity(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    game::CEntity* const its = find(name);
    if (!its) return 1;
    game::game_entities().delete_later(*its);
    return 0;
}

int teleport_entity_to_landmark(lua_State* L) {
    const char *name = nullptr, *landmark = nullptr;
    game::AtLandmark how;
    float seconds = 0;                               // only whether there are any counts
    if (!read_arguments(L, "ssbfbfff", &name, &landmark, &how.to_ground, &seconds, &how.camera_too, &how.offset.x, &how.offset.y, &how.offset.z)) return 0;
    game::CEntity* const its = find(name);
    how.stops = seconds > 0;
    return its && game::put_at_landmark(*its, landmark, how) ? 0 : 1;
}

int landmark_position(lua_State* L) {
    const char* name = nullptr;
    const game::LevelPoint* const its = read_arguments(L, "s", &name) ? game::point_of_level(name) : nullptr;
    if (!its) return 0;
    push_vector(L, its->at);
    return 1;
}

int enable_trigger(lua_State* L) {
    return with_part<game::CTriggerComponent>(L, "TRIGGER", [](game::CTriggerComponent& its) { its.enable_trigger(); });
}
int disable_trigger(lua_State* L) {
    return with_part<game::CTriggerComponent>(L, "TRIGGER", [](game::CTriggerComponent& its) { its.disable_trigger(); });
}

// A table of the class of each, by their names.
int entities_inside_trigger(lua_State* L) {
    const char* trigger = nullptr;
    if (!read_arguments(L, "s", &trigger)) return 0;
    const auto* const its = part_of<game::CTriggerComponent>(trigger, "TRIGGER");
    if (!its) return 1;
    Properties classes;
    for (const auto& inside : its->m_inside)
        if (const game::CEntity* const who = inside.who.get()) classes.set(who->name, std::string(who->actor_class ? who->actor_class->name.c_str() : ""));
    return push_values(L, {&classes});
}

int is_entity_inside_trigger(lua_State* L) {
    const char *trigger = nullptr, *who = nullptr;
    if (!read_arguments(L, "ss", &trigger, &who)) return 0;
    const auto* const its = part_of<game::CTriggerComponent>(trigger, "TRIGGER");
    return its ? push_values(L, {its->is_inside(StringId(who))}) : 1;
}

// The fights that go from cave to cave (docs/arenas.md).
int set_arena_default_group(lua_State* L) {
    const char *arena = nullptr, *group = nullptr;
    auto* const level = static_cast<game::Scenario*>(game::game_entities().m_scenario);
    if (read_arguments(L, "ss", &arena, &group) && level) level->m_arenas.set_default(StringId(arena), StringId(group));
    return 0;
}
int set_arena_group(lua_State* L) {
    const char *arena = nullptr, *group = nullptr;
    auto* const level = static_cast<game::Scenario*>(game::game_entities().m_scenario);
    if (read_arguments(L, "ss", &arena, &group) && level) level->m_arenas.select(StringId(arena), StringId(group));
    return 0;
}
int set_arena_another_group(lua_State* L) {
    const char* arena = nullptr;
    auto* const level = static_cast<game::Scenario*>(game::game_entities().m_scenario);
    if (read_arguments(L, "s", &arena) && level) level->m_arenas.select_another(StringId(arena));
    return 0;
}

int is_pool_activated(lua_State* L) {
    const char* entity = nullptr;
    if (!read_arguments(L, "s", &entity)) return 1;
    const auto* const its = part_of<game::CHazarousPoolComponent>(entity, "HAZAROUSPOOL");
    return its ? push_values(L, {its->m_is_there}) : 1;
}
int on_dna_mech_approached(lua_State* L) {
    const char* seal = nullptr;
    int32_t wants = 0;
    return read_arguments(L, "si", &seal, &wants) && !game::approach_seal(seal, wants) ? 1 : 0;
}
int increment_metroid_total_count(lua_State* L) {
    static const StringId kTotal("ITEM_METROID_TOTAL_COUNT");
    int32_t more = 0;
    if (!read_arguments(L, "i", &more)) return 0;
    game::CEntity* const player = game::game_entities().m_player.get();
    auto* const items = player ? static_cast<game::CInventoryComponent*>(player->way(game::Way::kInventory)) : nullptr;
    if (!items) return 0;
    items->set(kTotal, float(items->whole_amount(kTotal) + more));
    game::tell_of_metroids();
    return 0;
}
int on_teleport_approached(lua_State* L) {
    if (const char* station = nullptr; read_arguments(L, "s", &station)) game::approach_station(station);
    return 0;
}
int saturate_spawn_group(lua_State* L) {
    return with_part<game::CSpawnGroupComponent>(L, "SPAWNGROUP", [](game::CSpawnGroupComponent& its) { its.m_makes_none = true; });
}
int desaturate_spawn_group(lua_State* L) {
    return with_part<game::CSpawnGroupComponent>(L, "SPAWNGROUP", [](game::CSpawnGroupComponent& its) { its.m_makes_none = false; });
}

// Whom that spawn point made last. @ 0x001F2000
static game::CEntity* made_by(const char* name) {
    const auto* const point = part_of<game::CSpawnPointComponent>(name, "SPAWNPOINT");
    return point ? point->m_last.get() : nullptr;
}

int entity_from_spawn_point(lua_State* L) {
    const char* name = nullptr;
    return read_arguments(L, "s", &name) ? push_one(L, made_by(name)) : 0;
}

int add_made_entity_to_update_in_cutscene(lua_State* L) {
    const char* name = nullptr;
    if (game::CEntity* const its = read_arguments(L, "s", &name) ? made_by(name) : nullptr) game::g_cutscenes.step_too(*its);
    return 0;
}

int remove_made_entity_to_update_in_cutscene(lua_State* L) {
    const char* name = nullptr;
    if (const game::CEntity* const its = read_arguments(L, "s", &name) ? made_by(name) : nullptr) game::g_cutscenes.step_no_more(*its);
    return 0;
}

// The lesson of the counter is over: she aims at the creature that it was about, with a full charge that stays longer than after another blow, and the game is slow for a moment.
int on_melee_tutorial(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    const game::CEntity* const player = game::game_entities().m_player.get();
    if (auto* const aim = player ? dynamic_cast<game::CAimComponent*>(player->way(game::Way::kAim)) : nullptr) {
        if (game::CEntity* const its = made_by(name)) aim->lock_on(its);
        if (auto* const gun = dynamic_cast<game::CGunComponent*>(player->way(game::Way::kGun)); gun && gun->mB0 != game::FireKind::kBurst) gun->fill_charge(0x1.99999ap-1f);   // it stays 0.8 seconds
    }
    game::g_game->ease_speed_for(0x1.47ae14p-7f, 0x1.51eb86p-2f, StringId("diss"));   // 0.01 in 0.33 seconds
    game::shake_camera(StringId("MELEE"), {-1, 0, 0});
    return 0;
}

// She has another beam: Samus and the ball each take the strongest one of their first group.
int on_primary_guns_changed(lua_State*) {
    for (const game::CEntity* const player : {game::game_entities().m_first_player.get(), game::game_entities().m_second_player.get()})
        if (auto* const gun = player ? dynamic_cast<game::CGunComponent*>(player->way(game::Way::kGun)) : nullptr) gun->use_strongest();
    return 0;
}

int set_postprocess_enabled(lua_State* L) {
    bool on = false;
    if (read_arguments(L, "b", &on)) game::choose_picture_effect(on ? game::PictureEffect::kBloom : game::PictureEffect::kNone);
    return 0;
}

int get_postprocess_enabled(lua_State* L) {
    lua_pushboolean(L, game::g_frame_drawing && game::g_frame_drawing->m_effect != game::PictureEffect::kNone);
    return 1;
}

int set_slanted_view(lua_State* L) {
    float how_far = 0;
    if (read_arguments(L, "f", &how_far)) game::g_drawer->m_slanted_view = how_far;
    return 0;
}

int get_slanted_view(lua_State* L) {
    lua_pushnumber(L, game::g_drawer->m_slanted_view);
    return 1;
}

int set_entity_effect_enabled(lua_State* L) {
    const char *entity = nullptr, *name = nullptr;
    bool on = false, restarts = false, then_off = false;
    if (!read_arguments(L, "ssbbb", &entity, &name, &on, &restarts, &then_off)) return 0;
    const game::CEntity* const its = find(entity);
    auto* const effects = its ? static_cast<game::CFXComponent*>(its->way(game::Way::kFX)) : nullptr;
    if (!effects) return 0;
    effects->enable(StringId(name), on, restarts);
    if (game::HeldEffect* const effect = then_off ? effects->effect(StringId(name)) : nullptr) effect->m_object.end_after_last();
    return 0;
}

// --- their sounds ---

namespace {

enum class SoundOf : int32_t { kWorld = 0, kGui = 4 };       // SoundAsked::type

// @ 0x00593378, 0x00593220
void play(const char* entity, const char* sound, SoundOf type, game::SoundAsked asked) {
    const game::CEntity* const its = find(entity);
    auto* const sounds = its ? dynamic_cast<game::EntitySounds*>(its->way(game::Way::kAudio)) : nullptr;
    if (!sounds) return;
    asked.sound = StringId(sound), asked.joint = StringId(""), asked.type = static_cast<int32_t>(type);
    if (asked.group.empty()) asked.group = StringId("DEFAULT");
    sounds->play(asked);
}

}  // namespace

int play_entity_sound(lua_State* L) {
    const char *sound = nullptr, *entity = nullptr, *group = nullptr;
    game::SoundAsked asked;
    if (!read_arguments(L, "ssffff|s", &sound, &entity, &asked.volume, &asked.nearest, &asked.farthest, &asked.pitch, &group)) return 0;
    if (group) asked.group = StringId(group);
    play(entity, sound, SoundOf::kWorld, asked);
    return 0;
}

// The same but for the group: that one goes on too when its entity is gone.
int play_entity_sound_continue_on_dead(lua_State* L) {
    const char *sound = nullptr, *entity = nullptr;
    game::SoundAsked asked;
    if (read_arguments(L, "ssffff", &sound, &entity, &asked.volume, &asked.nearest, &asked.farthest, &asked.pitch)) play(entity, sound, SoundOf::kWorld, asked);
    return 0;
}

int play_entity_loop(lua_State* L) {
    const char *sound = nullptr, *entity = nullptr;
    game::SoundAsked asked;
    asked.loops = asked.stops_with_entity = asked.stops_with_action = true;
    if (read_arguments(L, "ssffffb", &sound, &entity, &asked.volume, &asked.nearest, &asked.farthest, &asked.pitch, &asked.stops_with_action)) play(entity, sound, SoundOf::kWorld, asked);
    return 0;
}

// Heard the same from everywhere.
int play_entity_gui_sound(lua_State* L) {
    const char *sound = nullptr, *entity = nullptr;
    game::SoundAsked asked;
    asked.nearest = 2, asked.farthest = 1;
    if (read_arguments(L, "ssff", &sound, &entity, &asked.volume, &asked.pitch)) play(entity, sound, SoundOf::kGui, asked);
    return 0;
}

int play_entity_gui_loop(lua_State* L) {
    const char *sound = nullptr, *entity = nullptr;
    game::SoundAsked asked;
    asked.nearest = 2, asked.farthest = 1;
    asked.loops = asked.stops_with_entity = asked.stops_with_action = true;
    if (read_arguments(L, "ssffb", &sound, &entity, &asked.volume, &asked.pitch, &asked.stops_with_action)) play(entity, sound, SoundOf::kGui, asked);
    return 0;
}

// FIX (A): the original reads through null for an entity without an audio part.
int stop_entity_sound(lua_State* L) {
    const char *entity = nullptr, *sound = nullptr;
    float seconds = 0;
    if (!read_arguments(L, "ssf", &entity, &sound, &seconds)) return 0;
    const game::CEntity* const its = find(entity);
    if (auto* const sounds = its ? dynamic_cast<game::EntitySounds*>(its->way(game::Way::kAudio)) : nullptr) sounds->stop(StringId(sound), seconds);
    return 0;
}

namespace {

// The same from everywhere, and nobody's.
int play_anywhere(lua_State* L, sound::Group group) {
    const char* file = nullptr;
    sound::Effect what;
    what.group = group;
    if (!read_arguments(L, "sff", &file, &what.volume, &what.pitch)) return 0;
    what.file = StringId(file);
    game::begin_sound(what);
    return 0;
}

// FIX (A): the original reads through null for an entity without an audio part. 0 for a sound that isn't its, or is over.
sound::SoundId sound_to_change(const char* entity, const char* file) {
    const game::CEntity* const its = find(entity);
    const auto* const sounds = its ? dynamic_cast<const game::CAudioComponent*>(its->way(game::Way::kAudio)) : nullptr;
    return sounds ? sounds->heard(StringId(file)) : 0;
}

}  // namespace

int play_sound(lua_State* L) { return play_anywhere(L, sound::kEffects); }
int play_gui_sound(lua_State* L) { return play_anywhere(L, sound::kMenus); }

int play_sound_at(lua_State* L) {
    const char* file = nullptr;
    sound::Effect what;
    Vector3 at{0, 0, 0};
    float near = 0, far = 0;
    if (!read_arguments(L, "sfffffff", &file, &at.x, &at.y, &at.z, &what.volume, &near, &far, &what.pitch)) return 0;
    what.file = StringId(file);
    game::begin_sound_at(what, at, near, far);
    return 0;
}

int preload_sound(lua_State* L) {
    const char* file = nullptr;
    if (read_arguments(L, "s", &file)) game::load_sound(StringId(file));
    return 0;
}

int set_entity_sound_pitch(lua_State* L) {
    const char *entity = nullptr, *file = nullptr;
    float pitch = 0;
    if (read_arguments(L, "ssf", &entity, &file, &pitch)) game::set_sound_pitch(sound_to_change(entity, file), pitch);
    return 0;
}

int set_entity_sound_volume(lua_State* L) {
    const char *entity = nullptr, *file = nullptr;
    float volume = 0;
    if (read_arguments(L, "ssf", &entity, &file, &volume)) game::set_sound_loudness(sound_to_change(entity, file), volume);
    return 0;
}

// --- its sub-areas ---
// FIX (A): the original makes the sub-areas when a script asks before there are any. docs/fixes.md

int set_sub_area_current_setup(lua_State* L) {
    const char *area = nullptr, *setup = nullptr;
    bool kept = false, enters_again = false;
    if (read_arguments_from(L, 0, true, "ssb|b", &area, &setup, &kept, &enters_again) && game::g_sub_areas)
        game::g_sub_areas->change_setup(StringId(area), StringId(setup), kept, enters_again);
    return 0;
}

int set_sub_area_enabled(lua_State* L) {
    const char* area = nullptr;
    bool on = false, even_if_kept = false;
    if (read_arguments(L, "sbb", &area, &on, &even_if_kept) && game::g_sub_areas) game::g_sub_areas->turn_area(StringId(area), on, even_if_kept);
    return 0;
}

int set_sub_area_locked(lua_State* L) {
    const char* area = nullptr;
    bool locked = false;
    if (read_arguments(L, "sb", &area, &locked) && game::g_sub_areas) game::g_sub_areas->keep(StringId(area), game::kAllSubAreaParts, locked);
    return 0;
}

int set_sub_areas_preferred_transition_type(lua_State* L) {
    const char* how = nullptr;
    if (!read_arguments(L, "s", &how) || !game::g_sub_areas) return 0;
    using Crossing = game::SubAreas::Crossing;
    const std::string_view name(how);
    game::g_sub_areas->prefer(name == "Camera" ? Crossing::kSmooth : name == "Fade" ? Crossing::kFaded : Crossing::kNone);
    return 0;
}

int set_scene_group_enabled_by_name(lua_State* L) {
    const char* group = nullptr;
    bool on = false;
    if (read_arguments(L, "sb", &group, &on))
        while (!game::turn_scenery_group(StringId(group), on, nullptr)) {}
    return 0;
}

int set_scenario_item_enabled_by_name(lua_State* L) {
    const char* item = nullptr;
    bool on = false;
    if (read_arguments(L, "sb", &item, &on)) game::turn_level_thing(StringId(item), on);
    return 0;
}

int hide_scenario_item_by_name(lua_State* L) {
    const char* item = nullptr;
    bool hidden = false, again = true;
    if (read_arguments(L, "sb|b", &item, &hidden, &again)) game::leave_out_scenery(StringId(item), hidden, again);
    return 0;
}

int get_scene_group_enabled_by_name(lua_State* L) {
    const char* group = nullptr;
    return push_values(L, {read_arguments(L, "s", &group) && game::scenery_group_is_on(StringId(group))});
}

// --- what is kept ---

int get_from_game_blackboard(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    bool value = false;
    game::g_game->m_board.get(game::section_of_level(), StringId(name), &value);
    return push_values(L, {value});
}

int write_to_game_blackboard(lua_State* L) {
    const char* name = nullptr;
    bool value = false;
    if (read_arguments(L, "sb", &name, &value)) game::g_game->m_board.set(game::section_of_level(), StringId(name), value);
    return 0;
}

int write_to_game_blackboard_section(lua_State* L) {
    const char *section = nullptr, *name = nullptr;
    bool value = false;
    if (read_arguments(L, "ssb", &section, &name, &value)) game::g_game->m_board.set(StringId(section).hash(), StringId(name), value);
    return 0;
}

int lock_aeion_reserve_tank(lua_State*) {
    game::player_info().m_aeion_tank_is_locked = true;
    return 0;
}

int unlock_amiibo_menu(lua_State*) {
    game::g_game->m_board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), true);
    return 0;
}

// The map's legend has that sign from now on. In 0x001E472C, with 1, 0, 0.
namespace {
int add_to_legend(const char* sign) {
    game::g_game->m_board.set(StringId("Legend").hash(), StringId(sign), int32_t{2});
    return 0;
}
}  // namespace
int update_legend_special_energy_cloud(lua_State*) { return add_to_legend("spenergycloud"); }
int update_legend_special_energy_bestowal_statue(lua_State*) { return add_to_legend("spenergybestowalstatue"); }

}  // namespace msr::script
