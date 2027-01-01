// The program: finds the player's own dump of the game (--dump, or the one settings.toml remembers), checks that its
// code is the release this program was made from, starts the game's file devices on it, and says so. With --file it opens
// one of the game's files by name and says how long it is; with --frames it runs the game's loop that many times. With
// --window the game runs in a window; --picture draws without one and saves the last picture. docs/build.md says how to run it.
// Exit codes: 0 the dump is right, 1 it isn't or something failed, 2 the arguments make no sense.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>   // on Windows, main's arguments as UTF-8

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "app/controls_page.h"
#include "app/own_texts.h"
#include "app/run_game.h"
#include "app/script_log.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/picture_effects.h"
#include "game/input/inputs.h"
#include "game/menus/file_summary.h"
#include "game/menus/tutorial_window.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/text/button_signs.h"
#include "game/text/language_of_copy.h"
#include "game/text/texts.h"
#include "game/tunables/balance_file.h"
#include "platform/audio/sound_output.h"
#include "platform/fs/folders.h"
#include "platform/fs/game_code.h"
#include "platform/fs/storages.h"
#include "platform/gfx/game_window.h"
#include "platform/input/button_names.h"
#include "platform/settings/settings.h"
#include "platform/text/strings.h"
#include "upgrades/gift_page.h"
#include "upgrades/loudness_page.h"
#include "upgrades/map_cursor.h"
#include "upgrades/station_choice.h"

namespace {

struct Arguments {
    std::string dump;
    std::string write_dir;
    std::string file;
    std::string frames;
    std::string picture;
    std::string press;
    std::vector<msr::MadeUpPress> presses;
    bool window = false;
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
        if (name == "--window") {
            out->window = true;
            continue;
        }
        std::string* value = name == "--dump" ? &out->dump : name == "--write-dir" ? &out->write_dir : name == "--file" ? &out->file
                             : name == "--frames" ? &out->frames : name == "--picture" ? &out->picture : name == "--press" ? &out->press : nullptr;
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
    if (!out->picture.empty() && out->frames.empty()) {
        *why = {"app.picture_of_what", {}};
        return false;
    }
    if (!out->press.empty() && (out->frames.empty() || out->window)) {
        *why = {"app.press_when", {}};
        return false;
    }
    if (std::string wrong; !out->press.empty() && !msr::read_presses(out->press, &out->presses, &wrong)) {
        *why = {"app.bad_press", {{"value", wrong}}};
        return false;
    }
    return true;
}

// Drawing without a window: SDL's graphics card needs a real screen's driver, which a test run may have turned off.
bool start_video(bool shown) {
    if (!shown) {
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
#if defined(__APPLE__)
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "cocoa", SDL_HINT_OVERRIDE);
#elif defined(_WIN32)
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "windows", SDL_HINT_OVERRIDE);
#else
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
#endif
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    }
    return SDL_InitSubSystem(SDL_INIT_VIDEO);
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
    const std::string table = std::string(base ? base : "") + "strings.csv";
    if (!strings.load(table)) {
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
    const std::string settings_name = "settings.toml", settings_file = folder + settings_name;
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
    msr::game::saving().keep_in(saves.get());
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
    if (arguments.frame_count || arguments.window) {
        msr::game::g_bloom_wanted = settings.bloom;
        msr::game::g_points_beside = settings.view.one && settings.view.wide ? msr::game::kWideBeside : 0;
        std::unique_ptr<msr::gfx::GameWindow> window;
        if (arguments.window || !arguments.picture.empty()) {
            if (start_video(arguments.window))
                window = msr::gfx::GameWindow::open(arguments.window, settings.vsync, strings.text({"app.window_title", {}}).c_str(), &detail, settings.view.one ? msr::gfx::wide_view(msr::game::g_points_beside) : msr::gfx::ScreenLayout{});
            else
                detail = SDL_GetError();
            if (!window) {
                say(stderr, {"app.no_picture", {{"detail", detail}}});
                return 1;
            }
            window->on_refused_texture([&](const msr::gfx::RefusedTexture& texture) {
                say(stderr, {texture.is_known_format ? "not_drawn.texture_size" : "not_drawn.unknown_format",
                             {{"width", std::to_string(texture.width)}, {"height", std::to_string(texture.height)}, {"format", std::to_string(texture.format)}}});
            });
            window->on_late_way([&](const msr::gfx::Way& way) {
                const SDL_GPUColorTargetBlendState& mixing = way.rules.blend;
                std::string numbers;
                for (const int each : {int(mixing.src_color_blendfactor), int(mixing.dst_color_blendfactor), int(mixing.color_blend_op), int(mixing.src_alpha_blendfactor), int(mixing.dst_alpha_blendfactor),
                                       int(mixing.alpha_blend_op), int(mixing.color_write_mask)})
                    numbers += (numbers.empty() ? "" : " ") + std::to_string(each);
                say(stderr, {"app.late_way", {{"program", std::to_string(int(way.program))}, {"distance", way.by_distance ? "1" : "0"}, {"mixing", numbers}}});
            });
        }
        msr::text::g_console_language = settings.language;
        msr::text::g_language_changed = [&say](int asked, int taken) {
            const auto name = [](int language) {
                std::string all = msr::text::language_name(language);
                for (char& each : all) each = char(SDL_tolower(each));
                return all;
            };
            say(stderr, {"language.not_in_copy", {{"asked", name(asked)}, {"taken", name(taken)}}});
        };
        msr::PcInput input(settings.controls);
        if (!arguments.presses.empty())
            msr::MadeUpInput::only_made_up_gamepads();
        if (!input.start())
            say(stderr, {"input.no_gamepads", {{"detail", SDL_GetError()}}});
        std::unique_ptr<msr::MadeUpInput> made_up;
        if (!arguments.presses.empty()) {
            made_up = std::make_unique<msr::MadeUpInput>(arguments.presses);
            if (!made_up->start(settings.controls)) {
                say(stderr, {"app.no_presses", {{"detail", SDL_GetError()}}});
                return 1;
            }
        }
        msr::ScriptLog script_log(strings, [](const std::string& line) { std::fprintf(stderr, "%s\n", line.c_str()); });
        msr::script::on_report = [&script_log](const msr::script::Report& report) { script_log.add(report); };
        const auto [across, down, size] = settings.messages;
        msr::game::g_tutorial_window_place = {float(across) / 100, float(down) / 100, float(size) / 100};
        const auto widened = [](const std::string& utf8) {
            std::u16string wide;
            for (const char* at = utf8.c_str(); const Uint32 each = SDL_StepUTF8(&at, nullptr);) wide += each < 0x10000 ? char16_t(each) : u'?';
            return wide;
        };
        msr::text::g_button_name = [&](uint64_t button) { return widened(msr::button_name(button, input.in_use(), input.playing(), strings)); };
        msr::text::g_button_sign = [&](uint64_t button) { return widened(msr::button_sign(button, input.in_use(), input.playing(), strings)); };
        msr::use_own_texts(table, strings, [&input] { return msr::OwnTextsPlayer{&input.in_use(), input.playing()}; });
        const auto with_signs = [&](const std::string& key) {      // a line below the map, with the buttons as the menus show them
            const auto sign = [](uint64_t button) {
                std::string utf8;
                for (const char16_t each : msr::text::sign_in_line(button)) {
                    char bytes[4];
                    utf8.append(bytes, SDL_UCS4ToUTF8(each, bytes));
                }
                return utf8;
            };
            return widened(strings.text({key, {{"accept", sign(msr::game::kInputA)}, {"back", sign(msr::game::kInputB)}, {"move", sign(msr::game::kInputStickX)}, {"open", sign(msr::game::kInputY)}}}));
        };
        msr::g_station_choice_help = [with_signs] { return with_signs("map.station_choice"); };
        msr::g_map_words = [with_signs](const std::string& what) { return with_signs("map." + what); };
        msr::g_loudness_words = [with_signs](const std::string& what) { return with_signs("sound." + what); };
        msr::g_gift_words = [with_signs](const std::string& what) { return with_signs("gifts." + what); };
        msr::SoundSettings loudness = settings.sound;
        const auto keep_loudness = [&loudness, &settings_file, &say] {
            if (!msr::remember_loudness(settings_file, loudness)) say(stderr, {"settings.not_written", {{"file", settings_file}}});
        };
        msr::g_keep_loudness = [&loudness, keep_loudness](const msr::SoundSettings& now) { loudness = now, keep_loudness(); };
        msr::GiftSetting gifts = settings.gifts;
        const auto keep_gifts = [&gifts, &settings_file, &say] {
            if (!msr::remember_gifts(settings_file, gifts)) say(stderr, {"settings.not_written", {{"file", settings_file}}});
        };
        msr::g_keep_gifts = [&gifts, keep_gifts](msr::GiftSetting now) { gifts = now, keep_gifts(); };
        msr::game::g_damaged_save_text = widened(strings.text({"menu.damaged_save", {}}));
        std::unique_ptr<msr::ControlsPage> controls_page;
        if (arguments.window) {
            controls_page = std::make_unique<msr::ControlsPage>(window->window(), folder, settings_name, strings, input);
            controls_page->after_writing = [keep_loudness, keep_gifts] { keep_loudness(), keep_gifts(); };
            say(stdout, {"app.controls_keys", {{"keys", msr::ControlsPage::keys()}}});
        }
        std::unique_ptr<msr::audio::SoundDevice> sound_device;
        if (arguments.window) {
            sound_device = msr::audio::open_sound_device(&detail);
            if (!sound_device)
                say(stderr, {"app.no_sound", {{"detail", detail}}});
        }
        const msr::RunResult ran = msr::run_game(arguments.frame_count, input, *files, window.get(), made_up.get(), settings.map, settings.view, controls_page.get(), sound_device.get(), settings.sound, settings.gifts);
        char seconds[32];
        std::snprintf(seconds, sizeof seconds, "%.3f", static_cast<double>(ran.game_seconds));
        say(stdout, {"app.frames_done", {{"frames", std::to_string(ran.frames)}, {"seconds", seconds}}});
        if (ran.menu_state)
            say(stdout, {"app.main_menu", {{"state", std::to_string(ran.menu_state)}}});
        if (window) {
            const msr::gfx::SettingsRenderer& drawn = window->renderer();
            say(stdout, {"app.drawn", {{"drawn", std::to_string(drawn.drawn())}, {"refused", std::to_string(drawn.refused())}}});
            for (size_t i = 0; i < drawn.left_out().size(); ++i)
                if (drawn.left_out()[i])
                    say(stderr, {msr::gfx::message_key(msr::gfx::Missing(i)), {{"count", std::to_string(drawn.left_out()[i])}}});
            if (drawn.failed())
                say(stderr, {"app.draws_failed", {{"count", std::to_string(drawn.failed())}, {"detail", window->problem()}}});
        }
        if (msr::gfx::Image picture; window && !arguments.picture.empty()) {
            if (!window->read(&picture) || !picture.save_png(arguments.picture)) {
                say(stderr, {"app.picture_not_saved", {{"file", arguments.picture}, {"detail", window->problem()}}});
                return 1;
            }
            say(stdout, {"app.picture_saved", {{"file", arguments.picture}}});
        }
    }
    return 0;
}
