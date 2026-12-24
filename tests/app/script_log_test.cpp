// The log of the scripts' problems: what comes back is told once, then counted.
//   ninja -C build script_log_test && build/script_log_test shared/strings.csv
#include <cstdio>
#include <string>
#include <vector>

#include "app/script_log.h"

namespace {

using msr::script::Report;

int failed = 0, checks = 0;
std::vector<std::string> said;

void expect(const char* what, std::vector<std::string> wanted) {
    ++checks;
    if (said != wanted) {
        ++failed;
        std::printf("FAIL: %s\n", what);
        for (const std::string& line : said)
            std::printf("  said %s\n", line.c_str());
    }
    said.clear();
}

}  // namespace

int main(int argc, char** argv) {
    msr::Strings strings;
    if (argc < 2 || !strings.load(argv[1])) {
        std::printf("FAIL: no string table\n");
        return 1;
    }
    msr::ScriptLog log(strings, [](const std::string& line) { said.push_back(line); });
    const auto times = [&log](int count, const Report& report) {
        for (int i = 0; i < count; ++i)
            log.add(report);
    };
    const Report broken{Report::kCallFailed, "Enemy.Step", "a.lua:3: oops"};
    const std::string line = "The game's script function Enemy.Step stopped with an error: a.lua:3: oops";
    times(1, broken);
    expect("the first time", {line});
    times(8, broken);
    expect("the second to the ninth", {});
    times(1, broken);
    expect("the tenth", {"10 times so far: " + line});
    times(989, broken);
    expect("up to 999", {"100 times so far: " + line});
    times(1, broken);
    expect("the thousandth", {"1000 times so far: " + line});

    times(1, {Report::kCallFailed, "Enemy.Step", "a.lua:4: other"});
    expect("another error of the function", {"The game's script function Enemy.Step stopped with an error: a.lua:4: other"});
    times(1, {Report::kBadArguments, "Enemy.Step", {}});
    expect("another kind", {"A script asked for Enemy.Step with values it can't take, so it wasn't called."});
    times(1, {Report::kNotPorted, "Enemy.Step", {}, 0x12345});
    expect("a third kind, which has no words of its own either", {"The game's scripts asked for Enemy.Step (0x012345), which isn't there yet, so nothing happened."});
    times(2, {Report::kNotPorted, "Game.Thing", {}, 0x12345});
    expect("a function that isn't ported", {"The game's scripts asked for Game.Thing (0x012345), which isn't there yet, so nothing happened."});
    times(2, {Report::kLoadFailed, "a.lua", "words"});
    expect("a script", {"The game's script a.lua couldn't be loaded. words"});

    // An error whose words change each time: five, then all the others as one.
    for (int i = 0; i < 100; ++i)
        log.add({Report::kCallFailed, "Clock.Tick", std::to_string(i)});
    ++checks;
    if (said.size() != 7) {
        ++failed;
        std::printf("FAIL: 100 different errors gave %zu lines, not 7\n", said.size());
    }
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
