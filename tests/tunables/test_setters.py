"""The tunables' setters that do more than store, against the original's: a weapon's kinds of damage, and the reverb's sizes."""
from harness.differential import Block, Case, Object, differential
from harness.heap import Heap
from harness.names import Names

SOURCES = ["src/game/base/string.cpp", "src/game/combat/damage_source.cpp", "src/game/reflection/class.cpp",
           "src/game/tunables/tunable.cpp"]
# The setter, and the vtable. The harness reads the vtable of a class whose virtual functions are all inline only when the
# class is the test's own, so each test derives one that adds nothing.
WEAPONS = {"PowerBeam": (0x005E54F0, 0x006E4294), "IceBeam": (0x005E3D5C, 0x006E0B64), "WaveBeam": (0x005E405C, 0x006E0C20),
           "SpazerBeam": (0x005E56B8, 0x006E4304), "PlasmaBeam": (0x005E5664, 0x006E42E8), "Missile": (0x005E3DA0, 0x006E0B80),
           "SuperMissile": (0x005E579C, 0x006E43AC), "Bomb": (0x005E8730, 0x006E8D44), "PowerBomb": (0x005E5534, 0x006E42B0)}
NAMES = """POWER_BEAM ICE_BEAM MISSILE SUPER_MISSILE BOMB POWER_BOMB SCREW_ATTACK WEAPON_BOOST MELEE_CHARGE_BEAM ENERGY_SHIELD
CHARGE_BEAM MELEE SPIDER_IMPULSE WAVE_BEAM SPAZER_BEAM PLASMA_BEAM SPIKES BRAMBLES HEAT POISON ELECTRIC_MINE LAVA
GRAPPLE_BEAM LASER SPIN_ATTACK FLEECH_SWARM ABSORBING ANTI_SCREW_ATTACK INSIDE_QUEEN MANIC_MINER_DRILL TSUMURI_ACID_DROOL
ELECTRIC_MELEE ALL""".split()
ODD = ["", "|", "||", "BOMB|", "|BOMB", "BOMB||HEAT", "bomb", "BOMB ", " BOMB", "BOM", "BOMBS", "POWER_BOM|B", "NONE", "ALL|BOMB",
       "BOMB|BOMB", "BOMB,HEAT", "MELEE|MELEE_CHARGE_BEAM"]


def texts(rng):
    yield from NAMES
    yield from ODD
    for _ in range(12):
        yield "|".join(rng.sample(NAMES[:-1] + ["NOTHING"], rng.randrange(2, 8)))


def own(name, tunable, vtable):
    return f"namespace msr::test {{\n// vtable 0x{vtable:08X}\nstruct {name} : game::{tunable} {{}};\n}}\n"


def add_source(weapon, address, vtable):
    def cases(rng):
        for text in texts(rng):
            for before in (0, rng.getrandbits(32)):
                yield Case(Object("Weapon", **{"source.kinds": before, "source.names.text_": None,
                                  "source.names.length_": 0, "source.names.hash_": 0xFFFFFFFF}), Block(text.encode() + b"\0"))
    cases.__name__ = f"add_source_{weapon}_{address:08X}"
    differential(address, takes=["pointer", "pointer"], returns="void", sources=[*SOURCES, "src/game/tunables/weapon_tunables.cpp"],
                 additions=[Names(), Heap()], glue=f"""
#include "game/tunables/weapon_tunables.h"
{own("Weapon", "CTunable" + weapon, vtable)}
extern "C" void ours(msr::test::Weapon* weapon, const char* names) {{ weapon->add_source(names); }}
""")(cases)


for weapon, addresses in WEAPONS.items():
    add_source(weapon, *addresses)


def filter_size(member, setter, getter):
    glue = '#include "game/tunables/world_tunables.h"\n' + own("Echo", "Reverb", 0x006E8D7C)
    sources = [*SOURCES, "src/game/base/string_id.cpp", "src/game/tunables/world_tunables.cpp"]

    def sets(rng):
        for frames in (0, 1, 13, 19, 23, -1, 0x7FFFFFFF, 0x01999999, 0x0199999A, *(rng.getrandbits(32) for _ in range(8))):
            yield Case(Object("Echo"), frames & 0xFFFFFFFF)
    sets.__name__ = f"set_{member}_{setter:08X}"
    differential(setter, takes=["pointer", "u32"], returns="void", sources=sources,
                 glue=glue + f'extern "C" void ours(msr::test::Echo* r, int n) {{ r->set_{member}_frames(n); }}')(sets)

    def gets(rng):
        for size in (0, 1, 159, 160, 161, 3040, 0xFFFFFFFF, 0x80000000, *(rng.getrandbits(32) for _ in range(8))):
            yield Case(Object("Echo", **{f"{member}_size": size}))
    gets.__name__ = f"get_{member}_{getter:08X}"
    differential(getter, takes=["pointer"], returns="u32", sources=sources,
                 glue=glue + f'extern "C" int ours(const msr::test::Echo* r) {{ return r->get_{member}_frames(); }}')(gets)


filter_size("comb_0", 0x005E89F8, 0x005E89E0)
filter_size("comb_1", 0x005E8A60, 0x005E8A48)
filter_size("all_pass", 0x005E8AC8, 0x005E8AB0)
