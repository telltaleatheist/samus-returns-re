// The game itself, without a window, in the first two levels, and which of its voices the low-pass is over: none on land, in a pool the effects' and the surroundings' within 0.2 seconds, but neither the music's nor
// the pause menu's. As the ball it is so wherever the water is, and in lava less so. It ends as she comes out, as another level comes, and as she dies. What no device plays is mixed all the same.
// With MSR_TRACE each step is told. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/system/close_request.h"

using namespace msr;
using namespace msr::game;

// How many voices of each group are heard, and how many of them the low-pass is over, with the two numbers that the last of those was given.
struct Voices {
    int heard[sound::kGroups] = {}, filtered[sound::kGroups] = {};
    int numbers[2] = {0, 0};
    void add(size_t group, const sound::HeardVoice& voice) {
        ++heard[group];
        if (voice.filtered) ++filtered[group], numbers[0] = voice.filter[0], numbers[1] = voice.filter[1];
    }
};
struct msr::sound::StreamPlayerLook {
    static void add(const StreamPlayer& of, Voices& to) {
        for (const auto& stream : of.m_streams)
            for (const HeardVoice& voice : stream.voices)
                if (stream.group < kGroups && voice.voice >= 0) to.add(stream.group, voice);
    }
};
struct msr::sound::SoundPlayerLook {
    static Voices all(const SoundPlayer& of) {
        Voices out;
        for (const SoundPlayer::Sound* const each : of.m_heard) out.add(each->group, of.m_voices[size_t(each->voice)]);
        StreamPlayerLook::add(of.streams(), out);
        return out;
    }
};

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 3000;
constexpr int kOpen = sound::kUnfiltered, kWater = 1550, kLava = 1900;     // hertz: CTunableTriggerComponent
constexpr Vector3 kPool{-3102, -8530, 0}, kLand{6450, 6200, 0}, kShallow{6802, 5900, 0}, kInLava{-8480, 1827, 0};
int right = 0, wrong = 0;
Vector3 stood{0, 0, 0};
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

CEntity& who() { return *game_entities().m_player.get(); }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
int hertz() { return g_sounds->muffling(sound::kEffects); }
Voices voices() { return sound::SoundPlayerLook::all(*g_sounds); }
void put(const Vector3& at, bool on_ground = true) {
    who().put_at(on_ground ? ground_under(who(), at) : at);
    dynamic_cast<CMovementComponent*>(who().way(Way::kMovement))->set_speed({0, 0, 0});
}
void hold(uint64_t key, uint32_t since, uint32_t steps, float how_much = 1) {
    InputListener& pad = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    if (since == 0) pad.take({key, InputEvent::kPressed, 0.0f, how_much});
    if (since < steps) pad.take({key, InputEvent::kHeld, 0.0f, how_much});
    if (since == steps) pad.take({key, InputEvent::kReleased, 0.0f, 0.0f});
}
void has(const char* item) { script::call("Game.SetItemAmount", {"Samus", item, 1.0f}); }
void press_start(bool down) {
    SDL_Event key{};
    key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    key.key.scancode = SDL_SCANCODE_RETURN, key.key.down = down;
    SDL_PushEvent(&key);
}
bool is_in(int32_t state) {
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    return menu && menu->m_state == state && !menu->m_is_changing;
}

// From the step in which the filter moves until it is there, and whether it only ever went that way.
struct Slide {
    int from = 0, last = 0;
    uint32_t steps = 0;
    bool straight = true;
    void begin() { *this = {hertz(), hertz(), 0, true}; }
    bool goes_to(int to) {
        const int now = hertz();
        if (now != from) ++steps, straight &= to < from ? now < last : now > last;
        last = now;
        return now == to;
    }
    std::string said() const { return std::to_string(steps) + " steps"; }
    bool in_time() const { return straight && steps >= 6 && steps <= 7; }    // 0.2 seconds are 6
} way;

// What of the voices was seen since the part began.
struct Seen {
    bool effect = false, effect_open = false, around = false, around_open = false, music = false, other = false, menu = false;
    int numbers[2] = {0, 0};
    void look() {
        const Voices now = voices();
        effect |= now.filtered[sound::kEffects] > 0, effect_open |= now.heard[sound::kEffects] > now.filtered[sound::kEffects];
        around |= now.filtered[sound::kSurroundings] > 0, around_open |= now.heard[sound::kSurroundings] > now.filtered[sound::kSurroundings];
        music |= now.heard[sound::kMusic] > 0, menu |= now.heard[sound::kMenus] > 0;
        other |= now.filtered[sound::kMusic] + now.filtered[sound::kMenus] > 0;
        if (now.numbers[0]) numbers[0] = now.numbers[0], numbers[1] = now.numbers[1];
    }
} seen;

struct Part {
    const char* name;
    std::function<void(uint32_t)> each;              // in each of its steps, from 0
    std::function<bool(uint32_t)> until;
    std::function<void()> then;
};
const auto nothing = [](uint32_t) {};
std::function<bool(uint32_t)> steps(uint32_t count) { return [count](uint32_t since) { return since == count; }; }
std::function<void(uint32_t)> shoots(uint32_t from) { return [from](uint32_t since) { if (since >= from) hold(kInputY, (since - from) % 20, 2), seen.look(); }; }

const std::vector<Part> kParts = {
    {"on land", [](uint32_t since) { if (since == 0) stood = who().place.place(); shoots(10)(since); }, steps(50), [] {
        check(hertz() == kOpen && seen.effect_open && !seen.effect && !seen.around && !seen.other, "on land no voice has a low-pass");
        check(seen.around_open && seen.music, "and the surroundings and the music are heard");
    }},
    {"into the pool", [](uint32_t since) { if (since == 0) way.begin(); put(kPool, false); }, [](uint32_t) { return way.goes_to(kWater); }, [] {
        check(g_game->m_ears_are_under && way.in_time(), "with her ears under, the low-pass comes down to 1,550 hertz in " + way.said());
    }},
    {"in the pool", [](uint32_t since) { if (since == 0) seen = {}; put(kPool, false), shoots(5)(since); }, steps(50), [] {
        std::printf("  a voice's two numbers: %d %d\n", seen.numbers[0], seen.numbers[1]);
        check(hertz() == kWater && seen.effect, "her shots are heard through it");
        check(seen.around && !seen.around_open, "and so are the surroundings");
        check(seen.music && !seen.other, "but not the music");
        check(seen.numbers[0] > 0 && std::abs(seen.numbers[0] + seen.numbers[1] - 32768) <= 1, "its two numbers make one");
    }},
    {"START", [](uint32_t since) { if (since == 0) seen = {}, press_start(true); if (since == 4) press_start(false); seen.look(); }, [](uint32_t) { return is_in(CIngameMenu::kPause); }, [] {}},
    {"paused", [](uint32_t) { seen.look(); }, steps(20), [] { check(seen.menu && !seen.other && hertz() == kWater, "the pause menu is heard as ever, and the low-pass stays"); }},
    {"START again", [](uint32_t since) { if (since == 0) press_start(true); if (since == 4) press_start(false); }, [](uint32_t) { return is_in(CIngameMenu::kPlay); }, [] { check(hertz() == kWater, "and is there after it"); }},
    {"out of it", [](uint32_t since) { if (since == 0) put(stood), way.begin(); }, [](uint32_t) { return way.goes_to(kOpen); }, [] {
        check(way.in_time(), "out of the water it is gone in " + way.said());
    }},
    {"on land again", [](uint32_t since) { if (since == 0) seen = {}, has("ITEM_MORPH_BALL"); shoots(5)(since); }, steps(50), [] {
        check(seen.effect_open && !seen.effect && !seen.around, "and no voice has it");
    }},
    {"into the pool again", [](uint32_t) { put(kPool, false); }, [](uint32_t) { return hertz() == kWater; }, [] {}},
    {"another level", [](uint32_t since) {
        if (since == 0) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("ST_Teleporter_01_01"), StringId("samus"), 0, String(""), String(""));
    }, [](uint32_t since) {
        const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
        return since > 100 && level && std::string_view(level->m_name.c_str()) == "s010_area1" && g_game->m_mode->m_name == "INGAME" && game_entities().m_player.get();
    }, [] { check(hertz() == kOpen, "another level begins without it"); }},
    {"the ball", [](uint32_t since) {
        for (const uint64_t key : {kInputStickY, kInputStickYFull})
            for (const uint32_t from : {0u, 12u})
                if (since >= from && since < from + 6) hold(key, since - from, 4, -1);
    }, [](uint32_t since) { return since > 30 && is_ball(); }, [] { check(hertz() == kOpen, "as the ball on land there is none"); }},
    {"the ball in shallow water", [](uint32_t since) { if (since == 0) put(kShallow), way.begin(); }, [](uint32_t) { return way.goes_to(kWater); }, [] { check(way.in_time() && !g_game->m_ears_are_under, "in water that doesn't reach her ears there is, in " + way.said()); }},
    {"the ball out of it", [](uint32_t since) { if (since == 0) put(kLand), way.begin(); }, [](uint32_t) { return way.goes_to(kOpen); }, [] { check(way.in_time(), "and out of it not"); }},
    {"into the lava", [](uint32_t since) { if (since == 0) has("ITEM_VARIA_SUIT"), has("ITEM_GRAVITY_SUIT"), way.begin(); put(kInLava, false); }, [](uint32_t) { return way.goes_to(kLava); }, [] {
        check(way.in_time(), "in lava it comes down to 1,900 hertz in " + way.said());
    }},
    {"her end", [](uint32_t since) { if (since == 0) way.begin(), dynamic_cast<CLifeComponent*>(who().way(Way::kLife))->die(true, false); }, [](uint32_t) { return way.goes_to(kOpen); }, [] {
        check(way.steps == 1, "as she dies it is gone at once");
    }},
};

void at_step(uint32_t frame) {
    if (frame == kAsk) {
        g_game->begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        g_game->ask_for_mode(String("INGAME"));
        g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        g_game->m_skip_recovery_once = true;         // the game would restart first
    }
    static size_t part = 0;
    static uint32_t since = 0;
    if (frame < kPut || part == kParts.size()) return;
    const Part& now = kParts[part];
    if (std::getenv("MSR_TRACE")) { const Vector3 at = game_entities().m_player.get() ? who().place.place() : Vector3{}; std::printf("  %u %s %u: %d hertz, she %.0f %.0f, chest %d ears %d\n", frame, now.name, since, hertz(), double(at.x), double(at.y), g_game->m_chest_is_under, g_game->m_ears_are_under); }
    if (since > 0 && now.until(since)) {
        std::printf("  %s: %u steps, %d hertz\n", now.name, since, hertz());
        now.then();
        since = 0;
        if (++part == kParts.size()) return request_close();
    }
    if (game_entities().m_player.get() || since > 0) kParts[part].each(since);
    ++since;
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-under-water-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        for (const char* const hint : {SDL_HINT_JOYSTICK_HIDAPI, SDL_HINT_JOYSTICK_MFI, SDL_HINT_JOYSTICK_IOKIT}) SDL_SetHint(hint, "0");   // none of the ones on the desk
        PcInput input{ControlSettings{}};
        if (!input.start()) return std::fprintf(stderr, "SDL has no input: %s\n", SDL_GetError()), 1;
        MadeUpInput made_up{{}};
        run_game(kFrames, input, *files, nullptr, &made_up);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 18;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
