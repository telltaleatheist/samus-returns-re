"""What the title shows of a save, out of two of its files (0x003F8B98): the numbers, the tanks, the percent, the gallery's quarters, what of the menu was seen, and which pictures at the credits' end."""
from engine.boards import drawn_board
from engine.calls import Calls
from harness.differential import Block, Case, Global, Object, differential
from harness.heap import Heap
from harness.memory import NO_NAME
from harness.names import Names

SOURCES = ["src/game/menus/file_summary.cpp", "src/game/engine/blackboard.cpp", "src/game/base/named_values.cpp", "src/game/base/memory_stream.cpp", "src/game/base/list.cpp", "src/game/base/string.cpp",
           "src/game/reflection/class.cpp"]
AREAS = ("s000_surface", "s010_area1", "s020_area2", "s030_area3", "s040_area4", "s060_area6", "s070_area7", "s090_area9", "s100_area10")
TANKS = [f"ITEM_RESERVE_TANK_{which}_{what}" for which in ("LIFE", "SPECIAL_ENERGY", "MISSILE") for what in ("ACTIVE", "FULL")]
SHOWN = [*TANKS, "GAME_COMPLETED", "GalleryMetroidIIUnlocked", "GalleryConceptArtUnlocked", "GalleryMusicUnlocked", "GalleryMetroidIISeen", "GalleryConceptArtSeen", "GalleryMusicSeen", "FusionMode", "CreditsButtonSeen", "HardModeButtonSeen", "FusionModeButtonSeen", "AMIIBO_MENU_UNLOCKED", "AmiiboButtonSeen", "MenuAmiiboTutorialPlayed"]
NUMBERS = ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE", "ITEM_METROID_TOTAL_COUNT", "ITEM_METROID_COUNT")
# The original's own names, which the program's static constructors make.
IDS = {0x708AAC: "PLAYER", 0x708AB0: "PLAYER_INVENTORY", 0x70839C: "GAME", 0x7083A0: "GAME_PROGRESS", 0x708CF4: "SETTINGS", 0x7087CC: "LevelID", 0x708C70: "ScenarioID", 0x708DD8: "StartPoint",
       0x7086C4: "ITEM_CURRENT_LIFE", 0x7086D4: "ITEM_MAX_LIFE", 0x7083A4: "GAME_COMPLETED", 0x7080E0: "CreditsButtonSeen", 0x7084C8: "HardModeButtonSeen", 0x70835C: "FusionModeButtonSeen",
       0x707C14: "FusionMode", 0x708190: "Difficulty", 0x707BC8: "GalleryMetroidIIUnlocked", 0x707BC4: "GalleryConceptArtUnlocked", 0x707BCC: "GalleryMusicUnlocked", 0x707BBC: "GalleryMetroidIISeen",
       0x707BB8: "GalleryConceptArtSeen", 0x707BC0: "GalleryMusicSeen", 0x7086C0: "ITEM_METROID_TOTAL_COUNT", 0x7086BC: "ITEM_METROID_COUNT", 0x708EB8: "TotalPlayTime",
       **{0x708748 + 4 * i: name for i, name in enumerate(TANKS)}, 0x707A00: "AMIIBO_MENU_UNLOCKED", 0x707DD8: "AmiiboButtonSeen", 0x707BD8: "MenuAmiiboTutorialPlayed",
       **dict(zip((0x708C04, 0x708C08, 0x708C0C, 0x708C18, 0x708C24, 0x708C2C, 0x708C38, 0x708C3C, 0x708C40), AREAS)), 0x707C38: "_PROGRESS", 0x707C3C: "_CHOZO_SEEN", 0x7082DC: "FINAL_IMAGE",
       0x7084E4: "HIDDEN_IMAGE"}


class ProgramNames(Names):
    def before_original(self, original, case):
        super().before_original(original, case)
        for at, word in IDS.items():
            self._write(at, self._make(word.encode()))
        self._write(0x7049F8, NO_NAME)
        self._before = self._counts()


def before(calls, _case):
    """The original is given the summary from +0x54 on."""
    calls.set("r3", calls.reg("r3") + 0x54)


@differential(0x003F8B98, takes=["pointer", "pointer", "pointer", "pointer"], returns="u32", sources=SOURCES,
              additions=[Calls({}, at=0x003F8B98, before=before), ProgramNames(), Heap()], glue="""
#include "game/engine/blackboard.h"
#include "game/menus/file_summary.h"
#include "game/menus/panels_lock.h"
using namespace msr;
using namespace msr::game;
bool msr::game::title_has_amiibo() { return true; }   // as in the original
template struct msr::TableNode<uint32_t, uint32_t>;
template struct msr::TableNode<StringId, SectionPackage*>;
extern "C" uint32_t ours(void*, Blackboard* profile, Blackboard* save, FileSummary* to) { return summarize(*profile, *save, *to); }""")
def summarize_003F8B98(rng):
    for i in range(160):
        def some(values, share=0.8):
            return [value for value in values if rng.random() < share]
        where = [("LevelID", "s", "c10_samus"), ("ScenarioID", "s", "s010_area1"), ("StartPoint", "s", "ST_A")]
        if i % 8 == 0:
            where.pop(rng.randrange(3))
        settings = some([(name, "b", rng.random() < 0.6) for name in SHOWN] + [("Difficulty", "i", rng.randrange(3)), ("SuitsUnlocked", "u", rng.randrange(1 << 9))])
        items = some([(name, "f", rng.choice((0.0, rng.uniform(0, 1100), 99.0))) for name in NUMBERS])
        steps = some([(area + "_PROGRESS", "i", rng.randrange(25)) for area in AREAS])
        full = rng.random() < 0.3
        won = some([(area + "_PROGRESS", "i", most if full else rng.randrange(-2, most + 3)) for area, most in zip(AREAS, (14, 14, 18, 21, 21, 23, 12, 13, 14))], 1 if full else 0.8)
        settings += some([(name + "_CHOZO_SEEN", "i", 4 if full else rng.randrange(5)) for name in (*AREAS, "FINAL_IMAGE", "HIDDEN_IMAGE")], 0.9)
        if i % 5 == 0:
            settings, items = [(n, "f" if k == "b" else "i" if k == "u" else "b", v) for n, k, v in settings], [(n, "i", int(v)) for n, k, v in items]    # values of another kind
        yield Case(Block(bytes(16)), Object("game::Blackboard", **drawn_board(rng, SETTINGS=settings if i % 7 else None)),
                   Object("game::Blackboard", **drawn_board(rng, PLAYER=where, PLAYER_INVENTORY=items if i % 9 else None, GAME=[("TotalPlayTime", "f", rng.uniform(0, 1e5)), *steps], GAME_PROGRESS=won if i % 6 else None)),
                   Object("game::FileSummary"), uses=[Global("Section::s_id_name", value="ID")])
