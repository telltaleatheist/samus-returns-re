#!/usr/bin/env python3
"""For tests/world/callbacks.py: every event and note of the actions in the player's actor files, as the original reads them (0x18451C). A line for each:
its number, what it is told as a file has it, and the first model that its file names, or "-"."""
from pathlib import Path
import re
import struct
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent)]
import actor_files as actors  # noqa: E402
from actor_files import byte, files, put, word  # noqa: E402

SIZES = {"b": 1, "f": 4, "i": 4, "u": 4, "v": 12}


def told(kind, given):
    stream = given + 0x30
    held, end = [(word(e), byte(e + 8), word(e + 4)) for e in actors.items(given, 0xC)], bytes.fromhex(actors.bytes_at(stream))
    data = struct.pack("<I", len(held))
    for name, letter, place in held:
        size = SIZES.get(chr(letter)) or end.index(b"\0", place) + 1 - place
        data += struct.pack("<IB", name, letter) + end[place:place + size]
    return kind, data.hex()


def of_actions(one):
    """The events and notes of all actions of a class, as actor_files.py goes through them."""
    for _, group in actors.table_at(one + 0x54):
        for _, each in actors.table_at(word(group)):
            node = word(word(each) + 0x2C)
            while node:
                action = node + 4
                for events in (word(place) for place in actors.items(action + 0x98, 4)):
                    for event in map(word, actors.items(events, 4) if events else ()):
                        yield actors.half(event + 4), word(event + 8)
                for lists in (0xB0, 0xC8, 0xE0):
                    for note in actors.items(action + lists, 0xC):
                        yield actors.half(note + 4), word(note + 8)
                node = word(node + 0xFC)


def main():
    actors.classes_wanted()
    for run in actors.of_the_dump():
        files.new()
        actors.animations.clear()
        data = {}
        for command, *rest in run:
            if command == "file":
                data[rest[0]] = bytes.fromhex(rest[1])
                files.cartridge["rom:/" + rest[0]] = "whole", data[rest[0]]
            elif command == "boot":
                files.boot()
                put(0x76F360, files.allocate(0x400))   # the scene, asked for the store of animations
                files.uc.mem_write(word(0x76F360), bytes(0x400))
                actors.register()
            else:
                actors.use(*rest)
        for name, one in actors.actors().items():
            model = re.search(rb"[\w/.\-]+\.bcmdl", data[f"actors/{name[5:]}.bmsad"])
            for kind, given in of_actions(one):
                print(*told(kind, given), model[0].decode() if model else "-")


if __name__ == "__main__":
    main()
