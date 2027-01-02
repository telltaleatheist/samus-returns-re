#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/fx_component.h"
#include "game/world/husks.h"
#include "game/world/level_loading_steps.h"

#include "game/world/level_loading.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/collision/find_contact.h"
#include "game/data/file_reader.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/surroundings.h"
#include "game/graphics/surroundings_file.h"
#include "game/input/input_devices.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/script/delayed_calls.h"
#include "game/script/script_host.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/blocks.h"
#include "game/world/boss_ai.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/flying_drops.h"
#include "game/world/held_player.h"
#include "game/world/input_component.h"
#include "game/world/level_music.h"
#include "game/world/level_shapes.h"
#include "game/world/level_sounds.h"
#include "game/world/nav_mesh.h"
#include "game/world/pickable_component.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"
#include "game/world/players.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/scenery.h"
#include "game/world/shared_animations.h"
#include "game/world/start_point.h"
#include "game/world/sub_areas.h"
#include "game/world/surrounding_sounds.h"

namespace msr::game {
namespace {

// All that is a level's, in the order it is made. The original has the first two in one object.
struct Level {
    LevelShapes shapes;
    std::unique_ptr<Scenario> scenario;
    List<SurroundingsPreset> looks;
    Scenery* scenery = nullptr;   // the world's layer has it
    std::array<HeldModel*, kBlockKinds> block_models{};   // the game's own in the original, at its +0x145C; null: not there
    std::unique_ptr<Blocks> blocks;
    std::unique_ptr<NavMesh> ways;
};

file::Files* files;
std::unique_ptr<ActorClasses> classes;
std::unique_ptr<EntityStore> store;
std::unique_ptr<SubAreas> sub_areas;
std::unique_ptr<Level> level;

// By BlockKind. @ 0x00798498
constexpr const char* kBlockModels[kBlockKinds] = {"undefined", "powerbeam", "bomb", "missile", "supermissile", "powerbomb", "screwattack", "weight", "baby"};

void leave_out(const char* what) {
    static std::set<std::string_view> said;
    if (said.insert(what).second) std::fprintf(stderr, "Left out of the loading of a level, as it isn't ported: %s\n", what);
}

// Whole, or null when it isn't there: not every level has every file.
file::FilePtr open(const char* path) {
    file::FilePtr file;
    if (!files->devices.open_file(path, &file)) return nullptr;
    return file;
}

template <class Read> void read_file(const char* path, Read read) {
    if (const file::FilePtr file = open(path); file && !read(file->bytes())) std::fprintf(stderr, "A level's file is damaged: %s\n", path);
}

// The file of a cutscene's cast (.bcut): what each does in each take, under a number. False when an actor of the take isn't in it.
bool find_actions(const std::string& path, Take& take, std::string& cutscene) {
    const file::FilePtr file = open(path.c_str());
    if (!file || file->bytes().size() < 8 || std::memcmp(file->bytes().data(), "CUT ", 4) != 0) return false;
    data::FileReader from(file->bytes(), 8);
    cutscene = from.text();
    size_t found = 0;
    int32_t actors = from.take<int32_t>();
    from.take<int32_t>();                            // how many numbers in all
    for (; actors > 0 && from.good(); --actors) {
        const StringId who(from.text());
        for (int32_t left = from.take<int32_t>(); left > 0 && from.good(); --left) {
            const bool is_it = take.m_name == from.text();
            const int32_t number = from.take<int32_t>();
            for (TakeActor& each : take.m_actors)
                if (is_it && each.m_who == who) each.m_action = StringId(std::to_string(number).c_str()), ++found;
        }
    }
    return from.good() && found == take.m_actors.size();
}

// From when to when the actor is seen, and whether whom it stands for is afterwards, as its action says. In 0x001761BC, from 0x00176928.
void when_seen(TakeActor& actor, const CAnimationComponent& plays) {
    const Action* const action = actor.m_name.empty() ? nullptr : plays.find_action(StringId("FullBody"), actor.m_action, false);
    if (!action) return;
    const auto call = std::ranges::find(action->calls, StringId("Cutscene Actor"), &ActionCall::name);
    if (call == action->calls.end() || call->spans.empty()) return;
    const ActionCall::Span& span = call->spans.front();
    actor.m_from = std::max(span.first, 0);
    actor.m_until = span.last;
    if (span.arguments) span.arguments->get(name_hash("Ingame Entity Visible On End"), &actor.m_other_is_seen);
}

// Whoever plays in the take, each from an actor file of its own beside the takes, in the pack's twin; and the camera's file. Without one of them the take has no cast, and is passed
// over. The original does it as a sub-area comes, for all its takes. A part of 0x001761BC, with 0x001829FC
void make_cast(Take& take, const StringId& pack, const std::string& stem) {
    const StringId twin = file::twin_of(pack);
    file::PackDevice& packs = *files->packs;
    if (!files->manager->mount(twin)) return;
    file::Pack& its = *packs.find_pack(twin);
    const bool was_locked = std::exchange(its.locked, false);
    std::vector<file::Pack*> opened;                 // of the sub-area's other cutscenes: a file of theirs is there for this one too, as the original has all of them loaded
    for (const StringId& each : sub_areas->loaded().m_packs)
        if (file::Pack* const other = packs.find_pack(each); other && other->locked && std::string_view(each.c_str()).starts_with("packs/cutscenes/")) other->locked = false, opened.push_back(other);
    const std::string folder = "cutscenes/" + stem + "/";
    std::string cutscene;
    bool all = find_actions(folder + stem + ".bcut", take, cutscene);
    for (TakeActor& each : take.m_actors) {
        if (!all) break;
        const std::string name = std::string(each.m_who.c_str()) + "_CUTSCENE_" + cutscene, path = folder + "actors/" + each.m_who.c_str() + ".bmsad";
        const auto& cast = g_cutscenes.cast();
        if (const auto known = std::ranges::find_if(cast, [&name](const auto& one) { return one->m_entity->name == StringId(name.c_str()); }); known != cast.end()) {
            each.m_plays = *known;                   // from a take before
            when_seen(each, *animation_of(*each.m_plays->m_entity));
            continue;
        }
        CCharClass* const of = classes->use(StringId(name.c_str()), path.c_str());
        CEntity* const made = make_entity(game_entities(), name.c_str(), of, kBeginsPlay | kFromStore | kFlag118 | kStaysOff);
        if (of) classes->let_go(*of);                // the entity has a use of its own; with it the class goes, and the pack's files
        if (made) each.m_plays = std::make_shared<CastMember>(made);
        CAnimationComponent* const plays = made ? animation_of(*made) : nullptr;
        all = plays && plays->use_tree(StringId("system/animtrees/base.bmsat"));
        if (all) when_seen(each, *plays);
    }
    if (all) take.m_camera_animation = KeptCameraAnimation::load(g_shared_animations->resources(), take.m_camera_file);
    if (!take.m_camera_animation)
        for (TakeActor& each : take.m_actors) each.m_plays.reset();
    for (file::Pack* const each : opened) each->locked = true;
    its.locked = was_locked;
    files->manager->unmount(twin, false);
}

// The pack of a take: named as its file, or as the cutscene that it is of, which is the file's name without its number or without that and a letter. @ 0x0019C5C8, where the pack must be
// mounted. One that a sub-area keeps locked is opened for this alone.
bool read_take(const String& name, Take& take) {
    file::PackDevice& packs = *files->packs;
    std::string stem(name.c_str());
    stem.erase(0, stem.rfind('/') + 1);
    stem.resize(std::min(stem.find('.'), stem.size()));
    for (const size_t shorter : {0, 2, 3}) {
        if (stem.size() <= shorter) break;
        const StringId pack(("packs/cutscenes/" + stem.substr(0, stem.size() - shorter) + ".pkg").c_str());
        if (!files->manager->mount(pack)) continue;   // once more, if it is there
        file::Pack& its = *packs.find_pack(pack);
        const bool was_locked = std::exchange(its.locked, false);
        bool good = false;
        if (const file::FilePtr file = open(name.c_str())) good = take.read(file->bytes());
        if (good) take.m_pack = pack;
        if (good && g_plays_takes) make_cast(take, pack, stem.substr(0, stem.size() - shorter));
        its.locked = was_locked;
        files->manager->unmount(pack, false);
        return good;
    }
    return false;
}

}  // namespace

void drop_level() {
    if (!level) return;
    if (level->scenario) level->scenario->empty();   // while the level is there for the scripts of the triggers that are left
    level->scenario.reset();
    game_entities().settle();   // its actors go, while the shapes that theirs stand among are there
    g_nav_mesh = nullptr;
    g_level_blocks = nullptr;
    level->blocks.reset();
    for (HeldModel* const model : level->block_models) delete_held(model, kPassWorld);
    empty_pass(kPassWorld);
    g_level_shapes = nullptr;
    level.reset();
}

uint32_t section_of_level() {
    if (!level || !level->scenario) return StringId("").hash();
    return GameObject::blackboard_section_of(level->scenario->m_name).hash();
}

void begin_level_loading(file::Files& of_program) {
    files = &of_program;
    classes = std::make_unique<ActorClasses>(files->devices);
    store = std::make_unique<EntityStore>(game_entities(), *classes);
    sub_areas = std::make_unique<SubAreas>();
    g_sub_areas = sub_areas.get();
    g_cutscenes.start(read_take);
}

void end_level_loading() {
    g_cutscenes.end();
    drop_level();
    g_sub_areas = nullptr;
    sub_areas.reset();
    store.reset();
    game_entities().delete_those_going();
    classes.reset();
    files = nullptr;
}

// --- around the loading ---

void take_player_out_of_scenario() {
    EntityLists& lists = game_entities();
    if (CEntity* const player = lists.m_first_player.get(); player && lists.m_scenario && player->group == lists.m_scenario) lists.m_scenario->remove(player);
}

bool cutscenes_let_music_end() { return true; }   // nothing of ours says otherwise
void end_music(float seconds) { stop_music(sound::kAllMusic, sound::kThenNext, seconds); }
void reset_12F4EC() {}   // it only empties what keeps files from one level for the next, and ours has none

// --- a level is taken down ---

void drop_camera_controls() {
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->drop_all();
}
void delete_entities_waiting() { game_entities().delete_those_waiting(); }
void forget_who_steps_in_cutscenes() { g_cutscenes.forget_who_steps(); }
String name_of_level() { return String(level && level->scenario ? level->scenario->m_name.c_str() : ""); }
void stop_sounds_of_players() {
    const EntityLists& lists = game_entities();
    for (const EntityHandle* const each : {&lists.m_first_player, &lists.m_second_player})
        if (const CEntity* const player = each->get()) stop_sounds_of(*player, true, true);
}
void empty_scenario() {
    if (level->scenario) level->scenario->empty();
}
void forget_level_of_camera() {
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->forget_level();
}
void forget_flying_drops() { flying_drops().forget(); }
void put_minimap_away() {
    if (g_minimap) g_minimap->put_away();
}
void delete_all_but_players() { game_entities().delete_all_but_players(); }
void empty_entity_store() {
    if (!store) return;
    store.reset();
    store = std::make_unique<EntityStore>(game_entities(), *classes);
}

// Without the loading, as in a test, there are none.
void mount_player_pack() { mount_player_packs(*g_game, *files->manager, true, false); }

// Left out: more of 0x0010D144.
void unload_players() {
    if (!classes) return;
    GameObject& game = *g_game;
    file::PackManager& packs = *files->manager;
    drop_players(game_entities(), *classes);
    unmount_suits(packs, game.m_fusion || game.m_fusion_is_forced);
    unmount_player_packs(game, packs, false, true);
    game.m_fusion = game.m_hard = false;
    packs.sweep();
}

void mount_suits_for_credits() {
    if (!files) return;
    GameObject& game = *g_game;
    file::PackManager& packs = *files->manager;
    unmount_suits(packs, game.m_fusion || game.m_fusion_is_forced);
    mount_player_packs(game, packs, false, true);
    mount_suits(packs, false);
}

void drop_all_players() {
    if (classes) drop_players(game_entities(), *classes);
}

void make_player() { make_players(*g_game, game_entities(), *classes, *files->manager); }

bool level_is_there() { return level != nullptr; }
void mount_level_packs(const StringId& set) { files->manager->mount_set(set); }
void drop_loading_packs(const StringId& set) { files->manager->unmount_twins(set); }
void sweep_packs() { files->manager->sweep(); }
void let_camera_go() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return;
    camera->enable(true);
    camera->look_as_at_first();
    camera->stop_file();
}
void drop_delayed_calls() { script::g_delayed_calls->clear(); }
void tell_sounds_of_loading(bool) { leave_out("the sounds' knowing of the loading"); }
void begin_drawing_anew() { g_frame_drawing->begin(); }
void settle_15CF18() { attack_turns().choose(); }

// --- the files ---

// @ 0x00142D10
void make_shared_effects() {
    static constexpr struct { const char* name; uint32_t count; } kEffects[] = {
        {"system/fx/generic/block_sync.bcptl", 1},
        {"system/fx/hits/melee.bcptl", 1},
        {"system/fx/generic/enemydeath.bcptl", 5},
        {"actors/weapons/bomb/fx/explosion.bcptl", 4},
        {"actors/weapons/icebeam/fx/explosioncharge.bcptl", 1},
        {"actors/weapons/missile/fx/explosion.bcptl", 5},
        {"actors/weapons/supermissile/fx/explosion.bcptl", 5},
        {"maps/blocks/breakable_block_undefined/fx/rupture.bcptl", 5},
        {"maps/blocks/breakable_block_undefined/fx/explosion.bcptl", 5},
        {"maps/blocks/breakable_block_undefined/fx/respawn.bcptl", 5},
        {"maps/blocks/breakable_block_baby/fx/explosion.bcptl", 5},
        {"maps/blocks/breakable_block_weight/fx/explosion.bcptl", 5},
        {"actors/characters/samus/fx/groundlanding.bcptl", 2},
        {"actors/characters/samus/fx/groundlandingrun.bcptl", 2},
        {"system/fx/generic/energyblock.bcptl", 3},
    };
    for (const auto& [name, count] : kEffects) shared_effects().make_ahead(StringId(name), count, false);
}

void make_scenario(const String& level_name, const String& scenario) {
    level = std::make_unique<Level>();
    level->scenario = std::make_unique<Scenario>(game_entities(), StringId(level_name.c_str()), StringId(scenario.c_str()));
    g_level_shapes = &level->shapes;
    game_entities().m_scenario = level->scenario.get();
}

void take_husks_from_board() { take_husks_back(g_game->m_board); }
void show_minimap_level(const String& level_name, const String& scenario) {
    tell_of_metroids();                              // which the original does in the map's own
    if (g_minimap) g_minimap->show(level_name, GameObject::blackboard_section_of(StringId(scenario.c_str())), [](const char* path) { return open((std::string(g_game->m_data_path.c_str()) + path).c_str()); });
}
void set_magnetic(bool) {}   // "Magnetic" of the renderer: nothing was found to read it

// Every level but the menu's and the title has some.
void read_scenery(const String& level_name, const String& scenario) {
    fill_pass(kPassWorld);
    const std::string data = g_game->m_data_path.c_str(), of_level = level_name.c_str(), name = scenario.c_str();
    read_file((data + "maps/levels/" + of_level + "/" + name + "/" + name + ".bmssd").c_str(), [&](data::Bytes bytes) {
        data::FileReader reader(bytes);
        SceneryFile file;
        if (!read_scenery_file(reader, file)) return false;
        SceneLayer& layer = *g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer;
        level->scenery = new Scenery(layer, file, data, of_level, name);
        layer.m_groups = level->scenery;
        return true;
    });
}

void tell_player_of_level() { game::tell_player_of_level(game_entities()); }
void drop_sub_areas() {
    if (sub_areas->now()) leave_out("the sub-area before turned off (in 0x001619AC)");
    sub_areas->drop_crossing();
    sub_areas->drop_files(*files->manager);
    sub_areas->let_camera_go();
}

bool load_level_script(const String& path, const String& name) {
    return script::g_script_host->load(path.c_str(), name.c_str(), false) != script::ScriptHost::Load::kFailed;
}

void unload_level_script(const String& name) { script::g_script_host->unload(name.c_str()); }

void read_level_names(const String&) {}   // two lists of names: nothing was found to read them

void drop_level_shapes() {}   // ours go with their level

void read_level_walls(const String& path) {
    read_file(path.c_str(), [](data::Bytes bytes) { return level->shapes.read_walls(bytes); });
    level->shapes.use_kept_walls(g_game->m_board, section_of_level());   // the end of 0x001573BC
}

void read_camera_shapes(const String& path) {
    read_file(path.c_str(), [](data::Bytes bytes) { return level->shapes.read_cameras(bytes); });
}

void read_level_surroundings(const String& path) {
    if (g_surroundings) g_surroundings->m_name = StringId();
    forget_level_music();
    forget_surrounding_sounds();
    read_file((std::string(path.c_str()) + ".bmsev").c_str(), [](data::Bytes bytes) { return read_surroundings(bytes.data(), bytes.size(), &level->looks); });
    if (g_surroundings) g_surroundings->begin_level(level && level->looks.size());
    read_file((std::string(path.c_str()) + ".bmses").c_str(), read_surrounding_sounds);
    read_file((std::string(path.c_str()) + ".bmsem").c_str(), read_level_music);
}

void read_sub_areas(const String& level_name, const StringId& scenario) {
    const std::string name = scenario.c_str();
    const std::string path = std::string(g_game->m_data_path.c_str()) + "maps/levels/" + level_name.c_str() + "/" + name + "/" + name + ".bmssa";
    read_file(path.c_str(), [&scenario](data::Bytes bytes) { return sub_areas->read(bytes, scenario, &g_level_music.all); });
}

void start_sub_areas() { sub_areas->start(g_game->m_board, section_of_level()); }

// @ 0x00157940
void read_placed_sounds(const String& path) {
    read_file(path.c_str(), [](data::Bytes bytes) { return read_level_sounds(bytes, game_entities(), *level->scenario); });
}

// @ 0x001215BC, which the original does once at its start
void make_block_models() {
    for (uint32_t kind = 0; kind < kBlockKinds; ++kind) {
        const std::string name = std::string("breakable_block_") + kBlockModels[kind], folder = std::string(g_game->m_data_path.c_str()) + "maps/blocks/" + name + "/";
        HeldModel* const model = make_held_model(StringId((folder + name + ".bcmdl").c_str()), StringId((folder + "textures/").c_str()));
        if (!model) continue;
        put_in_pass(model->m_marks, model->m_object, kPassWorld);
        model->m_object.m_item->set_in_pool(true);
        model->set_shown(false);
        level->block_models[kind] = model;
    }
}

void make_level_blocks() {
    make_block_models();
    level->blocks = std::make_unique<Blocks>(level->shapes.m_space);
    g_level_blocks = level->blocks.get();
}

// The blocks before items are made with those, before the level's own are read.
void read_level_actors(const String& path) {
    if (g_game->m_mode->m_name == "INGAME") make_level_blocks();
    read_file(path.c_str(), [](data::Bytes bytes) { return level->scenario->read_list(bytes, *classes); });
}

void read_level_blocks(const String& path) {
    read_file(path.c_str(), [](data::Bytes bytes) { return level->blocks->read(bytes); });
    level->blocks->take_back(g_game->m_board, section_of_level());
}
void light_husk(const Husk& husk, bool on, bool restarts) {
    static const StringId kEffect("husk");
    CEntity* const entity = game_entities().find(StringId(husk.name.c_str()), EntityLists::kAsScripts);
    auto* const effects = entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr;
    if (!effects) return;
    effects->enable(kEffect, on, restarts);
    effects->activate(kEffect, on, false);
}

void light_husk_in_use() {
    if (g_husk_in_use) light_husk(*g_husk_in_use, true, true);
}

void read_level_ways(const String& path) {
    level->ways = std::make_unique<NavMesh>();
    read_file(path.c_str(), [](data::Bytes bytes) {
        const bool good = level->ways->read(bytes, level->blocks.get());
        g_nav_mesh = good ? level->ways.get() : nullptr;
        return good;
    });
}

void gather_loose_things() {
    gather_loose_actors(*sub_areas, *level->scenario);
    if (level->blocks) level->blocks->gather_loose(*sub_areas);
}
void turn_loose_actors_on() { level->scenario->turn_group(loose_actors(), true); }   // once: what then waits goes on with the next group that is turned
void remember_level_was_loaded(const StringId&) {}   // nothing was found to read that list: 0x0018A688 only adds to it
void fill_entity_store() { if (store && !g_game->m1378) store->make_of_each_class(); }

bool start_point_is_there(const String& name) { return level->scenario->find(StringId(name.c_str())) != nullptr; }
bool game_has_player() { return game_entities().m_player.get() != nullptr; }
bool a_player_is_there() { return game_has_player() || first_player_is_there(); }
void put_player_at(const String& name) {
    const EntityLists& lists = game_entities();
    CEntity* const player = lists.m_player.get() ? lists.m_player.get() : lists.m_first_player.get();
    const Collider* const camera = put_at_start(*player, *level->scenario->find(StringId(name.c_str())), level->shapes.m_camera_space);
    if (SubAreaState* const there = camera ? sub_areas->with_camera(camera->m_name) : nullptr) sub_areas->enter(*there, true);
    if (g_minimap) g_minimap->m_jumps = true;
}
bool has_one_sub_area() { return sub_areas->end() - sub_areas->begin() == 1; }
void enter_only_sub_area() { sub_areas->enter(*sub_areas->begin(), false); }
void take_players_out_of_scenario() {
    const EntityLists& lists = game_entities();
    if (!lists.m_scenario) return;
    for (const EntityHandle* const each : {&lists.m_first_player, &lists.m_second_player, &lists.m_third_player})
        if (CEntity* const player = each->get(); player && player->group == lists.m_scenario) lists.m_scenario->remove(player);
}

void reset_player() { reset_players(game_entities(), g_game->m_board); }
void turn_scenery_on() {
    sub_areas->turn_scenery_on();
    drop_hold_of_surrounding_sounds(), drop_hold_of_level_music();
    const float black[3] = {0, 0, 0};
    g_game->m_first_fade.fade_in(0.033f, 1.0f, 0.25f, black);
}
void let_sound_groups_go_on() {
    if (g_sounds) g_sounds->silence_groups((1u << sound::kGroups) - 1, false);
}
void show_level_camera(const String& name) {
    CCameraComponent* const camera = game_camera(game_entities());
    if (CLogicCamera* const wanted = find_level_camera(game_entities(), StringId(name.c_str())); camera && wanted) camera->show(*wanted, true, true, true);
}
bool camera_is_there() { return game_camera(game_entities()) != nullptr; }

void start_player_music() {
    if (g_music && a_player_is_there()) g_music->states().begin_level();
}

void hold_level_sounds() {}   // the streams are open from the start on: docs/audio.md, "Streams"

// --- the start ---

void tell_shader_of_fade_in() {}   // "ACTIVATE_FADE_IN": nothing was found to read it

void put_players_in_scenario() {
    if (!level) return;              // FIX (A): the loading was stopped before there was one. The original goes on with null
    const EntityLists& lists = game_entities();
    level->scenario->add(lists.m_first_player.get());
    level->scenario->add(lists.m_second_player.get());
    level->scenario->add(lists.m_third_player.get());
}

bool first_player_is_there() { return game_entities().m_first_player.get() != nullptr; }
void start_player_at(const String& name) {
    const EntityLists& lists = game_entities();
    CEntity* const player = lists.m_first_player.get();
    if (g_game) ask_for_samus(*g_game, false, true, StandsUp::kCrouched, StringId(), false);
    if (CEntity* const start = *name.c_str() && level ? level->scenario->find(StringId(name.c_str())) : nullptr) start_at(*player, *start);
    for (CEntity* const each : {player, lists.m_second_player.get()})
        if (each) each->show(true);                  // 0x0012FEEC
    const CCameraComponent* const camera = game_camera(game_entities());
    if (auto* const follows = camera ? dynamic_cast<CMetroidCameraCtrl*>(camera->controller(StringId("METROID"))) : nullptr) follows->follow_at_once();
}
void start_baby() {
    static const StringId kCreation("BABYHATCHLINGCREATION");
    const CEntity* const her = game_entities().m_player.get();
    const auto* const creation = her ? dynamic_cast<const CBabyHatchlingCreationComponent*>(her->part(kCreation)) : nullptr;
    if (CBabyHatchlingAIComponent* const ai = creation ? baby_ai_of(creation->m_baby.get()) : nullptr) ai->put_at_goal();
}
void tell_minimap_of_start() {
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->show_known_areas();
}
void restore_level_things() {
    if (level) level->scenario->m_arenas.begin();
}
void set_input_on(bool on) { g_input_devices->set_enabled(on); }

// --- entering a sub-area (sub_areas.h) ---

// With 0x001A9718, which gives the first one for a name that isn't there.
namespace {
const SurroundingsPreset* look_named(const StringId& look) {
    if (!level || !level->looks.size()) return nullptr;
    const SurroundingsPreset* its = level->looks.begin();
    while (its != level->looks.end() && !(its->m_name == look)) ++its;
    return its != level->looks.end() ? its : level->looks.begin();
}
}  // namespace
void choose_look(const StringId& look, bool again, bool at_once) {
    if (!g_surroundings || (g_surroundings->m_name == look && !again)) return;
    if (const SurroundingsPreset* const its = look_named(look)) g_surroundings->apply(its, at_once);
}
const SurroundingsPreset* look_there_is() { return g_surroundings ? look_named(g_surroundings->m_name) : nullptr; }

StringId look_of_sub_area() {
    const SubAreaState* const now = g_sub_areas ? g_sub_areas->now() : nullptr;
    const SubAreaSetup* const setup = now ? now->setup() : nullptr;
    return setup ? setup->m_look : StringId();
}

void keep_setup(const StringId& key, const StringId& setup) { g_game->m_board.set(section_of_level(), key, String(setup.c_str())); }

StringId camera_region() {
    const CCameraComponent* const camera = game_camera(game_entities());
    const Collider* const region = camera ? camera->m_region.get() : nullptr;
    return region ? region->m_name : StringId();
}
StringId other_camera_region() {
    const CCameraComponent* const camera = game_camera(game_entities());
    if (!camera || !g_level_shapes) return StringId();
    const Vector3 at = camera->position();
    const Collider* const other = polygons_at(g_level_shapes->m_camera_space, kCameraRed, {at.x, at.y}, camera->m_region.get());
    return other ? other->m_name : StringId();
}

void enter_surroundings(const SubAreaState& state, bool at_once, bool again) {
    const SubAreaSetup* const setup = state.setup();
    choose_look(setup ? setup->m_look : StringId(), again, at_once);
    choose_surrounding_sound(setup ? setup->m_sound : StringId(), again);
    choose_level_music(state.m_area->m_name, state.m_setup, again);
}

bool camera_plays_file() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera && dynamic_cast<const CAnimatedCameraCtrl*>(camera->first());
}
bool plan_sub_area_files(SubAreas& all, const SubAreaState& to) {
    all.plan_files(to, level->scenario.get(), files->manager->sets());
    return all.coming().anything() || all.going().anything();
}
void change_sub_area_files(SubAreas& all) { all.change_files(*files->manager, *classes); }

CrossingPlayer crossing_player() {
    CEntity* const player = game_entities().m_player.get();
    if (!player) return {};
    const auto* const input = static_cast<const CInputComponent*>(player->way(Way::kInput));
    return {true, player->way(Way::kSamusMovement) != nullptr, input && player->way(Way::kPlayerMovement), player->place.place(), player->place.angles(), input ? input->m_x : 0};
}

void put_crossing_player(const Vector3& to) { game_entities().m_player.get()->put_at(to); }
void face_crossing_player(const Vector3& angles) { game_entities().m_player.get()->face(angles); }

void deafen_crossing_player(bool deaf) {
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const input = player ? static_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr) input->ignore_all(deaf, false);
}

void guard_crossing_player(bool guarded) {
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const life = player ? static_cast<CLifeComponent*>(player->way(Way::kLife)) : nullptr) life->m_only_reacts = guarded;
}

void lead_crossing_player(float stick_x) { static_cast<CPlayerMovement*>(game_entities().m_player.get()->way(Way::kPlayerMovement))->force_stick(stick_x, 0); }

void free_crossing_player() {
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const movement = player ? static_cast<CPlayerMovement*>(player->way(Way::kPlayerMovement)) : nullptr) movement->free_stick();
}

void relax_crossing_player() {
    const CEntity& player = *game_entities().m_player.get();
    auto* const movement = static_cast<CPlayerMovement*>(player.way(Way::kPlayerMovement));
    CAnimationComponent* const animation = animation_of(player);
    if (movement->real_speed.y != 0.0f || !animation) return;
    movement->step(g_clock->m_delta);
    animation->play(StringId("relax"), 0.0f, 0x402);
}

// FIX (A), here and in the next: without a camera nothing is done. The original writes to null here.
Vector3 stop_crossing_camera() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return {0, 0, 0};
    camera->m_other_interp = camera->m_current_interp = 0;
    camera->m_other_interp_for = std::numeric_limits<float>::max();
    camera->enable(false);
    return camera->position();
}

void start_crossing_camera() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return;
    camera->m_other_interp = camera->m_default_interp;
    camera->m_other_interp_for = -1.0f;
    camera->enable(true);
    if (CCameraCtrl* const first = camera->first()) first->aim(0, true);
}

CrossingFade crossing_fade() {
    const ScreenFade& fade = g_game->m_first_fade;
    return {fade.m_fade_in_waits || fade.m_rectangle->m_is_fading, fade.m_is_out};
}

namespace { constexpr float kBlack[3] = {0, 0, 0}; }
void fade_crossing_out() { g_game->m_first_fade.fade_out(0.3f, 0.25f, kBlack, true); }
void fade_crossing_in() { g_game->m_first_fade.fade_in(0.1f, 0.3f, 0.25f, kBlack); }


float slow_camera() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return 0;
    const float change = camera->m_interp_change;
    // FIX (A): there may be no controller. The original reads through null.
    if (CCameraCtrl* const first = camera->first()) camera->wait_for(*first, crt::canonical(change * 1.75f), crt::canonical(change * 0.75f), 0.75f);
    return change;
}
void use_level_walls(const StringId& name) { level->shapes.use_walls(name, &g_game->m_board, section_of_level()); }

bool turn_scenery_group(const StringId& name, bool on, const StringId* staying) {
    return !level->scenery || (staying ? level->scenery->turn(name, on, *staying) : level->scenery->turn(name, on)) != Scenery::Turned::kNotYet;
}

bool scenery_group_is_on(const StringId& name) { return level->scenery && level->scenery->is_on(name); }

void add_differing_lights(const StringId& first, const StringId& second, bool of_second, std::vector<uint32_t>& names) {
    if (level->scenery) level->scenery->add_differing(first, second, of_second, names);
}
void lock_take_packs(const StringId& pack, bool locked) {
    if (!files || pack.empty()) return;
    files->manager->lock(pack, locked);
    files->manager->lock(file::twin_of(pack), locked);
}

void have_light_follow(const StringId& light, const ModelObject* model, const StringId& material, uint32_t color) {
    if (level->scenery) level->scenery->have_light_follow(light.hash(), model, material, color);
}

const float* scenery_color(const StringId& model, const StringId& material, uint32_t color) {
    return level && level->scenery ? level->scenery->color_of(model, material, color) : nullptr;
}
void leave_out_scenery(const StringId& name, bool out, bool again) {
    if (level && level->scenery) level->scenery->leave_out(name, out, again);
}
void turn_level_thing(const StringId& name, bool on) {
    if (level && level->scenery) level->scenery->turn_thing(name, on);
}
void set_light_strength(uint32_t name, float strength) {
    if (level->scenery) level->scenery->set_light_strength(name, strength);
}

void animate_scenery(const StringId& model, const LoadedAnimation& by) {
    if (level && level->scenery) level->scenery->animate(model, by);
}

bool turn_actor_group(const StringId& name, bool on, const StringId* staying) {
    if (!staying) return level->scenario->turn_group(name, on);
    return level->scenario->turn_group(name, on, *staying, g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded);
}

bool turn_block_group(const StringId& name, bool on, const StringId* staying) {
    return !level->blocks || (staying ? level->blocks->turn_group(name, on, *staying) : level->blocks->turn_group(name, on));
}

// --- what blocks need (blocks.h) ---

void turn_scenery_at_once(const StringId& name, bool on) {
    if (level && level->scenery) level->scenery->turn_at_once(name, on);
}

PoolItem* show_block(BlockKind kind, const Matrix& place) {
    const HeldModel* const model = level ? level->block_models[uint32_t(kind)] : nullptr;
    return model ? add_large_item(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer, *model->m_object.m_item, place, true) : nullptr;
}

void hide_block(PoolItem& item) { drop_large_item(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer, item); }

void block_group_has_turned(BlockGroup& group, bool on) {
    const CEntity* const player = game_entities().m_player.get();
    if (const CAbilityComponent* const its = player ? abilities_of(*player) : nullptr)
        for (const auto& each : its->m_abilities) each->blocks_have_turned(group, on);
}

void block_has_changed(const Block& block, BlockState from, bool quiet) {
    if (from == BlockState::kCovered && block.m_state != BlockState::kCovered)
        if (const CEntity* const boss = game_entities().m_boss.get())
            if (auto* const its = dynamic_cast<CBossAIComponent*>(boss->way(Way::kAI))) its->block_was_uncovered(block);
    if (g_minimap && block.m39 && from != BlockState::kBroken && block.m_state != BlockState::kCovered) g_minimap->way_is_open({block.m_at.x + 50, block.m_at.y + 50});
    if (block.m_state == BlockState::kBroken && game_entities().m_scenario)
        for (CPickableItemComponent* const item : game_entities().m_scenario->m_hidden_items)
            if (item->m_block == &block) {
                item->uncover();
                break;
            }
    show_block_change(block, from, quiet);
}
bool block_may_come_back(const Block& block) {
    const CEntity* const player = game_entities().m_player.get();
    Hanging hanging;
    const CComponent* const movement = player ? player->way(Way::kMovement) : nullptr;
    const bool hangs = movement && is_a(*movement, &CSamusMovement::s_class) && action_has(*player, "Hang");
    if (hangs) {
        const Vector3& at = static_cast<const CSamusMovement*>(movement)->hangs_at();
        hanging = {{at.x, at.y}, action_has(*player, "Climbing")};
    }
    return block_has_room(block, level->shapes.m_space, hangs ? &hanging : nullptr);
}

float seconds_of_blocks() { return g_clock->seconds_since_start(); }

// The original waits with it while groups of blocks, or of actors, are still being turned.
void settle_level_shapes() { level->shapes.m_space.sort(); }

}  // namespace msr::game
