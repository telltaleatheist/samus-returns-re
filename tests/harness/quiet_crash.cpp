// In every test program on macOS and Linux (CMakeLists.txt): a crash names its signal on stderr and ends the program at once, with the
// signal's number as its exit code. Without this macOS holds a crashed program for its crash report, sometimes for good.
#include <csignal>
#include <initializer_list>
#include <unistd.h>

namespace {

void end(int signal) {
    const char* const name = signal == SIGSEGV ? "\nit crashed (SIGSEGV)\n" : signal == SIGBUS ? "\nit crashed (SIGBUS) \n"
                             : signal == SIGILL ? "\nit crashed (SIGILL) \n" : signal == SIGFPE ? "\nit crashed (SIGFPE) \n" : "\nit crashed (SIGABRT)\n";
    [[maybe_unused]] const auto written = write(STDERR_FILENO, name, 22);   // stdio isn't safe here
    _exit(signal);
}

const bool ready = [] {
    static char stack[1 << 16];   // its own, so that a stack that ran out is caught too
    stack_t own = {};
    own.ss_sp = stack;
    own.ss_size = sizeof stack;
    sigaltstack(&own, nullptr);
    for (const int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) {
        struct sigaction before, action = {};
        action.sa_handler = end;
        action.sa_flags = SA_ONSTACK;
        if (sigaction(signal, nullptr, &before) == 0 && before.sa_handler == SIG_DFL)   // else a sanitizer reports it
            sigaction(signal, &action, nullptr);
    }
    return true;
}();

}  // namespace
