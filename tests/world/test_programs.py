"""The tests of what a level holds that are programs of their own."""
from harness.program import program

SUB_AREAS = dict(target="sub_areas_probe", script="tests/world/sub_areas.py")
TANKS_NOTED = "tests/world/tanks_noted.py", "tests/world/tanks_noted.h"   # what stands in for the Reserve Tanks
program("sub_areas", **SUB_AREAS, needs=["MSR_CODE_BIN"], files=["tests/harness/original.py"])
program("sub_areas_real", **SUB_AREAS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tests/harness/original.py", "tools/packs.py"])
program("sub_area_parts", target="sub_area_parts_probe", script="tests/world/sub_area_parts.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py"])

BLOCKS = dict(target="blocks_probe", script="tests/world/blocks.py")
BLOCKS_FILES = ["tests/harness/original.py", "tests/world/sub_areas.py", *(f"tests/collision/{each}.py" for each in ("space", "colliders"))]
program("blocks", **BLOCKS, needs=["MSR_CODE_BIN"], files=BLOCKS_FILES)
program("blocks_real", **BLOCKS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BLOCKS_FILES, "tools/packs.py"])

SCENERY = dict(target="scenery_probe", script="tests/world/scenery.py")
SCENERY_FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tests/file/printing_cartridge.h", "tests/resource/resource_requests.py",
                 "tests/resource/graphics_requests.py", "tests/resource/model_requests.py", "tests/resource/model_files.py", "tests/graphics/shader_files.py",
                 "tests/graphics/model_object.py", "tests/graphics/animations.py", "tests/graphics/scene_models.py", "tools/packs.py"]
program("scenery", **SCENERY, needs=["MSR_CODE_BIN"], files=SCENERY_FILES)
program("scenery_real", **SCENERY, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=SCENERY_FILES)

IN_PLAY = dict(target="level_in_play_probe", needs=["MSR_DUMP"])
program("title_in_play", **IN_PLAY)
program("level_in_play", **IN_PLAY, arguments=["c10_samus", "s000_surface", "0"])
program("player_in_play", **IN_PLAY, arguments=["c10_samus", "s000_surface", "player"])
program("effect_in_level", target="effect_in_level_probe", needs=["MSR_DUMP"])
program("spawns_in_play", target="spawns_in_play_probe", needs=["MSR_DUMP"])
program("plants_in_play", target="plants_in_play_probe", needs=["MSR_DUMP"])
program("drivel_in_play", target="drivel_in_play_probe", needs=["MSR_DUMP"])
program("drivel_stronger_in_play", target="drivel_stronger_in_play_probe", needs=["MSR_DUMP"])
program("gunzoo_in_play", target="gunzoo_in_play_probe", needs=["MSR_DUMP"])
program("gravitt_in_play", target="gravitt_in_play_probe", needs=["MSR_DUMP"])
program("tsumuri_in_play", target="tsumuri_in_play_probe", needs=["MSR_DUMP"])
program("acid_tsumuri_in_play", target="acid_tsumuri_in_play_probe", needs=["MSR_DUMP"])
program("autrack_in_play", target="autrack_in_play_probe", needs=["MSR_DUMP"])
program("ramulken_in_play", target="ramulken_in_play_probe", needs=["MSR_DUMP"])
program("halzyn_in_play", target="halzyn_in_play_probe", needs=["MSR_DUMP"])
program("bees_in_play", target="bees_in_play_probe", needs=["MSR_DUMP"])
program("moto_in_play", target="moto_in_play_probe", needs=["MSR_DUMP"])
program("chute_leech_in_play", target="chute_leech_in_play_probe", needs=["MSR_DUMP"])
program("spider_ball_in_play", target="spider_ball_in_play_probe", needs=["MSR_DUMP"])
program("spider_boost_in_play", target="spider_boost_in_play_probe", needs=["MSR_DUMP"])
program("moheek_electric_in_play", target="moheek_electric_in_play_probe", needs=["MSR_DUMP"])
program("moheek_in_play", target="moheek_in_play_probe", needs=["MSR_DUMP"])
program("hornoad_in_play", target="hornoad_in_play_probe", needs=["MSR_DUMP"])
program("alpha_in_play", target="alpha_in_play_probe", needs=["MSR_DUMP"])
program("map_gives_way", target="map_gives_way_probe", needs=["MSR_DUMP"])
program("camera_around_in_play", target="camera_around_in_play_probe", needs=["MSR_DUMP"])
program("alpha_dies", target="alpha_dies_probe", needs=["MSR_DUMP"])
program("alpha_dies_near", target="alpha_dies_probe", arguments=["near"], needs=["MSR_DUMP"])
program("alpha_dies_enough", target="alpha_dies_probe", arguments=["enough"], needs=["MSR_DUMP"])
program("gamma_in_play", target="gamma_in_play_probe", needs=["MSR_DUMP"])
program("gamma_in_play_other", target="gamma_in_play_probe", arguments=["2"], needs=["MSR_DUMP"])
program("gamma_in_play_third", target="gamma_in_play_probe", arguments=["3"], needs=["MSR_DUMP"])
program("gamma_in_play_frozen_in_lightning", target="gamma_in_play_probe", arguments=["0", "lightning"], needs=["MSR_DUMP"])
program("gamma_attacks_in_play", target="gamma_attacks_in_play_probe", needs=["MSR_DUMP"])
program("gamma_lightning_in_play", target="gamma_lightning_in_play_probe", needs=["MSR_DUMP"])
program("arachnus_in_play", target="arachnus_in_play_probe", needs=["MSR_DUMP"])
program("wide_view", target="wide_view_probe", script="tests/world/wide_view.py", needs=["MSR_DUMP"])
program("alpha_rams", target="alpha_rams_probe", needs=["MSR_DUMP"])
program("alpha_lightning_in_play", target="alpha_lightning_in_play_probe", needs=["MSR_DUMP"])
program("dark_crossing_in_play", target="dark_crossing_in_play_probe", needs=["MSR_DUMP"])
program("alpha_reacts_in_play", target="alpha_reacts_in_play_probe", needs=["MSR_DUMP"])
program("gamma_grip_in_play", target="gamma_grip_in_play_probe", needs=["MSR_DUMP"])
program("gamma_reacts_in_play", target="gamma_reacts_in_play_probe", needs=["MSR_DUMP"])
program("gamma_in_lava_lair", target="gamma_lairs_in_play_probe", arguments=["3"], needs=["MSR_DUMP"])
program("gamma_in_its_lair", target="gamma_lairs_in_play_probe", arguments=["6"], needs=["MSR_DUMP"])
program("gamma_004_flees", target="gammas_flee_in_play_probe", arguments=["4"], needs=["MSR_DUMP"])
program("gamma_005_flees", target="gammas_flee_in_play_probe", arguments=["5"], needs=["MSR_DUMP"])
program("missiles_heard_in_play", target="missiles_heard_in_play_probe", needs=["MSR_DUMP"])
program("phase_drift_in_play", target="phase_drift_in_play_probe", needs=["MSR_DUMP"])
program("pulse_over_rooms_in_play", target="pulse_over_rooms_in_play_probe", needs=["MSR_DUMP"])
program("pulse_and_pause_in_play", target="pulse_and_pause_in_play_probe", needs=["MSR_DUMP"])
program("beam_burst_in_play", target="beam_burst_in_play_probe", needs=["MSR_DUMP"])
program("beam_items_in_play", target="beam_items_in_play_probe", needs=["MSR_DUMP"])
program("area_items_in_play", target="area_items_in_play_probe", needs=["MSR_DUMP"])
program("ability_statues_in_play", target="ability_statues_in_play_probe", needs=["MSR_DUMP"])
program("stronger_in_play", target="stronger_in_play_probe", needs=["MSR_DUMP"])
program("gamma_007_flees", target="gammas_flee_in_play_probe", arguments=["7"], needs=["MSR_DUMP"])
program("alpha_grip", target="alpha_grip_probe", needs=["MSR_DUMP"])
program("alpha_mines_in_play", target="alpha_mines_in_play_probe", needs=["MSR_DUMP"])
program("layers_in_play", target="layers_in_play_probe", needs=["MSR_DUMP"])
program("layers_in_play_other", target="layers_in_play_probe", arguments=["Alpha_004"], needs=["MSR_DUMP"])
program("drops_in_play", target="drops_in_play_probe", needs=["MSR_DUMP"])
program("melee_in_play", target="melee_in_play_probe", needs=["MSR_DUMP"])
program("melee_camera_cut_by_death", target="melee_in_play_probe", arguments=["dies"], needs=["MSR_DUMP"])
program("melee_camera_cut_by_level", target="melee_in_play_probe", arguments=["leaves"], needs=["MSR_DUMP"])
program("near_aim_in_play", target="near_aim_in_play_probe", needs=["MSR_DUMP"])
program("water_in_play", target="water_in_play_probe", needs=["MSR_DUMP"])
program("sounds_in_play", target="sounds_in_play_probe", needs=["MSR_DUMP"])
program("scripts_in_play", target="scripts_in_play_probe", arguments=["shared/strings.csv"], files=["shared/strings.csv"], needs=["MSR_DUMP"])
program("first_level", target="first_level_probe", arguments=["tests/world/first_level.buttons"], files=["tests/world/first_level.buttons"], needs=["MSR_DUMP"])
program("pulse_in_first_level", target="first_level_probe", arguments=["tests/world/first_level.buttons", "tests/world/scanning_pulse.buttons", "scan_message"],
        files=["tests/world/first_level.buttons", "tests/world/scanning_pulse.buttons"], needs=["MSR_DUMP"])
program("map_in_first_level", target="first_level_probe", arguments=["tests/world/map_in_first_level.buttons"], files=["tests/world/map_in_first_level.buttons"], needs=["MSR_DUMP"])
program("area1_bomb", target="first_level_probe", arguments=["tests/world/bomb_of_area1.buttons"], files=["tests/world/bomb_of_area1.buttons"], needs=["MSR_DUMP"])
program("area1_to_area2", target="first_level_probe", arguments=["tests/world/seal_of_area1.buttons"], files=["tests/world/seal_of_area1.buttons"], needs=["MSR_DUMP"])
program("area7_between_seals", target="first_level_probe", arguments=["tests/world/first_seal_of_area7.buttons"], files=["tests/world/first_seal_of_area7.buttons"], needs=["MSR_DUMP"])
program("area9_drained_bed", target="first_level_probe", arguments=["tests/world/drained_bed_of_area9.buttons"], files=["tests/world/drained_bed_of_area9.buttons"], needs=["MSR_DUMP"])
program("surface_first_crystal", target="first_level_probe", arguments=["tests/world/first_crystal_of_surface.buttons"], files=["tests/world/first_crystal_of_surface.buttons"], needs=["MSR_DUMP"])
program("ridley_by_buttons", target="first_level_probe", arguments=["tests/world/ridley.buttons", "1"], files=["tests/world/ridley.buttons"], needs=["MSR_DUMP"])
program("ridley_after_death", target="first_level_probe", arguments=["tests/world/ridley.buttons", "tests/world/ridley_after_death.buttons", "fight"],
        files=["tests/world/ridley.buttons", "tests/world/ridley_after_death.buttons"], needs=["MSR_DUMP"])
program("queen_to_title", target="first_level_probe", arguments=["tests/world/queen_to_surface.buttons", "tests/world/ridley.buttons", "station"],
        files=["tests/world/queen_to_surface.buttons", "tests/world/ridley.buttons"], needs=["MSR_DUMP"])
program("new_game_in_play", target="new_game_in_play_probe", needs=["MSR_DUMP"])
program("door_shields_in_play", target="door_shields_in_play_probe", needs=["MSR_DUMP"])
program("super_missiles_in_play", target="super_missiles_in_play_probe", needs=["MSR_DUMP"])
program("beams_in_play", target="beams_in_play_probe", needs=["MSR_DUMP"])
program("frozen_in_play", target="frozen_in_play_probe", needs=["MSR_DUMP"])
program("ai", target="ai_probe", script="tests/world/ai.py", needs=["MSR_CODE_BIN"], files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py"])
program("patrol", target="ai_probe", script="tests/world/patrol.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py"])
program("crawl", target="ai_probe", script="tests/world/crawl.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py"])
program("gotos", target="ai_probe", script="tests/world/gotos.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py"])
program("within", target="ai_probe", script="tests/world/within.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py"])
program("autoad", target="autoad_probe", script="tests/world/autoad.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py", "tests/world/gotos.py"])
program("ways_back", target="ai_probe", script="tests/world/ways_back.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py"])
program("larvae", target="larva_ai_probe", script="tests/world/larvae.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py"])
program("babies", target="babies_probe", script="tests/world/babies.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py", "tests/world/larvae.py"])
for its, probe in {"larva": "larva_ai_probe", "back": "ai_probe", "baby": "babies_probe"}.items():
    program("closing_ways_" + its, target=probe, script="tests/world/closing_ways.py", needs=["MSR_CODE_BIN"], arguments=[its],
            files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/nav_ways.py", "tests/world/ai.py", "tests/world/patrol.py", "tests/world/crawl.py", "tests/world/larvae.py",
                   "tests/world/ways_back.py", "tests/world/babies.py"])
program("held_player", target="held_player_probe", script="tests/world/held_player.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("enemy_movement", target="enemy_movement_probe", script="tests/world/enemy_movement.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("ground_walk", target="enemy_movement_probe", script="tests/world/ground_walk.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/enemy_movement.py", "tests/world/nav_ways.py"])
program("spawns", target="spawns_probe", script="tests/world/spawns.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("metroid_radar", target="metroid_radar_probe", script="tests/world/metroid_radar.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/spawns.py", "tests/world/arenas.py", "tests/world/sounds_noted.py"])
program("metroid_radar_in_play", target="metroid_radar_in_play_probe", needs=["MSR_DUMP"])
program("husk_in_play", target="husk_in_play_probe", needs=["MSR_DUMP"])
program("panels_lock_in_play", target="panels_lock_in_play_probe", needs=["MSR_DUMP"])
program("arenas", target="arenas_probe", script="tests/world/arenas.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/spawns.py"])
program("level_stopped", **IN_PLAY, arguments=["c10_samus", "s000_surface", "stopped"])

ACTORS = dict(target="actor_files_probe", script="tests/world/actor_files.py")
ACTOR_FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tests/file/printing_cartridge.h", "tools/reflection.py", "tools/packs.py"]
program("actor_files", **ACTORS, needs=["MSR_CODE_BIN"], files=ACTOR_FILES)
program("actor_files_real", **ACTORS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=ACTOR_FILES)

AREA_FILES = dict(target="sub_area_files_probe", script="tests/world/sub_area_files.py")
program("sub_area_files", **AREA_FILES, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=[*ACTOR_FILES, "tests/world/actor_files.py"])
program("sub_area_files_real", **AREA_FILES, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*ACTOR_FILES, "tests/world/actor_files.py"])

ENTITIES = dict(target="entities_probe", script="tests/world/entities.py")
ENTITY_FILES = [*ACTOR_FILES, "tests/world/actor_files.py"]
program("entities", **ENTITIES, needs=["MSR_CODE_BIN"], files=ENTITY_FILES)
program("entity_lists", target="entities_probe", script="tests/world/entity_lists.py", needs=["MSR_CODE_BIN"], files=[*ENTITY_FILES, "tests/world/entities.py"])
program("camera", target="camera_probe", script="tests/world/camera.py", needs=["MSR_CODE_BIN"], files=[*ENTITY_FILES, "tests/world/entities.py", "tests/world/entity_lists.py"])
CAMERA_FILES = dict(target="camera_probe", script="tests/world/camera_files.py")
CAMERA_PARTS = [*ENTITY_FILES, "tests/world/entities.py", "tests/world/entity_lists.py", "tests/world/camera.py", "tests/world/made_cameras.py"]
program("camera_files", **CAMERA_FILES, needs=["MSR_CODE_BIN"], files=CAMERA_PARTS)
program("camera_files_real", **CAMERA_FILES, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=CAMERA_PARTS)
CAMERA_AROUND_FILES = [*CAMERA_PARTS, "tests/world/camera_files.py", "tests/world/actions.py", "tests/file/device_requests.py", *(f"tests/resource/{each}_requests.py" for each in ("resource", "graphics", "model")),
                       "tests/resource/model_files.py", *(f"tests/graphics/{each}.py" for each in ("shader_files", "model_object", "animations", "scene_models", "animation_trees", "tree_steps"))]
program("camera_around", target="camera_probe", script="tests/world/camera_around.py", needs=["MSR_CODE_BIN"], files=CAMERA_AROUND_FILES)
program("camera_shakes", target="camera_probe", script="tests/world/camera_shakes.py", needs=["MSR_CODE_BIN"], files=CAMERA_PARTS)
BOUNDARY = dict(target="boundary_camera_probe", script="tests/world/boundary_camera.py")
BOUNDARY_FILES = ["tests/harness/original.py", "tests/world/sub_areas.py", "tests/collision/colliders.py", "tests/collision/space.py"]
program("boundary_camera", **BOUNDARY, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=BOUNDARY_FILES)
program("boundary_camera_looked_for", **BOUNDARY, arguments=["looked for"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BOUNDARY_FILES, "tools/packs.py"])
program("boundary_camera_real", **BOUNDARY, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BOUNDARY_FILES, "tools/packs.py"])
METROID = dict(target="metroid_camera_probe", script="tests/world/metroid_camera.py")
program("metroid_camera", **METROID, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py"])
program("metroid_camera_real", **METROID, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tools/packs.py"])
BOSS_CAMERA = dict(target="boss_camera_probe", script="tests/world/boss_camera.py")
program("boss_camera", **BOSS_CAMERA, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py"])
program("boss_camera_real", **BOSS_CAMERA, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tools/packs.py"])
program("boss_camera_fall", **BOSS_CAMERA, arguments=["fall"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tools/packs.py"])
program("melee_camera", target="melee_camera_probe", script="tests/world/melee_camera.py", needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tests/world/metroid_camera.py"])
program("stun_camera", target="stun_camera_probe", script="tests/world/stun_camera.py", needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tests/world/metroid_camera.py"])
program("ridley_camera", target="ridley_camera_probe", script="tests/world/ridley_camera.py", needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tests/world/metroid_camera.py"])
program("queen_camera", target="queen_camera_probe", script="tests/world/queen_camera.py", needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tests/world/metroid_camera.py"])
program("dna", target="dna_probe", script="tests/world/dna.py", needs=["MSR_CODE_BIN"], files=[*BOUNDARY_FILES, "tests/world/boundary_camera.py", "tests/world/metroid_camera.py"])
STEPS = dict(target="entities_probe", script="tests/world/entity_steps.py")
STEP_FILES = [*ENTITY_FILES, "tests/world/entities.py", "tests/world/entity_lists.py"]
program("entity_steps", **STEPS, needs=["MSR_CODE_BIN"], files=STEP_FILES)
program("entity_steps_real", **STEPS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=STEP_FILES)
STORE = dict(target="entities_probe", script="tests/world/entity_store.py")
STORE_FILES = [*STEP_FILES, "tests/world/entity_steps.py"]
program("entity_store", **STORE, needs=["MSR_CODE_BIN"], files=STORE_FILES)
program("entity_store_real", **STORE, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*STORE_FILES, "tools/packs.py"])
LIST = dict(target="entities_probe", script="tests/world/scenario_list.py")
LIST_FILES = [*STEP_FILES, "tests/world/entity_steps.py"]
program("scenario_list", **LIST, needs=["MSR_CODE_BIN"], files=LIST_FILES)
program("scenario_list_real", **LIST, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=LIST_FILES)
program("level_real", target="entities_probe", script="tests/world/level.py", needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*LIST_FILES, "tests/world/scenario_list.py"])
LEVEL_SOUNDS = dict(target="level_sounds_probe", script="tests/world/level_sounds.py")
LEVEL_SOUNDS_FILES = [*LIST_FILES, "tests/world/scenario_list.py"]
program("level_sounds", **LEVEL_SOUNDS, needs=["MSR_CODE_BIN"], files=LEVEL_SOUNDS_FILES)
program("level_sounds_real", **LEVEL_SOUNDS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=LEVEL_SOUNDS_FILES)
program("players", target="entities_probe", script="tests/world/players.py", needs=["MSR_CODE_BIN"], files=STEP_FILES + ["tests/world/entity_steps.py"])
program("players_real", target="entities_probe", script="tests/world/players.py", arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=STEP_FILES + ["tests/world/entity_steps.py", "tools/packs.py"])
program("entities_real", **ENTITIES, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=ENTITY_FILES)

program("shared_animations", target="shared_animations_probe", script="tests/world/shared_animations.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tests/file/printing_cartridge.h", "tests/resource/resource_requests.py",
               "tests/resource/graphics_requests.py", "tests/resource/model_requests.py", "tests/resource/model_files.py", "tests/graphics/shader_files.py", "tools/packs.py"])

MODELS = dict(target="model_component_probe", script="tests/world/model_component.py")
MODEL_FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tests/file/printing_cartridge.h", "tests/resource/resource_requests.py",
               "tests/resource/graphics_requests.py", "tests/resource/model_requests.py", "tests/resource/model_files.py", "tests/graphics/shader_files.py",
               "tests/graphics/model_object.py", "tests/graphics/animations.py", "tests/graphics/scene_models.py", "tools/packs.py"]
program("model_component", **MODELS, needs=["MSR_CODE_BIN"], files=MODEL_FILES)
program("model_component_real", **MODELS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=MODEL_FILES)
program("samus_model", **MODELS, arguments=["suits"], needs=["MSR_CODE_BIN"], files=MODEL_FILES)
program("samus_in_play", target="samus_in_play_probe", needs=["MSR_DUMP"])
program("samus_dies", target="samus_dies_probe", needs=["MSR_DUMP"])
for dress in ("varia", "gravity", "fusion", "fusion_varia", "fusion_gravity"):
    program(f"samus_dies_{dress}", target="samus_dies_probe", needs=["MSR_DUMP"], arguments=[dress])
program("pause_in_play", target="pause_in_play_probe", needs=["MSR_DUMP"])
program("map_pins_in_play", target="map_pins_in_play_probe", needs=["MSR_DUMP"])
program("lower_screen_in_play", target="lower_screen_in_play_probe", needs=["MSR_DUMP"])
program("ball_in_play", target="ball_in_play_probe", needs=["MSR_DUMP"])
program("items_in_play", target="items_in_play_probe", needs=["MSR_DUMP"])
program("language_in_play", target="language_in_play_probe", needs=["MSR_DUMP"])
program("sharp_letters_in_play", target="sharp_letters_in_play_probe", needs=["MSR_DUMP"])
program("player_texts_in_play", target="player_texts_in_play_probe", arguments=["shared/strings.csv"], files=["shared/strings.csv"], needs=["MSR_DUMP"])
program("help_texts_in_play", target="help_texts_in_play_probe", arguments=["shared/strings.csv"], files=["shared/strings.csv"], needs=["MSR_DUMP"])
program("seal_in_play", target="seal_in_play_probe", needs=["MSR_DUMP"])
program("elevator_in_play", target="elevator_in_play_probe", needs=["MSR_DUMP"])
program("teleporter_in_play", target="teleporter_in_play_probe", needs=["MSR_DUMP"])
program("cutscenes_in_play", target="cutscenes_in_play_probe", needs=["MSR_DUMP"])
program("cutscene_skips_in_play", target="cutscenes_in_play_probe", arguments=["skips"], needs=["MSR_DUMP"])
program("scene_ends_in_play", target="scene_ends_in_play_probe", needs=["MSR_DUMP"])
program("simple_scenes_in_play", target="simple_scenes_in_play_probe", needs=["MSR_DUMP"])
program("creature_scenes_in_play", target="creature_scenes_in_play_probe", arguments=["shared/strings.csv"], files=["shared/strings.csv"], needs=["MSR_DUMP"])
program("area_scenes_in_play", target="area_scenes_in_play_probe", needs=["MSR_DUMP"])
program("arrival_in_play", target="arrival_in_play_probe", needs=["MSR_DUMP"])
program("cutscene_takes", target="cutscene_takes_probe", script="tests/world/cutscene_takes.py", needs=["MSR_CODE_BIN"], files=["tests/file/device_requests.py"])
program("varia_suit_in_play", target="varia_suit_in_play_probe", needs=["MSR_DUMP"])
program("gravity_suit_in_play", target="gravity_suit_in_play_probe", needs=["MSR_DUMP"])
program("fleech_swarm_in_play", target="fleech_swarm_in_play_probe", needs=["MSR_DUMP"])
program("spin_attack_in_play", target="spin_attack_in_play_probe", needs=["MSR_DUMP"])
program("gap_in_play", target="gap_in_play_probe", needs=["MSR_DUMP"])
program("grapple_in_play", target="grapple_in_play_probe", needs=["MSR_DUMP"])
program("pushes_down_in_play", target="pushes_down_in_play_probe", needs=["MSR_DUMP"])
program("grapple_swing_in_play", target="grapple_swing_in_play_probe", needs=["MSR_DUMP"])
program("grapple_moves_in_play", target="grapple_moves_in_play_probe", needs=["MSR_DUMP"])
program("grapple_hang_in_play", target="grapple_hang_in_play_probe", needs=["MSR_DUMP"])
program("parabites_in_play", target="parabites_in_play_probe", needs=["MSR_DUMP"])
program("electric_blow_in_play", target="electric_blow_in_play_probe", needs=["MSR_DUMP"])
program("armor_shocks_in_play", target="armor_shocks_in_play_probe", needs=["MSR_DUMP"])
program("lightning_armor_in_play", target="lightning_armor_in_play_probe", needs=["MSR_DUMP"])
program("blob_thrower_in_play", target="blob_thrower_in_play_probe", needs=["MSR_DUMP"])
program("blocking_plant_in_play", target="blocking_plant_in_play_probe", needs=["MSR_DUMP"])
program("wallfire_balls_in_play", target="wallfire_balls_in_play_probe", needs=["MSR_DUMP"])
program("wallfires_in_play", target="wallfires_in_play_probe", needs=["MSR_DUMP"])
program("glowfly_in_play", target="glowfly_in_play_probe", needs=["MSR_DUMP"])
program("digger_seen_in_play", target="digger_seen_in_play_probe", needs=["MSR_DUMP"])
program("orb_scene_in_play", target="orb_scene_in_play_probe", needs=["MSR_DUMP"])
CALLBACKS = dict(target="model_component_probe", script="tests/world/callbacks.py")
CALLBACK_FILES = [*MODEL_FILES, "tests/world/model_component.py", "tests/world/action_events.py", "tests/world/actor_files.py", "tools/reflection.py"]
program("callbacks", **CALLBACKS, needs=["MSR_CODE_BIN"], files=CALLBACK_FILES)
program("callbacks_real", **CALLBACKS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=CALLBACK_FILES)
program("actors_in_scene", target="actors_in_scene_test", needs=["MSR_DUMP"])

program("input_part", target="input_part_probe", script="tests/world/input_part.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py"])

MOVEMENTS = dict(target="movements_probe", script="tests/world/movements.py")
MOVEMENT_FILES = ["tests/harness/original.py", "tests/world/sub_areas.py", *(f"tests/collision/{each}.py" for each in ("space", "shapes", "lines", "finds", "ways", "moves", "colliders"))]
UNCOUNTED_FILES = [*MOVEMENT_FILES, "tests/harness/uncounted.py"]
program("movements", **MOVEMENTS, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("stands", **MOVEMENTS, arguments=["stands"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("damage", target="damage_probe", script="tests/world/damage.py", needs=["MSR_CODE_BIN"], files=MOVEMENT_FILES)
program("spin_attack", target="spin_attack_probe", script="tests/world/spin_attack.py", needs=["MSR_CODE_BIN"], files=["tests/world/damage.py", *MOVEMENT_FILES])
program("polygon_path", target="polygon_path_probe", script="tests/world/polygon_path.py", needs=["MSR_CODE_BIN"], files=MOVEMENT_FILES)
program("enemy_contacts", target="enemy_movement_probe", script="tests/world/enemy_contacts.py", needs=["MSR_CODE_BIN"], files=["tests/world/enemy_movement.py", *MOVEMENT_FILES])
program("ground_steps", target="enemy_movement_probe", script="tests/world/ground_steps.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/enemy_movement.py", *MOVEMENT_FILES, "tests/world/enemy_contacts.py"])
program("side_steps", target="enemy_movement_probe", script="tests/world/side_steps.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/enemy_movement.py", *MOVEMENT_FILES, "tests/world/enemy_contacts.py", "tests/world/ground_steps.py"])
program("movements_real", **MOVEMENTS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*UNCOUNTED_FILES, "tools/packs.py"])
program("samus_falls", **MOVEMENTS, arguments=["samus"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("moves_in_water", **MOVEMENTS, arguments=["water"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("player_changes", **MOVEMENTS, arguments=["changes"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("ball_rolls", **MOVEMENTS, arguments=["ball"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("turning_ground", **MOVEMENTS, arguments=["turning"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("ball_in_level", **MOVEMENTS, arguments=["ball_level"], needs=["MSR_CODE_BIN"], files=[*UNCOUNTED_FILES, "tests/world/blocks.py"])
program("spider_ball", **MOVEMENTS, arguments=["spider"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("spider_corners", target="movements_probe", script="tests/world/spider_corners.py", needs=["MSR_CODE_BIN"],
        files=[*UNCOUNTED_FILES, *(f"tests/world/{each}.py" for each in ("movements", "blocks", "branches", "sounds_noted"))])
program("samus_on_blocks", **MOVEMENTS, arguments=["blocks"], needs=["MSR_CODE_BIN"], files=[*UNCOUNTED_FILES, "tests/world/blocks.py"])
program("samus_breaks_blocks", **MOVEMENTS, arguments=["breaks"], needs=["MSR_CODE_BIN"], files=[*UNCOUNTED_FILES, "tests/world/blocks.py"])
program("samus_starts", **MOVEMENTS, arguments=["starts"], needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("samus_falls_in_levels", **MOVEMENTS, arguments=["samus_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*UNCOUNTED_FILES, "tools/packs.py"])

SHOTS = dict(target="shots_probe", script="tests/world/shots.py")
SHOT_FILES = ["tests/harness/original.py", "tests/world/sub_areas.py", *(f"tests/collision/{each}.py" for each in ("space", "shapes", "lines", "colliders"))]
program("shots", **SHOTS, arguments=["drawn"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("shots_in_levels", **SHOTS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*SHOT_FILES, "tools/packs.py"])
program("shots_into_blocks", **SHOTS, arguments=["blocks"], needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, "tests/world/blocks.py"])
program("beam_guns", target="shots_probe", script="tests/world/beam_guns.py", needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, "tests/world/shots.py"])
program("missiles_among_shapes", **SHOTS, arguments=["missiles"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("missiles_hurt", **SHOTS, arguments=["missiles_hurt"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("spits", **SHOTS, arguments=["spits"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("fire_balls", **SHOTS, arguments=["fire_balls"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("acid_bombs", **SHOTS, arguments=["acid_bombs"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("stalactites", **SHOTS, arguments=["stalactites"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("missiles_into_blocks", **SHOTS, arguments=["missiles_into_blocks"], needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, "tests/world/blocks.py"])
program("bombs_hurt", **SHOTS, arguments=["bombs_hurt"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
program("bombs_into_blocks", **SHOTS, arguments=["bombs_into_blocks"], needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, "tests/world/blocks.py"])
program("shots_hurt", **SHOTS, arguments=["hurts"], needs=["MSR_CODE_BIN"], files=SHOT_FILES)
PICTURES = dict(target="shots_probe", script="tests/world/shot_pictures.py", needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, "tests/world/shots.py"])
program("shot_pictures", **PICTURES, arguments=["shots"])
program("shot_picture_corners", **PICTURES, arguments=["corners"])
program("shot_picture_boxes", **PICTURES, arguments=["boxes"])
program("shot_hits", target="shots_probe", script="tests/world/shot_hits.py", needs=["MSR_CODE_BIN"], files=[*SHOT_FILES, *(f"tests/world/{each}.py" for each in ("shots", "shot_pictures", "effects_noted"))])
program("gun_sounds", target="gun_sounds_probe", script="tests/world/gun_sounds.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tools/reflection.py", *(f"tests/world/{each}.py" for each in ("sub_areas", "sounds_noted", "effects_noted"))])
program("guns", target="guns_probe", script="tests/world/guns.py", needs=["MSR_CODE_BIN"], files=[*TANKS_NOTED, "tests/harness/original.py", "tests/world/sub_areas.py"])
program("bomb_while_rolling", target="bomb_while_rolling_probe", script="tests/world/bomb_while_rolling.py", needs=["MSR_CODE_BIN"], files=[*TANKS_NOTED, "tests/harness/original.py", *(f"tests/world/{each}.py" for each in ("sub_areas", "guns"))])
program("phase_drift", target="phase_drift_probe", script="tests/world/phase_drift.py", needs=["MSR_CODE_BIN"],
        files=[*TANKS_NOTED, "tests/world/branches.py", "tests/harness/original.py", *(f"tests/world/{each}" for each in ("sub_areas.py", "life.py", "abilities.py", "panels_noted.py", "sounds_noted.py", "sounds_noted.h"))])
program("beam_burst", target="beam_burst_probe", script="tests/world/beam_burst.py", needs=["MSR_CODE_BIN"], files=[*TANKS_NOTED, "tests/harness/original.py", *(f"tests/world/{each}.py" for each in ("sub_areas", "guns", "sounds_noted"))])
program("grapple_beam", target="grapple_beam_probe", script="tests/world/grapple_beam.py", needs=["MSR_CODE_BIN"], files=UNCOUNTED_FILES)
program("few_parts", target="few_parts_probe", script="tests/world/few_parts.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("grapple_begins", target="grapple_begins_probe", script="tests/world/grapple_begins.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("samus_pulls", target="samus_pulls_probe", script="tests/world/samus_pulls.py", needs=["MSR_CODE_BIN"], files=["tests/world/grapple_beam.py", *UNCOUNTED_FILES])
program("samus_hangs_at_points", target="samus_pulls_probe", script="tests/world/samus_hangs_at_points.py", needs=["MSR_CODE_BIN"], files=["tests/world/grapple_beam.py", "tests/world/samus_pulls.py", *UNCOUNTED_FILES])
program("grapple_moves", target="grapple_moves_probe", script="tests/world/grapple_moves.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/grapple_beam.py", "tests/world/samus_pulls.py", *UNCOUNTED_FILES])
program("samus_swings", target="samus_pulls_probe", script="tests/world/samus_swings.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/grapple_beam.py", "tests/world/samus_pulls.py", "tests/world/samus_hangs_at_points.py", *UNCOUNTED_FILES])
program("pieces", target="pieces_probe", script="tests/world/pieces.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("drops", target="drops_probe", script="tests/world/drops.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("drop_directions", target="drop_directions_probe", script="tests/world/drop_directions.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("picture_pool", target="picture_pool_probe", script="tests/world/picture_pool.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("electric_ground", target="electric_ground_probe", script="tests/world/electric_ground.py", needs=["MSR_CODE_BIN"], files=["tests/world/picture_pool.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("drop_looks", target="picture_pool_probe", script="tests/world/drop_looks.py", needs=["MSR_CODE_BIN"], files=["tests/world/picture_pool.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("flying_drops", target="flying_drops_probe", script="tests/world/flying_drops.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("drops_taken", target="flying_drops_probe", script="tests/world/drops_taken.py", needs=["MSR_CODE_BIN"], files=["tests/world/flying_drops.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("fans", target="fans_probe", script="tests/world/fans.py", needs=["MSR_CODE_BIN"], files=["tests/world/effects_noted.py", "tests/world/effects_noted.h", "tests/world/sub_areas.py", "tests/harness/original.py"])
program("interpolation", target="interpolation_probe", script="tests/world/interpolation.py", needs=["MSR_CODE_BIN"], files=["tests/world/effects_noted.py", "tests/world/sub_areas.py", "tests/harness/original.py"])
program("dummy_movement", target="dummy_movement_probe", script="tests/world/dummy_movement.py", needs=["MSR_CODE_BIN"], files=["tests/world/effects_noted.py", "tests/world/sub_areas.py", "tests/harness/original.py"])
program("bombs", target="bombs_probe", script="tests/world/bombs.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/effects_noted.py"])
program("fired_effects", target="fired_effects_probe", script="tests/world/fired_effects.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/effects_noted.py"])
program("fx_component", target="fx_component_probe", script="tests/world/fx_component.py", needs=["MSR_CODE_BIN"], files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py", *(f"tests/collision/{each}.py" for each in ("space", "shapes", "lines", "colliders"))])
program("projectiles", target="projectiles_probe", script="tests/world/projectiles.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])

program("life", target="life_probe", script="tests/world/life.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("attack", target="attack_probe", script="tests/world/attack.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("ai_attack", target="ai_attack_probe", script="tests/world/ai_attack.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py"])
program("attack_choice", target="attack_choice_probe", script="tests/world/attack_choice.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py"])
program("attack_turns", target="attack_turns_probe", script="tests/world/attack_turns.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py"])
program("gullugg_dive", target="gullugg_dive_probe", script="tests/world/gullugg_dive.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py"])
program("hornoad_jump", target="hornoad_jump_probe", script="tests/world/hornoad_jump.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py"])
program("gravitt_claws", target="gravitt_claws_probe", script="tests/world/gravitt_claws.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py"])
program("fleech_swarm", target="fleech_swarm_probe", script="tests/world/fleech_swarm.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("swarm_controller", target="swarm_controller_probe", script="tests/world/swarm_controller.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/picture_pool.py"])
program("diggernaut_chase", target="diggernaut_chase_probe", script="tests/world/diggernaut_chase.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/sounds_noted.py"])
program("diggernaut_chase_in_play", target="diggernaut_chase_in_play_probe", needs=["MSR_DUMP"])
program("trail_begins", target="trail_begins_probe", script="tests/world/trail_begins.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus.py", "tests/world/arachnus_ball.py", "tests/world/branches.py", "tests/world/sounds_noted.py"])
program("what_she_can", target="what_she_can_probe", script="tests/world/what_she_can.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus.py", "tests/world/arachnus_ball.py", "tests/world/branches.py"])
program("bosses_begin", target="bosses_begin_probe", script="tests/world/bosses_begin.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus.py", "tests/world/arachnus_ball.py", "tests/world/branches.py", "tests/world/sounds_noted.py"])
program("shots_begin", target="shots_begin_probe", script="tests/world/shots_begin.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus.py", "tests/world/arachnus_ball.py", "tests/world/branches.py", "tests/world/sounds_noted.py"])
program("blob_thrower_attack", target="blob_thrower_attack_probe", script="tests/world/blob_thrower_attack.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus.py", "tests/world/arachnus_ball.py", "tests/world/branches.py"])
program("blob_thrower", target="swarm_controller_probe", script="tests/world/blob_thrower.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/picture_pool.py", "tests/world/swarm_controller.py", "tests/world/bee_swarm.py"])
program("bee_swarm", target="swarm_controller_probe", script="tests/world/bee_swarm.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/picture_pool.py", "tests/world/swarm_controller.py"])
program("armor_shocks", target="armor_shocks_probe", script="tests/world/armor_shocks.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("lightning_armor", target="lightning_armor_probe", script="tests/world/lightning_armor.py", needs=["MSR_CODE_BIN"],
        files=[*TANKS_NOTED, "tests/world/branches.py", "tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/abilities.py", "tests/world/effects_noted.py", "tests/world/effects_noted.h"])
program("blocking_plant", target="blocking_plant_probe", script="tests/world/blocking_plant.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/pool.py"])
program("wallfires", target="wallfires_probe", script="tests/world/wallfires.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/effects_noted.py", "tests/world/effects_noted.h"])
program("wallfire_balls", target="wallfire_balls_probe", script="tests/world/wallfire_balls.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/drivel_bomb.py", "tests/world/spit_stand_ins.h"])
program("gawron", target="gawron_probe", script="tests/world/gawron.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/spit_stand_ins.h"])
program("autoad_in_play", target="autoad_in_play_probe", needs=["MSR_DUMP"])
program("autoad_black_in_play", target="autoad_in_play_probe", needs=["MSR_DUMP"], arguments=["black"])
program("zeta_in_play", target="zeta_in_play_probe", needs=["MSR_DUMP"])
program("omega_in_play", target="omega_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("omega_in_play_2", target="omega_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("omega_in_play_3", target="omega_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("omega_attacks_in_play", target="omega_attacks_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("omega_attacks_in_play_2", target="omega_attacks_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("omega_attacks_in_play_3", target="omega_attacks_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("omega_plasma_in_play", target="omega_plasma_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("omega_plasma_in_play_2", target="omega_plasma_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("omega_plasma_in_play_3", target="omega_plasma_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("omega_stalactites_in_play", target="omega_stalactites_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("omega_stalactites_in_play_2", target="omega_stalactites_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("omega_stalactites_in_play_3", target="omega_stalactites_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("omega_fight_in_play", target="omega_fight_in_play_probe", needs=["MSR_DUMP"], arguments=["5"])
program("omega_fight_in_play_2", target="omega_fight_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("omega_fight_in_play_3", target="omega_fight_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_in_play", target="diggernaut_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_in_play_2", target="diggernaut_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_in_play_3", target="diggernaut_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_drills_in_play", target="diggernaut_drills_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_drills_in_play_2", target="diggernaut_drills_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_drills_in_play_3", target="diggernaut_drills_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_lasers_in_play", target="diggernaut_lasers_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_lasers_in_play_2", target="diggernaut_lasers_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_lasers_in_play_3", target="diggernaut_lasers_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_vortex_in_play", target="diggernaut_vortex_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_vortex_in_play_2", target="diggernaut_vortex_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_vortex_in_play_3", target="diggernaut_vortex_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_rocks_in_play", target="diggernaut_rocks_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_rocks_in_play_2", target="diggernaut_rocks_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_rocks_in_play_3", target="diggernaut_rocks_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_ring_in_play", target="diggernaut_ring_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_ring_in_play_2", target="diggernaut_ring_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_ring_in_play_3", target="diggernaut_ring_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_head_in_play", target="diggernaut_head_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_death_in_play", target="diggernaut_death_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_death_in_play_2", target="diggernaut_death_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_death_in_play_3", target="diggernaut_death_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_by_keys", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["1"])
program("diggernaut_by_keys_2", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["2"])
program("diggernaut_by_keys_3", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["3"])
program("diggernaut_by_keys_4", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["11"])
program("diggernaut_by_keys_5", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["22"])
program("diggernaut_by_keys_6", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["33"])
program("diggernaut_by_keys_7", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["41"])
program("diggernaut_by_keys_8", target="diggernaut_by_keys_probe", needs=["MSR_DUMP"], arguments=["52"])
program("hit_seen_in_play", target="hit_seen_in_play_probe", needs=["MSR_DUMP"])
program("drained_in_play", target="drained_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("drained_in_play_2", target="drained_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("drained_in_play_3", target="drained_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("larvae_in_play", target="larvae_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("larvae_in_play_2", target="larvae_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("larvae_in_play_3", target="larvae_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_in_play", target="queen_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_in_play_2", target="queen_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_in_play_3", target="queen_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_in_play", target="ridley_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_in_play_2", target="ridley_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_in_play_3", target="ridley_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_beaten_in_play", target="ridley_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_beaten_in_play_2", target="ridley_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_beaten_in_play_3", target="ridley_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_strikes_in_play", target="ridley_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_strikes_in_play_2", target="ridley_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_strikes_in_play_3", target="ridley_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_fire_in_play", target="ridley_fire_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_fire_in_play_2", target="ridley_fire_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_fire_in_play_3", target="ridley_fire_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_tail_in_play", target="ridley_tail_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_tail_in_play_2", target="ridley_tail_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_tail_in_play_3", target="ridley_tail_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_grab_in_play", target="ridley_grab_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("ridley_grab_in_play_2", target="ridley_grab_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("ridley_grab_in_play_3", target="ridley_grab_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_strikes_in_play", target="queen_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_strikes_in_play_2", target="queen_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_strikes_in_play_3", target="queen_strikes_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_boost_in_play", target="queen_boost_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_boost_in_play_2", target="queen_boost_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_arcs_in_play", target="queen_arcs_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_arcs_in_play_2", target="queen_arcs_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_arcs_in_play_3", target="queen_arcs_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_balls_in_play", target="queen_balls_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_balls_in_play_2", target="queen_balls_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_balls_in_play_3", target="queen_balls_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("baby_in_play", target="baby_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("baby_in_play_2", target="baby_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("baby_in_play_3", target="baby_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_mouth_in_play", target="queen_mouth_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_mouth_in_play_2", target="queen_mouth_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_mouth_in_play_3", target="queen_mouth_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_inside_in_play", target="queen_inside_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_inside_in_play_2", target="queen_inside_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("queen_inside_in_play_3", target="queen_inside_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_beaten_in_play", target="queen_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("queen_beaten_in_play_2", target="queen_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("queen_beaten_by_missiles", target="queen_beaten_in_play_probe", needs=["MSR_DUMP"], arguments=["13", "missiles"])
program("ball_in_queen", target="queen_mouth_in_play_probe", script="tests/world/ball_in_queen.py", needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py"])
program("baby_eats_in_play", target="baby_eats_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("baby_eats_in_play_2", target="baby_eats_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("baby_eats_in_play_3", target="baby_eats_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("baby_waits_in_play", target="baby_waits_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("baby_waits_in_play_2", target="baby_waits_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("baby_waits_in_play_3", target="baby_waits_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("zeta_climbs_in_play", target="zeta_climbs_in_play_probe", needs=["MSR_DUMP"])
program("zeta_attacks_in_play", target="zeta_attacks_in_play_probe", needs=["MSR_DUMP"])
program("zeta_fire_in_play", target="zeta_fire_in_play_probe", needs=["MSR_DUMP"])
program("leaving_levels_in_play", target="leaving_levels_in_play_probe", needs=["MSR_DUMP"])
program("gawron_in_play", target="gawron_in_play_probe", needs=["MSR_DUMP"])
program("autrack", target="autrack_probe", script="tests/world/autrack.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/effects_noted.py", "tests/world/effects_noted.h"])
program("gunzoo", target="gunzoo_probe", script="tests/world/gunzoo.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/autrack.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py",
               "tests/world/gullugg_dive.py", "tests/world/effects_noted.py", "tests/world/effects_noted.h"])
program("drivel_bomb", target="drivel_bomb_probe", script="tests/world/drivel_bomb.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/spit_stand_ins.h"])
program("drivel_stronger", target="drivel_stronger_probe", script="tests/world/drivel_stronger.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/drivel_bomb.py", "tests/world/spit_stand_ins.h"])
program("hornoad_spit", target="hornoad_spit_probe", script="tests/world/hornoad_spit.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/drivel_bomb.py", "tests/world/spit_stand_ins.h"])
program("moheek_ram", target="moheek_ram_probe", script="tests/world/moheek_ram.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/hornoad_jump.py"])
program("halzyns", target="halzyns_probe", script="tests/world/halzyns.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/hornoad_jump.py", "tests/world/moheek_ram.py"])
program("ramulkens", target="ramulkens_probe", script="tests/world/ramulkens.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/hornoad_jump.py", "tests/world/moheek_ram.py"])
program("motos", target="motos_probe", script="tests/world/motos.py", needs=["MSR_CODE_BIN"], files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py"])
program("tsumuri", target="tsumuri_probe", script="tests/world/tsumuri.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py"])
program("glowfly", target="glowfly_probe", script="tests/world/glowfly.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/tsumuri.py"])
program("glowfly_burst", target="glowfly_probe", script="tests/world/glowfly_burst.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/tsumuri.py", "tests/world/glowfly.py"])
program("who_is_told", target="who_is_told_probe", script="tests/world/who_is_told.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py"])
program("tsumuri_trail", target="tsumuri_trail_probe", script="tests/world/tsumuri_trail.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/tsumuri.py"])
program("acid_tsumuri", target="acid_tsumuri_probe", script="tests/world/acid_tsumuri.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py",
               "tests/world/tsumuri.py", "tests/world/tsumuri_trail.py", "tests/world/spit_stand_ins.h"])
program("alpha_ai", target="alpha_ai_probe", script="tests/world/alpha_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py"])
program("gamma_ai", target="gamma_ai_probe", script="tests/world/gamma_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py"])
program("zeta_ai", target="zeta_ai_probe", script="tests/world/zeta_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py"])
program("omega_ai", target="omega_ai_probe", script="tests/world/omega_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py"])
program("omega_attacks", target="omega_attacks_probe", script="tests/world/omega_attacks.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/omega_ai.py"])
program("omega_stalactites", target="omega_stalactites_probe", script="tests/world/omega_stalactites.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/omega_ai.py", "tests/world/omega_attacks.py",
               "tests/world/effects_noted.py"])
program("diggernaut_ai", target="diggernaut_ai_probe", script="tests/world/diggernaut_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py"])
program("diggernaut_ring", target="diggernaut_ai_probe", script="tests/world/diggernaut_ring.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py"])
program("diggernaut_death", target="diggernaut_ai_probe", script="tests/world/diggernaut_death.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py"])
program("diggernaut_drills", target="diggernaut_drills_probe", script="tests/world/diggernaut_drills.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py"])
program("queen_combos", target="queen_combos_probe", script="tests/world/queen_combos.py", needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py"])
program("queen_ai", target="queen_ai_probe", script="tests/world/queen_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py"])
program("hung_model", target="hung_model_probe", script="tests/world/hung_model.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py"])
program("boss_colors", target="boss_colors_probe", script="tests/world/boss_colors.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py"])
program("ridley_ai", target="ridley_ai_probe", script="tests/world/ridley_ai.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py"])
program("queen_mouth", target="queen_mouth_probe", script="tests/world/queen_mouth.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py"])
program("queen_inside", target="queen_mouth_probe", script="tests/world/queen_inside.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py", "tests/world/queen_mouth.py"])
program("queen_dies", target="queen_mouth_probe", script="tests/world/queen_dies.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py", "tests/world/queen_mouth.py"])
program("queen_strikes", target="queen_strikes_probe", script="tests/world/queen_strikes.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py"])
program("queen_arcs", target="queen_arcs_probe", script="tests/world/queen_arcs.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py"])
program("queen_balls", target="queen_balls_probe", script="tests/world/queen_balls.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py", "tests/world/queen_attacks.py", "tests/world/queen_ai.py"])
program("storm_in_play", target="storm_in_play_probe", needs=["MSR_DUMP"], arguments=["1"])
program("storm_in_play_2", target="storm_in_play_probe", needs=["MSR_DUMP"], arguments=["2"])
program("storm_in_play_3", target="storm_in_play_probe", needs=["MSR_DUMP"], arguments=["3"])
program("ridley_strikes", target="ridley_strikes_probe", script="tests/world/ridley_strikes.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/ridley_ai.py", "tests/world/queen_combos.py", "tests/harness/original.py", "tests/script/script_calls.py"])
program("ridley_fire", target="ridley_fire_probe", script="tests/world/ridley_fire.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/effects_noted.py", "tests/world/life.py", "tests/world/sounds_noted.py", "tests/world/sub_areas.py", "tools/packs.py"])
program("ridley_tail", target="ridley_tail_probe", script="tests/world/ridley_tail.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/ridley_strikes.py", "tests/world/ridley_ai.py", "tests/world/queen_combos.py", "tests/harness/original.py", "tests/script/script_calls.py"])
program("ridley_grab", target="ridley_grab_probe", script="tests/world/ridley_grab.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/ridley_strikes.py", "tests/world/ridley_ai.py", "tests/world/queen_combos.py", "tests/harness/original.py", "tests/script/script_calls.py"])
program("menu_animation", target="menu_animation_probe", script="tests/world/menu_animation.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/script/script_calls.py"])
program("ridley_storm", target="ridley_storm_probe", script="tests/world/ridley_storm.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/script/script_calls.py"])
program("queen_attacks", target="queen_attacks_probe", script="tests/world/queen_attacks.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tools/packs.py", "tests/world/queen_combos.py"])
program("diggernaut_lasers", target="diggernaut_lasers_probe", script="tests/world/diggernaut_lasers.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py"])
program("diggernaut_vortex", target="diggernaut_vortex_probe", script="tests/world/diggernaut_vortex.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py", "tests/world/diggernaut_lasers.py"])
program("diggernaut_rocks", target="diggernaut_rocks_probe", script="tests/world/diggernaut_rocks.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/diggernaut_ai.py", "tests/world/diggernaut_lasers.py", "tests/world/effects_noted.py", "tests/world/sounds_noted.py"])
program("zeta_behaviors", target="zeta_behaviors_probe", script="tests/world/zeta_behaviors.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/zeta_ai.py"])
program("zeta_attacks", target="zeta_attacks_probe", script="tests/world/zeta_attacks.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/zeta_ai.py"])
program("zeta_fire", target="zeta_fire_probe", script="tests/world/zeta_fire.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/zeta_ai.py", "tests/world/zeta_attacks.py"])
program("gamma_attacks", target="gamma_attacks_probe", script="tests/world/gamma_attacks.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py"])
program("gamma_lightning", target="gamma_lightning_probe", script="tests/world/gamma_lightning.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py", "tests/world/gamma_attacks.py"])
program("gamma_valves", target="gamma_valves_probe", script="tests/world/gamma_valves.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py"])
program("gamma_state", target="gamma_state_probe", script="tests/world/gamma_state.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py", "tests/world/branches.py"])
program("gamma_lands", target="gamma_lands_probe", script="tests/world/gamma_lands.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py", "tests/world/gamma_attacks.py", "tests/world/branches.py",
               "tests/collision/space.py", "tests/collision/colliders.py"])
program("gamma_goes", target="gamma_goes_probe", script="tests/world/gamma_goes.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py", "tests/world/gamma_attacks.py", "tests/world/gamma_lands.py", "tests/world/branches.py",
               "tests/collision/space.py", "tests/collision/colliders.py"])
program("gamma_chase", target="gamma_goes_probe", script="tests/world/gamma_chase.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/gamma_ai.py", "tests/world/gamma_attacks.py", "tests/world/gamma_lands.py", "tests/world/gamma_goes.py", "tests/world/branches.py",
               "tests/collision/space.py", "tests/collision/colliders.py"])
program("gamma_climb", target="gamma_climb_probe", script="tests/world/gamma_climb.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("alpha_ram", target="alpha_ram_probe", script="tests/world/alpha_ram.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py",
               "tests/world/branches.py", "tests/collision/space.py", "tests/collision/colliders.py"])
program("alpha_mines", target="alpha_mines_probe", script="tests/world/alpha_mines.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/alpha_ram.py",
               "tests/collision/space.py", "tests/collision/colliders.py"])
program("metroid_reacts", target="alpha_mines_probe", script="tests/world/metroid_reacts.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/alpha_mines.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py", "tests/world/alpha_ram.py",
               "tests/collision/space.py", "tests/collision/colliders.py"])
program("arachnus", target="arachnus_probe", script="tests/world/arachnus.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus_ball.py"])
program("arachnus_pair", target="arachnus_probe", script="tests/world/arachnus_pair.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus_ball.py", "tests/world/arachnus.py", "tests/world/branches.py"])
program("arachnus_attacks", target="arachnus_attacks_probe", script="tests/world/arachnus_attacks.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/arachnus_ball.py"])
program("shock_wave", target="shock_wave_probe", script="tests/world/shock_wave.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("arachnus_ball", target="arachnus_ball_probe", script="tests/world/arachnus_ball.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("death_scene", target="death_scene_probe", script="tests/world/death_scene.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("minimap", target="minimap_probe", script="tests/world/minimap.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("minimap_real", target="minimap_probe", script="tests/world/minimap.py", arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tools/packs.py"])
program("minimap_signs", target="minimap_probe", script="tests/world/minimap_signs.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py"])
program("minimap_signs_real", target="minimap_probe", script="tests/world/minimap_signs.py", arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tools/packs.py"])
program("minimap_drawing", target="minimap_probe", script="tests/world/minimap_drawing.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py"])
program("minimap_drawing_real", target="minimap_probe", script="tests/world/minimap_drawing.py", arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tools/packs.py"])
program("minimap_pins", target="minimap_probe", script="tests/world/minimap_pins.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tests/world/minimap_drawing.py"])
program("metroid_finder", target="minimap_probe", script="tests/world/metroid_finder.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tests/world/minimap_drawing.py"])
program("metroid_finder_real", target="minimap_probe", script="tests/world/metroid_finder.py", arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tests/world/minimap_drawing.py", "tools/packs.py"])
program("minimap_shown", target="minimap_probe", script="tests/world/minimap_shown.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tests/world/branches.py"])
program("minimap_wave", target="minimap_probe", script="tests/world/minimap_wave.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py"])
program("minimap_pool", target="minimap_probe", script="tests/world/minimap_pool.py", needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/minimap.py", "tests/world/minimap_signs.py", "tools/packs.py"])
program("boss_checkpoints", target="boss_checkpoints_probe", script="tests/world/boss_checkpoints.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("boss_fight", target="boss_fight_probe", script="tests/world/boss_fight.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/seen_near.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/attack.py", "tests/world/ai_attack.py", "tests/world/attack_choice.py", "tests/world/gullugg_dive.py", "tests/world/alpha_ai.py"])
WAYS = dict(target="ways_probe", script="tests/world/nav_ways.py")
program("ways", **WAYS, needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py"])
program("ways_real", **WAYS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tools/packs.py"])
program("enemy_life", target="enemy_life_probe", script="tests/world/enemy_life.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/effects_noted.py"])
program("melee", target="melee_probe", script="tests/world/melee.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("pulse_shows", target="pulse_shows_probe", script="tests/world/pulse_shows.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/branches.py", "tests/world/sounds_noted.py", "tests/world/sounds_noted.h"])
program("cutscene_waits", target="cutscene_waits_probe", script="tests/world/cutscene_waits.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py"])
program("cutscene_play", target="cutscene_play_probe", script="tests/world/cutscene_play.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py", "tests/world/cutscene_waits.py"])
program("baby_creation", target="baby_creation_probe", script="tests/world/baby_creation.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py", "tests/world/cutscene_waits.py"])
program("armor_look", target="armor_look_probe", script="tests/world/armor_look.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py", "tests/world/cutscene_waits.py"])
program("spawn_makes", target="spawn_makes_probe", script="tests/world/spawn_makes.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py", "tests/world/cutscene_waits.py"])
program("take_scene", target="take_scene_probe", script="tests/world/take_scene.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/branches.py"])
program("abilities", target="abilities_probe", script="tests/world/abilities.py", needs=["MSR_CODE_BIN"],
        files=[*TANKS_NOTED, "tests/world/branches.py", "tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/sounds_noted.py", "tests/world/sounds_noted.h"])
program("melee_hits", target="melee_hits_probe", script="tests/world/melee_hits.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("countered", target="countered_probe", script="tests/world/countered.py", needs=["MSR_CODE_BIN"],
        files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("special_energy", target="special_energy_probe", script="tests/world/special_energy.py", needs=["MSR_CODE_BIN"],
        files=[*TANKS_NOTED, "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("player_life", target="player_life_probe", script="tests/world/player_life.py", needs=["MSR_CODE_BIN"],
        files=[*TANKS_NOTED, "tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/effects_noted.py"])
TRIGGERS = dict(target="triggers_probe", script="tests/world/triggers.py", needs=["MSR_CODE_BIN"],
                files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/effects_noted.py"])
program("triggers", **TRIGGERS)
program("areas", **TRIGGERS, arguments=["areas"])
DOORS = dict(target="doors_probe", script="tests/world/doors.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("doors", **DOORS)
program("colliders_by_action", **DOORS, arguments=["colliders"])
program("frozen", target="frozen_probe", script="tests/world/frozen.py", needs=["MSR_CODE_BIN"], files=["tests/world/branches.py", "tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("tutorials", target="tutorials_probe", script="tests/world/tutorials.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("usables", target="usables_probe", script="tests/world/usables.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("holds", target="holds_probe", script="tests/world/holds.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("pool", target="pool_probe", script="tests/world/pool.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("dna_taking", target="dna_taking_probe", script="tests/world/dna_taking.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/branches.py"])
program("seal", target="seal_probe", script="tests/world/seal.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/panels_noted.py", "tests/world/sub_areas.py", "tests/world/life.py", "tests/world/pool.py"])
program("items", target="items_probe", script="tests/world/items.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("landmarks", target="landmarks_probe", script="tests/world/landmarks.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("platforms", target="platforms_probe", script="tests/world/platforms.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("statues", target="statues_probe", script="tests/world/statues.py", needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])
program("door_shields", target="door_shields_probe", script="tests/world/door_shields.py", needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/world/sub_areas.py", "tests/world/life.py"])

ACTIONS = dict(target="actions_probe", script="tests/world/actions.py")
ACTIONS_FILES = ["tests/world/actor_files.py", "tests/harness/original.py", "tools/reflection.py", "tools/packs.py", "tests/file/device_requests.py",
                 *(f"tests/resource/{each}_requests.py" for each in ("resource", "graphics", "model")), "tests/resource/model_files.py",
                 *(f"tests/graphics/{each}.py" for each in ("shader_files", "model_object", "animations", "scene_models", "animation_trees", "tree_steps"))]
program("actions", **ACTIONS, needs=["MSR_CODE_BIN"], files=ACTIONS_FILES)
program("action_calls", target="actions_probe", script="tests/world/action_calls.py", needs=["MSR_CODE_BIN"], files=[*ACTIONS_FILES, "tests/world/actions.py", "tests/world/branches.py"])
program("actions_real", **ACTIONS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=ACTIONS_FILES)

WALKS = dict(target="movements_probe", script="tests/world/samus_walks.py", files=[*UNCOUNTED_FILES, *ACTIONS_FILES, "tests/world/movements.py", "tests/world/actions.py"])
program("samus_walks", **WALKS, arguments=["drawn"], needs=["MSR_CODE_BIN"])
program("samus_in_water", **WALKS, arguments=["water"], needs=["MSR_CODE_BIN"])
program("samus_jumps", **WALKS, arguments=["jumps"], needs=["MSR_CODE_BIN"])
program("samus_jumps_in_first_level", **WALKS, arguments=["jumps_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_wall_jumps", **WALKS, arguments=["walls"], needs=["MSR_CODE_BIN"])
program("samus_wall_jumps_in_first_level", **WALKS, arguments=["walls_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_crouches", **WALKS, arguments=["crouches"], needs=["MSR_CODE_BIN"])
program("samus_crouches_in_first_level", **WALKS, arguments=["crouches_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_aims", **WALKS, arguments=["aims"], needs=["MSR_CODE_BIN"])
program("samus_aims_in_first_level", **WALKS, arguments=["aims_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_aims_freely", **WALKS, arguments=["frees"], needs=["MSR_CODE_BIN"])
program("samus_aims_freely_in_first_level", **WALKS, arguments=["frees_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_hangs_on_blocks", **{**WALKS, "files": [*WALKS["files"], "tests/world/blocks.py"]}, arguments=["hangs_on_blocks"], needs=["MSR_CODE_BIN"])
program("samus_hangs", **WALKS, arguments=["hangs"], needs=["MSR_CODE_BIN"])
program("samus_hangs_in_first_level", **WALKS, arguments=["hangs_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_gaps", **WALKS, arguments=["gaps"], needs=["MSR_CODE_BIN"])
program("samus_gaps_in_area1", **WALKS, arguments=["gaps_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_low_edges", **WALKS, arguments=["low_edges"], needs=["MSR_CODE_BIN"])
program("samus_low_edges_in_first_level", **WALKS, arguments=["low_edges_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_shoots", **WALKS, arguments=["shoots"], needs=["MSR_CODE_BIN"])
program("samus_shoots_as_ball", **WALKS, arguments=["shoots_as_ball"], needs=["MSR_CODE_BIN"])
program("samus_shoots_in_first_level", **WALKS, arguments=["shoots_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("samus_locks", **WALKS, arguments=["locks"], needs=["MSR_CODE_BIN"])
program("samus_locks_in_first_level", **WALKS, arguments=["locks_real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("near_aims", **(WALKS | dict(script="tests/world/near_aims.py", files=[*WALKS["files"], "tests/world/samus_walks.py"])), needs=["MSR_CODE_BIN"])
program("aim_laser", **(WALKS | dict(script="tests/world/aim_laser.py", files=[*WALKS["files"], "tests/world/samus_walks.py", "tests/world/near_aims.py"])), needs=["MSR_CODE_BIN"])
program("samus_walks_in_first_level", **WALKS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("audio_component", target="audio_component_probe", script="tests/world/audio_component.py", files=["tests/audio/cwav.py", "tests/audio/sound_player.py", "tests/harness/original.py"],
        needs=["MSR_CODE_BIN"])
program("credits_in_play", target="credits_in_play_probe", needs=["MSR_DUMP"])
program("ending_in_play", target="ending_in_play_probe", needs=["MSR_DUMP"])
program("ways_to_play_in_play", target="ways_to_play_in_play_probe", needs=["MSR_DUMP"])
program("gift_bags_in_play", target="gift_bags_in_play_probe", needs=["MSR_DUMP"])
program("metroid_finder_in_play", target="metroid_finder_in_play_probe", needs=["MSR_DUMP"])
program("gifts_of_a_game_in_play", target="gifts_of_a_game_in_play_probe", needs=["MSR_DUMP"])
program("gift_page_in_play", target="gift_page_in_play_probe", needs=["MSR_DUMP"])
program("reserve_tanks_in_play", target="reserve_tanks_in_play_probe", needs=["MSR_DUMP"])
program("arrival_tune_in_play", target="arrival_tune_in_play_probe", needs=["MSR_DUMP"])
program("file_options_in_play", target="file_options_in_play_probe", needs=["MSR_DUMP"])
program("gallery_in_play", target="gallery_in_play_probe", needs=["MSR_DUMP"])
program("gallery_extras_in_play", target="gallery_extras_in_play_probe", needs=["MSR_DUMP"])
