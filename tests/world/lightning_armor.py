#!/usr/bin/env python3
"""The Lightning Armor, ours (src/game/world/energy_shield.h) against the original's (vtable 0x6D47E0): a hit while it is on (0x37A508), by drawn ones who hit, with what becomes of them (0x5B7688;
0x5BABB4, 0x5C3C5C, 0x5C547C, 0x5CAC70), what it costs of her Aeion and what of the hit is left (0x37309C, 0x3734F8, 0x37367C, 0x5B77BC), whether one hits again too soon (0x5B7620) and whether what
is lost is given back (0x5A99A4); and how it goes on and off and what it counts meanwhile (0x37271C, 0x37256C, 0x3723E8, 0x37A24C). After each request the hit, the ability, her Aeion, the sounds, the
effects that are fired and the actions that begin are compared.

Stood in for: her items, the action's tags (0x1ED38C, 0x5B342C), what a class is (0x1EB828), sounds (0x593220, 0x593378, 0x1B1CA8: that they are asked for), scripts (0x20F0F0) and the firing of an effect
(0x1A058C). What it does to who hits (their +0xF0, +0xF4 and +0xF8) is compared as it is asked for; `armor_shocks` has what comes of it. Not compared: that her blow strikes who hits (0x3090D8), her look and the lightning about her (0x373228,
0x37A100, 0x372934, which `lightning_armor_in_play` has on pictures), and what her script is told. The number that a kind of damage has of its own is given for the name
that is asked for (0x5A4CDC). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import abilities as ab  # noqa: E402
import effects_noted  # noqa: E402
import tanks_noted  # noqa: E402
from life import amounts, bits, byte, guest, room, uc, word  # noqa: E402

ARMOR, ITEM, TUNABLES = b"EnergyShield", b"ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", 0x77A788
NAMES = {0x7049F8: b"", 0x70E444: b"Lightning Armor Behavior", 0x70E448: b"Reaction", 0x708220: b"Electrified", 0x707CE4: b"CONTROLLER", 0x70E438: b"FLEECHSWARMEFFECTS", 0x70E43C: b"electrifiedloop",
         0x70E440: b"system/fx/generic/energyblock.bcptl", 0x70E450: b"fDamageTsumuriAlternativeAcidDrool", 0x708218: b"electrify", 0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT",
         0x70E424: b"actors/samus/lightningarmour_loop.wav", 0x70E45C: b"actors/samus/ener_shieldend.wav", 0x70E458: b"actors/samus/ener_shieldinit.wav", 0x70E454: b"actors/samus/ener_shieldloop.wav",
         0x708170: b"DEFAULT", 0x7406AC: b"Flame", 0x7406A8: b"ShortFlame", 0x708928: b"MP_EnergyShieldMtl00"}
NUMBERS = (0.5, 0.25, 0.75, 7, 5, 20, 50, 6, 4, 3, 2, 8, 9)      # from +0x38 on, as good as any
WEAPON, DROOL, PUSHES, THROWS, SHOCKS, SWARMS = (guest.RETURN + at for at in (0xA10, 0xA20, 0xA30, 0xA40, 0xA50, 0xA60))
REACTS = {"base": 0x5BABB4, "moheek": 0x5C3C5C, "tsumuri": 0x5C547C, "wallfire": 0x5CAC70}
DAMAGES = (b"", b"fDamageAlphaDefault", b"fDamageTsumuriAlternativeAcidDrool", b"fDamageOfNobody")
MULTIPLIERS = {b"fDamageAlphaDefaultConsumptionMultiplier": 0.5, b"fDamageTsumuriAlternativeAcidDroolConsumptionMultiplier": 3,
               b"fDamageAlphaDefaultElectricMeleeConsumptionMultiplier": 0.375, b"fDamageTsumuriAlternativeAcidDroolElectricMeleeConsumptionMultiplier": 1.75}
COLLIDERS = (b"Body", b"electrify", b"Flame", b"ShortFlame")
ANIMATED, ELECTRIFIED, DEAD, TRIGGER, IS_WEAPON, IS_DROOL, NO_AI, HAS_ATTACKS, IS_SWARM = (1 << i for i in range(9))
found = collections.Counter()
said = ab.base.out


def floats(count):
    return [uc.reg_read(ab.base.S0 + i) for i in range(count)]


def stack(i):
    return word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)


def sounds(loops_at):
    def its():
        # In r0 the handle that comes back, then who, the kind and the file.
        said.append(f"sound {guest.said(guest.arg(3))} " + " ".join(f"{n:x}" for n in floats(5)) + f" {stack(loops_at)}")
        guest.put(guest.arg(0), 0, 0)
        return 0
    return its


def crackles():
    assert floats(5) == [bits(each) for each in (0.4, 500, 3000, 0.9, 0.2)]
    found["crackles"] += 1
    handle = room(8)
    guest.put(handle, room(4), 77)
    guest.put(guest.arg(0), handle, 77)
    return 0


def tag_says():
    who = ab.now["who"].get(guest.arg(0))
    if who is None or who["says"] < 0 or guest.said(guest.arg(1)) != "Lightning Armor Behavior":
        return 0
    guest.put(guest.arg(3), who["says"])
    return 1


def has_tag():
    who = ab.now["who"].get(guest.arg(0) - 0x1000)
    return int(who is not None and who["how"] & ELECTRIFIED and guest.said(guest.arg(1)) == "Electrified")


def action_says():                                   # what the attack's action says of its damage
    who = ab.now["parts"].get(guest.arg(0))
    assert guest.arg(1) == 0
    if not who["said"]:
        return 0
    guest.new_name(guest.arg(2), DAMAGES[who["said"]])
    return 1


def is_class():
    who = ab.now["parts"].get(guest.arg(0))
    if guest.arg(1) in (WEAPON, DROOL):
        return int(who is not None and bool(who["how"] & (IS_WEAPON if guest.arg(1) == WEAPON else IS_DROOL)))
    return 1


def part_of_her():
    name = guest.said(guest.arg(1))
    if name == "CONTROLLER":
        return ab.now["leaders"].get(guest.arg(0), 0)
    return ab.now["leeches"] if name == "FLEECHSWARMEFFECTS" else {"ABILITY": ab.now["part"], "SPECIALENERGY": ab.now["aeion"]}.get(name, 0)


def writes():
    form, text = guest.text_at(guest.arg(1)), guest.text_at(guest.arg(2))
    uc.mem_write(guest.arg(0), form.replace(b"%s", text) + b"\0")
    return 0


def number_of():
    name = guest.text_at(guest.arg(1))
    if name not in MULTIPLIERS:
        return 0
    guest.put(guest.arg(2), bits(MULTIPLIERS[name]))
    found["multiplied"] += 1
    return 1


def plays():
    said.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(ab.base.S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def does(what):                                      # to who hits
    def its():
        by = f"{ab.now['ais'][guest.arg(0)]} {int(guest.arg(1) == ab.now['her'])}"
        if what == "throws":
            return said.append(f"throws {by}") or 0
        w = " ".join(f"{each:x}" for each in guest.words(guest.arg(2) + 4, 12))
        return said.append(f"{what} {by} {floats(2)[0]:x} {floats(2)[1]:x} {int(word(guest.arg(2)) != 0)} {w}") or 0
    return its


def swarm_meets():                                   # with the hit itself
    return said.append(f"swarm {ab.now['numbers'][guest.arg(0)]} {int(guest.arg(1) == ab.now['her'])} {int(guest.arg(2) == ab.now['hit'])}") or 0


STANDS = {0x5B342C: tag_says, 0x1ED38C: has_tag, 0x1EB828: is_class, 0x126044: lambda: 0, 0x1E9878: part_of_her, 0x11F1EC: lambda: WEAPON, 0x125DF8: lambda: DROOL, 0x1E1FF8: plays, 0x593220: sounds(2), 0x593378: sounds(1), 0x1B1CA8: crackles,
          SWARMS: swarm_meets, PUSHES: does("pushes"), THROWS: does("throws"), SHOCKS: does("shocks"), 0x3090D8: lambda: 0, 0x37A100: lambda: 0, 0x373228: lambda: 0, 0x372934: lambda: 0, 0x5A4CDC: number_of, 0x1035B8: writes, 0x2E4D80: action_says, 0x19BB40: lambda: 0,
          0x19BC04: lambda: 0, 0x586048: lambda: 0, 0x307608: lambda: 0,
          0x20EEBC: lambda: said.append(f"ends {guest.said(guest.arg(1))} {uc.reg_read(ab.base.S0):x}") or 0}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
effects_noted.listen()


class Original(ab.Original):
    WITH_EFFECTS = False                                    # it has its own

    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        said.clear()
        guest.put(TUNABLES + 0x38, *(bits(each) for each in NUMBERS))
        ab.ITEMS.setdefault(ARMOR, ITEM)
        self.life = room(0x100)
        guest.put(self.entity + 0x130, self.life)
        guest.put(self.life + 8, self.entity)
        guest.put(self.entity + 0x11C, bits(1))
        plays = room(12)
        guest.put(plays + 8, self.entity)
        guest.put(guest.GAME + 0xFC, plays)
        kind, self.armor = room(0x18), room(0x208)
        guest.new_name(kind, ARMOR)
        guest.new_name(kind + 0x14, ITEM)
        guest.call(0x37A9EC, self.armor)
        guest.put(self.armor + 0x1DC, bits(0.1), bits(0.7))      # as 0x372E10 has them
        listed = room(4)
        guest.put(listed, self.armor)
        guest.put(self.part + 0x30, listed, 1, 1)
        uc.mem_write(self.part + 0x9B, b"\1")                    # as its registered field has it
        amounts[ITEM.decode()] = bits(1)
        guest.call(0x5948CC, self.armor, self.part, kind)
        ab.now["leeches"] = room(0xD8)
        self.who, ab.now["who"], ab.now["parts"], ab.now["ais"], ab.now["her"], ab.now["leaders"], ab.now["numbers"] = [], {}, {}, {}, self.entity, {}, {}

    def meets(self, how, says, settings, reaction, weapon, damage, said_by_action):
        who = {"how": how, "says": says, "at": room(0x1C8), "said": said_by_action}
        at = who["at"]
        if how & ANIMATED:
            animation = room(0x1100)
            guest.put(animation + 0x30, animation + 0x1000)
            guest.put(at + 0x15C, animation)
            ab.now["who"][animation] = who
        if not how & NO_AI:
            ai, own, table, of_ai = room(0x820), room(0x100), room(0x60), room(0x100)
            guest.put(table + 0x40, REACTS[settings])
            guest.put(own, table)
            guest.put(own + 0xCC, reaction)
            guest.put(of_ai + 0xF0, PUSHES, THROWS, SHOCKS)
            ab.now["ais"][ai] = len(self.who)
            guest.put(ai, of_ai)
            guest.put(ai + 0x814, own)
            guest.put(at + 0x16C, ai)
        if how & IS_SWARM:
            ab.now["leaders"][at] = leader = room(0x70)
            ab.now["numbers"][leader] = len(self.who)
            guest.put(leader, table := room(0x100))
            guest.put(table + 0x8C, SWARMS)
        if how & TRIGGER:
            guest.put(at + 0x144, room(0x40))
        moves, settings_of, collides = room(0x40), room(0x80), room(0x40)
        guest.put(moves + 0x28, settings_of)
        guest.put(settings_of + 0x64, weapon)
        guest.put(at + 0x148, moves)
        guest.put(at + 0x1A0, collides)
        attacks, its = room(0xA0), room(0x80)
        for each in (settings_of + 0x34, its + 0x30):
            guest.put(each, *guest.words(guest.name(DAMAGES[damage]), 5))
        guest.put(attacks + 0x28, its)
        guest.put(at + 0x180, attacks if how & HAS_ATTACKS else 0)
        ab.now["parts"][attacks] = who
        ab.now["parts"].update({moves: who, collides: who})
        guest.put(at + 0x12C, life := room(0x60))
        uc.mem_write(life + 0x51, bytes([2 if how & DEAD else 0]))
        self.who.append(who)

    def hit(self, damage, by, flags, says, collider, kinds, name, *places):
        at = room(0x80)
        guest.call(0x20EE08, at)
        guest.put(at + 4, damage, self.who[by - 1]["at"] if by else 0)
        uc.mem_write(at + 0xC, bytes([flags & 1, flags >> 1 & 1, flags >> 2 & 1]))
        guest.put(at + 0x28, *places[:3])
        guest.put(at + 0x40, *places[3:6])
        guest.put(at + 0x50, says)
        if collider:
            hers = room(0x90)
            guest.new_name(hers + 0x28, COLLIDERS[collider - 1])
            guest.put(hers + 0x24, guest.hash_of(COLLIDERS[collider - 1]))
            for i in range(3):
                guest.put(hers + 0x40 + 0x10 * i, places[6 + i])
            guest.put(at + 0x54, hers)
        guest.put(at + 0x64, kinds)
        guest.new_name(at + 0x68, DAMAGES[name])
        return at

    def do(self, what, *given):
        armor, answer = self.armor, "-"
        if what == "meets":
            self.meets(*given)
        elif what == "time":
            guest.put(guest.GAME + 0x1860, given[0])
        elif what == "leeches":
            guest.put(ab.now["leeches"] + 0x30, given[0])
        elif what == "aeion":
            uc.reg_write(ab.base.S0, given[0])
            guest.call(0x168724, self.aeion)
        elif what == "tanks":
            tanks_noted.take(*given)
        elif what == "suits":
            amounts["ITEM_VARIA_SUIT"], amounts["ITEM_GRAVITY_SUIT"] = bits(given[0]), bits(given[1])
        elif what == "on":
            guest.call(0x594070, armor)
        elif what == "off":
            guest.call(0x593E38, armor, given[0])
        elif what == "usable":
            uc.mem_write(self.part + 0x86, bytes([given[0]]))
            guest.call(0x5946A4, armor)
        elif what == "step":
            uc.reg_write(ab.base.S0, given[0])
            guest.call(0x37A24C, armor)
        elif what == "costs":
            uc.mem_write(self.part + 0x9B, bytes([given[0]]))
        elif what == "blow":
            guest.call(0x37A398, armor, self.who[given[0]]["at"], 0, 1)
        elif what == "counters":
            hit = room(0x80)
            guest.call(0x20EE08, hit)
            guest.new_name(hit + 0x68, DAMAGES[given[2]])
            guest.call(0x372264, armor, self.who[given[0]]["at"], hit if given[1] else 0)
        elif what == "reacted":
            guest.call(0x5A47DC, guest.GAME)
            answer = str(uc.reg_read(guest.R[0]))
        elif what in ("hit", "again", "gives"):
            ab.now["hit"] = at = self.hit(*given)
            if what == "hit":
                guest.call(0x37A508, armor, at)
            elif what == "again":
                guest.call(0x5B7620, armor, at)
            else:
                guest.call(0x5A99A4, self.life, at)
            answer = f"{uc.reg_read(guest.R[0])} {word(at + 4):x} {byte(at + 0xC)} {byte(at + 0xE)}"
        w = lambda offset: f"{word(armor + offset):x}"       # noqa: E731
        handle = word(armor + 0x1E4)
        by = word(handle + 8) if handle else 0
        number = next((i + 1 for i, each in enumerate(self.who) if each["at"] == by), 0)
        lines = said[:] + effects_noted.said() + [tanks_noted.said()]
        said.clear()
        return lines + [f"answer {answer}", f"armor {self.state(armor)} {byte(armor + 0x55)} {w(0x5C)} {byte(armor + 0x15E)} {w(0x1D0)} {w(0x1D4)} {w(0x1D8)} by {number} {w(0x1E8)} {w(0x1EC)} "
                        f"{byte(armor + 0x1F0)} {int(word(armor + 0x200) != 0)} aeion {word(self.aeion + 0x34):x}"]


def requests(rng):
    a, some = rng.choice, lambda chance: rng.random() < chance
    number = lambda size: bits(rng.uniform(-size, size))     # noqa: E731
    for _ in range(4):
        how = sum(bit for bit, chance in ((ANIMATED, 0.8), (ELECTRIFIED, 0.15), (DEAD, 0.1), (TRIGGER, 0.2), (IS_WEAPON, 0.4), (IS_DROOL, 0.2), (NO_AI, 0.5), (HAS_ATTACKS, 0.6), (IS_SWARM, 0.15)) if some(chance))
        yield "meets", how, a((-1, -1, -1, 0, 1, 2, 3, 4, 5, 6)), a(list(REACTS)), rng.randrange(7), rng.randrange(7), rng.randrange(4), a((0, 0, 1, 2))
    time = 5.0
    yield "time", bits(time)
    yield ("on",)
    for _ in range(rng.randrange(10, 40)):
        what = rng.random()
        if what < 0.55:
            by = rng.randrange(5)
            kinds = a((0, 0, 0, 0x100, 0x20000, 0x2000000, 0x4000000, 0x10000000, 0x40000000, 0x80000, 0x40000, 0x200000, 0x20000000, 1 << rng.randrange(32)))
            places = [number(3000) for _ in range(3)] + [number(1) for _ in range(3)] + [number(3000) for _ in range(3)]
            yield (a(("hit", "hit", "hit", "again", "gives")), bits(a((30, 30, 5, 100, 0))), by, rng.randrange(8) if some(0.6) else 0, a((0x18, 0x18, 8, 0)), rng.randrange(5) if by else 0, kinds,
                   rng.randrange(4), *places)
        elif what < 0.62:
            yield a((("blow", rng.randrange(4)), ("counters", rng.randrange(4), a((0, 1)), rng.randrange(4)), ("reacted",)))
        elif what < 0.75:
            time += a((0.03, 0.05, 0.1, 0.4, 0.7, 1.1))
            yield "time", bits(time)
        elif what < 0.88:
            yield "step", bits(a((1 / 30, 1 / 30, 0.1, 0.5, 1)))
        elif what < 0.92:
            yield "aeion", bits(a((1000, 1000, 60, 30, 5, 0)))
        elif what < 0.93:
            yield "costs", a((0, 1, 1))
            yield "leeches", a((0, 1, 2))
        elif what < 0.94:
            yield "suits", a((0, 1)), a((0, 0, 1))
        elif what < 0.98:
            yield "on",
        elif what < 0.99:
            yield "usable", a((0, 1, 1))
        else:
            yield "off", a((0, 1))


def main():
    rng, tanks = random.Random("lightning_armor"), random.Random("tanks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        lines = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            lines.append(its.rstrip("\n"))
        return lines

    count = 0
    for _ in range(600):
        theirs, history, before = Original(), [], ""
        send("new", *(bits(each) for each in NUMBERS))
        for line in ab.with_tanks(requests(rng), tanks):
            history.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] == "hit":
                found[f"hit {wanted[-2].split()[1]}"] += 1
            elif line[0] in ("again", "gives"):
                found[f"{line[0]} {wanted[-2].split()[1]}"] += 1
            elif line[0] in ("blow", "counters", "reacted"):
                found[f"{line[0]} {wanted[-2].split()[1]}"] += 1
                found[f"{line[0]} costs"] += wanted[-1].split()[-1] != before
            before = wanted[-1].split()[-1]
            for each in wanted[:-2]:
                found[each.split()[0]] += 1
            if wanted != got:
                raise SystemExit(f"request {count}, {line}, after {history[-6:]}\n  original {wanted}\n  ours     {got}")
    for each in ("hit 5", "hit 0", "again 1", "again 0", "gives 1", "gives 0", "fired", "crackles", "sound", "ends", "plays", "multiplied", "pushes", "throws", "swarm", "shocks", "blow costs", "counters costs", "reacted 0", "reacted 1"):
        if found[each] < 50:
            raise SystemExit(f"hardly any case of {each}: {found}")
    if tanks_noted.found["Aeion"] < 30:
        raise SystemExit(f"hardly any tank used: {tanks_noted.found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
