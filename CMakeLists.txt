cmake_minimum_required(VERSION 3.21)
if(NOT CMAKE_BUILD_TYPE)   # before project(), which takes Debug by itself on Windows
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Release, Debug or RelWithDebInfo" FORCE)
endif()
project(msr_native LANGUAGES C CXX)
# docs/build.md says how to build and run this.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The flags that decide what arithmetic computes, in every target below, the submodules' included.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  message(FATAL_ERROR "Microsoft's compiler can't be told how the 3DS counts (docs/build.md, \"Arithmetic\"), so the game might play differently. "
                      "Build with clang-cl: -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl")
endif()
if(MSVC)   # clang-cl, which takes clang's own flags behind this
  set(clang "/clang:")
  add_compile_options(/utf-8)
endif()
file(STRINGS shared/game_flags.txt game_flags REGEX "^-")
list(TRANSFORM game_flags PREPEND "${clang}")
add_compile_options(${game_flags})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/game_flags.txt)
# No program holds the folder that it was built in: the same code gives the same bytes in every checkout, and the test ledger knows it again (docs/testing.md).
add_compile_options("${clang}-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")

# --- What we build on ---
find_package(SDL3 CONFIG REQUIRED)

# The setup kit (a submodule): its 3DS dump reader. Only the parts a target of ours links are built.
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/re-kit/CMakeLists.txt")
  message(FATAL_ERROR "extern/re-kit is empty: run git submodule update --init")
endif()
# Its pages look as this file says. FORCE: a build folder made before has the kit's own there.
set(REKIT_FAMILY_THEME "${CMAKE_SOURCE_DIR}/shared/setup-theme.json" CACHE FILEPATH "the look of the setup kit's pages" FORCE)
add_subdirectory(extern/re-kit EXCLUDE_FROM_ALL)

# The shared 3DS modules belong here: a submodule in extern/, added like the kit, before our own targets.

# The game's Lua: the official 5.1.4 source, unchanged in extern/, with the files the game changed taken from src/game/lua
# and the game's configuration put before every file (docs/lua.md). Built as C++, so that an error runs the destructors of
# our own functions on its way out: FIX (A). Left out: the libraries the game doesn't have, and linit.c, which lists them.
set(lua_src extern/lua-5.1.4/src)
set(lua_files src/game/lua/ldump.c src/game/lua/lmathlib.c src/game/lua/lstrlib.c src/game/lua/lundump.c)
foreach(name lapi lauxlib lbaselib lcode ldebug ldo lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable
             ltablib ltm lvm lzio)
  list(APPEND lua_files ${lua_src}/${name}.c)
endforeach()
add_library(msr_lua STATIC ${lua_files})
set_source_files_properties(${lua_files} PROPERTIES LANGUAGE CXX)
target_include_directories(msr_lua PUBLIC src)
target_link_libraries(msr_lua PUBLIC msr_float_math)
target_include_directories(msr_lua SYSTEM PUBLIC ${lua_src})
set(lua_config "${CMAKE_SOURCE_DIR}/src/game/lua/lua_config.h")
if(MSVC)
  target_compile_options(msr_lua PRIVATE "/FI${lua_config}")
else()
  target_compile_options(msr_lua PRIVATE -include "${lua_config}")
endif()
target_compile_options(msr_lua PRIVATE -Wno-deprecated -Wno-empty-body)

# --- Our own code: stricter than what the submodules are held to ---
# Errors: a float turned into an integer or a double into a float without saying so (the 3DS's conversions differ from
# the PC's), and a pointer cast to an integer too small for it.
if(MSVC)
  add_compile_options(/W4 -Werror=void-pointer-to-int-cast -Werror=pointer-to-int-cast)   # what Microsoft's C++ lets pass
else()
  add_compile_options(-Wall -Wextra)   # C++ itself refuses the pointer cast here
endif()
add_compile_options(-Werror=float-conversion)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Werror=implicit-float-conversion)       # clang's name for a double into a float
endif()

# What the game's code asks of the PC's side, and the pacing of its steps: no SDL in here.
add_library(msr_clock STATIC
  src/platform/clock/step_pacer.cpp
  src/platform/clock/step_wait.cpp
  src/platform/clock/system_tick.cpp
  src/platform/system/close_request.cpp)
target_include_directories(msr_clock PUBLIC src)

# The mixer: no sound device in here (docs/audio.md).
add_library(msr_audio STATIC
  src/platform/audio/adpcm.cpp
  src/platform/audio/mixer.cpp
  src/platform/audio/step_sound.cpp)
target_include_directories(msr_audio PUBLIC src)

# The new HUD's shapes, letters and looks, which know nothing of the game (docs/new-hud.md).
# The font for letters that the game's haven't got is in the program itself (docs/texts.md, "Letters that the game never had").
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/letters/Jura-Medium.ttf)
file(READ shared/letters/Jura-Medium.ttf jura HEX)
string(REGEX REPLACE "(..)" "0x\\1," jura "${jura}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/jura_font.cpp" CONTENT "namespace msr { extern const unsigned char kJuraFont[]; const unsigned char kJuraFont[] = {@jura@}; }\n" @ONLY)
add_library(msr_hud STATIC
  src/upgrades/hud/canvas.cpp
  src/upgrades/hud/letters.cpp
  src/upgrades/hud/motion.cpp
  src/upgrades/hud/signs.cpp
  src/upgrades/hud/visor.cpp
  src/upgrades/hud/words.cpp
  src/upgrades/more_letters.cpp
  src/upgrades/sharp_sheet.cpp
  "${CMAKE_BINARY_DIR}/jura_font.cpp")
target_include_directories(msr_hud PUBLIC src PRIVATE extern/re-kit/third_party)

# What the game's own code is built with besides: clang's flag for its float mode, and the PC's sin, pow and the like as
# errors, because they aren't the 3DS's to the last digit.
function(msr_game_code target)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    file(STRINGS shared/game_flags.txt clang_flags REGEX "^clang: ")
    list(TRANSFORM clang_flags REPLACE "^clang: " "${clang}")
    target_compile_options(${target} PRIVATE ${clang_flags})
  endif()
  set(guard "${CMAKE_SOURCE_DIR}/src/crt/no_pc_math.h")
  if(MSVC)
    target_compile_options(${target} PRIVATE "/FI${guard}")
  else()
    target_compile_options(${target} PRIVATE -include "${guard}")
  endif()
endfunction()

# The C library's float functions, for Lua and the game alike (docs/arm-arithmetic.md).
add_library(msr_float_math STATIC src/crt/float_math.cpp)
target_include_directories(msr_float_math PUBLIC src)
msr_game_code(msr_float_math)

# The game's code, decompiled by hand.
add_library(msr_game STATIC
  src/crt/c_string.cpp
  src/crt/random.cpp
  src/game/base/list.cpp
  src/game/base/memory_stream.cpp
  src/game/base/named_values.cpp
  src/game/base/string.cpp
  src/game/base/string_id.cpp
  src/game/behavior/base_condition.cpp
  src/game/behavior/behavior_tree.cpp
  src/game/behavior/behaviors.cpp
  src/game/behavior/boss_behaviors.cpp
  src/game/behavior/composites.cpp
  src/game/behavior/arachnus_behaviors.cpp
  src/game/behavior/autoad_behaviors.cpp
  src/game/behavior/gamma_behaviors.cpp
  src/game/behavior/glowfly_behaviors.cpp
  src/game/behavior/goto_behaviors.cpp
  src/game/behavior/larva_behaviors.cpp
  src/game/behavior/steered_ways.cpp
  src/game/behavior/baby_behaviors.cpp
  src/game/behavior/level_path_behaviors.cpp
  src/game/behavior/path_behaviors.cpp
  src/game/behavior/path_return_behaviors.cpp
  src/game/behavior/swarm_behaviors.cpp
  src/game/behavior/target_conditions.cpp
  src/game/behavior/target_distance_condition.cpp
  src/game/behavior/tsumuri_behaviors.cpp
  src/game/behavior/value_behaviors.cpp
  src/game/behavior/wallfire_behaviors.cpp
  src/game/behavior/omega_behaviors.cpp
  src/game/behavior/zeta_behaviors.cpp
  src/game/behavior/ridley_behaviors.cpp
  src/game/camera/animated_camera.cpp
  src/game/camera/boss_camera.cpp
  src/game/camera/boundary_camera.cpp
  src/game/camera/camera_around.cpp
  src/game/camera/camera_by_action.cpp
  src/game/camera/camera_component.cpp
  src/game/camera/camera_controller.cpp
  src/game/camera/camera_fx.cpp
  src/game/camera/camera_presets.cpp
  src/game/camera/death_camera.cpp
  src/game/camera/diggernaut_camera.cpp
  src/game/camera/queen_camera.cpp
  src/game/camera/dna_camera.cpp
  src/game/camera/melee_camera.cpp
  src/game/camera/metroid_camera.cpp
  src/game/camera/ridley_camera.cpp
  src/game/combat/damage_source.cpp
  src/game/combat/added_speed.cpp
  src/game/combat/gun_effects.cpp
  src/game/combat/gun_sounds.cpp
  src/game/combat/guns.cpp
  src/game/combat/shot_hits.cpp
  src/game/combat/shot_pictures.cpp
  src/game/combat/shots.cpp
  src/game/engine/blackboard.cpp
  src/game/engine/easing.cpp
  src/game/engine/fades.cpp
  src/game/engine/frame.cpp
  src/game/engine/frame_counts.cpp
  src/game/engine/frame_steps.cpp
  src/game/engine/game_clock.cpp
  src/game/engine/game_modes.cpp
  src/game/engine/game_object.cpp
  src/game/engine/game_steps.cpp
  src/game/engine/main_loop.cpp
  src/game/engine/credits_mode.cpp
  src/game/engine/credits_ending.cpp
  src/game/engine/credits_scenes.cpp
  src/game/engine/main_menu_mode.cpp
  src/game/engine/menu_modes.cpp
  src/game/engine/mode_steps.cpp
  src/game/engine/checkpoint.cpp
  src/game/engine/player_end.cpp
  src/game/engine/saving.cpp
  src/game/engine/scenario_request.cpp
  src/game/engine/system_steps.cpp
  src/game/graphics/billboards.cpp
  src/game/graphics/bounds.cpp
  src/game/graphics/beside_view.cpp
  src/game/graphics/camera.cpp
  src/game/graphics/color_mixing.cpp
  src/game/graphics/draw.cpp
  src/game/graphics/draw_state.cpp
  src/game/graphics/drawer.cpp
  src/game/graphics/flat_items.cpp
  src/game/graphics/flat_objects.cpp
  src/game/graphics/flat_pass.cpp
  src/game/graphics/fog.cpp
  src/game/graphics/is_on_screen.cpp
  src/game/graphics/light_in_pass.cpp
  src/game/graphics/lights.cpp
  src/game/graphics/frame_drawing.cpp
  src/game/graphics/frame_settings.cpp
  src/game/graphics/item_drawer.cpp
  src/game/graphics/item_pools.cpp
  src/game/graphics/pixel_settings.cpp
  src/game/graphics/program_choice.cpp
  src/game/graphics/quad_buffers.cpp
  src/game/graphics/scene.cpp
  src/game/graphics/scene_layers.cpp
  src/game/graphics/scene_objects.cpp
  src/game/graphics/scene_steps.cpp
  src/game/graphics/screen_picture.cpp
  src/game/graphics/screen_point.cpp
  src/game/graphics/shader_file.cpp
  src/game/graphics/texture_pool.cpp
  src/game/graphics/texture_units.cpp
  src/game/graphics/vertex_format.cpp
  src/game/graphics/vertex_numbers.cpp
  src/game/input/input_devices.cpp
  src/game/input/button_layout.cpp
  src/game/input/input_queue.cpp
  src/game/input/pad_device.cpp
  src/game/input/pad_reader.cpp
  src/game/input/prompt.cpp
  src/game/input/touch_device.cpp
  src/game/lua/lua_state.cpp
  src/game/lua/script_garbage.cpp
  src/game/math/directions.cpp
  src/game/math/quaternion.cpp
  src/game/math/interpolate.cpp
  src/game/math/angles.cpp
  src/game/math/matrix.cpp
  src/game/math/vector2.cpp
  src/game/math/vector3.cpp
  src/game/menus/display_container.cpp
  src/game/menus/display_object.cpp
  src/game/menus/effects.cpp
  src/game/menus/event_handlers.cpp
  src/game/menus/compositions.cpp
  src/game/menus/focus.cpp
  src/game/menus/menu_calls.cpp
  src/game/menus/binding.cpp
  src/game/menus/hud.cpp
  src/game/menus/ingame_menu.cpp
  src/game/menus/ingame_menu_ending.cpp
  src/game/menus/ingame_menu_parts.cpp
  src/game/menus/ingame_menu_input.cpp
  src/game/menus/ingame_menu_aeion.cpp
  src/game/menus/ingame_menu_ammo.cpp
  src/game/menus/ingame_menu_counters.cpp
  src/game/menus/ingame_menu_tanks.cpp
  src/game/menus/ingame_menu_weapons.cpp
  src/game/menus/metroid_radar.cpp
  src/game/menus/ingame_menu_play.cpp
  src/game/menus/ingame_menu_pause.cpp
  src/game/menus/ingame_menu_question.cpp
  src/game/menus/ingame_menu_ride.cpp
  src/game/menus/ingame_menu_status.cpp
  src/game/menus/ingame_menu_world_map.cpp
  src/game/menus/ingame_menu_legend.cpp
  src/game/menus/ingame_menu_abilities.cpp
  src/game/menus/world_map_areas.cpp
  src/game/menus/menu_buttons.cpp
  src/game/menus/main_menu.cpp
  src/game/menus/main_menu_big_buttons.cpp
  src/game/menus/main_menu_calls.cpp
  src/game/menus/gallery_quarter.cpp
  src/game/menus/main_menu_input.cpp
  src/game/menus/main_menu_new_game.cpp
  src/game/menus/main_menu_game_file.cpp
  src/game/menus/main_menu_copy.cpp
  src/game/menus/main_menu_questions.cpp
  src/game/menus/main_menu_gallery.cpp
  src/game/menus/main_menu_gallery_extras.cpp
  src/game/menus/main_menu_options.cpp
  src/game/menus/main_menu_ways.cpp
  src/game/menus/main_menu_story.cpp
  src/game/menus/main_menu_parts.cpp
  src/game/menus/main_menu_states.cpp
  src/game/menus/main_menu_step.cpp
  src/game/menus/main_menu_file_screen.cpp
  src/game/menus/file_summary.cpp
  src/game/menus/main_menu_files.cpp
  src/game/menus/main_menu_title.cpp
  src/game/menus/message_window.cpp
  src/game/menus/tutorial_window.cpp
  src/game/menus/menu_manager.cpp
  src/game/menus/menu_input.cpp
  src/game/menus/menu_touch.cpp
  src/game/menus/touch_in_play.cpp
  src/game/menus/menu_parts.cpp
  src/game/menus/send_event.cpp
  src/game/menus/placement.cpp
  src/game/menus/stage.cpp
  src/game/menus/sprite.cpp
  src/game/menus/stage_camera.cpp
  src/game/menus/sprite_sheet.cpp
  src/game/menus/touch_shape.cpp
  src/game/menus/symbol_tables.cpp
  src/game/menus/widget_calls.cpp
  src/game/menus/widget_properties.cpp
  src/game/reflection/class.cpp
  src/game/reflection/class_table.cpp
  src/game/reflection/classes.cpp
  src/game/script/arguments.cpp
  src/game/script/blackboard_functions.cpp
  src/game/script/delayed_calls.cpp
  src/game/script/fade_calls.cpp
  src/game/script/game_functions.cpp
  src/game/script/camera_functions.cpp
  src/game/script/credits_functions.cpp
  src/game/script/level_functions.cpp
  src/game/script/music_functions.cpp
  src/game/script/item_functions.cpp
  src/game/script/gui_functions.cpp
  src/game/script/natives.cpp
  src/game/script/natives_blackboards.cpp
  src/game/script/natives_game.cpp
  src/game/script/natives_gui.cpp
  src/game/script/object_type.cpp
  src/game/script/script_host.cpp
  src/game/script/slow_motion_end.cpp
  src/game/script/vector_type.cpp
  src/game/script/widget_functions.cpp
  src/game/script/widget_type.cpp
  src/game/tunables/ability_tunables.cpp
  src/game/tunables/enemy_shield.cpp
  src/game/tunables/enemy_tunables.cpp
  src/game/tunables/metroid_tunables.cpp
  src/game/tunables/samus_tunables.cpp
  src/game/tunables/tunable.cpp
  src/game/tunables/weapon_tunables.cpp
  src/game/tunables/world_tunables.cpp
  src/game/collision/boxes.cpp
  src/game/collision/collider.cpp
  src/game/collision/find_contact.cpp
  src/game/collision/line_tests.cpp
  src/game/collision/mover.cpp
  src/game/collision/polygon_tests.cpp
  src/game/collision/shape.cpp
  src/game/collision/shape_tests.cpp
  src/game/graphics/object_place.cpp
  src/game/world/action_goes_on.cpp
  src/game/world/action_is_not_over.cpp
  src/game/world/action_by_name.cpp
  src/game/world/action_tags.cpp
  src/game/world/animation_component.cpp
  src/game/world/callbacks_component.cpp
  src/game/world/inventory_component.cpp
  src/game/world/reserve_tanks.cpp
  src/game/world/special_energy_component.cpp
  src/game/world/ability.cpp
  src/game/world/ability_component.cpp
  src/game/world/aim_component.cpp
  src/game/world/auto_aim.cpp
  src/game/world/aim_laser.cpp
  src/game/world/gun_component.cpp
  src/game/world/samus_gun_component.cpp
  src/game/world/fire_component.cpp
  src/game/world/actor_actions.cpp
  src/game/world/actor_class.cpp
  src/game/world/actor_class_parts.cpp
  src/game/collision/space.cpp
  src/game/collision/way_tests.cpp
  src/game/world/camera_shapes.cpp
  src/game/world/character_movement.cpp
  src/game/world/collision_component.cpp
  src/game/sound/game_sounds.cpp
  src/game/world/audio_component.cpp
  src/game/world/autoad_ai.cpp
  src/game/world/autrack_ai.cpp
  src/game/world/component.cpp
  src/game/world/continuous_drool.cpp
  src/game/world/entity.cpp
  src/game/world/entity_for_scripts.cpp
  src/game/world/block_walls.cpp
  src/game/world/block_effects.cpp
  src/game/world/blocks.cpp
  src/game/world/entity_lists.cpp
  src/game/world/entity_store.cpp
  src/game/world/cutscene.cpp
  src/game/world/husks.cpp
  src/game/world/kept_blocks.cpp
  src/game/minimap/map_files.cpp
  src/game/minimap/minimap_scenario.cpp
  src/game/minimap/minimap.cpp
  src/game/minimap/minimap_drawing.cpp
  src/game/minimap/minimap_signs.cpp
  src/game/script/minimap_functions.cpp
  src/upgrades/behind_map.cpp
  src/upgrades/hud/new_hud.cpp
  src/upgrades/hud/values.cpp
  src/upgrades/sharp_letters.cpp
  src/upgrades/gift_bags.cpp
  src/upgrades/gift_button.cpp
  src/upgrades/gift_order.cpp
  src/upgrades/gift_page.cpp
  src/upgrades/loudness_page.cpp
  src/upgrades/lower_screen_buttons.cpp
  src/upgrades/map_cursor.cpp
  src/upgrades/map_view.cpp
  src/upgrades/one_view.cpp
  src/upgrades/panel.cpp
  src/upgrades/station_choice.cpp
  src/game/world/input_component.cpp
  src/game/world/level_leaving.cpp
  src/game/world/level_loading.cpp
  src/game/world/level_loading_steps.cpp
  src/game/world/level_music.cpp
  src/game/world/surrounding_sounds.cpp
  src/game/world/level_shapes.cpp
  src/game/world/menu_animation.cpp
  src/game/world/model_component.cpp
  src/game/world/loose_actors.cpp
  src/game/world/movement.cpp
  src/game/world/player_movement.cpp
  src/game/world/diggernaut_ai.cpp
  src/game/world/queen_ai.cpp
  src/game/world/queen_inside.cpp
  src/game/world/queen_mouth.cpp
  src/game/world/ridley_ai.cpp
  src/game/world/ridley_attacks.cpp
  src/game/world/ridley_fire.cpp
  src/game/world/ridley_end.cpp
  src/game/world/ridley_grab.cpp
  src/game/world/ridley_room.cpp
  src/game/world/ridley_storm.cpp
  src/game/world/ridley_tail.cpp
  src/game/world/queen_attacks.cpp
  src/game/world/queen_combos.cpp
  src/game/world/queen_plasma_arc.cpp
  src/game/world/queen_plasma_balls.cpp
  src/game/world/diggernaut_ring.cpp
  src/game/world/diggernaut_wall.cpp
  src/game/world/diggernaut_death.cpp
  src/game/world/diggernaut_drills.cpp
  src/game/world/diggernaut_lasers.cpp
  src/game/world/diggernaut_vortex.cpp
  src/game/world/diggernaut_rock.cpp
  src/game/world/diggernaut_rocks.cpp
  src/game/world/larva_ai.cpp
  src/game/world/baby_ai.cpp
  src/game/world/baby_creation.cpp
  src/game/world/baby_movement.cpp
  src/game/world/laser_show.cpp
  src/game/world/diggernaut_chase.cpp
  src/game/world/faction_component.cpp
  src/game/world/fx_component.cpp
  src/game/world/fx_with_joint.cpp
  src/game/world/fx_fired.cpp
  src/game/world/fx_on_floor.cpp
  src/game/world/power_up_life.cpp
  src/game/world/homing_movement.cpp
  src/game/world/projectile_movement.cpp
  src/game/world/ramulken_ai.cpp
  src/game/world/samus_model.cpp
  src/game/world/samus_grapple.cpp
  src/game/world/samus_swing.cpp
  src/game/world/samus_hanging.cpp
  src/game/world/spider_ball.cpp
  src/game/world/spider_ball_look.cpp
  src/game/world/spider_boost.cpp
  src/game/world/samus_movement.cpp
  src/game/world/ball_inside.cpp
  src/game/world/ball_movement.cpp
  src/game/world/bomb_fan.cpp
  src/game/world/bomb_movement.cpp
  src/game/world/charge_attack.cpp
  src/game/world/chute_leech_ai.cpp
  src/game/world/fleech_swarm.cpp
  src/game/combat/met.cpp
  src/game/world/billboard_component.cpp
  src/game/world/billboard_parts.cpp
  src/game/world/bee_swarm.cpp
  src/game/world/swarm_attack.cpp
  src/game/world/swarm_controller.cpp
  src/game/world/dummy_movement.cpp
  src/game/world/interpolation_component.cpp
  src/game/world/moto_ai.cpp
  src/game/world/rock_icicle.cpp
  src/game/world/fake_physics_movement.cpp
  src/game/world/flying_pieces.cpp
  src/game/world/ship_recharge_component.cpp
  src/game/world/save_station_component.cpp
  src/game/world/recharge_components.cpp
  src/game/world/elevator_component.cpp
  src/game/world/scene_model_animation.cpp
  src/game/world/take_scene.cpp
  src/game/world/teleporter_component.cpp
  src/game/world/hazardous_pool.cpp
  src/game/world/smart_object.cpp
  src/game/world/return_area.cpp
  src/game/world/robot_ai.cpp
  src/game/world/persistence_component.cpp
  src/game/world/start_point.cpp
  src/game/world/trigger_component.cpp
  src/game/world/triggered_action.cpp
  src/game/world/player_change.cpp
  src/game/world/held_player.cpp
  src/game/world/player_info.cpp
  src/game/world/player_in_water.cpp
  src/game/world/sound_there.cpp
  src/game/world/tutorial_component.cpp
  src/game/world/unused_parts.cpp
  src/game/world/usable_component.cpp
  src/game/world/wallfire_ai.cpp
  src/game/world/wallfire_ball.cpp
  src/game/world/wallfire_ball_ai.cpp
  src/game/world/omega_ai.cpp
  src/game/world/omega_attacks.cpp
  src/game/world/omega_plasma.cpp
  src/game/world/omega_pool_light.cpp
  src/game/world/omega_stalactites.cpp
  src/game/world/zeta_ai.cpp
  src/game/world/zeta_attacks.cpp
  src/game/world/zeta_fire.cpp
  src/game/world/zeta_movement.cpp
  src/game/world/blob_thrower_ai.cpp
  src/game/world/blocking_plant_ai.cpp
  src/game/world/tutorial_message.cpp
  src/game/world/area_components.cpp
  src/game/world/level_sounds.cpp
  src/game/world/pickable_component.cpp
  src/game/world/placed_sound.cpp
  src/game/world/players.cpp
  src/game/world/scanning_pulse.cpp
  src/game/world/energy_shield.cpp
  src/game/world/energy_wave.cpp
  src/game/world/phase_drift.cpp
  src/game/world/scenario.cpp
  src/game/world/scenario_entities.cpp
  src/game/world/scenery_file.cpp
  src/game/world/script_component.cpp
  src/game/world/item_life.cpp
  src/game/world/dna_seal.cpp
  src/game/world/door_life.cpp
  src/game/world/dna_movement.cpp
  src/game/world/death_scene.cpp
  src/game/world/dna_taking.cpp
  src/game/world/drop_component.cpp
  src/game/world/flying_drops.cpp
  src/game/world/fly_out.cpp src/game/world/drop_directions.cpp src/game/world/drops_in_play.cpp src/game/world/drop_looks.cpp
  src/game/world/door_shield_life.cpp
  src/game/world/ai_component.cpp
  src/game/world/ai_attack_component.cpp
  src/game/world/damage_component.cpp
  src/game/world/attack.cpp
  src/game/world/attack_component.cpp
  src/game/world/attack_settings.cpp
  src/game/world/attack_turns.cpp
  src/game/world/ai_navigation.cpp
  src/game/world/ai_path_following.cpp
  src/game/world/ai_steering.cpp
  src/game/world/ai_within_path.cpp
  src/game/world/joint_matrix.cpp
  src/game/world/model_joint.cpp
  src/game/world/ai_states.cpp
  src/game/world/enemy_life.cpp
  src/game/world/frozen_component.cpp
  src/game/world/arenas.cpp
  src/game/world/arachnus.cpp
  src/game/world/arachnus_attacks.cpp
  src/game/world/arachnus_ball.cpp
  src/game/world/arachnus_shots.cpp
    src/game/world/shock_wave.cpp
  src/game/world/init_selector_attack.cpp
  src/game/world/gamma_ai.cpp
  src/game/world/gamma_attacks.cpp
  src/game/world/gamma_electric_pulse.cpp
  src/game/world/gamma_lightning.cpp
  src/game/world/gamma_climb.cpp
  src/game/world/gamma_valve.cpp
  src/game/world/gamma_movement.cpp
  src/game/world/glowfly_ai.cpp
  src/game/world/glowfly_parts.cpp
  src/game/world/grab_component.cpp
  src/game/world/grapple_beam.cpp
  src/game/world/grapple_point.cpp
  src/game/world/all_ai.cpp
  src/game/world/frozen_look.cpp
  src/game/world/enemy_movement.cpp
  src/game/world/finish_in_limits_attack.cpp
  src/game/world/gullugg_ai.cpp
  src/game/world/gunzoo.cpp
  src/game/world/halzyn_ai.cpp
  src/game/world/hornoad_ai.cpp
  src/game/world/hornoad_stronger_ai.cpp
  src/game/world/electric_area.cpp
  src/game/world/gravitt_ai.cpp
  src/game/world/trail_attack.cpp
  src/game/world/trail_collision.cpp
  src/game/world/tsumuri_ai.cpp
  src/game/world/tsumuri_trail.cpp
  src/game/world/moheek_ai.cpp
  src/game/world/boss_ai.cpp
  src/game/world/boss_colors.cpp
  src/game/world/boss_checkpoints.cpp
  src/game/world/aerial_ramming.cpp
  src/game/world/alpha_ai.cpp
  src/game/world/alpha_layers.cpp
  src/game/world/alpha_mines.cpp
  src/game/world/electric_mine_movement.cpp
  src/game/world/drivel_ai.cpp
  src/game/world/drivel_stronger.cpp
  src/game/world/gawron_ai.cpp
  src/game/world/hornoad_spit.cpp
  src/game/world/electric_mines.cpp
  src/game/world/nav_mesh.cpp
  src/game/world/nav_search.cpp
  src/game/world/ground_path.cpp
  src/game/world/polygon_path.cpp
  src/game/world/ground_walk.cpp
  src/game/world/action_asked.cpp
  src/game/world/enemy_movement_settings.cpp
  src/game/world/enemy_shield_component.cpp
  src/game/world/life_component.cpp
  src/game/world/player_life.cpp
  src/game/world/spawn_group.cpp
  src/game/world/spawn_point.cpp
  src/game/world/faded_crossing.cpp
  src/game/world/sub_area_file_steps.cpp
  src/game/world/sub_area_files.cpp
  src/game/world/sub_area_parts.cpp
  src/game/world/sub_areas.cpp)
target_include_directories(msr_game PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(msr_game PUBLIC msr_hud msr_lua msr_clock msr_float_math msr_data Threads::Threads)   # each needs the other
msr_game_code(msr_game)

add_library(msr_platform STATIC
  src/platform/audio/sound_output.cpp
  src/platform/fs/folders.cpp
  src/platform/fs/game_code.cpp
  src/platform/fs/sha1.cpp
  src/platform/fs/storages.cpp
  src/platform/fs/whole_file.cpp
  src/platform/gfx/built_shaders.cpp
  src/platform/gfx/draw_rules.cpp
  src/platform/gfx/full_screen.cpp
  src/platform/gfx/game_window.cpp
  src/platform/gfx/graphics_card.cpp
  src/platform/gfx/own_programs.cpp
  src/platform/gfx/built_own_shaders.cpp
  src/platform/gfx/settings_renderer.cpp
  src/platform/gfx/texture_decoder.cpp
  src/platform/input/button_names.cpp
  src/platform/input/controls.cpp
  src/platform/input/pc_input.cpp
  src/platform/settings/settings.cpp
  src/platform/text/csv.cpp
  src/platform/text/strings.cpp)
target_include_directories(msr_platform PUBLIC src)
target_link_libraries(msr_platform PUBLIC msr_audio SDL3::SDL3 PRIVATE rekit_3ds rekit_core)

# The game's own data files, read from memory (docs/packs.md).
add_library(msr_data STATIC
  src/game/data/pack_files.cpp
  src/game/file/devices.cpp
  src/game/file/pack_manager.cpp
  src/game/file/save_keeper.cpp
  src/game/file/save_writer.cpp
  src/game/resource/font_file.cpp
  src/game/resource/graphics_resource.cpp
  src/game/resource/model.cpp
  src/game/resource/model_file.cpp
  src/game/resource/particle_file.cpp
  src/game/resource/resource_manager.cpp
  src/game/graphics/action_clock.cpp
  src/game/graphics/animation.cpp
  src/game/graphics/camera_animation.cpp
  src/game/graphics/light_file.cpp
  src/game/graphics/animation_nodes.cpp
  src/game/graphics/animation_tree.cpp
  src/game/graphics/animation_tree_file.cpp
  src/game/graphics/drawing_start.cpp
  src/game/graphics/held_billboards.cpp
  src/game/graphics/picture_pool.cpp
  src/game/graphics/held_model.cpp
  src/game/graphics/large_items.cpp
  src/game/graphics/material.cpp
  src/game/graphics/mesh_drawing.cpp
  src/game/graphics/model_in_pass.cpp
  src/game/graphics/model_object.cpp
  src/game/graphics/object_mesh.cpp
  src/game/graphics/effect_in_pass.cpp
  src/game/graphics/model_effect_in_pass.cpp
  src/game/graphics/model_cover.cpp
  src/game/graphics/cover_in_pass.cpp
  src/game/graphics/held_effect.cpp
  src/game/graphics/attachment.cpp
  src/game/graphics/electric_ground.cpp
  src/game/graphics/shared_effects.cpp
  src/game/graphics/particle_corners.cpp
  src/game/graphics/particle_rules.cpp
  src/game/graphics/particle_system.cpp
  src/game/graphics/fade_picture.cpp
  src/game/graphics/picture_object.cpp
  src/game/graphics/shader_list.cpp
  src/game/graphics/skeleton.cpp
  src/game/text/button_shapes.cpp
  src/game/text/button_signs.cpp
  src/game/text/font.cpp
  src/game/text/fonts.cpp
  src/game/text/language_of_copy.cpp
  src/game/menus/button_sign.cpp
  src/game/menus/label.cpp
  src/game/menus/label_items.cpp
  src/game/menus/label_properties.cpp
  src/game/menus/line_items.cpp
  src/game/menus/menu_text.cpp
  src/game/graphics/text_item.cpp
  src/game/graphics/text_object.cpp
  src/game/graphics/player_light.cpp
  src/game/graphics/surroundings.cpp
  src/game/graphics/surroundings_drawing.cpp
  src/game/graphics/surroundings_file.cpp
  src/game/graphics/picture_effects.cpp
  src/game/graphics/world_drawer.cpp
  src/game/graphics/world_entries.cpp
  src/game/sound/game_music.cpp
  src/game/sound/music_keeper.cpp
  src/game/sound/music_states.cpp
  src/game/sound/sound_player.cpp
  src/game/sound/stream_player.cpp
  src/game/sound/voice_settings.cpp
  src/game/sound/wave_file.cpp
  src/game/text/label_layout.cpp
  src/game/text/texts.cpp
  src/game/tunables/balance_file.cpp
  src/game/world/actor_classes.cpp
  src/game/world/scenery.cpp
  src/game/world/shared_animations.cpp)
target_include_directories(msr_data PUBLIC src)
target_link_libraries(msr_data PUBLIC msr_game msr_audio)
msr_game_code(msr_data)

add_executable(msr_native src/app/main.cpp src/app/controls_page.cpp src/app/first_start.cpp src/app/made_up_input.cpp src/app/own_texts.cpp src/app/player_texts.cpp src/app/run_game.cpp src/app/script_log.cpp src/app/setup_menu.cpp src/app/told_in_box.cpp)
target_link_libraries(msr_native PRIVATE msr_data msr_platform rekit_sdl_core)
target_include_directories(msr_native PRIVATE extern/re-kit/src/sdl)   # the kit's letters, for the page of the first start

# Test programs, built by the ledger when it needs them (docs/testing.md). When all are known, each gets quiet_crash.cpp,
# and those that play the game itself made_up_clock.cpp, so that no step waits, and, but for the two that see the arrival whole, arrival_is_passed_over.cpp. Those of the first Alpha's fight get alpha_scene_is_passed_over.cpp too, those of the first Gamma's gamma_scene_is_passed_over.cpp, and water_in_play station_scene_is_passed_over.cpp.
function(msr_quiet_crashes)
  get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    get_target_property(apart ${target} EXCLUDE_FROM_ALL)
    if(type STREQUAL "EXECUTABLE" AND apart)
      target_sources(${target} PRIVATE tests/harness/quiet_crash.cpp)
      get_target_property(sources ${target} SOURCES)
      if("src/app/run_game.cpp" IN_LIST sources)
        target_sources(${target} PRIVATE tests/world/made_up_clock.cpp)
        target_compile_definitions(${target} PRIVATE SDL_GetTicksNS=msr_test_ticks SDL_DelayNS=msr_test_delay)
        if(NOT target MATCHES "^(arrival|scene_sounds)_in_play_probe$")
          target_sources(${target} PRIVATE tests/world/arrival_is_passed_over.cpp)
        endif()
      endif()
      if(target MATCHES "^(alpha_(in_play|reacts_in_play|dies|rams|grip|mines_in_play)|map_gives_way)_probe$")
        target_sources(${target} PRIVATE tests/world/alpha_scene_is_passed_over.cpp)
      endif()
      if(target MATCHES "^gamma_(in_play|reacts_in_play|attacks_in_play|lightning_in_play)_probe$")
        target_sources(${target} PRIVATE tests/world/gamma_scene_is_passed_over.cpp)
      endif()
      if(target MATCHES "^(under_)?water_in_play_probe$")
        target_sources(${target} PRIVATE tests/world/station_scene_is_passed_over.cpp)
      endif()
    endif()
  endforeach()
endfunction()
if(UNIX)
  cmake_language(DEFER CALL msr_quiet_crashes)
endif()
add_executable(sha1_test EXCLUDE_FROM_ALL tests/fs/sha1_test.cpp)
target_link_libraries(sha1_test PRIVATE msr_platform)
add_executable(script_log_test EXCLUDE_FROM_ALL tests/app/script_log_test.cpp src/app/script_log.cpp)
target_link_libraries(script_log_test PRIVATE msr_platform)
add_executable(list_test EXCLUDE_FROM_ALL tests/base/list_test.cpp)
target_link_libraries(list_test PRIVATE msr_game)
add_executable(effects_test EXCLUDE_FROM_ALL tests/menus/effects_test.cpp)
target_link_libraries(effects_test PRIVATE msr_data)
add_executable(event_handlers_test EXCLUDE_FROM_ALL tests/menus/event_handlers_test.cpp)
target_link_libraries(event_handlers_test PRIVATE msr_data)
add_executable(saved_boards_test EXCLUDE_FROM_ALL tests/engine/saved_boards_test.cpp)
target_link_libraries(saved_boards_test PRIVATE msr_game)
add_executable(saves_test EXCLUDE_FROM_ALL tests/engine/saves_test.cpp)
target_link_libraries(saves_test PRIVATE msr_data msr_platform)
add_executable(gift_order_test EXCLUDE_FROM_ALL tests/engine/gift_order_test.cpp)
target_link_libraries(gift_order_test PRIVATE msr_data msr_platform)
add_executable(step_pacer_test EXCLUDE_FROM_ALL tests/engine/step_pacer_test.cpp)
target_link_libraries(step_pacer_test PRIVATE msr_clock)
add_executable(loop_order_probe EXCLUDE_FROM_ALL tests/engine/loop_order_probe.cpp)
target_link_libraries(loop_order_probe PRIVATE msr_game)
add_executable(registration_test EXCLUDE_FROM_ALL tests/reflection/registration_test.cpp)
target_link_libraries(registration_test PRIVATE msr_game)
add_executable(registrations_probe EXCLUDE_FROM_ALL tests/reflection/registrations_probe.cpp)
target_link_libraries(registrations_probe PRIVATE msr_game)
add_executable(input_steps_probe EXCLUDE_FROM_ALL tests/input/input_steps_probe.cpp)
target_link_libraries(input_steps_probe PRIVATE msr_game)
add_executable(mixer_test EXCLUDE_FROM_ALL tests/audio/mixer_test.cpp)
target_link_libraries(mixer_test PRIVATE msr_platform)
add_executable(step_sound_test EXCLUDE_FROM_ALL tests/audio/step_sound_test.cpp)
target_link_libraries(step_sound_test PRIVATE msr_audio)
add_executable(heard_in_play_probe EXCLUDE_FROM_ALL tests/audio/heard_in_play_probe.cpp src/app/made_up_input.cpp src/app/run_game.cpp)
target_link_libraries(heard_in_play_probe PRIVATE msr_data msr_platform)
add_executable(samus_heard_in_play_probe EXCLUDE_FROM_ALL tests/audio/samus_heard_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(samus_heard_in_play_probe PRIVATE msr_data msr_platform)
add_executable(under_water_in_play_probe EXCLUDE_FROM_ALL tests/audio/under_water_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(under_water_in_play_probe PRIVATE msr_data msr_platform)
add_executable(sound_output_test EXCLUDE_FROM_ALL tests/audio/sound_output_test.cpp)
target_link_libraries(sound_output_test PRIVATE msr_platform)
add_executable(music_probe EXCLUDE_FROM_ALL tests/audio/music_probe.cpp)
target_link_libraries(music_probe PRIVATE msr_data)
add_executable(level_music_probe EXCLUDE_FROM_ALL tests/audio/music_probe.cpp)
target_link_libraries(level_music_probe PRIVATE msr_game)
target_compile_definitions(level_music_probe PRIVATE MSR_WITH_LEVEL)
add_executable(level_music_in_play_probe EXCLUDE_FROM_ALL tests/audio/level_music_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(level_music_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(level_music_in_play_probe PRIVATE tests/graphics)
add_executable(surroundings_in_play_probe EXCLUDE_FROM_ALL tests/audio/surroundings_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(surroundings_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(surroundings_in_play_probe PRIVATE tests/graphics)
add_executable(scene_sounds_in_play_probe EXCLUDE_FROM_ALL tests/audio/scene_sounds_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(scene_sounds_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(scene_sounds_in_play_probe PRIVATE tests/graphics)
add_executable(music_loop_probe EXCLUDE_FROM_ALL tests/audio/music_loop_probe.cpp)
target_link_libraries(music_loop_probe PRIVATE msr_data msr_platform)
add_executable(sound_player_probe EXCLUDE_FROM_ALL tests/audio/sound_player_probe.cpp)
target_link_libraries(sound_player_probe PRIVATE msr_data)
add_executable(audio_component_probe EXCLUDE_FROM_ALL tests/world/audio_component_probe.cpp)
target_link_libraries(audio_component_probe PRIVATE msr_data)
target_include_directories(audio_component_probe PRIVATE tests/audio)
add_executable(wave_files_probe EXCLUDE_FROM_ALL tests/audio/wave_files_probe.cpp)
target_link_libraries(wave_files_probe PRIVATE msr_data msr_platform)
add_executable(sound_to_wav EXCLUDE_FROM_ALL tests/audio/sound_to_wav.cpp)
target_link_libraries(sound_to_wav PRIVATE msr_data msr_platform)
add_executable(pc_input_test EXCLUDE_FROM_ALL tests/input/pc_input_test.cpp)
target_link_libraries(pc_input_test PRIVATE msr_game msr_platform)
add_executable(controls_page_test EXCLUDE_FROM_ALL tests/app/controls_page_test.cpp src/app/controls_page.cpp src/app/setup_menu.cpp)
target_link_libraries(controls_page_test PRIVATE msr_game msr_platform rekit_sdl_core)
add_executable(new_hud_test EXCLUDE_FROM_ALL tests/menus/new_hud_test.cpp)
target_link_libraries(new_hud_test PRIVATE msr_hud rekit_sdl_core)
add_executable(sharp_sheet_test EXCLUDE_FROM_ALL tests/menus/sharp_sheet_test.cpp)
target_link_libraries(sharp_sheet_test PRIVATE msr_hud)
add_executable(told_in_box_test EXCLUDE_FROM_ALL tests/app/told_in_box_test.cpp src/app/told_in_box.cpp)
target_link_libraries(told_in_box_test PRIVATE SDL3::SDL3)
target_include_directories(told_in_box_test PRIVATE src)
add_executable(first_start_test EXCLUDE_FROM_ALL tests/app/first_start_test.cpp src/app/first_start.cpp)
target_link_libraries(first_start_test PRIVATE msr_game msr_platform rekit_sdl_core)
target_include_directories(first_start_test PRIVATE extern/re-kit/src/sdl)
add_executable(device_requests_probe EXCLUDE_FROM_ALL tests/file/device_requests_probe.cpp)
target_link_libraries(device_requests_probe PRIVATE msr_data)
add_executable(resource_test EXCLUDE_FROM_ALL tests/resource/resource_test.cpp)
target_link_libraries(resource_test PRIVATE msr_data)
add_executable(graphics_resource_test EXCLUDE_FROM_ALL tests/resource/graphics_resource_test.cpp)
target_link_libraries(graphics_resource_test PRIVATE msr_data)
add_executable(particle_steps_probe EXCLUDE_FROM_ALL tests/graphics/particle_steps_probe.cpp)
target_link_libraries(particle_steps_probe PRIVATE msr_data)
add_executable(particle_corners_probe EXCLUDE_FROM_ALL tests/graphics/particle_corners_probe.cpp)
target_link_libraries(particle_corners_probe PRIVATE msr_data)
add_executable(effect_in_pass_probe EXCLUDE_FROM_ALL tests/graphics/effect_in_pass_probe.cpp)
target_link_libraries(effect_in_pass_probe PRIVATE msr_data)
add_executable(model_effect_in_pass_probe EXCLUDE_FROM_ALL tests/graphics/model_effect_in_pass_probe.cpp)
target_link_libraries(model_effect_in_pass_probe PRIVATE msr_data)
add_executable(cover_in_pass_probe EXCLUDE_FROM_ALL tests/graphics/cover_in_pass_probe.cpp)
target_link_libraries(cover_in_pass_probe PRIVATE msr_data)
add_executable(shared_effects_probe EXCLUDE_FROM_ALL tests/graphics/shared_effects_probe.cpp)
target_link_libraries(shared_effects_probe PRIVATE msr_data)
add_executable(particle_files_probe EXCLUDE_FROM_ALL tests/graphics/particle_files_probe.cpp)
target_link_libraries(particle_files_probe PRIVATE msr_data)
add_executable(model_files_probe EXCLUDE_FROM_ALL tests/resource/model_files_probe.cpp)
target_link_libraries(model_files_probe PRIVATE msr_data)
add_executable(model_requests_probe EXCLUDE_FROM_ALL tests/resource/model_requests_probe.cpp)
target_link_libraries(model_requests_probe PRIVATE msr_data)
target_include_directories(model_requests_probe PRIVATE tests/file)
add_executable(animation_trees_probe EXCLUDE_FROM_ALL tests/graphics/animation_trees_probe.cpp)
target_link_libraries(animation_trees_probe PRIVATE msr_data)
target_include_directories(animation_trees_probe PRIVATE tests/file)
add_executable(shared_animations_probe EXCLUDE_FROM_ALL tests/world/shared_animations_probe.cpp)
target_link_libraries(shared_animations_probe PRIVATE msr_data)
target_include_directories(shared_animations_probe PRIVATE tests/file)
add_executable(actor_files_probe EXCLUDE_FROM_ALL tests/world/actor_files_probe.cpp)
target_link_libraries(actor_files_probe PRIVATE msr_data)
target_include_directories(actor_files_probe PRIVATE tests/file)
add_executable(actions_probe EXCLUDE_FROM_ALL tests/world/actions_probe.cpp)
target_link_libraries(actions_probe PRIVATE msr_data)
add_executable(scenery_probe EXCLUDE_FROM_ALL tests/world/scenery_probe.cpp)
target_link_libraries(scenery_probe PRIVATE msr_data)
target_include_directories(scenery_probe PRIVATE tests/file)
add_executable(surroundings_files_probe EXCLUDE_FROM_ALL tests/graphics/surroundings_files_probe.cpp)
target_link_libraries(surroundings_files_probe PRIVATE msr_data)
add_executable(entities_probe EXCLUDE_FROM_ALL tests/world/entities_probe.cpp)
target_link_libraries(entities_probe PRIVATE msr_data)
add_executable(camera_probe EXCLUDE_FROM_ALL tests/world/camera_probe.cpp)
target_link_libraries(camera_probe PRIVATE msr_data)
add_executable(cutscene_takes_probe EXCLUDE_FROM_ALL tests/world/cutscene_takes_probe.cpp)
target_link_libraries(cutscene_takes_probe PRIVATE msr_data)
add_executable(boundary_camera_probe EXCLUDE_FROM_ALL tests/world/boundary_camera_probe.cpp)
target_link_libraries(boundary_camera_probe PRIVATE msr_data)
add_executable(melee_camera_probe EXCLUDE_FROM_ALL tests/world/melee_camera_probe.cpp)
target_link_libraries(melee_camera_probe PRIVATE msr_data)
add_executable(ridley_camera_probe EXCLUDE_FROM_ALL tests/world/ridley_camera_probe.cpp)
target_link_libraries(ridley_camera_probe PRIVATE msr_data)
add_executable(stun_camera_probe EXCLUDE_FROM_ALL tests/world/stun_camera_probe.cpp)
target_link_libraries(stun_camera_probe PRIVATE msr_game)
add_executable(queen_camera_probe EXCLUDE_FROM_ALL tests/world/queen_camera_probe.cpp)
target_link_libraries(queen_camera_probe PRIVATE msr_game)
add_executable(dna_probe EXCLUDE_FROM_ALL tests/world/dna_probe.cpp)
target_link_libraries(dna_probe PRIVATE msr_data)
add_executable(dna_taking_probe EXCLUDE_FROM_ALL tests/world/dna_taking_probe.cpp)
target_link_libraries(dna_taking_probe PRIVATE msr_game)
add_executable(boss_camera_probe EXCLUDE_FROM_ALL tests/world/boss_camera_probe.cpp)
target_link_libraries(boss_camera_probe PRIVATE msr_data)
add_executable(metroid_camera_probe EXCLUDE_FROM_ALL tests/world/metroid_camera_probe.cpp)
target_link_libraries(metroid_camera_probe PRIVATE msr_data)
add_executable(model_component_probe EXCLUDE_FROM_ALL tests/world/model_component_probe.cpp)
target_link_libraries(model_component_probe PRIVATE msr_data)
target_include_directories(model_component_probe PRIVATE tests/file)
add_executable(movements_probe EXCLUDE_FROM_ALL tests/world/movements_probe.cpp)
target_link_libraries(movements_probe PRIVATE msr_data)
add_executable(input_part_probe EXCLUDE_FROM_ALL tests/world/input_part_probe.cpp)
target_link_libraries(input_part_probe PRIVATE msr_data)
add_executable(sub_areas_probe EXCLUDE_FROM_ALL tests/world/sub_areas_probe.cpp)
target_link_libraries(sub_areas_probe PRIVATE msr_game)
add_executable(sub_area_files_probe EXCLUDE_FROM_ALL tests/world/sub_area_files_probe.cpp)
target_link_libraries(sub_area_files_probe PRIVATE msr_game)
target_include_directories(sub_area_files_probe PRIVATE tests/file)
add_executable(blocks_probe EXCLUDE_FROM_ALL tests/world/blocks_probe.cpp)
target_link_libraries(blocks_probe PRIVATE msr_game)
add_executable(sub_area_parts_probe EXCLUDE_FROM_ALL tests/world/sub_area_parts_probe.cpp)
target_link_libraries(sub_area_parts_probe PRIVATE msr_game)
add_executable(level_in_play_probe EXCLUDE_FROM_ALL tests/world/level_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(level_in_play_probe PRIVATE msr_data msr_platform)
add_executable(samus_in_play_probe EXCLUDE_FROM_ALL tests/world/samus_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(samus_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(samus_in_play_probe PRIVATE tests/graphics)
add_executable(ai_probe EXCLUDE_FROM_ALL tests/world/ai_probe.cpp)
target_link_libraries(ai_probe PRIVATE msr_game)
add_executable(autoad_probe EXCLUDE_FROM_ALL tests/world/autoad_probe.cpp)
target_link_libraries(autoad_probe PRIVATE msr_game)
add_executable(enemy_movement_probe EXCLUDE_FROM_ALL tests/world/enemy_movement_probe.cpp)
target_link_libraries(enemy_movement_probe PRIVATE msr_game)
add_executable(spawns_probe EXCLUDE_FROM_ALL tests/world/spawns_probe.cpp)
target_link_libraries(spawns_probe PRIVATE msr_game)
add_executable(arenas_probe EXCLUDE_FROM_ALL tests/world/arenas_probe.cpp)
target_link_libraries(arenas_probe PRIVATE msr_game)
add_executable(metroid_radar_probe EXCLUDE_FROM_ALL tests/world/metroid_radar_probe.cpp)
target_link_libraries(metroid_radar_probe PRIVATE msr_game)
add_executable(samus_dies_probe EXCLUDE_FROM_ALL tests/world/samus_dies_probe.cpp src/app/run_game.cpp)
target_link_libraries(samus_dies_probe PRIVATE msr_data msr_platform)
target_include_directories(samus_dies_probe PRIVATE tests/graphics)
add_executable(pause_in_play_probe EXCLUDE_FROM_ALL tests/world/pause_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(pause_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(pause_in_play_probe PRIVATE tests/graphics)
add_executable(map_pins_in_play_probe EXCLUDE_FROM_ALL tests/world/map_pins_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(map_pins_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(map_pins_in_play_probe PRIVATE tests/graphics)
add_executable(lower_screen_in_play_probe EXCLUDE_FROM_ALL tests/world/lower_screen_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(lower_screen_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(lower_screen_in_play_probe PRIVATE tests/graphics)
add_executable(ball_in_play_probe EXCLUDE_FROM_ALL tests/world/ball_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ball_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ball_in_play_probe PRIVATE tests/graphics)
add_executable(items_in_play_probe EXCLUDE_FROM_ALL tests/world/items_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(items_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(items_in_play_probe PRIVATE tests/graphics)
add_executable(language_in_play_probe EXCLUDE_FROM_ALL tests/world/language_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(language_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(language_in_play_probe PRIVATE tests/graphics)
add_executable(sharp_letters_in_play_probe EXCLUDE_FROM_ALL tests/world/sharp_letters_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(sharp_letters_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(sharp_letters_in_play_probe PRIVATE tests/graphics)
add_executable(player_texts_in_play_probe EXCLUDE_FROM_ALL tests/world/player_texts_in_play_probe.cpp src/app/own_texts.cpp src/app/player_texts.cpp src/app/run_game.cpp)
target_link_libraries(player_texts_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(player_texts_in_play_probe PRIVATE tests/graphics)
add_executable(help_texts_in_play_probe EXCLUDE_FROM_ALL tests/world/help_texts_in_play_probe.cpp src/app/own_texts.cpp src/app/player_texts.cpp src/app/run_game.cpp)
target_link_libraries(help_texts_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(help_texts_in_play_probe PRIVATE tests/graphics)
add_executable(seal_in_play_probe EXCLUDE_FROM_ALL tests/world/seal_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(seal_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(seal_in_play_probe PRIVATE tests/graphics)
add_executable(elevator_in_play_probe EXCLUDE_FROM_ALL tests/world/elevator_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(elevator_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(elevator_in_play_probe PRIVATE tests/graphics)
add_executable(teleporter_in_play_probe EXCLUDE_FROM_ALL tests/world/teleporter_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(teleporter_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(teleporter_in_play_probe PRIVATE tests/graphics)
add_executable(cutscenes_in_play_probe EXCLUDE_FROM_ALL tests/world/cutscenes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(cutscenes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(cutscenes_in_play_probe PRIVATE tests/graphics)
add_executable(scene_ends_in_play_probe EXCLUDE_FROM_ALL tests/world/scene_ends_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(scene_ends_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(scene_ends_in_play_probe PRIVATE tests/graphics)
add_executable(simple_scenes_in_play_probe EXCLUDE_FROM_ALL tests/world/simple_scenes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(simple_scenes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(simple_scenes_in_play_probe PRIVATE tests/graphics)
add_executable(creature_scenes_in_play_probe EXCLUDE_FROM_ALL tests/world/creature_scenes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(creature_scenes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(creature_scenes_in_play_probe PRIVATE tests/graphics)
add_executable(area_scenes_in_play_probe EXCLUDE_FROM_ALL tests/world/area_scenes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(area_scenes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(area_scenes_in_play_probe PRIVATE tests/graphics)
add_executable(arrival_in_play_probe EXCLUDE_FROM_ALL tests/world/arrival_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(arrival_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(arrival_in_play_probe PRIVATE tests/graphics)
add_executable(armor_shocks_in_play_probe EXCLUDE_FROM_ALL tests/world/armor_shocks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(armor_shocks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(armor_shocks_in_play_probe PRIVATE tests/graphics)
add_executable(electric_blow_in_play_probe EXCLUDE_FROM_ALL tests/world/electric_blow_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(electric_blow_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(electric_blow_in_play_probe PRIVATE tests/graphics)
add_executable(spin_attack_in_play_probe EXCLUDE_FROM_ALL tests/world/spin_attack_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(spin_attack_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(spin_attack_in_play_probe PRIVATE tests/graphics)
add_executable(pushes_down_in_play_probe EXCLUDE_FROM_ALL tests/world/pushes_down_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(pushes_down_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(pushes_down_in_play_probe PRIVATE tests/graphics)
add_executable(gap_in_play_probe EXCLUDE_FROM_ALL tests/world/gap_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gap_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gap_in_play_probe PRIVATE tests/graphics)
add_executable(grapple_in_play_probe EXCLUDE_FROM_ALL tests/world/grapple_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(grapple_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(grapple_in_play_probe PRIVATE tests/graphics)
add_executable(grapple_hang_in_play_probe EXCLUDE_FROM_ALL tests/world/grapple_hang_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(grapple_hang_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(grapple_hang_in_play_probe PRIVATE tests/graphics)
add_executable(grapple_swing_in_play_probe EXCLUDE_FROM_ALL tests/world/grapple_swing_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(grapple_swing_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(grapple_swing_in_play_probe PRIVATE tests/graphics)
add_executable(grapple_moves_in_play_probe EXCLUDE_FROM_ALL tests/world/grapple_moves_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(grapple_moves_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(grapple_moves_in_play_probe PRIVATE tests/graphics)
add_executable(parabites_in_play_probe EXCLUDE_FROM_ALL tests/world/parabites_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(parabites_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(parabites_in_play_probe PRIVATE tests/graphics)
add_executable(fleech_swarm_in_play_probe EXCLUDE_FROM_ALL tests/world/fleech_swarm_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(fleech_swarm_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(fleech_swarm_in_play_probe PRIVATE tests/graphics)
add_executable(lightning_armor_in_play_probe EXCLUDE_FROM_ALL tests/world/lightning_armor_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(lightning_armor_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(lightning_armor_in_play_probe PRIVATE tests/graphics)
add_executable(blob_thrower_in_play_probe EXCLUDE_FROM_ALL tests/world/blob_thrower_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(blob_thrower_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(blob_thrower_in_play_probe PRIVATE tests/graphics)
add_executable(blocking_plant_in_play_probe EXCLUDE_FROM_ALL tests/world/blocking_plant_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(blocking_plant_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(blocking_plant_in_play_probe PRIVATE tests/graphics)
add_executable(wallfire_balls_in_play_probe EXCLUDE_FROM_ALL tests/world/wallfire_balls_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(wallfire_balls_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(wallfire_balls_in_play_probe PRIVATE tests/graphics)
add_executable(wallfires_in_play_probe EXCLUDE_FROM_ALL tests/world/wallfires_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(wallfires_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(wallfires_in_play_probe PRIVATE tests/graphics)
add_executable(varia_suit_in_play_probe EXCLUDE_FROM_ALL tests/world/varia_suit_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(varia_suit_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(varia_suit_in_play_probe PRIVATE tests/graphics)
add_executable(gravity_suit_in_play_probe EXCLUDE_FROM_ALL tests/world/gravity_suit_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gravity_suit_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gravity_suit_in_play_probe PRIVATE tests/graphics)
add_executable(hornoad_in_play_probe EXCLUDE_FROM_ALL tests/world/hornoad_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(hornoad_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(hornoad_in_play_probe PRIVATE tests/graphics)
add_executable(plants_in_play_probe EXCLUDE_FROM_ALL tests/world/plants_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(plants_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(plants_in_play_probe PRIVATE tests/graphics)
add_executable(drivel_in_play_probe EXCLUDE_FROM_ALL tests/world/drivel_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(drivel_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(drivel_in_play_probe PRIVATE tests/graphics)
add_executable(drivel_stronger_in_play_probe EXCLUDE_FROM_ALL tests/world/drivel_stronger_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(drivel_stronger_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(drivel_stronger_in_play_probe PRIVATE tests/graphics)
add_executable(gunzoo_in_play_probe EXCLUDE_FROM_ALL tests/world/gunzoo_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gunzoo_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gunzoo_in_play_probe PRIVATE tests/graphics)
add_executable(autoad_in_play_probe EXCLUDE_FROM_ALL tests/world/autoad_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(autoad_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(autoad_in_play_probe PRIVATE tests/graphics)
add_executable(zeta_in_play_probe EXCLUDE_FROM_ALL tests/world/zeta_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(zeta_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(zeta_in_play_probe PRIVATE tests/graphics)
add_executable(omega_in_play_probe EXCLUDE_FROM_ALL tests/world/omega_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(omega_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(omega_in_play_probe PRIVATE tests/graphics)
add_executable(omega_attacks_in_play_probe EXCLUDE_FROM_ALL tests/world/omega_attacks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(omega_attacks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(omega_attacks_in_play_probe PRIVATE tests/graphics)
add_executable(omega_plasma_in_play_probe EXCLUDE_FROM_ALL tests/world/omega_plasma_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(omega_plasma_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(omega_plasma_in_play_probe PRIVATE tests/graphics)
add_executable(omega_stalactites_in_play_probe EXCLUDE_FROM_ALL tests/world/omega_stalactites_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(omega_stalactites_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(omega_stalactites_in_play_probe PRIVATE tests/graphics)
add_executable(omega_fight_in_play_probe EXCLUDE_FROM_ALL tests/world/omega_fight_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(omega_fight_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(omega_fight_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_ring_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_ring_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_ring_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_ring_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_head_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_head_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_head_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_head_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_death_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_death_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_death_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_death_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_drills_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_drills_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_drills_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_drills_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_lasers_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_lasers_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_lasers_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_lasers_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_vortex_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_vortex_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_vortex_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_vortex_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_rocks_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_rocks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_rocks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_rocks_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_by_keys_probe EXCLUDE_FROM_ALL tests/world/diggernaut_by_keys_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_by_keys_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_by_keys_probe PRIVATE tests/graphics)
add_executable(zeta_climbs_in_play_probe EXCLUDE_FROM_ALL tests/world/zeta_climbs_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(zeta_climbs_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(zeta_climbs_in_play_probe PRIVATE tests/graphics)
add_executable(zeta_attacks_in_play_probe EXCLUDE_FROM_ALL tests/world/zeta_attacks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(zeta_attacks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(zeta_attacks_in_play_probe PRIVATE tests/graphics)
add_executable(zeta_fire_in_play_probe EXCLUDE_FROM_ALL tests/world/zeta_fire_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(zeta_fire_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(zeta_fire_in_play_probe PRIVATE tests/graphics)
add_executable(leaving_levels_in_play_probe EXCLUDE_FROM_ALL tests/world/leaving_levels_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(leaving_levels_in_play_probe PRIVATE msr_data msr_platform)
add_executable(gawron_in_play_probe EXCLUDE_FROM_ALL tests/world/gawron_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gawron_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gawron_in_play_probe PRIVATE tests/graphics)
add_executable(gravitt_in_play_probe EXCLUDE_FROM_ALL tests/world/gravitt_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gravitt_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gravitt_in_play_probe PRIVATE tests/graphics)
add_executable(ramulken_in_play_probe EXCLUDE_FROM_ALL tests/world/ramulken_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ramulken_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ramulken_in_play_probe PRIVATE tests/graphics)
add_executable(halzyn_in_play_probe EXCLUDE_FROM_ALL tests/world/halzyn_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(halzyn_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(halzyn_in_play_probe PRIVATE tests/graphics)
add_executable(bees_in_play_probe EXCLUDE_FROM_ALL tests/world/bees_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(bees_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(bees_in_play_probe PRIVATE tests/graphics)
add_executable(moto_in_play_probe EXCLUDE_FROM_ALL tests/world/moto_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(moto_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(moto_in_play_probe PRIVATE tests/graphics)
add_executable(chute_leech_in_play_probe EXCLUDE_FROM_ALL tests/world/chute_leech_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(chute_leech_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(chute_leech_in_play_probe PRIVATE tests/graphics)
add_executable(tsumuri_in_play_probe EXCLUDE_FROM_ALL tests/world/tsumuri_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(tsumuri_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(tsumuri_in_play_probe PRIVATE tests/graphics)
add_executable(acid_tsumuri_in_play_probe EXCLUDE_FROM_ALL tests/world/acid_tsumuri_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(acid_tsumuri_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(acid_tsumuri_in_play_probe PRIVATE tests/graphics)
add_executable(glowfly_probe EXCLUDE_FROM_ALL tests/world/glowfly_probe.cpp)
target_link_libraries(glowfly_probe PRIVATE msr_game)
add_executable(glowfly_in_play_probe EXCLUDE_FROM_ALL tests/world/glowfly_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(glowfly_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(glowfly_in_play_probe PRIVATE tests/graphics)
add_executable(spider_ball_in_play_probe EXCLUDE_FROM_ALL tests/world/spider_ball_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(spider_ball_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(spider_ball_in_play_probe PRIVATE tests/graphics)
add_executable(spider_boost_in_play_probe EXCLUDE_FROM_ALL tests/world/spider_boost_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(spider_boost_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(spider_boost_in_play_probe PRIVATE tests/graphics)
add_executable(moheek_electric_in_play_probe EXCLUDE_FROM_ALL tests/world/moheek_electric_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(moheek_electric_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(moheek_electric_in_play_probe PRIVATE tests/graphics)
add_executable(moheek_in_play_probe EXCLUDE_FROM_ALL tests/world/moheek_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(moheek_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(moheek_in_play_probe PRIVATE tests/graphics)
add_executable(alpha_in_play_probe EXCLUDE_FROM_ALL tests/world/alpha_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_in_play_probe PRIVATE tests/graphics)
add_executable(map_gives_way_probe EXCLUDE_FROM_ALL tests/world/map_gives_way_probe.cpp src/app/run_game.cpp)
target_link_libraries(map_gives_way_probe PRIVATE msr_data msr_platform)
target_include_directories(map_gives_way_probe PRIVATE tests/graphics)
add_executable(alpha_rams_probe EXCLUDE_FROM_ALL tests/world/alpha_rams_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_rams_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_rams_probe PRIVATE tests/graphics)
add_executable(alpha_lightning_in_play_probe EXCLUDE_FROM_ALL tests/world/alpha_lightning_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_lightning_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_lightning_in_play_probe PRIVATE tests/graphics)
add_executable(dark_crossing_in_play_probe EXCLUDE_FROM_ALL tests/world/dark_crossing_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(dark_crossing_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(dark_crossing_in_play_probe PRIVATE tests/graphics)
add_executable(alpha_reacts_in_play_probe EXCLUDE_FROM_ALL tests/world/alpha_reacts_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_reacts_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_reacts_in_play_probe PRIVATE tests/graphics)
add_executable(gamma_grip_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_grip_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_grip_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_grip_in_play_probe PRIVATE tests/graphics)
add_executable(gamma_reacts_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_reacts_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_reacts_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_reacts_in_play_probe PRIVATE tests/graphics)
add_executable(gamma_lairs_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_lairs_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_lairs_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_lairs_in_play_probe PRIVATE tests/graphics)
add_executable(beam_burst_in_play_probe EXCLUDE_FROM_ALL tests/world/beam_burst_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(beam_burst_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(beam_burst_in_play_probe PRIVATE tests/graphics)
add_executable(missiles_heard_in_play_probe EXCLUDE_FROM_ALL tests/world/missiles_heard_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(missiles_heard_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(missiles_heard_in_play_probe PRIVATE tests/graphics)
add_executable(phase_drift_in_play_probe EXCLUDE_FROM_ALL tests/world/phase_drift_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(phase_drift_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(phase_drift_in_play_probe PRIVATE tests/graphics)
add_executable(pulse_over_rooms_in_play_probe EXCLUDE_FROM_ALL tests/world/pulse_over_rooms_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(pulse_over_rooms_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(pulse_over_rooms_in_play_probe PRIVATE tests/graphics)
add_executable(pulse_and_pause_in_play_probe EXCLUDE_FROM_ALL tests/world/pulse_and_pause_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(pulse_and_pause_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(pulse_and_pause_in_play_probe PRIVATE tests/graphics)
add_executable(beam_items_in_play_probe EXCLUDE_FROM_ALL tests/world/beam_items_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(beam_items_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(beam_items_in_play_probe PRIVATE tests/graphics)
add_executable(area_items_in_play_probe EXCLUDE_FROM_ALL tests/world/area_items_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(area_items_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(area_items_in_play_probe PRIVATE tests/graphics)
add_executable(ability_statues_in_play_probe EXCLUDE_FROM_ALL tests/world/ability_statues_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ability_statues_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ability_statues_in_play_probe PRIVATE tests/graphics)
add_executable(digger_seen_in_play_probe EXCLUDE_FROM_ALL tests/world/digger_seen_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(digger_seen_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(digger_seen_in_play_probe PRIVATE tests/graphics)
add_executable(orb_scene_in_play_probe EXCLUDE_FROM_ALL tests/world/orb_scene_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(orb_scene_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(orb_scene_in_play_probe PRIVATE tests/graphics)
add_executable(stronger_in_play_probe EXCLUDE_FROM_ALL tests/world/stronger_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(stronger_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(stronger_in_play_probe PRIVATE tests/graphics)
add_executable(diggernaut_chase_in_play_probe EXCLUDE_FROM_ALL tests/world/diggernaut_chase_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(diggernaut_chase_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(diggernaut_chase_in_play_probe PRIVATE tests/graphics)
add_executable(held_player_probe EXCLUDE_FROM_ALL tests/world/held_player_probe.cpp)
target_link_libraries(held_player_probe PRIVATE msr_data)
add_executable(hit_seen_in_play_probe EXCLUDE_FROM_ALL tests/world/hit_seen_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(hit_seen_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(hit_seen_in_play_probe PRIVATE tests/graphics)
add_executable(drained_in_play_probe EXCLUDE_FROM_ALL tests/world/drained_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(drained_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(drained_in_play_probe PRIVATE tests/graphics)
add_executable(babies_probe EXCLUDE_FROM_ALL tests/world/babies_probe.cpp)
target_link_libraries(babies_probe PRIVATE msr_game)
add_executable(larva_ai_probe EXCLUDE_FROM_ALL tests/world/larva_ai_probe.cpp)
target_link_libraries(larva_ai_probe PRIVATE msr_game)
add_executable(ridley_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_in_play_probe PRIVATE tests/graphics)
add_executable(ridley_fire_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_fire_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_fire_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_fire_in_play_probe PRIVATE tests/graphics)
add_executable(ridley_tail_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_tail_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_tail_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_tail_in_play_probe PRIVATE tests/graphics)
add_executable(ridley_grab_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_grab_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_grab_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_grab_in_play_probe PRIVATE tests/graphics)
add_executable(ridley_beaten_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_beaten_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_beaten_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_beaten_in_play_probe PRIVATE tests/graphics)
add_executable(ridley_strikes_in_play_probe EXCLUDE_FROM_ALL tests/world/ridley_strikes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ridley_strikes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ridley_strikes_in_play_probe PRIVATE tests/graphics)
add_executable(queen_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_in_play_probe PRIVATE tests/graphics)
add_executable(queen_strikes_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_strikes_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_strikes_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_strikes_in_play_probe PRIVATE tests/graphics)
add_executable(queen_boost_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_boost_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_boost_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_boost_in_play_probe PRIVATE tests/graphics)
add_executable(queen_arcs_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_arcs_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_arcs_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_arcs_in_play_probe PRIVATE tests/graphics)
add_executable(queen_balls_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_balls_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_balls_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_balls_in_play_probe PRIVATE tests/graphics)
add_executable(baby_in_play_probe EXCLUDE_FROM_ALL tests/world/baby_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(baby_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(baby_in_play_probe PRIVATE tests/graphics)
add_executable(queen_mouth_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_mouth_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_mouth_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_mouth_in_play_probe PRIVATE tests/graphics)
add_executable(baby_eats_in_play_probe EXCLUDE_FROM_ALL tests/world/baby_eats_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(baby_eats_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(baby_eats_in_play_probe PRIVATE tests/graphics)
add_executable(baby_waits_in_play_probe EXCLUDE_FROM_ALL tests/world/baby_waits_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(baby_waits_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(baby_waits_in_play_probe PRIVATE tests/graphics)
add_executable(queen_inside_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_inside_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_inside_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_inside_in_play_probe PRIVATE tests/graphics)
add_executable(queen_beaten_in_play_probe EXCLUDE_FROM_ALL tests/world/queen_beaten_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(queen_beaten_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(queen_beaten_in_play_probe PRIVATE tests/graphics)
add_executable(credits_in_play_probe EXCLUDE_FROM_ALL tests/world/credits_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(credits_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(credits_in_play_probe PRIVATE tests/graphics)
add_executable(ending_in_play_probe EXCLUDE_FROM_ALL tests/world/ending_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ending_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ending_in_play_probe PRIVATE tests/graphics)
add_executable(ways_to_play_in_play_probe EXCLUDE_FROM_ALL tests/world/ways_to_play_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(ways_to_play_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(ways_to_play_in_play_probe PRIVATE tests/graphics)
add_executable(gift_bags_in_play_probe EXCLUDE_FROM_ALL tests/world/gift_bags_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gift_bags_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gift_bags_in_play_probe PRIVATE tests/graphics)
add_executable(gift_page_in_play_probe EXCLUDE_FROM_ALL tests/world/gift_page_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gift_page_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gift_page_in_play_probe PRIVATE tests/graphics)
add_executable(gifts_of_a_game_in_play_probe EXCLUDE_FROM_ALL tests/world/gifts_of_a_game_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gifts_of_a_game_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gifts_of_a_game_in_play_probe PRIVATE tests/graphics)
add_executable(reserve_tanks_in_play_probe EXCLUDE_FROM_ALL tests/world/reserve_tanks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(reserve_tanks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(reserve_tanks_in_play_probe PRIVATE tests/graphics)
add_executable(file_options_in_play_probe EXCLUDE_FROM_ALL tests/world/file_options_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(file_options_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(file_options_in_play_probe PRIVATE tests/graphics)
add_executable(arrival_tune_in_play_probe EXCLUDE_FROM_ALL tests/world/arrival_tune_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(arrival_tune_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(arrival_tune_in_play_probe PRIVATE tests/graphics)
add_executable(gallery_in_play_probe EXCLUDE_FROM_ALL tests/world/gallery_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gallery_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gallery_in_play_probe PRIVATE tests/graphics)
add_executable(gallery_extras_in_play_probe EXCLUDE_FROM_ALL tests/world/gallery_extras_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gallery_extras_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gallery_extras_in_play_probe PRIVATE tests/graphics)
add_executable(storm_in_play_probe EXCLUDE_FROM_ALL tests/world/storm_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(storm_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(storm_in_play_probe PRIVATE tests/graphics)
add_executable(larvae_in_play_probe EXCLUDE_FROM_ALL tests/world/larvae_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(larvae_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(larvae_in_play_probe PRIVATE tests/graphics)
add_executable(metroid_radar_in_play_probe EXCLUDE_FROM_ALL tests/world/metroid_radar_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(metroid_radar_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(metroid_radar_in_play_probe PRIVATE tests/graphics)
add_executable(husk_in_play_probe EXCLUDE_FROM_ALL tests/world/husk_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(husk_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(husk_in_play_probe PRIVATE tests/graphics)
add_executable(panels_lock_in_play_probe EXCLUDE_FROM_ALL tests/world/panels_lock_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(panels_lock_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(panels_lock_in_play_probe PRIVATE tests/graphics)
add_executable(gammas_flee_in_play_probe EXCLUDE_FROM_ALL tests/world/gammas_flee_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gammas_flee_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gammas_flee_in_play_probe PRIVATE tests/graphics)
add_executable(metroid_finder_in_play_probe EXCLUDE_FROM_ALL tests/world/metroid_finder_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(metroid_finder_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(metroid_finder_in_play_probe PRIVATE tests/graphics)
add_executable(autrack_in_play_probe EXCLUDE_FROM_ALL tests/world/autrack_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(autrack_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(autrack_in_play_probe PRIVATE tests/graphics)
add_executable(camera_around_in_play_probe EXCLUDE_FROM_ALL tests/world/camera_around_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(camera_around_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(camera_around_in_play_probe PRIVATE tests/graphics)
add_executable(alpha_grip_probe EXCLUDE_FROM_ALL tests/world/alpha_grip_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_grip_probe PRIVATE msr_data msr_platform)
add_executable(alpha_mines_in_play_probe EXCLUDE_FROM_ALL tests/world/alpha_mines_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_mines_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_grip_probe PRIVATE tests/graphics)
target_include_directories(alpha_mines_in_play_probe PRIVATE tests/graphics)
add_executable(alpha_dies_probe EXCLUDE_FROM_ALL tests/world/alpha_dies_probe.cpp src/app/run_game.cpp)
target_link_libraries(alpha_dies_probe PRIVATE msr_data msr_platform)
target_include_directories(alpha_dies_probe PRIVATE tests/graphics)
add_executable(gamma_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_in_play_probe PRIVATE tests/graphics)
add_executable(wide_view_probe EXCLUDE_FROM_ALL tests/world/wide_view_probe.cpp src/app/run_game.cpp)
target_link_libraries(wide_view_probe PRIVATE msr_data msr_platform)
target_include_directories(wide_view_probe PRIVATE tests/graphics)
add_executable(layers_in_play_probe EXCLUDE_FROM_ALL tests/world/layers_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(layers_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(layers_in_play_probe PRIVATE tests/graphics)
add_executable(gamma_attacks_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_attacks_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_attacks_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_attacks_in_play_probe PRIVATE tests/graphics)
add_executable(gamma_lightning_in_play_probe EXCLUDE_FROM_ALL tests/world/gamma_lightning_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(gamma_lightning_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(gamma_lightning_in_play_probe PRIVATE tests/graphics)
add_executable(arachnus_in_play_probe EXCLUDE_FROM_ALL tests/world/arachnus_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(arachnus_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(arachnus_in_play_probe PRIVATE tests/graphics)
add_executable(drops_in_play_probe EXCLUDE_FROM_ALL tests/world/drops_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(drops_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(drops_in_play_probe PRIVATE tests/graphics)
add_executable(melee_in_play_probe EXCLUDE_FROM_ALL tests/world/melee_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(melee_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(melee_in_play_probe PRIVATE tests/graphics)
add_executable(near_aim_in_play_probe EXCLUDE_FROM_ALL tests/world/near_aim_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(near_aim_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(near_aim_in_play_probe PRIVATE tests/graphics)
add_executable(water_in_play_probe EXCLUDE_FROM_ALL tests/world/water_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(water_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(water_in_play_probe PRIVATE tests/graphics)
add_executable(sounds_in_play_probe EXCLUDE_FROM_ALL tests/world/sounds_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(sounds_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(sounds_in_play_probe PRIVATE tests/graphics)
add_executable(scripts_in_play_probe EXCLUDE_FROM_ALL tests/world/scripts_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(scripts_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(scripts_in_play_probe PRIVATE tests/graphics)
add_executable(new_game_in_play_probe EXCLUDE_FROM_ALL tests/world/new_game_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(new_game_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(new_game_in_play_probe PRIVATE tests/graphics)
add_executable(first_level_probe EXCLUDE_FROM_ALL tests/world/first_level_probe.cpp src/app/run_game.cpp)
target_link_libraries(first_level_probe PRIVATE msr_data msr_platform)
target_include_directories(first_level_probe PRIVATE tests/graphics)
add_executable(files_at_title_probe EXCLUDE_FROM_ALL tests/menus/files_at_title_probe.cpp src/app/run_game.cpp)
target_link_libraries(files_at_title_probe PRIVATE msr_data msr_platform)
target_include_directories(files_at_title_probe PRIVATE tests/graphics)
add_executable(door_shields_in_play_probe EXCLUDE_FROM_ALL tests/world/door_shields_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(door_shields_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(door_shields_in_play_probe PRIVATE tests/graphics)
add_executable(super_missiles_in_play_probe EXCLUDE_FROM_ALL tests/world/super_missiles_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(super_missiles_in_play_probe PRIVATE msr_data msr_platform)
add_executable(beams_in_play_probe EXCLUDE_FROM_ALL tests/world/beams_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(beams_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(beams_in_play_probe PRIVATE tests/graphics)
add_executable(frozen_in_play_probe EXCLUDE_FROM_ALL tests/world/frozen_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(frozen_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(frozen_in_play_probe PRIVATE tests/graphics)
add_executable(spawns_in_play_probe EXCLUDE_FROM_ALL tests/world/spawns_in_play_probe.cpp src/app/run_game.cpp)
target_link_libraries(spawns_in_play_probe PRIVATE msr_data msr_platform)
target_include_directories(spawns_in_play_probe PRIVATE tests/graphics)
add_executable(effect_in_level_probe EXCLUDE_FROM_ALL tests/world/effect_in_level_probe.cpp src/app/run_game.cpp)
target_link_libraries(effect_in_level_probe PRIVATE msr_data msr_platform)
target_include_directories(effect_in_level_probe PRIVATE tests/graphics)
add_executable(colliders_probe EXCLUDE_FROM_ALL tests/collision/colliders_probe.cpp)
target_link_libraries(colliders_probe PRIVATE msr_game)
add_executable(gun_sounds_probe EXCLUDE_FROM_ALL tests/world/gun_sounds_probe.cpp)
target_link_libraries(gun_sounds_probe PRIVATE msr_game)
add_executable(guns_probe EXCLUDE_FROM_ALL tests/world/guns_probe.cpp)
target_link_libraries(guns_probe PRIVATE msr_game)
add_executable(bomb_while_rolling_probe EXCLUDE_FROM_ALL tests/world/bomb_while_rolling_probe.cpp)
target_link_libraries(bomb_while_rolling_probe PRIVATE msr_game)
add_executable(beam_burst_probe EXCLUDE_FROM_ALL tests/world/beam_burst_probe.cpp)
target_link_libraries(beam_burst_probe PRIVATE msr_game)
add_executable(drops_probe EXCLUDE_FROM_ALL tests/world/drops_probe.cpp)
target_link_libraries(drops_probe PRIVATE msr_game)
add_executable(drop_directions_probe EXCLUDE_FROM_ALL tests/world/drop_directions_probe.cpp)
target_link_libraries(drop_directions_probe PRIVATE msr_game)
add_executable(picture_pool_probe EXCLUDE_FROM_ALL tests/world/picture_pool_probe.cpp)
target_link_libraries(picture_pool_probe PRIVATE msr_game)
add_executable(electric_ground_probe EXCLUDE_FROM_ALL tests/world/electric_ground_probe.cpp)
target_link_libraries(electric_ground_probe PRIVATE msr_game)
add_executable(flying_drops_probe EXCLUDE_FROM_ALL tests/world/flying_drops_probe.cpp)
target_link_libraries(flying_drops_probe PRIVATE msr_game)
add_executable(pieces_probe EXCLUDE_FROM_ALL tests/world/pieces_probe.cpp)
target_link_libraries(pieces_probe PRIVATE msr_game)
add_executable(fans_probe EXCLUDE_FROM_ALL tests/world/fans_probe.cpp)
target_link_libraries(fans_probe PRIVATE msr_game)
add_executable(interpolation_probe EXCLUDE_FROM_ALL tests/world/interpolation_probe.cpp)
target_link_libraries(interpolation_probe PRIVATE msr_game)
add_executable(dummy_movement_probe EXCLUDE_FROM_ALL tests/world/dummy_movement_probe.cpp)
target_link_libraries(dummy_movement_probe PRIVATE msr_game)
add_executable(diggernaut_chase_probe EXCLUDE_FROM_ALL tests/world/diggernaut_chase_probe.cpp)
target_link_libraries(diggernaut_chase_probe PRIVATE msr_game)
add_executable(bombs_probe EXCLUDE_FROM_ALL tests/world/bombs_probe.cpp)
target_link_libraries(bombs_probe PRIVATE msr_game)
add_executable(fired_effects_probe EXCLUDE_FROM_ALL tests/world/fired_effects_probe.cpp)
target_link_libraries(fired_effects_probe PRIVATE msr_game)
add_executable(fx_component_probe EXCLUDE_FROM_ALL tests/world/fx_component_probe.cpp)
target_link_libraries(fx_component_probe PRIVATE msr_game)
add_executable(projectiles_probe EXCLUDE_FROM_ALL tests/world/projectiles_probe.cpp)
target_link_libraries(projectiles_probe PRIVATE msr_game)
add_executable(life_probe EXCLUDE_FROM_ALL tests/world/life_probe.cpp)
target_link_libraries(life_probe PRIVATE msr_game)
add_executable(doors_probe EXCLUDE_FROM_ALL tests/world/doors_probe.cpp)
target_link_libraries(doors_probe PRIVATE msr_game)
add_executable(door_shields_probe EXCLUDE_FROM_ALL tests/world/door_shields_probe.cpp)
target_link_libraries(door_shields_probe PRIVATE msr_game)
add_executable(frozen_probe EXCLUDE_FROM_ALL tests/world/frozen_probe.cpp)
target_link_libraries(frozen_probe PRIVATE msr_game)
add_executable(tutorials_probe EXCLUDE_FROM_ALL tests/world/tutorials_probe.cpp)
target_link_libraries(tutorials_probe PRIVATE msr_game)
add_executable(holds_probe EXCLUDE_FROM_ALL tests/world/holds_probe.cpp)
target_link_libraries(holds_probe PRIVATE msr_game)
add_executable(usables_probe EXCLUDE_FROM_ALL tests/world/usables_probe.cpp)
target_link_libraries(usables_probe PRIVATE msr_game)
add_executable(seal_probe EXCLUDE_FROM_ALL tests/world/seal_probe.cpp)
target_link_libraries(seal_probe PRIVATE msr_game)
add_executable(pool_probe EXCLUDE_FROM_ALL tests/world/pool_probe.cpp)
target_link_libraries(pool_probe PRIVATE msr_game)
add_executable(items_probe EXCLUDE_FROM_ALL tests/world/items_probe.cpp)
target_link_libraries(items_probe PRIVATE msr_game)
add_executable(landmarks_probe EXCLUDE_FROM_ALL tests/world/landmarks_probe.cpp)
target_link_libraries(landmarks_probe PRIVATE msr_game)
add_executable(platforms_probe EXCLUDE_FROM_ALL tests/world/platforms_probe.cpp)
target_link_libraries(platforms_probe PRIVATE msr_game)
add_executable(statues_probe EXCLUDE_FROM_ALL tests/world/statues_probe.cpp)
target_link_libraries(statues_probe PRIVATE msr_game)
add_executable(level_sounds_probe EXCLUDE_FROM_ALL tests/world/level_sounds_probe.cpp)
target_link_libraries(level_sounds_probe PRIVATE msr_game)
add_executable(triggers_probe EXCLUDE_FROM_ALL tests/world/triggers_probe.cpp)
target_link_libraries(triggers_probe PRIVATE msr_game)
add_executable(attack_probe EXCLUDE_FROM_ALL tests/world/attack_probe.cpp)
target_link_libraries(attack_probe PRIVATE msr_game)
add_executable(ai_attack_probe EXCLUDE_FROM_ALL tests/world/ai_attack_probe.cpp)
target_link_libraries(ai_attack_probe PRIVATE msr_game)
add_executable(attack_choice_probe EXCLUDE_FROM_ALL tests/world/attack_choice_probe.cpp)
target_link_libraries(attack_choice_probe PRIVATE msr_game)
add_executable(attack_turns_probe EXCLUDE_FROM_ALL tests/world/attack_turns_probe.cpp)
target_link_libraries(attack_turns_probe PRIVATE msr_game)
add_executable(hornoad_jump_probe EXCLUDE_FROM_ALL tests/world/hornoad_jump_probe.cpp)
target_link_libraries(hornoad_jump_probe PRIVATE msr_game)
add_executable(gravitt_claws_probe EXCLUDE_FROM_ALL tests/world/gravitt_claws_probe.cpp)
target_link_libraries(gravitt_claws_probe PRIVATE msr_game)
add_executable(fleech_swarm_probe EXCLUDE_FROM_ALL tests/world/fleech_swarm_probe.cpp)
target_link_libraries(fleech_swarm_probe PRIVATE msr_game)
add_executable(swarm_controller_probe EXCLUDE_FROM_ALL tests/world/swarm_controller_probe.cpp)
target_link_libraries(swarm_controller_probe PRIVATE msr_game)
add_executable(armor_shocks_probe EXCLUDE_FROM_ALL tests/world/armor_shocks_probe.cpp)
target_link_libraries(armor_shocks_probe PRIVATE msr_game)
add_executable(lightning_armor_probe EXCLUDE_FROM_ALL tests/world/lightning_armor_probe.cpp)
target_link_libraries(lightning_armor_probe PRIVATE msr_game)
add_executable(blocking_plant_probe EXCLUDE_FROM_ALL tests/world/blocking_plant_probe.cpp)
target_link_libraries(blocking_plant_probe PRIVATE msr_game)
add_executable(wallfire_balls_probe EXCLUDE_FROM_ALL tests/world/wallfire_balls_probe.cpp)
target_link_libraries(wallfire_balls_probe PRIVATE msr_game)
add_executable(wallfires_probe EXCLUDE_FROM_ALL tests/world/wallfires_probe.cpp)
target_link_libraries(wallfires_probe PRIVATE msr_game)
add_executable(drivel_bomb_probe EXCLUDE_FROM_ALL tests/world/drivel_bomb_probe.cpp)
target_link_libraries(drivel_bomb_probe PRIVATE msr_game)
add_executable(drivel_stronger_probe EXCLUDE_FROM_ALL tests/world/drivel_stronger_probe.cpp)
target_link_libraries(drivel_stronger_probe PRIVATE msr_game)
add_executable(gawron_probe EXCLUDE_FROM_ALL tests/world/gawron_probe.cpp)
target_link_libraries(gawron_probe PRIVATE msr_game)
add_executable(hornoad_spit_probe EXCLUDE_FROM_ALL tests/world/hornoad_spit_probe.cpp)
target_link_libraries(hornoad_spit_probe PRIVATE msr_game)
add_executable(autrack_probe EXCLUDE_FROM_ALL tests/world/autrack_probe.cpp)
target_link_libraries(autrack_probe PRIVATE msr_game)
add_executable(moheek_ram_probe EXCLUDE_FROM_ALL tests/world/moheek_ram_probe.cpp)
target_link_libraries(moheek_ram_probe PRIVATE msr_game)
add_executable(ramulkens_probe EXCLUDE_FROM_ALL tests/world/ramulkens_probe.cpp)
target_link_libraries(ramulkens_probe PRIVATE msr_game)
add_executable(halzyns_probe EXCLUDE_FROM_ALL tests/world/halzyns_probe.cpp)
target_link_libraries(halzyns_probe PRIVATE msr_game)
add_executable(motos_probe EXCLUDE_FROM_ALL tests/world/motos_probe.cpp)
target_link_libraries(motos_probe PRIVATE msr_game)
add_executable(tsumuri_probe EXCLUDE_FROM_ALL tests/world/tsumuri_probe.cpp)
target_link_libraries(tsumuri_probe PRIVATE msr_game)
add_executable(acid_tsumuri_probe EXCLUDE_FROM_ALL tests/world/acid_tsumuri_probe.cpp)
target_link_libraries(acid_tsumuri_probe PRIVATE msr_game)
add_executable(tsumuri_trail_probe EXCLUDE_FROM_ALL tests/world/tsumuri_trail_probe.cpp)
target_link_libraries(tsumuri_trail_probe PRIVATE msr_game)
add_executable(boss_checkpoints_probe EXCLUDE_FROM_ALL tests/world/boss_checkpoints_probe.cpp)
target_link_libraries(boss_checkpoints_probe PRIVATE msr_game)
add_executable(boss_fight_probe EXCLUDE_FROM_ALL tests/world/boss_fight_probe.cpp)
target_link_libraries(boss_fight_probe PRIVATE msr_game)
add_executable(alpha_ai_probe EXCLUDE_FROM_ALL tests/world/alpha_ai_probe.cpp)
target_link_libraries(alpha_ai_probe PRIVATE msr_game)
add_executable(death_scene_probe EXCLUDE_FROM_ALL tests/world/death_scene_probe.cpp)
target_link_libraries(death_scene_probe PRIVATE msr_game)
add_executable(minimap_probe EXCLUDE_FROM_ALL tests/world/minimap_probe.cpp)
target_link_libraries(minimap_probe PRIVATE msr_game)
add_executable(zeta_ai_probe EXCLUDE_FROM_ALL tests/world/zeta_ai_probe.cpp)
target_link_libraries(zeta_ai_probe PRIVATE msr_game)
add_executable(omega_ai_probe EXCLUDE_FROM_ALL tests/world/omega_ai_probe.cpp)
target_link_libraries(omega_ai_probe PRIVATE msr_game)
add_executable(omega_attacks_probe EXCLUDE_FROM_ALL tests/world/omega_attacks_probe.cpp)
target_link_libraries(omega_attacks_probe PRIVATE msr_game)
add_executable(omega_stalactites_probe EXCLUDE_FROM_ALL tests/world/omega_stalactites_probe.cpp)
target_link_libraries(omega_stalactites_probe PRIVATE msr_game)
add_executable(diggernaut_drills_probe EXCLUDE_FROM_ALL tests/world/diggernaut_drills_probe.cpp)
target_link_libraries(diggernaut_drills_probe PRIVATE msr_game)
add_executable(queen_combos_probe EXCLUDE_FROM_ALL tests/world/queen_combos_probe.cpp)
target_link_libraries(queen_combos_probe PRIVATE msr_game)
add_executable(hung_model_probe EXCLUDE_FROM_ALL tests/world/hung_model_probe.cpp)
target_link_libraries(hung_model_probe PRIVATE msr_game)
add_executable(boss_colors_probe EXCLUDE_FROM_ALL tests/world/boss_colors_probe.cpp)
target_link_libraries(boss_colors_probe PRIVATE msr_game)
add_executable(ridley_ai_probe EXCLUDE_FROM_ALL tests/world/ridley_ai_probe.cpp)
target_link_libraries(ridley_ai_probe PRIVATE msr_game)
add_executable(queen_ai_probe EXCLUDE_FROM_ALL tests/world/queen_ai_probe.cpp)
target_link_libraries(queen_ai_probe PRIVATE msr_game)
add_executable(queen_mouth_probe EXCLUDE_FROM_ALL tests/world/queen_mouth_probe.cpp)
target_link_libraries(queen_mouth_probe PRIVATE msr_game)
add_executable(queen_strikes_probe EXCLUDE_FROM_ALL tests/world/queen_strikes_probe.cpp)
target_link_libraries(queen_strikes_probe PRIVATE msr_game)
add_executable(queen_arcs_probe EXCLUDE_FROM_ALL tests/world/queen_arcs_probe.cpp)
target_link_libraries(queen_arcs_probe PRIVATE msr_game)
add_executable(ridley_strikes_probe EXCLUDE_FROM_ALL tests/world/ridley_strikes_probe.cpp)
target_link_libraries(ridley_strikes_probe PRIVATE msr_game)
add_executable(ridley_grab_probe EXCLUDE_FROM_ALL tests/world/ridley_grab_probe.cpp)
target_link_libraries(ridley_grab_probe PRIVATE msr_game)
add_executable(ridley_fire_probe EXCLUDE_FROM_ALL tests/world/ridley_fire_probe.cpp)
target_link_libraries(ridley_fire_probe PRIVATE msr_game)
add_executable(ridley_tail_probe EXCLUDE_FROM_ALL tests/world/ridley_tail_probe.cpp)
target_link_libraries(ridley_tail_probe PRIVATE msr_game)
add_executable(menu_animation_probe EXCLUDE_FROM_ALL tests/world/menu_animation_probe.cpp)
target_link_libraries(menu_animation_probe PRIVATE msr_game)
add_executable(ridley_storm_probe EXCLUDE_FROM_ALL tests/world/ridley_storm_probe.cpp)
target_link_libraries(ridley_storm_probe PRIVATE msr_game)
add_executable(queen_balls_probe EXCLUDE_FROM_ALL tests/world/queen_balls_probe.cpp)
target_link_libraries(queen_balls_probe PRIVATE msr_game)
add_executable(queen_attacks_probe EXCLUDE_FROM_ALL tests/world/queen_attacks_probe.cpp)
target_link_libraries(queen_attacks_probe PRIVATE msr_game)
add_executable(diggernaut_lasers_probe EXCLUDE_FROM_ALL tests/world/diggernaut_lasers_probe.cpp)
target_link_libraries(diggernaut_lasers_probe PRIVATE msr_game)
add_executable(diggernaut_vortex_probe EXCLUDE_FROM_ALL tests/world/diggernaut_vortex_probe.cpp)
target_link_libraries(diggernaut_vortex_probe PRIVATE msr_game)
add_executable(diggernaut_rocks_probe EXCLUDE_FROM_ALL tests/world/diggernaut_rocks_probe.cpp)
target_link_libraries(diggernaut_rocks_probe PRIVATE msr_game)
add_executable(diggernaut_ai_probe EXCLUDE_FROM_ALL tests/world/diggernaut_ai_probe.cpp)
target_link_libraries(diggernaut_ai_probe PRIVATE msr_game)
add_executable(zeta_behaviors_probe EXCLUDE_FROM_ALL tests/world/zeta_behaviors_probe.cpp)
target_link_libraries(zeta_behaviors_probe PRIVATE msr_game)
add_executable(zeta_attacks_probe EXCLUDE_FROM_ALL tests/world/zeta_attacks_probe.cpp)
target_link_libraries(zeta_attacks_probe PRIVATE msr_game)
add_executable(zeta_fire_probe EXCLUDE_FROM_ALL tests/world/zeta_fire_probe.cpp)
target_link_libraries(zeta_fire_probe PRIVATE msr_game)
add_executable(gamma_ai_probe EXCLUDE_FROM_ALL tests/world/gamma_ai_probe.cpp)
target_link_libraries(gamma_ai_probe PRIVATE msr_game)
add_executable(gamma_valves_probe EXCLUDE_FROM_ALL tests/world/gamma_valves_probe.cpp)
target_link_libraries(gamma_valves_probe PRIVATE msr_game)
add_executable(gamma_state_probe EXCLUDE_FROM_ALL tests/world/gamma_state_probe.cpp)
target_link_libraries(gamma_state_probe PRIVATE msr_game)
add_executable(gamma_climb_probe EXCLUDE_FROM_ALL tests/world/gamma_climb_probe.cpp)
target_link_libraries(gamma_climb_probe PRIVATE msr_game)
add_executable(gamma_lands_probe EXCLUDE_FROM_ALL tests/world/gamma_lands_probe.cpp)
target_link_libraries(gamma_lands_probe PRIVATE msr_game)
add_executable(gamma_goes_probe EXCLUDE_FROM_ALL tests/world/gamma_goes_probe.cpp)
target_link_libraries(gamma_goes_probe PRIVATE msr_game)
add_executable(gamma_attacks_probe EXCLUDE_FROM_ALL tests/world/gamma_attacks_probe.cpp)
target_link_libraries(gamma_attacks_probe PRIVATE msr_game)
add_executable(gamma_lightning_probe EXCLUDE_FROM_ALL tests/world/gamma_lightning_probe.cpp)
target_link_libraries(gamma_lightning_probe PRIVATE msr_game)
add_executable(trail_begins_probe EXCLUDE_FROM_ALL tests/world/trail_begins_probe.cpp)
target_link_libraries(trail_begins_probe PRIVATE msr_game)
add_executable(shots_begin_probe EXCLUDE_FROM_ALL tests/world/shots_begin_probe.cpp)
target_link_libraries(shots_begin_probe PRIVATE msr_game)
add_executable(bosses_begin_probe EXCLUDE_FROM_ALL tests/world/bosses_begin_probe.cpp)
target_link_libraries(bosses_begin_probe PRIVATE msr_game)
add_executable(what_she_can_probe EXCLUDE_FROM_ALL tests/world/what_she_can_probe.cpp)
target_link_libraries(what_she_can_probe PRIVATE msr_game)
add_executable(who_is_told_probe EXCLUDE_FROM_ALL tests/world/who_is_told_probe.cpp)
target_link_libraries(who_is_told_probe PRIVATE msr_game)
add_executable(blob_thrower_attack_probe EXCLUDE_FROM_ALL tests/world/blob_thrower_attack_probe.cpp)
target_link_libraries(blob_thrower_attack_probe PRIVATE msr_game)
add_executable(arachnus_probe EXCLUDE_FROM_ALL tests/world/arachnus_probe.cpp)
target_link_libraries(arachnus_probe PRIVATE msr_game)
add_executable(shock_wave_probe EXCLUDE_FROM_ALL tests/world/shock_wave_probe.cpp)
target_link_libraries(shock_wave_probe PRIVATE msr_game)
add_executable(arachnus_attacks_probe EXCLUDE_FROM_ALL tests/world/arachnus_attacks_probe.cpp)
target_link_libraries(arachnus_attacks_probe PRIVATE msr_game)
add_executable(arachnus_ball_probe EXCLUDE_FROM_ALL tests/world/arachnus_ball_probe.cpp)
target_link_libraries(arachnus_ball_probe PRIVATE msr_game)
add_executable(alpha_ram_probe EXCLUDE_FROM_ALL tests/world/alpha_ram_probe.cpp)
target_link_libraries(alpha_ram_probe PRIVATE msr_game)
add_executable(alpha_mines_probe EXCLUDE_FROM_ALL tests/world/alpha_mines_probe.cpp)
target_link_libraries(alpha_mines_probe PRIVATE msr_game)
add_executable(gullugg_dive_probe EXCLUDE_FROM_ALL tests/world/gullugg_dive_probe.cpp)
target_link_libraries(gullugg_dive_probe PRIVATE msr_game)
add_executable(gunzoo_probe EXCLUDE_FROM_ALL tests/world/gunzoo_probe.cpp)
target_link_libraries(gunzoo_probe PRIVATE msr_game)
add_executable(ways_probe EXCLUDE_FROM_ALL tests/world/ways_probe.cpp)
target_link_libraries(ways_probe PRIVATE msr_game)
add_executable(polygon_path_probe EXCLUDE_FROM_ALL tests/world/polygon_path_probe.cpp)
target_link_libraries(polygon_path_probe PRIVATE msr_game)
add_executable(spin_attack_probe EXCLUDE_FROM_ALL tests/world/spin_attack_probe.cpp)
target_link_libraries(spin_attack_probe PRIVATE msr_game)
add_executable(grapple_beam_probe EXCLUDE_FROM_ALL tests/world/grapple_beam_probe.cpp)
target_link_libraries(grapple_beam_probe PRIVATE msr_game)
add_executable(few_parts_probe EXCLUDE_FROM_ALL tests/world/few_parts_probe.cpp)
target_link_libraries(few_parts_probe PRIVATE msr_game)
add_executable(grapple_begins_probe EXCLUDE_FROM_ALL tests/world/grapple_begins_probe.cpp)
target_link_libraries(grapple_begins_probe PRIVATE msr_game)
add_executable(samus_pulls_probe EXCLUDE_FROM_ALL tests/world/samus_pulls_probe.cpp)
target_link_libraries(samus_pulls_probe PRIVATE msr_game)
add_executable(grapple_moves_probe EXCLUDE_FROM_ALL tests/world/grapple_moves_probe.cpp)
target_link_libraries(grapple_moves_probe PRIVATE msr_game)
add_executable(damage_probe EXCLUDE_FROM_ALL tests/world/damage_probe.cpp)
target_link_libraries(damage_probe PRIVATE msr_game)
add_executable(enemy_life_probe EXCLUDE_FROM_ALL tests/world/enemy_life_probe.cpp)
target_link_libraries(enemy_life_probe PRIVATE msr_game)
add_executable(phase_drift_probe EXCLUDE_FROM_ALL tests/world/phase_drift_probe.cpp)
target_link_libraries(phase_drift_probe PRIVATE msr_game)
add_executable(abilities_probe EXCLUDE_FROM_ALL tests/world/abilities_probe.cpp)
target_link_libraries(abilities_probe PRIVATE msr_game)
add_executable(pulse_shows_probe EXCLUDE_FROM_ALL tests/world/pulse_shows_probe.cpp)
target_link_libraries(pulse_shows_probe PRIVATE msr_game)
add_executable(cutscene_waits_probe EXCLUDE_FROM_ALL tests/world/cutscene_waits_probe.cpp)
target_link_libraries(cutscene_waits_probe PRIVATE msr_game)
add_executable(cutscene_play_probe EXCLUDE_FROM_ALL tests/world/cutscene_play_probe.cpp)
target_link_libraries(cutscene_play_probe PRIVATE msr_game)
add_executable(baby_creation_probe EXCLUDE_FROM_ALL tests/world/baby_creation_probe.cpp)
target_link_libraries(baby_creation_probe PRIVATE msr_game)
add_executable(armor_look_probe EXCLUDE_FROM_ALL tests/world/armor_look_probe.cpp)
target_link_libraries(armor_look_probe PRIVATE msr_game)
add_executable(hud_listens_probe EXCLUDE_FROM_ALL tests/menus/hud_listens_probe.cpp)
target_link_libraries(hud_listens_probe PRIVATE msr_game)
add_executable(spawn_makes_probe EXCLUDE_FROM_ALL tests/world/spawn_makes_probe.cpp)
target_link_libraries(spawn_makes_probe PRIVATE msr_game)
add_executable(take_scene_probe EXCLUDE_FROM_ALL tests/world/take_scene_probe.cpp)
target_link_libraries(take_scene_probe PRIVATE msr_game)
add_executable(melee_probe EXCLUDE_FROM_ALL tests/world/melee_probe.cpp)
target_link_libraries(melee_probe PRIVATE msr_game)
add_executable(melee_hits_probe EXCLUDE_FROM_ALL tests/world/melee_hits_probe.cpp)
target_link_libraries(melee_hits_probe PRIVATE msr_game)
add_executable(countered_probe EXCLUDE_FROM_ALL tests/world/countered_probe.cpp)
target_link_libraries(countered_probe PRIVATE msr_game)
add_executable(special_energy_probe EXCLUDE_FROM_ALL tests/world/special_energy_probe.cpp)
target_link_libraries(special_energy_probe PRIVATE msr_game)
add_executable(player_life_probe EXCLUDE_FROM_ALL tests/world/player_life_probe.cpp)
target_link_libraries(player_life_probe PRIVATE msr_game)
add_executable(shots_probe EXCLUDE_FROM_ALL tests/world/shots_probe.cpp)
target_link_libraries(shots_probe PRIVATE msr_game)
target_include_directories(shots_probe PRIVATE tests/collision)
add_executable(space_probe EXCLUDE_FROM_ALL tests/collision/space_probe.cpp)
target_link_libraries(space_probe PRIVATE msr_game)
add_executable(bodies_probe EXCLUDE_FROM_ALL tests/collision/bodies_probe.cpp)
target_link_libraries(bodies_probe PRIVATE msr_game)
add_executable(material_lives_test EXCLUDE_FROM_ALL tests/graphics/material_lives_test.cpp)
target_link_libraries(material_lives_test PRIVATE msr_data msr_platform)
add_executable(model_object_probe EXCLUDE_FROM_ALL tests/graphics/model_object_probe.cpp)
target_link_libraries(model_object_probe PRIVATE msr_data)
target_include_directories(model_object_probe PRIVATE tests/file)
add_executable(animations_probe EXCLUDE_FROM_ALL tests/graphics/animations_probe.cpp)
target_link_libraries(animations_probe PRIVATE msr_data)
target_include_directories(animations_probe PRIVATE tests/file)
add_executable(texts_test EXCLUDE_FROM_ALL tests/text/texts_test.cpp)
target_link_libraries(texts_test PRIVATE msr_data)
add_executable(player_texts_test EXCLUDE_FROM_ALL tests/text/player_texts_test.cpp src/app/own_texts.cpp src/app/player_texts.cpp)
target_link_libraries(player_texts_test PRIVATE msr_data msr_platform)
add_executable(text_requests_probe EXCLUDE_FROM_ALL tests/text/text_requests_probe.cpp)
target_link_libraries(text_requests_probe PRIVATE msr_data)
add_executable(label_requests_probe EXCLUDE_FROM_ALL tests/text/label_requests_probe.cpp)
target_link_libraries(label_requests_probe PRIVATE msr_data)
add_executable(label_steps_probe EXCLUDE_FROM_ALL tests/menus/label_steps_probe.cpp)
target_link_libraries(label_steps_probe PRIVATE msr_data)
add_executable(text_item_probe EXCLUDE_FROM_ALL tests/graphics/text_item_probe.cpp)
target_link_libraries(text_item_probe PRIVATE msr_data)
add_executable(file_devices_test EXCLUDE_FROM_ALL tests/file/file_devices_test.cpp)
target_link_libraries(file_devices_test PRIVATE msr_data msr_platform)
add_executable(balance_file_test EXCLUDE_FROM_ALL tests/tunables/balance_file_test.cpp)
target_link_libraries(balance_file_test PRIVATE msr_data)
add_executable(shipped_values_probe EXCLUDE_FROM_ALL tests/tunables/shipped_values_probe.cpp)
target_link_libraries(shipped_values_probe PRIVATE msr_data msr_platform)
add_executable(shader_files_probe EXCLUDE_FROM_ALL tests/graphics/shader_files_probe.cpp)
target_link_libraries(shader_files_probe PRIVATE msr_data msr_platform)
add_executable(shader_uses_probe EXCLUDE_FROM_ALL tests/graphics/shader_uses_probe.cpp)
target_link_libraries(shader_uses_probe PRIVATE msr_data)

add_executable(texture_decoder_test EXCLUDE_FROM_ALL tests/graphics/texture_decoder_test.cpp)
target_link_libraries(texture_decoder_test PRIVATE msr_platform)
add_executable(ways_ready_probe EXCLUDE_FROM_ALL tests/graphics/ways_ready_probe.cpp)
target_link_libraries(ways_ready_probe PRIVATE msr_data msr_platform)
add_executable(full_screen_test EXCLUDE_FROM_ALL tests/graphics/full_screen_test.cpp)
target_link_libraries(full_screen_test PRIVATE msr_platform)
add_executable(draw_rules_test EXCLUDE_FROM_ALL tests/graphics/draw_rules_test.cpp)
target_link_libraries(draw_rules_test PRIVATE msr_platform)
add_executable(same_place_test EXCLUDE_FROM_ALL tests/graphics/same_place_test.cpp)
target_link_libraries(same_place_test PRIVATE msr_platform)
add_executable(settings_renderer_test EXCLUDE_FROM_ALL tests/graphics/settings_renderer_test.cpp)
target_link_libraries(settings_renderer_test PRIVATE msr_platform)
add_executable(own_programs_test EXCLUDE_FROM_ALL tests/graphics/own_programs_test.cpp)
target_link_libraries(own_programs_test PRIVATE msr_platform)
add_executable(own_pictures_test EXCLUDE_FROM_ALL tests/graphics/own_pictures_test.cpp)
target_link_libraries(own_pictures_test PRIVATE msr_platform)
add_executable(pictures_on_stages_test EXCLUDE_FROM_ALL tests/graphics/pictures_on_stages_test.cpp)
target_link_libraries(pictures_on_stages_test PRIVATE msr_data msr_platform)
add_executable(model_at_rest_test EXCLUDE_FROM_ALL tests/graphics/model_at_rest_test.cpp)
target_link_libraries(model_at_rest_test PRIVATE msr_data msr_platform)
add_executable(kinds_of_surface_test EXCLUDE_FROM_ALL tests/graphics/kinds_of_surface_test.cpp)
target_link_libraries(kinds_of_surface_test PRIVATE msr_data msr_platform)
add_executable(models_in_scene_test EXCLUDE_FROM_ALL tests/graphics/models_in_scene_test.cpp)
target_link_libraries(models_in_scene_test PRIVATE msr_data msr_platform)
add_executable(actors_in_scene_test EXCLUDE_FROM_ALL tests/world/actors_in_scene_test.cpp)
target_link_libraries(actors_in_scene_test PRIVATE msr_data msr_platform)
target_include_directories(actors_in_scene_test PRIVATE tests/graphics)
add_executable(own_light_test EXCLUDE_FROM_ALL tests/graphics/own_light_test.cpp)
target_link_libraries(own_light_test PRIVATE msr_data msr_platform)

add_executable(float_math_probe EXCLUDE_FROM_ALL tests/crt/float_math_probe.cpp)
target_link_libraries(float_math_probe PRIVATE msr_float_math)
add_executable(arithmetic_probe EXCLUDE_FROM_ALL tests/crt/arithmetic_probe.cpp src/crt/random.cpp)
target_link_libraries(arithmetic_probe PRIVATE msr_float_math)
msr_game_code(arithmetic_probe)
add_executable(script_calls_probe EXCLUDE_FROM_ALL tests/script/script_calls_probe.cpp)
target_link_libraries(script_calls_probe PRIVATE msr_game)
add_executable(music_functions_probe EXCLUDE_FROM_ALL tests/script/script_calls_probe.cpp tests/script/music_functions_look.cpp)
target_link_libraries(music_functions_probe PRIVATE msr_game)
add_executable(credits_names_probe EXCLUDE_FROM_ALL tests/script/credits_names_probe.cpp)
target_link_libraries(credits_names_probe PRIVATE msr_data)
add_executable(menu_scripts_probe EXCLUDE_FROM_ALL tests/script/menu_scripts_probe.cpp)
target_link_libraries(menu_scripts_probe PRIVATE msr_data)
add_executable(lua_probe EXCLUDE_FROM_ALL tests/lua/lua_probe.cpp)
target_link_libraries(lua_probe PRIVATE msr_game)

# What the program reads from beside itself.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/strings.csv"
  COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_SOURCE_DIR}/shared/strings.csv" "${CMAKE_BINARY_DIR}/strings.csv"
  DEPENDS shared/strings.csv)
add_custom_target(msr_strings ALL DEPENDS "${CMAKE_BINARY_DIR}/strings.csv")
add_dependencies(msr_native msr_strings)
if(WIN32)   # SDL3.dll beside the program; nothing to copy when SDL3 is linked in
  add_custom_command(TARGET msr_native POST_BUILD
    COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:msr_native>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:msr_native>;$<TARGET_FILE_DIR:msr_native>>"
    COMMAND_EXPAND_LISTS)
endif()
