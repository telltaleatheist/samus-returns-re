"""Files that move the camera, drawn: what tests/world/camera_files.py and tests/script/credits_scenes.py read."""
import struct


def a_file(rng, most=60, names=("Camera0", "Camera1")):
    data = bytearray(struct.pack("<4s2I", b"MCAN", 0x30001, 0))

    def add(form, *numbers):
        data.extend(struct.pack("<" + form, *numbers))
        return len(data) - struct.calcsize("<" + form)

    def curve(low, high, length):
        count = rng.choice((0, 1, 2, 2, 5, 9))
        frames = sorted(rng.uniform(0, length) for _ in range(count))
        keys = len(data)
        for frame in frames:
            add("4f", frame, rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(low, high))
        return add("4IfI", count, 0x10, 2, 0, rng.uniform(low, high), keys if count else 0)

    def some(low, high, length, chance=0.7):
        return curve(low, high, length) if rng.random() < chance else 0
    entries = []
    for i in range(rng.choice((1, 1, 2))):
        length = rng.uniform(5, most)
        moves = add("3I", *(some(-900, 900, length) for _ in range(3))) if rng.random() < 0.8 else 0
        turns = add("3I", *(some(-3, 3, length) for _ in range(3))) if rng.random() < 0.3 else 0
        groups = add("3I", moves, turns, 0) if moves else 0
        targets = add("3I", *(some(-900, 900, length) for _ in range(3))) if rng.random() < 0.8 else 0
        singles = [some(-1, 1, length, 0.5), some(0.1, 2, length, 0.5), *(some(1, 9, length, 0.2) for _ in range(3))]
        target = add("3f", *(rng.uniform(-900, 900) for _ in range(3)))
        name = len(data)
        data.extend(names[i].encode() + b"\0\0" + bytes(-(len(data) + len(names[i]) + 2) % 4))
        entries.append(add("2I10fI5f7I", name, 0, length, *(rng.uniform(-900, 900) for _ in range(3)), *(rng.uniform(-3, 3) for _ in range(3)), 1, 1, 1, target,
                           rng.uniform(-1, 1), rng.uniform(0.1, 2), 1.6, 1, 1000, groups, targets, *singles))
    following = 0
    for entry in reversed(entries):
        following = add("2I", entry, following)
    struct.pack_into("<I", data, 8, following)
    return bytes(data).hex()
