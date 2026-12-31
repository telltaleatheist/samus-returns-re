"""What a save keeps of a level against the original's: which blocks are broken for good and which shared covers are gone (0x0014C6A8, 0x001AB1F8), and which husks' Metroids were met and which one shines
(0x0014A93C, 0x001A89C8, 0x003355D8, with 0x00163BF4, 0x0033523C and 0x00179E9C within them), and which one a seal chooses and lights (0x00335BF4, 0x00335B40). The blackboard is each side's own.

Stood in for: how a block changes (0x0015D7AC), the scenery (0x001D6224, which at times isn't done yet), an entity by its name (0x001C5E0C) and its effect (0x001C5C40, 0x0017FF4C)."""
import binascii

from base.named_values import hashed
from engine.boards import board, drawn_board, pairs, section_of
from engine.calls import PAGE, Calls
from engine.game_object_calls import game
from harness.differential import Block, Case, Global, differential
from harness.heap import Heap
from harness.memory import NO_NAME
from harness.names import Names

BOARDS = ["src/game/engine/blackboard.cpp", "src/game/base/named_values.cpp", "src/game/base/memory_stream.cpp", "src/game/base/list.cpp", "src/game/base/string.cpp"]
SOURCES = ["src/game/world/kept_blocks.cpp", "src/game/world/husks.cpp", *BOARDS, "tests/world/kept_things_level.cpp"]
LIST, ITEMS, ENTITY, EFFECTS, TEXTS = (PAGE + 0x2000 * i for i in range(1, 6))
IDS = {0x756F58: "PB_AND_SM_0", 0x756F5C: "PB_AND_SM_1", 0x756F60: "PB_AND_SM_2", 0x756F64: "PB_AND_SM_3", 0x756F68: "VIGNETTE_0", 0x756F6C: "VIGNETTE_1", 0x756F70: "VIGNETTE_2",
       0x756F74: "VIGNETTE_3", 0x70839C: "GAME", 0x707BF8: "CurrentHusk", 0x707BF4: "husk"}
AREAS = {0x708C0C: "s020_area2", 0x708C10: "s025_area2b", 0x708C14: "s028_area2c", 0x708C18: "s030_area3", 0x708C1C: "s033_area3b", 0x708C20: "s036_area3c", 0x708C24: "s040_area4",
         0x708C28: "s050_area5", 0x708C2C: "s060_area6", 0x708C30: "s065_area6b", 0x708C34: "s067_area6c"}
IDS |= AREAS
MAPS = ["s010_area1", *AREAS.values(), "s070_area7"]
SECTION = "s010_area1"
ID = Global("Section::s_id_name", value="ID")


class ProgramNames(Names):
    def before_original(self, original, case):
        super().before_original(original, case)
        for at, word in {**IDS, **{COVERS + 4 * i: f"sg_{i}" for i in range(33)}}.items():
            self._write(at, self._make(word.encode()))
        self._write(0x7049F8, NO_NAME)
        self._before = self._counts()


COVERS = LIST + 0x124
GLUE = """
#include <string>
#include "game/engine/blackboard.h"
#include "game/world/husks.h"
using namespace msr;
using namespace msr::game;
template struct msr::TableNode<uint32_t, uint32_t>;
template struct msr::TableNode<StringId, SectionPackage*>;
void calls_during(const char*) {}
void told(const char* what) { note("%s", what); }
uint32_t said_of(const char* what) { return given(what); }
void without_counting(void (*does)()) {
    harness_counting = false;
    does();
    harness_counting = true;
}
namespace msr::game {
void husks_of_case(const char* const* maps);
void tell_husks();
}
static const char* const maps[] = {""" + ", ".join(f'"{each}"' for each in MAPS) + """};
"""


def held(rng, word, values):
    """A section as section_of makes it, with `u` too, which is a number's bits."""
    made = section_of(word, [(name, "I" if kind == "u" else kind, value) for name, kind, value in values], rng.getrandbits(1))
    for entry in made.rows[0]["values"]["entries_"]["data_"].rows:
        if entry["kind"] == ord("I"):
            entry["kind"] = ord("u")
    return made


# --- the blocks ---
def blocks_there(calls, _case):
    calls.uc.mem_write(LIST, bytes(0x120))
    count = calls.given("blocks")
    calls.write(LIST + 0x9C, count, *(ITEMS + 0x50 * i for i in range(count)))
    for i in range(count):
        calls.write(ITEMS + 0x50 * i + 0x38, calls.given("state"))
    covers = calls.given("covers")
    gone = [calls.given("gone") for _ in range(covers)]
    calls.write(LIST + 0x120, covers)
    calls.write(LIST + 0x1A8, sum(1 << i for i in range(32) if i >= covers or not gone[i]), 32, 1, 32, 0, LIST + 0x1A8)
    calls.set("r0", LIST)


def tell_covers(calls, _case):
    calls.note(f"covers {calls.word(LIST + 0x1A8):08X}")


def scenery(calls):
    calls.expect("scenery's last argument", calls.reg("r3"), 0)
    calls.note(f"scenery {calls.string(calls.reg('r2'))} {calls.reg('r1')}")
    return calls.given("scenery") or 1


BLOCKS = {0x15D7AC: lambda calls: calls.note(f"block {(calls.reg('r0') - ITEMS) // 0x50} {calls.reg('r1')} {calls.reg('r2')}"), 0x1D6224: scenery}


def blocks_of(rng):
    """Few, as many as are remembered, and covers beyond those."""
    for count, covers in ((0, 0), (1, 0), (0, 1), (3, 2), (8, 31), (32, 32), (5, 33)):
        for _ in range(4):
            yield {"blocks": [count], "state": [rng.randrange(3) for _ in range(count)] or [0], "covers": [covers], "gone": [int(rng.random() < 0.4) for _ in range(covers)] or [0],
                   "scenery": [rng.choice((1, 1, 2)) for _ in range(6)] + [1]}


def numbers(rng, answers):
    """What the level's section has of both: nothing, all ones, what is true now, or others; or something of another kind."""
    true = {"PB_AND_SM_0": sum(1 << i for i in range(32) if i >= answers["blocks"][0] or answers["state"][i] != 2),
            "VIGNETTE_0": sum(1 << i for i in range(32) if i >= answers["covers"][0] or not answers["gone"][i])}
    for how in ("no section", "nothing", "whole", "true", "drawn", "drawn", "one", "another kind"):
        if how == "no section":
            yield None
            continue
        values = [("x", "f", 1.5)]
        for name, now in true.items():
            count = answers["blocks" if name[0] == "P" else "covers"][0]
            drawn = 0xFFFFFFFF & ~(rng.getrandbits(32) & ((1 << min(count, 32)) - 1))
            if how == "another kind":
                values.append((name, "f", 2.5))
            elif how != "nothing" and not (how == "one" and name[0] == "P"):
                values.append((name, "u", {"whole": 0xFFFFFFFF, "true": now}.get(how, drawn)))
        yield values


def block_cases(rng):
    for answers in blocks_of(rng):
        for values in numbers(rng, answers):
            its = board(rng, 0, locked=rng.random() < 0.15)
            if values is not None:
                its = with_section(rng, its, SECTION, values)
            yield Case(Block(bytes(4)), its, Block(hashed(SECTION).to_bytes(4, "little")), answers=answers, uses=[ID])


def with_section(rng, its, word, values):
    its.rows[0]["sections_"] = pairs([(hashed("MAP"), section_of("MAP", [("x", "f", rng.random())], rng.getrandbits(1))), (hashed(word), held(rng, word, values))])
    return its


def used(calls, at, before, after, more=()):
    return dict(sources=[*SOURCES, *more], additions=[Calls(calls, at=at, before=before, after=after), ProgramNames(), Heap()])


OF_BLOCKS = GLUE + """
namespace msr::game {
void take_back_of_case(Blackboard& from, uint32_t section);
void keep_of_case(Blackboard& to, uint32_t section);
}
"""


@differential(0x0014C6A8, takes=["pointer", "pointer", "pointer"], returns="void", **used(BLOCKS, 0x0014C6A8, blocks_there, tell_covers), glue=OF_BLOCKS + """
extern "C" void ours(void*, Blackboard* from, const uint32_t* section) { take_back_of_case(*from, *section); }""")
def take_blocks_back_0014C6A8(rng):
    yield from block_cases(rng)


@differential(0x001AB1F8, takes=["pointer", "pointer", "pointer"], returns="void", **used({}, 0x001AB1F8, blocks_there, None), glue=OF_BLOCKS + """
extern "C" void ours(void*, Blackboard* to, const uint32_t* section) { keep_of_case(*to, *section); }""")
def keep_blocks_001AB1F8(rng):
    yield from block_cases(rng)


# --- the husks ---
def write_text(calls, at, room, text):
    """A String."""
    data = text.encode()
    calls.uc.mem_write(room, data + b"\0")
    calls.write(at, room, len(data), 0, 0, binascii.crc32(data) ^ 0xFFFFFFFF)


def husks_there(calls, case):
    calls.uc.mem_write(LIST, bytes(0x990))
    count = calls.given("husks")
    calls.write(LIST, count)
    for i in range(count):
        at, room = LIST + 4 + 0x40 * i, TEXTS + 0x60 * i
        for into, text in enumerate((MAPS[calls.given("map")], f"SG_{calls.given('place')}", f"Husk_{i}")):
            write_text(calls, at + 0x14 * into, room + 0x20 * into, text)
        calls.write(at + 0x3C, calls.given("met"))
    in_use = calls.given("in use")
    calls.write(LIST + 0x984, LIST + 4 + 0x40 * (in_use - 1) if in_use else 0)
    calls.uc.mem_write(LIST + 0x989, bytes((calls.given("shown"), calls.given("chosen"))))
    calls.uc.mem_write(0x705100, b"\6")
    calls.write(ENTITY + 0x194, EFFECTS)
    calls.write(0x76F278, LIST)
    calls.set("r0", LIST)


def tell_husks(calls, _case):
    for i in range(calls.word(LIST)):
        calls.note(f"husk {calls.byte(LIST + 4 + 0x40 * i + 0x3C)}")
    in_use = calls.word(LIST + 0x984)
    calls.note("in use " + (calls.string(in_use + 0x28) if in_use else ""))
    calls.note(f"shown {calls.byte(LIST + 0x989)} chosen {calls.byte(LIST + 0x98A)}")


def find(calls):
    calls.expect("lists to look in", calls.byte(calls.reg("r2")), 6)
    calls.found = calls.string(calls.word(calls.reg("r1")))
    return ENTITY


def enable(calls):
    calls.expect("part", calls.reg("r0"), EFFECTS)
    calls.expect("effect", calls.string(calls.word(calls.reg("r1"))), "husk")
    calls.lit = calls.reg("r2")
    calls.note(f"light {calls.found} {calls.lit} {calls.reg('r3')}")


def activate(calls):
    calls.expect("part", calls.reg("r0"), EFFECTS)
    calls.expect("effect", calls.string(calls.word(calls.reg("r1"))), "husk")
    calls.expect("effect's particles and end", (calls.reg("r2"), calls.reg("r3")), (calls.lit, 0))


HUSKS = {0x1C5E0C: find, 0x1C5C40: enable, 0x17FF4C: activate}


def husks_of(rng, count):
    return {"husks": [count], "map": [rng.randrange(len(MAPS)) for _ in range(count)] or [0], "place": [rng.randrange(3) for _ in range(count)] or [0],
            "met": [rng.randrange(2) for _ in range(count)] or [0], "in use": [rng.choice((0, rng.randrange(count + 1)))],
            "shown": [int(rng.random() < 0.3)], "chosen": [int(rng.random() < 0.3)]}


def husk_values(rng, count):
    """What is kept of them: not of each, at times of another kind, and one that shines, none, or one that isn't there."""
    values = [(f"Husk_{i}", rng.choice("bbbf"), rng.random() < 0.6) for i in range(count) if rng.random() < 0.6]
    values = [(name, kind, float(value) if kind == "f" else value) for name, kind, value in values]
    now = rng.choice((None, "", "Husk_0", f"Husk_{rng.randrange(count + 1)}", "Husk_99"))
    return values + ([] if now is None else [("CurrentHusk", "s", now)])


def husk_boards(rng):
    for count in (0, 1, 2, 5, 12, 38):
        for _ in range(8):
            its = board(rng, 0, locked=rng.random() < 0.15)
            if rng.random() < 0.85:
                its = with_section(rng, its, "GAME", husk_values(rng, count))
            yield husks_of(rng, count), its


@differential(0x0014A93C, takes=["pointer", "pointer"], returns="void", **used(HUSKS, 0x0014A93C, husks_there, tell_husks), glue=GLUE + """
extern "C" void ours(void*, Blackboard* from) {
    husks_of_case(maps);
    take_husks_back(*from);
    tell_husks();
}""")
def take_husks_back_0014A93C(rng):
    for answers, its in husk_boards(rng):
        yield Case(Block(bytes(4)), its, answers=answers, uses=[ID])


@differential(0x001A89C8, takes=["pointer", "pointer"], returns="void", **used(HUSKS, 0x001A89C8, husks_there, tell_husks), glue=GLUE + """
extern "C" void ours(void*, Blackboard* to) {
    husks_of_case(maps);
    keep_husks(*to);
    tell_husks();
}""")
def keep_husks_001A89C8(rng):
    for answers, its in husk_boards(rng):
        yield Case(Block(bytes(4)), its, answers=answers, uses=[ID])


SCENARIO = PAGE + 0xC000


def met_there(calls, case):
    calls.write(0x76F314, calls.object)
    write_text(calls, SCENARIO + 0x100, SCENARIO + 0x120, MAPS[calls.given("here")])
    calls.write(SCENARIO + 0xC, SCENARIO + 0x100)
    calls.write(calls.object + 0x318, SCENARIO)
    calls.write(SCENARIO + 0x200, calls.reg("r1"))                 # a name's entry begins with where its text is
    calls.set("r1", SCENARIO + 0x200)
    husks_there(calls, case)


@differential(0x003355D8, takes=["pointer", "pointer"], returns="void", **used({**HUSKS, 0x1AE614: lambda calls: 1, 0x50FF9C: lambda calls: calls.note(f"the map is told {calls.reg('r1')}")}, 0x003355D8, met_there, tell_husks, ["src/game/reflection/class.cpp"]), glue=GLUE + """
#include "game/engine/game_object.h"
namespace msr::game { GameObject* g_game; }
extern "C" void ours(GameObject* g, const char* place) {
    husks_of_case(maps);
    if (meet_metroid_of_husk(g->m_board, maps[given("here")], place)) told("the map is told 0");
    tell_husks();
}""")
def meet_metroid_003355D8(rng):
    for here in range(len(MAPS)):
        for count in (1, 3, 12, 38):
            for _ in range(3):
                answers = {**husks_of(rng, count), "here": [here]}
                answers["met"] = [int(rng.random() < 0.3) for _ in range(count)]
                its = drawn_board(rng, GAME=rng.choice((None, [("CurrentHusk", "s", "Husk_0")])))
                yield Case(game(m_menu_of_play=dict(link_=None), m_board=its), Block(b"SG_%d\0" % rng.randrange(3)), answers=answers, uses=[ID])


def seal_there(calls, case):
    calls.write(0x76F314, calls.object)
    write_text(calls, SCENARIO + 0x100, SCENARIO + 0x120, MAPS[calls.given("here")])
    calls.write(SCENARIO + 0xC, SCENARIO + 0x100)
    calls.write(calls.object + 0x318, SCENARIO)
    husks_there(calls, case)


OF_SEAL = GLUE + """
#include "game/engine/game_object.h"
namespace msr::game { GameObject* g_game; }
"""


def seal_cases(rng):
    for here in range(len(MAPS)):
        for count in (0, 1, 3, 12, 38):
            for _ in range(3):
                answers = {**husks_of(rng, count), "here": [here]}
                its = drawn_board(rng, GAME=rng.choice((None, [("CurrentHusk", "s", "Husk_0")])))
                yield Case(game(m_menu_of_play=dict(link_=None), m_board=its), answers=answers, uses=[ID])


@differential(0x00335BF4, takes=["pointer"], returns="u32", **used(HUSKS, 0x00335BF4, seal_there, tell_husks, ["src/game/reflection/class.cpp"]), glue=OF_SEAL + """
extern "C" uint32_t ours(GameObject*) {
    husks_of_case(maps);
    const bool there = choose_husk(maps[given("here")]);
    tell_husks();
    return there;
}""")
def choose_husk_00335BF4(rng):
    yield from seal_cases(rng)


# Told last, though the original tells the menu before the husk shines: in ours that is the caller's to do, and neither knows of the other.
def husk_for_menu(calls):
    calls.for_menu = calls.string(calls.reg("r1"))


def tell_shown(calls, case):
    tell_husks(calls, case)
    calls.note("the menu is told " + calls.__dict__.pop("for_menu", "nothing"))


@differential(0x00335B40, takes=["pointer"], returns="void", **used({**HUSKS, 0x1A4D30: lambda calls: 1, 0x499B74: husk_for_menu}, 0x00335B40, seal_there, tell_shown, ["src/game/reflection/class.cpp"]), glue=OF_SEAL + """
extern "C" void ours(GameObject* g) {
    husks_of_case(maps);
    const Husk* const its = light_chosen_husk(g->m_board);
    const std::string name = its ? its->name.c_str() : "nothing";
    tell_husks();
    note("the menu is told %s", name.c_str());
}""")
def light_chosen_husk_00335B40(rng):
    yield from seal_cases(rng)
