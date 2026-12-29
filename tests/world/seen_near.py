"""An entity's part INTERPOLATION in the original's memory for tests of who asks where a thing is seen: seen elsewhere, there, off, or no part, by where the entity is. seen_near.h does the same with ours."""
import struct

import sub_areas as guest
from sub_areas import uc, word

real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]                              # noqa: E731
OFF = {5: (5.0, 0.0625), 6: (-40.0, 0.15625), 7: (-150.0, -3.0)}                                   # along x and about y


def put(entity, turns_on=True):
    x, angle = word(entity + 0x70), word(entity + 0xA8)
    how = ((x * 2654435761 + angle * 40503) & 0xFFFFFFFF) >> 29
    its = guest.allocate(0x84)
    uc.mem_write(its, bytes(0x84))
    guest.put(entity + 0x168, its if how > 2 else 0)
    uc.mem_write(its + 0x18, bytes([how > 3]))
    guest.put(its + 8, entity)
    if turns_on:
        uc.mem_write(entity + 0x1C4, b"\1")
        uc.mem_write(entity + 0x120, b"\0")
    along, turn = OFF.get(how, (0.0, 0.0))
    guest.put(its + 0x30, shifted(x, along), word(entity + 0x80), word(entity + 0x90), word(entity + 0xA4), shifted(angle, turn), word(entity + 0xAC))


def shifted(value, by):
    its = real(value)
    return value if by == 0 or its != its or abs(its) > 1e30 else struct.unpack("<I", struct.pack("<f", its + by))[0]
