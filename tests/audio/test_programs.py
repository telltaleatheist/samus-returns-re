"""The sound's test programs. None opens a sound device but sound_output, and that one SDL's dummy, which plays nothing."""
from harness.program import program

program("mixer", target="mixer_test")
program("step_sound", target="step_sound_test")
program("sound_output", target="sound_output_test")
program("heard_in_play", target="heard_in_play_probe", needs=["MSR_DUMP"])
program("samus_heard_in_play", target="samus_heard_in_play_probe", needs=["MSR_DUMP"])
program("under_water_in_play", target="under_water_in_play_probe", needs=["MSR_DUMP"])
program("sound_player", target="sound_player_probe", script="tests/audio/sound_player.py", files=["tests/audio/cwav.py", "tests/harness/original.py"],
        needs=["MSR_CODE_BIN"])
program("wave_files", target="wave_files_probe", script="tests/audio/wave_files.py", files=["tests/audio/cwav.py", "tests/harness/original.py"], needs=["MSR_CODE_BIN"])
program("wave_files_real", target="wave_files_probe", script="tests/audio/wave_files.py", arguments=["real"],
        files=["tests/audio/cwav.py", "tests/harness/original.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("music", target="music_probe", script="tests/audio/music.py", files=["tests/audio/cwav.py", "tests/audio/sound_player.py", "tests/harness/original.py"],
        needs=["MSR_CODE_BIN"])
program("level_music_in_play", target="level_music_in_play_probe", needs=["MSR_DUMP"])
program("surroundings_in_play", target="surroundings_in_play_probe", needs=["MSR_DUMP"])
program("surroundings_of_area1_in_play", target="surroundings_in_play_probe", arguments=["s010_area1"], needs=["MSR_DUMP"])
program("surroundings_of_area2_in_play", target="surroundings_in_play_probe", arguments=["s020_area2"], needs=["MSR_DUMP"])
program("scene_sounds_in_play", target="scene_sounds_in_play_probe", needs=["MSR_DUMP"])
program("other_scenes_in_play", target="scene_sounds_in_play_probe", arguments=["others"], needs=["MSR_DUMP"])
program("scenes_skipped_in_play", target="scene_sounds_in_play_probe", arguments=["skipped"], needs=["MSR_DUMP"])
program("scenes_passed_over_in_play", target="scene_sounds_in_play_probe", arguments=["passed-over"], needs=["MSR_DUMP"])
program("level_music", target="level_music_probe", script="tests/audio/level_music.py", files=["tests/audio/music.py", "tests/audio/cwav.py", "tests/audio/sound_player.py", "tests/harness/original.py"],
        needs=["MSR_CODE_BIN"])
program("music_loop", target="music_loop_probe", needs=["MSR_DUMP"])
