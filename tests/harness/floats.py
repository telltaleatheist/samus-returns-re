"""Floats for a test to draw, as their bits. A test names a float by a number (1.5) or, for what a number can't say, by
bits(0x7FA00000)."""
import struct


class bits(int):
    """A float given as its 32 bits, or a double as its 64."""


def of(value, size=4):
    """The bits of a float a test gave as either."""
    if isinstance(value, bits):
        return int(value)
    try:
        return struct.unpack("<I" if size == 4 else "<Q", struct.pack("<f" if size == 4 else "<d", value))[0]
    except OverflowError:
        raise ValueError(f"{value} is too large for a float") from None


# Zeros, the smallest and largest denormals, the smallest normals, 0.5, 1 and their neighbors, 2^23 and 2^24 (where the
# fractions end), the integer limits and their neighbors, the largest floats, infinities; then NaNs: the default, quiet
# with a payload, signaling. Each with both signs.
_POSITIVE = [0x00000000, 0x00000001, 0x00400000, 0x007FFFFF, 0x00800000, 0x00800001, 0x01000000, 0x3EFFFFFF, 0x3F000000,
             0x3F000001, 0x3F7FFFFF, 0x3F800000, 0x3F800001, 0x3FC00000, 0x40200000, 0x4B000000, 0x4B7FFFFF, 0x4B800000,
             0x4EFFFFFF, 0x4F000000, 0x4F000001, 0x4F7FFFFF, 0x4F800000, 0x7F7FFFFF, 0x7F800000]
NANS = [bits(sign | b) for b in (0x7FC00000, 0x7FC12345, 0x7F800001, 0x7FA00000) for sign in (0, 0x80000000)]
SPECIAL = [bits(sign | b) for b in _POSITIVE for sign in (0, 0x80000000)] + NANS


def draw(rng, kind=None):
    """One float: a special one, any pattern of bits, or an ordinary number such as the game's own."""
    kind = kind or rng.choice(("special", "any", "ordinary", "ordinary"))
    if kind == "special":
        return rng.choice(SPECIAL)
    if kind == "any":
        return bits(rng.getrandbits(32))
    return bits(of(rng.choice((1, -1)) * rng.random() * 2.0 ** rng.randrange(-12, 17)))


def wide(rng):
    """One double, many of them near what a float can hold."""
    kind = rng.randrange(4)
    if kind == 0:
        return bits(rng.getrandbits(64))
    if kind == 1:   # around the smallest normal float and the denormal ones under it
        return bits(rng.getrandbits(1) << 63 | rng.randrange(0x360, 0x383) << 52 | rng.choice((0, (1 << 52) - 1, 1 << 28, rng.getrandbits(52))))
    if kind == 2:   # around the largest float
        return bits(rng.getrandbits(1) << 63 | rng.choice((0x47E, 0x47F, 0x7FF, 0x000)) << 52 | rng.choice((0, 1, (1 << 52) - 1, 0xFFFFFF << 28 & (1 << 52) - 1, rng.getrandbits(52))))
    return bits(of(rng.uniform(-1000, 1000), 8))
