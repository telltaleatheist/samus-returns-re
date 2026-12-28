#!/usr/bin/env python3
"""The lightning of a Gamma Metroid, ours (src/game/world/gamma_lightning.h, gamma_electric_pulse.h, gamma_ai.h) against the original's: what a discharge does as it begins, in a step and at its action's event
(0x4209F0, 0x42098C, 0x42097C), the same of the aimed one with the neck that turns to her (0x44891C, 0x448898, 0x44881C, 0x448608 with 0x59C0BC, 0x3163C0), the actor that a pulse leaves (0x3D8190), and that
actor as it begins play, waits, grows, hurts and goes (0x3669C0, 0x366378, 0x3665F0 with 0x366434, 0x366780, 0x366898), what its life part asks (0x366320), the lightning in the Gamma's mouth and on its shell
(0x311EC4, 0x312074), how both end with it (0x30FA4C), and for how long its action has its core protected (0x311DBC). States, places, colors and times are drawn.

Stood in for: as in `gamma_attacks`; an actor's effects (0x1C5C40, 0x17FF4C, 0x26A488, 0x1B7394 and what an effect's table has, `fx_component` has them), a model's colors and parts (0x5E0D98, 0x586214, 0x586048,
0x553F20), what the space finds (0x1BD84C: where circles touch), a number by its name (0x3D2264), the scripts (0x20F0F0), the making of an actor (0x1C8540) and its part (0x1E9878), and what every part does
as it steps, begins anew and is turned off (0x2499C8, 0x2498D0, 0x255890, 0x258084).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_attacks  # noqa: E402
from gamma_attacks import AIMED, AIMED_AIR, ATTACKS, DISCHARGE, PULSE, PULSE_AIR, S0, bits, byte, guest, now, out, room, stand_in, uc, word  # noqa: E402
from gamma_ai import real  # noqa: E402

FANGS = ("lightningfangc", "lightningfangl", "lightningfangr", "lightninghead")
SHELL = ("MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01")
PART = "C01_Electricity_Ch"
CORE = "coreprotected"
BOMB = ("bombmodel", "bombparticles")
ACTS = guest.RETURN + 0xC00                           # what the made-up tables have
PLACE, SCALE, ALPHA, ON, OFF, HIT, LIFE = (ACTS + 4 * i for i in range(7))
HARDLY = 0x6C85A0
RADIUS = 10.0
found = collections.Counter()
text = lambda at: guest.text_at(at).decode()                                                         # noqa: E731


class Effect:
    def __init__(self, name):
        self.name, self.particles = name, name != BOMB[0]
        self.on, self.emits, self.ending, self.place, self.scale, self.alpha = 0, 1, 0, (0, 0, 0), (bits(1),) * 3, bits(1)
        self.at = room(0x1D8)
        guest.put(self.at, Original.table, 0, (6 if self.particles else 5) << 24)

    def turn(self, on):
        if self.on != on:
            self.on, self.ending = on, 0

    def say(self):
        more = f"{self.emits} {self.ending}" if self.particles else f"{self.alpha:x}"
        return f"{self.name} {self.on} {more} at " + " ".join(f"{each:x}" for each in (*self.place, *self.scale))


def effect(at):
    return next(each for each in now["effects"].values() if at in (each.at, each.at + 0x14))


def enable():
    its = now["effects"].get(guest.said(guest.arg(1)))
    if its:
        its.turn(guest.arg(2))
    return 0


def activate():
    its = now["effects"].get(guest.said(guest.arg(1)))
    if its:
        if guest.arg(2):
            its.turn(1)
        its.emits = guest.arg(2)
        if guest.arg(3) and its.on:
            its.ending = 1
    return 0


def ends():
    its = effect(guest.arg(0))
    its.ending = int(its.on)
    return 0


def of_effect(name, count):
    def take():
        its = effect(guest.arg(0))
        to = guest.words(guest.arg(1), 3) if count else uc.reg_read(S0)
        if not count or any(abs(real(old) - real(new)) > real(word(HARDLY)) for old, new in zip(getattr(its, name), to)):   # an effect passes over what is hardly a change
            setattr(its, name, to)
        return 0
    return take


def mix(how):
    def do():
        name = guest.said(guest.arg(1))
        if how == "get":
            guest.put(guest.arg(3), *now["mix"][name])
        elif how == "set":
            now["mix"][name] = guest.words(guest.arg(3), 4)
        else:
            now["changes"].append(f"{SHELL.index(name)} to " + " ".join(f"{each:x}" for each in guest.words(guest.arg(3), 4)) + f" in {uc.reg_read(S0):x}")
        return 1
    return do


def show_part():
    if guest.said(guest.arg(1)) != PART:
        raise SystemExit("another part")
    now["shown"] = guest.arg(2)
    return 0


def tag():
    guest.put(guest.arg(2), now["spans"].get(guest.said(guest.arg(1)), 0), 0)
    return 1


def finds():
    """The circles that touch, in their order."""
    shape, place, listener = guest.arg(2), guest.arg(3), word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    radius, x = real(word(shape + 0x4C)), real(word(place + 0xC))
    count = 0
    for at, collider, layer in now["bodies"]:
        if layer and guest.arg(1) == 0x20 and abs(at - x) <= radius + RADIUS:
            guest.put(handle := room(0xC), 0, 100, collider)
            for _ in range(2 if abs(at - x) >= abs(radius - RADIUS) else 1):   # where the two cross, or once for one within the other
                if count < 8:
                    guest.put(listener + 8 + 0x38 * count, handle)
                    count += 1
    guest.put(listener + 4, count)
    return int(count > 0)


def damage():
    uc.reg_write(S0, now["damage"] if guest.text_at(guest.arg(0)) == b"fDamageGammaElectricPulse" else 0)
    return 0


def hits():
    which = now["lives"].index(guest.arg(0))
    out.append(f"hits {which} {word(guest.arg(1) + 4):x} {guest.said(guest.arg(1) + 0x68)}")
    return now["answers"][which]


def made():
    self = Original.now
    if guest.said(guest.arg(2)) != "gammaelectricpulse":
        raise SystemExit("another actor")
    guest.put(self.out + 0x30, 0, *[bits(-1)] * 3)
    guest.new_name(self.out + 0x40, b"")
    return self.actor


def put_at():
    for offset, value in zip((0x70, 0x80, 0x90), guest.words(guest.arg(1), 3)):
        guest.put(guest.arg(0) + offset, value)
    return 0


def set_life():
    guest.put(guest.arg(0) + 0x38, uc.reg_read(S0))
    return 0


def reads():
    guest.put(guest.arg(1), now["time"])
    return 0


def turned(on):
    def do():
        control = word(guest.arg(0) + 0x14)
        if (real(word(control + 4)) > 0) != on:
            guest.put(control + 4, bits(1.0 if on else 0.0))
            out.append(f"neck turned {'on' if on else 'off'}")
        return 0
    return do


STANDS = {0x1C5C40: enable, 0x17FF4C: activate, 0x26A488: lambda: now["effects"][guest.said(guest.arg(1))].at if guest.said(guest.arg(1)) in now["effects"] else 0, 0x1B7394: ends, 0x5E0D98: mix("get"),
          0x586048: mix("set"), 0x586214: mix("change"), 0x553F20: show_part, 0x1BD84C: finds, 0x3D2264: damage, 0x20F0F0: lambda: now["calls"].append(text(guest.arg(1))) or 1, 0x1C8540: made, 0x1D73E0: put_at,
          0x2499C8: lambda: 0, 0x2498D0: lambda: guest.arg(0), 0x255890: lambda: 0, 0x258084: lambda: 0, 0x1D71EC: lambda: out.append("goes") or 0, 0x1D1230: reads, 0x1D1240: lambda: 0,
          PLACE: of_effect("place", 3), SCALE: of_effect("scale", 3), ALPHA: of_effect("alpha", 0), ON: turned(True), OFF: turned(False), HIT: hits, LIFE: set_life}


class Original(gamma_attacks.Original):
    def __init__(self):
        super().__init__()
        Original.now = self
        for each in (0x311EC4, 0x312074):            # the original's own here
            if each in guest.HOOKS:
                uc.hook_del(guest.HOOKS.pop(each))
                guest.CALLED.pop(each)
        for at, its in STANDS.items():
            stand_in(at, its)
        stand_in(0x1ED304, tag)
        a = self.gamma
        for at, name in ((0x72C69C, "Gamma FX Mouth"), (0x72C6A0, "Gamma FX Shell"), (0x72C6A4, PART), (0x72C6A8, SHELL[0]), (0x72C6AC, SHELL[1]), (0x72C684, CORE), (0x708978, "neck"), (0x72C2B8, "neck"),
                         (0x72A980, "ELECTRICPULSE"), (0x70F384, "Time"), (0x708E94, "Time"), *((0x7858C4 + 4 * i, each) for i, each in enumerate(FANGS))):
            guest.new_name(at, name.encode())
        guest.put(0x72C64C, 4)
        guest.put(0x76F260, room(0x70))
        guest.put(0x7936D8, 0, 0, 0)
        for offset, value in ((0xDE4, 0), (0xDE8, 0), (0xDEC, 0), (0xD88, 0), (0xD8C, 0), (0xD80, 0)):
            guest.put(a + offset, value)
        Original.table = room(0x80)
        guest.put(Original.table, *[PLACE] * 3, PLACE, SCALE)
        guest.put(Original.table + 0x64, ALPHA)
        now.update(parts={}, effects={each: Effect(each) for each in (*FANGS, CORE, *BOMB)}, mix={each: (bits(1),) * 4 for each in SHELL}, changes=[], shown=1, calls=[], spans={}, bodies=[], lives=[], answers=[], damage=0, time=0)
        self.fx, self.model, self.script, self.held, self.drawn, self.neck, self.control = room(0x100), room(0x2E4), room(0x70), room(0x200), room(0x100), room(0x7C), room(0x58)
        guest.put(self.model + 0x30, self.held)
        guest.put(self.held + 0xF0, self.drawn)
        guest.put(neck := room(0x80), *[0] * 32)
        guest.put(neck + 0x60, ON, OFF)
        guest.put(self.neck, neck)
        guest.put(self.neck + 8, part := room(0x10))
        guest.new_name(part + 4, b"neck")
        guest.put(self.neck + 0x14, self.control)
        guest.put(self.neck + 0x74, bits(10), bits(10))
        guest.put(word(self.animations[0] + 0x30) + 0x9C, controls := room(4), 1)
        guest.put(controls, self.neck)
        # The pulse's actor: one that is made, and one that lives.
        self.actor, self.out, self.pulses, self.ball_of_it = room(0x1C8), room(0x58), room(0x1C8), room(0x58)
        for entity, part in ((self.actor, self.out), (self.pulses, self.ball_of_it)):
            guest.put(part + 8, entity)
            guest.put(entity + 0x124, handle := room(0xC))
            guest.put(handle + 4, 100, entity)
        guest.put(self.entity + 0x124, handle := room(0xC))
        guest.put(handle + 4, 100, self.entity)
        guest.new_name(self.ball_of_it + 0x40, b"fDamageGammaElectricPulse")
        for i, each in enumerate(BOMB):
            guest.new_name(self.ball_of_it + 0x48 + 4 * i, each.encode())
        self.life = room(0xB4)
        guest.put(self.life, table := room(0x100))
        guest.put(table + 0x80, LIFE)
        self.hit_table = room(0x100)
        guest.put(self.hit_table + 0x8C, HIT)
        guest.put(0x76F314, game := room(0x400))
        guest.put(game + 0x318, level := room(0x600))
        guest.put(level + 0x4D8, room(0xEC))
        everything = gamma_attacks.Every()
        now["is"].update({each: everything for each in (self.neck, self.out, self.ball_of_it, self.life)})

    def say(self):
        a = self.gamma
        out.append("effects " + ", ".join(each.say() for each in now["effects"].values()))
        out.append("mix " + " ".join(f"{each:x}" for name in SHELL for each in now["mix"][name]) + f" part {now['shown']}")
        out.extend("change " + each for each in now["changes"])
        out.append("scripts " + " ".join(sorted(now["calls"])))
        now["changes"].clear(), now["calls"].clear()
        out.append(f"seen for {word(a + 0xDEC):x} protected {word(a + 0xD88):x} {byte(a + 0xD8C)}")

    def do(self, what, *given):
        a, its, entity = self.gamma, self.settings, self.entity
        if what == "parts":
            fx, model, script, animation = given
            for offset, part, is_there in ((0x194, self.fx, fx), (0x160, self.model, model), (0x140, self.script, script), (0x15C, self.animations[0], animation)):
                guest.put(entity + offset, part if is_there else 0)
            guest.put(self.pulses + 0x194, self.fx if fx else 0)
        elif what == "lightning":
            mouth, shell, delta, *colors = given
            for i, each in enumerate(SHELL):
                now["mix"][each] = tuple(colors[4 * i:4 * i + 4])
            now["spans"] = {"Gamma FX Mouth": mouth * 16, "Gamma FX Shell": shell * 16}
            guest.call(0x311EC4, a)
            uc.reg_write(S0, delta)
            guest.call(0x312074, a)
            self.say()
        elif what == "off":
            protects, left, seen = given
            uc.mem_write(a + 0xD8C, bytes([protects]))
            guest.put(a + 0xD88, left)
            guest.put(a + 0xDEC, seen)
            guest.call(0x30FA4C, a)
            self.say()
        elif what == "happens":
            kind, has, is_float, value, left = given
            guest.put(a + 0xD88, left)
            now["time"] = value
            guest.put(rows := room(0x18), 1, 0, ord("f"), guest.hash_of(b"Time"), 4, ord("f" if is_float else "i"))
            guest.put(values := room(0x54), rows, 2 if has else 1)
            guest.call(0x311DBC, a, kind, values)
            out.append(f"protected {word(a + 0xD88):x}")
        elif what == "discharge":
            does, on, since, lasts, delta = given
            at, own = a + ATTACKS[DISCHARGE][0], its + ATTACKS[DISCHARGE][1]
            uc.mem_write(at + 0x18, bytes([on]))
            guest.put(at + 0x1C, since)
            guest.put(own + 0x90, lasts)
            if does == 2:
                uc.reg_write(S0, delta)
            guest.call((0x4209F0, 0x42097C, 0x42098C)[does], at)
            out.append(f"on {byte(at + 0x18)} for {word(at + 0x1C):x}")
        elif what == "aimed":
            in_air, does, on, looks, since, lasts, delta, has_end, shows, target = given
            which = AIMED_AIR if in_air else AIMED
            at, own = a + ATTACKS[which][0], its + ATTACKS[which][1]
            uc.mem_write(at + 0x18, bytes([on]))
            guest.put(at + 0x1C, since)
            uc.mem_write(at + 0x20, bytes([looks]))
            guest.put(own + 0x90, lasts)
            guest.new_name(own + 0x8C, b"itsend" if has_end else b"")
            guest.put(self.control + 4, bits(shows))
            now["target"] = self.target if target else 0
            if does == 2:
                uc.reg_write(S0, delta)
            guest.call((0x44891C, 0x448608, 0x448898, 0x44881C)[does], at)
            out.append(f"on {byte(at + 0x18)} looks {byte(at + 0x20)} for {word(at + 0x1C):x}")
            n = self.neck
            out.append("neck " + " ".join(f"{each:x}" for each in (word(n + 0x28), word(n + 0x2C), *guest.words(n + 0x40, 6), word(n + 0x58), *guest.words(n + 0x68, 3), word(n + 0x78))))
        elif what == "places":
            for whom, places in ((entity, given[:3]), (self.target, given[3:6]), (self.pulses, given[6:9])):
                for offset, value in zip((0x70, 0x80, 0x90), places):
                    guest.put(whom + offset, value)
        elif what == "leaves":
            in_air, *numbers = given
            which = PULSE_AIR if in_air else PULSE
            guest.put(its + ATTACKS[which][1] + 0x84, *numbers)
            now["parts"][(self.actor, "ELECTRICPULSE")] = self.out
            guest.call(0x3D8190, a + ATTACKS[which][0])
            out.append("left " + " ".join(f"{word(self.actor + each):x}" for each in (0x70, 0x80, 0x90)) + " " + " ".join(f"{word(self.out + 0x34 + each):x}" for each in (0, 4, 8))
                       + f" '{guest.said(self.out + 0x40)}' {int(word(word(self.out + 0x30) + 8) == entity)}")
            self.say()
        elif what == "begins":
            whose, *numbers = given
            ball = self.ball_of_it
            guest.put(ball + 0x30, word(entity + 0x124) if whose else 0, *numbers)
            guest.call(0x366378, ball)
            guest.new_name(ball + 0x40, b"fDamageGammaElectricPulse")
            guest.put(a + 0xD80, 0)
            guest.put(ball + 0x50, 0, 0)
            guest.call(0x3669C0, ball)
            out.append(f"out {int(bool(word(a + 0xD80)) and word(word(a + 0xD80) + 8) == self.pulses)}")
            self.say()
        elif what == "bodies":
            now["damage"], *bodies = given
            now["bodies"], now["lives"], now["answers"] = [], [], []
            for i in range(0, len(bodies), 4):
                x, layer, kind, answer = bodies[i:i + 4]
                collider, part, whose, life = room(0xC0), room(0x40), room(0x1C8), room(0xB4)
                now["is"][part] = gamma_attacks.Every()
                guest.put(life, self.hit_table)
                guest.put(collider + 8, part if kind else 0)
                guest.put(part + 8, whose)
                guest.put(whose + 0x12C, life if kind > 1 else 0)
                now["bodies"].append((real(x), collider, layer))
                now["lives"].append(life)
                now["answers"].append(answer)
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x3665F0, self.ball_of_it)
            out.append(f"for {word(self.ball_of_it + 0x44):x}")
            self.say()
        elif what == "breaks":
            life, going, is_there, loses = given
            guest.put(self.life + 0x38, life)
            uc.mem_write(self.pulses + 0x40, bytes([going]))
            guest.put(self.pulses + 0x12C, self.life if is_there else 0)
            guest.put(hit := room(0x80), 0, loses)
            guest.call(0x366320, self.ball_of_it, hit)
            out.append(f"breaks {int(uc.reg_read(guest.R[0]) == 1)} {word(self.life + 0x38):x}")
            uc.mem_write(self.pulses + 0x40, b"\0")
        else:
            return super().do(what, *given)
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    often = lambda chance: int(rng.random() < chance)                                                # noqa: E731
    place = lambda: tuple(bits(rng.uniform(-900, 900)) for _ in range(3))                            # noqa: E731
    yield "settings", a((0, 1)), *(bits(rng.uniform(0, 9)) for _ in gamma_attacks.GIVEN)
    for _ in range(6):
        yield "parts", often(0.9), often(0.9), often(0.8), often(0.95)
        for _ in range(12):
            alphas = [bits(a((0, 1, 0.0005, 0.9995, 0.002, 0.998, rng.random()))) for _ in range(2)]
            yield "lightning", a((0, 0, 1, 2)), a((0, 0, 1, 2)), bits(a((1 / 60, 1 / 30, 0.4, 1))), *(each for alpha in alphas for each in (*(bits(rng.random()) for _ in range(3)), alpha))
            if often(0.15):
                yield "off", often(0.5), bits(a((0, 0, 1))), bits(a((0, 0.5)))
        for _ in range(6):
            is_float = often(0.6)
            yield "happens", a((27, 27, 27, 26, 7)), often(0.8), is_float, bits(rng.uniform(-1, 4)) if is_float else rng.randrange(5), bits(a((0, 2, 0.5)))
            since, lasts = rng.uniform(0, 3), rng.uniform(0, 3)
            yield "discharge", rng.randrange(3), often(0.8), bits(since), bits(lasts), bits(1 / 60)
        for _ in range(12):
            yield ("her", a((0, 0, 0, 0, 2)), often(0.6) | often(0.3) << 1, a((0, 1, 1)), bits(1), often(0.5), bits(0), bits(a((0, 100, -100))), 2, bits(0), 0, 0)
            yield "places", *place(), *place(), *place()
            yield "aimed", often(0.5), a((0, 1, 1, 1, 2, 2, 3)), often(0.4), often(0.6), bits(rng.uniform(0, 3)), bits(rng.uniform(0, 3)), bits(1 / 60), often(0.8), often(0.5), often(0.9)
        for _ in range(2):
            yield "leaves", often(0.5), *(bits(rng.uniform(0, 900)) for _ in range(3))
        for _ in range(3):
            waits, reach, grows = rng.uniform(0, 0.3), rng.uniform(300, 900), rng.uniform(0.05, 0.4)
            here = rng.uniform(-900, 900)
            yield "places", *place(), *place(), bits(here), 0, place()[0]
            yield "begins", often(0.8), bits(waits), bits(reach), bits(grows)
            for _ in range(round((waits + grows) * 30) + 3):
                if often(0.3):
                    bodies = [(bits(here + a((-1, 1)) * rng.uniform(0, 1.2) * reach), often(0.8), a((0, 1, 2, 2, 2)), a((0, 0, 1, 7))) for _ in range(rng.randrange(5))]
                    yield "bodies", bits(rng.uniform(1, 90)), *(each for body in bodies for each in body)
                yield "step", bits(1 / 30)
            yield "breaks", bits(a((0, 5, 50))), often(0.1), often(0.9), bits(a((0, 5, 20)))


def main():
    rng = random.Random("gamma_lightning")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(40):
        theirs = Original()
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            if line[0] == "settings":                # `gamma_attacks` compares them
                continue
            count += 1
            for each in wanted:
                words = each.split()
                found.update([" ".join(words[:2]) if words[0] in ("on", "breaks", "out") else words[0]] if words[0] != "scripts" else words)
                found.update(["neck " + words[2]] if each[:11] == "neck turned" else ())
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in ("OnFXMouthStart", "OnFXMouthEnd", "OnFXShellStart", "OnFXShellEnd", "OnBombFire", "change", "hits", "goes", "left", "neck on", "neck off", "on 0", "on 1", "breaks 0", "breaks 1", "out 0", "out 1", "plays"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['hits']} hits, {found['goes']} pulses gone, {found['change']} changes of its shell, its neck turned to her {found['neck on']} times")


if __name__ == "__main__":
    main()
