"""The drawing code's tests that are programs of their own. settings_renderer asks the graphics card: without MSR_GPU_TESTS it is left out."""
from harness.program import program

program("shader_files", target="shader_files_probe", script="tests/graphics/shader_files.py",
        needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tools/packs.py", "tests/harness/original.py"])
program("texture_decoder", target="texture_decoder_test")
program("draw_rules", target="draw_rules_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("settings_renderer", target="settings_renderer_test", needs=["MSR_GPU_TESTS"])
program("shader_uses", target="shader_uses_probe", script="tests/graphics/shader_uses.py",
        needs=["MSR_CODE_BIN"], files=["tests/file/device_requests.py", "tools/packs.py", "tests/harness/original.py"])
