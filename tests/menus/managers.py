"""What the tests of the menus' manager and of its stages share."""
from engine.calls import Calls
from menus.widgets import SOURCES

STAGE_SOURCES = [*SOURCES, "src/game/menus/stage.cpp", "src/game/menus/menu_manager.cpp", "src/game/menus/binding.cpp", "src/game/menus/focus.cpp",
                 "src/game/menus/symbol_tables.cpp",
                 "tests/menus/manager_outside.cpp"]


class Noted(Calls):
    """For a function whose first argument is a number, too."""

    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False
        self.object = case.memory._of[case.given["manager"]].there
