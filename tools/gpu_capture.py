#!/usr/bin/env python3
"""What the original sends the 3DS's graphics chip in a frame, and which of the chip's features it uses (docs/graphics.md).

    gpu_capture.py save OUT [--frames 2] [--port 24789]   from an emulator that is already running (docs/emulator.md)
    gpu_capture.py count OUT [--frame 1]

`save` needs ALBW_TOOLS, the folder of A Link Between Worlds' emu_probe.py. What it writes to OUT is the game's: it never goes into git.
"""
import argparse
import collections
import json
import os
import struct
import sys
from pathlib import Path

REQUEST = 0x1AE170   # every request to the graphics chip is put in its queue here; r1 = its 32 bytes
PRESENT = 0x156450   # once a frame
LIST, FILL, COPY, BYTE_COPY = 1, 2, 3, 4
STAGES = (0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8)   # the combiner's six
DRAWS = (0x22E, 0x22F)


def commands(data):
    """(register, value, bytes written as a mask) for every write in a command list."""
    w = struct.unpack("<%dI" % (len(data) // 4), data[:len(data) // 4 * 4])
    i = 0
    while i + 1 < len(w):
        value, head = w[i], w[i + 1]
        more = head >> 20 & 0x7FF
        values = (value,) + w[i + 2:i + 2 + more]
        i += 2 + more
        i += i & 1
        for k, x in enumerate(values):
            yield (head & 0xFFFF) + (k if head >> 31 else 0), x, head >> 16 & 15


def save(args):
    sys.dont_write_bytecode = True
    sys.path.insert(0, os.environ["ALBW_TOOLS"])
    from emu_probe import Gdb

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    gdb = Gdb(args.port, timeout=60, connect_for=30)
    gdb.ask("?")
    for a in (REQUEST, PRESENT):
        gdb.set_break(a)
    log, frame, over = [], 0, None
    while True:
        gdb.resume(over)
        regs = gdb.registers()
        over = regs["r15"] if regs["r15"] in (REQUEST, PRESENT) else None
        if over == PRESENT:
            frame += 1
            if frame > args.frames:
                break
        elif over == REQUEST and frame:   # whole frames only
            words = struct.unpack("<8I", gdb.read(regs["r1"], 32))
            entry = {"frame": frame, "kind": words[0] & 0xFF, "words": words}
            if entry["kind"] == LIST:
                entry["file"] = "f%d_%03d.bin" % (frame, len(log))
                (out / entry["file"]).write_bytes(gdb.read(words[1], words[2]))
            log.append(entry)
    for a in (REQUEST, PRESENT):
        gdb.clear_break(a)
    gdb.ask("D")   # the game runs on
    (out / "requests.json").write_text(json.dumps(log))
    print(len(log), "requests in", args.frames, "frames")


def count(args):
    out = Path(args.out)
    requests = [e for e in json.loads((out / "requests.json").read_text()) if e["frame"] == args.frame]
    state, seen = {}, collections.defaultdict(collections.Counter)
    code, setups, partial, writes, draws = [], set(), collections.Counter(), 0, 0
    for e in requests:
        seen["requests"][{LIST: "list", FILL: "fill", COPY: "copy", BYTE_COPY: "byte copy"}.get(e["kind"], "other")] += 1
        if e["kind"] != LIST:
            continue
        for reg, x, mask in commands((out / e["file"]).read_bytes()):
            writes += 1
            m = sum(0xFF << 8 * b for b in range(4) if mask >> b & 1)
            state[reg] = state.get(reg, 0) & ~m | x & m
            if mask != 15:
                partial["%03X" % reg] += 1
            if reg == 0x2CB:
                code = []
            elif 0x2CC <= reg <= 0x2D3:
                code.append(x)
            if reg not in DRAWS:
                continue
            draws += 1
            g = lambda r: state.get(r, 0)
            sources, used = set(), 0
            for s in STAGES:
                a, op = g(s), g(s + 2)
                if a & 15 == 15 and a >> 16 & 15 == 15 and op == 0:
                    continue   # passes the stage before on
                used += 1
                seen["color op"][op & 15] += 1
                for part, o in ((a, op & 15), (a >> 16, op >> 16 & 15)):
                    sources.update(part >> 4 * k & 15 for k in range(1 if o == 0 else 3 if o in (4, 8, 9) else 2))
            setups.add(tuple(g(s + i) for s in STAGES for i in (0, 1, 2, 4)) + (g(0xE0) >> 8 & 0xFF,))
            seen["combiner stages"][used] += 1
            seen["lighting used"]["highlights too" if 2 in sources else "color only" if 1 in sources else "no"] += 1
            if sources & {1, 2}:
                seen["lights"][(g(0x1C2) & 7) + 1] += 1
                seen["bump map"][g(0x1C3) >> 28 & 3] += 1
            seen["vertex program"]["%d words, %08X" % (len(code), hash(tuple(code)) & 0xFFFFFFFF)] += 1
            seen["geometry program"][g(0x229) & 3] += 1
            for u, (f, p) in enumerate(((0x8E, 0x83), (0x96, 0x93), (0x9E, 0x9B))):
                if g(0x80) >> u & 1:
                    seen["texture format"][g(f) & 15] += 1
                    seen["texture wrap"][g(p) >> 12 & 7, g(p) >> 8 & 7] += 1
                    seen["smallest size used"][g((0x84, 0x94, 0x9C)[u]) >> 16 & 15] += 1
            seen["texture kind, unit 0"][g(0x83) >> 28 & 7 if g(0x80) & 1 else "-"] += 1
            seen["fog"][g(0xE0) & 7] += 1
            seen["blend"]["%08X" % g(0x101) if g(0x100) >> 8 & 1 else "logic"] += 1
            seen["alpha test"][g(0x104) & 1] += 1
            seen["stencil test"][g(0x105) & 1] += 1
            seen["depth test, compare, write"][g(0x107) & 1, g(0x107) >> 4 & 7, g(0x107) >> 12 & 1] += 1
            seen["cull"][g(0x40) & 3] += 1
            seen["shadow written"][int(g(0x100) & 3 == 3)] += 1
            seen["color buffer"]["%X" % (g(0x11D) * 8)] += 1
    print(draws, "draws,", writes, "register writes,", len(state), "registers,", len(setups), "combiner setups")
    for name, what in seen.items():
        print("  %s: %s" % (name, ", ".join("%s x%d" % kv for kv in what.most_common())))
    print("  written in part:", ", ".join("%s x%d" % kv for kv in partial.most_common()))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="what", required=True)
    p = sub.add_parser("save")
    p.add_argument("out")
    p.add_argument("--frames", type=int, default=2)
    p.add_argument("--port", type=int, default=24789)
    p.set_defaults(run=save)
    p = sub.add_parser("count")
    p.add_argument("out")
    p.add_argument("--frame", type=int, default=1)
    p.set_defaults(run=count)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
