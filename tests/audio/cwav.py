"""Drawn sound files for the tests (docs/audio.md, "The files")."""
import struct


def size_of(how, samples):
    return samples if how == 0 else 2 * samples if how == 1 else samples // 14 * 8 + (1 + (samples % 14 + 1) // 2 if samples % 14 else 0)


def drawn(rng, how, count=None, end=None, rate=None):
    """A file, its parts in any order that its places allow."""
    count, end = count or rng.randrange(1, 4), end or rng.randrange(20, 300)
    start = rng.randrange(end - 1) // 14 * 14 if how == 2 else rng.randrange(end - 1)
    loops, rate = rng.random() < 0.6, rate or rng.randrange(1, 50000)
    around = lambda: bytes(rng.randrange(3) * 4)  # noqa: E731
    channels, places, numbers = bytearray(), [], []
    samples, firsts = bytearray(24) + around(), []
    for _ in range(count):
        firsts.append(len(samples))
        samples += rng.randbytes(size_of(how, end)) + around()
    table = 0x14 + 4 + 8 * count - 0x14   # from the count's own place
    for i in range(count):
        channels += around()
        places.append(table + len(channels))
        leads = 0x14 + rng.randrange(3) * 4
        channels += struct.pack("<HHIHHI", 0x1F00, 0, firsts[i], 0x300 if how == 2 else 0, 0, leads if how == 2 else 0xFFFFFFFF) + bytes(leads - 16)
        if how == 2:
            channels += struct.pack("<16h", *(rng.randrange(-2048, 4096) for _ in range(16)))
            channels += b"".join(struct.pack("<Hhh", rng.randrange(256), rng.randrange(-32768, 32768), rng.randrange(-32768, 32768)) for _ in range(2)) + bytes(2)
    info = struct.pack("<BBHIIIII", how, loops, 0, rate, start, end, 0, count) + b"".join(struct.pack("<HHI", 0x7100, 0, p) for p in places) + channels
    info_at = 0x40 + 4 * rng.randrange(4)
    data_at = info_at + 8 + len(info)
    head = b"CWAV" + struct.pack("<HHIIII", 0xFEFF, 0x40, 0x2010000, data_at + 8 + len(samples), 2, 0x7000)
    head = head[:0x14] + struct.pack("<II", 0x7000, info_at) + struct.pack("<I", 8 + len(info)) + struct.pack("<III", 0x7001, data_at, 8 + len(samples))
    file = head.ljust(info_at, b"\0") + b"INFO" + struct.pack("<I", 8 + len(info)) + info + b"DATA" + struct.pack("<I", 8 + len(samples)) + samples
    return file
