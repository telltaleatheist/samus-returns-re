"""The drawing code's tests that are programs of their own. settings_renderer and pictures_on_stages ask the graphics card:
without MSR_GPU_TESTS they are left out."""
from harness.program import program

program("shader_files", target="shader_files_probe", script="tests/graphics/shader_files.py",
        needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tools/packs.py", "tests/harness/original.py"])
program("texture_decoder", target="texture_decoder_test")
program("draw_rules", target="draw_rules_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("settings_renderer", target="settings_renderer_test", needs=["MSR_GPU_TESTS"])
program("pictures_on_stages", target="pictures_on_stages_test", needs=["MSR_GPU_TESTS", "MSR_DUMP"])
program("shader_uses", target="shader_uses_probe", script="tests/graphics/shader_uses.py",
        needs=["MSR_CODE_BIN"], files=["tests/file/device_requests.py", "tools/packs.py", "tests/harness/original.py"])
program("text_item_steps", target="text_item_probe", script="tests/graphics/text_item_steps.py", x86_64=True, needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tests/resource/resource_requests.py", "tests/resource/graphics_requests.py",
               "tests/text/font_requests.py", "tests/text/label_requests.py", "tools/packs.py"])
