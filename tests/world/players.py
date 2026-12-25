#!/usr/bin/env python3
"""The three entities that are the player, ours (src/game/world/players.h) against the original's: how they are made (0x130444), each from its file at its own
path, with which packs, name, parts and marks; what each part is told; who plays, and what goes over to the next who does (0x1E1470); what is told when they are
set back (0x144938) and when the level changes (0x156BB8); and how they go (0x130668), with their files.

Without an argument: drawn actor files, in which some calls are kept until an entity is taken into use. With "real": the player's own three and what they need; the
colliders are then each side's own. The parts are otherwise as in entities.py, the lists as in entity_steps.py. Left out of the original: the store of
entities made ahead, the inventory, what the minimap's screen shows. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_steps as steps  # noqa: E402
from entities import GAME, PARTS, PC, R, actors, arm, byte, call, files, name_at, out, put, text_at, uc, word  # noqa: E402

NAMES = ["samus", "morphball", "samuszerolow"]
MOVED = ["DAMAGE", "INVENTORY", "INPUT", "FACTION", "CALLBACKS", "LIFE", "SPECIALENERGY", "ABILITY", "FLEECHSWARMEFFECTS", "AUDIO", "PHASEDISPLACEMENT"]
FOLDERS = ["weapons", "characters", "props", "logic", "items", "spawnpoints", "events", "swarms"]
PACKS = [f"packs/players/{suit}{fusion}.pkg" for fusion in ("", "_fusion") for suit in ("common", "power", "varia", "gravity")] + \
    ["packs/players/samus.pkg", "packs/players/samus_discardables.pkg"]
COLLISION = "CCollisionComponent"
mounted, waiting, given = set(), [], {}


def ready():
    steps.ready()
    for initializer in (0x603B8C, 0x5FCDD8, 0x62D000):     # the names, and the flags at 0x706AF4
        call(initializer)
    put(word(GAME) + 0x280, files.allocate(0x100))         # which part of the program runs, for the step
    call(0x125844, word(GAME) + 0x34, 0, 4)                # the enemies' groups


def at(address):
    def hook(does):
        def run(*_):
            answer = does(*(uc.reg_read(R[i]) for i in range(4)))
            if answer is not None:
                uc.reg_write(R[0], answer)
            entities.return_now()
        uc.hook_add(entities.UC_HOOK_CODE, run, begin=address, end=address)
        return does
    return hook


# The pack manager, as pack_manager.h has it, which has a test of its own.
at(0x16CC84)(lambda _, name, *more: waiting.append(name_at(name)))
at(0x16D2AC)(lambda _, name, *more: mounted.discard(name_at(name)))
at(0x19024C)(lambda _, name, *more: int(name_at(name) in mounted))


@at(0x151670)
def serve(*_):
    mounted.update(waiting)
    waiting.clear()


@at(0x1BF74C)
def difficulty(_, section, name, value):
    put(value, given["difficulty"])
    return 1


@at(0x18406C)
def script(name, *_):
    out.append(f"script {text_at(name).rpartition('.')[2]}")


for left_out in (0x14A814, 0x186FB8, 0x15CB78, 0x15103C, 0x151084, 0x1C86B0):
    at(left_out)(lambda *_: 0)


def file_ends(*_):
    """An actor file's own end (0x24932C), once those it needs are let go: some of its settings aren't there to be freed. Leaves the function."""
    sp = uc.reg_read(files.SP) + 8
    for i, register in enumerate((arm.UC_ARM_REG_R4, arm.UC_ARM_REG_R5, arm.UC_ARM_REG_R6, arm.UC_ARM_REG_R7, arm.UC_ARM_REG_R8, PC)):
        uc.reg_write(register, word(sp + 4 * i))
    uc.reg_write(files.SP, sp + 24)


uc.hook_add(entities.UC_HOOK_CODE, file_ends, begin=0x249394, end=0x249394)


def told(what):
    """Asked of a part, whose own function then goes on."""
    say = entities.says(what)

    def note(*_):
        if what == "plays" and not entities.is_real(uc.reg_read(R[0])):
            out.append(f"plays after {int(uc.reg_read(R[1]) != 0)}")
        say()
    return note


for place, what in {0x2498D0: "renew", 0x2498F0: "plays", 0x249990: "stops", 0x2499A0: "reset", 0x2499A4: "level"}.items():
    uc.hook_add(entities.UC_HOOK_CODE, told(what), begin=place, end=place)
entities.TABLE = 0x100
uc.hook_add(entities.UC_HOOK_CODE, lambda *_: put(word(uc.reg_read(R[0])) + 0xEC, entities.PLACED) if entities.state["creates"] not in entities.real_ones else None,
            begin=0x1A860C, end=0x1A860C)


def player(which):
    held = word(word(GAME) + 0xF0 + 4 * which)
    return word(held + 8) if held else 0


def show():
    steps.made[:] = [player(which) for which in range(3)]
    for entity in steps.made:
        if not entity:
            out.append("nobody")
            continue
        entities.state["entity"] = entity
        entities.show()
        out.append(f"player {word(entity + 0x38)} {word(entity + 0xE4)} {byte(entity + 0xE9)} {int(player(3) == entity)}")
        for part in steps.parts_of(entity):
            if entities.is_real(part):
                rows = [word(part + 0x30) + 0x1C * i for i in range(word(part + 0x34))]
                out.append("layers" + "".join(f" {name_at(row)}={word(word(row + 0x18) + 0x88) & 0xFFFF:x}" for row in rows))
    there = actors.actors()
    out.append("files" + "".join(f" {name}:{word(there[name] + 0x50)}" for name in NAMES if name in there))
    out.append("packs" + "".join(f" {pack[14:-4]}" for pack in PACKS if pack in mounted))


def players(what, *more):
    game = word(GAME)
    if what == "new":
        mounted.clear()
        call(0x12F7F4, game, 1, 0)
    elif what == "gone":
        call(0x130668, game)
    elif what == "reset":
        call(0x144938, game)
    elif what == "level":
        if player(3) or player(0):     # as its only caller asks
            call(0x156BB8, player(3) or player(0))
    elif what == "play":
        call(0x1E1470, game, steps.made[int(more[0])])
    elif what == "layers":
        for part in (part for entity in steps.made if entity for part in steps.parts_of(entity) if entities.is_real(part)):
            for i in range(word(part + 0x34)):
                collider = word(word(part + 0x30) + 0x1C * i + 0x18)
                put(collider + 0x88, word(collider + 0x88) & 0xFFFF0000 | 0x55)
    else:
        given["difficulty"] = int(what)
        uc.mem_write(game + 0x185A, bytes([int(more[0])]))
        uc.mem_write(game + 0x185C, bytes([int(more[1])]))
        whole(0x130444, game)
        out[:] = [line for line in out if not line.startswith(("opens ", "sizes ", "reads ", "closes "))]     # of the files
        out.append(f"fusion {byte(game + 0x1859)} hard {byte(game + 0x185B)}")
    show()


def whole(function, *arguments):
    """As call(), without its limit of steps."""
    for register, value in zip(R, arguments):
        uc.reg_write(register, value)
    uc.reg_write(files.SP, files.STACK_TOP - 64)
    uc.reg_write(files.LR, files.RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, files.FPSCR)
    uc.emu_start(function, files.RETURN)


def another_file(path, data):
    files.cartridge[f"rom:/{path}"] = "whole", bytes.fromhex(data)


COMMANDS = steps.COMMANDS | {"players": players, "file": another_file}


def path_of(name, folder="characters"):
    return f"actors/{folder}/{name}/charclasses/{name}.bmsad"


class Draw(entities.Draw):
    """With the parts that go over, among others."""
    def __init__(self, rng):
        super().__init__(rng)
        makes = [name for name in entities.actors.components if entities.classes[name]["create"]]     # of the others no part is made
        self.by_way |= {name: [component for component in self.by_way.get(name, ()) if component in makes] or makes for name in MOVED}
        self.moved = []

    def part(self, wanted=None):
        while True:
            made = super().part(wanted)
            if wanted not in MOVED or made.split(b"\0")[1].decode() in self.by_way[wanted]:
                return made

    def counted(self, make, most=3):
        if make != self.part:
            return super().counted(make, most)
        wanted = self.moved + ["MOVEMENT", "SCRIPT"] + self.rng.sample(["AIM", "FX", "GUN", "BILLBOARD", "GRAB"], self.rng.randrange(6))
        self.rng.shuffle(wanted)
        return entities.struct.pack("<i", len(wanted)) + b"".join(map(self.part, wanted))


def drawn(rng):
    draw = Draw(rng)
    for _ in range(6):
        round_of = []
        for name in NAMES:
            draw.moved = MOVED if name == "samus" else []
            round_of.append((path_of(name), draw.actor()))
        yield round_of


def of_the_dump():
    """The three, those they need, and their colliders' files."""
    import packs
    rom, every, found, names = packs.RomFs(os.environ["MSR_DUMP"]), {}, {}, list(NAMES)
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            every |= {name: pack[start:end] for name, start, end in packs.read_pack(pack)}
    for name in names:
        path = next(path for path in (path_of(name, folder) for folder in FOLDERS) if packs.name_hash(path) in every)
        data = found[path] = every[packs.name_hash(path)]
        for more in map(bytes.decode, re.findall(rb"[\w.]+(?=\0)", data)):
            if more not in names and any(packs.name_hash(path_of(more, folder)) in every for folder in FOLDERS):
                names.append(more)
        for more in {text.decode() for text in re.findall(rb"[\w/.]+\.bmscd", data)}:
            found[more] = every[packs.name_hash(more)]
    yield list(found.items())


def requests(rounds):
    def ask(rng, _):
        yield "players", "new"
        for i, round_of in enumerate(rounds):
            for path, data in round_of:
                yield "file", path, data.hex()
            yield "players", *((str(i % 3), "0", "0") if i < 3 else (str(rng.randrange(3)), rng.choice("01"), rng.choice("01")))
            yield ("settle",)
            yield "players", "layers"
            for _ in range(2):
                yield "players", "play", "1"
                yield "step", "100", steps.shown(1 / 30), steps.shown(1.0), "0"
                yield "players", "play", "0"
            yield "players", "play", "0"
            yield "players", "reset"
            yield "players", "play", "1"
            yield "players", "reset"
            yield "players", "level"
            yield "act", "turn", "2", "1"
            if i % 2:
                yield "players", "gone"
                yield "players", "gone"
                yield "players", "level"
    return ask


def main():
    rng, real = random.Random("players"), sys.argv[1:] == ["real"]
    if real:
        entities.real_ones.add(COLLISION)
        rounds = list(of_the_dump()) * 2
    else:
        entities.learn()
        entities.learn = lambda: None                         # compare() would again
        rounds = list(drawn(rng))
    ours, _, asked = entities.compare(rng, [[]], requests(rounds), COMMANDS, ready)
    print(f"the players made {len(rounds)} times and {len(asked)} requests as the original's, lines compared: {entities.kinds_of(ours)}")


if __name__ == "__main__":
    main()
