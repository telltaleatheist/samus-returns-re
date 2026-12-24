#!/usr/bin/env python3
"""Read the game's class registrations out of code.bin and write them as tables.

    MSR_CODE_BIN=path/to/code.bin python3 tools/reflection.py
    python3 tools/reflection.py path/to/code.bin --out analysis-output/reflection
    python3 tools/reflection.py path/to/code.bin --show CCameraComponent

Writes classes.tsv, fields.tsv, functions.tsv and problems.tsv. They are derived from the game, so they belong in
the git-ignored analysis-output/ and are never committed. docs/reflection.md explains the columns, the records they
come from and the evidence for each address used here.

Needs Python 3.9+ and unicorn 2 (pip install unicorn). The original code runs only in this tool's emulator, to read
what it registers. Exit status: 0 with nothing unread, 1 when problems.tsv has rows, 2 when the tool can't run.
"""
import argparse
import bisect
import collections
import contextlib
import csv
import hashlib
import os
import struct
import sys

CODE_SHA1 = '5ec9eb9b2c37b8a0ddfe89d80d0894a5bfdaa890'

# The image (US v0).
BASE = 0x100000
TEXT_END = 0x6C4848
RAM_END = 0x800000
INIT_TABLE, INIT_TABLE_END = 0x6FDF18, 0x6FF1E8  # self-relative words, one static initializer per source file

# The game's functions this tool hooks. docs/reflection.md says what each does.
CLASS_REGISTRAR = 0x5497AC
FUNCTION_ADD, FUNCTION_FILL = 0x548D90, 0x59F270
FIELD_NEW = 0x5490A8  # every field registrar calls it
STRING_ID_NEW, STRING_ID_FREE = 0x1B2D94, 0x1B3180
STRING_ID_POOL = 0x7049EC
STRING_HELPERS = {STRING_ID_NEW, STRING_ID_FREE, 0x1D0DD4, 0x1912A8, 0x1D0180, 0x1B28E8, 0x16E660}
TUNABLE_LIST = 0x76F244
STRING_NEW = 0x1912A8
ALLOC, DEFAULT_ALLOCATOR, ALLOCATOR_GLOBAL = 0x19E928, 0x18F964, 0x704A34
AT_EXIT, LOCK, POOL_INIT = 0x107CB0, 0x18BAAC, 0x597598
APPLY_DEFAULTS = 0x1337E8

# Field registrars: address -> (kind, type letter, where the default is). The kinds and letters are the bytes each
# one stores at +0x00 and +0x0C of the field record.
MEMBER, PROPERTY, PROPERTY_REF, READ_ONLY, STRING_ID = 1, 2, 3, 4, 5
KIND_NAMES = {MEMBER: 'member', PROPERTY: 'property', PROPERTY_REF: 'property-ref', READ_ONLY: 'read-only',
              STRING_ID: 'string-id'}
REGISTRARS = {
    0x549120: (READ_ONLY, 'v', None),
    0x54914C: (READ_ONLY, 's', None),
    0x549178: (READ_ONLY, 'b', None),
    0x5491A4: (READ_ONLY, 'f', None),
    0x5491D0: (READ_ONLY, 'i', None),
    0x5491FC: (PROPERTY_REF, 'v', 's0-s2'),
    0x549240: (PROPERTY, 'v', 's0-s2'),
    0x549284: (PROPERTY, 's', 'sp+4'),
    0x5492C0: (PROPERTY, 'b', 'sp+4'),
    0x5492FC: (PROPERTY, 'f', 's0'),
    0x549338: (PROPERTY, 'i', 'sp+4'),
    0x549374: (MEMBER, 'v', 's0-s2'),
    0x5493B0: (MEMBER, 's', 'sp+0'),
    0x5493E4: (MEMBER, 'b', 'sp+0'),
    0x549410: (MEMBER, 'f', 's0'),
    0x549444: (MEMBER, 'i', 'sp+0'),
    0x549478: (STRING_ID, 's', 'sp+0'),
}
TYPE_NAMES = {'v': 'float[3]', 's': 'string', 'b': 'bool', 'f': 'float', 'i': 'int'}

# The emulator's own memory, clear of the image.
HEAP, HEAP_SIZE = 0x08000000, 0x04000000
STACK_TOP, STACK_SIZE = 0x0E200000, 0x200000
TLS = STACK_TOP - STACK_SIZE + 0x100
STOP = 0x0F000000
ALLOCATOR = STOP + 0x400
ALLOCATOR_CALL = STOP + 0x800
ALLOCATOR_FREE = STOP + 0x804
STEP_LIMIT = 5000000


class Image:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        sha1 = hashlib.sha1(self.data).hexdigest()
        if sha1 != CODE_SHA1:
            raise SystemExit('reflection: %s has SHA-1 %s, expected %s (US v0, decompressed)' % (path, sha1, CODE_SHA1))
        self.end = BASE + len(self.data)
        self.words = struct.unpack('<%dI' % (len(self.data) // 4), self.data[:len(self.data) // 4 * 4])

    def word(self, address):
        return self.words[(address - BASE) >> 2]

    def is_code(self, address):
        return BASE <= address < TEXT_END and address & 3 == 0

    def branches(self):
        """Every ARM B or BL in the text as (site, target, is_call). Data that looks like a branch is included."""
        for i in range((TEXT_END - BASE) >> 2):
            w = self.words[i]
            if (w >> 25) & 7 == 5 and w >> 28 != 15:
                yield BASE + 4 * i, branch_target(BASE + 4 * i, w), bool(w >> 24 & 1)


def branch_target(address, word):
    offset = word & 0xFFFFFF
    return (address + 8 + 4 * (offset - ((offset & 0x800000) << 1))) & 0xFFFFFFFF


def f32(bits):
    return struct.unpack('<f', struct.pack('<I', bits))[0]


def f32_text(bits):
    """The shortest decimal that reads back as the same 32-bit float."""
    value = f32(bits)
    for digits in range(1, 10):
        text = '%.*g' % (digits, value)
        if struct.pack('<f', float(text)) == struct.pack('<I', bits):
            text = repr(float(text))
            return text[:-2] if text.endswith('.0') else text
    return repr(value)


class Machine:
    """The image in an ARM11 emulator, with memory allocation and string ids replaced by simple stand-ins."""

    def __init__(self, image):
        try:
            import unicorn
            import unicorn.arm_const as arm
        except ImportError:
            raise SystemExit('reflection: needs unicorn 2 (pip install unicorn)')
        self.image, self.arm, self.uc_module = image, arm, unicorn
        self.R = [arm.UC_ARM_REG_R0, arm.UC_ARM_REG_R1, arm.UC_ARM_REG_R2, arm.UC_ARM_REG_R3]
        uc = self.uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        uc.ctl_set_cpu_model(arm.UC_CPU_ARM_1176)
        uc.mem_map(BASE, RAM_END - BASE)
        uc.mem_write(BASE, image.data)
        uc.mem_map(HEAP, HEAP_SIZE)
        uc.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE)
        uc.mem_map(STOP, 0x1000)
        uc.reg_write(arm.UC_ARM_REG_C1_C0_2, 0xF << 20)
        uc.reg_write(arm.UC_ARM_REG_FPEXC, 1 << 30)
        uc.reg_write(arm.UC_ARM_REG_FPSCR, 0x03000000)  # flush to zero, default NaN
        uc.reg_write(arm.UC_ARM_REG_C13_C0_3, TLS)
        self.next_free = HEAP
        self.string_ids = {}
        self.allocations = []  # (size, address) of every request since the caller last cleared it
        self.fault = None
        # An allocator object with the two virtual functions the game uses here; a call to another one faults.
        self.put(ALLOCATOR, ALLOCATOR + 0x10)
        self.put(ALLOCATOR + 0x10 + 0x20, ALLOCATOR_CALL)
        self.put(ALLOCATOR + 0x10 + 0x24, ALLOCATOR_FREE)
        self.put(ALLOCATOR_GLOBAL + 4, ALLOCATOR)
        self.pool = self.allocate(0x40)
        self.put(STRING_ID_POOL, self.pool)
        self.hook(ALLOC, lambda: self._request(self.reg(0)))
        self.hook(ALLOCATOR_CALL, lambda: self._request(self.reg(1)))
        self.hook(DEFAULT_ALLOCATOR, lambda: self.leave(ALLOCATOR))
        self.hook(POOL_INIT, lambda: self.leave(self.reg(0) + 16))
        self.hook(STRING_ID_NEW, self._string_id_new)
        uc.hook_add(unicorn.UC_HOOK_INTR, lambda *_: uc.reg_write(self.R[0], 0))  # system calls report success
        for address in (STRING_ID_FREE, AT_EXIT, LOCK, ALLOCATOR_FREE):
            self.hook(address, lambda: self.leave(None))

    def _request(self, size):
        self.allocations.append((size, self.allocate(size)))
        self.leave(self.allocations[-1][1])

    def _string_id_new(self):
        """A string id is a pointer to a pool entry: the text at +0, a reference count at +0x14."""
        out, text = self.reg(0), self.reg(1)
        key = self.text(text) if text else ''
        if not key:
            entry = self.pool + 4
        elif key in self.string_ids:
            entry = self.string_ids[key]
        else:
            entry = self.string_ids[key] = self.allocate(0x20)
            self.put(entry, text)
        self.put(out, entry)
        self.leave(out)

    def reg(self, n):
        return self.uc.reg_read(self.R[n])

    def sp(self):
        return self.uc.reg_read(self.arm.UC_ARM_REG_SP)

    def lr(self):
        return self.uc.reg_read(self.arm.UC_ARM_REG_LR)

    def sreg(self, n):
        """The raw bits of s0, s1..."""
        d = self.uc.reg_read(self.arm.UC_ARM_REG_D0 + n // 2)
        return (d >> 32 if n & 1 else d) & 0xFFFFFFFF

    def get(self, address):
        return struct.unpack('<I', self.uc.mem_read(address, 4))[0]

    def put(self, address, value):
        self.uc.mem_write(address, struct.pack('<I', value & 0xFFFFFFFF))

    def text(self, address):
        """The C string at address, or None if there isn't a readable one."""
        try:
            raw = bytes(self.uc.mem_read(address, 0x400))
        except self.uc_module.UcError:
            try:
                raw = bytes(self.uc.mem_read(address, 0x1000 - (address & 0xFFF)))
            except self.uc_module.UcError:
                return None
        raw, end, _ = raw.partition(b'\0')
        if not end:
            return None
        try:
            return raw.decode('utf-8')
        except UnicodeDecodeError:
            return raw.decode('cp1252', 'replace')

    def allocate(self, size):
        address = self.next_free
        self.next_free = (address + size + 31) & ~15
        if self.next_free > HEAP + HEAP_SIZE:
            raise SystemExit('reflection: the emulated heap is full')
        return address

    def leave(self, value):
        """Return from the hooked function."""
        if value is not None:
            self.uc.reg_write(self.R[0], value & 0xFFFFFFFF)
        self.uc.reg_write(self.arm.UC_ARM_REG_PC, self.lr())

    def hook(self, begin, action, end=None):
        """Call action before the instruction at begin runs (or before each one up to end)."""
        return self.uc.hook_add(self.uc_module.UC_HOOK_CODE, lambda uc, address, size, data: action(),
                                begin=begin, end=begin if end is None else end)

    def run(self, address, args=(), floats=()):
        """Call a function. True if it returned; otherwise self.fault says why not."""
        uc, arm = self.uc, self.arm
        for i in range(4):
            uc.reg_write(self.R[i], args[i] if i < len(args) else 0)
        for i in range(0, len(floats), 2):
            high = floats[i + 1] if i + 1 < len(floats) else 0
            uc.reg_write(arm.UC_ARM_REG_D0 + i // 2, floats[i] | high << 32)
        uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 0x10000)
        uc.reg_write(arm.UC_ARM_REG_LR, STOP)
        self.fault = None
        try:
            uc.emu_start(address, STOP, count=STEP_LIMIT)
        except self.uc_module.UcError as error:
            self.fault = '%s at %08X' % (error, uc.reg_read(arm.UC_ARM_REG_PC))
            return False
        if uc.reg_read(arm.UC_ARM_REG_PC) != STOP:
            self.fault = 'still running after %d instructions, at %08X' % (STEP_LIMIT, uc.reg_read(arm.UC_ARM_REG_PC))
            return False
        return True

    @contextlib.contextmanager
    def null_reads_zero(self):
        """Back null pointers with zeros for a while: constructors use game objects that exist only after boot."""
        self.uc.mem_map(0, 0x10000)
        hook = self.hook(0, lambda: self.leave(0), 0xFFFF)  # a virtual call on such an object returns 0
        try:
            yield
        finally:
            self.uc.hook_del(hook)
            self.uc.mem_unmap(0, 0x10000)

    def save(self):
        return self.next_free, bytes(self.uc.mem_read(0x700000, RAM_END - 0x700000)), \
            bytes(self.uc.mem_read(HEAP, self.next_free - HEAP)), dict(self.string_ids)

    def restore(self, state):
        used = self.next_free
        self.next_free, data, heap, self.string_ids = state[0], state[1], state[2], dict(state[3])
        self.uc.mem_write(0x700000, data)
        self.uc.mem_write(HEAP, heap)
        if used > self.next_free:
            self.uc.mem_write(self.next_free, b'\0' * (used - self.next_free))


class Reader:
    def __init__(self, image, log=lambda text: None):
        self.image, self.log = image, log
        self.machine = Machine(image)
        self.classes, self.fields, self.functions, self.problems = [], [], [], []

    def problem(self, where, what, address=0):
        self.problems.append({'where': where, 'address': '%08X' % address if address else '', 'problem': what})

    def read(self):
        self.log('scanning the text')
        self.calls = collections.defaultdict(list)
        self.call_targets = set()
        for site, target, is_call in self.image.branches():
            if target in REGISTRARS or target in (CLASS_REGISTRAR, FUNCTION_ADD, FUNCTION_FILL):
                self.calls[target].append(site)
            if is_call and self.image.is_code(target):
                self.call_targets.add(target)
        self.log('running the static initializers')
        self.read_classes()
        self.log('running %d field functions' % len(self.classes))
        self.read_fields()
        self.log('finding vtables')
        self.read_vtables()
        self.log('running the create functions')
        self.read_creates()
        self.log('running the property accessors')
        self.read_accessors()
        self.check()

    # Class records

    def read_classes(self):
        m, found, reached = self.machine, [], set()

        def registered():
            found.append((m.lr() - 4, m.reg(0), m.reg(1), m.reg(2), m.reg(3), m.get(m.sp())))

        hook = m.hook(CLASS_REGISTRAR, registered)
        for slot in range(INIT_TABLE, INIT_TABLE_END, 4):
            init = (slot + self.image.word(slot)) & 0xFFFFFFFF
            before = len(found)
            if not m.run(init):
                self.problem('initializer', 'did not finish: %s' % m.fault, init)
            for site, record, name, parent, create, fields in found[before:]:
                reached.add(site)
                self.classes.append({'name': m.text(name), 'record': record, 'parent_record': parent, 'create': create,
                                     'fields_fn': fields, 'init': init, 'file': (slot - INIT_TABLE) // 4})
        m.uc.hook_del(hook)
        for site in self.calls[CLASS_REGISTRAR]:
            if site not in reached:
                self.problem('class', 'a registration that no initializer reached', site)
        self.by_record = {c['record']: c for c in self.classes}
        for c in self.classes:
            parent = self.by_record.get(c['parent_record'])
            c['parent'] = parent['name'] if parent else ''
            if c['parent_record'] and not parent:
                self.problem(c['name'], 'its parent record %08X was never registered' % c['parent_record'], c['record'])
        self.after_init = m.save()

    # Fields, functions callable by name, tunables

    def read_fields(self):
        m, reached, current = self.machine, collections.Counter(), {}
        scratch = m.allocate(0x100)
        strings = []

        def field(address):
            kind, letter, where = REGISTRARS[address]
            site = m.lr() - 4
            if m.lr() == STOP:  # a tail call: the site is the branch, found by the static scan
                site = current['tail']
            reached[site] += 1
            stack = m.sp()
            if where == 's0-s2':
                default = [m.sreg(0), m.sreg(1), m.sreg(2)]
            elif where == 's0':
                default = [m.sreg(0)]
            else:
                default = [m.get(stack + int(where[3:]))] if where else None
            f = {'class': current['name'], 'name': m.text(m.reg(1)), 'kind': kind, 'type': letter,
                 'description': m.text(m.reg(2)), 'site': site, 'offset': None, 'getter': 0, 'setter': 0, 'note': ''}
            if kind in (MEMBER, STRING_ID):
                f['offset'] = m.reg(3)
            elif kind == READ_ONLY:
                f['getter'] = m.reg(3)
            else:
                f['setter'], f['getter'] = m.reg(3), m.get(stack)
            f['default'], f['default_bits'] = self.default_text(letter, default)
            self.fields.append(f)
            m.leave(scratch)

        def function():
            stack = m.sp()
            reached[m.lr() - 4] += 1
            # A pointer to member function: bit 0 of the second word marks a virtual one, given by vtable offset.
            target, virtual = m.reg(2), m.reg(3) & 1
            if m.reg(3) >> 1:
                self.problem(current['name'], 'a function pointer that adjusts the object by %d' % (m.reg(3) >> 1),
                             m.lr() - 4)
            self.functions.append({'class': current['name'], 'name': m.text(m.reg(1)), 'site': m.lr() - 4,
                                   'function': 0 if virtual else target, 'offset': target if virtual else None,
                                   'signature': m.text(m.get(stack + 4))})
            m.leave(None)

        def function_add():
            reached[m.lr() - 4] += 1
            m.leave(scratch)

        def unknown_registrar():
            self.problem(current['name'], 'a field registered through a function this tool does not know', m.lr() - 4)

        hooks = [m.hook(a, lambda a=a: field(a)) for a in REGISTRARS]
        hooks.append(m.hook(FIELD_NEW, unknown_registrar))
        hooks += [m.hook(FUNCTION_FILL, function), m.hook(FUNCTION_ADD, function_add),
                  m.hook(STRING_NEW, lambda: strings.append(m.text(m.reg(1))))]
        sites = {site: target for target, list_ in self.calls.items() for site in list_}
        ordered = sorted(sites)
        starts = sorted(c['fields_fn'] for c in self.classes)
        for c in self.classes:
            start = c['fields_fn']
            i = bisect.bisect_right(starts, start)
            stop = starts[i] if i < len(starts) else TEXT_END
            tails = [s for s in ordered[bisect.bisect_left(ordered, start):bisect.bisect_left(ordered, stop)]
                     if not self.image.word(s) >> 24 & 1]
            current.update(name=c['name'], tail=tails[0] if len(tails) == 1 else 0)
            m.put(TUNABLE_LIST, 0)
            strings.clear()
            if not m.run(start, [scratch]):
                self.problem(c['name'], 'its field function did not finish: %s' % m.fault, start)
            tunables = m.get(TUNABLE_LIST)
            count = m.get(tunables + 8) if tunables else 0
            c['instance'] = m.get(m.get(tunables)) if count == 1 else 0
            c['tunable_path'] = strings[-1] if count == 1 and strings else ''
            if count > 1:
                self.problem(c['name'], 'registers %d tunable instances, expected one' % count, start)
        for hook in hooks:
            m.uc.hook_del(hook)
        for site, target in sites.items():
            if target != CLASS_REGISTRAR and reached[site] != 1:
                self.problem('field', 'the call to %08X ran %d times, expected once' % (target, reached[site]), site)
        m.restore(self.after_init)

    def default_text(self, letter, bits):
        if bits is None:
            return '', ''
        if letter in 'fv':
            return ', '.join(f32_text(b) for b in bits), ' '.join('%08X' % b for b in bits)
        if letter == 'i':
            return str(bits[0] - ((bits[0] & 0x80000000) << 1)), '%08X' % bits[0]
        if letter == 'b':
            return {0: 'false', 1: 'true'}.get(bits[0] & 0xFF, str(bits[0] & 0xFF)), '%02X' % (bits[0] & 0xFF)
        text = self.machine.text(bits[0]) if bits[0] else None
        return 'null' if text is None else '"%s"' % text, '%08X' % bits[0]

    # Vtables: slot 2 of every reflected class returns the class's own record

    def record_getter(self, address):
        """The word a function returns, when it is just `ldr r0, [pc, #n]; bx lr`."""
        if self.image.is_code(address) and self.image.word(address + 4) == 0xE12FFF1E:
            w = self.image.word(address)
            if w & 0xFFFFF000 == 0xE59F0000:
                return self.image.word(address + 8 + (w & 0xFFF))
        return None

    def read_vtables(self):
        image, self.vtables = self.image, collections.defaultdict(list)
        getters = {a: r for a in range(BASE, TEXT_END, 4) for r in (self.record_getter(a),) if r in self.by_record}
        for i in range((0x6C5000 - BASE) >> 2, len(image.words) - 1):
            if image.words[i] in getters and self.is_vtable(BASE + 4 * (i - 2)):
                self.vtables[getters[image.words[i]]].append(BASE + 4 * (i - 2))

    # Create functions

    def body(self, entry):
        """Addresses of a function's own instructions, following its branches."""
        after = [c for c in (self.next_start(entry),) if c]
        limit = after[0] if after else TEXT_END
        seen, todo = set(), [entry]
        while todo:
            a = todo.pop()
            while entry <= a < limit and a not in seen:
                seen.add(a)
                w = self.image.word(a)
                always = w >> 28 == 14
                if (w >> 25) & 7 == 5 and not w >> 24 & 1:
                    todo.append(branch_target(a, w))
                    if always:
                        break
                elif always and ((w & 0x0FFFFFF0) == 0x012FFF10 or (w & 0x0E108000) == 0x08108000
                                 or (w & 0x0C10F000) == 0x0410F000):
                    break
                a += 4
        return seen

    def next_start(self, entry):
        i = bisect.bisect_right(self.starts, entry)
        return self.starts[i] if i < len(self.starts) else 0

    def read_creates(self):
        m, uc = self.machine, self.machine.uc
        self.starts = sorted(self.call_targets | {c['create'] for c in self.classes} |
                             {c['fields_fn'] for c in self.classes})
        for c in self.classes:
            c.update(size=0, vtable=0, create_kind='', constructor=0, base_constructor=0, work='', defaults_fn=0)
            candidates = self.vtables.get(c['record'], [])
            if c['create']:
                self.read_create(c)
            if c.get('instance'):
                final = m.get(c['instance'])
            else:
                final = c.pop('final', 0)
            if final and final in candidates:
                c['vtable'] = final
            elif final:
                self.problem(c['name'], 'the object ends with vtable %08X, but the vtables whose slot 2 returns this '
                             'class are: %s' % (final, ' '.join('%08X' % v for v in candidates) or 'none'), final)
            elif len(candidates) == 1:
                c['vtable'] = candidates[0]
            elif candidates:
                self.problem(c['name'], 'no object to choose between vtables %s' %
                             ' '.join('%08X' % v for v in candidates), c['record'])
            if c['vtable']:
                c['defaults_fn'] = self.image.word(c['vtable'] + 12)

    def is_call_to(self, address, target):
        w = self.image.word(address)
        return (w >> 25) & 7 == 5 and w >> 28 != 15 and branch_target(address, w) == target

    def is_vtable(self, word):
        if not 0x6C5000 <= word < 0x700000 or word & 3:
            return False
        slots = [self.image.word(word + 4 * i) for i in range(4)]
        return any(slots) and all(s == 0 or self.image.is_code(s) for s in slots)  # a dropped destructor leaves 0

    def condition(self, code):
        """Whether an ARM condition code holds now."""
        flags = self.machine.uc.reg_read(self.machine.arm.UC_ARM_REG_CPSR)
        n, z, c, v = (flags >> 31 & 1, flags >> 30 & 1, flags >> 29 & 1, flags >> 28 & 1)
        result = [z, c, n, v, c and not z, n == v, not z and n == v, True][code >> 1]
        return bool(result) != bool(code & 1 and code != 15)

    def read_create(self, c):
        """Run a create function and note what its own instructions do to the object, apart from what they call."""
        m, uc, entry = self.machine, self.machine.uc, c['create']
        body = self.body(entry)
        if not any(self.is_call_to(a, ALLOC) for a in body):
            c['create_kind'] = 'returns null'
            if not m.run(entry) or m.reg(0):
                self.problem(c['name'], 'the create function neither allocates nor returns null', entry)
            return
        m.restore(self.after_init)
        m.allocations.clear()
        registers = [getattr(m.arm, 'UC_ARM_REG_R%d' % i) for i in range(13)]
        own = [True]  # whether the create function's own instructions are running, not a callee's
        calls, stores, vtable_stores = [], [], []
        constructors = {}  # index into calls: the vtable that call left at +0

        def step(uc_, pc, size, data):
            if pc not in body:
                return
            own[0] = True
            w = self.image.word(pc)
            if not self.condition(w >> 28):
                return
            if (w >> 25) & 7 == 5 and (w >> 24 & 1 or branch_target(pc, w) not in body):
                target = branch_target(pc, w)
            elif w & 0x0FFFFFF0 == 0x012FFF30:
                target = uc.reg_read(registers[w & 15])
            else:
                return
            own[0] = False
            if m.allocations:
                calls.append((target, m.reg(0) - m.allocations[0][1]))

        def written(uc_, access, address, size, value, data):
            if not m.allocations:
                return
            length, start = m.allocations[0]
            for i in range(0, size, 4):
                word, offset = value >> 8 * i & 0xFFFFFFFF, address + i - start
                if 0 <= offset < length:
                    if size >= 4 and self.is_vtable(word):
                        vtable_stores.append((offset, word, own[0]))
                        if offset == 0 and not own[0] and calls:
                            constructors[len(calls) - 1] = word
                    elif own[0]:
                        stores.append(offset)

        hooks = [uc.hook_add(m.uc_module.UC_HOOK_CODE, step, begin=min(body), end=max(body)),
                 uc.hook_add(m.uc_module.UC_HOOK_MEM_WRITE, written, begin=HEAP, end=HEAP + HEAP_SIZE - 1)]
        with m.null_reads_zero():
            finished = m.run(entry)
        for hook in hooks:
            uc.hook_del(hook)
        if not finished:
            self.problem(c['name'], 'the create function did not finish: %s' % m.fault, entry)
        if not m.allocations:
            self.problem(c['name'], 'the create function never allocated', entry)
            return
        c['size'], start = m.allocations[0]
        c['final'] = m.get(start) if finished else 0
        length = c['size']
        # The last call is the virtual one that writes the registered defaults over the constructor's values.
        slot3 = self.image.word(c['final'] + 12) if self.is_vtable(c['final']) else 0
        applies = bool(calls) and calls[-1] == (slot3, 0)
        if finished and not applies:
            self.problem(c['name'], 'the create function does not end by calling vtable slot 3', entry)
        building = [(i, t, offset) for i, (t, offset) in enumerate(calls[:-1] if applies else calls)]
        chain = [t for i, t, offset in building if i in constructors]
        on_object = [t for i, t, offset in building if offset == 0 and i not in constructors]
        on_members = [t for i, t, offset in building if 0 < offset < length]
        elsewhere = [t for i, t, offset in building if not 0 <= offset < length and i not in constructors]
        inlined = any(offset == 0 and own_ for offset, word, own_ in vtable_stores)
        c['constructor'] = entry if inlined else chain[-1] if chain else 0
        c['base_constructor'] = chain[-1] if inlined and chain else 0
        more = bool(stores or on_object or on_members or elsewhere
                    or any(own_ and offset for offset, word, own_ in vtable_stores))
        if inlined:
            c['create_kind'] = 'constructor inlined' if more else 'vtable only'
        else:
            c['create_kind'] = 'calls constructor, then more' if more else 'calls constructor'
        c['work'] = 'stores %d, object calls %d, member calls %d, other calls %d' % (
            len(set(stores)), len(on_object), len(on_members), len(elsewhere))
        if not finished:
            c['create_kind'] += ' (incomplete)'

    # Property accessors

    def probe(self, address, args, floats=(), fill=None):
        """Run an accessor on a blank object. Returns (finished, reads, writes) with offsets inside the object."""
        m, uc = self.machine, self.machine.uc
        uc.mem_write(self.object, b'\0' * self.object_size)
        for offset, raw in (fill or {}).items():
            uc.mem_write(self.object + offset, raw)
        reads, writes = [], []

        def access(uc_, kind, at, size, value, data):
            (writes if kind == m.uc_module.UC_MEM_WRITE else reads).append((at - self.object, size))

        hook = uc.hook_add(m.uc_module.UC_HOOK_MEM_READ | m.uc_module.UC_HOOK_MEM_WRITE, access, begin=self.object,
                           end=self.object + self.object_size - 1)
        finished = m.run(address, (self.object,) + tuple(args), floats)
        uc.hook_del(hook)
        return finished, reads, writes

    def plants(self, letter):
        """What to put behind a getter: (bytes, the value a plain getter returns for them, a note on how it's held)."""
        if letter == 'f':
            return [(struct.pack('<f', 2.5), 0x40200000, '')]
        if letter == 'b':
            return [(b'\1', 1, '')]
        if letter == 'i':
            return [(struct.pack('<I', 3), 3, ''), (struct.pack('<I', 100000), 100000, ''),
                    (struct.pack('<f', 100000.0), None, 'the float 100000')]
        if letter == 'v':
            vector = struct.pack('<3f', 1.5, 2.5, 3.5)
            return [(vector, vector, '')]
        return [(struct.pack('<I', self.entry), 'PROBE', 'held as a string id'),
                (struct.pack('<I', self.stored_text), 'PROBE', 'held as a string object')]

    def result(self, letter):
        """What a getter returned: raw float bits, an int, a byte, a text, or a vector's twelve bytes."""
        m = self.machine
        if letter == 'f':
            return m.sreg(0)
        if letter == 'b':
            return m.reg(0) & 0xFF
        if letter == 's':
            return m.text(m.reg(0)) if m.reg(0) else None
        if letter == 'v':  # by value; a getter that returns a pointer is told apart by its code
            return struct.pack('<3I', m.sreg(0), m.sreg(1), m.sreg(2))
        return m.reg(0)

    def read_accessors(self):
        m = self.machine
        m.restore(self.after_init)
        self.object_size = 0x8000
        self.object = m.allocate(self.object_size)
        self.stored_text = m.allocate(0x20)
        uc = m.uc
        uc.mem_write(self.stored_text, b'PROBE\0')
        self.entry = m.allocate(0x20)
        m.put(self.entry, self.stored_text)
        state = m.save()
        for f in self.fields:
            if f['getter']:
                m.restore(state)
                self.read_accessor(f)

    def read_accessor(self, f):
        """Find the offset behind a getter: the one place whose contents decide what it returns."""
        letter, getter = f['type'], f['getter']
        where = '%s.%s' % (f['class'], f['name'])
        finished, reads, writes = self.probe(getter, ())
        blank = self.result(letter) if finished else None
        notes = []
        w = self.image.word(getter)
        if letter == 'v' and w & 0xFFFFF000 == 0xE2800000 and self.image.word(getter + 4) == 0xE12FFF1E:
            f['offset'] = self.machine.reg(0) - self.object  # add r0, r0, #offset; bx lr
        else:
            for offset, size in dict.fromkeys(reads):
                for raw, expected, note in self.plants(letter):
                    finished, _, _ = self.probe(getter, (), fill={offset: raw if letter == 'v' else raw[:size]})
                    value = self.result(letter) if finished else None
                    if finished and value == expected != blank:
                        f['offset'] = offset
                        notes += [note] if note else []
                    elif finished and letter in 'fi' and value != blank:
                        f['offset'] = offset
                        notes.append('getter converts: %s is returned as %s' % (
                            note or self.default_text(letter, [expected])[0], self.default_text(letter, [value])[0]))
                    if f['offset'] is not None:
                        break
                if f['offset'] is not None:
                    break
        if f['setter']:
            self.read_setter(f, notes)
        if f['offset'] is None and 'values' not in f:
            if not reads:
                notes.append('getter reads nothing from the object')
            else:
                notes.append('offset unread; getter first reads +0x%X' % reads[0][0])
            self.problem(where, 'offset not read: %s' % notes[-1], getter)
        f['note'] = '; '.join(notes)

    def read_setter(self, f, notes):
        """Compare the setter with a plain store to the field, and read a named-value setter's names."""
        m, letter = self.machine, f['type']
        if letter == 's' and f['offset'] is None:
            self.read_names(f, notes)
            return
        value = {'f': 0x40200000, 'b': 1, 'i': 3}.get(letter)
        if letter == 'f':
            finished, _, writes = self.probe(f['setter'], (), (value,))
        elif letter == 's':
            empty = struct.pack('<I', m.pool + 4 if 'held as a string id' in notes else 0)
            finished, _, writes = self.probe(f['setter'], (self.stored_text,), fill={f['offset']: empty})
        elif letter == 'v':
            vector = m.allocate(16)
            m.uc.mem_write(vector, struct.pack('<3f', 1.5, 2.5, 3.5))
            finished, _, writes = self.probe(f['setter'], (vector,))
        else:
            finished, _, writes = self.probe(f['setter'], (value,))
        if not finished:
            notes.append('setter needs more than a blank object')
            return
        offsets = sorted({offset for offset, _ in writes})
        if f['offset'] is None:
            notes.append('setter writes %s' % (' '.join('+0x%X' % o for o in offsets) or 'nothing'))
            return
        if letter == 's':
            stored = m.get(self.object + f['offset'])
            same = stored and 'PROBE' in (m.text(stored), m.text(m.get(stored)))
        elif letter == 'v':
            same = bytes(m.uc.mem_read(self.object + f['offset'], 12)) == struct.pack('<3f', 1.5, 2.5, 3.5)
        elif letter == 'b':
            same = m.uc.mem_read(self.object + f['offset'], 1)[0] == 1
        else:
            same = m.get(self.object + f['offset']) == value
        words = {'v': 3, 's': 1 if 'held as a string id' in notes else 5}.get(letter, 1)
        plain = {f['offset'] + 4 * i for i in range(words)}
        if not same:
            notes.append('setter changes the value')
        extra = [o for o in offsets if o not in plain]
        if extra:
            notes.append('setter also writes %s' % ' '.join('+0x%X' % o for o in extra))
        if same and not self.is_plain_store(f['setter'], letter):
            notes.append('setter does more than store')

    def is_plain_store(self, address, letter):
        """Whether a setter stores its argument and nothing else: straight code, calling only the string helpers."""
        for a in range(address, address + 0x80, 4):
            w = self.image.word(a)
            if w == 0xE12FFF1E or w & 0xFFFF8000 == 0xE8BD8000:
                return True
            if w >> 28 != 14 and w != 0xE320F000 and w >> 28 != 15:
                return False
            if (w >> 25) & 7 == 5 and not (letter == 's' and branch_target(a, w) in STRING_HELPERS):
                return False
            if w & 0x0FFFFFD0 == 0x012FFF10:
                return False
        return False

    def read_names(self, f, notes):
        """A string property kept as a number: give the setter each name in its code and read back what it stores."""
        m, names = self.machine, []
        for start in (f['getter'], f['setter']):
            for a in range(start, start + 0x400, 4):
                w = self.image.word(a)
                if w & 0x0F7F0000 == 0x051F0000:
                    literal = a + 8 + (w & 0xFFF if w >> 23 & 1 else -(w & 0xFFF))
                    p = self.image.word(literal) if BASE <= literal < self.image.end - 4 else 0
                elif w & 0x0FEF0000 in (0x028F0000, 0x024F0000):
                    value, turn = w & 0xFF, (w >> 8 & 15) * 2
                    value = (value >> turn | value << (32 - turn)) & 0xFFFFFFFF if turn else value
                    p = a + 8 + (value if w & 0x00800000 else -value)
                else:
                    p = 0
                text = m.text(p) if BASE <= p < self.image.end else None
                if text and text.isprintable() and text not in names:
                    names.append(text)
                if (w & 0x0FFFFFFF == 0x012FFF1E or w & 0x0FFF8000 == 0x08BD8000) and w >> 28 == 14:
                    break
        default = m.text(int(f['default_bits'], 16)) if f['default_bits'] not in ('', '00000000') else None
        if default and default not in names:
            names.append(default)
        values, places = [], set()
        for name in names:
            raw = name.encode('utf-8') + b'\0'
            text = m.allocate(len(raw))
            m.uc.mem_write(text, raw)
            finished, _, writes = self.probe(f['setter'], (text,), fill={o: b'\xA5' * s for o, s in places})
            if not finished or not writes:
                continue
            offset, size = writes[-1]
            stored = bytes(m.uc.mem_read(self.object + offset, size))
            finished, _, _ = self.probe(f['getter'], (), fill={offset: stored})
            if finished and self.result('s') == name:
                places.add((offset, size))
                values.append((int.from_bytes(stored, 'little', signed=True), name))
        if values and len(places) == 1:
            (f['offset'], size), = places
            f['width'] = size
            f['values'] = ' '.join('%s:%d' % (name, value) for value, name in sorted(set(values)))
            notes.append('held as a %d-byte number' % size)
            known = [name for _, name in values]
            if default is not None and default not in known:
                finished, _, _ = self.probe(f['setter'], (int(f['default_bits'], 16),))
                stored = m.uc.mem_read(self.object + f['offset'], size)
                notes.append('its default "%s" is not one of the names%s' % (default, ' and is stored as %d' %
                             int.from_bytes(stored, 'little', signed=True) if finished else ''))
            unknown = [name for name in names if name not in known and name != default]
            if unknown:
                notes.append('text in the accessors that is not a value: %s' % ' '.join('"%s"' % n for n in unknown))
        else:
            notes.append('setter not read')

    # Whole-table checks

    def ancestors(self, c):
        while c:
            yield c
            c = self.by_record.get(c['parent_record'])

    def check(self):
        width = {'f': 4, 'i': 4, 'b': 1, 'v': 12, 's': 4}
        for f in self.fields:
            f.setdefault('width', width[f['type']])
        by_class = collections.defaultdict(list)
        for f in self.fields:
            by_class[f['class']].append(f)
        for c in self.classes:
            for f in by_class[c['name']]:
                if c['size'] and f['offset'] is not None and f['offset'] + f['width'] > c['size']:
                    self.problem('%s.%s' % (c['name'], f['name']), 'offset 0x%X is outside the %d-byte object' %
                                 (f['offset'], c['size']), f['site'])
            inherited = {f['name']: a['name'] for a in self.ancestors(c) if a is not c for f in by_class[a['name']]}
            names = collections.Counter(f['name'] for f in by_class[c['name']])
            for name, count in names.items():
                # The defaults are written own class first, then each ancestor, but a lookup by name finds the first.
                if count > 1 or name in inherited:
                    self.problem('%s.%s' % (c['name'], name), 'the name is registered again by %s' %
                                 inherited.get(name, 'the same class'), c['fields_fn'])


CLASS_COLUMNS = ['name', 'parent', 'record', 'size', 'vtable', 'create', 'create_kind', 'constructor',
                 'base_constructor', 'work', 'defaults_fn', 'fields_fn', 'own_fields', 'init', 'file', 'instance',
                 'tunable_path']
FIELD_COLUMNS = ['class', 'name', 'type', 'kind', 'offset', 'default', 'default_bits', 'values', 'getter', 'setter',
                 'description', 'note', 'site']
FUNCTION_COLUMNS = ['class', 'name', 'function', 'offset', 'signature', 'site']
ADDRESSES = {'record', 'vtable', 'create', 'constructor', 'base_constructor', 'defaults_fn', 'fields_fn', 'init',
             'instance', 'getter', 'setter', 'function', 'site'}


def cell(column, value):
    if column in ADDRESSES:
        return '%08X' % value if value else ''
    if column == 'offset':
        return '' if value is None else '0x%X' % value
    if column == 'type':
        return TYPE_NAMES[value]
    if column == 'kind':
        return KIND_NAMES[value]
    if column == 'size':
        return str(value) if value else ''
    return '' if value is None else str(value).replace('\t', ' ').replace('\n', ' ')


def write_table(path, columns, rows):
    with open(path, 'w', newline='', encoding='utf-8') as f:
        out = csv.writer(f, delimiter='\t', lineterminator='\n', quoting=csv.QUOTE_NONE, quotechar=None)
        out.writerow(columns)
        for row in rows:
            out.writerow([cell(c, row.get(c, '')) for c in columns])


def show(reader, name):
    c = next((c for c in reader.classes if c['name'] == name), None)
    if not c:
        raise SystemExit('reflection: no class is registered as %s' % name)
    for column in CLASS_COLUMNS:
        print('%-17s%s' % (column, cell(column, c.get(column, ''))))
    for a in reader.ancestors(c):
        rows = [f for f in reader.fields if f['class'] == a['name']]
        print('\n%s: %d fields' % (a['name'], len(rows)))
        for f in rows:
            print('  %-8s%-10s%-34s%-13s= %s%s' % (
                cell('offset', f['offset']) or '?', TYPE_NAMES[f['type']], f['name'], KIND_NAMES[f['kind']],
                f['default'] or '(none)', '  [%s]' % f['note'] if f['note'] else ''))
            for extra in (f.get('values'), f['description']):
                if extra:
                    print('          %s' % extra)


def main():
    parser = argparse.ArgumentParser(description="Write tables of the game's registered classes and fields.")
    parser.add_argument('code', nargs='?', default=os.environ.get('MSR_CODE_BIN'),
                        help='the decompressed code.bin (default: MSR_CODE_BIN)')
    parser.add_argument('--out', default=os.path.join('analysis-output', 'reflection'), metavar='DIR',
                        help='where the tables go (default: %(default)s)')
    parser.add_argument('--show', metavar='CLASS', help='print one class with its inherited fields; write nothing')
    args = parser.parse_args()
    if not args.code:
        parser.error('give the path to code.bin, or set MSR_CODE_BIN')
    try:
        image = Image(args.code)
    except OSError as error:
        raise SystemExit('reflection: %s' % error)
    reader = Reader(image, lambda text: print('reflection: ' + text, file=sys.stderr))
    reader.read()
    counts = collections.Counter(f['class'] for f in reader.fields)
    for c in reader.classes:
        c['own_fields'] = counts[c['name']]
    if args.show:
        show(reader, args.show)
        return 0
    os.makedirs(args.out, exist_ok=True)
    for name, columns, rows in (('classes', CLASS_COLUMNS, reader.classes), ('fields', FIELD_COLUMNS, reader.fields),
                                ('functions', FUNCTION_COLUMNS, reader.functions),
                                ('problems', ['where', 'address', 'problem'], reader.problems)):
        write_table(os.path.join(args.out, name + '.tsv'), columns, rows)
        print('%s.tsv: %d rows' % (name, len(rows)))
    return 1 if reader.problems else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except SystemExit as stop:
        if isinstance(stop.code, str):
            print(stop.code, file=sys.stderr)
            sys.exit(2)
        raise
