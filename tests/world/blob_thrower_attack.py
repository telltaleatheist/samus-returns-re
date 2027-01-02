#!/usr/bin/env python3
"""When a blob thrower lets a swarm out, ours (src/game/world/blob_thrower_ai.h) against the original's: how it begins (0x3B2EF8), whether the attack may be chosen (0x5BCD2C), with which action (0x5BCDD8), what
comes of it at the action's moment (0x3B34D4, 0x3B30D4, 0x3B2540): the swarm, whose it is and where, or the action's end as long as the thrower isn't whole on the screen; that the Beam Burst makes it twitch
(0x3B2DA8), what it forgets (0x3B25B8), and its attack (0x3B3018, 0x3B3548). Besides, two small ones: a thawed moheek looks for its path again (0x3374F0), and a wallfire's ball decides itself what a hit does
(0x3249FC).

Stood in for: what an AI and a shot do before that, whether any attack may be chosen (0x5E19D4), what is on the screen (0x1BE718), animations, how an actor is made (0x1C8540), and the way of the swarm, which
`blob_thrower` has (0x3B21B4, 0x3B2D08). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arachnus  # noqa: E402
from arachnus import S0, bits, byte, guest, out, real, room, row, say, stand_in, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

BEGINS, MAY, ACTION, SENDS, MAKES, WHERE, BURST, AWAY, TAKES, TAKES_TOO, THAWED, DECIDES = 0x3B2EF8, 0x5BCD2C, 0x5BCDD8, 0x3B34D4, 0x3B30D4, 0x3B2540, 0x3B2DA8, 0x3B25B8, 0x3B3018, 0x3B3548, 0x3374F0, 0x3249FC
LENGTHS = {BEGINS: 268, MAY: 168, ACTION: 80, SENDS: 96, MAKES: 896, WHERE: 112, BURST: 52, THAWED: 60, DECIDES: 88}
NEVER = {0x3B2F38: "its board is there", 0x3B2F50: "a section that isn't there is made", (0x3B3104, 0x3B310C): "its point is looked for when it isn't known", 0x3B31D4: "the list of actors is there",
         (0x3B31E8, 0x3B31F0): "the same", 0x3B3240: "its angles are worked out when they are old", (0x3B3134, 0x3B3164): "a group that isn't one", (0x3B3198, 0x3B31A0): "the attack is a blob thrower's own", (0x3B32CC, 0x3B3330): "where its swarm goes, which `blob_thrower` has"}
SWARMS, NAN = 0x6D7F8C, 0x7FC00000
state = {}


def reads():
    uc.mem_write(guest.arg(1), bytes([state["value"]]))
    return 1


def plays():
    return say(f"plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2)}", 1)


def part():
    return state["group part"] if guest.said(guest.arg(1)) == "SPAWNGROUP" else 0


def made():
    name, actor = guest.text_at(word(guest.arg(1))).decode(), guest.said(guest.arg(2))
    if byte(guest.arg(3)) != 0x6E:
        raise SystemExit(f"a swarm is made otherwise: {byte(guest.arg(3)):x}")
    if actor != "bees":
        return 0
    say(f"swarm '{name}'")
    return state["swarm"]


def joined():
    """Its name and what comes after it."""
    at = room(0x40)
    uc.mem_write(at, guest.texts[guest.arg(1)] + guest.text_at(guest.arg(2)) + b"\0")
    guest.put(guest.arg(0), at)
    return guest.arg(0)


class Original:
    def __init__(self):
        guest.begin()
        for at, text in {0x718D20: b"Params", 0x7259D4: b"bPeaceful", 0x7259D8: b"C01_Nest_Ch001", 0x707E58: b"Attack", 0x708354: b"FullBody", 0x7085F0: b"impact", 0x725638: b"rightattackblobthrow",
                         0x72563C: b"leftattackblobthrow", 0x708D70: b"SPAWNGROUP", 0x707CE4: b"CONTROLLER"}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x6e")
        guest.put(0x76F260, room(0x70))
        self.entity, self.ai, self.settings, self.attack, self.its, self.her, self.model, self.animation, self.life = (room(each) for each in (0x1C8, 0x930, 0x1D0, 0x1C, 0x88, 0x1C8, 0x40, 0x40, 0xC0))
        self.values, self.entries, self.names, self.point, self.group, self.playing = room(0x5C), room(0x40), room(0x10), room(0x1C8), room(0x1C8), room(0x40)
        guest.new_name(self.entity + 0x3C, b"it")
        guest.new_name(self.its + 0x84, b"bees")
        guest.put(self.entity + 0xBC, 7)
        guest.put(self.ai, 0x6D7E18, 0, self.entity)
        guest.put(self.ai + 0x8D8, self.settings)
        guest.put(self.ai + 0x28, self.settings)
        guest.put(self.attack, SWARMS, 0, self.entity, self.its, self.its)
        guest.put(self.model + 0x30, 0)
        state.update(**{"group part": room(0x90)}, swarm=room(0x1C8), model=self.model)
        for at, its in {
            0x25C1AC: lambda: 0, 0x256BD8: lambda: 0, 0x25C2B4: lambda: 5, 0x36A7C0: lambda: 0, 0x1C5428: lambda: self.values, 0x1D1240: lambda: 1, 0x1D1230: reads,
            0x3AB26C: lambda: say(f"'{guest.said(guest.arg(1))}' 0"), 0x3AB28C: lambda: say(f"'{guest.said(guest.arg(1))}' 1"), 0x1ED38C: lambda: state["attacks"], 0x5E19D4: lambda: state["base"],
            0x1EB828: lambda: int(bool(guest.arg(0)) and state["is one"]), 0x1BE718: lambda: int(guest.arg(1) == 2 and state["seen"]), 0x1D83EC: lambda: self.playing, 0x1E1FF8: plays,
            0x1A5654: lambda: self.her, 0x1E9878: part, 0x1B3278: joined, 0x1B28E8: lambda: 0, 0x1C8540: made, 0x1D73E0: lambda: say(f"it comes to {row(guest.words(guest.arg(1), 3))}"),
            0x1D7200: lambda: say(f"turned {row(guest.words(guest.arg(1), 3))}"), 0x1D0DD4: lambda: guest.put(guest.arg(0), word(guest.arg(1))) or 0,
            0x386B64: lambda: say(f"the group has it {int(guest.arg(1) == state['swarm'])}"), 0x3B21B4: lambda: say(f"it has it {int(guest.arg(1) == state['swarm'])}"),
            0x2BB460: lambda: say("looks for its path"), 0x2C1148: lambda: 0,
            **{each: lambda: 1 for each in (0x1230A8, 0x1F3370, 0x126780, 0x1A65E8, 0x1204EC, 0x125F24)}}.items():
            stand_in(at, its)

    def stands(self, x, y, z, her_x, turn=0):
        for i, each in enumerate((x, y, z)):
            guest.put(self.entity + 0x70 + 0x10 * i, each)
        guest.put(self.entity + 0xA4, 0, turn, 0)
        guest.put(self.her + 0x70, her_x)

    def do(self, what, *given):
        entity, ai, attack = self.entity, self.ai, self.attack
        for at, its in ((0x16C, ai), (0x160, self.model), (0x15C, self.animation), (0x12C, self.life)):
            guest.put(entity + at, its)
        state["is one"] = 1
        if what == "begins":
            between, has, state["value"], model = given
            guest.put(self.settings + 0x128, between)
            guest.put(self.values, 0, self.entries, bool(has) + 1, 4, 4)
            guest.put(self.entries, guest.hash_of(b"another"), 0, ord("b"), guest.hash_of(b"bPeaceful"), 0, ord("i" if has == 2 else "b"))
            if has == 3:
                guest.put(self.values + 8, 0)
            guest.put(ai + 0x8E0, bits(7))
            guest.put(entity + 0x160, self.model if model else 0)
            guest.call(BEGINS, ai)
            out.append(f"without {word(ai + 0x8E0):x}")
        elif what == "may":
            state["attacks"], state["base"], kind, animation, between, without = given
            state["is one"] = int(kind != 2)
            guest.put(entity + 0x16C, ai if kind else 0)
            guest.put(entity + 0x15C, self.animation if animation else 0)
            guest.put(self.settings + 0x128, between)
            guest.put(ai + 0x8E0, without)
            guest.call(MAY, attack, 0, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            animation, *places = given
            guest.put(entity + 0x15C, self.animation if animation else 0)
            self.stands(*places)
            guest.call(ACTION, attack, entity)
            out.append(f"'{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "sends":
            state["seen"], life, point, group, kind, actor, *rest = given
            places, sides = rest[:5], rest[5:]
            self.stands(*places)
            guest.put(self.settings + 0x130, *sides)
            guest.new_name(self.its + 0x84, b"bees" if actor else b"none")
            guest.new_name(self.playing + 0x24, b"relax")
            guest.put(entity + 0x12C, self.life if life else 0)
            guest.put(entity + 0x16C, ai if kind else 0)
            for at, its, there in ((self.life + 0x30, self.point, point), (self.point + 0x38, self.group, group)):
                guest.put(at, handle := room(0xC) if there else 0)
                if there:
                    guest.put(handle, 0, 100, its)
            guest.put(state["swarm"] + 0xE0, 0)
            guest.call(SENDS, attack)
            if its := word(state["swarm"] + 0xE0):
                out.append(f"made by '{guest.texts[its].decode()}'")
        elif what == "burst":
            guest.put(entity + 0x15C, self.animation if given[0] else 0)
            guest.call(BURST, ai, 0)
        elif what == "away":
            guest.put(ai + 0x8E0, bits(1), bits(2))
            guest.call(AWAY, ai)
            out.append(f"without {word(ai + 0x8E0):x} side {word(ai + 0x8E4):x}")
        elif what == "takes":
            guest.put(ai + 0x8D8, 0)
            guest.put(ai + 0x818, 0)
            guest.put(ai + 0x914, SWARMS)
            guest.call(TAKES, ai, self.settings, 0)
            own = ai + 0x914
            out.append(f"attacks {word(ai + 0x818)} its own {int(word(ai + 0x81C) == own)} by {int(word(own + 0xC) == self.settings + 0x148)} {int(word(own + 0x10) == self.settings + 0x148)}"
                       f" settings {int(word(ai + 0x8D8) == self.settings)}")
        elif what == "thawed":
            guest.put(entity + 0x148, self.model if given[0] else 0)
            state["is one"] = int(given[0] == 1)
            guest.call(THAWED, ai)
        elif what == "decides":
            guest.put(entity + 0x12C, self.life if given[0] else 0)
            state["is one"] = int(given[0] == 1)
            guest.put(self.life + 0xB8, 0, 0)
            guest.call(DECIDES, ai)
            out.append(f"decides {int(guest.words(self.life + 0xB8, 2) == (ai, 0x324A58))}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, f = rng.choice, rng.uniform
    often = lambda share=0.9: int(rng.random() < share)      # noqa: E731
    yield ("takes",)
    yield ("away",)
    for turn in range(1500):
        yield "begins", a((bits(0), bits(0.5), bits(0.25), bits(3), bits(f(0, 9)), NAN)), a((0, 1, 1, 2, 3)), rng.randrange(2), often()
        between = a((0.0, 3.0, f(0, 9)))
        yield "may", int(rng.random() < 0.15), often(0.85), a((0, 1, 1, 1, 1, 1, 2)), often(), bits(between), a((bits(between), bits(between + 0.01), bits(between + 1), bits(between - 1), NAN))
        places = [bits(f(-900, 900)) for _ in range(3)]
        x = real(places[0])
        hers = a((bits(x), bits(x + 50), bits(x - 50), bits(f(-900, 900)), NAN))
        yield ("action", often(), *places, hers)
        yield ("sends", often(0.75), often(), often(), often(), often(), often(), *places, hers, a((0, bits(f(-3, 3)))), *(bits(f(-200, 200)) for _ in range(6)))
        if turn < 60:
            yield "burst", turn % 2
            yield "thawed", turn % 3
            yield "decides", turn % 3


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.strip())
        return said

    theirs, count = Original(), 0
    ways = Branches(uc, *((first, first + length) for first, length in LENGTHS.items()))
    for line in requests(random.Random("blob thrower's attack")):
        wanted, got = theirs.do(*line), send(*line)
        count += 1
        if wanted != got:
            raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    print(f"{count} requests alike, each of {ways.check(15, NEVER)} conditions both ways")


if __name__ == "__main__":
    main()
