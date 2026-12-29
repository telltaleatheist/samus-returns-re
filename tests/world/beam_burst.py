#!/usr/bin/env python3
"""The Beam Burst, ours (src/game/world/energy_wave.h, gun_component.h) against the original's: the ability (vtable 0x6D11F4) as it goes on and off (0x326F04, 0x326DA8), when another one plays
(0x326FB0) or a level is read (0x328670), with the texts that made it (0x328A4C), what it shows on Samus and the ball (0x32873C, 0x328680, 0x300D34, 0x327028) and what a shot costs (0x328988); and
Samus's gun part (vtable 0x6D28C0) with it: its whole step (0x2AC8D4, 0x2A7FE0, 0x34BD28) with drawn messages of her buttons, so when it fires and with which sounds (0x2A94F0), the
kind of its shots (0x2A8E1C), the beam that takes the Ice Beam's place (0x34CF2C) and is passed over (0x2AABEC), what an actor file says of each gun (0x2A874C, 0x2AAB5C), and a cutscene (0x34C198). After each
request the ability, her Aeion, the gun part, what it asks to be fired, the scripts, the sounds and the three effects of each are compared.
Also what the guns show, on eight more effects of hers, some of which are missing in some turns: as a charge can be fired (0x51AF3C), is full (0x51B018) and ends (0x51AEBC), as a shot leaves (0x51B698, 0x51AE18, 0x51A8AC), and
as she is put away (0x2AA8C8, 0x51B298), by the names that an actor file gives (0x51A7C0, 0x2AA934, 0x51B1F8); and the color of her cannon, by the gun that she takes (0x51B248), or, of a model that asks for it, by the one in use or
one that it names (0x404EB4).

Stood in for: the effects themselves, of which only what is told to them is kept; what else the guns show (their +0x54, +0x60, +0x64), sounds, scripts, what class something is, her items, and the
action's tags. Not run: that a shot costs nothing while the way to another room is black, and where the shots leave from, which `beam_guns` has. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess

import guns as base
from guns import amounts, bits, byte, guest, room, uc, word, words

import sounds_noted

S0 = guest.arm.UC_ARM_REG_S0
EFFECTS = "its_particles", "its_model", "its_fire"
OF_GUNS = "burst0", "burst1", "charged", "boosted", "grows", "full", "ends", "lasts"
RESTARTS, FADES, EMITS, MIXES, SCALES, SETS_ON, NOT, COUNTS, WITH_SCENE, SPEED = (guest.RETURN + at for at in range(0xB00, 0xB28, 4))
# Of each class what makes one, and what says which it is.
TYPES = {b"CWaveBeamGun": (0x2771FC, 0x5A4F40), b"CPlasmaBeamGun": (0x2C2584, 0x5A9AC8), b"CSpazerBeamGun": (0x2CD63C, 0x5AA5E0), b"CIceBeamGun": (0x24DB5C, 0x59FECC), b"CPowerBeamGun": (0x2AF698, 0x5A8770)}
COSTS = 0x79066C + 0x40, 0x78FEE8 + 0x48, 0x790438 + 0x44
FIRE, SWITCH = 4, 0x800
found, now = collections.Counter(), {"cant": 0, "sounds": 1, "said": [], "cannon": (0, 0, 0, 0)}


def say(line, answer=0):
    now["said"].append(line)
    return answer


def script():
    name = guest.text_at(guest.arg(1)).decode()
    return say(f"script {name}") if name.startswith(("OnAbilityEW", "OnAbilityCharge")) or name == "OnBeamWeaponChanged" else 0


def turn(effect, on):
    uc.mem_write(effect + 0xE5, bytes([on]))
    uc.mem_write(effect + 0x112, b"\0")
    guest.put(effect + 0x108, 0)


def enable():
    effect = now["held"].get((guest.arg(0), guest.said(guest.arg(1))))
    if effect and byte(effect + 0xE5) != guest.arg(2):
        turn(effect, guest.arg(2))
    if effect and guest.arg(3):
        guest.put(effect + 0x120, word(effect + 0x120) + 1)
    return 0


def activate():
    assert guest.arg(2) and not guest.arg(3)
    if effect := now["held"].get((guest.arg(0), guest.said(guest.arg(1)))):
        if not byte(effect + 0xE5):
            turn(effect, 1)
        uc.mem_write(effect + 0x10C, b"\1")
    return 0


def restarts():
    guest.put(guest.arg(0) + 0x120, word(guest.arg(0) + 0x120) + 1)
    return 0


def fades():
    at, (seconds, to, start) = guest.arg(0), (uc.reg_read(S0 + i) for i in range(3))
    guest.put(at + 0xF8, seconds, seconds, start, to)
    uc.mem_write(at + 0x10D, bytes([guest.arg(2)]))
    if guest.arg(1):
        turn(at, 1)
    return 0


def emits(before=0):
    if guest.arg(0) - before:                                    # through null the original would write here
        uc.mem_write(guest.arg(0) - before + 0x10C, bytes([guest.arg(1)]))
    return 0


def ends_after_last():
    if guest.arg(0) != 0x14 and byte(guest.arg(0) - 0x14 + 0xE5):
        uc.mem_write(guest.arg(0) - 0x14 + 0x112, b"\1")
    return 0


def mixes():
    assert guest.arg(2) == 0
    guest.put(guest.arg(0) + 0x130 + 0x10 * guest.arg(1), *words(guest.arg(3), 4))
    return 0


def colors_cannon():
    assert guest.said(guest.arg(1)) == "MP_SamusMtl00_31" and guest.arg(2) == 0
    now["cannon"] = words(guest.arg(3), 4)
    return 1


def color_of_model():
    guest.put(guest.arg(3), *words(guest.arg(0), 4))
    return 1


def colors_model():
    assert guest.arg(1) == guest.arg(2) == 0
    guest.put(guest.arg(0), *words(guest.arg(3), 4))
    return 0


def scales():
    guest.put(guest.arg(0) + 0x124, *words(guest.arg(1), 3))
    return 0


def sound_begins():
    """0x2D12FC, of an audio part: the group and what limits it on the stack, and the rest as of an entity. It always goes along: what stays is 0x2D184C."""
    s = sounds_noted.stack
    return sounds_noted.begins(" ".join([f"sound {guest.said(guest.arg(3))}{sounds_noted.floats(5)}", *(str(each & 0xFF) for each in (s(2), s(3), 1, s(4), s(5)))]))


sounds_noted.listen()
for at, its in {0x20F0F0: script, 0x1C5C40: enable, 0x17FF4C: activate, 0x26A488: lambda: now["held"].get((guest.arg(0), guest.said(guest.arg(1))), 0), RESTARTS: restarts, FADES: fades, EMITS: emits, NOT: lambda: 0,
                COUNTS: lambda: 2, WITH_SCENE: lambda: uc.mem_write(guest.arg(0) + 0x10F, bytes([guest.arg(1)])) or 0, SPEED: lambda: guest.put(guest.arg(0) + 0xCC, uc.reg_read(S0)) or 0, 0x586048: colors_cannon, 0x5A4228: lambda: int(guest.arg(1) == 6),
                MIXES: mixes, SCALES: scales, SETS_ON: lambda: turn(guest.arg(0) - 0x14, guest.arg(1)) or 0, 0x581C04: lambda: emits(0x14), 0x1B7394: ends_after_last, 0x5E0E30: color_of_model, 0x5860A4: colors_model,
                0x1E15D8: lambda: now["records"].get(base.asked[0], 0), 0x1EB828: lambda: 1, 0x3A4F00: lambda: say("told of the burst"), 0x20EEC4: sounds_noted.ends, 0x2D12FC: sound_begins, 0x5AA63C: lambda: 1,
                0x1E9878: lambda: {"ABILITY": now["part"], "SPECIALENERGY": now["aeion"]}.get(guest.said(guest.arg(1)), 0), 0x1A5654: lambda: now["player"], 0x18406C: lambda: 0,
                0x1ED38C: lambda: int(bool(now["cant"]) and guest.said(guest.arg(1)) == "Cant Fire"), 0x309588: lambda: 0, 0x5AC4D4: lambda: 0, 0x1A9FE0: lambda: 0, 0x5B959C: lambda: 0,
                **{each: lambda: 0 for each in (0x51B79C, 0x2AF76C, 0x2AF958, 0x51AF38, 0x51B1F4, 0x2772BC, 0x277688, 0x2C25C8, 0x2C27B8, 0x2CD680, 0x2CD880,
                                                0x213E68, 0x213E78, 0x19BB6C, 0x19BC68, 0x2A1858)}}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
for at in (0x2AC270, 0x2A94F0, 0x5CC460, 0x271014, 0x270C60, 0x2A8E1C, 0x51A7C0, 0x51A8AC, 0x51B248):           # here the original's own
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
        guest.CALLED.pop(at)


class Original(base.Original):
    def __init__(self, has_fire, rate, shows, *costs):
        super().__init__(True)
        now["records"] = {}
        for name, (create, says) in TYPES.items():
            guest.call(says, 0)
            now["records"][name] = record = uc.reg_read(guest.R[0])
            guest.put(record + 4, base.RECORDS[1], create)
        for at, text in ((0x707D2C, b"ABILITY"), (0x708250, b"EnergyWave"), (0x708D8C, b"SPECIALENERGY"), (0x708958, b"MP_SamusMtl00_31"), (0x708230, b""), (0x708170, b"DEFAULT"), (0x708710, b"ITEM_WEAPON_CHARGE_BEAM"), (0x7086E4, b"ITEM_SCREW_ATTACK"), (0x707FA8, b"Cant Charge"), (0x707FAC, b"Cant Fire"), (0x749E20, b"Gun Unpossess Check Cant Fire"), (0x70857C, b"Ignore Input"), (0x7086C8, b"ITEM_CURRENT_SPECIAL_ENERGY")):
            guest.new_name(at, text)
        guest.put(0x7902C0 + 0x3C, rate)
        for i, at in enumerate(COSTS):
            guest.put(at, *costs[2 * i:2 * i + 2])
        guest.put(0x77B03C, *[bits(1)] * 3, bits(0.75), bits(1), bits(0.75))   # its sizes, from the static constructor before 0x634230
        guest.put(0x70EBF8, bits(1))
        now.update(cant=0, sounds=1, said=[], held={}, cannon=(0, 0, 0, 0))
        sounds_noted.said()
        larger = room(0x178)                                     # Samus's own part, which is larger
        uc.mem_write(larger, bytes(uc.mem_read(self.part, 0x144)))
        guest.put(larger, 0x6D28C0)
        self.part = larger
        guest.put(self.entity + 0x1A4, larger)
        guest.new_name(larger + 0x13C, b"")
        uc.mem_write(larger + 0x139, b"\0")                      # the constructor leaves it as it is, and a shot of the Beam Burst sets it first
        guest.put(self.entity + 0x140, room(0x40))
        guest.put(self.entity + 0x1AC, room(0x40))
        guest.put(self.entity + 0x3C, guest.name(b"samus"))
        self.other = word(word(guest.GAME + 0xF4) + 8)
        for at in (0x18C, 0x140, 0x1AC, 0x3C):
            guest.put(self.other + at, word(self.entity + at))
        guest.put(guest.GAME + 0xFC, plays := room(0xC))
        self.plays = plays
        guest.put(plays + 8, self.entity)
        now["player"] = self.entity
        guest.put(guest.GAME + 0x170, none := room(0x40))        # her reserve of Aeion, which she doesn't have
        guest.put(none, *[NOT] * 0x10)
        guest.put(vtable := room(0x100), *[SETS_ON] * 0x40)
        guest.put(calls := room(0x100), *[guest.RETURN] * 0x40)
        for at, its in ((0x7C, COUNTS), (0x4C, WITH_SCENE), (0x50, SPEED), (0x84, RESTARTS), (0x48, FADES), (0x2C, EMITS), (0x6C, MIXES), (0x10, SCALES)):
            guest.put(calls + at, its)
        self.shown = []
        for whose, names in ((self.entity, [*EFFECTS[:3 if has_fire else 2], *(each for i, each in enumerate(OF_GUNS) if shows >> i & 1)]), (self.other, EFFECTS)):
            guest.put(whose + 0x194, part := room(0x108))
            for i, name in enumerate(names):
                effect = now["held"][part, name] = room(0x160)
                guest.put(effect, calls, 0, 0x0509F001 if i == 1 else 0x0609F001)
                guest.put(effect + 0x14, vtable)
                uc.mem_write(effect + 0x10C, b"\1")
                guest.put(effect + 0x124, bits(1), bits(1), bits(1))
                if i == 1:
                    guest.put(effect + 0x114, item := room(0x10))
                    guest.put(item, *(bits(0.25 * (c + 1)) for c in range(4)))
                uc.mem_write(effect + 0x10F, b"\1")
                guest.put(effect + 0xCC, bits(-1))
                self.shown.append(effect)
        guest.put(self.entity + 0x11C, bits(1))
        self.model = room(0x320)                                 # a model of hers, for the one call
        guest.put(self.model + 8, self.entity)
        guest.new_name(self.model + 0x318, b"")
        self.aeion, self.abilities = room(0x40), room(0xD4)
        now.update(part=self.abilities, aeion=self.aeion)
        guest.put(self.aeion + 8, self.entity)
        guest.put(self.aeion + 0x30, bits(1000), bits(1000))
        guest.call(0x309C48, self.abilities)
        guest.put(self.abilities + 8, self.entity)
        guest.put(handle := room(12), 0, 1, self.aeion)
        guest.put(self.abilities + 0xA0, handle)
        kind = room(0x20)
        guest.new_name(kind, b"EnergyWave")
        guest.new_name(kind + 0x14, b"ITEM_SPECIAL_ENERGY_ENERGY_WAVE")
        amounts[self.inventory, "ITEM_SPECIAL_ENERGY_ENERGY_WAVE"] = amounts[self.inventory, "ITEM_WEAPON_CHARGE_BEAM"] = 1
        guest.call(0x326E94, 0)
        self.burst = uc.reg_read(guest.R[0])
        guest.put(listed := room(8), self.burst)
        guest.put(self.abilities + 0x30, listed, 1, 2)
        guest.call(word(word(self.burst) + 0x14), self.burst, self.abilities, kind)
        given, texts = room(0x34), b"".join(each.encode() + b"\0" for each in EFFECTS)
        guest.call(0x1D13D4, given + 8)
        uc.mem_write(filled := room(len(texts) + 1), texts)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, given + 8, filled, len(texts), 1)
        guest.call(0x1D1240, given + 8, 0, 0)
        guest.call(word(word(self.burst) + 0x30), self.burst, given)

    def gun(self, name):
        return next(gun for group in guest.rows(self.part + 0x6C, 0x18) for gun in map(word, guest.rows(group, 4)) if guest.said(gun + 0x10) == name)

    def do(self, what, *given):
        part, burst = self.part, self.burst
        if what == "gun":
            name, kind, group, says, bursts, rate, charges, old, none, *color = given
            texts = b"".join(each.encode() + b"\0" for each in ("", *(("", "", "") if none else ("burst", "charged", "boosted")), "", f"{name}_charges"))
            data = f"{name}\0{kind}\0third\0".encode() + bytes(4) + texts + struct.pack("<2i3I", group, 0, *color)
            self.told(0x2A874C, data + (b"" if old else f"{name}_fires\0{name}_ends\0".encode()))
            if says:
                self.told(0x2AAB5C, name.encode() + b"\0" + bytes([bursts]) + struct.pack("<I", rate))
            if charges:
                self.told(0x2AA934, name.encode() + (b"\0\0\0\0\0" if none else b"\0grows\0full\0ends\0lasts\0"))
        elif what == "fired":                                    # the one in use, though the part may not have asked for it
            guest.put(how := room(8), *given)
            gun = word(part + 0x9C)
            guest.call(word(word(gun) + 0x1C), gun, how)
        elif what == "filled":                                   # her melee gives her a full charge (0x2ABAB4)
            uc.reg_write(S0, given[0])
            guest.call(0x2ABAB4, part)
        elif what == "stops":
            guest.call(0x2AA8C8, part, 1)
        elif what == "drift":
            guest.put(self.entity + 0x11C, given[0])
        elif what == "cannon":
            guest.new_name(self.model + 0x318, b"" if given[0] == "-" else given[0].encode())
            guest.call(0x404EB4, self.model)
        elif what == "first":
            guest.call(0x2AC024, part)
        elif what == "select":
            guest.new_name(at := room(4), given[0].encode())
            guest.call(0x2AD648, part, at, 1, 0)
        elif what == "next":
            guest.call(0x2AABEC, part)
        elif what == "on":
            guest.call(0x594070, burst)
        elif what == "off":
            guest.call(word(word(burst) + 0x40), burst, 0)
        elif what == "usable":
            uc.mem_write(self.abilities + 0x86, bytes(given))
            guest.call(0x5946A4, burst)
        elif what == "aeion":
            guest.put(self.aeion + 0x34, given[0])
        elif what == "slow":
            guest.put(0x70EBF8, given[0])
        elif what == "cant":
            now["cant"] = given[0]
        elif what == "sounds":                                   # whether what has begun and what begins is heard from now on
            now["sounds"] = given[0]
        elif what == "ability":
            uc.reg_write(S0, given[0])
            guest.call(word(word(burst) + 0x1C), burst)
        elif what == "plays":
            who = self.other if given[0] else self.entity
            if who != now["player"]:
                guest.call(word(word(burst) + 0x24), burst, who)
                guest.put(self.abilities + 8, who)
                guest.put(self.plays + 8, who)
                now["player"] = who
        elif what == "level":
            guest.call(word(word(burst) + 0x2C), burst)
        elif what == "made_new":
            guest.call(0x2A945C, part)                           # Samus's own ends her spin too, which `spin_attack` has
        elif what == "cutscene":
            guest.call(0x34C198, part)
        elif what == "step":
            delta, deaf, count, *messages = given
            uc.mem_write(self.input + 0xC33, bytes([deaf]))
            guest.put(part + 0x60, count, at := room(0x18 * 8))
            for i in range(count):
                uc.mem_write(at + 0x18 * i, struct.pack("<HB", *messages[2 * i:2 * i + 2]))
            uc.reg_write(S0, delta)
            guest.call(0x2AC8D4, part)
        handle = word(part + 0x130)
        if handle:                                               # it is heard as long as the test says
            guest.put(handle, now["sounds"])
        gun, w, fires = word(part + 0x9C), lambda at: f"{word(at):x}", self.fires
        asks = word(fires + 0x30)
        # Scripts and who listens are written at once, sounds at the end of the request, as ours does.
        lines = now["said"] + sounds_noted.said()
        now["said"] = []
        lines += [f"fires {guest.said(asks + 0x10) if asks else '-'} {byte(fires + 0x34)} {word(fires + 0x38)} {byte(fires + 0x3C)} {byte(fires + 0x3D)}",
                  f"gun {guest.said(gun + 0x10) if gun else '-'} {word(part + 0xB0)} {byte(part + 0xC8)} {w(part + 0xCC)} {w(part + 0xC0)} {w(part + 0xC4)} {byte(part + 0xD0)} {byte(part + 0xD1)} {byte(part + 0xD9)} "
                  f"{byte(part + 0xDA)} {int(handle != 0)} {byte(part + 0x139)} {guest.said(part + 0x13C) or '-'} {byte(part + 0x140)} {word(part + 0x154)}"]
        guest.put(fires + 0x30, 0, 0, 0, 0)
        state = word(burst + 0x3C)
        lines += ["cannon" + "".join(f" {each:x}" for each in now["cannon"])]
        lines += [f"ability {state if state != 7 else word(word(burst + 0x10) + 8)} {byte(burst + 0x55)} {w(burst + 0x5C)} aeion {w(self.aeion + 0x34)}"]
        for effect in self.shown:
            line = f"effect {byte(effect + 0xE5)} {w(effect + 0x104)} {w(effect + 0xF8)} {w(effect + 0xFC)} {w(effect + 0x100)} {byte(effect + 0x10D)}"
            if word(effect + 8) >> 24 == 6:
                line += f" {byte(effect + 0x10C)} {byte(effect + 0x112)} {word(effect + 0x120)} {w(effect + 0x108)} {byte(effect + 0x10E)} {byte(effect + 0x10F)} {w(effect + 0xCC)}" + "".join(f" {each:x}" for each in words(effect + 0x130, 8))
            else:
                line += "".join(f" {each:x}" for each in (*words(word(effect + 0x114), 4), *words(effect + 0x124, 3)))
            lines.append(line)
        return lines


def requests(rng):
    color = lambda: [bits(a((0, 0.2, 0.729, 1))) for _ in range(3)]
    a, some = rng.choice, lambda chance: int(rng.random() < chance)
    names, kinds = ["plain"], [kind.decode() for kind in TYPES]
    yield "gun", "plain", a(kinds[:3] + ["CPowerBeamGun"]), 0, 1, some(0.8), a((0, 0, 1, 1, 2, 3, 0xFFFFFFFF)), 1, some(0.1), some(0.05), *color()
    names.append("ice")
    yield "gun", "ice", "CIceBeamGun", 1, some(0.1), some(0.3), a((0, 1)), some(0.8), some(0.1), some(0.1), *color()
    names.append("third")
    yield "gun", "third", a(kinds[:3] + ["CPowerBeamGun"]), 2, some(0.7), some(0.3), a((0, 1)), some(0.8), 0, some(0.3), *color()
    yield "first",
    if some(0.5):
        yield "select", a(names)
    held = 0
    for _ in range(rng.randrange(30, 80)):
        way = rng.random()
        if way < 0.72:
            messages = []
            if held or some(0.4):
                held = held - 1 if held else a((0, 1, 4, 12, 30))
                messages += [FIRE, 2]
            if some(0.04):
                messages += [SWITCH, 1]
            yield "step", bits(a((1 / 30, 1 / 30, 0.1, 0.4))), some(0.01), len(messages) // 2, *messages
            if some(0.6):
                yield "ability", bits(a((1 / 30, 0.1)))
        elif way < 0.86:
            yield (a(("on", "on", "on", "off")),)
            yield "ability", bits(1 / 30)
        elif way < 0.88:
            yield "select", a(names)
        elif way < 0.9:
            yield "next",
        elif way < 0.92:
            yield "plays", some(0.4)
        elif way < 0.96:
            yield a((("fired", a((1, 1, 2)), some(0.5)),) * 5 + (("stops",), ("filled", bits(0)), ("filled", bits(2)), ("drift", bits(a((1, 0.5)))), *[("cannon", a(("-", *names, "nobody")))] * 2))
        else:
            yield a((("usable", a((0, 1, 1, 1))), ("aeion", bits(a((1000, 1000, 1000, 20)))), ("slow", bits(a((1, 1, 0.5)))), ("cant", some(0.2)), ("cant", 0), ("sounds", some(0.3)), ("sounds", 1), ("sounds", 1),
                     ("level",), ("made_new",), ("cutscene",)))


def main():
    rng = random.Random("beam_burst")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        lines = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            lines.append(its.rstrip("\n"))
        return lines

    count = 0
    for _ in range(300):
        new = [int(rng.random() < 0.95), rng.choice((0, 1, 1, 2, 5)), rng.choice((255, 255, 255, rng.randrange(256))), *(bits(rng.choice((7, 15, rng.uniform(0, 30)))) for _ in range(6))]
        theirs, history, cannon = Original(*new), [], (0, 0, 0, 0)
        send("new", *new)
        for line in requests(rng):
            history.append(line)
            if line[0] == "fired" and line[1:] == (2, 1) and not new[2] & 8:
                history.pop()                                    # the original writes through null then
                continue
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}, {line}, after {history[-6:]}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
            for (_, name), effect in now["held"].items():
                if name in OF_GUNS and byte(effect + 0xE5):
                    found[f"shows {name}{', and ends' * byte(effect + 0x112)}"] += 1
            found["the cannon's color"] += now["cannon"] != cannon
            cannon = now["cannon"]
            for each in wanted:
                first, second, *_ = each.split()
                if first in ("sound", "ends"):
                    found[f"{first} {second.split('_')[-1]}"] += 1
                elif first == "script" or first == "told":
                    found[f"{first} {second}"] += 1
                elif first == "fires":
                    found["fires " + ("nothing" if second == "-" else "in the burst" if each.split()[3:5] == ["2", "1"] else "else")] += 1
                elif first == "gun":
                    found[f"{line[0]} in the burst"] += each.split()[2] == "2"
                    found["the ice comes back"] += each.split()[14] == "1"
    for each in ("fires in the burst", "fires else", "sound fires", "sound ends", "ends fires", "script OnAbilityEWBegin", "script OnAbilityEWEnd", "told of", "the ice comes back", "next in the burst", "cutscene in the burst", "the cannon's color", "script OnAbilityChargeCharged", *(f"shows {each}" for each in ("burst0, and ends", "burst1, and ends", "charged, and ends", "boosted", "boosted, and ends", "grows", "full", "lasts"))):
        if found[each] < 10:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
