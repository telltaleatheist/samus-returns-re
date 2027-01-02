#!/usr/bin/env python3
"""Samus's Aeion abilities, ours (src/game/world/ability.h, scanning_pulse.h, ability_component.h) against the original's: the whole step of her part (0x309840) with what its
buttons ask (0x301174, 0x3092A0, 0x307A68, 0x307364), whether they may be used (0x308514), that she can use none for a time (0x305940), what is heard as one is chosen or does nothing (0x309044, 0x4F9744), and the states that the Scan Pulse (0x38F9E4) and a plain ability (0x594918) go through
as they are given to her, chosen, turned on, run out of Aeion, and are turned off by what happens to her; what scripts ask of her part (0x302968, 0x306860, 0x30761C, 0x305D48) and of an ability (0x59420C), and whose buttons it hears as she becomes the ball and back (0x302A44, 0x305BBC); when a Metroid answers the pulse with its scream, and which (+0x25C). After each request her part, both abilities and the Aeion are compared.

There are no effects, pictures, map or blocks: what the pulse shows is left out but for the places that its blocks take (0x1C8984), and that she keeps them while she goes from one sub-area to another. Stood in for: her items, the action's tag (0x1ED38C), who plays (0x1A5654), the blow
(0x3017F0, 0x300E40), scripts (0x18406C, 0x20F0F0: which of hers is called), the menus and sounds, of which it is compared that they are asked for. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import panels_noted  # noqa: E402
import sounds_noted  # noqa: E402
import tanks_noted  # noqa: E402
from branches import Branches  # noqa: E402
from life import amounts, bits, byte, guest, room, uc, word  # noqa: E402

NAMES = {0x707D2C: b"ABILITY", 0x708C6C: b"ScanningPulse", 0x70824C: b"EnergyShield", 0x708250: b"EnergyWave", 0x708A80: b"PhaseDisplacement", 0x708D8C: b"SPECIALENERGY",
         0x708514: b"Ignore Ability Activation", 0x7086C8: b"ITEM_CURRENT_SPECIAL_ENERGY", 0x7086D8: b"ITEM_MAX_SPECIAL_ENERGY", 0x708D98: b"Spin Jump", 0x70E1C4: b"specialab",
         0x708230: b"", 0x768660: b"", 0x708170: b"DEFAULT", 0x70E1B0: b"OnBeginAbilitiesDisabled", 0x70E1B4: b"OnResetAbilitiesDisabled", 0x70E1B8: b"OnEndAbilitiesDisabled",
         0x70E1BC: b"sedebuf", 0x75E208: b"sedebufpart", 0x70E190: b"sereset", 0x70E1C0: b"C01_SPEnergy",
         0x707980: b"cannot stop", 0x707984: b"too little", 0x707988: b"cannot begin"}       # why it is refused: only told apart
PULSE, WAVE = b"ScanningPulse", b"EnergyWave"
ITEMS = {PULSE: b"ITEM_SPECIAL_ENERGY_SCANNING_PULSE", WAVE: b"ITEM_SPECIAL_ENERGY_ENERGY_WAVE"}
COST, CHARGES = bits(300), bits(0.5)      # as good as any
SEED = 0x101000
CODE = {0x302A44: 476, 0x305BBC: 248, 0x302968: 152, 0x30761C: 132, 0x306860: 116, 0x305D48: 108, 0x59420C: 168}      # of which each condition has to go both ways often enough
LEAST, NEVER = 10, {(first, last): why for why, all_of in {
    "her Aeion is there, with no handle or with its own": ((0x302A74, 0x302AB4), (0x302AD0, 0x302ADC), (0x302AF0, 0x302B08), (0x302B20, 0x302B70)),
    "she and the ball are there and hear buttons": ((0x302BE0, 0x302BF4), (0x302BFC, 0x302C0C), (0x305BE8, 0x305BF0), (0x305C04, 0x305C08), (0x305C10, 0x305C20)),
    "she has abilities, and the burst of her weakness": ((0x302BA8, 0x302BAC), (0x305C34, 0x305C38), (0x305C64, 0x305C68), (0x305C7C, 0x305C80), (0x306874, 0x306878)),
    "another state is asked for only within a step": ((0x3029B8, 0x3029BC), (0x3029F0, 0x3029F8), (0x306888, 0x30688C), (0x3068A4, 0x3068AC), (0x594240, 0x594244), (0x59425C, 0x594264), (0x594270, 0x594274), (0x594290, 0x59429C), (0x5942A8, 0x5942B0))}.items() for first, last in all_of}
SOUNDS = "scream", "no_energy", "autoad_deactiv_cannot"     # the last two of a refusal
found, now = collections.Counter(), {}


def give_item():
    named = {guest.hash_of(each): each.decode() for each in (*ITEMS.values(), b"ITEM_CURRENT_SPECIAL_ENERGY")}
    amounts[named[guest.arg(1)]] = uc.reg_read(base.S0)
    return 0


def no_scream():                                       # `metroid_radar` has when one is near
    uc.reg_write(base.S0, bits(-1))
    return 0


def script():                                          # of hers, which sounds
    now["scripts"].append(f"script {guest.text_at(guest.arg(1)).decode()}")
    return 0


def shown_at(which):                                   # an effect of hers or the ball's, by their part's address
    return now["effects"].get((guest.arg(0), guest.said(guest.arg(1))))


def enables():
    if its := shown_at(0):
        its["on"] = guest.arg(2)
        its["emits"] |= guest.arg(3)                    # it begins anew
    return 0


def activates():
    if its := shown_at(0):
        its["on"], its["emits"] = its["on"] or guest.arg(2), guest.arg(2)
    return 0


def goes_by(what, value):
    def one():
        next(each for each in now["effects"].values() if each["at"] == guest.arg(0))[what] = value()
        return 0
    return one


def shows_part():
    now["shells"][guest.arg(0)] = guest.arg(2) if guest.said(guest.arg(1)) == "C01_SPEnergy" else "another"
    return 0


def reads():                                            # what a script gave: a name, and then whether
    text, *flags = now["given"]
    uc.mem_write(guest.arg(2), text + b"\0")
    for to, value in zip((guest.arg(3), sounds_noted.stack(0)), flags):
        uc.mem_write(to, bytes([value]))
    if guest.text_at(guest.arg(1)) != b"s" + b"b" * len(flags):
        raise SystemExit("a script's other arguments")
    return 1


def hears(on):                                          # her part hears that entity's buttons, or no longer
    def one():
        now["heard"][guest.arg(0)] = on
        return 0
    return one


EFFECTS, METHODS = ("sedebuf", "sedebufpart", "sereset"), guest.RETURN + 0x800
STANDS = {0x1C5C40: enables, 0x17FF4C: activates, 0x3A8288: shows_part, METHODS + 0x4C: goes_by("scene", lambda: guest.arg(1)), METHODS + 0x50: goes_by("speed", lambda: uc.reg_read(base.S0)), 0x20F0F0: script, 0x1A4D30: lambda: now["menu"], 0x16C948: lambda: sounds_noted.STANDS[0x16C948](),
          **{each: lambda: 0 for each in (0x3017F0, 0x300E40, 0x18406C, 0x2499C8, 0x1AE62C, 0x270C3C, 0x1A3BEC, 0x6A3ED0, 0x14CFB0, 0x14D830, 0x189320, 0x1C8ED8,
                                       0x5B959C, 0x46AA94, 0x4FC730, 0x309588, 0x1AE614, 0x18F3F0, 0x4E802C, 0x4E7EA8, 0x4EB7FC, 0x4ED9F0, 0x20EEBC, 0x593378, 0x1E2FB8, 0x1B1CA8, 0x19BB6C)},
    0x26A488: lambda: (shown_at(0) or {"at": 0})["at"], 0x4A48E0: no_scream, 0x1A5654: lambda: now["entity"], 0x1A9FE0: give_item, 0x1ED38C: lambda: now["ignores"], 0x1300C8: lambda: now["loading"],
    0x1E9878: lambda: {"ABILITY": now["part"], "SPECIALENERGY": now["aeion"]}.get(guest.said(guest.arg(1)), 0), 0x1EB828: lambda: 1, 0x1D0E40: reads, 0x2D8FC0: hears(1), 0x2D906C: hears(0)}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
guest.CALLED[0x1B1CA8] = lambda: sounds_noted.STANDS[0x1B1CA8]() if word(sounds_noted.stack(2)) and guest.said(guest.arg(3)).startswith("generic/scream") else 0

panels_noted.listen()
tanks_noted.listen()


class Original:
    WITH_EFFECTS = True                                     # hers and the ball's, as a blow takes her abilities

    def __init__(self):
        guest.begin()
        panels_noted.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x374, bits(1))
        for each in (0x70E9CC, 0x70E9D0, 0x70E9D4):         # the names of the three screams, each made once
            guest.put(each, 0)
        uc.mem_write(guest.GAME + 0x13CC, b"\1")
        tanks_noted.begin()
        amounts.clear()
        guest.put(0x77B1B8 + 0x38, COST)                    # the pulse's tunables
        guest.put(0x77B1B8 + 0x3C, bits(6), bits(1500))
        guest.put(0x77B1B8 + 0x74, CHARGES)
        guest.put(0x77A678 + 0x50, bits(0.25), bits(1.0))
        guest.put(0x76F320, room(0xC70))
        guest.put(0x76F240, room(0x1C8))
        self.entity, self.aeion, self.input, self.items, self.part = (room(size) for size in (0x1C8, 0x40, 0xCC0, 0x64, 0xD4))
        now.update(entity=self.entity, part=self.part, aeion=self.aeion, ignores=0, loading=0, shows=False, scripts=[], menu=0)
        guest.call(0x309C48, self.part)
        for each in (self.part, self.aeion, self.input, self.items):
            guest.put(each + 8, self.entity)
        guest.put(self.aeion + 0x30, bits(1000), bits(1000))
        handle = room(12)
        guest.put(handle, 0, 1, self.aeion)
        guest.put(self.part + 0xA0, handle)
        guest.put(self.part + 0x74, room(24 * 20))
        guest.put(self.entity + 0x13C, self.input)
        guest.put(self.entity + 0x15C, room(0x40))
        guest.put(self.entity + 0x18C, self.items)
        guest.put(self.entity + 0x3C, guest.name(b"samus"))
        uc.mem_write(self.entity + 0x1C4, b"\1")
        now["heard"] = {self.input: 0}
        table, now["effects"], now["shells"] = room(0x100), {}, {}
        for i in range(0, 0x100, 4):
            guest.put(table + i, METHODS + i)
        self.looks = []                                     # her effects' part and her model's, then the ball's
        for i, whom in enumerate((self.entity, room(0x1C8)) if self.WITH_EFFECTS else ()):
            effects, model, holds = room(0x108), room(0x2E4), room(12)
            guest.put(whom + 0x194, effects)
            guest.put(whom + 0x160, model)
            guest.put(whom + 0x11C, bits(1))
            guest.put(holds + 8, whom)
            guest.put(guest.GAME + 0xF0 + 4 * i, holds)
            now["shells"][model] = 1
            self.looks.append((effects, model))
            if i:
                self.ball = whom
                guest.put(whom + 0x13C, theirs := room(0xCC0))
                guest.put(theirs + 8, whom)
                now["heard"][theirs] = 0
            for each in EFFECTS:
                guest.put(at := room(4), table)
                now["effects"][effects, each] = {"at": at, "on": 0, "emits": 0, "scene": 1, "speed": bits(-1)}
        self.remembers = []                                 # the ability that a hold, and the Queen's inside, go back to
        for slot, size, at in ((0x184, 0x200, 0xF8), (0x154, 0x500, 0x4DC)) if self.WITH_EFFECTS else ():
            guest.put(self.entity + slot, each := room(size))
            self.remembers.append(each + at)
        self.abilities = []
        for its, size, begins, slot in ((PULSE, 0x260, 0x38F9E4, 0x38F61C), (WAVE, 0x140, 0x594918, 0x5948CC)):
            kind, one = room(0x18), room(size)
            guest.new_name(kind, its)
            guest.new_name(kind + 0x14, ITEMS[its])
            guest.call(begins, one)
            if its == WAVE:
                guest.put(one + 0x4C, bits(100))
            guest.call(slot, one, self.part, kind)
            self.abilities.append(one)
        guest.put(self.abilities[0] + 0x25C, bits(-1))       # which it leaves as it finds it, until a pulse
        listed = room(8)
        guest.put(listed, *self.abilities)
        guest.put(self.part + 0x30, listed, 2, 2)

    def shows_hud(self):
        """Without its icons, which `hud_of_the_dump` has."""
        self.hud, holds, now["menu"] = room(0x398), room(12), room(0x2600)
        guest.put(holds + 8, self.hud)
        guest.put(now["menu"] + 0x15C, holds)
        guest.put(self.entity + 0x140, room(4))              # that she has a script

    def seen(self):
        """What is seen of her and of the ball as her abilities are taken and come back."""
        return ["seen" + "".join(f" {word(effects + 0xA0):x} {now['shells'][model]}" + "".join(
            f" {its['on']}{its['emits']}{its['scene']} {its['speed']:x}" for its in (now["effects"][effects, each] for each in EFFECTS)) for effects, model in self.looks) + "".join(f" {int(word(at) != word(0x7049F8))}" for at in self.remembers) + " heard" + "".join(f" {its}" for its in now["heard"].values())] if self.looks else []

    def state(self, one):
        return word(one + 0x3C) if word(one + 0x3C) != 7 else word(word(one + 0x10) + 8)

    def do(self, what, *given):
        sounds_noted.asked.clear()
        now["scripts"].clear()
        part, answer = self.part, []
        for at in self.remembers:
            guest.new_name(at, b"EnergyWave")
        if what == "item":
            amounts[ITEMS[(PULSE, WAVE)[given[0]]].decode()] = bits(given[1])
        elif what == "aeion":
            uc.reg_write(base.S0, given[0])
            guest.call(0x168724, self.aeion)
        elif what == "tanks":
            tanks_noted.take(*given)
        elif what == "scream":
            guest.put(self.abilities[0] + 0x25C, given[0])
            guest.call(SEED | 1, given[1])
        elif what == "disable":
            uc.reg_write(base.S0, given[0])
            guest.call(0x305940, part)
        elif what == "drift":
            guest.put(self.entity + 0x11C, given[0])
        elif what == "reset":
            guest.call(0x30771C, part, room(4))
        elif what == "begin":
            guest.call(0x309B60, part)
        elif what == "unlock":
            guest.call(0x593ED8, self.abilities[given[0]], given[1])
        elif what == "script":
            way, name, *flags = given
            now["given"] = (PULSE, WAVE, b"Nothing")[name], *flags
            guest.call({"active": 0x302968, "choose": 0x30761C, "has": 0x306860, "unlock": 0x305D48}[way], part, room(4), at := room(8))
            answer = [f"answer {word(at)} {byte(at + 4)}"]
        elif what == "available":
            guest.call(0x59420C, self.abilities[given[0]], given[1])
        elif what == "prepares":
            if given[0]:
                guest.put(part + 0xA0, 0)
            guest.call(0x302A44, part)
            if word(word(part + 0xA0) + 8) != self.aeion:
                raise SystemExit("she has lost her Aeion")
        elif what == "changes":                              # into the ball, or back
            guest.call(0x305BBC, part, (self.entity, self.ball)[given[0]])
        elif what == "step":
            now["ignores"], deaf, now["loading"], allowed, delta, count, *messages = given
            uc.mem_write(self.input + 0xC33, bytes([deaf]))
            uc.mem_write(guest.GAME + 0x13CC, bytes([allowed]))
            guest.put(part + 0x70, count)
            for i in range(count):
                action, event, value = messages[3 * i:3 * i + 3]
                uc.mem_write(word(part + 0x74) + 24 * i, struct.pack("<HB17xI", action, event, value))
            uc.reg_write(base.S0, delta)
            guest.call(0x309840, part)
        else:
            guest.call({"any": 0x308ED4, "off": 0x3080C0, "level": 0x306978, "turned": 0x3009BC, "begins": 0x3054FC, "over": 0x305BB0}[what], part, *given)
        chosen = word(part + 0x48)
        w = lambda at: f"{word(at):x}"            # noqa: E731
        lines = [f"part {self.abilities.index(chosen) if chosen else -1} {word(part + 0x4C)} {w(part + 0x50)} {byte(part + 0x7C)} {w(part + 0x80)} {byte(part + 0x84)} "
                 f"{byte(part + 0x85)} {byte(part + 0x86)} {byte(part + 0x99)} disabled {w(part + 0x9C)} aeion {w(self.aeion + 0x34)}"]
        lines += [f"ability {self.state(one)} {byte(one + 0x55)} {w(one + 0x5C)}" for one in self.abilities]
        pulse = self.abilities[0]
        return lines + [f"pulse {w(pulse + 0x170)} {w(pulse + 0x178)} {w(pulse + 0x25C)}", tanks_noted.said(), *self.seen()] + answer + [each for each in sounds_noted.asked if any(name in each for name in SOUNDS)] + now["scripts"] + [panels_noted.said()]


def requests(rng):
    a = rng.choice
    some = lambda chance: int(rng.random() < chance)     # noqa: E731
    for i in (0, 1):
        if some(0.85):
            yield ("unlock", i, 1)
    if some(0.9):
        yield ("any",)
    down = 0
    for _ in range(rng.randrange(20, 60)):
        way = rng.random()
        if some(0.15 if now["shows"] else 0.02):
            yield ("scream", bits(a((0, 0.05, 0.1, 0.5))), rng.randrange(1 << 31))
        elif way < 0.91:
            messages = []
            if down:
                down -= 1
                messages += [0x100, 2 if down else 3, 0]
            elif some(0.3):
                down = a((1, 2, 3, 4, 12))
                messages += [0x100, 1, 0]
            if some(0.1):
                messages += [*a(((0x400, 1, bits(1)), (0x400, 1, bits(1)), (0x200, 1, bits(1)), (0x200, 1, bits(-1)), (0x400, 1, bits(-1))))]
            if some(0.05):
                messages += [a((0x10, 0x40)), 2, 0]
            yield ("step", some(0.02), some(0.02), some(0.01), 1 - some(0.01), bits(a((1 / 30, 1 / 30, 0.1, 0.2))), len(messages) // 3, *messages)
        elif way < 0.95:
            yield ("aeion", bits(a((1000, 1000, 450, 299, 90, 0))))
        elif way < 0.96:
            yield ("item", a((0, 1)), a((0, 1, 1)))
        elif way < 0.97:
            yield ("unlock", a((0, 1)), a((0, 1, 1)))
        elif way < 0.978:
            yield ("disable", bits(a((0, 0.1, 0.5, 0.5))))
        elif way < 0.982:
            yield ("drift", bits(a((1, 0.2, 0.5))))
        else:
            yield a((("any",), ("reset",), ("begin",), ("off", 0), ("off", 1), ("level",), ("turned",), ("begins",), ("over",)))


def with_scripts(lines, rng):
    """What scripts and her changes ask in between."""
    for line in lines:
        if rng.random() < 0.35:
            way, which = rng.random(), rng.choice((0, 0, 0, 1, 1, 2))
            flag = lambda: rng.choice((0, 1))               # noqa: E731
            if way < 0.15:
                yield "script", "active", which
            elif way < 0.45:
                yield "script", "choose", which, flag(), flag()
            elif way < 0.5:
                yield "script", "has", which
            elif way < 0.6:
                yield "script", "unlock", which, rng.choice((0, 1, 1))
            elif way < 0.85:
                yield "available", flag(), rng.choice((0, 1, 1))
            elif way < 0.92:
                yield "prepares", flag()
            else:
                yield "changes", flag()
        yield line


def with_tanks(lines, rng):
    """Her Reserve Tanks in between, which count for whether she has enough."""
    for line in lines:
        if rng.random() < 0.12:
            yield "tanks", *tanks_noted.drawn(rng, 0, bits(rng.choice((1000, 500, 90, 20, 0.3))), 0, 0)
        yield line


def compare_places(send):
    """The places of the blocks that the pulse shows: where the next that appears goes, and that one stays empty (0x1C8984)."""
    rng, pulse = random.Random("places"), Original().abilities[0]
    for _ in range(600):
        count = rng.choice((0, 1, 2, 5, 39, 40, rng.randrange(41)))
        free = {rng.randrange(40) for _ in range(rng.choice((0, 0, 1, 3)))}
        taken = [int(i not in free) for i in range(count)]
        guest.put(pulse + 0x17C, count, *taken, *[0] * (40 - count))
        guest.put(at := room(4), 0)
        guest.call(0x1C8984, pulse, at)
        wanted = [f"{word(pulse + 0x17C)} {word(at)}"]
        if wanted != (got := send("places", "".join(map(str, taken)) or "-")):
            raise SystemExit(f"places {taken}: original {wanted}, ours {got}")
        found["one place more"] += word(pulse + 0x17C) > count
        found["no place left"] += word(at) == 40
        found["a place was free"] += word(at) < count


def main():
    rng, tanks, scripts = random.Random("abilities"), random.Random("tanks"), random.Random("scripts")
    ways = Branches(uc, *((at, at + size) for at, size in CODE.items()))
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, before = 0, None
    for _ in range(400):
        theirs = Original()
        theirs.shows_hud()
        send("new")
        for line in with_scripts(with_tanks(requests(rng), tanks), scripts):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  before   {before}\n  original {wanted}\n  ours     {got}")
            states = [each.split(" ")[1] for each in wanted[1:3]]
            for i, state in enumerate(states):
                if before and state != before[i]:
                    found[f"{'pulse' if i == 0 else 'wave'} {state}"] += 1
            found["screams"] += any("generic/scream" in each for each in wanted)
            found["disabled"] += line[0] == "disable"
            found["weak"] += wanted[5].split(" ")[1] == f"{bits(0.4):x}"
            for said in wanted[6:-1]:
                if said.startswith("answer"):
                    found[f"{line[1]} {said[-1]}"] += 1
                    continue
                found[said.split(" ")[1] if said.startswith("script") else said.split(" ")[3]] += 1
            found["refused"] += wanted[0].split(" ")[2] == "1"
            found["button forgets"] += line[0] == "step" and not {0x200, 0x400} & set(line[7::3]) and wanted[5].endswith(" 0 0")
            before, now["shows"] = states, wanted[3].split(" ")[2] != "0"
    compare_places(send)
    for each in ("one place more", "no place left", "a place was free", "pulse 2", "pulse 3", "pulse 4", "pulse 5", "pulse 6", "wave 4", "wave 6", "refused", "button forgets", "disabled", "weak", "screams", "OnAbilityTypeChanged", "OnAbilitySPBegin",
                 "actors/samus/no_energy.wav", "actors/autoad/autoad_deactiv_cannot.wav"):
        if found[each] < 3:
            raise SystemExit(f"hardly any case of {each}: {found}")
    if tanks_noted.found["Aeion"] < 30:
        raise SystemExit(f"hardly any tank used: {tanks_noted.found}")
    ways.check(LEAST, NEVER)
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
