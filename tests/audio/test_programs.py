"""The sound's test programs. None opens a sound device."""
from harness.program import program

program("mixer", target="mixer_test")
program("sound_player", target="sound_player_probe", script="tests/audio/sound_player.py", files=["tests/audio/cwav.py", "tests/harness/original.py"],
        needs=["MSR_CODE_BIN"])
program("wave_files", target="wave_files_probe", script="tests/audio/wave_files.py", files=["tests/audio/cwav.py", "tests/harness/original.py"], needs=["MSR_CODE_BIN"])
program("wave_files_real", target="wave_files_probe", script="tests/audio/wave_files.py", arguments=["real"],
        files=["tests/audio/cwav.py", "tests/harness/original.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
