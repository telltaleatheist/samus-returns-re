"""Tables of named values for a test: the words, and what the harness makes them from."""
import struct
from zlib import crc32

from harness.differential import Array, Block

WORDS = ["Walk", "Run", "Idle", "Jump", "Turn", "Fall", "Stop", "Wait", "Hide", "Look", "Aim", "Fire"]


def hashed(word):
    return crc32(word.encode()) ^ 0xFFFFFFFF


def stream(data, place=0):
    return {"place_": place, "data_": Block(data) if data is not None else None, "size_": len(data or b"")}


def value(rng, kind):
    if kind == "b":
        return bytes([rng.getrandbits(1)])
    if kind == "s":
        text = bytes(rng.randrange(0x20, 0x7F) for _ in range(rng.choice((0, 3, 30, 0xFF))))     # not 0x100: FIX (A), docs/fixes.md
        return text.ljust(0x100, b"\0")
    return rng.choice((rng.randbytes(4), struct.pack("<i", rng.randrange(-99, 99)) if kind == "i" else struct.pack("<f", rng.uniform(-9, 9))))


def values(rng, count, room=None, kinds="bfis", names=None):
    """A table with the first `count` words. Of these, those in `names` keep their name too."""
    entries, data = [], b""
    for word in WORDS[:count]:
        kind = rng.choice(kinds)
        entries.append({"id": hashed(word), "place": len(data), "kind": ord(kind)})
        data += value(rng, kind)
    names = [w for w in WORDS[:count] if rng.random() < 0.7] if names is None else names
    room = room if room is not None else (count + 9) // 10 * 10
    kept = (len(names) + 9) // 10 * 10
    blank = {"id": 0, "place": 0, "kind": 0}
    return {
        "entries_": {"data_": Array("NamedValues::Entry", entries + [blank] * (room - count)) if room else None, "count_": count, "room_": room,
                     "step_": 10, "grows_on_access_": True},
        "names_": {"data_": Array("StringId", [{"": w} for w in names + [None] * (kept - len(names))]) if kept else None, "count_": len(names),
                   "room_": kept, "step_": 10, "grows_on_access_": True},
        "values_": stream(data if count else None, rng.randrange(len(data) + 1)),
    }


def drawn_text(rng):
    return Block(bytes(rng.randrange(1, 256) for _ in range(rng.choice((0, 1, 30, 0xFE, 0xFF, 0x100, 0x120)))) + b"\0")


def id_of(word):
    return Block(struct.pack("<I", hashed(word)))
