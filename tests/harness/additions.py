"""What a test adds to the harness for itself: the 3DS's kernel answering a call, a part of the game stood in for.

A test names its additions (`additions=[Clock()]`), each in a file of its own beside the tests that use it, or here in
harness/ when many do. The whole file of an addition counts in the key of the tests that name it, and in no other's."""


class Addition:
    """One addition. Every method may be left out. `case` is the Case; what it was given by name is in case.given,
    and the memory made for it in case.memory (memory.py)."""

    glue = ""                 # C++ for our side: what stands in for the same thing there
    sources = ()

    def key(self, case):
        """Anything of our side, besides the answers, that the comparison rests on; called after our call."""

    def attach(self, original):
        """Once, before the original's first call: put hooks on original.uc."""

    def before_original(self, original, case):
        """Before each of the original's calls."""

    def read_original(self, original, case, value, after):
        """Right after it: the value it returned and the memory it left, as they are to be compared."""
        return value, after

    def after_original(self, original, case):
        """After it: what the original did that ours must have done too, as plain data (None: nothing to compare)."""

    def before_ours(self, library, case):
        """Before each of our calls. library: the test's, as ctypes opened it."""

    def read_ours(self, library, case, value):
        """Right after it, before our memory is read back (case.memory)."""

    def after_ours(self, library, case):
        """After it: the same data as after_original's."""
