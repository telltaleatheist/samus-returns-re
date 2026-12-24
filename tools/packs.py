#!/usr/bin/env python3
"""Looks inside the .pkg archives of your own dump of the game, by the game's own lookup rules (docs/packs.md).

    packs.py DUMP summary              counts, and whether every table is sound
    packs.py DUMP find NAME            where a file is: loose, in which packs, its size in files.toc
    packs.py DUMP pack PACK            one pack's entries: hash, offset, size, first four bytes
    packs.py DUMP set KEY [--auto]     the packs a set names, and which of them the dump has

DUMP is a decrypted .3ds, .cci or .cxi (or MSR_DUMP, with - given for DUMP). Everything is read from it; nothing is
written. A name is the path inside the RomFS without a leading slash.
"""
import argparse
import os
import struct
import sys
import zlib

UNIT = 0x200
NONE = 0xFFFFFFFF
TOC = 'system/files.toc'
SETS = 'system/pkg/pack_sets.bpsi'
SETS_AUTO = 'system/pkg/pack_sets_auto.bpsi'
LONGEST_NAME = 263


class BadFile(Exception):
    pass


def name_hash(name):
    """0x1D0248: CRC-32 without the final inversion."""
    return zlib.crc32(name.encode('utf-8')) ^ 0xFFFFFFFF


def words(data, at, n):
    if at < 0 or at + 4 * n > len(data):
        raise BadFile('a table runs past the end of its file')
    return struct.unpack_from('<%dI' % n, data, at)


class RomFs:
    """The files of a dump's RomFS: {path: (offset in the dump, size)}."""

    def __init__(self, path):
        self.file = open(path, 'rb')
        self.length = os.path.getsize(path)
        ncch = 0
        if self.at(0x100, 4) == b'NCSD':
            ncch = struct.unpack('<I', self.at(0x120, 4))[0] * UNIT
        if self.at(ncch + 0x100, 4) != b'NCCH':
            raise BadFile('not a 3DS game image')
        romfs = ncch + struct.unpack('<I', self.at(ncch + 0x1B0, 4))[0] * UNIT
        if romfs == ncch or self.at(romfs, 4) != b'IVFC':
            raise BadFile('no readable RomFS: the dump is encrypted (decrypt it on your own 3DS) or damaged')
        hashes = struct.unpack('<I', self.at(romfs + 8, 4))[0]
        shift = struct.unpack('<I', self.at(romfs + 0x4C, 4))[0]
        if shift > 24:
            raise BadFile('bad RomFS header')
        block = 1 << shift
        level3 = romfs + (0x60 + hashes + block - 1) // block * block
        head = struct.unpack('<10I', self.at(level3, 40))
        folders, files = self.at(level3 + head[3], head[4]), self.at(level3 + head[7], head[8])
        self.files = {}
        self.walk(folders, files, level3 + head[9])

    def at(self, offset, size):
        if offset < 0 or offset + size > self.length:
            raise BadFile('the dump is cut short, or its tables are damaged')
        self.file.seek(offset)
        return self.file.read(size)

    def read(self, path):
        if path not in self.files:
            raise BadFile('the dump has no ' + path)
        return self.at(*self.files[path])

    def walk(self, folders, files, data):
        def name(table, at, length):
            if at + length > len(table):
                raise BadFile('a RomFS name runs past its table')
            return table[at:at + length].decode('utf-16-le', 'replace')

        waiting, seen_folders, seen_files = [(0, '')], set(), set()
        while waiting:
            at, above = waiting.pop()
            if at in seen_folders:
                raise BadFile('a RomFS folder comes up twice')
            seen_folders.add(at)
            _, beside, child, file, _, length = words(folders, at, 6)
            here = above + name(folders, at + 24, length) + '/' if at else ''
            if beside != NONE and at:
                waiting.append((beside, above))
            if child != NONE:
                waiting.append((child, here))
            while file != NONE:
                if file in seen_files:
                    raise BadFile('a RomFS file comes up twice')
                seen_files.add(file)
                _, after, offset, offset_high, size, size_high, _, length = words(files, file, 8)
                offset += data + (offset_high << 32)
                size += size_high << 32
                if offset + size > self.length:
                    raise BadFile('a RomFS file lies outside the dump')
                self.files[here + name(files, file + 32, length)] = (offset, size)
                file = after


def read_pack(data):
    """[(hash, start, end)] in the file's order (0x1906C0)."""
    count = words(data, 0, 3)[2]
    table = words(data, 12, 3 * count)
    entries = [table[i:i + 3] for i in range(0, len(table), 3)]
    if any(start > end or end > len(data) for _, start, end in entries):
        raise BadFile('a pack entry lies outside its pack')
    return entries


def read_toc(data):
    """{hash: size} (0x13B154)."""
    count = words(data, 0, 1)[0]
    if (len(data) - 4) % 8 or (len(data) - 4) // 8 > count:
        raise BadFile('files.toc is damaged')
    return dict(struct.iter_unpack('<II', data[4:]))


def read_sets(data):
    """(whole, {key: [pack, ...]}) (0x13B9EC). A cut-off file is not whole and keeps the sets up to the cut."""
    if len(data) < 12:
        return False, {}
    at, ok, buffer = 12, True, bytearray(LONGEST_NAME + 1)

    def word():
        nonlocal at
        if at + 4 > len(data):
            return None
        at += 4
        return words(data, at - 4, 1)[0]

    def text():
        """The next name, or None for one over the longest. All names share a buffer, as in the original."""
        nonlocal at, ok
        length = word()
        ok = length is not None and length <= LONGEST_NAME and at + length <= len(data)
        if length is not None and length > LONGEST_NAME:
            return None
        if ok:
            buffer[:length] = data[at:at + length]
            at += length
        buffer[length or 0] = 0
        return bytes(buffer).split(b'\0')[0].decode('utf-8', 'replace')

    sets = {}
    for _ in range(words(data, 8, 1)[0]):
        key = text()
        if key is None:
            break
        packs = []
        for _ in range(word() or 0):
            if not ok:
                break
            pack = text()
            if pack is not None:
                packs.append(pack)
        sets[key] = packs
        if not ok:
            break
    return ok, sets


def packs_of(rom):
    return sorted(p for p in rom.files if p.endswith('.pkg'))


def summary(rom):
    toc = read_toc(rom.read(TOC))
    sizes, entries, empty, differ = {}, 0, 0, 0
    for path in packs_of(rom):
        table = read_pack(rom.read(path))
        entries += len(table)
        empty += not table
        for h, start, end in table:
            differ += sizes.setdefault(h, end - start) != end - start
    loose = {name_hash(p): size for p, (_, size) in rom.files.items()}
    print('%d files in the RomFS, %d of them packs (%d empty)' % (len(rom.files), len(packs_of(rom)), empty))
    print('%d pack entries, %d different files; %d entries disagree on a size' % (entries, len(sizes), differ))
    print('%d entries in files.toc: %d in packs, %d loose, %d for no file here' % (
        len(toc), len(toc.keys() & sizes.keys()), len(toc.keys() & loose.keys()),
        len(toc.keys() - sizes.keys() - loose.keys())))
    print('%d packed files and %d loose ones are missing from files.toc' % (
        len(sizes.keys() - toc.keys()), len(loose.keys() - toc.keys())))
    for path in (SETS, SETS_AUTO):
        sets = read_sets(rom.read(path))[1]
        named = {p for packs in sets.values() for p in packs}
        print('%s: %d sets, %d packs named, %d of them not here' % (
            path, len(sets), len(named), len(named - rom.files.keys())))


def find(rom, name):
    h = name_hash(name)
    size = read_toc(rom.read(TOC)).get(h)
    print('hash %08x' % h)
    print('files.toc: %s' % ('not listed, so the game cannot open it' if size is None else '%d bytes' % size))
    if name in rom.files:
        print('loose: %d bytes' % rom.files[name][1])
    for path in packs_of(rom):
        for entry, start, end in read_pack(rom.read(path)):
            if entry == h:
                print('%s: at 0x%x, %d bytes' % (path, start, end - start))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('dump')
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('summary')
    commands.add_parser('find').add_argument('name')
    commands.add_parser('pack').add_argument('name')
    one = commands.add_parser('set')
    one.add_argument('name')
    one.add_argument('--auto', action='store_true')
    args = parser.parse_args()
    dump = os.environ.get('MSR_DUMP') if args.dump == '-' else args.dump
    if not dump:
        parser.error('name the dump, or set MSR_DUMP')
    try:
        rom = RomFs(dump)
        if args.command == 'summary':
            summary(rom)
        elif args.command == 'find':
            find(rom, args.name)
        elif args.command == 'pack':
            data = rom.read(args.name)
            for h, start, end in read_pack(data):
                print('%08x 0x%08x %9d %r' % (h, start, end - start, data[start:min(end, start + 4)]))
        else:
            sets = read_sets(rom.read(SETS_AUTO if args.auto else SETS))[1]
            if args.name not in sets:
                raise BadFile('no such set')
            for pack in sets[args.name]:
                print(pack + ('' if pack in rom.files else '  (not in this dump)'))
    except (BadFile, OSError) as error:
        sys.exit('packs.py: %s' % error)


if __name__ == '__main__':
    main()
