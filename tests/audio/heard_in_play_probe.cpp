// The game itself without a window, and what it mixes, which no device plays: at the title its music, and a button as it is pressed; at the files theirs. In between the
// music is off, so that a button is heard alone. The dump is MSR_DUMP's; saves go
// into a folder made for this. With MSR_WAV, a file outside the repository, all of it is written there.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "app/made_up_input.h"
#include "app/run_game.h"
#include "game/file/pack_manager.h"
#include "game/reflection/class.h"
#include "game/sound/game_music.h"
#include "game/tunables/balance_file.h"
#include "platform/audio/step_sound.h"
#include "platform/clock/step_pacer.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr double kStep = audio::kDspRate / double(kStepsPerSecond);
constexpr int kMusicOff = 36, kMusicOn = 95;
int right = 0, wrong = 0;
std::vector<int16_t> mixed;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
}

// The loudest sample from one step of the game to another.
int loudest(int from, int to) {
    int most = 0;
    for (size_t i = 2 * size_t(from * kStep); i < std::min(mixed.size(), 2 * size_t(to * kStep)); ++i) most = std::max(most, std::abs(int(mixed[i])));
    return most;
}

void write_wav(const char* path) {
    std::ofstream out(path, std::ios::binary);
    const auto word = [&](uint32_t value, int bytes) { out.write(reinterpret_cast<const char*>(&value), bytes); };
    const auto size = uint32_t(mixed.size() * 2);
    out << "RIFF", word(36 + size, 4), out << "WAVEfmt ", word(16, 4), word(1, 2), word(2, 2), word(32728, 4), word(32728 * 4, 4), word(4, 2), word(16, 2);
    out << "data", word(size, 4), out.write(reinterpret_cast<const char*>(mixed.data()), size);
}

}  // namespace

int main(int argc, char** argv) {
    const bool own = argc > 2;                       // for a look: what is pressed, as with --press, and how many steps
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-heard-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        std::vector<MadeUpPress> presses;
        std::string bad;
        if (!read_presses(own ? argv[1] : "40:a,70:a", &presses, &bad)) return std::fprintf(stderr, "no such press: %s\n", bad.c_str()), 1;
        MadeUpInput::only_made_up_gamepads();
        PcInput input{ControlSettings{}};
        MadeUpInput made_up{presses};
        if (!input.start() || !made_up.start(ControlSettings{})) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        audio::on_mixed = [own](const int16_t* samples, uint32_t pairs) {
            mixed.insert(mixed.end(), samples, samples + 2 * pairs);
            const auto step = int(double(mixed.size() / 2) / kStep);
            if (!own && g_music) g_music->enable(step < kMusicOff || step >= kMusicOn);
        };
        run_game(own ? uint32_t(std::atoi(argv[2])) : 120, input, *files, nullptr, &made_up);
        audio::on_mixed = nullptr;
    }
    std::filesystem::remove_all(folder);
    for (int i = 0; i < int(double(mixed.size() / 2) / kStep); i += 5) std::printf("%d:%d ", i, loudest(i, i + 5));
    std::printf("\n");
    if (!own) {
        check(std::abs(double(mixed.size() / 2) - 120 * kStep) < audio::kFramePairs, "the steps mix as much as they last");
        check(loudest(10, 36) > 5000, "the title's music is heard");
        check(loudest(38, 40) == 0, "and can be turned off");
        check(loudest(40, 45) > 3000, "START, or A, is heard as it is pressed");
        check(loudest(62, 70) == 0, "and is over then");
        check(loudest(70, 75) > 3000, "so is A on a file");
        check(loudest(100, 120) > 1000, "and that of the files is heard once there is music again");
        check(loudest(0, 120) < 32767, "nothing is louder than a sample can be");
        if (right != 8) ++wrong;
    }
    if (const char* const path = std::getenv("MSR_WAV")) write_wav(path);
    std::printf("%d right, %d wrong\n", right, wrong);
    return wrong != 0;
}
