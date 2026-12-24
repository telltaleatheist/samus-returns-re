#!/usr/bin/env python3
"""Find the 3DS library functions this game shares with A Link Between Worlds, by comparing their code.

    python3 tools/sdkmatch.py ALBW_CODE_BIN MSR_CODE_BIN ALBW_PORT_INVENTORY

Both games link Nintendo's SDK and the same C library. Two functions match when every word is equal, leaving out what
the linker fills in: branch targets, offsets of constants, and words that are addresses. Writes
tools/library_matches.tsv: the address here, the size, and the address there. Small functions are skipped, because
they can match by chance: under 32 bytes, or under 60 when ALBW's inventory gives them to the game itself.
"""
import collections
import csv
import os
import struct
import sys

BASE, TEXT_END = 0x100000, 0x6C4848
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'library_matches.tsv')
LIBRARY = ('sdk/system', 'sound-lib', 'crt/runtime', 'unknown')  # an unlabeled ALBW function shared by both games
SMALLEST, SMALLEST_GAME = 32, 60


def mask(data):
    """The code with everything the linker decides blanked."""
    out = []
    for w in struct.unpack('<%dI' % (len(data) // 4), data[:len(data) // 4 * 4]):
        if (w >> 24) & 15 in (10, 11) or w >> 25 == 0x7D:  # b, bl, blx
            w &= 0xFF000000
        elif w & 0x0F7F0000 == 0x051F0000:  # ldr from the literal pool
            w &= 0xFF7FF000
        elif BASE <= w < 0x800000:
            w = 0xFFFFFFFF
        out.append(w)
    return tuple(out)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__.split('\n\n')[1].strip())
    with open(sys.argv[1], 'rb') as f:
        theirs = f.read()
    with open(sys.argv[2], 'rb') as f:
        ours = mask(f.read()[:TEXT_END - BASE])
    head = SMALLEST // 4
    where = collections.defaultdict(list)
    for i in range(len(ours) - head):
        where[ours[i:i + head]].append(i)
    rows = {}
    with open(sys.argv[3], encoding='utf-8') as f:
        for r in csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE):
            address, size = int(r['address'], 16), int(r['size'])
            if size < (SMALLEST if r['subsystem'] in LIBRARY else SMALLEST_GAME):
                continue
            code = mask(theirs[address - BASE:address - BASE + size])
            for i in where.get(code[:head], ()):
                if ours[i:i + len(code)] == code:
                    rows.setdefault(BASE + 4 * i, (size, address))
                    break
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('address\tsize\talbw_address\n')
        for a, (size, address) in sorted(rows.items()):
            f.write('%08X\t%d\t%08X\n' % (a, size, address))
    print('%d functions, %.1f KB' % (len(rows), sum(s for s, _ in rows.values()) / 1024))


if __name__ == '__main__':
    main()
