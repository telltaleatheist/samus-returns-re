// The program: finds the player's own dump of the game (--dump, or the one settings.toml remembers), checks that its
// code is the release this program was made from, starts the game's file devices on it, and says so. Started without
// arguments, or with --window, it then runs the game in a window, where a page asks for the dump if there is no right one.
// With --check, or --dump alone, it ends there. With --file it opens one of the game's files by name and says how long it is;
// with --write-texts it writes the game's texts into a table in the player's folder (docs/translating.md);
// with --frames it runs the game's loop that many times; --picture draws without a window and saves the last picture.
// docs/build.md says how to run it.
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
#include "app/first_start.h"
#include "app/own_texts.h"
#include "app/player_texts.h"
#include "app/run_game.h"
#include "app/script_log.h"
#include "app/setup_menu.h"
#include "app/told_in_box.h"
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
#include "game/text/more_letters.h"
#include "game/text/texts.h"
#include "game/tunables/balance_file.h"
#include "platform/audio/sound_output.h"
#include "platform/fs/folders.h"
#include "platform/fs/game_code.h"
#include "platform/fs/storages.h"
#include "platform/gfx/game_window.h"
#include "platform/input/button_names.h"
#include "platform/settings/settings.h"
#include "platform/system/close_request.h"
#include "platform/text/strings.h"
#include "rekit/sdl/game_menu.h"
#include "rekit/sdl/theme.h"
#include "rekit/settings.h"
#include "upgrades/gift_page.h"
#include "upgrades/hud/new_hud.h"
#include "upgrades/loudness_page.h"
#include "upgrades/map_cursor.h"
#include "upgrades/more_letters.h"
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
    bool check = false;
    bool write_texts = false;
    bool choose_dump = false;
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
        if (name == "--check") {
            out->check = true;
            continue;
        }
        if (name == "--choose-dump") {
            out->window = out->choose_dump = true;
            continue;
        }
        if (name == "--write-texts") {
            out->write_texts = true;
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
    if (!out->check && !out->write_texts && out->dump.empty() && out->file.empty() && out->frames.empty()) out->window = true;   // as by a double click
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
    msr::Message why;
    Arguments arguments;
    const bool understood = read_arguments(argc, argv, &arguments, &why), shows_window = understood && !arguments.help && arguments.window && !arguments.frame_count;   // to a player

    msr::Strings strings;
    const char* base = SDL_GetBasePath();
    const std::string table = std::string(base ? base : "") + "strings.csv";
    if (!strings.load(table)) {
        const char* const missing = "strings.csv, which holds this program's text, is missing or damaged. It belongs beside the program.";
        std::fprintf(stderr, "%s\n", missing);
        if (shows_window) msr::tell_in_box("Metroid: Samus Returns (unofficial PC port)", missing);
        return 1;
    }
    const auto say = [&strings](std::FILE* to, const msr::Message& message) { std::fprintf(to, "%s\n", strings.text(message).c_str()); };

    // Why there will be no window.
    const auto say_at_start = [&](const msr::Message& message) {
        say(stderr, message);
        if (shows_window) msr::tell_in_box(strings.text({"app.window_title", {}}), strings.text(message));
    };
    if (!understood) {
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
        say_at_start(why);
        return 1;
    }
    const std::string settings_name = "settings.toml", settings_file = folder + settings_name;
    std::vector<msr::Message> problems;
    msr::PlayerTexts player_texts;
    if (!arguments.write_texts) player_texts.read(folder + msr::kPlayerTexts, &problems);
    const msr::Settings settings = msr::load_settings(settings_file, &problems, player_texts.added_languages());
    player_texts.use_added(settings.added_language);
    for (const msr::Message& problem : problems)
        say(stderr, problem);

    std::string detail;
    const auto saves = msr::open_save_files(folder + "save/");
    std::unique_ptr<msr::file::Storage> rom;
    std::unique_ptr<msr::file::Files> files;
    // Checks the dump, starts the game's files on it and remembers it, or says why not.
    const auto take = [&](const std::string& dump, msr::Message* why_not) {
        std::vector<uint8_t> code;
        if (!msr::read_game_code(dump, &code, why_not)) return false;
        say(stdout, {"dump.good", {{"file", dump}}});
        files.reset();   // what a damaged one before left
        rom = msr::open_dump_files(dump, &detail);
        if (!rom) {
            *why_not = {"dump.unreadable", {{"file", dump}, {"detail", detail}}};
            return false;
        }
        files = msr::file::start_files(rom.get(), saves.get());
        if (!files->table_read || !files->system_mounted || !files->sets_read) {
            *why_not = {"files.missing", {{"file", dump}}};
            return false;
        }
        say(stdout, {"files.ready", {{"packs", std::to_string(files->packs->packs().size())}}});
        if (!msr::game::load_tunables(files->devices)) {
            *why_not = {"files.no_balance", {{"file", dump}}};
            return false;
        }
        if (dump != settings.dump) {
            if (msr::remember_dump(settings_file, dump))
                say(stdout, {"dump.remembered", {{"file", settings_file}}});
            else
                say(stderr, {"settings.not_written", {{"file", settings_file}}});
        }
        return true;
    };
    msr::build_classes();   // 0x0011E3E0
    msr::game::saving().keep_in(saves.get());
    const std::unique_ptr<msr::game::Saving, void (*)(msr::game::Saving*)> no_longer(&msr::game::saving(), [](msr::game::Saving* its) { its->keep_in(nullptr); });   // before the folder goes
    msr::game::saving().write_beside_game(arguments.window && !arguments.frame_count);   // a counted run writes at once, so that it goes the same way each time

    msr::game::g_bloom_wanted = settings.bloom;
    msr::game::g_points_beside = settings.view.one && settings.view.wide ? msr::game::kWideBeside : 0;
    const msr::gfx::ScreenLayout layout = settings.view.one ? msr::gfx::wide_view(msr::game::g_points_beside) : msr::gfx::ScreenLayout{};
    msr::ViewSettings view = settings.view;   // as the setup menu changes it, most of it for the next start
    const auto keep_view = [&view, &settings_file, &say] {
        if (!msr::remember_view(settings_file, view)) say(stderr, {"settings.not_written", {{"file", settings_file}}});
    };
    std::unique_ptr<msr::gfx::GameWindow> window;
    const auto open_window = [&] {
        if (start_video(arguments.window))
            window = msr::gfx::GameWindow::open(arguments.window, settings.vsync, strings.text({"app.window_title", {}}).c_str(), &detail, layout, shows_window && view.full_screen);
        else
            detail = SDL_GetError();
        if (window) window->draw_finer(settings.view.sharpness);
        if (window && shows_window) window->full_screen()->on_change = [&view, keep_view](bool on) { view.full_screen = on, keep_view(); };
        if (!window) say_at_start({"app.no_picture", {{"detail", detail}}});
        return window != nullptr;
    };

    const auto say_refused = [&say](const msr::Message& message) {
        say(stderr, message);
        if (const auto at = message.args.find("detail"); at != message.args.end()) say(stderr, {"dump.detail", {{"detail", at->second}}});
    };
    const std::string dump = arguments.dump.empty() ? settings.dump : full_path(arguments.dump);
    if (dump.empty())
        why = {"dump.none", {}};
    const bool asks_anyway = arguments.choose_dump && !arguments.frame_count;
    if (asks_anyway || dump.empty() || !take(dump, &why)) {
        if (!asks_anyway) say_refused(why);
        if (!arguments.window || arguments.frame_count) return 1;
        if (!open_window()) return 1;
        msr::PcInput input(settings.controls);
        input.start();
        input.hear_before_focus();
        msr::FirstStart page(strings, layout.width, layout.height, window->window(), [&](const std::string& path, msr::Message* why_not) {
            if (take(full_path(path), why_not)) return true;
            say_refused(*why_not);
            return false;
        }, [&]() -> msr::FirstStart::PadButton {
            const auto& buttons = input.in_use().buttons[msr::kA];
            const int button = input.playing() && !buttons.empty() ? msr::gamepad_source(buttons.front()) : msr::kNoSource;
            if (button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT) return {};
            return {msr::button_name(msr::game::kInputA, input.in_use(), input.playing(), strings), button};
        });
        if (!dump.empty() && !asks_anyway) page.refuse(why);
        if (!msr::ask_for_copy(page, *window, input)) return 0;
    }
    if (arguments.write_texts) {
        const std::string to = folder + msr::kPlayerTexts;
        const bool is_written = msr::write_texts(files->devices, strings, table, to, &why);
        say(is_written ? stdout : stderr, is_written ? msr::Message{"texts.written", {{"file", to}}} : why);
        return is_written ? 0 : 1;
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
        if (arguments.window || !arguments.picture.empty()) {
            if (!window && !open_window()) return 1;
            window->on_refused_texture([&](const msr::gfx::RefusedTexture& texture) {
                say(stderr, {texture.is_known_format ? "not_drawn.texture_size" : "not_drawn.unknown_format",
                             {{"width", std::to_string(texture.width)}, {"height", std::to_string(texture.height)}, {"format", std::to_string(texture.format)}}});
            });
            window->on_less_fine = [&](int times) { say(stderr, {"app.less_sharp", {{"times", std::to_string(times)}}}); };
            window->on_finer = [&](int times) { say(stderr, {"app.sharper", {{"times", std::to_string(times)}}}); };
            window->on_late_way([&](const msr::gfx::Way& way) {
                const SDL_GPUColorTargetBlendState& mixing = way.rules.blend;
                std::string numbers;
                for (const int each : {int(mixing.src_color_blendfactor), int(mixing.dst_color_blendfactor), int(mixing.color_blend_op), int(mixing.src_alpha_blendfactor), int(mixing.dst_alpha_blendfactor),
                                       int(mixing.alpha_blend_op), int(mixing.color_write_mask)})
                    numbers += (numbers.empty() ? "" : " ") + std::to_string(each);
                say(stderr, {"app.late_way", {{"program", std::to_string(int(way.program))}, {"distance", way.by_distance ? "1" : "0"}, {"mixing", numbers}}});
            });
            window->on_no_own_program([&](const std::string& why_not) { say(stderr, {"app.no_own_program", {{"detail", why_not}}}); });
            window->draw_with_own_programs(settings.view.own_programs && !arguments.frame_count);   // a counted run draws the same picture each time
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
        if (shows_window) input.hear_before_focus();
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
        msr::use_own_texts(table, strings, [&input] { return msr::OwnTextsPlayer{&input.in_use(), input.playing()}; }, &player_texts);
        for (const msr::Message& problem : player_texts.check(msr::text::language_of_console(settings.language), msr::keys_of_texts(files->devices, strings))) say(stderr, problem);
        msr::text::g_more_letters = player_texts.letters(msr::text::language_of_console(settings.language));
        if (!msr::text::g_more_letters.empty()) msr::text::g_draw_letter = msr::draw_more_letter;
        msr::text::g_letters_lacking = [&say](const std::u16string& letters) {
            std::string utf8;
            for (const char16_t each : letters) {
                char bytes[4];
                utf8.append(bytes, SDL_UCS4ToUTF8(each, bytes));
            }
            say(stderr, {"texts.no_letter", {{"letters", utf8}}});
        };
        const auto with_signs = [&](const std::string& key) {      // a line below the map, with the buttons as the menus show them
            const auto sign = [](uint64_t button) {
                std::string utf8;
                for (const char16_t each : msr::text::sign_in_line(button)) {
                    char bytes[4];
                    utf8.append(bytes, SDL_UCS4ToUTF8(each, bytes));
                }
                return utf8;
            };
            const auto sign_of_ours = [&](msr::Control control) {
                std::string utf8;
                for (const char16_t each : msr::text::as_sign(widened(msr::button_sign(control, input.in_use(), input.playing(), strings)))) {
                    char bytes[4];
                    utf8.append(bytes, SDL_UCS4ToUTF8(each, bytes));
                }
                return utf8;
            };
            return widened(strings.text({key, {{"accept", sign(msr::game::kInputA)}, {"back", sign(msr::game::kInputB)}, {"move", sign(msr::game::kInputStickX)}, {"open", sign(msr::game::kInputY)},
                                               {"light", sign(msr::game::kInputY)}, {"planet", sign(msr::game::kInputX)}, {"equipment", sign(msr::game::kInputR)}, {"samus", input.playing() ? msr::button_name(msr::kMapToSamus, input.in_use(), input.playing(), strings) : sign_of_ours(msr::kMapToSamus)},
                                               {"smaller", sign_of_ours(msr::kBall)}, {"larger", sign_of_ours(msr::kSuperMissile)}}}));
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
        bool restarts = false;
        msr::SetupMenu menu;
        menu.dump = arguments.dump.empty() ? msr::load_settings(settings_file, &problems, player_texts.added_languages()).dump : dump;
        menu.report_url = "https://github.com/telltaleatheist/samus-returns-re/issues";
        menu.choose_dump = [&restarts] { restarts = true, msr::request_close(); };
        menu.reset = [&] {
            if (!msr::reset_settings(settings_file)) return false;
            std::vector<msr::Message> told_at_the_start;
            const msr::Settings fresh = msr::load_settings(settings_file, &told_at_the_start, player_texts.added_languages());
            view = fresh.view, loudness = fresh.sound, gifts = fresh.gifts;
            window->draw_finer(view.sharpness);
            window->full_screen()->set(view.full_screen);
            if (msr::g_loudness_page) msr::g_loudness_page->take(loudness, gifts);
            return true;
        };
        menu.display = msr::display_choices(strings, view, keep_view, [&window](bool on) { return window->full_screen()->set(on); }, [&window](int times) { window->draw_finer(times); });
        msr::game::g_damaged_save_text = widened(strings.text({"menu.damaged_save", {}}));
        std::unique_ptr<msr::ControlsPage> controls_page;
        if (arguments.window) {
            if (shows_window) rekit::load_kit_settings(base ? base : "", folder, [](const std::string& line) { std::fprintf(stderr, "%s\n", line.c_str()); });
            controls_page = std::make_unique<msr::ControlsPage>(window->window(), folder, settings_name, strings, input, shows_window ? &menu : nullptr);
            say(stdout, {"app.controls_keys", {{"keys", msr::ControlsPage::keys()}}});
        }
        std::unique_ptr<msr::audio::SoundDevice> sound_device;
        if (arguments.window) {
            sound_device = msr::audio::open_sound_device(&detail);
            if (!sound_device)
                say(stderr, {"app.no_sound", {{"detail", detail}}});
        }
        std::unique_ptr<msr::hud::NewHud> new_hud;
        if (window && settings.view.one && settings.view.new_hud) {
            const auto font = [](bool body) { return rekit::sdl::theme_font(rekit::sdl::Theme{}, body); };   // the setup kit's letters
            new_hud = std::make_unique<msr::hud::NewHud>(msr::hud::FontFiles{font(false), font(true), msr::text::g_draw_letter}, settings.new_hud);
            if (!new_hud->is_ready()) {
                say(stderr, {"hud.no_letters", {}});
                new_hud.reset();
            }
        }
        const msr::RunResult ran = msr::run_game(arguments.frame_count, input, *files, window.get(), made_up.get(), settings.map, settings.view, controls_page.get(), sound_device.get(), settings.sound, settings.gifts, new_hud.get());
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
        if (restarts) {
            controls_page.reset(), new_hud.reset(), window.reset();
            std::vector<std::string> again = {"--choose-dump"};
            if (!arguments.write_dir.empty()) again.insert(again.end(), {"--write-dir", full_path(arguments.write_dir)});
            if (!rekit::sdl::relaunch_for_setup(again)) say_at_start({"app.no_restart", {}});
        }
    }
    return 0;
}
