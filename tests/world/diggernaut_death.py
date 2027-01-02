#!/usr/bin/env python3
"""What follows the death of the Diggernaut, ours (src/game/world/diggernaut_death.cpp) against the original's: the look of its head as it loses an arm, and its flash (event 70); the events of its last scene, 141, 189, 190, 191, 225 and 243 (0x3DB64C), its wreck that falls apart when a power bomb goes off (0x3DA914),
and how its wall is as the level begins (0x4438F0), by what the level remembers. Whether the wall, its parts, she and the Power Bomb are there, her place and the layers of the wall's colliders are drawn.
Stood in for: as in `diggernaut_ai`, and her buttons (0x145164), a change into Samus (0x1A52D8), a point of the level (0x59D3D8), how she is turned and put there (0x1D7200, 0x1D73E0), what the level remembers (0x1DB19C, 0x1C5428, 0x1D1240, 0x1D1230),
a collider that goes (0x35F6B4), and what the wall plays and at what time (0x1D83EC, 0x351C10). The shake as it falls apart (0x257D00) is only looked at in the original, as there is no camera here.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import itertools
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_ai  # noqa: E402
from diggernaut_ai import WALL, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402
from unicorn import arm_const  # noqa: E402

NAMES = {0x73362C: "spawn", 0x7335B0: "C01_Head_Ch", 0x7335B4: "C02_HeadCore_Ch", 0x7335B8: "C01_HeadBroken_Ch", 0x708B88: "relaxshot", 0x7336AC: "collisionfall", 0x7336B0: "disassembling", 0x7336B8: "MANIC_MINER_BOT_DISASSEMBLY", 0x7336BC: "manicMinerDead", 0x7336C0: "manicMinerDisassembled", 0x7336C4: "disassembly", 0x744928: "demolish", 0x74492C: "collisionfall",
         0x744930: "manicMinerDead", 0x744934: "manicMinerDisassembled", 0x744938: "disassembly"}
NOTES = "manicMinerDead", "manicMinerDisassembled"
WRECK = "manicminerarm", "collisionfall", "manicminerarm", "other"      # its colliders
HEADS = "C01_Head_Ch", "C01_HeadBroken_Ch", "C02_HeadCore_Ch"
KINDS = "8d", "bd", "be", "bf", "e1", "f3", "apart", "entered"
STEPS = 0x7330                                       # a function of a table, beside those of diggernaut_ring
found = collections.Counter()
end = {}


def s0():
    return uc.reg_read(arm_const.UC_ARM_REG_S0)


def start():
    by = {end["wall_plays"]: " by the wreck", end["item_plays"]: " by the item", end["she_plays"]: " by her"}.get(guest.arg(0), "")
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2)}{by}")
    return 1


def ignores():
    if guest.arg(1) != guest.arg(2):
        raise SystemExit("her buttons, but she isn't stopped")
    end["ignores"] = guest.arg(1)
    return 0


def asks():
    end["asks"] = [1, guest.arg(1), guest.arg(2), guest.arg(3), word(uc.reg_read(arm_const.UC_ARM_REG_SP) + 4)]
    return 0


def faces():
    end["order"].append(("faces", guest.arg(0), guest.arg(1) - end["point"]))
    return 0


def put_at():
    end["order"].append(("put", guest.arg(0), guest.arg(1) - end["point"], guest.arg(2)))
    return 0


def shakes():
    if (guest.said(guest.arg(1)), [real(uc.reg_read(getattr(arm_const, f"UC_ARM_REG_S{i}"))) for i in range(3)]) != ("MANIC_MINER_BOT_DISASSEMBLY", [0, 1, 0]):
        raise SystemExit("another shake")
    found["shakes"] += 1
    return 0


def keeps():
    end["notes"][guest.said(guest.arg(2))] = 1 + byte(guest.arg(3))
    return 0


def sets_time():
    if guest.arg(1):
        raise SystemExit("what it passes over is told")
    end["time"] = s0()
    return 0


def reads():
    uc.mem_write(guest.arg(1), bytes([end["asked"] == 2]))
    return 1


def seeks():
    end["asked"] = guest.arg(1)                      # where it is kept: here what it is
    return 0


def its_name():
    guest.put(guest.arg(0), word(0x7049F8))
    return guest.arg(0)


def part_shown():
    end["shown"][guest.said(guest.arg(1))] = guest.arg(2)
    return 0


def flashes():
    assert not guest.arg(1) and not uc.reg_read(arm_const.UC_ARM_REG_S1)
    end["flash"] = s0()
    return 0


def goes():
    """The last takes its place, which `who_is_told` has."""
    name, left = guest.said(guest.arg(1)), end["left"]
    at = next((i for i, each in enumerate(left) if each[0] == name), None)
    if at is not None:
        left[at] = left[-1]
        left.pop()
        end["gone"].add(name)
    return 0


STANDS = {0x1E1FF8: start, 0x145164: ignores, 0x1A52D8: asks, 0x59D3D8: lambda: end["point"], 0x1D7200: faces, 0x1D73E0: put_at, 0x257D00: shakes, 0x1DB19C: keeps, 0x1D9F34: its_name, 0x258084: lambda: 0,
          0x3A8288: part_shown, 0x26694C: flashes, 0x35F6B4: goes, 0x1D83EC: lambda: end["action"] if guest.arg(0) == end["wall_plays"] and guest.said(guest.arg(1)) == "FullBody" else 0, 0x351C10: sets_time,
          0x1C5428: lambda: end["section"], 0x1D1240: seeks, 0x1D1230: reads, 0x1B9B64: lambda: end.update(item=guest.arg(1)) or 0, STEPS: lambda: out.append(f"steps {s0():x}") or 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(diggernaut_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())

    def end(self, what, dead, apart, there, controller, plays, collides, has_action, seconds, *more):
        layers, (she, she_plays), point, (has_item,) = more[:4], more[4:6], more[6:12], more[12:]
        wreck, part, parts, rows, her, item = room(0x200), room(0x34), room(0x94), room(0x1C * len(WRECK)), room(0x200), room(0x200)
        end.update(wall_plays=room(0x20), item_plays=room(0x20), she_plays=room(0x20), point=room(0x2C), action=room(0x20) if has_action else 0, time=bits(-5.0), notes=dict(zip(NOTES, (dead, apart))), gone=set(), order=[], item=0,
                   ignores=int(what == "be"), asks=[0] * 5, asked=0, section=room(0x80))
        now["target"], now["things"]["LE_ManicMinerWall"], now["parts"] = her if she else 0, wreck if there else 0, {(wreck, "WALLCONTROLLER"): part} if controller else {}
        now["is"][part] = (WALL,)
        guest.put(part + 8, wreck)
        guest.put(wreck + 0x15C, end["wall_plays"] if plays else 0)
        guest.put(wreck + 0x1A0, parts if collides else 0)
        guest.put(parts + 8, wreck)
        guest.put(parts + 0x30, rows, len(WRECK))
        bodies = [room(0x90) for _ in WRECK]
        end["left"] = list(zip(WRECK, bodies))
        for i, (name, body) in enumerate(zip(WRECK, bodies)):
            guest.new_name(rows + 0x1C * i, name.encode())
            guest.put(rows + 0x1C * i + 0x18, body)
            guest.put(body + 8, parts)
            guest.put(body + 0x88, layers[i])
        if has_action:
            guest.put(end["action"] + 0x10, seconds)
        kept = [(word(word(at) + 0x10), value) for at, value in ((0x744930, dead), (0x744934, apart)) if value]
        guest.put(notes := room(0x18), *(each for key, value in kept for each in (key, value, ord("b"))))
        guest.put(end["section"] + 4, notes, len(kept))
        guest.put(her + 0x60, self.level)
        guest.put(her + 0x154, room(4) if she == 1 else 0)
        guest.put(her + 0x13C, buttons := room(4))
        guest.put(her + 0x15C, end["she_plays"] if she_plays else 0)
        guest.put(end["point"] + 0x14, *point)
        guest.put(steps := room(0x60), 0)
        guest.put(steps + 0x54, STEPS)
        guest.put(end["item_plays"], steps)
        guest.put(item + 0x15C, end["item_plays"] if has_item == 2 else 0)
        guest.put(handle := room(0xC), 0, 2, item)
        guest.put(self.its + 0xBEC, handle if has_item else 0)
        guest.put(turns := room(0x98), 0)
        guest.put(boss := room(0xC), 0, 2, self.entity)
        guest.put(turns + 0x90, boss)
        guest.put(0x76F228, turns)
        guest.put(0x76F314, guest.GAME)
        if what == "apart":
            guest.call(0x3DA914, self.its)
        elif what == "entered":
            guest.call(0x4438F0, part)
        else:
            guest.call(0x3DB64C, self.its, int(what, 16), 0)
        if end["order"] not in ([], [("faces", her, 0x20), ("put", her, 0x14, 0)]):
            raise SystemExit(f"she is put there in another way: {end['order']}")
        handle = word(part + 0x30)
        out.append(f"end {end['notes'][NOTES[0]]} {end['notes'][NOTES[1]]} machine {int(handle != 0 and word(handle + 8) == self.entity)} boss {int(word(turns + 0x90) != 0)} ignores {end['ignores']} there {int(end['order'] != [])} "
                   f"asks {' '.join(map(str, end['asks']))} item {end['item']} time {end['time']:x} layers" + "".join(f" {name} {word(each + 0x88) & 0xFFFF:x}" for name, each in end["left"]))
        done = [each for each in out if not each.startswith("faces")]   # `alpha_ai` notes that too
        out.clear()
        return done

    def broken(self, left, right, model, effects, seconds):
        """Its action has the head look as what is left of its arms, and it flashes."""
        life = room(0x100)
        guest.put(life + 0x28, its := room(0x80))
        guest.put(its + 0x64, seconds)
        uc.mem_write(self.its + 0xB1C, bytes([left, right]))
        for offset, value in ((0x138, life), (0x160, room(0x10) if model else 0), (0x194, room(0x10) if effects else 0)):
            guest.put(self.entity + offset, value)
        end.update(shown=dict(zip(HEADS, (1, 0, 0))), flash=0)
        guest.call(0x3DB64C, self.its, 70, 0)
        for offset in (0x138, 0x160, 0x194):
            guest.put(self.entity + offset, 0)
        uc.mem_write(self.its + 0xB1C, bytes(2))
        out.clear()
        return [f"broken {' '.join(str(each) for each in end['shown'].values())} flashes {end['flash']:x}"]


def main():
    rng = random.Random("diggernaut_death")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    a = rng.choice
    count = 0
    for _ in range(20):
        theirs = Original()
        send("new")
        for _ in range(100):
            what = a(KINDS)
            line = (what, a((0, 1, 2, 2)), a((0, 0, 1, 2)), a((0, 1, 1, 1, 1)), *(a((0, 1, 1, 1)) for _ in range(3)), a((0, 1, 1)), bits(a((0.5, 1.7, 3.3))), *(a((0, 1, 0x80, 0x81, 0x100, 0x181)) for _ in WRECK),
                    a((0, 1, 1, 2, 2)), a((0, 1, 1)), *(bits(rng.uniform(-900, 900)) for _ in range(3)), *(bits(a((0, 1.5707964, -1.5707964, 0.5))) for _ in range(3)), a((0, 1, 2, 2)))
            wanted, got = theirs.end(*line), send("end", *line)
            count += 1
            found.update((what, *(each.split()[1] for each in wanted if each.startswith("plays"))))
            found.update([f"{what} {'asks' if end['asks'][0] else ''}{'there' if end['order'] else ''}{'gone' if end['gone'] else ''}{'time' if end['time'] != bits(-5.0) else ''}"])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
        for left, right, model, effects in itertools.product((0, 1), repeat=4):
            line = left, right, model, effects, bits(a((0.15, 0.4)))
            wanted, got = theirs.broken(*line), send("broken", *line)
            count += 1
            if wanted != got:
                raise SystemExit(f"broken {line}\n  original {wanted}\n  ours     {got}")
    for case in (*KINDS, "shakes", "spawn", "relaxshot", "demolish", "disassembling", "disassembly", "bf asksthere", "bf there", "f3 gone", "entered time"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['shakes']} wrecks fell apart, she was put in her place {found['bf asksthere'] + found['bf there']} times")


if __name__ == "__main__":
    main()
