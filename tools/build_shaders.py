#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Builds src/platform/gfx/shaders/ for every system and writes src/platform/gfx/built_shaders.cpp. docs/renderer.md, "The shaders".

MSR_SHADER_TOOLS is the folder that holds bin/dxc, bin/spirv-val and bin/spirv-cross. --check only says whether the file is up to date."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ROOT / "src/platform/gfx/shaders"
OUT = ROOT / "src/platform/gfx/built_shaders.cpp"
SHADERS = {"flat_vertex": "vs_6_0", "mixing_vertex": "vs_6_0", "masked_mixing_vertex": "vs_6_0", "textured_vertex": "vs_6_0", "standard_vertex": "vs_6_0", "prop_vertex": "vs_6_0", "reflecting_vertex": "vs_6_0",
           "plain_vertex": "vs_6_0", "flowing_vertex": "vs_6_0", "effect_vertex": "vs_6_0",
           "colored_vertex": "vs_6_0", "skylit_vertex": "vs_6_0", "shell_vertex": "vs_6_0", "core_vertex": "vs_6_0", "effect_pair_vertex": "vs_6_0",
           "still_vertex": "vs_6_0", "character_vertex": "vs_6_0", "mirror_vertex": "vs_6_0", "shield_vertex": "vs_6_0", "screened_vertex": "vs_6_0",
           "streaming_vertex": "vs_6_0", "orb_vertex": "vs_6_0", "effect_three_vertex": "vs_6_0", "bubble_vertex": "vs_6_0", "billboard_vertex": "vs_6_0", "trial_vertex": "vs_6_0", "mixed_color": "ps_6_0", "mixed_color_by_distance": "ps_6_0"}


def fingerprint():
    sources = b"".join(f.name.encode() + f.read_bytes().replace(b"\r\n", b"\n") for f in sorted(SOURCES.iterdir()))
    return hashlib.sha256(sources + repr(SHADERS).encode()).hexdigest()[:32]


def unlike_the_others(text):
    """What on the way to SV_Position, in Direct3D's form as dxc writes it out, a graphics card's compiler may work out another way than in the next program."""
    steps = dict(re.findall(r"^  (%[\w.]+) = ([^;\n]*)", text, re.M))
    output = re.search(r'^!\d+ = !\{i32 (\d+), !"SV_Position", i8 9, i8 3,', text, re.M)[1]
    due, seen, found = re.findall(rf"storeOutput\.f32\(i32 5, i32 {output}, i32 0, i8 \d, float (%[\w.]+)", text), set(), []
    if not due:
        return ["no place found"]
    while due:
        step = due.pop()
        if step not in seen and step in steps:
            seen.add(step)
            due += re.findall(r"%[\w.]+", steps[step])
            if " fast " in steps[step] or "@dx.op.dot" in steps[step]:
                found.append(steps[step].strip())
    return found


def build(tools, name, profile, folder):
    def run(tool, *arguments):
        subprocess.run([tools / "bin" / tool, *map(str, arguments)], check=True)

    source, spirv, dxil, metal = SOURCES / "programs.hlsl", folder / "a.spv", folder / "a.dxil", folder / "a.metal"
    common = ["-nologo", "-E", name, "-T", profile, "-O3", "-WX", "-Wno-ignored-attributes", source]
    run("dxc", *common, "-Fo", dxil)
    if profile.startswith("vs"):
        loose = unlike_the_others(subprocess.run([tools / "bin/dxc", "-dumpbin", dxil], check=True, capture_output=True, text=True).stdout)
        if loose:
            sys.exit(f"{name}: Direct3D's form may give another place than the other programs (docs/renderer.md, \"The same place in every program\"): {loose[0]}")
    run("dxc", *common, "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", spirv)
    run("spirv-val", "--target-env", "vulkan1.0", spirv)
    # Without the option it numbers the buffers in the order it meets them.
    run("spirv-cross", spirv, "--msl", "--msl-version", "20100", "--msl-decoration-binding", "--output", metal)
    return {"spirv": spirv.read_bytes(), "dxil": dxil.read_bytes(), "msl": metal.read_bytes() + b"\0"}


def main():
    first = f"// Written by tools/build_shaders.py from shaders/ ({fingerprint()}). Don't edit it."
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text().splitlines()[0] == first else "built_shaders.cpp is older than its sources: run tools/build_shaders.py")
    if not os.environ.get("MSR_SHADER_TOOLS"):
        sys.exit("MSR_SHADER_TOOLS isn't set: the folder that holds bin/dxc, bin/spirv-val and bin/spirv-cross")
    tools = Path(os.environ["MSR_SHADER_TOOLS"])
    lines, rows = [first, '#include "platform/gfx/built_shaders.h"', "", "namespace msr::gfx {", "namespace {", ""], []
    for name, profile in SHADERS.items():
        with tempfile.TemporaryDirectory() as folder:
            forms = build(tools, name, profile, Path(folder))
        for form, data in forms.items():
            lines.append(f"constexpr unsigned char {name}_{form}[] = {{")
            lines += ["    " + "".join(f"{b}," for b in data[i:i + 40]) for i in range(0, len(data), 40)]
            lines += ["};", ""]
        rows.append(f'    {{"{name}", ' + ", ".join(f"{{{name}_{f}, sizeof {name}_{f}}}" for f in forms) + "},")
    lines += ["}  // namespace", "", "const BuiltShader kBuiltShaders[] = {", *rows, "};", "const unsigned kBuiltShaderCount = sizeof kBuiltShaders / sizeof kBuiltShaders[0];",
              "", "}  // namespace msr::gfx", ""]
    OUT.write_text("\n".join(lines))


if __name__ == "__main__":
    main()
