"""Blackboards for the tests: made with sections, values and packages."""
import struct

from base.named_values import WORDS, hashed, stream, value
from harness.differential import Array, Block, Object, Pointers

SECTIONS = ["PLAYER", "GAME", "MAP", "ITEMS", "BOSSES", "s010", "s020", "s030", "s040", "s050", "s060", "s070"]
PACKAGES = ["common", "maps", "other"]
BUCKETS = 11


# --- what a case is made of ---
def padded(count):
    return (count + 9) // 10 * 10


def section(rng, word, count):
    """A section with its own name and `count` values."""
    entries, data = [{"id": hashed("ID"), "place": 0, "kind": ord("u")}], struct.pack("<I", hashed(word))
    for name in WORDS[:count]:
        kind = rng.choice("bfis")
        entries.append({"id": hashed(name), "place": len(data), "kind": ord(kind)})
        data += value(rng, kind)
    names = [w for w in WORDS[:count] if rng.random() < 0.7]
    room, kept = padded(len(entries)), padded(len(names))
    return Object("game::Section", package=None, changed=rng.getrandbits(1), values={
        "entries_": {"data_": Array("NamedValues::Entry", entries + [{"id": 0, "place": 0, "kind": 0}] * (room - len(entries))),
                     "count_": len(entries), "room_": room, "step_": 10, "grows_on_access_": True},
        "names_": {"data_": Array("StringId", [{"": w} for w in names + [None] * (kept - len(names))]) if kept else None, "count_": len(names),
                   "room_": kept, "step_": 10, "grows_on_access_": True},
        "values_": stream(data, rng.randrange(len(data) + 1))})


def pairs(items):
    room = padded(len(items))
    return {"values_": Pointers([v for _, v in items] + [None] * (room - len(items)), of="game::Section") if room else None,
            "keys_": Block(struct.pack(f"<{room}I", *(k for k, _ in items), *[0] * (room - len(items)))) if room else None,
            "count_": len(items), "room_": room, "step_": 10}


def table(node, items, hash_of):
    """Its members, for (key, value) added in that order."""
    buckets, nodes = [None] * BUCKETS, []
    for key, held in items:
        at = hash_of(key) % BUCKETS
        made = Object(node, key=key, value=held, next=None, previous=nodes[-1] if nodes else None, next_in_bucket=buckets[at])
        if nodes:
            nodes[-1].rows[0]["next"] = made
        buckets[at] = made
        nodes.append(made)
    return {"count_": len(nodes), "last_": nodes[-1] if nodes else None, "first_": nodes[0] if nodes else None,
            "buckets_": {"data_": Pointers(buckets, of=node), "count_": BUCKETS, "room_": BUCKETS, "step_": 10, "grows_on_access_": True}}


IDS, NAMED = "TableNode<unsigned int, unsigned int>", "TableNode<msr::StringId, msr::game::SectionPackage *>"


def board(rng, count, packages=0, default=False, locked=False, words=SECTIONS, most=3):
    """A blackboard with the first `count` sections; each package names two of all there are, and what is left goes to the last
    package if that is the default."""
    made = Object("game::Blackboard", locked_=locked, file_=text("save"), ending_=text(".bin"))
    all_of = [Object("game::SectionPackage", owner=made, name=PACKAGES[i], changed=0) for i in range(packages)]
    named = [[hashed(w) for w in SECTIONS[i * 2:i * 2 + 2]] for i in range(packages)]
    inside, sections = [[] for _ in all_of], []
    for word in words[:count]:
        it = section(rng, word, rng.randrange(most + 1))
        sections.append((hashed(word), it))
        into = next((i for i, ids in enumerate(named) if hashed(word) in ids), packages - 1 if default else None)
        if into is not None:
            if hashed(word) not in named[into]:
                named[into].append(hashed(word))
            it.rows[0]["package"] = all_of[into]
            inside[into].append((hashed(word), it))
    for package, ids, held in zip(all_of, named, inside):
        package.rows[0].update(ids=table(IDS, [(i, i) for i in ids], lambda key: key), sections=pairs(held))
    made.rows[0].update(sections_=pairs(sections), packages_=table(NAMED, list(zip(PACKAGES, all_of)), hashed),
                        default_package_=all_of[-1] if default else None)
    return made


def text(it):
    if it is None:
        return {"text_": None, "length_": 0, "hash_": 0xFFFFFFFF}
    data = it if isinstance(it, bytes) else it.encode()
    from zlib import crc32
    return {"text_": Block(data + b"\0"), "length_": len(data), "hash_": crc32(data) ^ 0xFFFFFFFF}


def section_of(word, values, changed):
    """A section with those values, each (name, kind, value)."""
    entries, data = [{"id": hashed("ID"), "place": 0, "kind": ord("u")}], struct.pack("<I", hashed(word))
    for name, kind, value in values:
        entries.append({"id": hashed(name), "place": len(data), "kind": ord(kind)})
        data += value.encode() + b"\0" if kind == "s" else struct.pack("<" + kind.replace("u", "I"), value)
    names = [name for name, _, _ in values]
    room, kept = padded(len(entries)), padded(len(names))
    return Object("game::Section", package=None, changed=changed, values={
        "entries_": {"data_": Array("NamedValues::Entry", entries + [{"id": 0, "place": 0, "kind": 0}] * (room - len(entries))),
                     "count_": len(entries), "room_": room, "step_": 10, "grows_on_access_": True},
        "names_": {"data_": Array("StringId", [{"": w} for w in names + [None] * (kept - len(names))]) if kept else None, "count_": len(names),
                   "room_": kept, "step_": 10, "grows_on_access_": True},
        "values_": stream(data, 0)})


def drawn_board(rng, **sections):
    """Some sections that nobody asks for, and these: word=(values) or None."""
    made = board(rng, 0)
    held = [(hashed(w), section_of(w, [("x", "f", rng.random())], rng.getrandbits(1))) for w in rng.sample(["MAP", "BOSSES", "s010"], rng.randrange(4))]
    held += [(hashed(w), section_of(w, values, rng.getrandbits(1))) for w, values in sections.items() if values is not None]
    made.rows[0]["sections_"] = pairs(held)
    return made.rows[0]
