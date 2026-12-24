"""A made-up 3DS cartridge image: the smallest one the setup kit's reader opens, holding whatever code it is given.
Nothing in it comes from a game. Layout: https://www.3dbrew.org/wiki/NCSD and /NCCH."""
import hashlib
import struct

UNIT = 0x200


def _sha256(data):
    return hashlib.sha256(data).digest()


def _padded(data):
    return data + bytes(-len(data) % UNIT)


def make(code, title, product, encrypted=False):
    """The image's bytes: one partition with an extended header and an ExeFS whose only file is .code."""
    exheader = bytes(0x400)
    exefs_header = bytearray(UNIT)
    if code is not None:
        exefs_header[:16] = struct.pack("<8sII", b".code", 0, len(code))
        exefs_header[0x1E0:0x200] = _sha256(code)   # the hashes run backwards from the header's end
    exefs = bytes(exefs_header) + _padded(code or b"")

    ncch = bytearray(UNIT)
    ncch[0x100:0x104] = b"NCCH"
    ncch[0x118:0x120] = struct.pack("<Q", title)
    ncch[0x150:0x150 + len(product)] = product
    ncch[0x160:0x180] = _sha256(exheader)
    ncch[0x180:0x184] = struct.pack("<I", len(exheader))
    ncch[0x188 + 7] = 4   # the "not encrypted" flag, which the reader doesn't trust
    ncch[0x1A0:0x1AC] = struct.pack("<III", (UNIT + len(exheader)) // UNIT, len(exefs) // UNIT, 1)
    ncch[0x1C0:0x1E0] = _sha256(exefs[:UNIT])
    body = exheader + exefs
    if encrypted:   # what encryption looks like from outside: sections that don't match the header's hashes
        body = bytes(b ^ 0x5A for b in body)
    partition = bytes(ncch) + body

    ncsd = bytearray(0x800)
    ncsd[0x100:0x104] = b"NCSD"
    ncsd[0x108:0x110] = struct.pack("<Q", title)
    ncsd[0x120:0x128] = struct.pack("<II", len(ncsd) // UNIT, len(partition) // UNIT)
    return bytes(ncsd) + partition
