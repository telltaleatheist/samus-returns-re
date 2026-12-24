"""Finding a class by its name, against the original's."""
from zlib import crc32

from harness.differential import Block, Case, Name, Object, Pointers, differential
from harness.heap import Heap
from harness.names import Names

NAMES = ["CActor", "CEntity", "CDoorLifeComponent", "CModelInstanceComponent", "CTunable", "CGameObject", "CBehavior", "CAnimationComponent",
         "CDropComponent", "CCollisionComponent"]
USED = dict(sources=["src/game/base/list.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp",
                     "src/game/reflection/class_table.cpp"], additions=[Names(), Heap()])
TABLE = """
#include "game/reflection/class_table.h"
using namespace msr;
"""


def hashed(name):
    return crc32(name.encode()) ^ 0xFFFFFFFF


def tables(rng):
    """Tables with fewer buckets than the game's 1,000, so that some are shared, and each name in turn: one is always missing. Two
    classes of one name don't happen in the game; the one added last is found."""
    for size in (0, 1, 3, 10, 1000):
        for name in NAMES:
            buckets = [None] * size
            for held in [*NAMES[1:], NAMES[4]] if size else ():
                at = hashed(held) % size
                buckets[at] = Object("ClassTable::Node", name=held, record=Object("CClass", name=Block(held.encode() + b"\0")), next=buckets[at])
            yield name, Object("ClassTable", buckets_={"data_": Pointers(buckets) if size else None, "count_": size, "room_": size, "step_": 10,
                                                       "grows_on_access_": True})


# 15 callers, which make things from a class's name put together as a text.
@differential(0x001E15D8, takes=["pointer", "pointer"], returns="pointer", **USED, glue=TABLE + """
extern "C" const void* ours(const ClassTable* it, const String* name) { return it->find(*name); }""")
def class_by_text_001E15D8(rng):
    for name, table in tables(rng):
        yield Case(table, Object("String", text_=Block(name.encode() + b"\0"), length_=len(name), hash_=hashed(name)))


# One caller, 0x001A8290.
@differential(0x001C5FB4, takes=["pointer", "pointer"], returns="pointer", **USED, glue=TABLE + """
extern "C" const void* ours(const ClassTable* it, const StringId* name) { return it->find(*name); }""")
def class_by_name_001C5FB4(rng):
    for name, table in tables(rng):
        yield Case(table, Name(name))


# One caller, 0x00289404.
@differential(0x00275908, takes=["pointer", "u32"], returns="pointer", **USED, glue=TABLE + """
extern "C" const void* ours(const ClassTable* it, uint32_t hash) { return it->find(hash); }""")
def class_by_hash_00275908(rng):
    for name, table in tables(rng):
        yield Case(table, hashed(name))
