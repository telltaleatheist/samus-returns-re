#!/usr/bin/env python3
"""Writes src/crt/float_math_tables.h: the tables of the C library's float functions, worked out from what they hold.

    tools/math_tables.py                         writes the header
    tools/math_tables.py --check [code.bin]      whether the header is what this writes, and the same as the game's tables
                                                 (or MSR_CODE_BIN)

Most tables hold a number as two floats: a short one, whose last bits are zero so that a product with it is exact, and
what is left of the number.
"""
import os
from pathlib import Path
import struct
import sys
from decimal import Decimal, getcontext

getcontext().prec = 80
HEADER = Path(__file__).resolve().parent.parent / 'src/crt/float_math_tables.h'
LN2, LN10 = Decimal(2).ln(), Decimal(10).ln()


def value(bits):
    return struct.unpack('<f', struct.pack('<I', bits))[0]


def nearest(number):
    """The bits of the float nearest to a Decimal."""
    if not number:
        return 0
    bits, = struct.unpack('<I', struct.pack('<f', float(number)))
    return min((bits - 1, bits, bits + 1), key=lambda b: abs(Decimal(value(b)) - number))


def cut(number):
    """The float below a number, without its last 12 bits."""
    bits = nearest(number)
    if Decimal(value(bits)) > number:
        bits -= 1
    return bits & ~0xFFF


def step(number):
    """The nearest multiple of 1/256."""
    return nearest((number * 256).to_integral_value() / 256)


def rest(short, number):
    return nearest(number - Decimal(value(short)))


def pi():
    """By Machin's formula."""
    def arctan_of_one_over(n):
        term = total = Decimal(1) / n
        k = 1
        while abs(term) > Decimal(10) ** -(getcontext().prec + 5):
            term = -term / (n * n)
            k += 2
            total += term / k
        return total
    return 4 * (4 * arctan_of_one_over(5) - arctan_of_one_over(239))


def tables():
    """[(name, comment, address of its first word, words between two, bits)]"""
    powers = {n: [(LN2 * i / n).exp() for i in range(n)] for n in (4, 16)}
    logs = [(Decimal(8 + i) / 8).ln() for i in range(8)]
    logs10 = [n / LN10 for n in logs]
    logs2 = [16 * (Decimal(16 + i) / 16).ln() / LN2 for i in range(16)]
    out = []
    for n, name, short, whole, left in ((4, 'kExp', 0x6CB5B0, 0x6CB5D0, 0x6CB5C0), (16, 'kPowExp', 0x6CB6E0, 0x6CB760, 0x6CB720)):
        shorts = [cut(p) for p in powers[n]]
        out += [(name + 'Short', f'2^(i/{n}), cut to 12 bits', short, 1, shorts),
                (name + 'Rest', 'what that leaves', left, 1, [rest(s, p) for s, p in zip(shorts, powers[n])]),
                (name, f'2^(i/{n})', whole, 1, [nearest(p) for p in powers[n]])]
    for name, what, numbers, short, left in (('kLog', 'log(1 + i/8)', logs, 0x6CB620, 0x6CB640),
                                             ('kLog10', 'log10(1 + i/8)', logs10, 0x6CB5E0, 0x6CB600)):
        shorts = [cut(x) if x else 0 for x in numbers]
        out += [(name + 'Short', what + ', cut to 12 bits', short, 1, shorts),
                (name + 'Rest', 'what that leaves', left, 1, [rest(s, x) for s, x in zip(shorts, numbers)])]
    shorts = [step(x) for x in logs2]
    out += [('kPowLogShort', '16 log2(1 + i/16), to the nearest 1/256', 0x6CB660, 2, shorts),
            ('kPowLogRest', 'what that leaves', 0x6CB664, 2, [rest(s, x) for s, x in zip(shorts, logs2)])]
    fraction = int(2 / pi() * 2 ** 224)
    out.append(('kTwoOverPi', '2/pi in binary, after 32 zeros', 0x6CB9C8, 1, [0] + [fraction >> 32 * (6 - i) & 0xFFFFFFFF for i in range(7)]))
    return out


def literal(bits):
    if not bits:
        return '0.0f'
    digits, power = value(bits).hex().split('p')
    return digits.rstrip('0').rstrip('.') + 'p' + power.lstrip('+') + 'f'


def text():
    lines = ["// The tables of the C library's float functions. Written by tools/math_tables.py, which works them out from what each",
             "// comment says. Addresses are code.bin's, USA version 0.", '#pragma once', '#include <cstdint>', '',
             'namespace msr::crt {', '']
    for name, what, address, _, bits in tables():
        whole = name == 'kTwoOverPi'
        items = [f'0x{b:08X}' if whole else literal(b) for b in bits]
        lines += [f'// 0x{address:08X}: {what}', f'inline constexpr {"uint32_t" if whole else "float"} {name}[{len(bits)}] = {{']
        lines += ['    ' + ', '.join(items[i:i + 4]) + ',' for i in range(0, len(items), 4)]
        lines += ['};', '']
    return '\n'.join(lines + ['}  // namespace msr::crt', ''])


def main():
    if sys.argv[1:2] != ['--check']:
        HEADER.write_text(text())
        return 0
    if HEADER.read_text() != text():
        print('FAIL: src/crt/float_math_tables.h is not what this writes')
        return 1
    path = sys.argv[2] if len(sys.argv) > 2 else os.environ.get('MSR_CODE_BIN')
    if not path:
        sys.exit('name code.bin, or set MSR_CODE_BIN')
    code, wrong = Path(path).read_bytes(), 0
    for name, _, address, stride, bits in tables():
        game = struct.unpack_from(f'<{len(bits) * stride}I', code, address - 0x100000)[::stride]
        if list(game) != bits:
            wrong += 1
            print(f'FAIL: {name} is not the table at 0x{address:08X}')
    print(f'{len(tables())} tables, {wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
