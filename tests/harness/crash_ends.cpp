// The library that crash_ends.py puts into what capped.py starts on macOS: quiet_crash.cpp for programs that don't have it built in, and
// SIGTRAP, which macOS's malloc raises when memory is given back twice. quiet_crash.cpp leaves that out: a change to it changes every test program.
#include "quiet_crash.cpp"

namespace {

void end_of_a_trap(int signal) {
    [[maybe_unused]] const auto written = write(STDERR_FILENO, "\nit crashed (SIGTRAP)\n", 22);
    _exit(signal);
}

const bool traps_too = [] {
    struct sigaction before, action = {};
    action.sa_handler = end_of_a_trap;
    action.sa_flags = SA_ONSTACK;
    if (sigaction(SIGTRAP, nullptr, &before) == 0 && before.sa_handler == SIG_DFL) sigaction(SIGTRAP, &action, nullptr);
    return true;
}();

}  // namespace
