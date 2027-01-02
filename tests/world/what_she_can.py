#!/usr/bin/env python3
"""What Samus can do, ours against the original's. Her abilities: how one becomes hers by her actor file's "AddAbility" (0x309B9C with 0x3004B8), by its name (0x1C84BC), that each hears that her part has gone to another
entity (0x304884) and that her level turned her off (0x308418), and the effect on her in an ability's color (0x309588). And whether START may open the pause menu (0x24FB80). src/game/world/ability_component.cpp,
ability.cpp, src/game/menus/ingame_menu_pause.cpp; docs/abilities.md, docs/menus.md.

Stood in for: what each ability does by itself and how one is made (0x1E15D8), the text that it is called with (0x1D1054), what is called on any other part (0x249A14), her weakness (0x307788), effects (0x26A488, 0x1C5C40, 0x17FF4C), colors, the camera (0x1802CC,
0x1826E8), the player (0x1A5654), and whether her action says something (0x1ED38C).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from arachnus import bits, guest, out, room, row, say, stand_in, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

LENGTHS = {0x309B9C: 172, 0x3004B8: 332, 0x1C84BC: 132, 0x304884: 80, 0x308418: 80, 0x309588: 280, 0x24FB80: 512}
KINDS = {0x70E3BC: "ScanningPulse", 0x70E3D4: "EnergyShield", 0x70E3EC: "EnergyWave", 0x70E404: "PhaseDisplacement"}
OWN = ("first", "second", "third")
HOOKS = [guest.RETURN + 0x900 + 4 * i for i in range(24)]
CLASS, OF_KIND, DELETES, BEGINS, PLAYS, LEFT, TAKES, COLOR, RENEWS, SCENE, MATERIALS, MIXES, PAUSED, CONTROLLER, MAKES = HOOKS[:15]
TRANSITION = 0x799AFC
NEVER = {
    0x1C84E8: "no ability is asked for by an empty name",
    (0x300520, 0x3005D4): "the table of classes is there, it has all four, and each is an ability",
    0x3095E4: "its callers hand in themselves",
    0x309650: "the effect has materials",
    0x24FC94: "who plays has actions",
    (0x24FCBC, 0x24FD30): "the queue of the game's own tutorials, which ours doesn't have (docs/menus.md)",
    0x24FD34: "who mustn't is out before",
}
state = {}


class Original:
    def __init__(self):
        guest.begin()
        for at, text in {0x707D58: "AddAbility", 0x70E1C4: "specialab", 0x7085C0: "Ignore Start Button", **KINDS}.items():
            guest.new_name(at, text.encode())
        self.names = {}
        self.entity, self.part, self.fx, self.effect, self.mode, self.input, self.life, self.animation, self.cutscenes, self.take, self.text, self.queue, self.camera = (
            room(each) for each in (0x1C8, 0xD4, 0x10, 0x30, 0x70, 0x40, 0x90, 0x40, 0xC70, 0x100, 0x10, 0x40, 0x50))
        guest.put(0x76F230, room(0x58))
        guest.put(0x76F320, self.cutscenes)
        guest.put(0x76F220, self.queue)
        guest.put(self.part + 8, self.entity)
        for thing, each in ((self.part, {0x34: RENEWS}), (self.effect, {0x4C: SCENE, 0x6C: MIXES, 0x7C: MATERIALS}), (self.mode, {0x28: PAUSED}), (self.camera, {8: CONTROLLER})):
            guest.put(thing, table := room(0x100))
            for at, its in each.items():
                guest.put(table + at, its)
        self.table = room(0x100)
        for at, its in {4: DELETES, 8: OF_KIND, 0x14: BEGINS, 0x20: PLAYS, 0x28: LEFT, 0x30: TAKES, 0x50: COLOR}.items():
            guest.put(self.table + at, its)
        self.record = room(0x10)
        guest.put(self.record + 8, MAKES)
        for at, its in {
            0x1E15D8: self.finds_class, OF_KIND: lambda: self.record, 0x12BBC0: lambda: 0, 0x1D28A0: lambda: 1, DELETES: lambda: 0, BEGINS: self.begins, MAKES: self.makes, COLOR: self.color,
            PLAYS: lambda: say(f"{self.named(guest.arg(0))} begins to play"), LEFT: lambda: say(f"{self.named(guest.arg(0))} left"), TAKES: self.takes, RENEWS: lambda: state.update(order=3) or 0,
            0x249A14: lambda: 2 if guest.arg(0) == self.part else 9, 0x1D1054: self.reads, 0x307788: self.weakness, 0x26A488: lambda: self.effect if guest.said(guest.arg(1)) == state["effect"] else 0, 0x5A4228: lambda: int(guest.arg(1) == 6), 0x1C5C40: self.turns,
            0x17FF4C: self.emits, SCENE: lambda: state.update(scene=guest.arg(1)) or 0, MATERIALS: lambda: 3, MIXES: self.mixes, PAUSED: lambda: state["paused"], 0x1802CC: lambda: state["eyes"],
            0x1826E8: lambda: self.camera if state["first"] else 0, CONTROLLER: lambda: TRANSITION if state["first"] == 3 else 0x100, 0x1A5654: lambda: self.entity if state["player"] else 0,
            0x1ED38C: lambda: int(guest.said(guest.arg(1)) == "Ignore Start Button" and state["ignores"]), 0x185948: lambda: TRANSITION}.items():
            stand_in(at, its)

    def reads(self):
        uc.mem_write(guest.arg(2), state["name"].encode() + b"\0")
        return 1

    def named(self, its):
        return guest.said(word(its + 0x48))

    def finds_class(self):
        state["class"] = guest.text_at(word(guest.arg(1))).decode()
        return self.record

    def ability(self, name):
        guest.put(its := room(0x140), self.table)
        guest.put(kind := room(4), 0)
        guest.put(its + 0x48, kind)
        guest.new_name(kind, name.encode())
        return its

    def makes(self):
        guest.put(its := room(0x140), self.table)
        return its

    def begins(self):
        if guest.arg(1) != self.part:
            raise SystemExit("it becomes another's")
        guest.put(guest.arg(0) + 0x48, guest.arg(2))
        return 0

    def takes(self):
        name = self.named(guest.arg(0))
        if name in OWN:
            return say(f"{name} takes them", 1)
        return int(name in ("ScanningPulse", "EnergyWave") and state["more"])

    def weakness(self):
        if guest.arg(1) or guest.arg(0) != self.part:
            raise SystemExit("she is weak")
        return 0

    def turns(self):
        if guest.said(guest.arg(1)) != "specialab" or guest.arg(2) != 1 or guest.arg(3) != 1:
            raise SystemExit("her effect is turned on otherwise")
        return say("begins anew")

    def emits(self):
        if guest.arg(2) != 1 or guest.arg(3):
            raise SystemExit("her effect ends")
        return 0

    def color(self):
        guest.put(guest.arg(1), *state["color"])
        return 0

    def mixes(self):
        if guest.arg(1) != state["mixed"] or guest.arg(2):
            raise SystemExit("other colors are mixed")
        state["mixed"] += 1
        if guest.arg(1) == 0:
            say("color 0 " + row(guest.words(guest.arg(3), 4)))
        return 0

    def do(self, what, *given):
        entity, part = self.entity, self.part
        if what in ("hers", "calls"):
            count, *rest = given
            guest.put(part + 0x30, lists := room(0x20), count, 8, 4, 0, guest.ALLOCATOR)
            guest.put(lists, *(self.ability(name) for name in OWN[:count]))
        if what == "hers":
            how, *name = rest
            if how == 0:
                state["order"] = 9
                guest.call(0x304884, part, 0)
                out.append(f"order {state['order']}")
            elif how == 1:
                guest.call(0x308418, part, room(4))
            else:
                guest.new_name(at := room(4), name[0].encode())
                guest.call(0x1C84BC, part, at)
                found = uc.reg_read(guest.R[0])
                out.append(f"finds {self.named(found) if found else '-'}")
        elif what == "calls":
            adds, name = rest
            guest.put(call := room(0x34), 0, 0)
            guest.new_name(call + 4, b"AddAbility" if adds else b"SetAbilityUnlocked")
            state.update(name=name, more=0, **{"class": ""})
            guest.call(0x309B9C, part, call)
            out.append(f"answers {uc.reg_read(guest.R[0])}")
            has = [self.named(its) for its in guest.words(word(part + 0x30), word(part + 0x34))] if word(part + 0x34) else []
            out.append(" ".join(["has", *has]))
            if state["class"] not in ("", "CAbility" + (has or [""])[-1]):
                raise SystemExit(f"{name} is a {state['class']}")
        elif what == "shows":
            there, particles, *color = given
            guest.put(entity + 0x194, self.fx)
            guest.put(self.effect + 8, (6 if particles else 5) << 24 | 0x9F001)
            state.update(effect={0: "", 1: "specialab", 2: "other"}[there], color=color, mixed=0, scene=1)
            guest.call(0x309588, part, self.ability("first"))
            shown = uc.reg_read(guest.R[0])
            if state["mixed"] != (3 if shown else 0):
                raise SystemExit("not all of its materials get the color")
            out.append(f"shows {int(bool(shown))}" + f" on {int(bool(shown))} with the scene {state['scene']}" * bool(there))
        elif what == "opens":
            paused, eyes, waits, fading, is_out, player, hears, enabled, on, waiting, grouped, lives, alive, ignores, plays = given
            state.update(paused=paused, eyes=int(eyes > 0), first=eyes if eyes > 1 else 0, player=player, ignores=ignores)
            fade = guest.GAME + 0x75C
            guest.put(fade, rectangle := room(0x120))
            uc.mem_write(fade + 5, bytes([waits]))
            uc.mem_write(rectangle + 0xE4, bytes([fading]))
            uc.mem_write(fade + 0x24, bytes([is_out]))
            guest.put(entity + 0x13C, self.input if hears else 0)
            guest.put(self.input + 8, entity)
            uc.mem_write(self.input + 0x18, bytes([enabled]))
            uc.mem_write(entity + 0x1C4, bytes([on]))
            uc.mem_write(entity + 0x120, bytes([waiting]))
            guest.put(entity + 0x60, self.camera if grouped else 0)
            guest.put(entity + 0x130, self.life if lives else 0)
            uc.mem_write(self.life + 0x51, bytes([alive]))
            guest.put(entity + 0x15C, self.animation)
            # One that plays is known by its take, by a text, or from its launch until it begins (+0xC61: 0x162B08, 0x182768), also when there is no take yet.
            self.signs = (getattr(self, "signs", 0) + 1) % 5
            guest.put(self.cutscenes, 0 if self.signs == 3 else self.take, 0 if self.signs == 4 else self.text)
            uc.mem_write(self.take + 0xF4, bytes([plays and self.signs == 0]))
            uc.mem_write(self.text, bytes([plays and self.signs == 1]))
            uc.mem_write(self.cutscenes + 0xC61, bytes([plays and self.signs > 1]))
            guest.call(0x24FB80, self.mode)
            out.append(f"opens {uc.reg_read(guest.R[0])}")
        done = list(out)
        out.clear()
        return done


def main():
    rng = random.Random("what_she_can")
    a = rng.choice
    often = lambda chance: int(rng.random() < chance)                      # noqa: E731
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for _ in range(260):
            yield "hers", rng.randrange(4), 0
            yield "hers", rng.randrange(4), 1
            yield "hers", rng.randrange(4), 2, a((*OWN, "fourth"))
            yield "calls", rng.randrange(4), often(0.85), a((*OWN, *KINDS.values(), *KINDS.values(), "fourth"))
            yield "shows", a((0, 1, 1, 1, 2)), often(0.8), *(bits(rng.randrange(256) / 255) for _ in range(4))
        for _ in range(3000):
            yield ("opens", often(0.1), a((0, 1, 2, 2, 2, 3)), often(0.1), often(0.1), often(0.1), often(0.9), often(0.9), often(0.9), often(0.9), often(0.2), often(0.5), often(0.9), a((0, 1, 1, 1, 2)), often(0.1),
                   often(0.3))

    ways = Branches(uc, *((at, at + length) for at, length in LENGTHS.items()))
    count, theirs = 0, Original()
    for line in requests():
        wanted, got = theirs.do(*line), send(*line)
        count += 1
        if wanted != got:
            raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    conditions = ways.check(10, NEVER)
    print(f"{count} requests alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
