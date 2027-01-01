#!/usr/bin/env python3
"""Whether a creature's attack may begin, ours (src/game/world/attack.h, attack_settings.h) against the original's (0x5E19D4 with 0x5E2D70, 0x5E2E84, 0x5AC04C, the settings'
0x5AC044 and 0x5AC03C, and a preset's 0x5B9784, 0x5A84FC), the pause after it (0x5E28E8, 0x5BA3EC), its action and name (0x5E26D4, 0x5E2E6C), the last ten attacks (0x25794C), an attack by its
name (0x5A3F74), whether the target is there and in reach of one that goes along the ground (0x259580) and the nodes of a behavior tree that ask for one and begin it (0x283610; 0x27AA68, 0x27A83C, 0x27A8E8, with 0x5A5F88, and 0x2744D4 with 0x256B58), and the one that lets a chosen one go (0x298AA4). What an attack, its settings, its preset and an AI
are made with (0x2EC3FC, 0x390538, 0x25C504) is the original's own. Numbers are NaN at times.

Stood in for: the action's tags (0x1ED38C, 0x1ED304), the target (0x19E80C), a part by its name (0x1E9878) and what a thing is (0x1EB828), a setting's text by its name (0x5A4BCC), whether the action is over (0x5B37F8),
whether an action may start and its start (0x2E45CC, 0x2E674C), random numbers (0x103580: ours). Not run, as ours leaves it out: the turns to
attack (an AI's +0xD9, the object at 0x76F228 but for who is in it, 0x255EA8), who holds the target (0x5A991C), a boss's attacks (+0x68),
what goes along walls, a free line to the target (0x5A39D4), and of a preset the places (+0x5C, +0x8C) and the room behind
(+0x48). `omega_attacks` has Samus as a ball, the planes at +0x5C, the places at +0x74 and how long a boss has been at an end (+0x50, +0x54). Which attack comes next (0x256CC4, 0x257BE4, 0x258794, a preset's 0x5BA428) goes by who is among those that may attack and how far off
(0x274AB8, 0x180B24, 0x5A4A78); the distances are drawn. So does how long it waits for the one it chose, and which it takes then (0x256930, 0x259B00). A boss's own way to order them (0x2584E4) is in `omega_attacks`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_attack  # noqa: E402
from ai_attack import NAN, S0, attack, base, bits, byte, guest, out, room, uc, word  # noqa: E402
import seen_near  # noqa: E402

NAMES = {0x70852C: b"Ignore Attack", 0x708784: b"KeepApplyingAfterAnimationIsFinished", 0x70891C: b"MOVEMENT", 0x708304: b"Flying", 0x708494: b"Hang", 0x7080F0: b"Crouch", 0x708508: b"ID",
         0x707E5C: b"ATTACK", 0x707D8C: b"AI", 0x707ED0: b"bEntityImpacted"}
ATTACKS = 4
AI, AI_PART, SAMUS, PRESET, SETTINGS, ATTACK = 0x79A674, 0x79A930, 0x791CE4, 0x77C4A0, 0x77BAC8, 0x77B898
SECTION_NUMBER, TURNS, TEXT_SETTING = 0x718D20, 0x76F228, "sCrazyEndAnim"
found, now = collections.Counter(), {"tags": (set(), set()), "target": 0, "random": [], "is": {}, "setting": "", "ignores": 0, "over": 0}


def tag():
    return int(guest.said(guest.arg(1)) in now["tags"][guest.arg(0) == attack.Original.trees[1]])


def tag_found():
    """0x1ED304, which also says where the tag is: its arguments are at +8, the names first."""
    if tag():
        guest.put(guest.arg(2), Original.now.ignores[now["ignores"]])
        return 1
    return 0


def setting():
    if guest.text_at(guest.arg(1)).decode() != TEXT_SETTING:
        return 0
    guest.put(guest.arg(2), *guest.words(Original.now.setting, 5))
    return 1


STANDS = {0x1ED38C: tag, 0x1ED304: tag_found, 0x19E80C: lambda: now["target"], 0x1E9878: lambda: now["parts"].get((guest.arg(0), guest.said(guest.arg(1))), 0),
          0x1EB828: lambda: int(now["is"].get(guest.arg(0)) == guest.arg(1)), 0x5A4BCC: setting, 0x103580: lambda: now["random"].pop(0), 0x5B37F8: lambda: now["over"]}
for each in (0x25794C, 0x1C5428, 0x2744D4, 0x256B58):
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
        guest.CALLED.pop(each)
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)

# The settings that are drawn: their places, and how many bytes.
FIELDS = ((0x28, 1), (0x29, 1), (0x2C, 4), (0x48, 4), (0x4C, 4), (0x50, 1), (0x51, 1), (0x54, 4), (0x58, 4), (0x5C, 4), (0x60, 4), (0x64, 4), (0x74, 4), (0x78, 4), (0x7C, 4))
PRESET_FIELDS = ((0xC, 1), (0x18, 4), (0x1C, 4), (0x20, 4), (0x44, 4), (0x4C, 1), *((offset, 4) for offset in range(0x28, 0x40, 4)), (0x40, 1), (0x41, 1), (0x24, 4))
AI_FIELDS = ((0x2E, 1), (0x198, 4), (0x1A0, 1), (0x1A4, 4), (0x1C0, 4), (0x2C4, 4), (0x2C8, 4), (0x2CC, 4), (0x2D4, 4), (0x7F4, 4), (0x8BC, 4), (0x8C1, 1), (0x8C4, 4), (0x8C8, 1))


def fill(at, fields, values):
    for (offset, size), value in zip(fields, values, strict=True):
        uc.mem_write(at + offset, value.to_bytes(size, "little"))


class Original(ai_attack.Original):
    def __init__(self):
        super().__init__()
        attack.Original.trees[:] = room(0xC0), room(0xC0)
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(SECTION_NUMBER, guest.hash_of(b"Params"))
        guest.put(0x77C4D8, 0, bits(1), 0)           # upward
        for each in (0x2559F8, 0x2559FC, 0x25BA58):   # one object each, made when it is first asked for: nobody is in them
            guest.put(word(each), 0)
        guest.put(TURNS, room(0x98))
        guest.put(word(TURNS) + 0x10, guest.ALLOCATOR, 5)
        table = word(self.ai)
        self.ai, self.ai_settings = room(0x924), room(0x1A8)
        guest.call(0x25C504, self.ai)
        guest.put(own := room(0x200), *guest.words(word(self.ai), 0x80))
        for offset in (0xAC, 0xB0, 0xC4):
            guest.put(own + offset, word(table + offset))
        guest.put(self.ai, own)
        guest.put(self.ai + 8, self.entity)
        guest.put(self.ai + 0x28, self.ai_settings)
        guest.put(self.ai + 0x814, self.ai_settings)
        self.attacks, self.their_settings = [room(0x10) for _ in range(ATTACKS)], [room(0x84) for _ in range(ATTACKS)]
        for each, its in zip(self.attacks, self.their_settings):
            guest.put(each, 0x6E0704, 0, self.entity, its)
            guest.call(0x2EC3FC, its)
        guest.put(self.ai + 0x818, ATTACKS, *self.attacks)
        self.moves, self.her_moves, self.setting, self.collider = room(0x3E4), room(0x400), room(0x14), room(0xC)
        guest.put(self.moves + 8, self.entity)
        guest.put(self.her_moves + 8, self.hers)
        guest.put(self.collider + 8, self.theirs)
        self.shapes = room(0x54), room(0x54)
        for animation, tree in zip(self.animations, attack.Original.trees):
            guest.put(animation + 0x30, tree)
        for shape, moves in zip(self.shapes, (self.moves, self.her_moves)):
            guest.put(shape, 0x6E74B8, *(bits(row == column) for row in range(4) for column in range(4)))
            guest.put(moves + 0x1BC, room(0x90))
        self.by_action = room(0x90), room(0x90)
        guest.put(self.moves, 0x6CD730)
        self.playing, node, notes = room(0xF8), room(0x90), room(0x18)
        guest.put(node + 0x10, 1)
        guest.put(node + 0x84, self.playing)
        guest.put(self.playing + 0xC8, notes)
        guest.put(attack.Original.trees[0] + 0xB4, nodes := room(4), 1)
        guest.put(nodes, node)
        self.ignores = room(0xC), room(0xC), room(0xC)   # it says nothing of it, that it keeps on, and that it doesn't
        for its, keeps in zip(self.ignores[1:], (1, 0)):
            guest.put(its + 8, says := room(0x80))
            guest.call(0x57CA80, says, 0x3D)
            guest.put(its_id := room(4), guest.hash_of(b"KeepApplyingAfterAnimationIsFinished"))
            guest.call(0x6BC7DC, says, its_id, keeps)
        self.can, self.act, self.cancel = room(0x34), room(0x34), room(0x1C)
        guest.put(self.cancel + 0xC, self.entity)
        guest.put(self.can + 0xC, self.entity)
        guest.put(self.act + 0xC, self.entity)
        now["is"] = {self.ai: AI, self.part: AI_PART, self.moves: 0x7915EC, self.her_moves: SAMUS, **{each: SETTINGS for each in self.their_settings}}

    def without_height(self):
        """Without a target the original reads through null for its height, and ours asks for none: it isn't asked. What it was."""
        heights = [(its, word(its + 0x74)) for its in self.their_settings]
        if not now["target"]:
            for its, _ in heights:
                guest.put(its + 0x74, bits(-1))
        return heights

    def do(self, what, *given):
        ai, part = self.ai, self.part
        if what == "attack":
            which, name, action, *values = given
            its = self.their_settings[which]
            guest.new_name(its + 0x24, name.strip("-").encode())
            guest.new_name(its + 0x20, action.strip("-").encode())
            fill(its, FIELDS, values)
            guest.put(its + 0xC, 0)
        elif what == "preset":
            which, *values = given
            its, preset = self.their_settings[which], room(0xA0)
            guest.call(0x390538, preset)
            now["is"][preset] = PRESET
            guest.put(preset + 0x10, its)
            fill(preset, PRESET_FIELDS, values)
            count = word(its + 0xC)
            if not word(its + 8) or not count:
                guest.put(its + 8, room(16))
            guest.put(word(its + 8) + 4 * count, preset)
            guest.put(its + 0xC, count + 1)
        elif what == "ai":
            forced, chosen, only_sideways, *values = given
            guest.new_name(ai + 0x8B8, forced.strip("-").encode())
            guest.put(ai + 0x1C4, self.attacks[chosen - 1] if chosen else 0)
            uc.mem_write(self.ai_settings + 0x99, bytes([only_sideways]))
            fill(ai, AI_FIELDS, values)
        elif what == "around":
            how, shows, may, plays, d8, dc, time, reach, her_reach, *places = given
            here, there, normal, angle = places[:3], places[3:6], places[6:9], places[9]
            hers = self.hers
            for bit, whose, offset, thing in ((1, self.entity, 0x148, self.moves), (1, self.entity, 0x158, self.moves), (2, self.entity, 0x190, part), (4, hers, 0x148, self.her_moves),
                                              (4, hers, 0x14C, self.her_moves), (4, hers, 0x150, self.her_moves)):
                guest.put(whose + offset, thing if how & bit else 0)
            guest.put(self.entity + 0x16C, ai)
            guest.put(self.entity + 0x15C, self.animations[0])
            guest.put(hers + 0x15C, self.animations[1])
            now["parts"] = {(self.entity, "AI"): ai, **({(self.entity, "ATTACK"): part} if how & 2 else {})}
            if how & 4:
                now["parts"][hers, "MOVEMENT"] = self.her_moves
            now["target"] = hers if how & 8 else 0
            uc.mem_write(self.her_moves + 0x81, bytes([how >> 4 & 1]))
            guest.put(self.her_moves + 0xA0, self.collider if how & 32 else 0)
            guest.put(self.her_moves + 0xC0, *normal)
            uc.mem_write(self.moves + 0x21C, bytes([shows]))
            ai_attack.now.update(may=may, plays=plays)
            guest.put(part + 0xD8, d8, dc)
            guest.put(guest.GAME + 0x1860, time)
            for whose, radius, at in ((self.entity, reach, here), (hers, her_reach, there)):
                guest.put(whose + 0xC0, radius)
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(self.entity + 0xA4, 0, angle, 0)
            seen_near.put(self.entity)
        elif what == "ground":
            closed, which, notes, *look = given[:6]
            uc.mem_write(ai + 0x68, bytes([closed]))
            for i, moves in enumerate((self.moves, self.her_moves)):
                usual, by_action = word(moves + 0x1BC), self.by_action[i]
                guest.put(moves + 0x1BC, usual, by_action if which >> i & 1 else 0)
                guest.put(by_action + 0x74, self.shapes[i])
                guest.put(usual + 0x74, 0 if which >> i & 1 else self.shapes[i])
                guest.put(self.shapes[i] + 0x44, *given[6 + 4 * i:10 + 4 * i])
            guest.put(self.moves + 0x48, *look)
            guest.put(self.playing + 0xCC, len(kinds := {0: (), 1: (0x93,), 2: (4, 0x93), 3: (4,)}[notes]))
            for i, kind in enumerate(kinds):
                guest.put(word(self.playing + 0xC8) + 12 * i + 4, kind)
            points = given[15:]
            guest.put(ai + 0x4C, first := room(4 + 12 * len(points)), len(points) // 2)
            for i in range(len(points) // 2):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
        elif what == "target":
            said = room(12)
            guest.call(0x259580, ai, said, said + 4, said + 8)
            out.append(f"reached {byte(said)} there {byte(said + 4)} line {word(said + 8):x}")
        elif what == "tags":
            now["tags"] = tuple({each.replace("~", " ") for each in its.split(",")} for its in given[:2])
            now["ignores"], now["over"] = (*given[2:], 0, 0)[:2]
        elif what == "values":
            text, its_setting = given
            self.text(self.setting, its_setting)
            if text != "-":
                data = b"sAttack\0" + text.encode() + b"\0"
                guest.call(0x2571C4, ai, base.Original.stream(None, data))
        elif what == "remember":
            uc.mem_write(guest.GAME + 0x1860, given[0].to_bytes(4, "little"))
            guest.call(0x25794C, ai, self.attacks[given[1]], 1)
            node, said = word(ai + 0x1E4), []
            while node:
                said.append(f"{self.attacks.index(word(node + 4))}:{word(node + 8):x}")
                node = word(node + 0x10)
            out.append(" ".join(said))
        elif what == "turns":
            guest.put(self.ai_settings + 0x60, *given[:2])
            for whose, joins, distance in ((self.entity, *given[2:4]), (self.hers, *given[4:6])):
                guest.call(0x274AB8 if joins else 0x180B24, word(TURNS), whose)
                node = word(word(TURNS) + 8)
                while node and word(word(node) + 8) != whose:
                    node = word(node + 0xC)
                if node:
                    guest.put(node + 4, distance)
            for whose in (self.entity, self.hers):
                guest.call(0x5A4A78, word(TURNS), whose)
                out.append(f"off {uc.reg_read(S0):x}")
        elif what == "choose":
            far, near, abused, by_distance, now["random"], _ = given
            now["random"] = now["random"][:]
            asked = room(0x30)
            guest.call(0x2E3E90, asked, self.entity, ai + 0x1DC)
            guest.put(asked + 4, far, near)
            uc.mem_write(asked + 0x10, bytes([abused]))
            heights = self.without_height()
            guest.call(0x256CC4, ai, asked, by_distance)
            for its, height in heights:
                guest.put(its + 0x74, height)
            chosen, node, order = uc.reg_read(guest.R[0]), word(asked + 0x20), []
            while node:
                order.append(self.attacks.index(word(node)))
                node = word(node + 4)
            out.append(f"chosen {self.attacks.index(chosen) if chosen else '-'} of {''.join(map(str, order)) or '-'}")
        elif what == "may":
            far, near, kind, minds, disabled, number = given
            asked = room(0x30)
            guest.call(0x2E3E90, asked, self.entity, ai + 0x1DC)
            guest.put(asked + 4, far, near, (0, ATTACK, SETTINGS)[kind])
            uc.mem_write(asked + 0x11, bytes([minds, disabled]))
            heights = self.without_height()
            guest.call(0x5E19D4, self.attacks[0], asked, number)
            for its, height in heights:
                guest.put(its + 0x74, height)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "pause":
            now["random"] = given[1][:]
            guest.call(0x5E28E8, self.attacks[0], self.entity, given[0])
            out.append(f"pause {uc.reg_read(S0):x}")
            guest.call(0x5E26D4, self.attacks[0], self.entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "chooses":
            guest.put(ai + 0x1C4, self.attacks[given[0] - 1] if given[0] else 0)
        elif what == "can":
            self.text(self.can + 0x1C, given[0])
            uc.mem_write(self.can + 0x30, bytes(given[1:4]))
            now["random"] = given[4][:]
            guest.call(0x283610, self.can)
            out.append(f"holds {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "cancel":
            uc.mem_write(self.cancel + 0x18, bytes(given[:1]))
            guest.put(part + 0xD0, self.attacks[given[1] - 1] if given[1] else 0)
            heights = self.without_height()
            guest.call(0x298AA4, self.cancel)
            for its, height in heights:
                guest.put(its + 0x74, height)
            out.append(f"status {uc.reg_read(guest.R[0])}")
            out.append(f"chosen {self.attacks.index(word(ai + 0x1C4)) + 1 if word(ai + 0x1C4) else 0}")
        elif what == "waits":
            chosen, other, waited = given
            guest.put(ai + 0x1C4, self.attacks[chosen - 1] if chosen else 0)
            uc.mem_write(ai + 0x1C8, bytes([other]))
            guest.put(ai + 0x1CC, waited)
        elif what == "goes~on":
            uc.mem_write(part + 0x2D, bytes([given[0]]))
            uc.mem_write(part + 0xD0, bytes(4))
            now["random"] = given[2][:]
            heights = self.without_height()
            uc.reg_write(S0, given[1])
            guest.call(0x256930, ai)
            for its, height in heights:
                guest.put(its + 0x74, height)
            its = word(ai + 0x1C4)
            out.append(f"waits for {self.attacks.index(its) + 1 if its else 0} {byte(ai + 0x1C8)} {word(ai + 0x1CC):x} next {now['random'][0]:x}")
        elif what == "act":
            self.text(self.act + 0x18, given[0])
            guest.new_name(self.act + 0x2C, given[1].strip("-").encode())
            uc.mem_write(self.act + 0x30, bytes([given[2]]))
            for step in (0x27AA68, 0x27A83C, 0x27A8E8):
                uc.mem_write(part + 0x2D, bytes([given[3]]))
                guest.call(step, self.act)
                if step != 0x27AA68:
                    out.append(f"status {uc.reg_read(guest.R[0])}")
            out.append(f"chosen {self.attacks.index(word(ai + 0x1C4)) + 1 if word(ai + 0x1C4) else 0}")
            out.append(f"begun {byte(self.act + 0x31)} {self.attacks.index(word(part + 0xD0)) + 1 if word(part + 0xD0) else 0}")
        done = out[:]
        out.clear()
        return done


def main():
    rng, looks = random.Random("attack_choice"), random.Random("which way it looks")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line if not isinstance(each, list)), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    odd = 0.0
    # What lets an attack begin, or now and then something else.
    pick = lambda usual, *others: a(others) if rng.random() < odd else usual     # noqa: E731
    f = lambda *values: [NAN if value is None else bits(value) for value in values]   # noqa: E731
    seconds = lambda: pick(bits(-1), *f(0, 1, 2, None))                          # noqa: E731

    chances = f(1, 1, 2, 5, 0.5, 0, -1, None)

    def numbers():
        """What is drawn after a seed, and the seed. After 0x93E5 the first is the most there is, so all chances together."""
        seed = a((0x93E5, *(rng.randrange(1, 1 << 31) for _ in range(5))))
        return [int(each, 16) for each in send("random", seed)], seed

    def requests():
        nonlocal odd
        odd = a((0.0, 0.03, 0.08, 0.25))
        for which in range(ATTACKS):
            names = pick(("dive", "other", "third", "fourth")[which], "-", "other")
            yield ("attack", which, names, pick("attack", "-"), pick(0, 1, 2), a((0, 1)), pick(*f(0.4, 1, None)), a((seconds(), seconds(), *f(1, 3))), pick(0, 1, 2, 4, 8, 0x20, 0x2E, 6), a((0, 1)), pick(0, 1),
                   seconds(), a(f(-1, 0, 5, 60, None)), seconds(), seconds(), seconds(), pick(bits(-1), *f(0, 10, 50, None)), a(f(-1, -1, 0, 50, 10, None)), a(f(-1, 550, 100, 60, 50, None)))
            for _ in range(a((0, 1, 1, 2))):
                yield ("preset", which, pick(1, 0), *f(a((1.5, 0, None)), a((2, 1.5, 3))), a(f(-1, 0, 2, 2, None)), pick(0, 1, 2, 3), a((0, 1)), *(a(chances) for _ in range(6)), a((0, 0, 1)), looks.randrange(2), looks.choice(f(-1, 0, 0.5, 1, 1, 3, None)))
        yield ("ai", pick("-", "dive", "dive", "other"), a((0, 1, 1, 2)), a((0, 1, 1)), pick(1, 0), *f(a((3, 1, 0.5))), pick(1, 0), pick(0, *f(-1, 0.5, None)), a((0, 0, 1, 2)), a(f(-1, 0, 1, 2, 0.5, None)),
               a(f(-1, 0, 1, 2, 0.5, None)), a(f(-1, 0, 1, 2, 0.5, None)), a(f(-1, 0, 1, 2, 0.5, None)), pick(bits(5), *f(0.4, 0.2, 1, None)), a((0, 1, 2)), pick(0, 1), pick(0, *f(-1, 1, None)), pick(0, 1))
        yield ("turns", *f(a((-1, 0, 50, 100, None)), a((-1, 0, 50, 100, 300, None))), a((0, 1, 1)), a(f(0, 50, 80, 100, 400, None)), a((0, 1)), a(f(5, 200)))
        near = lambda *values: pick(bits(a(values)), NAN)                        # noqa: E731
        for _ in range(3):
            how = sum(bit for bit in (1, 2, 4, 8) if rng.random() >= odd / 2) | sum(bit for bit in (16, 32) if rng.random() < 0.4)
            yield ("around", how, a((0, 5, 6, 6)), pick(1, 0), pick(1, 0), pick(bits(-1), *f(0, 1, None)), pick(bits(-1), *f(0, 1, None)), *f(a((12.5, 14, 30))), near(0, 20), near(0, 10, 40),
                   near(0, 50), near(0, 100), near(0, 5), near(0, 60, 50, 110, -120), near(100, 110, 50, 170, -60), near(0, 30), *(near(0, 1, -1, 0.5) for _ in range(3)), bits(looks.choice((1.5707964, -1.5707964, 1.5, -1.5, 1.44, -1.44, 0.3))))
            wide = lambda: [near(-60, -20, -5, 0), near(-50, 0, 0), near(60, 20, 5, 0), near(0, 5, 50, 100)]   # noqa: E731
            along = sorted(rng.sample((-300, -130, -70, -20, 5, 15, 45, 70, 130, 400), a((0, 1, 2, 2, 3, 3, 4, 5))))
            points = [each for x in along for each in (near(x), near(0, 40, 60, 95, -60))]
            yield ("ground", a((0, 0, 0, 1)), rng.randrange(4), a((0, 0, 1, 2, 3)), near(1, 1, -1, -1, 0), near(0, 0, 0.1), 0, *wide(), *wide(), len(points) // 2, *points)
            yield ("target",)
            yield "tags", pick("-", "Ignore~Attack", "Turn", "Flying", "Flying,Turn"), a(("-", "-", "Hang", "Crouch", "Hang,Crouch", "Ignore~Attack")), a((0, 1, 2)), a((0, 1))
            yield "values", a(("-", "dive", "other")), a(("-", "dive", "other"))
            if rng.random() < 0.35:
                for _ in range(a((1, 1, 2, 11))):
                    yield "remember", *f(a((11, 12, 12.5, 13, None))), a((0, 0, 1, 2, 3))
            for _ in range(3):
                far = a(f(-1, 0, 50, 60, 100, 300, 600, None))
                yield "may", far, a((far, far, *f(-1, 40, 59))), pick(0, 1, 2), a((0, 1)), pick(0, 1), a((0, 0, 1, 2))
                yield "can", a(("dive", "dive", "other", "-", "none")), a((0, 1)), a((0, 0, 1)), a((0, 1)), *numbers()
                yield "choose", far, far, a((0, 0, 1)), a((0, 1)), *numbers()
            yield "pause", a((0, 0, 1, 2)), *numbers()
            if rng.random() < 0.6:
                yield "chooses", a((1, 1, 1, 2, 0))
                yield "cancel", a((0, 1)), a((0, 0, 0, 0, 1))
            for _ in range(2):
                yield "waits", looks.choice((0, 1, 1, 2, 3, 4)), looks.choice((0, 0, 0, 1)), looks.choice(f(0, 0.4, 0.9, 2.99, 4, None))
                for _ in range(3):
                    yield "goes~on", looks.choice((0, 0, 0, 1)), looks.choice(f(0.033, 0.1, 0.5, 1, None)), *numbers()
            yield "act", a(("dive", "other", "-", "none")), a(("-", "-", "sAttack", TEXT_SETTING, "sNone")), a((0, 1)), a((0, 1))

    count = chosen = 0
    for _ in range(260):
        theirs = Original()
        send("new")
        for line in (each for _ in range(4) for each in requests()):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each for each in wanted if each[:5] in ("may 0", "may 1", "holds", "statu", "begun", "reach")])
            if line[0] == "cancel":
                found["kept" if wanted[1] != "chosen 0" else "let go" if chosen else "none"] += 1
            chosen = line[1] if line[0] == "chooses" else 0
            if line[0] == "waits":
                before = line[1], line[2]
            if line[0] == "goes~on":
                _, _, waits_for, is_other, *_ = wanted[-1].split()
                after = int(waits_for), int(is_other)
                found["waits on" if after == before else "has let go" if not after[0] else "chose the same" if after[0] == before[0] else "chose another"] += before[0] > 0
                before = after
            if line[0] == "choose":
                found[f"of {len(wanted[0].split()[-1].strip('-'))}"] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("reached 0 there 0 line ffffffff", "reached 1 there 1 line ffffffff", *(f"reached {n} there 1 line {line}" for n in (0, 1) for line in (0, 1, 2)), "may 0", "may 1", "kept", "let go", "waits on", "has let go", "chose the same", "chose another", "holds 0", "holds 1", "status 2", "status 3", "status 5", "status 6", "status 7", "begun 0 0", "begun 1 1", "begun 1 2", "remember", "of 0", "of 1", "of 2", "of 3"):
        if found[each] < 25:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} attacks may begin, {found['holds 1']} of {found['can']} by the node, {found['remember']} remembered, "
          f"{found['choose'] - found['of 0']} of {found['choose']} times one chosen, {found['of 3'] + found['of 4']} times among more than two; "
          f"after a wait {found['chose another']} times another, {found['chose the same']} times the same, {found['has let go']} times none")


if __name__ == "__main__":
    main()
