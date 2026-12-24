"""The game's Lua, ours beside the original's (docs/lua.md)."""
from harness.program import program
from harness.native import ROOT

SCRIPTS = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "tests/lua").glob("*.lua"))
TOOLS = ["tools/lua_diff.py", "tools/packs.py", "docs/lua-map.tsv"]

program("lua_scripts", target="lua_probe", script="tests/lua/compare.py", arguments=["scripts"],
        files=TOOLS + SCRIPTS, needs=["MSR_CODE_BIN"], x86_64="tests/lua/both.py")
program("lua_suite", target="lua_probe", script="tests/lua/compare.py", arguments=["suite"],
        files=TOOLS, needs=["MSR_CODE_BIN", "MSR_LUA_TESTS"], x86_64="tests/lua/both.py")
program("lua_shipped", target="lua_probe", script="tests/lua/compare.py", arguments=["shipped"],
        files=["tools/packs.py"], needs=["MSR_DUMP"])
