"""The program and the parts of it that have a test program of their own."""
from harness.program import program

program("sha1", target="sha1_test")
program("script_log", target="script_log_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("controls_page", target="controls_page_test", arguments=["shared/strings.csv"], files=["shared/strings.csv"])
program("open_dump_made_up", target="msr_native", script="tests/app/open_dump.py", arguments=["MadeUpDumps"])
program("open_dump_real", target="msr_native", script="tests/app/open_dump.py", arguments=["RealDump"], needs=["MSR_DUMP"])
program("draws_real_dump", target="msr_native", script="tests/app/open_dump.py", arguments=["RealDrawing"], needs=["MSR_DUMP", "MSR_GPU_TESTS"])
program("first_start", target="first_start_test", script="tests/app/first_start.py", files=["shared/strings.csv", "tests/app/made_up_dump.py"])
program("told_in_box", target="told_in_box_test")
