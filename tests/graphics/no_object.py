"""Calls (tests/engine/calls.py) for a function whose first argument, if it has one, isn't an object."""
from engine.calls import Calls


class NoObject(Calls):
    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False
