"""src/crt/arm_int.h against the original's own shifts and its C library's divides."""
from harness.differential import Case, differential
from harness.instructions import instructions

HEADER = '#include "crt/arm_int.h"\nusing namespace msr::crt;\n'
EDGES = [0, 1, 2, 3, 7, 10, 31, 32, 33, 255, 256, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFE, 0xFFFFFFFF]


def shifts(rng):
    for x in (*EDGES, *(rng.getrandbits(32) for _ in range(10))):
        for by in (*range(0, 40), 63, 64, 127, 128, 255, 256, 257, 288, 0x80000001, 0xFFFFFFFF):
            yield x, by


@instructions(0x0013B02C, "lsl r1, r2, r1", takes={"r2": "u32", "r1": "u32"}, gives={"r1": "u32"},
              glue=HEADER + 'extern "C" uint32_t ours(uint32_t x, uint32_t by) { return lsl(x, by); }')
def shift_left(rng):
    yield from shifts(rng)


@instructions(0x00137E24, "lsr r3, r2, r1", takes={"r2": "u32", "r1": "u32"}, gives={"r3": "u32"},
              glue=HEADER + 'extern "C" uint32_t ours(uint32_t x, uint32_t by) { return lsr(x, by); }')
def shift_right(rng):
    yield from shifts(rng)


@instructions(0x0021F940, "asr r1, r1, r2", takes={"r1": "u32", "r2": "u32"}, gives={"r1": "u32"},
              glue=HEADER + 'extern "C" uint32_t ours(uint32_t x, uint32_t by) { return uint32_t(asr(int32_t(x), by)); }')
def shift_right_signed(rng):
    yield from shifts(rng)


def pairs(rng):
    for a in EDGES:
        for b in EDGES:
            yield Case(a, b)
    for _ in range(2000):
        yield Case(rng.getrandbits(32), rng.getrandbits(rng.randrange(1, 33)) * rng.choice([1, -1]))


# The quotient comes back in r0 and the remainder in r1.
@differential(0x00303A78, takes=["u32", "u32"], returns="u64", glue=HEADER + """
extern "C" uint64_t ours(int32_t a, int32_t b) {
    const auto [quotient, remainder] = divide(a, b);
    return uint64_t(uint32_t(remainder)) << 32 | uint32_t(quotient);
}""")
def divide_signed_00303A78(rng):
    yield from pairs(rng)


@differential(0x002FFD80, takes=["u32", "u32"], returns="u64", glue=HEADER + """
extern "C" uint64_t ours(uint32_t a, uint32_t b) {
    const auto [quotient, remainder] = divide(a, b);
    return uint64_t(remainder) << 32 | quotient;
}""")
def divide_unsigned_002FFD80(rng):
    yield from pairs(rng)
