# Arithmetic: what to write so the numbers come out as on the 3DS

The game's floats are single precision on the ARM11's VFP. A PC computes most of it the same way once its thread is in the
right mode; `src/crt/arm_float.h` has the rest. Every line below is tested against the original's own instruction
(`tests/crt/test_arm_float.py`), special values, NaN and denormals included, as ARM64 and as x86-64. The x86-64 half runs
on a real PC under Linux or through Rosetta on a Mac (docs/testing.md, "Both processors"). Windows has a test of its own: "On every computer", below.

## The mode

The game's threads run with FPSCR 0x03000000: denormals count as zero going in and coming out, every NaN made is
0x7FC00000, rounding is to nearest, nothing traps. It is set at 0x00142210, by the only ARM instruction in the text that
writes FPSCR.

**Every thread that runs the game's code calls `set_game_float_mode()` first.** Whether a new thread inherits the mode
depends on the system, so set it in each. A thread that runs only our own code (SDL's audio callback) doesn't need it.

## What to use

| The original | Write |
|---|---|
| `vcvt.s32.f32` | `to_s32(x)`: toward zero, the nearest limit when out of range, 0 for a NaN |
| `vcvt.u32.f32` | `to_u32(x)`: the same, 0 for negatives |
| either, then `sxth`, `uxth`, `strb` ... | the 32-bit one, then the integer cast: `static_cast<int16_t>(to_s32(x))` |
| `vcvt.f64.f32`, `vcvt.f32.f64` | `to_f64(x)`, `to_f32(x)` |
| `vcvt.f32.s32`, `vcvt.f32.u32` | `static_cast<float>(i)`, with the right sign |
| `vadd`, `vsub`, `vmul`, `vdiv`, `vsqrt` | `+ - * /`, `std::sqrt` |
| `vmla d, n, m` | `d + n * m`: two roundings, which `-ffp-contract=off` keeps |
| `vmls`, `vnmls`, `vnmul` | `d - n * m`, `n * m - d`, `-(n * m)` |
| `cmp` on a float's bits (`vmov r0, s0`) | the same compare on `std::bit_cast<int32_t>(x)`, or `uint32_t` when it is unsigned |
| `bics rX, rX, #0x80000000`, a zero of either sign | `(std::bit_cast<uint32_t>(x) & 0x7FFFFFFF) == 0`, not `x == 0`: a denormal differs |

Never a plain cast from a float to an integer: C++ leaves out-of-range values and NaN undefined, and an x86-64 gives
0x80000000 for all of them. The build stops on an implicit one.

**A division by a constant** may be a `vmul` by the reciprocal in the original. The two differ in the last place, so write
what the instructions do.

## Sines, angles and powers

`sinf cosf tanf asinf acosf atanf atan2f expf logf log10f powf sinhf coshf tanhf` round their last digit in their own way in
every C library, so a PC's give other numbers. **Call `f32_sin` and its like, `src/crt/float_math.h`,** which has all 14
with their addresses. They give the original's bits for every input tried: the special values, denormals and NaNs, both
sides of every limit their code compares with, and a million draws each (`tests/crt/test_float_math.py`; ten million, once,
by hand).

- **Checked as ARM64 and as x86-64**, the same million draws on both, the second through Rosetta. A new NaN has the other sign there, which an ARM64 machine never shows: hence each `canonical()` in the file.
- **The PC's don't compile in the game's code.** The build puts `src/crt/no_pc_math.h` before every file of it, and a call
  to one of them, or to another inexact one such as `hypotf` or `log2f`, stops with the name to call instead.
- `floorf`, `ceilf`, `fmodf`, `sqrtf`, `fabsf`, `frexpf`, `ldexpf` and `modf` are exact, so the PC's are right. But for a denormal, which `fmodf` and `frexpf` take in another way on each system ("On every computer").
- The original's work in the caller's float mode and set `errno`. Ours need the game's float mode and set nothing: the only
  code found that reads `errno` outside the C library is Lua's message for a file it can't open (0x1A34A8).
- `powf` of a denormal answers as if it were 2^-154, not zero: a leftover of its scaling, which the game's mode defeats.

**Where they come from.** By their constants the game's belong to ARM's own math library, which came with its compiler.
ARM published six of them, `sinf cosf tanf expf logf powf`, in
[optimized-routines](https://github.com/ARM-software/optimized-routines), MIT since commit 11253b0; most of their
constants are the game's, but not all. Ours are written from the game's instructions, all 14.

**Their tables** are worked out by `tools/math_tables.py` from what they hold (powers of 2, logarithms, 2/pi), and a test
compares each with `code.bin`'s.

## On every computer

`tests/crt/arithmetic_probe.cpp` works out a million made-up cases of each of 55 kinds of sum, without the game: the 14 functions above, what the processor does, conversions, compares, denormals, integers that wrap, `rand`, and
numbers written and read as text. It gives a digest for each, and `tests/crt/arithmetic.txt` has the Mac's.

```sh
arithmetic_probe tests/crt/arithmetic.txt      # says which kinds are other here; the exit code is 1 then
arithmetic_probe --all pow > pow.txt           # every case of one: a diff with the Mac's names the first number that is other
```

**All 55 are the same** (2027-01-01) on a Mac (ARM64, Apple clang), on Windows 11 (x86-64, clang-cl 23.1.4) and under Linux (x86-64, GCC 13.3, WSL). What it found first, and what is left out of it:

- **The square root of a negative denormal** was a NaN on Windows and is -0 on the 3DS: the compiler asked Windows' C library about every number below zero. `-fno-math-errno` in `shared/game_flags.txt` keeps it to the processor's own instruction.
- **`fmodf` and `frexpf` of a denormal**, and `fmodf` by a number below 2^-100, are left out. Each system's answer is its own: `fmodf(x, 2^-127)` is 0 on the Mac, a NaN on Windows and a denormal under Linux. No arithmetic in the game's mode makes a
  denormal, so one could only come out of a file. Whether any file or script of the game has one there, and what the 3DS would answer: not checked.
- **`printf`'s `%g`** is left out: macOS leaves a zero at the end of some numbers that the C standard drops (8388605 as 8.38860e+06). The game writes it in its log alone, and the scripts' numbers go another way (`src/game/lua/lua_config.h`).
- **The product between** ("One difference we accept", below) is left out.

## Compares

After `vcmpe` or `vcmp`, the condition decides what a NaN on either side does, and the compiler used both kinds:

| Condition | Write | With a NaN |
|---|---|---|
| `eq`, `gt`, `ge`, `mi`, `lo`, `ls` | `==`, `>`, `>=`, `<`, `<`, `<=` | false |
| `ne` | `!=` | true |
| `lt`, `le`, `hi`, `hs` (`pl`) | `lt_or_nan`, `le_or_nan`, `gt_or_nan`, `ge_or_nan` | true |

Mind the direction of a branch: `blt` over a block means the block runs when `a >= b`, and not for a NaN.

## NaN

A NaN made on the 3DS is always 0x7FC00000. An x86-64 keeps the payload of the one that went in, and makes 0xFFC00000 of
its own. Compares, conversions and further arithmetic can't tell them apart, so most code needs nothing. **Where the bits
can be seen, pass the result of the arithmetic through `canonical()`**: a bit compare, a value written to a save, a
function whose result or object a test compares.

- Only the result of arithmetic. A float that is loaded, moved, negated (`vneg`) or made positive (`vabs`) keeps its bits
  on the 3DS too.
- `vnmul` negates after the product: `-canonical(n * m)`.
- `canonical` tests the bits. Don't write `x != x ? nan : x` in its place: clang 21 removes that after a square root,
  because it holds all NaNs to be equal.

## Integers

Adding, subtracting and multiplying wrap on both (`-fwrapv`). `src/crt/arm_int.h` has what doesn't come out the same by
itself (`tests/crt/test_arm_int.py`):

| The original | Write |
|---|---|
| `lsl`, `lsr`, `asr` by a register, alone or in another instruction | `lsl(x, by)`, `lsr(x, by)`, `asr(x, by)`: only the low byte of `by` counts, and 32 or more shifts everything out. A PC takes `by` modulo 32. A plain `<<` or `>>` is enough where `by` is known to be below 32 |
| a call to 0x00303A78 (signed) or 0x002FFD80 (unsigned) | `divide(a, b)`, whose quotient and remainder are what comes back in r0 and r1. By 0: the quotient is 0 and the remainder `a`. An x86-64 stops the program there. A plain `/` or `%` is enough where the divisor is known not to be 0, or -1 for a signed one |

## One difference we accept

The 3DS and ARM64 flush a result to zero when it is too small before rounding; an x86-64 decides after. So a product that
falls short of the smallest normal float by less than half its last place is 0 on the 3DS and that smallest float on an
x86-64. Only a product can land there; the double to float conversion could too, and `to_f32` handles it. Rosetta does
as an x86-64 here (0x00800001 times 0x3F7FFFFE is 0x00800000), so a test that draws such a product fails its x86-64 half:
leave that input out, and say why beside it.
