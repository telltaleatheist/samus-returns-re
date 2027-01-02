"""The checkpoint against the original's: which board gets what as the game is kept (0x001802E0), and what is read as the player goes back to it (0x00270138) or on with a save (0x0026FA3C, 0x00270928, 0x00271264).
Without a level, so not compared: the nearest start point (0x001BB25C) and the level's own section, which tests/world/samus_dies_probe.cpp has."""
import itertools

from base.named_values import hashed
from engine.boards import drawn_board
from engine.calls import PAGE, Calls
from engine.game_object_calls import game, text
from harness.differential import Block, Case, Global, Object, differential
from harness.heap import Heap
from harness.memory import NO_NAME
from harness.names import Names

SOURCES = ["src/game/engine/checkpoint.cpp", "src/game/engine/blackboard.cpp", "src/game/base/named_values.cpp", "src/game/base/memory_stream.cpp",
           "src/game/base/list.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp", "tests/engine/checkpoint_level.cpp"]
OTHER, HANDLE, PLAYER, ITEMS = (PAGE + 0x1000 * i for i in range(1, 5))
SINGLETONS = (0x76F240, 0x76F258, 0x76F278, 0x76F2C8)
ITEMS_SECTION = "ITEMS"
ID = Global("Section::s_id_name", value="ID")
STAYS = "[MANTAIN]"


# The original's own names, which the program's static constructors make; ours has its own.
IDS = {0x708AAC: "PLAYER", 0x70839C: "GAME", 0x707FF8: "CheckPointKey", 0x708DD8: "StartPoint", 0x708EB8: "TotalPlayTime", 0x705140: "ModifiedBuildVersionNumber",
       0x7086C4: "ITEM_CURRENT_LIFE", 0x7086D4: "ITEM_MAX_LIFE", 0x7086E8: "ITEM_SECONDARY_WEAPON_AMMUNITION", 0x7087CC: "LevelID", 0x708C70: "ScenarioID", 0x705114: "samus",
       0x708748: "ITEM_RESERVE_TANK_LIFE_ACTIVE", 0x70874C: "ITEM_RESERVE_TANK_LIFE_FULL", 0x708750: "ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE",
       0x708754: "ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL", 0x708758: "ITEM_RESERVE_TANK_MISSILE_ACTIVE", 0x70875C: "ITEM_RESERVE_TANK_MISSILE_FULL",
       0x707A00: "AMIIBO_MENU_UNLOCKED", 0x708CF4: "SETTINGS"}


class ProgramNames(Names):
    def before_original(self, original, case):
        super().before_original(original, case)
        for at, word in IDS.items():
            self._write(at, self._make(word.encode()))
        self._write(0x7049F8, NO_NAME)
        self._before = self._counts()


GLUE = """
#include "game/engine/game_object.h"
using namespace msr;
using namespace msr::game;
template struct msr::TableNode<uint32_t, uint32_t>;
template struct msr::TableNode<StringId, SectionPackage*>;
void begin_level(bool has_player);
void calls_during(const char*) {}
static GameObject* tested;
static bool is_kept;
namespace msr::sound { enum class MusicState : uint32_t; }
namespace msr::game { void keep_music(bool kept) { is_kept = kept; } }
namespace msr::game { void ask_for_music(sound::MusicState state, bool always, float) { note("asks the music for %d %d, kept %d", int(state), always, is_kept); } }
void told_sub_areas(const Blackboard* from) { note("start_sub_areas %d", from == &tested->m_checkpoint_board); }
void told_keeping(const char* what, const Blackboard& from) { note("keeps the %s %d", what, &from == &tested->m_board); }
void told_reset() { note("reset_player"); }
void told_statue(const Blackboard* from) { note("first statue %d", from == &tested->m_board); }
void told_saving(const char* what) { note("%s", what); }
bool is_save_good() { return given("good") != 0; }
const GameObject& its_game() { return *tested; }
void told_change(bool to_place, bool forced, uint32_t how, bool no_action, bool both) { note("to Samus %d %d %d %d %d", to_place, forced, how, no_action, both); }
static void begin(GameObject* object) {
    tested = object, is_kept = true;
    begin_level(given("player") != 0);
}
void GameObject::ask_for_scenario(const String& level, const String& scenario, const String& start_point, const StringId& player, uint8_t fade_in, const String& a, const String& b) {
    note("ask %s %s %s %s %d '%s' '%s'", level.c_str(), scenario.c_str(), start_point.c_str(), player.c_str(), fade_in, a.c_str(), b.c_str());
}
"""


def before(calls, _case):
    for at in SINGLETONS:
        calls.write(at, OTHER)
    calls.write(OTHER + 0x44, 1)                 # the music's: it is kept
    calls.write(HANDLE + 8, PLAYER)
    calls.write(PLAYER + 0x18C, ITEMS)
    calls.write(ITEMS + 0x60, hashed(ITEMS_SECTION))
    calls.write(calls.object + 0xF0, 0, 0, 0, HANDLE if calls.given("player") else 0)
    calls.write(calls.object + 0x318, 0)


def no_text(calls):
    """0x001A4F4C: the description, a text of its own to r0."""
    calls.write(calls.reg("r0"), 0, 0, 0, 0, 0xFFFFFFFF)


def set_text(calls):
    """0x001A0A18, but the description's isn't ported."""
    return 0 if calls.reg("r2") == 0x70818C else calls.RUN


def ask(calls):
    stack = calls.reg("sp")
    calls.note("ask " + " ".join(calls.string(calls.reg(r)) for r in ("r1", "r2", "r3")) + f" {calls.string(calls.word(calls.word(stack)))} {calls.word(stack + 4)}"
               f" '{calls.string(calls.word(stack + 8))}' '{calls.string(calls.word(stack + 12))}'")


def to_samus(calls):
    stack = calls.reg("sp")
    action = calls.string(calls.word(calls.word(stack)))
    calls.note(f"to Samus {calls.reg('r1')} {calls.reg('r2')} {calls.reg('r3')} {int(not action)} {calls.word(stack + 4)}")


def board_from(calls):
    """The board that is kept from is always the one now here."""
    return calls.object + 0x4A8


KEEP = {0x1A4F4C: no_text, 0x1A0A18: set_text, 0x1A89C8: lambda calls: calls.note(f"keeps the husks {int(calls.reg('r1') == board_from(calls))}"),
        0x1AB1F8: lambda calls: calls.note(f"keeps the blocks {int(calls.reg('r1') == board_from(calls))}")}
KEYS = ["", "CP_1", STAYS]
USED = dict(sources=SOURCES)


@differential(0x001802E0, takes=["pointer", "pointer", "pointer", "u32", "u32", "u32", "u32", "u32"], returns="u32", **USED,
              additions=[Calls(KEEP, at=0x001802E0, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" uint32_t ours(GameObject* g, const String* key, const String* start, uint32_t same_too, uint32_t all, uint32_t writes, uint32_t from, uint32_t to) {
    begin(g);
    return g->keep(*key, *start, {same_too != 0, all != 0, writes != 0, GameObject::Kept(from), GameObject::Kept(to)});
}""")
def keep_checkpoint_001802E0(rng):
    ways = [(1, 0, 1, 0, 1), (0, 0, 1, 0, 1), (1, 1, 1, 0, 1), (1, 0, 0, 0, 2), (1, 0, 0, 1, 2), (1, 0, 1, 0, 0)]
    for key, start, way, known in itertools.product(KEYS, ("ST_A", "", STAYS), ways, (None, "", "CP_1", "CP_2")):
        for played, kept in ((10.0, None), (10.0, 9.5), (10.0, 9.0), (3.0, 8.0)):
            now = drawn_board(rng, PLAYER=None if known is None else [("LevelID", "s", "a"), ("CheckPointKey", "s", known), ("StartPoint", "s", rng.choice(("ST_A", "ST_B")))],
                              GAME=None if kept is None else [("TotalPlayTime", "f", kept)])
            yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=played, m_board=now, m_checkpoint_board=drawn_board(rng, PLAYER=rng.choice((None, [("CheckPointKey", "s", "CP_1")]))),
                            m_saved_board=drawn_board(rng)), Object("String", **text(key)), Object("String", **text(start)), *way, uses=[ID])


SAVING = {0x11FB00: lambda calls: calls.note("waits for a save"), 0x116CB0: lambda calls: calls.note("tells of it")}
SHARED = [f"ITEM_RESERVE_TANK_{which}_{what}" for which in ("LIFE", "SPECIAL_ENERGY", "MISSILE") for what in ("ACTIVE", "FULL")] + ["AMIIBO_MENU_UNLOCKED"]


@differential(0x0026F074, takes=["pointer", "pointer", "pointer", "u32", "u32", "pointer"], returns="void", **USED,
              additions=[Calls({**KEEP, **SAVING, 0x270D14: lambda calls: calls.note("asks")}, at=0x0026F074, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" void ours(GameObject* g, const String* key, const String* start, uint32_t same_too, uint32_t, const void*) {
    begin(g);
    g->save(*key, *start, same_too != 0, {});
}""")
def save_0026F074(rng):
    for key, same_too, known in itertools.product(KEYS, (0, 1), (None, "CP_1", "CP_2")):
        for _ in range(4):
            tanks = [(name, "b", rng.random() < 0.6) for name in SHARED if rng.random() < 0.7]
            yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_board=drawn_board(rng, PLAYER=None if known is None else [("CheckPointKey", "s", known)], GAME=rng.choice((None, tanks))),
                            m_checkpoint_board=drawn_board(rng, PLAYER=rng.choice((None, [("CheckPointKey", "s", "CP_1")]))),
                            m_saved_board=drawn_board(rng, GAME=rng.choice((None, tanks[:2]))), m_profile_board=drawn_board(rng, SETTINGS=rng.choice((None, [("Sound", "f", 1.0)])))),
                       Object("String", **text(key)), Object("String", **text("ST_A")), same_too, 1, Block(bytes(8)), uses=[ID])


BACK = {**SAVING, 0x1A52D8: to_samus, 0x57A988: lambda calls: calls.note(f"asks the music for {calls.reg('r1')} {calls.reg('r2')}, kept {calls.byte(calls.reg('r0') + 0x44)}"), 0x2B67E4: lambda calls: calls.note("first statue 1"),
        0x146058: lambda calls: calls.note(f"start_sub_areas {int(calls.reg('r1') == calls.object + 0x528)}"),
        0x144938: lambda calls: calls.note("reset_player"), 0x143918: ask}


@differential(0x00270138, takes=["pointer"], returns="void", **USED, additions=[Calls(BACK, at=0x00270138, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" void ours(GameObject* g) {
    begin(g);
    g->go_back_to_checkpoint();
}""")
def go_back_to_checkpoint_00270138(rng):
    wheres = [("LevelID", "s", "c10_samus"), ("ScenarioID", "s", "s010_area1"), ("StartPoint", "s", "ST_A")]
    for player, life, where, played in itertools.product((0, 1), (None, [], [("ITEM_CURRENT_LIFE", "f", 40.0), ("ITEM_MAX_LIFE", "f", 199.0)], [("ITEM_MAX_LIFE", "f", 99.0)]),
                                                         (None, wheres, wheres[1:], wheres[:1] + wheres[2:], wheres[:2]), (None, 55.5)):
        kept = drawn_board(rng, PLAYER=where, ITEMS=life, GAME=None if played is None else [("TotalPlayTime", "f", played)])
        yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_board=drawn_board(rng, PLAYER=wheres[:1]), m_checkpoint_board=kept, m_saved_board=drawn_board(rng)), answers={"player": [player]}, uses=[ID])


@differential(0x00271264, takes=["pointer", "pointer"], returns="void", **USED,
              additions=[Calls({**BACK, 0x18406C: lambda calls: calls.note(f"script {calls.text(calls.reg('r0'))}")}, at=0x00271264, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" void ours(GameObject* g, const void*) {
    begin(g);
    g->go_on_from_saved_board();
}""")
def go_on_with_save_00271264(rng):
    where = [("LevelID", "s", "c10_samus"), ("ScenarioID", "s", "s010_area1"), ("StartPoint", "s", "ST_A")]
    for player, life, settings, kept in itertools.product((0, 1), ([], [("ITEM_CURRENT_LIFE", "f", 40.0), ("ITEM_MAX_LIFE", "f", 199.0)]), range(5), range(3)):
        tanks = lambda how: None if how == 0 else [(name, "b", rng.random() < 0.6) for name in SHARED if how == 1 or rng.random() < 0.5]
        yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_board=drawn_board(rng, PLAYER=where[:1]), m_checkpoint_board=drawn_board(rng), m_profile_board=drawn_board(rng, SETTINGS=tanks(settings)),
                        m_saved_board=drawn_board(rng, PLAYER=where, ITEMS=life, GAME=tanks(kept) if kept == 0 else [("TotalPlayTime", "f", 55.5), *tanks(kept)])), Block(bytes(0x28)), answers={"player": [player]}, uses=[ID])


REQUEST = PAGE + 0x6000


def profile_before(calls, case):
    """What the original is told of the files that were read: whether that failed, and of the first how many packages it has. What the first's +0x7C names is always "" for a profile."""
    before(calls, case)
    calls.set("r1", REQUEST + 0x100)
    calls.write(REQUEST + 0x124, 0 if calls.given("good") else 7)
    calls.write(REQUEST + 0x134, REQUEST)
    calls.write(REQUEST + 0x68, 1 + calls.given("with save"))
    calls.write(REQUEST + 0x7C, 0)


@differential(0x0026FFB4, takes=["pointer", "pointer"], returns="void", **USED,
              additions=[Calls({0x18406C: lambda calls: calls.note(f"script {calls.text(calls.reg('r0'))}")}, at=0x0026FFB4, before=profile_before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" void ours(GameObject* g, const void*) {
    begin(g);
    g->profile_is_read(given("good") != 0, given("with save") != 0);
}""")
def profile_is_read_0026FFB4(rng):
    for good, with_save, kept, _ in itertools.product((0, 1), (0, 1), (None, [], [("TotalPlayTime", "f", 55.5)], [("TotalPlayTime", "i", 3)]), range(4)):
        yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_profile=text("profile0"), m_profile_board=drawn_board(rng, SETTINGS=[("Sound", "f", 1.0)]), m_board=drawn_board(rng), m_checkpoint_board=drawn_board(rng), m628=drawn_board(rng),
                        m_saved_board=drawn_board(rng, GAME=kept, GAME_PROGRESS=rng.choice((None, [("s010_area1_PROGRESS", "i", 7)])))), Block(bytes(0x40)), answers={"good": [good], "with save": [with_save]}, uses=[ID])


def reads(calls):
    """0x002F722C: the thread of the saves is to read a list of boards. What it calls at the end (0x002710F4) only notes that they are there; the game's step then calls what it was given."""
    stack = calls.reg("sp")
    boards = calls.word(stack)
    calls.expect("kind of request", calls.reg("r1"), 0)
    calls.expect("end of the request", calls.word(stack + 8), 0x2710F4)
    calls.expect("what the game's step then calls", (calls.word(calls.object + 0x3B8), calls.word(calls.object + 0x3BC)), (calls.object, 0x271264))
    where = "the saved board" if calls.word(boards + 4) == 1 and calls.word(calls.word(boards + 8)) == calls.object + 0x5A8 else "others"
    calls.note(f"reads {calls.string(calls.reg('r2'))} into {where}")
    return calls.given("good")


def then_it_is_read(calls):
    """In place of the end of a list that 0x0026FA3C has empty: what the game's step does once the save is there."""
    calls.write(calls.object + 0x13A4, 0xA5A5A5A5, 0xA5A5A5A5)   # what it is to call, which ours doesn't keep
    calls.write(calls.object + 0x3B8, 0xA5A5A5A5, 0xA5A5A5A5)
    if not calls.given("read"):
        return 0
    calls.set("r0", calls.object)
    calls.set("r1", REQUEST)
    calls.write(REQUEST + 0x24, 0)
    calls.set("pc", 0x271264)
    return calls.RUN


@differential(0x0026FA3C, takes=["pointer", "u32"], returns="u32", **USED,
              additions=[Calls({**BACK, 0x2F722C: reads, 0x2FD658: lambda calls: 0, 0x16EAAC: lambda calls: 0, 0x1C262C: then_it_is_read,
                                0x18406C: lambda calls: calls.note(f"script {calls.text(calls.reg('r0'))}")}, at=0x0026FA3C, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" uint32_t ours(GameObject* g, uint32_t) {
    begin(g);
    return g->go_on_from_save();
}""")
def go_on_from_save_0026FA3C(rng):
    where = [("LevelID", "s", "c10_samus"), ("ScenarioID", "s", "s010_area1"), ("StartPoint", "s", "ST_A")]
    for player, good, settings, _ in itertools.product((0, 1), (0, 1), range(3), range(3)):
        tanks = None if settings == 0 else [(name, "b", rng.random() < 0.6) for name in SHARED if settings == 1 or rng.random() < 0.5]
        yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_profile=text(rng.choice(("profile0", "profile2"))), m_board=drawn_board(rng, PLAYER=where[:1]), m_checkpoint_board=drawn_board(rng),
                        m_profile_board=drawn_board(rng, SETTINGS=tanks), m_saved_board=drawn_board(rng, PLAYER=where, ITEMS=[("ITEM_MAX_LIFE", "f", 199.0)], GAME=[("TotalPlayTime", "f", 55.5)])),
                   rng.randrange(2), answers={"player": [player], "good": [good], "read": [good, 0]}, uses=[ID])


def reads_profile(calls):
    """0x002F722C, as above, but the game's step calls 0x0026FFB4 then; and it may take more boards than one."""
    stack = calls.reg("sp")
    boards = calls.word(stack)
    calls.expect("kind of request", calls.reg("r1"), 2)
    calls.expect("end of the request", calls.word(stack + 8), 0x2710F4)
    calls.expect("what the game's step then calls", (calls.word(calls.object + 0x3B8), calls.word(calls.object + 0x3BC)), (calls.object, 0x26FFB4))
    which = {calls.object + 0x428: " the profile's", calls.object + 0x5A8: " the saved board"}
    into, row = "", calls.word(boards + 8)
    for _ in range(calls.word(boards + 4)):
        into += which.get(calls.word(row), " another")
        row = calls.word(row + 4)
    calls.note(f"reads {calls.string(calls.reg('r2'))} into{into}")
    return calls.given("good")


ENDED = [None]                                       # the case whose file has been read


def then_profile_is_read(calls):
    """As it is about to return: what the game's step does once the file is there, which comes back to here."""
    if calls.case is ENDED[0]:
        return calls.RUN
    ENDED[0] = calls.case
    calls.write(calls.object + 0x3B8, 0xA5A5A5A5, 0xA5A5A5A5)    # what it is to call, which ours doesn't keep
    calls.set("r0", calls.object)
    calls.set("r1", REQUEST + 0x100)
    calls.write(REQUEST + 0x124, 0 if calls.given("good") else 7)
    calls.write(REQUEST + 0x134, REQUEST)
    calls.write(REQUEST + 0x68, 1 + calls.given("with save"))
    calls.write(REQUEST + 0x7C, 0)
    calls.set("lr", 0x26C310)
    calls.set("pc", 0x26FFB4)
    return calls.RUN


@differential(0x0026C11C, takes=["pointer", "pointer", "u32", "u32"], returns="u32", **USED,
              additions=[Calls({**SAVING, 0x2F722C: reads_profile, 0x2FD658: lambda calls: 0, 0x16EAAC: lambda calls: 0, 0x26C310: then_profile_is_read,
                                0x18406C: lambda calls: calls.note(f"script {calls.text(calls.reg('r0'))}")}, at=0x0026C11C, before=before), ProgramNames(), Heap()], glue=GLUE + """
extern "C" uint32_t ours(GameObject* g, const String* name, uint32_t with_save, uint32_t) {
    begin(g);
    return g->read_profile_file(*name, with_save != 0);
}""")
def read_profile_file_0026C11C(rng):
    for good, with_save, before_it, _ in itertools.product((0, 1), (0, 1), ("", "profile0", "profile2"), range(4)):
        yield Case(game(m_menu_of_play=dict(link_=None), m_time_played=10.0, m_profile=text(before_it), m_profile_board=drawn_board(rng, SETTINGS=[("Sound", "f", 1.0)]), m_board=drawn_board(rng, GAME=[("TotalPlayTime", "f", 7.5)]),
                        m_checkpoint_board=drawn_board(rng), m628=drawn_board(rng), m_saved_board=drawn_board(rng, GAME=rng.choice((None, [("TotalPlayTime", "f", 55.5)])))),
                   Object("String", **text("profile1")), with_save, 0, answers={"good": [good, good], "with save": [with_save]}, uses=[ID])
