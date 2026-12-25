"""A program's own stages and light tables: the original keeps them as commands, ours as the settings themselves."""
import struct

from graphics.commands import MIXING
from graphics.light_registers import words_of

LIGHTS, MATERIAL_LIGHT, STAGES = 0x0079EED4, 0x0079FB7C, 0x94


def _of(image):
    """What 0x001E5EC8 makes the commands from, out of a KeptPixels."""
    out = {MIXING: image[:STAGES]}
    for table, use in enumerate((0, 1, 3)):
        at = STAGES + table * 0x408
        values = struct.unpack_from("<256H", image, at + 4)
        out[LIGHTS + 0x194 + use * 4] = image[at:at + 3]
        out[MATERIAL_LIGHT + 0x14 + table * 0x40C] = words_of(list(zip(values, struct.unpack_from("<256h", image, at + 0x204)))) + image[at + 3:at + 4]
    return out


KEPT_STAGES = 0x001E5EC8, MIXING, 0x00764580, _of
