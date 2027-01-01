#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Builds src/platform/gfx/shaders/ for every system and writes src/platform/gfx/built_shaders.cpp, and built_own_shaders.cpp with what the programs of
their own are made from. docs/renderer.md, "The shaders".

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
OWN_OUT = ROOT / "src/platform/gfx/built_own_shaders.cpp"
CHOICES = 133   # src/platform/gfx/own_programs.h, Kind, has them in the same order
SHADERS = {"flat_vertex": "vs_6_0", "mixing_vertex": "vs_6_0", "masked_mixing_vertex": "vs_6_0", "textured_vertex": "vs_6_0", "standard_vertex": "vs_6_0", "prop_vertex": "vs_6_0", "reflecting_vertex": "vs_6_0",
           "plain_vertex": "vs_6_0", "flowing_vertex": "vs_6_0", "effect_vertex": "vs_6_0",
           "colored_vertex": "vs_6_0", "skylit_vertex": "vs_6_0", "shell_vertex": "vs_6_0", "core_vertex": "vs_6_0", "effect_pair_vertex": "vs_6_0",
           "still_vertex": "vs_6_0", "character_vertex": "vs_6_0", "mirror_vertex": "vs_6_0", "shield_vertex": "vs_6_0", "screened_vertex": "vs_6_0",
           "streaming_vertex": "vs_6_0", "orb_vertex": "vs_6_0", "effect_three_vertex": "vs_6_0", "bubble_vertex": "vs_6_0", "billboard_vertex": "vs_6_0", "trial_vertex": "vs_6_0", "mixed_color": "ps_6_0", "mixed_color_by_distance": "ps_6_0"}


def fingerprint():
    sources = b"".join(f.name.encode() + f.read_bytes().replace(b"\r\n", b"\n") for f in sorted(SOURCES.iterdir()))
    return hashlib.sha256(sources + repr(SHADERS).encode() + own_choices().encode()).hexdigest()[:32]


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


def own_choices():
    """What choices.hlsli takes its answers from, each a number that the game gives as it runs."""
    c = [f"choice_{i}" for i in range(CHOICES)]
    four = lambda at: f"int4({', '.join(c[at:at + 4])})"
    lines = [f"static const int4 {name}[6] = {{{', '.join(four(at + 4 * i) for i in range(6))}}};"
             for name, at in (("own_color_from", 0), ("own_color_part", 24), ("own_alpha_from", 48), ("own_alpha_part", 72))]
    lines += [f"static const int4 own_keeps_color = {four(96)}, own_keeps_alpha = {four(100)};",
              f"static const int own_stages = {c[104]}, own_reads = {c[105]}, own_alpha_test = {c[109]}, own_fog = {c[110]}, own_lights = {c[111]};",
              f"static const bool own_borders[3] = {{{', '.join(f'{x} != 0' for x in c[106:109])}}}, own_fresnel[2] = {{{c[112]} != 0, {c[113]} != 0}};",
              f"static const int own_tables[3] = {{{', '.join(c[114:117])}}};",
              f"static const float own_points[8] = {{{', '.join(f'float({x})' for x in c[117:125])}}};",
              f"static const bool own_falls_off[8] = {{{', '.join(f'{x} != 0' for x in c[125:133])}}};", ""]
    return "\n".join(lines)


def in_one(name):
    """A source with all that it includes, as Windows' own compiler takes it: without Vulkan's marks, and without comments."""
    text = own_choices() if name == "own_choices.hlsli" else (SOURCES / name).read_text()
    text = re.sub(r'^#include "([^"]+)"$', lambda m: in_one(m[1]), text, flags=re.M)
    text = re.sub(r"\[\[vk::[^\]]*\]\] ?|//.*", "", text)
    return re.sub(r"[ \t]+$|^\n", "", text, flags=re.M)


def build_own(tools, name, folder):
    """The pixel program with every choice a number of its own: constants to be set in Vulkan's form, and not there yet in Metal's."""
    numbers = "".join(f"[[vk::constant_id({i})]] const int choice_{i} = 0;\n" for i in range(CHOICES))
    (folder / "own_choices.hlsli").write_text(numbers + own_choices())
    spirv, metal = folder / "own.spv", folder / "own.metal"
    for command in ([tools / "bin/dxc", "-nologo", "-E", name, "-T", "ps_6_0", "-O3", "-WX", "-Wno-ignored-attributes", "-D", "OWN", "-I", folder, SOURCES / "programs.hlsl", "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", spirv],
                    [tools / "bin/spirv-val", "--target-env", "vulkan1.0", spirv],
                    [tools / "bin/spirv-cross", spirv, "--msl", "--msl-version", "20100", "--msl-decoration-binding", "--output", metal]):
        subprocess.run(list(map(str, command)), check=True)
    text, taken_out = re.subn(r"constant int choice_(\d+)_tmp \[\[function_constant\(\1\)\]\];\nconstant int choice_\1 = [^\n]*\n", "", metal.read_text())
    if taken_out != CHOICES:
        sys.exit(f"{name}: {taken_out} choices in Metal's form, not {CHOICES}")
    return {"spirv": spirv.read_bytes(), "msl": text.encode()}


def as_array(name, data):
    return [f"constexpr unsigned char {name}[] = {{", *("    " + "".join(f"{b}," for b in data[i:i + 40]) for i in range(0, len(data), 40)), "};", ""]


def write_own(tools, first):
    lines = [first, '#include "platform/gfx/built_shaders.h"', "", "namespace msr::gfx {", "namespace {", ""]
    for name in ("mixed_color", "mixed_color_by_distance"):
        with tempfile.TemporaryDirectory() as folder:
            for form, data in build_own(tools, name, Path(folder)).items():
                lines += as_array(f"{name}_{form}", data)
    lines += as_array("source", in_one("programs.hlsl").encode())
    both = lambda form: ", ".join(f"{{{n}_{form}, sizeof {n}_{form}}}" for n in ("mixed_color", "mixed_color_by_distance"))
    lines += ["}  // namespace", "", f"const OwnShaders kOwnShaders = {{{{{both('spirv')}}}, {{{both('msl')}}}, {{source, sizeof source}}}};", "", "}  // namespace msr::gfx", ""]
    OWN_OUT.write_text("\n".join(lines))


def main():
    first = f"// Written by tools/build_shaders.py from shaders/ ({fingerprint()}). Don't edit it."
    if "--check" in sys.argv:
        sys.exit(0 if all(o.exists() and o.read_text().splitlines()[0] == first for o in (OUT, OWN_OUT)) else "built_shaders.cpp or built_own_shaders.cpp is older than its sources: run tools/build_shaders.py")
    if not os.environ.get("MSR_SHADER_TOOLS"):
        sys.exit("MSR_SHADER_TOOLS isn't set: the folder that holds bin/dxc, bin/spirv-val and bin/spirv-cross")
    tools = Path(os.environ["MSR_SHADER_TOOLS"])
    lines, rows = [first, '#include "platform/gfx/built_shaders.h"', "", "namespace msr::gfx {", "namespace {", ""], []
    for name, profile in SHADERS.items():
        with tempfile.TemporaryDirectory() as folder:
            forms = build(tools, name, profile, Path(folder))
        for form, data in forms.items():
            lines += as_array(f"{name}_{form}", data)
        rows.append(f'    {{"{name}", ' + ", ".join(f"{{{name}_{f}, sizeof {name}_{f}}}" for f in forms) + "},")
    lines += ["}  // namespace", "", "const BuiltShader kBuiltShaders[] = {", *rows, "};", "const unsigned kBuiltShaderCount = sizeof kBuiltShaders / sizeof kBuiltShaders[0];",
              "", "}  // namespace msr::gfx", ""]
    OUT.write_text("\n".join(lines))
    write_own(tools, first)


if __name__ == "__main__":
    main()
