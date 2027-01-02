#!/usr/bin/env python3
"""How what flies and burns begins, ours against the original's: a missile that ends shows its flight's effects no more (0x1C5BEC), what a shot hits, by the names in its file (0x2E2ED8, 0x3C5500), that the level knows
each missile as it comes and goes (0x2F45FC, 0x2F4674, with 0x2E2F28 and 0x2E3028), its collider (0x36A7C0); that an Alpha's mines, the Diggernaut's rock and a Gamma's pulse decide themselves what breaks them
(0x3E4FC4, 0x42DF20, 0x3F37F4, 0x3662C4), and when that is (0x3E5020, 0x42DF7C, 0x36631C, with 0x2C0F78); what the Diggernaut remembers of its lights (0x3D9404), the sounds that end with it (0x3DA818), the
actor of its eight lasers (0x517D38, 0x3DF520), and whom that hears of its actions (0x419AC8, 0x4198E8). src/game/world/projectile_movement.h, electric_mine_movement.h, diggernaut_lasers.h, diggernaut_ai.h.

Stood in for: effects (0x1C5C40, 0x17C6B0), a collider by its name (0x19DEA4), who decides of a life (0x334FEC), what a hit looks like, colors (0x5E0D98), how an actor is made (0x1C8540), actions (0x1E1FF8),
who is told of their end (0x3519B4, 0x353148), and what every boss and laser attack does before (0x2E6F04, 0x2E7B58, 0x3DF788, 0x345168).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from arachnus import S0, bits, byte, guest, out, real, room, row, say, stand_in, uc, word  # noqa: E402
import sounds_noted  # noqa: E402
from branches import Branches  # noqa: E402

ASKS, BREAKS = (0x3E4FC4, 0x42DF20, 0x3F37F4, 0x3662C4), (0x3E5020, 0x42DF7C, None, 0x36631C)
LENGTHS = {0x2F45FC: 120, 0x2F4674: 196, 0x36A7C0: 92, 0x3E4FC4: 92, 0x42DF20: 92, 0x3F37F4: 92, 0x3662C4: 88, 0x3E5020: 192, 0x42DF7C: 192, 0x36631C: 84, 0x3C5500: 1624, 0x3D9404: 168, 0x3DA818: 248,
           0x517D38: 256, 0x3DF520: 372, 0x419AC8: 360, 0x4198E8: 92}
COUNTS, HASHES = "a handle's count, and that it is made when there is none", "the list of names and the room that it asks for"
NEVER = {0x2F4634: "there is room", 0x2F46A8: "one is found before the list ends", 0x2F46F4: "the same", 0x2F4714: "the same", (0x3C5580, 0x3C55B4): HASHES, 0x3C55EC: "there is a text", (0x3C561C, 0x3C568C): HASHES,
         0x3C5B38: "ALL is asked for first, too", 0x3D946C: "the effects are there", 0x3D9484: "the same", 0x3DA858: "a sound that is none", 0x3DA85C: "the same", 0x3DA860: "the same", 0x3DA8C0: "the same",
         0x3DA8C4: "the same", 0x3DA8C8: "the same", (0x517D74, 0x517E38): COUNTS, 0x3DF554: "the list of actors is there", 0x3DF568: "the same", 0x3DF5C4: "its angles are worked out when they are old",
         0x3DF664: "the action has a name", 0x3DF668: "the same", 0x419B24: COUNTS, (0x419B44, 0x419C10): COUNTS, 0x419C1C: "the handle is there by then", 0x41992C: COUNTS}
SHOWS, OWNER, LIFE = (guest.RETURN + at for at in (0x9A0, 0x9B0, 0x9C0))
KINDS = ("POWER_BEAM", "ICE_BEAM", "MISSILE", "SUPER_MISSILE", "BOMB", "POWER_BOMB", "SCREW_ATTACK", "WEAPON_BOOST", "MELEE_CHARGE_BEAM", "ENERGY_SHIELD", "CHARGE_BEAM", "MELEE", "SPIDER_IMPULSE", "WAVE_BEAM",
         "SPAZER_BEAM", "PLASMA_BEAM", "SPIKES", "BRAMBLES", "HEAT", "POISON", "ELECTRIC_MINE", "LAVA", "GRAPPLE_BEAM", "LASER", "SPIN_ATTACK", "FLEECH_SWARM", "ABSORBING", "ANTI_SCREW_ATTACK", "INSIDE_QUEEN",
         "MANIC_MINER_DRILL", "TSUMURI_ACID_DROOL", "ELECTRIC_MELEE", "ALL", "NO_SUCH", "missile", "")
LAYERS = ("GENERIC", "AI", "CAMERA_RED", "PLAYER_COLLISIONS", "CHARACTER_PLAYER", "HITTABLE_PLAYER", "CHARACTER_ENEMY", "HITTABLE_ENEMY", "DAMAGE", "CHARACTER_FROZEN", "HITTABLE_PROP", "GRAPPLE_HELPER",
          "HITTABLE_ENEMY_NO_AUTOAIM", "BREAKABLE_TILE_BLOCKER", "LISTENER", "ROTATING", "ALL", "NO_SUCH", "")
state = {}


def switches():
    name, on = guest.said(guest.arg(1)), guest.arg(2)
    if name in state["shown"]:
        state["shown"][name] = on & 1
    return 0


def color():
    name = guest.said(guest.arg(1))
    if name not in state["colors"] or guest.arg(2):
        return 0
    guest.put(guest.arg(3), *state["colors"][name])
    return 1


def shows():
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    return say("shows " + " ".join(row(guest.words(at, 3)) for at in (guest.arg(1), guest.arg(2), guest.arg(3))) + f" '{guest.said(word(sp))}'")


def made():
    if byte(guest.arg(3)) != 0x6E or guest.said(guest.arg(2)) != "manicminerbotlaser":
        raise SystemExit("the lasers are made otherwise")
    return state["laser"] if state["there"] else 0


def tells(on):
    def its():
        if guest.arg(0):
            (state["told"].add if on else state["told"].discard)(guest.arg(0))
        return 0
    return its


class Original:
    def __init__(self):
        guest.begin()
        for at, text in {0x733644: b"MP_ManicMtl00_15", 0x73366C: b"MP_ManicMtl00_21", 0x73284C: b"manicminerbotlaser", 0x732850: b"LASER", 0x732A24: b"attackpiercinglaserxinit", 0x7049F8: b""}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x6e")
        uc.mem_write(0x792E20, b"".join(each.to_bytes(4, "little") for each in (bits(1),) * 3))
        uc.mem_write(0x792F2C, b"".join(each.to_bytes(4, "little") for each in (bits(1),) * 3))
        guest.put(0x76F260, room(0x70))
        guest.put(0x76F218, room(0x10))
        self.entity, self.shot, self.life, self.collision, self.collider, self.fx, self.ai, self.attack, self.tells, self.model = (
            room(each) for each in (0x1C8, 0x370, 0x90, 0x40, 0x90, 0x10, 0xC60, 0x30, 0x48, 0x40))
        self.level = room(0x600)
        guest.put(guest.GAME + 0x318, self.level)
        guest.put(self.level + 0x248, 0x10, 0, 0, 0, guest.ALLOCATOR)
        self.missiles = [room(0x370) for _ in range(4)]
        self.animations = [room(0x40) for _ in range(2)]
        for each in (*self.animations, self.collider):
            self.held(each + 4, each)
        guest.put(self.life, table := room(0x100))
        guest.put(table + 0x80, LIFE)
        guest.put(self.shot, table := room(0x140))
        guest.put(table + 0x124, SHOWS)
        for each in (self.shot, self.ai, self.attack, self.tells):
            guest.put(each + 8, self.entity)
        for offset, name in ((0x350, b"trail"), (0x354, b"burstmodel"), (0x358, b"ignition")):
            guest.new_name(self.shot + offset, name)
        guest.put(self.entity + 0xBC, 7)
        state.update(told=set(), shown={}, colors={}, rule=0, item=0)
        for at, its in {
            0x1C5C40: switches, 0x1D0E40: self.text, 0x1EB828: lambda: int(bool(guest.arg(0)) and state["item"]), 0x1204EC: lambda: 0, 0x126068: lambda: 0, 0x334FEC: lambda: state.update(rule=word(guest.arg(1) + 4)) or 0,
            LIFE: lambda: guest.put(guest.arg(0) + 0x38, 0 if real(uc.reg_read(S0)) <= 0 else uc.reg_read(S0)) or 0, SHOWS: shows, 0x19DEA4: lambda: self.collider if guest.said(guest.arg(1)) == "there" else 0, 0x345168: lambda: 0, 0x5E0D98: color,
            0x17C6B0: lambda: 0, 0x1EE840: lambda: guest.put(guest.arg(0), *guest.words(guest.arg(1), 2)) or 0, 0x2E6F04: lambda: 0, 0x2E7B58: lambda: 0, 0x3DF788: lambda: 0, 0x1C8540: made,
            0x1D73E0: lambda: state.update(at=guest.words(guest.arg(1), 3)) or 0, 0x1D7200: lambda: state.update(turned=guest.words(guest.arg(1), 3)) or 0,
            0x1E9878: lambda: state["part"] if guest.said(guest.arg(1)) == "LASER" else 0, OWNER: lambda: state.update(owner=int(guest.arg(1) == self.entity)) or 0,
            0x1E1FF8: lambda: say(f"the laser plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2)}", 1), 0x3519B4: tells(True), 0x353148: tells(False)}.items():
            stand_in(at, its)
        sounds_noted.listen()

    def text(self):
        uc.mem_write(guest.arg(2), self.names + b"\0")
        return 1

    def held(self, at, thing):
        guest.put(at, handle := room(0xC))
        guest.put(handle, 0, 1000, thing)

    def sound(self, at, heard):
        guest.put(at, 0, 0)
        if heard:
            guest.put(its := room(8), 1, 77)
            guest.put(at, its, 77)
            if heard == 2:                           # it is over
                guest.put(its, 0, 0)

    def do(self, what, *given):
        entity, shot = self.entity, self.shot
        for at in (0x12C, 0x1A0, 0x160, 0x15C):
            guest.put(entity + at, 0)
        uc.mem_write(entity + 0x40, b"\0")
        if what == "effects":
            names = ("trail", "burstmodel", "ignition", "other")
            guest.put(entity + 0x194, self.fx)
            state["shown"] = {name: 1 for i, name in enumerate(names) if given[0] >> i & 1}
            guest.call(0x1C5BEC, shot)
            out.extend(f"{name} {on}" for name, on in state["shown"].items())
        elif what == "layers":
            self.names = given[0].replace("-", "").encode()
            guest.call(0x2E2ED8, shot, room(4))
            out.append(f"layers {word(shot + 0x280) & 0xFFFF:x}")
        elif what == "sources":
            its = room(0x80)
            guest.put(its + 0x48, 0, 0, 0, 0)
            guest.put(its + 0x5C, given[0])
            text = room(0x400)
            uc.mem_write(text, given[1].replace("-", "").encode() + b"\0")
            guest.call(0x5E6AA8, its, text)
            out.append(f"kinds {word(its + 0x5C):x}")
        elif what in ("enters", "leaves"):
            its = self.missiles[given[0]]
            guest.call(0x2F45FC if what == "enters" else 0x2F4674, its, self.level)
            each, node = [], word(self.level + 0x250)
            while node:
                each.append(self.missiles.index(word(node)))
                node = word(node + 4)
            if len(each) != word(self.level + 0x24C):
                raise SystemExit("the original counts its missiles otherwise")
            flying, node = [], word(self.level + 0x544)
            while node:
                flying.append(self.missiles.index(node))
                node = word(node + 0x2A4)
            out.append(" ".join(["missiles", *map(str, each), "in flight", *map(str, flying)]))
        elif what == "finds":
            name, collision = given
            if name:
                guest.new_name(shot + 0x2CC, (b"", b"there", b"another")[name])
            else:
                guest.put(shot + 0x2CC, word(0x7049EC) + 4)
            guest.put(shot + 0x2D0, 0)
            guest.put(entity + 0x1A0, self.collision if collision else 0)
            guest.call(0x36A7C0, shot)
            out.append(f"finds {int(bool(word(shot + 0x2D0)))}")
        elif what == "asks":
            which, life = given
            guest.put(shot + 0x2CC, word(0x7049EC) + 4)
            guest.put(entity + 0x12C, self.life if life else 0)
            state.update(rule=0, item=int(life == 1))
            guest.call(ASKS[which], shot)
            out.append(f"asks {int(bool(state['rule']))}")
        elif what == "breaks":
            which, life, going, left, damage, says, *places = given
            guest.put(entity + 0x12C, self.life if life else 0)
            uc.mem_write(entity + 0x40, bytes([going]))
            guest.put(self.life + 0x38, left)
            guest.put(hit := room(0x80), 0, damage)
            guest.put(hit + 0x50, says)
            guest.put(hit + 0x34, *places[:3])
            guest.put(hit + 0x28, *places[3:])
            guest.call(BREAKS[which], shot, hit)
            answer = uc.reg_read(guest.R[0])
            if answer not in (1, 7):
                raise SystemExit(f"the original answers {answer}")
            out.append(f"breaks {int(answer == 1)}")
            if life:
                out.append(f"left {word(self.life + 0x38):x}")
        elif what == "machine":
            model, names, *mixes = given
            state["colors"] = {name: mixes[4 * i:4 * i + 4] for i, name in enumerate(("MP_ManicMtl00_15", "MP_ManicMtl00_21")) if names >> i & 1}
            guest.put(entity + 0x160, self.model if model else 0)
            guest.put(self.model + 0x30, room(0x100) if model == 1 else 0)
            guest.put(self.ai + 0xBF0, *(bits(9),) * 8)
            guest.call(0x3D9404, self.ai)
            out.append("lights " + row(guest.words(self.ai + 0xBF0, 8)))
        elif what == "quiet":
            for at, heard in zip((0xC34, 0xC3C), given):
                self.sound(self.ai + at, heard)
            guest.call(0x3DA818, self.ai)
            out.append("heard " + " ".join(str(int(heard != 2 and bool(word(self.ai + at)))) for at, heard in zip((0xC34, 0xC3C), given)))
        elif what == "listens":
            now, before, away = given
            state["told"] = {self.animations[before - 1]} if before else set()
            guest.put(self.tells + 0x44, word(self.animations[before - 1] + 4) if before else 0)
            guest.put(entity + 0x15C, self.animations[now - 1] if now else 0)
            guest.call(0x4198E8 if away else 0x419AC8, self.tells)
            out.append("told by " + " ".join(str(int(each in state["told"])) for each in self.animations))
        elif what == "piercing":
            there, part, animated, *places = given
            state.update(there=there, laser=room(0x1C8), part=room(0x10) if part else 0, item=int(part == 1), owner=0, at=(0, 0, 0), turned=(0, 0, 0))
            self.held(state["laser"] + 0x124, state["laser"])
            guest.put(state["laser"] + 0x15C, self.animations[0] if animated else 0)
            if part:
                guest.put(state["part"], table := room(0x90))
                guest.put(table + 0x80, OWNER)
            for i, each in enumerate(places[:3]):
                guest.put(entity + 0x70 + 0x10 * i, each)
            guest.put(entity + 0xA4, *places[3:])
            guest.put(self.attack + 0x28, 0, 0x0101)
            guest.call(0x517D38, self.attack)
            out.append(f"shows {byte(self.attack + 0x2C)} burns {byte(self.attack + 0x2D)}")
            if there:
                handle = word(self.attack + 0x28)
                out.append(f"made at {row(state['at'])} turned {row(state['turned'])}")
                out.append(f"its machine's {state['owner']} has it {int(bool(handle) and word(handle + 8) == state['laser'])}")
        done = out + [each for line in sounds_noted.said() for each in line.split("\n")]
        out.clear()
        return done


def main():
    rng = random.Random("shots_begin")
    a = rng.choice
    often = lambda chance: int(rng.random() < chance)                      # noqa: E731
    far = lambda: bits(rng.uniform(-3000, 3000))                           # noqa: E731
    turn = lambda: bits(rng.uniform(-3, 3))                                # noqa: E731
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield from (("effects", has) for has in range(16))
        for kind, names in (("sources", KINDS), ("layers", LAYERS)):
            of = (0,) if kind == "sources" else ()
            for name in names:
                yield kind, *of, name or "-"
            for _ in range(200):
                many = "|".join(a(names) for _ in range(rng.randrange(1, 7)))
                yield kind, *((a((0, 1, 0x8000)),) if of else ()), many or "-"
        yield from (("sources", 4, "-") for _ in range(12))
        yield from (("leaves", which % 4) for which in range(12))
        flying = []
        for _ in range(600):
            which = rng.randrange(4)
            if which in flying and not often(0.1):
                flying.remove(which)
                yield "leaves", which
            elif which not in flying:
                if often(0.1):
                    yield "leaves", which            # one that isn't there
                else:
                    flying.append(which)
                    yield "enters", which
        for _ in range(300):
            yield "finds", a((0, 1, 1, 2)), a((0, 1, 1))
            yield "asks", rng.randrange(4), a((0, 1, 1, 2))
            yield "quiet", a((0, 1, 1, 2)), a((0, 1, 1, 2))
            yield "listens", a((0, 1, 2)), a((0, 1, 2)), often(0.4)
            yield "piercing", often(0.9), a((0, 1, 1, 2)), often(0.8), far(), far(), far(), turn(), turn(), turn()
            yield "machine", often(0.8), rng.randrange(4), *(bits(rng.randrange(256) / 255) for _ in range(8))
        for _ in range(1500):
            left, damage = a((10.0, 30.0, 0.0, -1.0, math.nan)), a((10.0, 30.0, 5.0, 0.0, -3.0, math.nan))
            yield ("breaks", a((0, 1, 3)), often(0.85), often(0.1), bits(left), bits(damage), a((0, 0x20, 0x20, 0x28, 0x5F)), a((far(), bits(0.0), turn())), a((far(), bits(0.0), turn())), 0, far(), far(), far())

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
