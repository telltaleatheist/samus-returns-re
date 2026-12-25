"""The tests of what a level holds that are programs of their own."""
from harness.program import program

SUB_AREAS = dict(target="sub_areas_probe", script="tests/world/sub_areas.py")
program("sub_areas", **SUB_AREAS, needs=["MSR_CODE_BIN"], files=["tests/harness/original.py"])
program("sub_areas_real", **SUB_AREAS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=["tests/harness/original.py", "tools/packs.py"])
