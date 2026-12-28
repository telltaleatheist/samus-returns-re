// The game itself without a window, in the first level, and what it mixes, which no device plays: Samus's shots, what they strike, her charge and her jump are heard as they are asked for, the ball as it rolls and
// jumps, and a bomb as it goes off. The dump is MSR_DUMP's; saves go into a folder made for this. With MSR_WAV, a file outside the repository, all that is mixed is written there.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/movement.h"
#include "game/world/surrounding_sounds.h"
#include "platform/audio/step_sound.h"
#include "platform/clock/step_pacer.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr double kStep = audio::kDspRate / double(kStepsPerSecond);
constexpr uint32_t kAsk = 60, kStart = 520, kFrames = 1800;               // she can't be steered before that
constexpr Vector3 kQuiet{9950, -3973, 0};             // a passage of the first level, away from the ship
int right = 0, wrong = 0;
std::vector<int16_t> mixed;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
}

CEntity& who() { return *game_entities().m_player.get(); }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
InputListener& pad() { return dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener; }
void hold(uint64_t key, uint32_t since, uint32_t steps, float how_much = 1) {
    if (since == 0) pad().take({key, InputEvent::kPressed, 0.0f, how_much});
    if (since < steps) pad().take({key, InputEvent::kHeld, 0.0f, how_much});
    if (since == steps) pad().take({key, InputEvent::kReleased, 0.0f, 0.0f});
}
void push(uint64_t axis, uint64_t full, uint32_t since, uint32_t steps, float way) { hold(axis, since, steps, way), hold(full, since, steps, way); }

uint32_t heard_of(const char* one, const char* other = nullptr) { return sounds_heard_of(StringId(one)) + (other ? sounds_heard_of(StringId(other)) : 0); }

bool charge_is_heard() { return sounds_heard_of(dynamic_cast<CGunComponent*>(who().way(Way::kGun))->in_use()->m_charge_sound) == 1; }

// The loudest sample since `at`, a place in what is mixed.
int loudest_since(size_t at) {
    int most = 0;
    for (size_t i = at; i < mixed.size(); ++i) most = std::max(most, std::abs(int(mixed[i])));
    return most;
}

// A creature that walks there is heard too, quieter than what is waited for.
struct Heard {
    size_t place = 0;
    int before = 0;                                  // the loudest of the two steps before
    void begin() { place = mixed.size(), before = loudest_since(place - size_t(4 * kStep)); }
    bool comes(int least) const { return before < least && loudest_since(place) > least; }
} heard;

void at_step(uint32_t frame) {
    if (frame == kAsk) {
        GameObject& game = *g_game;
        stop_music(sound::kAllMusic, sound::kStopClears | sound::kNorWaiting, 1);   // as the menu does it
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kStart || !game_entities().m_player.get()) return;
    uint32_t t = frame - kStart;
    if (const char* const music = std::getenv("MSR_MUSIC"); music && t == 0) play_music(music, sound::kScript, sound::kForgets);   // for a look: the effects under a piece
    static bool rolled = false, jumped = false, on_door = false, burst = false;
    if (std::getenv("MSR_TRACE")) std::printf("%u: %s heard %zu loudest %d\n", t, is_ball() ? "ball" : "samus", g_sounds->heard(), loudest_since(mixed.size() - std::min(mixed.size(), size_t(2 * kStep))));
    if (t == 0 && !std::getenv("MSR_MUSIC")) g_music->enable(false), turn_surrounding_sounds(false);   // the level's own are louder than what is waited for
    if (t == 0) who().put_at({kQuiet.x, kQuiet.y, who().place.place().z}), script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
    if (t < 30) return;                              // she lands, which is heard too
    t -= 30;
    if (t == 60) heard.begin();
    if (t >= 60 && t < 70) hold(kInputY, t - 60, 2);
    if (t == 66) check(heard.comes(10000), "Samus's shot is heard");
    if (t >= 60 && t < 90) on_door |= heard_of("weapons/singleshot_shieldimpact_01.wav", "weapons/singleshot_shieldimpact_02.wav") + heard_of("weapons/singleshot_shieldimpact_03.wav") > 0;
    if (t == 90) check(on_door, "and the door that keeps it off");
    // With the Charge Beam what goes on is the charge, until the button is let go. Then a missile, with R held.
    if (t == 80) script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_CHARGE_BEAM", 1.0f}), script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_MISSILE_MAX", 5.0f}), script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_MISSILE_CURRENT", 5.0f});
    if (t >= 90 && t < 135) hold(kInputY, t - 90, 40);
    if (t == 115) heard.begin();
    if (t == 128) check(charge_is_heard() && loudest_since(heard.place) > 1000, "her charge is heard");
    if (t == 129) heard.begin();
    if (t == 134) check(heard.comes(12000), "and what she fires with it");
    if (t >= 180 && t < 200) hold(kInputR, t - 180, 15);
    if (t == 184) check(!charge_is_heard(), "but not any more once it is fired"), heard.begin();
    if (t >= 185 && t < 195) hold(kInputY, t - 185, 2);
    if (t == 190) check(heard.comes(10000), "and a missile");
    if (t >= 185 && t < 220) burst |= heard_of("weapons/rocket_hit_01.wav", "weapons/rocket_hit_02.wav") + heard_of("weapons/rocket_hit_03.wav") > 0;
    if (t == 219) check(burst, "and that one as it bursts");
    if (t < 220) return;
    t -= 120;
    if (t == 120) heard.begin();
    if (t >= 120 && t < 150) hold(kInputB, t - 120, 12);
    if (t == 126) check(heard.comes(3000), "and her jump");
    // Down twice, and she is the ball.
    if (t >= 200 && t < 206) push(kInputStickY, kInputStickYFull, t - 200, 4, -1);
    if (t >= 212 && t < 218) push(kInputStickY, kInputStickYFull, t - 212, 4, -1);
    if (t == 236) script::call("Game.SetItemAmount", {"morphball", "ITEM_SPRING_BALL", 1.0f}), script::call("Game.SetItemAmount", {"morphball", "ITEM_WEAPON_BOMB", 1.0f});
    if (t == 240) check(is_ball() && !heard_of("actors/morphball/loop_morphball.wav"), "the ball is silent as it lies");
    if (t >= 240 && t < 262) push(kInputStickX, kInputStickXFull, t - 240, 20, -1);
    if (t > 240 && t < 262) rolled |= heard_of("actors/morphball/loop_morphball.wav") == 1;
    if (t == 262) check(rolled, "it is heard as it rolls");
    if (t == 310) check(!heard_of("actors/morphball/loop_morphball.wav"), "and not any more once it stands");
    if (t >= 320 && t < 340) hold(kInputB, t - 320, 10);
    if (t > 320 && t < 330) jumped |= heard_of("actors/morphball/mball_jump_01.wav", "actors/morphball/mball_jump_02.wav") == 1;
    if (t == 330) check(jumped, "its jump is heard");
    if (t >= 400 && t < 410) hold(kInputY, t - 400, 2);
    if (t == 415) heard.begin();
    if (t == 435) check(heard.comes(15000), "and the bomb as it goes off");
}

void write_wav(const char* path) {
    std::ofstream out(path, std::ios::binary);
    const auto word = [&](uint32_t value, int bytes) { out.write(reinterpret_cast<const char*>(&value), bytes); };
    const auto size = uint32_t(mixed.size() * 2);
    out << "RIFF", word(36 + size, 4), out << "WAVEfmt ", word(16, 4), word(1, 2), word(2, 2), word(32728, 4), word(32728 * 4, 4), word(4, 2), word(16, 2);
    out << "data", word(size, 4), out.write(reinterpret_cast<const char*>(mixed.data()), size);
}

}  // namespace

// The run asks this one each step what is pressed; here it presses by itself.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-samus-heard-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput made_up{{}};
        audio::on_mixed = [](const int16_t* samples, uint32_t pairs) { mixed.insert(mixed.end(), samples, samples + 2 * pairs); };
        run_game(kFrames, input, *files, nullptr, &made_up);
        audio::on_mixed = nullptr;
    }
    std::filesystem::remove_all(folder);
    const auto held = std::ranges::count_if(mixed, [](int16_t one) { return one == 32767 || one == -32768; });
    std::printf("%td samples go past 16 bits\n", held);
    check(held < 300, "hardly anything is louder than a sample can be");   // docs/audio.md, "The rear"
    if (const char* const path = std::getenv("MSR_WAV")) write_wav(path);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 15 || wrong) std::fprintf(stderr, "%d right, %d wrong\n", right, wrong);
    return right == 15 && !wrong ? 0 : 1;
}
