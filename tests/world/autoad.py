#!/usr/bin/env python3
"""The autoad, ours (src/game/world/autoad_ai.h, src/game/behavior/autoad_behaviors.h) against the original's: the nodes of its tree (0x290444; 0x281C24, 0x2815C0, 0x281AE0, 0x2819BC; 0x294180; 0x28C314) in trees that
are read from drawn files and run by the original's own code, as `gotos` has it; whether it sees Samus (0x5AF4A4), whether she is within its reach (0x329164), that it has detected her or lost her (0x328D3C, 0x328DA0), how it
begins (0x3297E4), is put away (0x328CF0), steps (0x32972C) and is on the ground again (0x3297A8); and the settings of its attack (0x3FCFA4, 0x3FCD18), whether that may be chosen (0x5BBC48) and the wave it sends (0x3A3568);
and what comes of a hit on the black one (0x3B1998).

Stood in for: what `gotos` names, what every attack is asked (0x5E19D4), damages by their names (0x3D2264), whether Samus jumps (her vtable +0x124), and who takes the wave (0x36F4A0), which `shock_wave` has.
Not in it: its effect, as the creature here has none: `autoad_in_play` has it. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crawl  # noqa: E402
import gotos  # noqa: E402
from crawl import S0, ai, bits, byte, found, guest, name, nan, node, room, said, uc, word  # noqa: E402

several = gotos.several
KINDS = {
    "CAutoadSetTargetDetected": (0x6E29E8, 0x77E024, "CBaseAction", 0x2903F8, 0x290498, lambda at, b, text: b(0x18)),
    "CAutoadStalkTarget": (0x6E1970, 0x77E0B0, "CGotoAction", 0x281580, 0x2819D4, lambda at, b, text: [*b(0x18, 0x19), *several(at, 0x1C), name(text, at + 0x20), *several(at, 0x24, 0x28, 0x2C), *b(0x30)]),
    "CTimeNotInFrustumMoreThan": (0x6E301C, 0x77F884, "CBaseCondition", 0x294100, 0x294150, lambda at, b, text: several(at, 0x1C)),
    "CTimeNotInLOSMoreThan": (0x6E22AC, 0x77F910, "CBaseCondition", 0x28C294, 0x28C2E4, lambda at, b, text: several(at, 0x1C)),
}
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
ai.NAMES.update({0x707E14: "angry", 0x708F88: "walk", 0x708BE8: "run", 0x7241E8: "v3LastReachablePos", 0x7241EC: "bDetected", 0x708D18: "shockwave", 0x708B78: "relax"})
DAMAGES = {"fDamageAutoadShockwave": 50.0, "fDamageSEAutoadShockwave": -1.0, "fDamageAutoadDisableTime": 5.0}
JUMPS, PRESET, MADE_PRESET = 0x3E0048, 0x77C4A0, 0x3E004C


def wave():
    at, x = guest.arg(0), lambda *all: " ".join(f"{word(at + each):x}" for each in all)     # noqa: E731
    say = [f"wave '{guest.said(at + 0xD8)}' {x(8)} all {byte(at + 0x80)} side {word(at + 0x84)} at {x(0x8C, 0x90, 0x94)} {byte(at + 0x98)} {x(0x9C, 0xA8, 0xAC)}"]
    said.append(f"{say[0]} aeion {byte(at + 0xDC)} {x(0xE0)} disables {byte(at + 0xE4)} {x(0xE8)}")
    return 0


def damage():
    uc.reg_write(S0, bits(DAMAGES[guest.text_at(guest.arg(0)).decode()]))
    return 0


for at, its in {JUMPS: lambda: int("Jumps" in ai.now["tags"]), 0x1EB828: lambda: int(guest.arg(0) in (ai.theirs.movement, ai.theirs.her_moves, ai.theirs.ai, ai.theirs.its)), 0x1BECA4: lambda: int("Plays" in ai.now["tags"]),
                0x5E19D4: lambda: 1, 0x36F4A0: wave, 0x3D2264: damage}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
AT = {0x281C24: "a stalk begins", 0x281AE0: "a stalk ends", 0x5AF4F0: "looks for the ball", 0x5AF550: "looks for her", 0x328DA0: "detects or loses"}
for each in AT:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([AT[at]]), begin=each, end=each)


class Original(gotos.Original):
    def new(self, *given):
        self.her_moves = self.its = None
        super().new(*given)
        guest.put(0x73E5B4, guest.hash_of(b"Params"))   # the same number once more, for what the autoad has
        slots = {0x84: word(word(self.ai) + 0x84), 0x10C: word(word(self.ai) + 0x10C)}
        guest.put(table := room(0x200), *guest.words(0x6D127C, 0x80))
        for at, its in slots.items():
            guest.put(table + at, its)
        guest.put(self.ai, table)
        guest.put(self.ai + 0x8DC, self.settings)
        before = guest.words(self.animation, 0x40)
        guest.put(animation := room(0x140), *before)
        self.animation = animation
        m = self.movement
        guest.put(word(m) + 0xD8, 0x5B30E8)
        guest.new_name(m + 0x3C0, b"")
        guest.put(self.her_moves, her_table := room(0x180))
        guest.put(her_table + 0x124, JUMPS)
        guest.put(self.her_moves + 0x240, body := room(0x90))
        self.her_body = body
        guest.put(guest.GAME + 0xF4, 0)

    def do(self, what, *given):
        if what in ("knows", "detects", "begins", "lands", "strikes", "step", "put_away", "asks", "met"):
            said.clear()
            a, m = self.ai, self.movement
            if what == "knows":
                radius, ball, low, high, jumps, unseen, off, *last = given[:10]
                detected, curve, *lines, left = given[10:]
                guest.put(self.settings + 0x128, radius)
                guest.put(handle := room(12), 0, 1000, self.hers)
                guest.put(guest.GAME + 0xF4, handle if ball else 0)
                guest.put(self.her_body + 0x7C, low)
                guest.put(self.her_body + 0x84, high)
                if jumps:
                    ai.now["tags"].add("Jumps")
                guest.put(a + 0x8E0, unseen)
                guest.put(a + 0x7F8, off)
                guest.put(a + 0x8E8, *last)
                uc.mem_write(a + 0x8F4, bytes([detected]))
                uc.mem_write(m + 0x278, bytes([curve]))
                guest.put(m + 0x2B8, *lines[:2])
                guest.put(m + 0x288, *lines[2:])
                guest.put(self.animation + 0x128, 1 if left else 0)
                self.forget()
            elif what == "met":
                slept = byte(self.entity + 0x1C5), byte(a + 0x21C)
                uc.mem_write(self.entity + 0x1C5, bytes(given[:1]))
                uc.mem_write(a + 0x21C, bytes(given[1:]))
                guest.call(0x3B1998, a, room(0x80))
                said.append(f"answers {uc.reg_read(guest.R[0])} sleeps {byte(self.entity + 0x1C5)} {byte(a + 0x21C)}")
                for at, value in zip((self.entity + 0x1C5, a + 0x21C), slept):
                    uc.mem_write(at, bytes([value]))
            elif what == "detects":
                guest.call(0x328D3C, a, given[0])
            elif what == "strikes":
                self.strikes(*given[:-1], pause=given[-1])
            elif what == "asks":
                for only_ahead in (0, 1):
                    for unreached in (0, 1):
                        uc.reg_write(S0, 0x7F7FFFFF)                 # what comes of it without a target
                        guest.call(0x5A23B8, a, only_ahead, unreached)
                        said.append(f"distance {uc.reg_read(S0):x}")
                sees = []
                for how in (1, 2):
                    guest.put(zero := room(8), 0, 0)
                    guest.put(guest.STACK_TOP - 64, 3)
                    guest.call(0x5AF4A4, a, how, zero, zero)
                    sees.append(uc.reg_read(guest.R[0]) & 0xFF)
                said.append(f"sees {sees[0]} {sees[1]}")
                guest.call(0x329164, a, at := room(12), at + 4, at + 8)
                said.append(f"target {byte(at)} {byte(at + 4)} {word(at + 8)}")
            else:
                if what == "step":
                    uc.reg_write(S0, given[0])
                guest.call({"begins": 0x3297E4, "lands": 0x3297A8, "put_away": 0x328CF0, "step": 0x32972C}[what], a)
            its = said + list(self.state()) + list(self.goes()) + sorted(self.kept())
        else:
            its = super().do(what, *given)
        kept = [each for each in its if each[:4] == "kept"]
        x = " ".join(f"{each:x}" for each in guest.words(self.ai + 0x8E8, 3))
        return its[:len(its) - len(kept)] + [f"autoad {byte(self.ai + 0x8F4)} {word(self.ai + 0x8E0):x} {x} goes by '{guest.said(self.movement + 0x3C0)}'"] + kept

    def forget(self):
        """That it has detected her is no in its values, as our side is told too."""
        guest.put(value := room(4), 0)
        flag = byte(self.ai + 0x8F4)
        table = word(self.entity + 0x148)
        uc.mem_write(self.ai + 0x8F4, b"\0")
        guest.put(self.entity + 0x148, 0)
        guest.call(0x328DA0, self.ai, 0)
        guest.put(self.entity + 0x148, table)
        uc.mem_write(self.ai + 0x8F4, bytes([flag]))
        return value

    def strikes(self, *numbers, pause):
        guest.call(0x3FCFA4, its := room(0x248))
        guest.put(its + 0x128, *numbers)
        for at, text in zip((0x13C, 0x150, 0x164), DAMAGES):
            guest.put(its + at, letters := room(len(text) + 1), len(text))
            uc.mem_write(letters, text.encode())
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x3FCD18, its)
        so = its + 0x178
        preset = word(word(so + 8))
        said.append(f"'{guest.said(so + 0x24)}' '{guest.said(so + 0x20)}' {byte(so + 0x28)} {word(so + 0x48):x} {word(so + 0x30)} {byte(so + 0x29)} {word(so + 0x2C):x} {byte(so + 0x50)} {byte(so + 0x51)} "
                    + " ".join(f"{word(so + each):x}" for each in (0x7C, 0x84, 0x8C, 0x90, 0x88)) + f" pauses {word(preset + 0x18):x} {word(preset + 0x1C):x} {byte(preset + 0x40)}")
        self.its = its + 0x178
        guest.put(attack := room(0x1C), 0x6D6CA4, 0, self.entity)
        guest.call(0x3A36B4, attack, self.its)
        guest.call(0x3A3568, attack)
        kept = word(self.ai + 0x1A4)
        guest.put(self.ai + 0x1A4, pause)
        guest.call(0x5BBC48, attack, 0, 0)
        guest.put(self.ai + 0x1A4, kept)
        said.append(f"may {uc.reg_read(guest.R[0])}")


def some_node(rng, depth=0):
    a = rng.choice
    some = lambda *each: [one for one in each if rng.random() < 0.6]                # noqa: E731
    asks = lambda: some(("bNegate", a((0, 0, 1))), ("eReturnStatusSuccess", a(gotos.STATUSES))) if rng.random() < 0.4 else []     # noqa: E731
    if depth < 2 and rng.random() < 0.3:
        return node(a(("CSequence", "CSelector")), [], *(some_node(rng, depth + 1) for _ in range(rng.randrange(1, 4))))
    seconds, far = (lambda: a((0.0, 0.5, 5.0, nan))), lambda: a((20.0, 60.0, 200.0, 400.0, 0.0, nan))     # noqa: E731
    fields = {
        "CAutoadSetTargetDetected": lambda: some(("bValue", a((0, 1)))),
        "CAutoadStalkTarget": lambda: some(("fStalkDistance", far()), ("fWaitDistance", far()), ("fDirX", a((1.0, -1.0))), ("sDirX", a(("fDirX", "fLeft", "fNowhere", "")))),
        "CTimeNotInFrustumMoreThan": lambda: asks() + some(("fTime", seconds())),
        "CTimeNotInLOSMoreThan": lambda: asks() + some(("fTime", seconds())),
        "CIsTargetReachableCondition": lambda: asks() + some(("bCheckIsInFront", a((0, 1))), ("eLOSMode", a(("None", "Position", "FrontAndBack")))),
    }
    kind = a((*fields, *["CAutoadStalkTarget"] * 5))
    found[kind] += 1
    return node(kind, fields[kind]())


def requests(rng):
    a, some = rng.choice, lambda *each: bits(rng.choice(each))                       # noqa: E731
    crawl.some_node = some_node
    place = (0, 0)
    for line in crawl.requests(rng):
        if line[0] in ("asks", "side"):
            continue
        if line[0] == "there":
            line = (*line[:10], 1, *line[11:], *(["Plays"] if rng.random() < 0.15 else []))   # without Samus the original's stalk ends in a crash
        yield line
        if line[0] == "there":
            place = line[15:17]
        elif line[0] == "crawl":
            her_y = gotos.real(place[1])
            yield ("lately", rng.randrange(1, 1 << 31), *(some(0.0) for _ in range(5)), 0, some(0.0), some(0.0))
            low = her_y + a((0.0, 0.0, -10.0))
            yield ("knows", some(20.0, 60.0, 150.0, 150.0, nan), int(rng.random() < 0.3), bits(low), bits(low + a((60.0, 120.0, 175.0))), int(rng.random() < 0.3), some(0.0, 0.3, 6.0), some(0.0, 0.3, 6.0),
                   *(some(0.0, 50.0, -50.0) for _ in range(3)), a((0, 1)), int(rng.random() < 0.3), *(some(1.0, 0.0, -1.0, 100.0) for _ in range(6)), a((0, 1)))
            yield ("asks",)
            yield "met", a((0, 1)), a((0, 1))
            for _ in range(2):
                yield a((("detects", 0), ("detects", 1), ("step", some(1 / 30)), ("begins",), ("lands",), ("put_away",), ("strikes", *(some(300.0, 500.0, 1.0, 0.1) for _ in range(5)), some(-1.0, 0.0, 0.0, 0.5, nan))))
        elif line[0] == "crawls" and rng.random() < 0.5:
            yield "step", some(1 / 30)


def main():
    rng = random.Random("autoad")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(200):
        past = []
        for line in requests(rng):
            past.append(line)
            wanted, got = ai.theirs.do(*line), []
            print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            got = [each for each in got if each[:4] != "kept"] + sorted(each for each in got if each[:4] == "kept")
            count += 1
            for each in wanted:
                if each[:4] in ("sees", "targ", "play", "wave", "may "):
                    found[" ".join(each.split()[:{"w": 1, "m": 2}.get(each[0], 3)])] += 1
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-3:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}")
    cases = ("sees 0 0", "sees 1 1", "target 0 0", "target 1 1", "plays angry 0", "plays relax 1", "wave", "may 0", "may 1", *AT.values())
    if min(found[each] for each in cases) < 20 or min(found[each] for each in KINDS) < 40:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
