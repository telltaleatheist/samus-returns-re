"""The renderer's tests that are programs of their own. settings_renderer asks the graphics card: without MSR_GPU_TESTS it is left out."""
from harness.program import program

program("texture_decoder", target="texture_decoder_test")
program("draw_rules", target="draw_rules_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("settings_renderer", target="settings_renderer_test", needs=["MSR_GPU_TESTS"])
