"""The drawing code's tests that are programs of their own. settings_renderer, own_pictures, pictures_on_stages, model_at_rest and kinds_of_surface ask the graphics card:
without MSR_GPU_TESTS they are left out."""
from harness.program import program

program("shader_files", target="shader_files_probe", script="tests/graphics/shader_files.py",
        needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tools/packs.py", "tests/harness/original.py"])
SURROUNDINGS = dict(target="surroundings_files_probe", script="tests/graphics/surroundings_files.py")
program("surroundings_files", **SURROUNDINGS, needs=["MSR_CODE_BIN"], files=["tests/harness/original.py"])
program("surroundings_files_real", **SURROUNDINGS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tests/harness/original.py", "tools/packs.py"])
PARTICLES = dict(target="particle_files_probe", script="tests/graphics/particle_files.py")
program("particle_files", **PARTICLES, needs=["MSR_CODE_BIN"], files=["tests/harness/original.py", "tests/resource/model_files.py"])
program("particle_files_real", **PARTICLES, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"],
        files=["tests/harness/original.py", "tests/resource/model_files.py", "tools/packs.py"])
PARTICLE_STEPS = dict(target="particle_steps_probe", script="tests/graphics/particle_steps.py")
PARTICLE_STEPS_FILES = ["tests/graphics/particle_files.py", "tests/harness/original.py", "tests/resource/model_files.py", "tools/packs.py"]
program("particle_steps", **PARTICLE_STEPS, x86_64=True, needs=["MSR_CODE_BIN"], files=PARTICLE_STEPS_FILES)
program("particle_steps_real", **PARTICLE_STEPS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=PARTICLE_STEPS_FILES)
EFFECT_IN_PASS = dict(target="effect_in_pass_probe", script="tests/graphics/effect_in_pass.py")
EFFECT_IN_PASS_FILES = [*PARTICLE_STEPS_FILES, "tests/graphics/particle_steps.py"]
program("effect_in_pass", **EFFECT_IN_PASS, x86_64=True, needs=["MSR_CODE_BIN"], files=EFFECT_IN_PASS_FILES)
program("effect_in_pass_real", **EFFECT_IN_PASS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=EFFECT_IN_PASS_FILES)
program("model_effect_in_pass", target="model_effect_in_pass_probe", script="tests/graphics/model_effect_in_pass.py", x86_64=True, needs=["MSR_CODE_BIN"],
        files=[*EFFECT_IN_PASS_FILES, "tests/graphics/effect_in_pass.py"])
program("cover_in_pass", target="cover_in_pass_probe", script="tests/graphics/cover_in_pass.py", x86_64=True, needs=["MSR_CODE_BIN"], files=[*EFFECT_IN_PASS_FILES, "tests/graphics/effect_in_pass.py"])
program("shared_effects", target="shared_effects_probe", script="tests/graphics/shared_effects.py", x86_64=True, needs=["MSR_CODE_BIN"], files=[*EFFECT_IN_PASS_FILES, "tests/graphics/effect_in_pass.py"])
program("particle_corners", target="particle_corners_probe", script="tests/graphics/particle_corners.py", x86_64=True, needs=["MSR_CODE_BIN"],
        files=["tests/graphics/particle_files.py", "tests/harness/original.py", "tests/resource/model_files.py"])
program("texture_decoder", target="texture_decoder_test")
program("full_screen", target="full_screen_test")
program("draw_rules", target="draw_rules_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("ways_ready", target="ways_ready_probe", script="tests/graphics/ways_ready.py", needs=["MSR_DUMP"], files=["tools/packs.py"])
program("same_place", target="same_place_test")
program("settings_renderer", target="settings_renderer_test", needs=["MSR_GPU_TESTS"])
program("own_programs", target="own_programs_test")
program("own_pictures", target="own_pictures_test", needs=["MSR_GPU_TESTS"])
program("pictures_on_stages", target="pictures_on_stages_test", needs=["MSR_GPU_TESTS", "MSR_DUMP"])
program("model_at_rest", target="model_at_rest_test", needs=["MSR_GPU_TESTS", "MSR_DUMP"])
program("kinds_of_surface", target="kinds_of_surface_test", needs=["MSR_GPU_TESTS", "MSR_DUMP"])
program("models_in_scene", target="models_in_scene_test", needs=["MSR_DUMP"])
program("own_light", target="own_light_test", needs=["MSR_DUMP"])
program("material_lives", target="material_lives_test")
program("shader_uses", target="shader_uses_probe", script="tests/graphics/shader_uses.py",
        needs=["MSR_CODE_BIN"], files=["tests/file/device_requests.py", "tools/packs.py", "tests/harness/original.py"])
program("text_item_steps", target="text_item_probe", script="tests/graphics/text_item_steps.py", x86_64=True, needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tests/resource/resource_requests.py", "tests/resource/graphics_requests.py",
               "tests/text/font_requests.py", "tests/text/label_requests.py", "tools/packs.py"])
MODEL_OBJECT = dict(target="model_object_probe", script="tests/graphics/model_object.py")
MODEL_OBJECT_FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tests/resource/resource_requests.py", "tests/resource/graphics_requests.py",
                      "tests/resource/model_requests.py", "tests/resource/model_files.py", "tests/graphics/shader_files.py", "tools/packs.py"]
program("model_object", **MODEL_OBJECT, x86_64=True, needs=["MSR_CODE_BIN"], files=MODEL_OBJECT_FILES)
program("model_object_real", **MODEL_OBJECT, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=MODEL_OBJECT_FILES)
ANIMATIONS = dict(target="animations_probe", script="tests/graphics/animations.py")
ANIMATIONS_FILES = ["tests/graphics/model_object.py", *MODEL_OBJECT_FILES]
program("animations", **ANIMATIONS, x86_64=True, needs=["MSR_CODE_BIN"], files=ANIMATIONS_FILES)
SCENE_MODELS = dict(target="animations_probe", script="tests/graphics/scene_models.py")
SCENE_MODELS_FILES = ["tests/graphics/animations.py", *ANIMATIONS_FILES]
program("scene_models", **SCENE_MODELS, needs=["MSR_CODE_BIN"], files=SCENE_MODELS_FILES)
program("scene_models_real", **SCENE_MODELS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=SCENE_MODELS_FILES)
program("animations_real", **ANIMATIONS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=ANIMATIONS_FILES)
TREE_STEPS = dict(target="animations_probe", script="tests/graphics/tree_steps.py")
TREE_STEPS_FILES = ["tests/graphics/scene_models.py", "tests/graphics/animation_trees.py", "tools/reflection.py", *SCENE_MODELS_FILES]
program("tree_steps", **TREE_STEPS, needs=["MSR_CODE_BIN"], files=TREE_STEPS_FILES)
program("tree_steps_real", **TREE_STEPS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=TREE_STEPS_FILES)
TREES = dict(target="animation_trees_probe", script="tests/graphics/animation_trees.py")
TREES_FILES = ["tests/harness/original.py", "tests/file/device_requests.py", "tests/file/printing_cartridge.h", "tools/reflection.py", "tools/packs.py"]
program("animation_trees", **TREES, needs=["MSR_CODE_BIN"], files=TREES_FILES)
program("animation_trees_real", **TREES, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=TREES_FILES)
