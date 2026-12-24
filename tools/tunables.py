#!/usr/bin/env python3
"""Sets the values the game ships with against the defaults in its code (docs/reflection.md, "Tunables").

    tunables.py DUMP CODE              writes analysis-output/reflection/tunables.tsv and prints the counts
    tunables.py DUMP CODE --show NAME  prints the tunables whose class or field name holds NAME; writes nothing

DUMP is your own decrypted dump (or MSR_DUMP), CODE its decompressed code.bin (or MSR_CODE_BIN); give - to use the
variable. Both are only read. The table is derived from the game, so it stays out of git.

Exit status: 0 when every value in the file is one the game takes, 1 when some are not, 2 when the tool can't run.
"""
import argparse
import os
import struct
import sys

import packs
import reflection

FILE = 'system/tunables/tunables.bmtun'
LONGEST_TEXT = 255   # 0x1D1054 stops after 256 bytes, the closing zero included
COLUMNS = ['path', 'field', 'type', 'default', 'shipped', 'result', 'offset', 'setter', 'instance', 'default_bits',
           'shipped_bits', 'description']
SAME, ROUNDED, CHANGED, LEFT = 'same', 'rounded', 'changed', 'not in the file'


def read_file(data):
    """[(path, field, type, words)] in the file's order, as 0x133C60 reads it."""
    at = 8   # the magic and the version are skipped unread

    def take(size):
        nonlocal at
        if at + size > len(data):
            raise packs.BadFile('the tunables file is cut short')
        at += size
        return data[at - size:at]

    def text():
        end = data.find(b'\0', at)
        if end < 0 or end - at > LONGEST_TEXT:
            raise packs.BadFile('a text in the tunables file has no end')
        return take(end - at + 1)[:-1].decode('utf-8', 'replace')

    def count():
        return struct.unpack('<i', take(4))[0]

    values = []
    for _ in range(count()):
        path = text()
        for _ in range(count()):
            field, letter = text(), take(1).decode('latin-1')
            if letter == 's':
                value = text()
            elif letter == 'b':
                value = list(take(1))
            elif letter in 'ifv':
                value = list(struct.unpack('<3I', take(12)) if letter == 'v' else struct.unpack('<I', take(4)))
            else:
                # The original reads no value here and goes on out of step.
                raise packs.BadFile('%s %s has the unknown type %r' % (path, field, letter))
            values.append((path, field, letter, value))
    if at != len(data):
        raise packs.BadFile('%d bytes are left after the last tunable' % (len(data) - at))
    return values


def shipped_file(rom):
    """The file's bytes: 0x133C60 opens it by name, from a pack first, then loose."""
    wanted = packs.name_hash(FILE)
    copies = {}
    for path in packs.packs_of(rom):
        data = rom.read(path)
        for h, start, end in packs.read_pack(data):
            if h == wanted:
                copies[data[start:end]] = path
    if not copies and FILE in rom.files:
        copies[rom.read(FILE)] = 'loose'
    if len(copies) != 1:
        raise packs.BadFile('%d different copies of %s' % (len(copies), FILE))
    return next(iter(copies.items()))


def short(bits):
    """A float written with six digits and read back, which is how the file's values look to have been made."""
    return struct.unpack('<I', struct.pack('<f', float('%g' % reflection.f32(bits))))[0]


def compare(reader, values):
    """One row for each registered field of a tunable, then one for each value of the file that no field takes."""
    rows, by_name = [], {}
    fields = {}
    for f in reader.fields:
        fields.setdefault(f['class'], []).append(f)
    for c in reader.classes:
        if not c['tunable_path']:
            continue
        for a in reader.ancestors(c):
            for f in fields.get(a['name'], []):
                name = f['name'].removeprefix('m_')
                row = {'path': c['tunable_path'], 'field': name, 'type': f['type'], 'default': f['default'],
                       'default_bits': f['default_bits'], 'result': LEFT, 'offset': f['offset'],
                       'setter': f['setter'], 'instance': c['instance'], 'description': f['description'],
                       'kind': f['kind']}
                rows.append(row)
                by_name.setdefault((c['tunable_path'], name), row)   # the first of two equal names is the one found
    paths = {row['path'] for row in rows}
    refused = []
    for path, field, letter, value in values:
        row = by_name.get((path, field))
        if letter == 's':
            text, bits = '"%s"' % value, ''
        else:
            text, bits = reader.default_text(letter, value)
        why = ('no such class' if path not in paths else 'no such field' if row is None else
               'wrong type' if row['type'] != letter else
               'read-only' if row['kind'] == reflection.READ_ONLY else '')
        if why:
            refused.append({'path': path, 'field': field, 'type': letter, 'shipped': text, 'shipped_bits': bits,
                            'offset': None, 'result': why})
            continue
        if text == row['default'] if letter == 's' else bits == row['default_bits']:
            result = SAME
        elif letter in 'fv' and [short(int(b, 16)) for b in row['default_bits'].split()] == value:
            result = ROUNDED
        else:
            result = CHANGED
        row.update(shipped=text, shipped_bits=bits, result=result)   # a later value wins
    return rows, refused


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('dump')
    parser.add_argument('code')
    parser.add_argument('--out', default=os.path.join('analysis-output', 'reflection'), metavar='DIR')
    parser.add_argument('--show', metavar='NAME')
    args = parser.parse_args()
    dump = os.environ.get('MSR_DUMP') if args.dump == '-' else args.dump
    code = os.environ.get('MSR_CODE_BIN') if args.code == '-' else args.code
    if not dump or not code:
        parser.error('name the dump and code.bin, or set MSR_DUMP and MSR_CODE_BIN')
    try:
        data, where = shipped_file(packs.RomFs(dump))
        values = read_file(data)
        reader = reflection.Reader(reflection.Image(code))
    except (OSError, packs.BadFile, struct.error) as error:
        raise SystemExit('tunables: %s' % error)
    reader.read()
    rows, refused = compare(reader, values)
    everything = rows + refused
    if args.show:
        wanted = args.show.lower()
        for row in everything:
            if wanted in (row['path'] + ' ' + row['field']).lower():
                print('%-9s %s  %s: %s -> %s' % (row['result'], row['path'], row['field'], row.get('default', '(none)'),
                                                 row.get('shipped', '(unset)')))
        return 0
    os.makedirs(args.out, exist_ok=True)
    reflection.write_table(os.path.join(args.out, 'tunables.tsv'), COLUMNS, everything)
    counts = {result: sum(row['result'] == result for row in rows) for result in (SAME, ROUNDED, CHANGED, LEFT)}
    print('%s (%s): %d values for %d classes' % (FILE, where, len(values), len({v[0] for v in values})))
    print('%d fields in %d tunable classes: %d the same, %d rounded, %d changed, %d not in the file' % (
        len(rows), len({row['path'] for row in rows}), counts[SAME], counts[ROUNDED], counts[CHANGED], counts[LEFT]))
    print('%d values the game does not take' % len(refused))
    return 1 if refused else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except SystemExit as stop:
        if isinstance(stop.code, str):
            print(stop.code, file=sys.stderr)
            sys.exit(2)
        raise
