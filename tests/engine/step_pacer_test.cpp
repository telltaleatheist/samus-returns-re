// The pacing of the logic steps against a made-up clock: screens of several speeds, a stall, a slow machine. Nothing here
// reads the time or sleeps.
//   ninja -C build step_pacer_test && build/step_pacer_test
#include <cinttypes>
#include <cstdio>
#include <utility>
#include <vector>

#include "platform/clock/step_wait.h"
#include "platform/clock/system_tick.h"

namespace {

int failed = 0, checks = 0;

void check(const char* where, const char* what, uint64_t got, uint64_t least, uint64_t most) {
    ++checks;
    if (got < least || got > most) {
        std::printf("FAIL: %s: %s is %" PRIu64 ", not %" PRIu64 " to %" PRIu64 "\n", where, what, got, least, most);
        ++failed;
    }
}
void check(const char* where, const char* what, uint64_t got, uint64_t want) { check(where, what, got, want, want); }

constexpr uint64_t kMs = 1'000'000, kSecond = 1000 * kMs;

// A machine whose time moves only when something is done on it.
struct Machine {
    double refresh_hz;             // 0: showing doesn't wait
    uint64_t start = 5 * kSecond + 12345;
    uint64_t now = start;
    msr::StepPacer pacer;
    std::vector<uint64_t> starts;         // when each step began
    std::vector<uint64_t> times_shown;    // refreshes each shown picture stayed for
    uint64_t rested = 0;
    bool is_new = false;                  // the picture drawn last wasn't shown yet

    void to_next_refresh() {
        const double refresh = 1e9 / refresh_hz;
        const auto past = static_cast<uint64_t>(static_cast<double>(now - start) / refresh + 1e-6);
        now = start + static_cast<uint64_t>(static_cast<double>(past + 1) * refresh);
    }
    // One turn of the main loop, whose logic and drawing take `work` ns.
    void turn(uint64_t work) {
        msr::StepHost host;
        host.now_ns = [this] { return now; };
        host.rest = [this](uint64_t ns) { now += ns; rested += ns; };
        host.show_again = [this] {
            if (refresh_hz > 0)
                to_next_refresh();
            if (std::exchange(is_new, false))
                times_shown.push_back(1);
            else if (!times_shown.empty())
                ++times_shown.back();
            return refresh_hz > 0;
        };
        msr::wait_for_step(pacer, host);
        starts.push_back(now);
        now += work;
        is_new = true;
    }
};

void screens() {
    struct Case {
        const char* name;
        double hz;
        uint64_t least, most;   // refreshes a picture stays for
    };
    constexpr Case kCases[] = {{"60 Hz", 60, 2, 2}, {"120 Hz", 120, 4, 4}, {"144 Hz", 144, 4, 5}, {"30 Hz", 30, 1, 1}, {"75 Hz", 75, 2, 3}};
    for (const Case& c : kCases) {
        Machine machine{.refresh_hz = c.hz};
        while (machine.now < machine.start + 20 * kSecond)
            machine.turn(5 * kMs);
        check(c.name, "steps in 20 s", machine.pacer.steps_taken(), 599, 601);
        check(c.name, "pictures shown", machine.times_shown.size(), machine.pacer.steps_taken() - 1);   // the last is shown in the next turn
        check(c.name, "time slept", machine.rested, 0);
        for (size_t i = 1; i + 1 < machine.times_shown.size(); ++i)   // the first comes early, the last isn't over
            check(c.name, "refreshes of a picture", machine.times_shown[i], c.least, c.most);
    }
}

// Refreshes that come up to 2 ms early or late still give every picture two.
void uneven_refreshes() {
    msr::StepPacer pacer;
    uint32_t noise = 1;
    uint64_t steps = 0;
    pacer.advance(kSecond);
    for (uint64_t refresh = 1; refresh <= 2000; ++refresh) {
        noise = noise * 1664525 + 1013904223;
        pacer.advance(kSecond + refresh * kSecond / 60 - 2 * kMs + (noise >> 8) % (4 * kMs));
        steps += pacer.take_step();
        check("uneven refreshes", "steps so far", steps, refresh / 2);
    }
}

void no_screen() {
    Machine machine{.refresh_hz = 0};
    for (int i = 0; i < 300; ++i)
        machine.turn(5 * kMs);
    check("no screen", "steps", machine.pacer.steps_taken(), 300);
    for (size_t i = 1; i < machine.starts.size(); ++i)
        check("no screen", "time between steps", machine.starts[i] - machine.starts[i - 1], kSecond / 30, kSecond / 30 + 1);
    check("no screen", "the tick after 10 s", msr::system_tick(), 10 * msr::kTicksPerSecond);
}

void stall() {
    for (const uint64_t length : {150 * kMs, 5 * kSecond, uint64_t{1} << 62}) {
        Machine machine{.refresh_hz = 60};
        for (int i = 0; i < 10; ++i)
            machine.turn(5 * kMs);
        const uint64_t taken = machine.pacer.steps_taken();
        machine.now += length;
        machine.start = machine.now;   // the refreshes count from here, which keeps the sums small
        const size_t shown = machine.times_shown.size();
        uint64_t at_once = 0;
        machine.pacer.advance(machine.now);
        while (machine.pacer.take_step()) {
            ++at_once;
            check("stall", "whether a step made up is shown", machine.pacer.step_is_shown(), at_once == 3);
        }
        check("stall", "steps made up", at_once, 3);
        for (int i = 0; i < 30; ++i)
            machine.turn(5 * kMs);
        check("stall", "steps after it", machine.pacer.steps_taken(), taken + 33);
        check("stall", "pictures after it", machine.times_shown.size(), shown + 30);
        check("stall", "time for 30 steps after it", machine.now - machine.start, 950 * kMs, 1050 * kMs);
    }
    msr::StepPacer pacer;
    pacer.advance(0);
    pacer.advance(100 * kMs);
    uint64_t steps = 0;
    while (pacer.take_step())
        ++steps;
    check("100 ms", "steps", steps, 3);
}

void slow_machine() {
    Machine slow{.refresh_hz = 0};   // 50 ms of work for a step of 33
    for (int i = 0; i < 300; ++i)
        slow.turn(50 * kMs);
    check("slow machine", "time for 300 steps", slow.now - slow.start, 15000 * kMs, 15040 * kMs);
    check("slow machine", "pictures shown", slow.times_shown.size(), 99, 110);

    Machine slow_screen{.refresh_hz = 60};
    for (int i = 0; i < 300; ++i)
        slow_screen.turn(50 * kMs);
    check("slow machine with a screen", "pictures shown", slow_screen.times_shown.size(), 99, 110);
    check("slow machine with a screen", "time for 300 steps", slow_screen.now - slow_screen.start, 15000 * kMs, 17000 * kMs);

    Machine busy{.refresh_hz = 60};   // 20 ms of work: every step on time
    for (int i = 0; i < 300; ++i)
        busy.turn(20 * kMs);
    check("busy machine", "time for 300 steps", busy.now - busy.start, 9950 * kMs, 10050 * kMs);
    check("busy machine", "pictures shown", busy.times_shown.size(), 299);
}

void odd_times() {
    msr::StepPacer pacer;
    check("first call", "time to the first step", pacer.ns_to_next_step(), kSecond / 30 - msr::kHeadStartNs, kSecond / 30 - msr::kHeadStartNs + 1);
    pacer.advance(10 * kSecond);
    check("first call", "steps due", pacer.take_step(), 0);
    pacer.advance(9 * kSecond);
    pacer.advance(10 * kSecond);
    check("a clock that goes back", "steps due", pacer.take_step(), 0);
    pacer.advance(10 * kSecond + 34 * kMs);
    check("after it", "steps due", pacer.take_step(), 1);
}

void ticks() {
    uint64_t before = 0;
    for (uint64_t step = 1; step <= 90; ++step) {
        const uint64_t tick = msr::tick_after_steps(step);
        check("ticks", "a step's", tick - before, msr::kTicksPerSecond / 30, msr::kTicksPerSecond / 30 + 1);
        before = tick;
    }
    check("ticks", "3 seconds'", before, 3 * msr::kTicksPerSecond);
}

}  // namespace

int main() {
    screens();
    uneven_refreshes();
    no_screen();
    stall();
    slow_machine();
    odd_times();
    ticks();
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
