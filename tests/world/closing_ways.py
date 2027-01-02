#!/usr/bin/env python3
"""That a way is no longer good once one of its polygons closes, as when a block comes back, ours (FoundWay in src/game/world/nav_search.h) against the original's (0x6B7FA8, 0x6B81B4, 0x6B8218, 0x6B8334, with
0x191BBC, 0x1E51F4, 0x5415B0, 0x541724), and what those who follow one do then: how the navigation goes on (0x406D08, 0x406184, 0x405F74, 0x445BF4, 0x5C49B8), and when a new one is looked for. Of each that
keeps such a way: "larva", the node of Area 10's Metroids as `larvae` runs it (0x284D30); "back", those that bring a creature to its path as `ways_back` does (0x288C7C); "baby", the Baby's that follows her
and its AI's to a block as `babies` does (0x2946D8, 0x3CDD7C). Their drawn requests, and between them polygons close and open, mostly those of a way that is kept. All that those tests compare is compared, which
ways are good, and how many hear of the next polygon: none that was let go or found anew is left in the list, nor twice.

Stood in for: what those tests name, but for the list. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import importlib
from pathlib import Path
import sys

KIND = sys.argv[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
test = importlib.import_module({"larva": "larvae", "back": "ways_back", "baby": "babies"}[KIND])
import nav_ways  # noqa: E402
from crawl import ai, byte, found, guest, said, uc, word  # noqa: E402

FOLLOWS, STEERS, TO_PATH = 2, 4, 0x130        # the kinds of what follows a path; and in those, the way to it, which hears too but knows no polygons: ours doesn't tell it
LISTS = nav_ways.MESH + 0x3C, nav_ways.MESH + 0x7C
uc.hook_del(guest.HOOKS.pop(0x6B7FA8))
ours_of, requests_of = test.Original, test.requests


def heard(*_):
    found["a way heard that it is no longer good"] += 1
    found["the way to a block did"] += KIND == "baby" and uc.reg_read(guest.R[0]) == ai.theirs.ai + 0x8E4


uc.hook_add(guest.UC_HOOK_CODE, heard, begin=0x6B81F8, end=0x6B81F8)


def ways_kept():
    """Where the ways are that are in the list."""
    at, all_of_them = word(LISTS[0] + 8), []
    while at:
        who, tells = guest.words(word(at), 2)
        if tells == 0x6B81B4:
            all_of_them.append(who)
        at = word(at + 4)
    return all_of_them


def polygons_of(way):
    return [nav_ways.half(way + 0xE44 + 2 * i) for i in range(word(way + 0xE40))]


class Original(ours_of):
    def is_to_path(self, way):
        """It is of what its navigation goes by."""
        kind, entity = guest.words(way - TO_PATH + 8, 2)
        return kind in (FOLLOWS, STEERS) and entity == self.entity

    def do(self, what, *given):
        if what != "closes":
            lines = super().do(what, *given)
            if what in ("ways", "new"):
                for each in LISTS:
                    guest.put(each + 0x10, guest.ALLOCATOR)
            return lines
        said.clear()
        number, is_open = given
        guest.call(0x191BBC, nav_ways.polygons()[number], is_open)
        if KIND == "baby":
            good = [str(byte(each + 4)) for each in (self.follows + test.WAY, self.ai + 0x8E4)]
        else:
            mode, path = word(self.navigation + 0x60), 0
            if mode and word(mode + 8) in (FOLLOWS, STEERS):
                guest.call(0x5C49B8, mode)
                path = uc.reg_read(guest.R[0])
            good = [str(int(path != 0))]
        kept = ways_kept()
        to_path = [each for each in kept if self.is_to_path(each)]
        if any(polygons_of(each) for each in to_path):
            raise SystemExit("a way to a path knows its polygons")
        said.append(" ".join(("heard", *good, str(len(kept) - len(to_path)))))
        if KIND == "baby":
            return said + list(self.shown())
        lines = said + list(self.state()) + list(self.goes())
        return lines + sorted(self.kept())


def requests(rng):
    closed = []
    has_ways = False
    for line in requests_of(rng):
        yield line
        has_ways |= line[0] == ("new" if KIND == "baby" else "ways")
        if not has_ways or line[0] not in ("goes", "step", "around", "runs", "flying") or rng.random() > 0.12:
            continue
        for _ in range(rng.choice((1, 1, 2))):
            its = [number for way in ways_kept() for number in polygons_of(way) if number != nav_ways.NOTHING]
            count = len(nav_ways.polygons())
            if closed and rng.random() < 0.5:
                yield "closes", closed.pop(rng.randrange(len(closed))), 1
                found["a polygon opens"] += 1
            elif count:
                number = rng.choice(its) if its and rng.random() < 0.8 else rng.randrange(count)
                found["a polygon of a way closes" if number in its else "another polygon closes"] += 1
                yield "closes", number, 0
                closed.append(number)


test.Original, test.requests = Original, requests
if __name__ == "__main__":
    try:
        test.main()
    except SystemExit as why:                 # how much of each there has to be is that test's own; all is alike by then
        if not str(why).startswith("hardly any"):
            raise
    cases = ["a way heard that it is no longer good", "a polygon of a way closes", "another polygon closes", "a polygon opens"] + ["the way to a block did"] * (KIND == "baby")
    if min(found[each] for each in cases) < 50:
        raise SystemExit(f"hardly any of something: {found}")
    print(", ".join(f"{found[each]} {each}" for each in cases))
