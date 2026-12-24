// The program: finds the player's own dump of the game (--dump, or the one settings.toml remembers), checks that its
// code is the release this program was made from, and says so. It opens no window. docs/build.md says how to run it.
// Exit codes: 0 the dump is right, 1 it isn't or something failed, 2 the arguments make no sense.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>   // on Windows, main's arguments as UTF-8

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "platform/fs/folders.h"
#include "platform/fs/game_code.h"
#include "platform/settings/settings.h"
#include "platform/text/strings.h"

namespace {

struct Arguments {
    std::string dump;
    std::string write_dir;
    bool help = false;
};

bool read_arguments(int argc, char** argv, Arguments* out, msr::Message* why) {
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "--help") {
            out->help = true;
            continue;
        }
        std::string* value = name == "--dump" ? &out->dump : name == "--write-dir" ? &out->write_dir : nullptr;
        if (!value) {
            *why = {"app.bad_argument", {{"argument", name}}};
            return false;
        }
        if (i + 1 == argc || !argv[i + 1][0]) {
            *why = {"app.missing_value", {{"argument", name}}};
            return false;
        }
        *value = argv[++i];
    }
    return true;
}

// The same file from any folder the program is started in later.
std::string full_path(const std::string& path) {
    std::error_code error;
    const std::filesystem::path full = std::filesystem::absolute(std::u8string(path.begin(), path.end()), error);
    const std::u8string text = full.u8string();
    return error ? path : std::string(text.begin(), text.end());
}

}  // namespace

int main(int argc, char** argv) {
    msr::Strings strings;
    const char* base = SDL_GetBasePath();
    if (!strings.load(std::string(base ? base : "") + "strings.csv")) {
        std::fprintf(stderr, "strings.csv, which holds this program's text, is missing or damaged. It belongs beside the program.\n");
        return 1;
    }
    const auto say = [&strings](std::FILE* to, const msr::Message& message) { std::fprintf(to, "%s\n", strings.text(message).c_str()); };

    msr::Message why;
    Arguments arguments;
    if (!read_arguments(argc, argv, &arguments, &why)) {
        say(stderr, why);
        say(stderr, {"app.usage", {}});
        return 2;
    }
    if (arguments.help) {
        say(stdout, {"app.usage", {}});
        return 0;
    }

    std::string folder;
    if (!msr::find_write_folder(arguments.write_dir, &folder, &why)) {
        say(stderr, why);
        return 1;
    }
    const std::string settings_file = folder + "settings.toml";
    std::vector<msr::Message> problems;
    const msr::Settings settings = msr::load_settings(settings_file, &problems);
    for (const msr::Message& problem : problems)
        say(stderr, problem);

    const std::string dump = arguments.dump.empty() ? settings.dump : full_path(arguments.dump);
    if (dump.empty()) {
        say(stderr, {"dump.none", {}});
        return 1;
    }
    std::vector<uint8_t> code;
    if (!msr::read_game_code(dump, &code, &why)) {
        say(stderr, why);
        return 1;
    }
    say(stdout, {"dump.good", {{"file", dump}}});
    if (dump != settings.dump) {
        if (msr::remember_dump(settings_file, dump))
            say(stdout, {"dump.remembered", {{"file", settings_file}}});
        else
            say(stderr, {"settings.not_written", {{"file", settings_file}}});
    }
    return 0;
}
