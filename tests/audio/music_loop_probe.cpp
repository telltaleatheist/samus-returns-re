// The title's music from the dump, mixed as fast as it goes and played by no device: where it goes back to its loop there is no gap and no click, and what is heard then is what was heard the
// first time. Other pieces by their names, for a look.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <ranges>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "crt/arm_float.h"
#include "game/file/pack_manager.h"
#include "game/sound/music_keeper.h"
#include "game/sound/sound_player.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::sound;

namespace {

int wrong = 0;

void check(bool good, const char* what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what);
    wrong += !good;
}

// The largest step from one sample to the next, of either side.
int step_at(const std::vector<int16_t>& of, size_t from, size_t to) {
    int most = 0;
    for (size_t i = 2 * from; i < 2 * to; ++i) most = std::max(most, std::abs(of[i] - of[i - 2]));
    return most;
}

bool listen(const file::Registry& files, const char* name) {
    audio::Mixer mixer;
    SoundPlayer player(mixer);
    player.streams().take_files(&files);
    MusicKeeper keeper(player);
    file::FilePtr pieces;
    if (!files.open_file("system/snd/scenariomusicdefs.bmdefs", &pieces)) return false;
    keeper.read(pieces->bytes());
    keeper.play(StringId(name), kScript, 0, 0, 0);
    // As its file says: the loop, and where it is left, up to 31 samples before the end.
    const auto its = std::ranges::find(keeper.pieces(), StringId(name), &MusicKeeper::Defined::name);
    if (its == keeper.pieces().end()) return false;
    std::string path = its->file.c_str();
    file::FilePtr file;
    if (!files.open_file("rom:sounds/" + path.substr(0, path.size() - 4) + ".bcwav", &file)) return false;
    const WaveFile wave(file->bytes());
    if (!wave.good()) return false;
    const uint32_t left = wave.end - wave.end % 28672 % 32, turn = left - wave.loop_start, more = 32728 * 4;
    std::vector<int16_t> mixed;
    int16_t out[2 * audio::kFramePairs];
    uint32_t first = audio::kFramePairs;              // where the file's first sample is: what is mixed is heard a frame later
    bool begun = false;
    for (uint32_t i = 0; mixed.size() / 2 < size_t(left) + more + 1000; ++i) {
        player.frame(float(audio::kFramePairs / audio::kDspRate));
        if (i % 7 == 0) player.step(1.0f / 30);       // about as often as the game's
        mixer.mix_frame(out);
        begun |= std::ranges::any_of(std::views::iota(0, audio::kVoices), [&](int v) { return mixer.allocated(v) && mixer.play_position(v); });
        if (!begun) first += audio::kFramePairs;
        mixed.insert(mixed.end(), out, out + 2 * audio::kFramePairs);
    }
    // How far four seconds behind the seam are off those behind the loop's first sample.
    const auto unlike = [&](uint32_t seam, uint32_t loop, uint32_t from, uint32_t to, int* most) {
        double sum = 0;
        for (uint32_t i = 2 * from; i < 2 * to; ++i) {
            const int off = std::abs(mixed[2 * seam + i] - mixed[2 * loop + i]);
            sum += off;
            if (most) *most = std::max(*most, off);
        }
        return sum / (2 * (to - from));
    };
    int at_most = 0, late = 0;
    const uint32_t seam = first + left;
    const double all = unlike(seam, first + wave.loop_start, 0, more, &at_most);
    unlike(seam, first + wave.loop_start, 2000, more, &late);
    const int at_seam = step_at(mixed, seam - 2, seam + 64), around = step_at(mixed, seam - 32728, seam + 32728);
    int quiet = 0, longest = 0;
    for (uint32_t i = 2 * (seam - 2000); i < 2 * (seam + 2000); i += 2) quiet = mixed[i] || mixed[i + 1] ? 0 : quiet + 1, longest = std::max(longest, quiet);
    std::printf("%s: %.2f s, back by %.2f s; off from the first time by %.3f on average, at most %d, %d from 0.06 s on; steps at the seam at most %d, within a second of it %d; silent there for %d samples; begun at %u\n",
        name, left / 32728.0, turn / 32728.0, all, at_most, late, at_seam, around, longest, first);
    check(all < 1, "behind the seam it is what was heard the first time, so that no sample is missing or too many");
    check(at_seam <= around, "no step at the seam is larger than the music's own around it");
    check(longest < 32, "and it isn't silent there");
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    crt::set_game_float_mode();
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-loop-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        for (int i = 1; i < std::max(argc, 2); ++i) check(listen(files->devices, argc > 1 ? argv[i] : "m_title99"), "the piece is there");
    }
    std::filesystem::remove_all(folder);
    std::printf("%d wrong\n", wrong);
    return wrong != 0;
}
