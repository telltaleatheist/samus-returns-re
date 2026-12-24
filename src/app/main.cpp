// The program: finds the player's own dump of the game (--dump, or the one settings.toml remembers), checks that its
// code is the release this program was made from, starts the game's file devices on it, and says so. With --file it opens
// one of the game's files by name and says how long it is; with --frames it runs the game's loop that many times. It opens
// no window. docs/build.md says how to run it.
// Exit codes: 0 the dump is right, 1 it isn't or something failed, 2 the arguments make no sense.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>   // on Windows, main's arguments as UTF-8

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "app/run_game.h"
#include "game/file/pack_manager.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/tunables/balance_file.h"
#include "platform/fs/folders.h"
#include "platform/fs/game_code.h"
#include "platform/fs/storages.h"
#include "platform/settings/settings.h"
#include "platform/text/strings.h"

namespace {

struct Arguments {
    std::string dump;
    std::string write_dir;
    std::string file;
    std::string frames;
    uint32_t frame_count = 0;   // 0: the loop isn't run
    bool help = false;
};

bool read_arguments(int argc, char** argv, Arguments* out, msr::Message* why) {
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "--help") {
            out->help = true;
            continue;
        }
        std::string* value = name == "--dump" ? &out->dump : name == "--write-dir" ? &out->write_dir : name == "--file" ? &out->file
                             : name == "--frames" ? &out->frames : nullptr;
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
    if (!out->frames.empty()) {
        const char* end = out->frames.data() + out->frames.size();
        const auto [stopped, error] = std::from_chars(out->frames.data(), end, out->frame_count);
        if (error != std::errc() || stopped != end || out->frame_count == 0) {
            *why = {"app.bad_frames", {{"value", out->frames}}};
            return false;
        }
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

msr::Message message_of(const msr::script::Report& report) {
    using msr::script::Report;
    char address[16];
    std::snprintf(address, sizeof address, "0x%06X", static_cast<unsigned>(report.address));
    switch (report.kind) {
        case Report::kNotPorted: return {"script.not_ported", {{"name", report.name}, {"address", address}}};
        case Report::kLoadFailed: return {"script.load_failed", {{"file", report.name}, {"detail", report.detail}}};
        case Report::kCallFailed: return {"script.call_failed", {{"name", report.name}, {"detail", report.detail}}};
        case Report::kBadArguments: break;
    }
    return {"script.bad_arguments", {{"name", report.name}}};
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

    std::string detail;
    const auto rom = msr::open_dump_files(dump, &detail);
    if (!rom) {
        say(stderr, {"dump.unreadable", {{"file", dump}, {"detail", detail}}});
        return 1;
    }
    const auto saves = msr::open_save_files(folder + "save/");
    const auto files = msr::file::start_files(rom.get(), saves.get());
    if (!files->table_read || !files->system_mounted || !files->sets_read) {
        say(stderr, {"files.missing", {{"file", dump}}});
        return 1;
    }
    say(stdout, {"files.ready", {{"packs", std::to_string(files->packs->packs().size())}}});
    msr::build_classes();   // 0x0011E3E0
    if (!msr::game::load_tunables(files->devices)) {
        say(stderr, {"files.no_balance", {{"file", dump}}});
        return 1;
    }
    if (!arguments.file.empty()) {
        msr::file::FilePtr file;
        if (!files->devices.open_file(arguments.file, &file)) {
            say(stderr, {"files.not_found", {{"name", arguments.file}}});
            return 1;
        }
        say(stdout, {"files.opened", {{"name", arguments.file}, {"size", std::to_string(file->bytes().size())}}});
    }
    if (arguments.frame_count) {
        msr::PcInput input(settings.controls);
        if (!input.start())
            say(stderr, {"input.no_gamepads", {{"detail", SDL_GetError()}}});
        msr::script::on_report = [&say](const msr::script::Report& report) { say(stderr, message_of(report)); };
        const msr::RunResult ran = msr::run_game(arguments.frame_count, input, files->devices);
        char seconds[32];
        std::snprintf(seconds, sizeof seconds, "%.3f", static_cast<double>(ran.game_seconds));
        say(stdout, {"app.frames_done", {{"frames", std::to_string(ran.frames)}, {"seconds", seconds}}});
    }
    return 0;
}
