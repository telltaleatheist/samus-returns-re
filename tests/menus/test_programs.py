"""The menus' test programs."""
from harness.program import program

program("widget_fourth_effect", target="effects_test")
program("event_handlers_during_an_event", target="event_handlers_test")
program("new_hud", target="new_hud_test")
program("sharp_sheet", target="sharp_sheet_test")
program("files_at_title", target="files_at_title_probe", needs=["MSR_DUMP"])
program("label_steps", target="label_steps_probe", script="tests/menus/label_steps.py", x86_64=True, needs=["MSR_CODE_BIN"],
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tests/resource/resource_requests.py", "tests/resource/graphics_requests.py",
               "tests/text/font_requests.py", "tests/text/label_requests.py", "tools/packs.py"])
