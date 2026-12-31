"""The script host's tests that are programs of their own."""
from harness.program import program

program("script_calls", target="script_calls_probe", script="tests/script/script_calls.py",
        files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"], x86_64=True)
program("script_items", target="script_calls_probe", script="tests/script/script_items.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py"], needs=["MSR_CODE_BIN"])
program("thing_scripts", target="script_calls_probe", script="tests/script/thing_scripts.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tests/script/script_items.py"], needs=["MSR_CODE_BIN"])
program("entity_scripts", target="script_calls_probe", script="tests/script/entity_scripts.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tests/script/script_items.py"], needs=["MSR_CODE_BIN"])
program("level_functions", target="script_calls_probe", script="tests/script/level_functions.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tests/script/script_items.py", "tests/script/entity_scripts.py"], needs=["MSR_CODE_BIN"])
program("music_functions", target="music_functions_probe", script="tests/script/music_functions.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py"], needs=["MSR_CODE_BIN"])
program("level_start", target="script_calls_probe", script="tests/script/level_start.py",
        files=["tests/harness/original.py", "tests/script/script_calls.py", "tests/script/script_items.py"], needs=["MSR_CODE_BIN"])
program("menu_scripts", target="menu_scripts_probe", script="tests/script/menu_scripts.py", arguments=["made-up"],
        files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"], x86_64=True)
program("menu_scripts_of_the_dump", target="menu_scripts_probe", script="tests/script/menu_scripts.py", arguments=["dump"],
        files=["tests/harness/original.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("gallery_extras_of_the_dump", target="menu_scripts_probe", script="tests/script/gallery_extras.py",
        files=["tests/harness/original.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("tutorial_window", target="menu_scripts_probe", script="tests/script/menu_scripts.py", arguments=["window"],
        files=["tests/harness/original.py", "tests/script/script_calls.py"], needs=["MSR_CODE_BIN"], x86_64=True)
program("ingame_menu_of_the_dump", target="menu_scripts_probe", script="tests/script/ingame_menu.py",
        files=["tests/harness/original.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("pause_menu_of_the_dump", target="menu_scripts_probe", script="tests/script/pause_menu.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("status_page_of_the_dump", target="menu_scripts_probe", script="tests/script/status_page.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tests/script/pause_menu.py", "tools/packs.py"],
        needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("new_item_pages_of_the_dump", target="menu_scripts_probe", script="tests/script/new_item_pages.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tests/script/pause_menu.py", "tests/script/status_page.py",
               "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("world_map_page_of_the_dump", target="menu_scripts_probe", script="tests/script/world_map_page.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tests/script/pause_menu.py", "tests/script/status_page.py",
               "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("message_window_of_the_dump", target="menu_scripts_probe", script="tests/script/message_window.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("ride_state_of_the_dump", target="menu_scripts_probe", script="tests/script/ride_state.py",
        files=["tests/harness/original.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("weapon_buttons_of_the_dump", target="menu_scripts_probe", script="tests/script/weapon_buttons.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("hud_of_the_dump", target="menu_scripts_probe", script="tests/script/hud.py",
        files=["tests/harness/original.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("reserve_tanks_of_the_dump", target="menu_scripts_probe", script="tests/script/reserve_tanks.py",
        files=["tests/harness/original.py", "tests/script/hud.py", "tests/script/ingame_menu.py", "tests/script/menu_scripts.py", "tests/script/pause_menu.py", "tests/script/status_page.py",
               "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"], x86_64=True)
program("credits_names", target="credits_names_probe", script="tests/script/credits_names.py",
        files=["tests/harness/original.py", "tests/script/menu_scripts.py", "tests/script/script_calls.py"], needs=["MSR_CODE_BIN"])
program("credits_scenes", target="credits_names_probe", script="tests/script/credits_scenes.py",
        files=["tests/harness/original.py", "tests/script/credits_names.py", "tests/script/menu_scripts.py", "tests/script/script_calls.py", "tests/world/made_cameras.py"], needs=["MSR_CODE_BIN"])
program("credits_ending", target="credits_names_probe", script="tests/script/credits_ending.py",
        files=["tests/harness/original.py", "tests/script/credits_names.py", "tests/script/credits_scenes.py", "tests/script/menu_scripts.py", "tests/script/script_calls.py", "tests/world/made_cameras.py"], needs=["MSR_CODE_BIN"])
