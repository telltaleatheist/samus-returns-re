"""The tests of what things bump into that are programs of their own."""
from harness.program import program

COLLIDERS = dict(target="colliders_probe", script="tests/collision/colliders.py")
FILES = ["tests/harness/original.py", "tests/world/sub_areas.py"]
program("colliders", **COLLIDERS, needs=["MSR_CODE_BIN"], files=FILES)
program("colliders_real", **COLLIDERS, arguments=["real"], needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*FILES, "tools/packs.py"])

SPACE = dict(target="space_probe", script="tests/collision/space.py", needs=["MSR_CODE_BIN"], files=[*FILES, "tests/collision/colliders.py"])
program("shape_boxes", **SPACE, arguments=["boxes"])
program("collision_spaces", **SPACE, arguments=["steps"])

LINES = SPACE | dict(script="tests/collision/lines.py", files=[*SPACE["files"], "tests/collision/space.py"])
program("lines_in_space", **LINES, arguments=["drawn"])
program("lines_in_levels", **LINES | dict(needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*LINES["files"], "tools/packs.py"]), arguments=["real"])

SHAPES = LINES | dict(script="tests/collision/shapes.py", files=[*LINES["files"], "tests/collision/lines.py"])
program("shapes_in_space", **SHAPES, arguments=["plain"])
program("turned_boxes", **SHAPES, arguments=["turned"])
program("shapes_and_polygons", **SHAPES, arguments=["polygons"])
program("shapes_in_levels", **SHAPES | dict(needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*SHAPES["files"], "tools/packs.py"]), arguments=["real"])
program("shapes_and_bodies", **SHAPES | dict(target="bodies_probe", script="tests/collision/bodies.py", files=[*SHAPES["files"], "tests/collision/shapes.py"]))
REAL = dict(needs=["MSR_CODE_BIN", "MSR_DUMP"])
program("capsules_in_space", **SHAPES, arguments=["capsules"])
program("samus_in_levels", **SHAPES | REAL | dict(files=[*SHAPES["files"], "tools/packs.py"]), arguments=["samus"])

FINDS = SHAPES | dict(script="tests/collision/finds.py", files=[*SHAPES["files"], "tests/collision/shapes.py"])
program("contacts_found", **FINDS, arguments=["drawn"])
program("contacts_found_in_levels", **FINDS | dict(needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*FINDS["files"], "tools/packs.py"]), arguments=["real"])

WAYS = FINDS | dict(script="tests/collision/ways.py")
program("boxes_on_their_way", **WAYS, arguments=["drawn"])
program("boxes_on_their_way_in_levels", **WAYS | dict(needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*WAYS["files"], "tools/packs.py"]), arguments=["real"])

MOVES = WAYS | dict(script="tests/collision/moves.py", files=[*WAYS["files"], "tests/collision/finds.py", "tests/collision/ways.py"])
program("moves_in_space", **MOVES, arguments=["drawn"])
program("moves_in_levels", **MOVES | dict(needs=["MSR_CODE_BIN", "MSR_DUMP"], files=[*MOVES["files"], "tools/packs.py"]), arguments=["real"])
program("round_shapes_on_their_way", **WAYS, arguments=["round"])
program("turned_boxes_on_their_way", **WAYS, arguments=["turned"])
program("samus_on_her_way_in_levels", **WAYS | REAL | dict(files=[*WAYS["files"], "tools/packs.py"]), arguments=["samus"])
program("samus_moves_in_levels", **MOVES | REAL | dict(files=[*MOVES["files"], "tools/packs.py"]), arguments=["samus"])
