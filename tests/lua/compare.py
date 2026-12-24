#!/usr/bin/env python3
"""Our Lua against the game's own (tools/lua_diff.py): the tests test_lua.py puts in the ledger.

    compare.py scripts            the scripts beside this file: the same bytecode, the same output
    compare.py suite              Lua's official 5.1 test suite the same way (MSR_LUA_TESTS: lua5.1-tests.tar.gz)
    compare.py shipped            every script in the player's dump (MSR_DUMP): it loads, and we can write it back whole

Reads MSR_CODE_BIN, and our program from MSR_PROGRAM.
"""
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tarfile
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / 'tools'))
import lua_diff  # noqa: E402
import packs  # noqa: E402

# The C library's functions, whose last digit may differ until they are ported: {first field of a line: {fields}}.
LAST_DIGIT = {name: {2} for name in 'sin cos tan asin acos atan exp log log10 sinh cosh tanh pow'.split()}
LAST_DIGIT['two'] = {3, 4}   # atan2 and pow
# Asserts of the suite's math.lua on what those functions give: both sides fail some of them, not all the same.
LAST_DIGIT_ASSERTS = rb'^ASSERT\tfalse\tmath\.lua:(9[3-7]|10[5-7]): '
SUITE = '49e4ca6561f82ea605908c5041ab5fad66ed9930fa0686675bd51b02767f18ad'
LEFT_OUT = {
    'all.lua': 'runs the others', 'main.lua': 'tests the lua program', 'files.lua': 'tests io, which the game lacks',
    'big.lua': 'too long for the emulator', 'nextvar.lua': 'never ends with float numbers, in stock either',
}
# On one line before each script of the suite: a failed assert prints and goes on, and what the game lacks is stood in for.
PRELUDE = '''
_soft = true
do
  local failed = 0
  function assert(v, ...)
    if not v then failed = failed + 1; if failed < 400 then print("ASSERT", pcall(error, "", 3)) end end
    return v, ...
  end
  os = { clock = function() return 0 end, time = function() return 1 end, date = function() return "d" end,
         getenv = function() end, setlocale = function() end, remove = function() end }
  io = { write = function(...) local t = { ... } for i = 1, #t do t[i] = tostring(t[i]) end print(table.concat(t)) end,
         read = function() end }
  io.stderr = io; io.stdout = io; io.output = function() return io end; io.input = io.output
  debug = { traceback = function(m) return m end, getinfo = function() return {} end }
  arg = {}
end
'''.replace('\n', ' ')


def number(text):
    try:
        return float(text)
    except ValueError:
        return None


def allowed(ours, game):
    """Whether two lines differ only as docs/lua.md says they may."""
    a, b = ours.decode('latin1').split('\t'), game.decode('latin1').split('\t')
    if len(a) != len(b):
        return False
    loose = LAST_DIGIT.get(a[0], ())
    for i, (x, y) in enumerate(zip(a, b)):
        if x == y:
            continue
        p, q = number(x), number(y)
        if i in loose and p is not None and q is not None and abs(p - q) <= 2e-6 * abs(q):
            continue
        # The original's printf stops at 17 digits and writes zeros after them.
        long = re.compile(r'\d{18,}(\.\d*)?')
        if long.search(y) and long.sub(lambda m: repr(float(m[0])), x) == long.sub(lambda m: repr(float(m[0])), y):
            continue
        return False
    return True


def compare(paths, probe, code):
    failed = 0
    for path in paths:
        bytecode, size = lua_diff.compare(probe, code, 'dump', str(path))
        lines, count = lua_diff.compare(probe, code, 'run', str(path), leave_out=LAST_DIGIT_ASSERTS)
        wrong = [d for d in lines if not allowed(*d[1:])]
        for i, ours, game in bytecode + wrong[:12]:
            print('FAIL: %s line %d\n    ours %.200s\n    game %.200s' % (path.name, i, ours.decode('latin1'), game.decode('latin1')))
        failed += bool(bytecode or wrong)
        print('%s: %d bytes of bytecode, %d lines, %d with the differences docs/lua.md allows'
              % (path.name, size, count, len(lines) - len(wrong)), flush=True)
    print('%d scripts, %d failed' % (len(paths), failed))
    return failed


def suite(probe, code):
    data = Path(os.environ['MSR_LUA_TESTS']).read_bytes()
    if hashlib.sha256(data).hexdigest() != SUITE:
        sys.exit('MSR_LUA_TESTS is not the lua5.1-tests.tar.gz of lua.org/tests')
    with tempfile.TemporaryDirectory() as folder:
        with tarfile.open(os.environ['MSR_LUA_TESTS']) as archive:
            for member in archive:
                name = os.path.basename(member.name)
                if name.endswith('.lua') and name not in LEFT_OUT:
                    text = archive.extractfile(member).read()
                    if text.startswith(b'#'):
                        text = b'--' + text
                    Path(folder, name).write_bytes(PRELUDE.encode() + text)
        return compare(sorted(Path(folder).iterdir()), probe, code)


def shipped(probe):
    """Every chunk of the dump, loose and in packs, through our loader and our writer."""
    rom = packs.RomFs(os.environ['MSR_DUMP'])
    found = {}
    for path in rom.files:
        data = rom.read(path)
        if data[:4] == b'\x1bLua':
            found.setdefault(data, path)
        elif path.endswith('.pkg'):
            for name, start, end in packs.read_pack(data):
                if data[start:start + 4] == b'\x1bLua':
                    found.setdefault(data[start:end], '%s, %08X' % (path, name))
    sent = b''.join(struct.pack('<I', len(chunk)) + chunk for chunk in found)
    done = subprocess.run([probe, 'again'], input=sent, capture_output=True)
    at = failed = 0
    for chunk, where in found.items():
        size, = struct.unpack_from('<I', done.stdout.ljust(at + 4, b'\0'), at)
        back = done.stdout[at + 4:at + 4 + size]
        at += 4 + size
        # Shipped chunks name no source. The loader calls it "=?", and the writer writes that.
        if chunk[12:16] == bytes(4):
            chunk = chunk[:12] + struct.pack('<I', 3) + b'=?\0' + chunk[16:]
        if back != chunk:
            failed += 1
            print('FAIL: %s: %s' % (where, 'loaded, but written back differently' if back else 'does not load'))
    print(done.stderr.decode('latin1')[:2000] + '%d different chunks loaded, %d failed' % (len(found) - failed, failed))
    return failed or done.returncode or not found


def main():
    probe, kind = os.environ['MSR_PROGRAM'], sys.argv[1]
    if kind == 'shipped':
        return bool(shipped(probe))
    code = Path(os.environ['MSR_CODE_BIN']).read_bytes()
    if kind == 'suite':
        return bool(suite(probe, code))
    return bool(compare(sorted(HERE.glob('*.lua')), probe, code))


if __name__ == '__main__':
    sys.exit(main())
