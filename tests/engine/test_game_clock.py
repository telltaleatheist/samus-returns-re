"""The game's clock (src/game/engine/game_clock.cpp) and the frame counter, against the original's."""
from harness.additions import Addition
from harness.differential import Case, Global, Object, differential
from harness.floats import SPECIAL, bits, draw
from engine.system_clock import SECOND, SystemClock

CLOCK = {"sources": ["src/game/engine/game_clock.cpp"], "additions": [SystemClock()]}
HEADER = """
#include <new>
#include "game/engine/game_clock.h"
using namespace msr::game;
"""
EDGES = (0, 1, 2, 268, 269, 0x7FFFFFFF, 0xFFFFFFFF, 1 << 32, (1 << 32) + 1, 0x7FFFFFFFFFFFFFFF, 1 << 63, (1 << 64) - 1)


def some_tick(rng):
    """Mostly what a console has after minutes to months; sometimes any 64 bits."""
    return rng.choice((rng.randrange(SECOND * 3600), rng.randrange(SECOND * 3600 * 24 * 90), rng.getrandbits(64)))


def ticks_of(us):
    return us * SECOND // 1_000_000


# 16 callers and more through the clock: the step, the restart and every reader of the time.
@differential(0x0019E1E8, takes=[], returns="u64", glue=HEADER + 'extern "C" uint64_t ours() { return system_time_us(); }', **CLOCK)
def system_time_us_0019E1E8(rng):
    for tick in EDGES:
        yield Case(ticks=[tick])
    for _ in range(2000):
        yield Case(ticks=[some_tick(rng)])


@differential(0x00113818, takes=["pointer"], returns="void", glue=HEADER + 'extern "C" void ours(void* at) { new (at) GameClock(); }', **CLOCK)
def clock_constructor_00113818(rng):
    yield Case(Object("GameClock"), ticks=[0])


@differential(0x001137D4, takes=["pointer"], returns="void", glue=HEADER + 'extern "C" void ours(GameClock* clock) { clock->restart(); }', **CLOCK)
def clock_restart_001137D4(rng):
    for _ in range(50):
        yield Case(Object("GameClock"), ticks=[some_tick(rng)])


def step_case(rng, *, speed=1.0, elapsed_us=(33_000,), next_delta=-1.0, shortest_ms=0, fixed_step_time=0, total=None, start=None):
    """One step whose reads of the time come `elapsed_us` after the last step."""
    start = rng.randrange(SECOND * 3600) if start is None else start
    now = start * 1_000_000 // SECOND
    clock = Object("GameClock", m_now=now, m_total=draw(rng, "ordinary") if total is None else total, m_next_delta=next_delta,
                   m_shortest_ms=shortest_ms, m_fixed_step_time=fixed_step_time)
    return Case(clock, speed, uses=[Global("g_step_count", value=rng.choice((0, 0xFFFFFFFF, rng.getrandbits(32))))],
                ticks=[ticks_of(now + us) for us in elapsed_us])


# Two callers: the frame function (0x001099F4) and the loading screen's thread (0x0015679C), with the game's speed in s0.
@differential(0x0013C608, takes=["pointer", "f32"], returns="void", glue=HEADER + """
extern "C" void ours(GameClock* clock, float speed) { clock->step(speed, StepLength::kMeasured); }
""", **CLOCK)
def clock_step_0013C608(rng):
    for fixed in (0, 1):
        for us in (1_000, 1_001, 16_667, 33_000, 33_333, 33_334, 33_335, 50_000, 99_999, 100_000, 100_001, 100_002, 150_000, 5_000_000, 1 << 40):
            for speed in (1.0, 0.5, 0.3, 0.0, 2.0):
                yield step_case(rng, speed=speed, elapsed_us=[us], fixed_step_time=fixed)
    for speed in SPECIAL:                               # the speed is applied after the cap, also above 1
        yield step_case(rng, speed=speed, elapsed_us=[33_000])
        yield step_case(rng, speed=speed, elapsed_us=[200_000])
        yield step_case(rng, total=speed)
    for forced in (*SPECIAL, 0.0333, 0.5, 7.0):         # a forced length: as it is, once
        yield step_case(rng, speed=0.5, next_delta=forced)
        yield step_case(rng, speed=0.5, next_delta=forced, elapsed_us=[10, 500, 2_500])   # and a step that starts over
    for shortest in (0, 1, 2, 32, 33, 1 << 32, 1 << 63, (1 << 64) - 1):
        reads = [10, 999, 1_000, 1_999, 2_000, 2_999, 3_000, 32_999, 33_999, 34_000]
        if shortest < 100:
            yield step_case(rng, elapsed_us=reads, shortest_ms=shortest)
    yield step_case(rng, elapsed_us=[(1 << 32) * 1000 + 5, (1 << 32) * 1000 + 1_005], shortest_ms=1 << 32)
    yield step_case(rng, elapsed_us=[-5_000])           # a time before the last one is a very long time
    for _ in range(3000):
        reads = sorted(int(10 ** rng.uniform(0, 6)) for _ in range(rng.randrange(1, 6)))
        yield step_case(rng, speed=draw(rng), elapsed_us=reads, next_delta=rng.choice((-1.0, -1.0, draw(rng))),
                        shortest_ms=rng.choice((0, 0, rng.randrange(40))), fixed_step_time=rng.getrandbits(1), total=draw(rng))


# Our own way, 1/30 s whatever was measured. The original gives exactly that when "FixedStepTime" caps a step that took longer,
# so there the two must agree to the bit, the forced length and the game's speed included.
@differential(0x0013C608, takes=["pointer", "f32"], returns="void", glue=HEADER + """
extern "C" void ours(GameClock* clock, float speed) { clock->step(speed, StepLength::kFixed); }
""", **CLOCK)
def clock_fixed_step_0013C608(rng):
    for speed in (*SPECIAL, 0.3, 0.1):
        yield step_case(rng, speed=speed, elapsed_us=[33_340], fixed_step_time=1)
    for _ in range(500):
        yield step_case(rng, speed=draw(rng), elapsed_us=[rng.randrange(33_340, 90_000)], fixed_step_time=1, total=draw(rng),
                        next_delta=rng.choice((-1.0, draw(rng))))


def any_time(rng):
    return rng.choice((rng.randrange(200_000), rng.randrange(1 << 40), rng.getrandbits(64)))


@differential(0x0012C7F8, takes=["pointer"], returns="f32", glue=HEADER + """
extern "C" float ours(const GameClock* clock) { return clock->elapsed_seconds(); }
""", **CLOCK)
def clock_elapsed_seconds_0012C7F8(rng):
    for us in (*EDGES, *(any_time(rng) for _ in range(2000))):
        yield Case(Object("GameClock", m_elapsed=us), ticks=[0])


@differential(0x001BD4FC, takes=["pointer"], returns="f32", glue=HEADER + """
extern "C" float ours(const GameClock* clock) { return clock->seconds_since_start(); }
""", **CLOCK)
def clock_seconds_since_start_001BD4FC(rng):
    for _ in range(1000):
        yield Case(Object("GameClock", m_start=any_time(rng)), ticks=[some_tick(rng)])


@differential(0x0017AB90, takes=["pointer"], returns="u32", glue=HEADER + """
extern "C" uint32_t ours(const GameClock* clock) { return clock->ms_since_start(); }
""", **CLOCK)
def clock_ms_since_start_0017AB90(rng):
    for _ in range(1000):
        yield Case(Object("GameClock", m_start=any_time(rng)), ticks=[some_tick(rng)])


class NoHeap(Addition):
    """The frame counter's question to the heap, whose answer it drops, is passed over; the object it makes at the first
    call is already there."""

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        original.uc.mem_write(0x0076F2F8, b"\1\0\0\0")
        original.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_PC, 0x00112C38), begin=0x00112C28, end=0x00112C28)


# One caller, the frame function (0x00109AA8), with the time since the last step.
@differential(0x00112C1C, takes=["f32"], returns="void", additions=[NoHeap(), SystemClock()], glue="""
#include "game/engine/frame_counts.h"
extern "C" void ours(float elapsed) { msr::game::count_frame(elapsed); }
""", sources=["src/game/engine/frame_counts.cpp"])
def count_frame_00112C1C(rng):
    def case(elapsed, seconds, counted):
        return Case(elapsed, uses=[Global("g_frame_counts", m_rate=7, m_average_rate=30.0, m_seconds=seconds, m_counted=counted, m_frames=9,
                                          m_garbage_seconds=0.25)], ticks=[0])
    for elapsed in SPECIAL:
        for seconds in (0.0, 0.99, 1.0, bits(0x7FC00000), bits(0xFFC00000)):
            yield case(elapsed, seconds, 30)
    for _ in range(2000):
        yield case(rng.choice((rng.uniform(0.001, 0.2), draw(rng))), rng.choice((rng.uniform(0, 1.1), draw(rng))),
                   rng.choice((rng.randrange(100), rng.getrandbits(32))))
