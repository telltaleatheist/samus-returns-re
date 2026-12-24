// What a list does where the original reads freed memory, reads past its own or never comes back (docs/fixes.md).
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <string>

#include "game/base/list.h"
#include "game/base/string.h"

using msr::List;
using msr::String;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}

// What a child process that adds one to a full list says, and how it ends.
std::string adds_to_a_full_list(int& status) {
    int ends[2];
    if (pipe(ends) != 0) return "";
    const pid_t child = fork();
    if (child == 0) {
        dup2(ends[1], 2);
        std::signal(SIGABRT, [](int) { _exit(7); });   // not a crash the system would report
        List<int> list(2, 0);
        for (int i = 0; i < 3; ++i) list.append(i);
        _exit(0);
    }
    close(ends[1]);
    std::string said;
    char text[256];
    for (ssize_t n; (n = read(ends[0], text, sizeof text)) > 0;) said.append(text, size_t(n));
    close(ends[0]);
    waitpid(child, &status, 0);
    return said;
}
}  // namespace

int main() {
    int status = 0;
    const std::string said = adds_to_a_full_list(status);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 7, "adding to a full list that may not grow ends the program");
    check(said.find("room for 2 is full") != std::string::npos && said.find("adds_to_a_full_list") != std::string::npos, "it says how big, and where");

    List<String> texts(1, 1);
    texts.append(String("a text of some length, kept in memory of its own"));
    texts.append(texts[0]);
    check(texts.size() == 2 && texts[1] == texts[0].c_str(), "an element of the list itself can be added as it grows");

    List<String> fixed(2, 4, false);
    fixed.append(String("first"));
    String& past = fixed[2];
    check(past == "", "past the room of a list that doesn't grow is an empty element");
    past.set("changed");
    check(fixed.size() == 1 && fixed[0] == "first" && fixed[7] == "", "which isn't in the list, and is empty again the next time");

    List<String> growing(0, 10);
    growing.append(String("lost"));
    check(growing[0xFFFFFFFFu] == "" && growing.empty(), "place -1 empties a list that grows, as in the original");

    if (!failed) std::printf("lists: 6 checks\n");
    return failed != 0;
}
