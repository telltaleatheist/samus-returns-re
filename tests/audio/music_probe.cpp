// Our streams and the keeper of the music on what tests/audio/music.py sends, as in sound_player_probe.cpp. No sound device is opened.
#include <iostream>

#include "crt/arm_float.h"
#include "game/sound/music_keeper.h"
#include "player_look.h"
#ifdef MSR_WITH_LEVEL
#include "level_music_look.h"
#else
namespace {
void begin_with(SoundPlayer&, MusicKeeper&, Fight&) {}
bool call_of_level(const std::string&) { return false; }
void show_level() {}
}  // namespace
#endif

namespace {

uint32_t crc_of(data::Bytes bytes) {
    uint32_t value = ~0u;
    for (const uint8_t each : bytes) {
        value ^= each;
        for (int i = 0; i < 8; ++i) value = value >> 1 ^ (value & 1 ? 0xEDB88320u : 0);
    }
    return ~value;
}
const char* named(const StringId& name) { return *name.c_str() ? name.c_str() : "-"; }
void is_over(const char* file) { std::printf("over %s\n", file); }

}  // namespace

struct msr::sound::StreamPlayerLook {
    static void all(const StreamPlayer& of) {
        for (const auto& each : of.m_streams) {
            std::printf("stream %d%d %s %u at %d %d %d %u %u to %d %x", of.goes(each), each.begins, named(each.name), each.group, each.playing, each.reading, each.giving, each.given,
                each.read, each.repeats, uint32_t(each.start));
            say(each.volume, each.to, each.time, each.seconds, each.from, each.wait);
            std::printf(" asks %d", each.asks);
            for (const auto& asked : each.asked)
                if (asked.what != StreamPlayer::Ask::kNothing) std::printf(" %d:%d:%x", int(asked.what), asked.repeats, std::bit_cast<uint32_t>(asked.wait));
            std::printf("\n");
            for (size_t side = 0; side < 2; ++side) {
                const HeardVoice& voice = each.voices[side];
                std::printf("side");
                for (const uint32_t held : each.held[side]) std::printf(" %x", held);
                if (voice.voice < 0) {
                    std::printf("\n");
                    continue;
                }
                std::printf(" state %d", int(of.m_mixer.state(voice.voice)));
                say(voice.heard_volume, voice.heard_pitch, voice.left, voice.right);
                if (voice.filtered) std::printf(" %d %d", voice.filter[0], voice.filter[1]);
                const WaveFile& wave = each.file->wave;
                for (int i = 0; i < StreamPlayer::kBuffers; ++i) {
                    if (!(each.held[side][i] & StreamPlayer::kGiven) || each.held[side][i] & StreamPlayer::kPlayed) continue;
                    const size_t size = bytes_of_samples(wave.format, each.held[side][i] & 0xFFFFFF);
                    const auto* context = each.context[side][i];
                    std::printf(" %x:%d", crc_of({wave.channels[side].samples + bytes_of_samples(wave.format, each.first[i]), size}),
                        !context ? 0 : context == &wave.channels[side].start ? 1 : 2);
                }
                std::printf("\n");
            }
        }
        std::printf("held %x states", of.m_held);
        for (const auto& each : of.m_states) std::printf(" %zu:%d", each.stream, int(each.state));
        std::printf(" most");
        for (uint32_t i = 0; i < kGroups; ++i) std::printf(" %u", of.m_groups.streams_at_once(Group(i)));
        std::printf("\n");
    }
    static void statuses(const StreamPlayer& of) {
        std::printf("statuses");
        for (const auto& each : of.m_streams)
            for (const auto& side : each.status) {
                std::printf(" ");
                for (const auto status : side) std::printf("%d", int(status) + 1);
            }
        std::printf("\n");
    }
};

struct msr::sound::MusicKeeperLook {
    static bool loads(const MusicKeeper& of) { return of.m_loads; }
    static void piece(const Piece& of) {
        std::printf(" %s %d %u %u %x %d", named(of.file), of.repeats, of.importance, of.change, uint32_t(of.from), of.follows_volume);
        say(of.volume, of.fade_out, of.fade_in, of.surroundings);
    }
    static void all(const MusicKeeper& of) {
        std::printf("keeper %d%d", of.m_enabled, of.m_volume_is_kept);
        say(of.m_volume);
        for (const auto& place : of.m_places) {
            std::printf("\nplace");
            piece(place.now);
            for (const Piece& each : place.waiting) std::printf(" waits"), piece(each);
        }
        std::printf("\ndefined");
        for (const auto& each : of.m_defined) {
            std::printf(" %s %s %d %d %d", each.name.c_str(), each.file.c_str(), each.place, each.repeats, each.crosses);
            say(each.fade_in, each.fade_out, each.volume, each.surroundings);
        }
        std::printf("\n");
    }
};

struct msr::sound::MusicStatesLook {
    static void all(const MusicStates& of, bool loads) {
        std::printf("goes on %d %d in play %d %d before %d asked %d", int(of.m_mode), int(of.m_next_mode), int(of.m_state), int(of.m_next_state), int(of.m_state_before), int(of.m_asked));
        say(of.m_in, of.m_waited);
        std::printf(" kept %d loads %d\n", of.m_is_kept, loads);
    }
    static void fights(const MusicStates& of) {
        for (const auto& each : of.m_pieces) {
            std::printf("fight %d %s %s %s %d %s %d %d", int(each.state), each.boss.c_str(), each.group.c_str(), each.level.c_str(), each.place, named(each.file), each.repeats, each.crosses);
            say(each.fade_in, each.fade_out, each.volume, each.surroundings);
            for (const auto& [next, seconds] : each.fades) std::printf(" %d", int(next)), say(seconds);
            std::printf("\n");
        }
    }
};

int main() {
    crt::set_game_float_mode();
    file::Registry devices;
    devices.add(std::make_unique<DrawnFiles>("rom"));
    audio::Mixer mixer;
    auto player = std::make_unique<SoundPlayer>(mixer);
    StreamPlayer& streams = player->streams();
    streams.take_files(&devices);
    MusicKeeper keeper(*player);
    Fight fight;
    keeper.states().fight = [&fight] { return fight; };
    begin_with(*player, keeper, fight);
    for (std::string line; std::getline(std::cin, line);) {
        g_line = std::istringstream(line);
        const std::string what = word();
        const auto name = [] { return StringId(word().c_str()); };
        uint32_t answer = 0;
        if (call_of_level(what)) {
        } else if (what == "file") {
            const std::string of = word();
            g_files[of] = bytes();
        } else if (what == "limits") {
            const auto file = bytes();
            player->start(file);
        } else if (what == "pieces") {
            const auto file = bytes();
            keeper.read(file);
            MusicStatesLook::fights(keeper.states());
        } else if (what == "begin") {
            const auto group = Group(number());
            const StringId file = name();
            StreamStart how;
            how.repeats = int32_t(number());
            how.volume = real(), how.fade_in = real(), how.wait = real();
            how.from = int32_t(number());
            answer = streams.begin(group, file, how);
        } else if (what == "there") {
            answer = streams.is_there(name());
        } else if (what == "count") {
            answer = streams.count(number());
        } else if (what == "sample") {
            answer = uint32_t(streams.sample_of(name()));
        } else if (what == "stop") {
            streams.stop(name());
        } else if (what == "fade") {
            const StringId file = name();
            const float seconds = real();
            streams.fade(file, seconds, real());
        } else if (what == "fade_groups") {
            const uint32_t groups = number();
            const float seconds = real(), volume = real();
            streams.fade_groups(groups, seconds, volume, number() != 0);
        } else if (what == "end_group") {
            const auto group = Group(number());
            streams.end_group(group, real());
        } else if (what == "pause") {
            streams.pause(name());
        } else if (what == "pause_group") {
            streams.pause_group(Group(number()));
        } else if (what == "go_on") {
            streams.go_on(Group(number()));
        } else if (what == "hold_group") {
            const auto group = Group(number());
            streams.hold_group(group, number() != 0);
        } else if (what == "group") {
            const auto group = Group(number());
            const float volume = real();
            player->set_group_volume(group, volume, real());
        } else if (what == "muffle") {
            const auto hertz = int32_t(number());
            player->muffle(hertz, real());
        } else if (what == "goes") {
            player->m_goes_on = number() != 0;
        } else if (what == "step") {
            player->step(real());
        } else if (what == "frame") {
            player->frame(real());
        } else if (what == "play") {
            const StringId of = name();
            const uint32_t importance = number(), way = number();
            const float out = real(), in = real();
            const uint32_t change = number();
            keeper.play(of, importance, way, out, in, change, int32_t(number()));
        } else if (what == "play_piece") {
            const size_t place = number();
            Piece piece;
            piece.file = name();
            piece.importance = number(), piece.repeats = int32_t(number());
            piece.volume = real(), piece.fade_out = real(), piece.fade_in = real();
            piece.change = number(), piece.from = int32_t(number());
            piece.surroundings = real(), piece.follows_volume = number() != 0;
            if (number()) piece.when_over = is_over;
            keeper.play(place, piece, number());
        } else if (what == "stop_music") {
            const uint32_t importances = number(), how = number();
            keeper.stop(importances, how, real());
        } else if (what == "step_music") {
            keeper.step(real());
        } else if (what == "volume") {
            keeper.set_volume(real());
        } else if (what == "fight") {
            const auto of = [] { const std::string said = word(); return StringId(said == "-" ? "" : said.c_str()); };
            fight.boss = of(), fight.group = of(), fight.level = of();
        } else if (what == "her_end") {
            fight.is_her_end = number() != 0;
        } else if (what == "mode") {
            keeper.states().set_mode(MusicMode(number()));
        } else if (what == "ask") {
            const auto state = MusicState(number());
            const float in = real();
            keeper.states().ask(state, in, number() != 0);
        } else if (what == "begin_level") {
            keeper.states().begin_level();
        } else if (what == "keep") {
            keeper.states().m_is_kept = number() != 0;
        } else if (what == "load") {
            keeper.load(number() != 0);
        } else if (what == "plays") {
            const StringId of = name();
            answer = keeper.plays(of, number());
        } else if (what == "enable") {
            keeper.enable(number() != 0);
        } else if (what == "volume_of") {
            answer = std::bit_cast<uint32_t>(keeper.volume_of(name()));
        } else if (what == "mix") {
            for (uint32_t frames = number(); frames; --frames) {
                int16_t out[2 * audio::kFramePairs];
                mixer.mix_frame(out);
            }
            StreamPlayerLook::statuses(streams);
        } else {
            return 1;
        }
        std::printf("answer %x\n", answer);
        show_level();
        StreamPlayerLook::all(streams);
        MusicKeeperLook::all(keeper);
        MusicStatesLook::all(keeper.states(), MusicKeeperLook::loads(keeper));
        SoundPlayerLook::all(*player);
        std::puts(".");
        std::fflush(stdout);
    }
}
