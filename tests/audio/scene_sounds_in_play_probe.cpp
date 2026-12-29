// The game itself, without a window, and what is heard of its cutscenes: which files the player of streams has open, and when. The arrival, the first Alpha's and the Varia Suit's are seen whole: the first two have music that
// the level's gives way to, the third a long file of its own over it (action 67). After each nothing of its own is heard, and the level's music and surroundings are back. With "skipped" the arrival is
// skipped in the middle, while the ship flies, and the Varia Suit's too, whose file goes on to its end, as nothing in the original ends it. With "passed over" all three are, and nothing of theirs is heard.
// With "others" eight more play, begun by their names. With MSR_TRACE each change is told.
#define FIRST_STEP_OF_PARTS 61
#include "../world/watched_scene.h"
#include "../world/new_item_page.h"

#include <set>

#include "game/sound/game_sounds.h"
#include "game/world/scenario.h"

struct msr::sound::StreamPlayerLook {
    static std::set<std::string> open(const StreamPlayer& of) {
        std::set<std::string> all;
        for (const auto& each : of.m_streams)
            if (of.goes(each) && *each.name.c_str()) all.insert(each.name.c_str());
        return all;
    }
};

namespace {

using Files = std::set<std::string>;

const std::string kWind = "streams/maps/surface_ms01.wav", kCaveAir = "streams/maps/sfc_innercaves_ms01.wav", kRuins = "streams/maps/ruins_ms01.wav";
const std::string kSurface = "streams/music/t_m2_surface_arr1.wav", kLanding = "streams/music/m_movie_ship_landing99.wav", kBefore = "streams/music/m_boss_before99.wav", kFight = "streams/music/m_boss_alpha_mn.wav";
const std::string kLift = "streams/music/ele.wav", kSuit = "streams/maps/cuts_variastream.wav";
const char* const kShipFlies = "cutscenes/planetarrival/cuts_pa_flyloop.wav";
const char* const kSuitScene = "cutscenes/variasuit/takes/01/variasuit01.bmscu";

Files asked;                                         // of the cutscenes' own effects
Files open_now() { return sound::StreamPlayerLook::open(g_sounds->streams()); }
bool only(const Files& these) {
    const Files now = open_now();
    if (now == these) return true;
    for (const std::string& each : now) std::printf("  open: %s\n", each.c_str());
    return false;
}
uint32_t effects_heard() {
    uint32_t count = 0;
    for (const std::string& each : asked) count += sounds_heard_of(StringId(each.c_str()));
    return count;
}
bool take_is(const char* number) {
    const std::string name = g_cutscenes.plays() ? g_cutscenes.take().m_name.c_str() : "";
    return name.size() > 8 && name.substr(name.size() - 8, 2) == number;
}

bool goes_to_suit(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s025_area2b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since > 60 && std::string_view(g_game->m_scenario.c_str()) == "s025_area2b" && !g_game->m_scenario_is_loading;
}

bool arrives(uint32_t since) {
    static uint32_t flies = 0, flew = 0;
    if (since == 600) check(take_is("10") && only({kLanding}), "the arrival has its own music, and the level's surroundings are silent");
    if (g_cutscenes.plays() && sounds_heard_of(StringId(kShipFlies))) flies += !flew, flew = since;
    if (since < 1600) return false;
    std::printf("  the ship is heard to fly until %u\n", flew);
    check(flies && flew < 1230, "the ship is heard to fly until it has landed");
    check(!g_cutscenes.plays() && only({kSurface, kWind}) && asked.size() >= 7 && !effects_heard(), "after it the level's music and surroundings are back, and nothing else is heard");
    const auto& placed = game_entities().m_scenario->m_placed_sounds;
    check(!placed.empty(), "the level has its placed sounds in its list, which a scene steps");
    return true;
}

bool alpha(uint32_t since) {
    if (!since) asked.clear();
    if (since == 1) who().put_at(ground_under(who(), one_called("TG_Intro_Alpha")->place.place()));
    if (since == 250) check(take_is("02") && only({kBefore, kCaveAir}), "the first Alpha's has a piece of its own over the cave's air");
    if (since < 700) return false;
    return check(!g_cutscenes.plays() && only({kFight, kCaveAir}) && asked.size() >= 6 && !effects_heard(), "after it the fight's plays, and nothing else is heard"), true;
}

bool suit(uint32_t since) {
    static bool all_the_while = true, was = false;
    if (!since) asked.clear(), put({-2350, -640, 0}), life().set_life(99, true);
    press(gamepad_source(ControlSettings{}.buttons[3][0]), since > 60 && since < 120 && since % 16 < 8 && one_called("LE_PowerUp_VariaSuite"));
    if (since > 120 && since < 180) push(1, 0);
    if (g_cutscenes.plays() && !take_is("01") && !take_is("05")) was = true, all_the_while &= only({kSuit, kRuins, kLift});
    if (since < 850) return false;
    check(was && all_the_while, "the Varia Suit's has a file of its own, and the level's music and surroundings go on under it");
    return check(!g_cutscenes.plays() && only({kRuins, kLift}) && asked.size() >= 5 && !effects_heard(), "after it only those two are open"), true;
}

bool arrival_skipped(uint32_t since) {
    static uint32_t over = 0;
    if (!since) asked.clear(), script::call("CurrentScenario.LaunchPlanetArrival");
    press(SDL_GAMEPAD_BUTTON_START, since == 820 || since == 821 || since == 840 || since == 841);
    if (since == 838) check(take_is("20") && only({kLanding}) && sounds_heard_of(StringId(kShipFlies)), "seen again the arrival has its music, and the ship is heard to fly");
    if (since > 838 && !over && !g_cutscenes.plays()) over = since;
    if (since < 1000) return false;
    return check(over && over < 880 && only({kSurface, kWind}) && !effects_heard(), "skipped then, all of it ends, and the level's music and surroundings are back"), true;
}

bool suit_skipped(uint32_t since) {
    static uint32_t over = 0;
    static Files before;
    if (since == 30) {
        asked.clear(), before = open_now();
        g_game->m_board.set(StringId("PlayedCutscenes").hash(), StringId(kSuitScene), true);
        script::call("Game.LaunchCutscene", {kSuitScene});
    }
    press(SDL_GAMEPAD_BUTTON_START, since == 80 || since == 81 || since == 100 || since == 101);
    if (since > 100 && !over && !g_cutscenes.plays()) over = since;
    if (since == over + 5 && over) check(over < 140 && open_now().contains(kSuit) && !effects_heard(), "the Varia Suit's, skipped: its effects end, and its long file goes on");
    if (since < 600) return false;
    for (const std::string& each : open_now()) std::printf("  at the end: %s\n", each.c_str());
    return check(over && !open_now().contains(kSuit) && open_now().contains(kRuins), "and it is over by itself"), true;
}

template <int kWhich> bool passed(uint32_t since) {
    static const char* const kNames[] = {"the arrival", "the first Alpha's", "the Varia Suit's"};
    static const Files kNone[] = {{kLanding}, {kBefore}, {kSuit}};
    static bool heard = false;
    if (!since && kWhich == 2) put({-2350, -640, 0}), life().set_life(99, true);
    if (since == 1 && kWhich == 1) who().put_at(ground_under(who(), one_called("TG_Intro_Alpha")->place.place()));
    if (kWhich == 2) press(gamepad_source(ControlSettings{}.buttons[3][0]), since > 60 && since < 120 && since % 16 < 8 && one_called("LE_PowerUp_VariaSuite"));
    if (kWhich == 2 && since > 120 && since < 180) push(1, 0);
    for (const std::string& each : open_now()) heard |= kNone[kWhich].contains(each);
    if (since < (kWhich == 2 ? 450u : 150u)) return false;
    const Files kAfter[] = {{kSurface, kWind}, {kFight, kCaveAir}, {kRuins, kLift}};
    check(!heard && asked.empty() && only(kAfter[kWhich]), std::string(kNames[kWhich]) + ", passed over, isn't heard at all, and what the level has goes on");
    if (kWhich == 2) check(has("ITEM_VARIA_SUIT") > 0, "and she has the suit");
    return true;
}

// After each a piece of music and a sound of the surroundings are open, and no more. But those of the statues that give an ability end the surroundings, which nothing begins again as long as she is where they are the same.
template <int kWhich> bool another(uint32_t since) {
    static const char* const kScenes[][2] = {{"s010_area1", "introteleporterarea01"}, {"s025_area2b", "introgamma"}, {"s028_area2c", "area2cam"}, {"s028_area2c", "energyshield"}, {"s030_area3", "energywave"}, {"s000_surface", "introdnastatue"}, {"s000_surface", "intrometroidlarvasurface"}, {"s000_surface", "scaningpulse"}};
    static uint32_t came = 0, over = 0;
    const std::string level = kScenes[kWhich][0], scene = kScenes[kWhich][1];
    const bool from_statue = scene == "scaningpulse" || scene == "energyshield" || scene == "energywave";
    if (!since && level != g_game->m_scenario.c_str()) g_game->ask_for_scenario(String("c10_samus"), String(level.c_str()), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || level != g_game->m_scenario.c_str() || g_game->m_scenario_is_loading) return false;
    life().set_life(99, true);
    const bool waits = menu().m_state != CIngameMenu::kPlay || menu().m_message.m_is_open;
    const bool page_is_read = new_page_is_read(menu());
    press(SDL_GAMEPAD_BUTTON_EAST, waits && !page_is_read && since % 8 < 4);   // what she met is told, and all waits for the player
    press(SDL_GAMEPAD_BUTTON_SOUTH, page_is_read && since % 8 < 4);   // out of an ability's page
    if (waits && !came) return false;
    if (!came) {
        came = since;
        // Beside the statue, as when she takes the ability: a crossing into its room would begin that one's surroundings.
        if (scene == "energyshield") put({5421, -2200, 0});
        if (scene == "energywave") put({-16500, 8800, 0});
    }
    if (since == came + 100) {
        asked.clear();
        if (from_statue) script::call("CurrentScenario.LaunchSpecialEnergyCutscene");
        else script::call("Game.LaunchCutscene", {("cutscenes/" + scene + "/takes/01/" + scene + "01.bmscu").c_str()});
    }
    if (since > came + 110 && !over && !g_cutscenes.plays()) over = since;
    if (!over || since < over + 150) return false;
    const Files now = open_now();
    const auto of = [&now](const char* folder) { return std::ranges::count_if(now, [folder](const std::string& each) { return each.starts_with(folder); }); };
    if (from_statue) return check(over > came + 150 && !of("streams/maps/") && !effects_heard(), scene + ": after it nothing of its own is heard, nor the surroundings that it ended"), true;
    check(over > came + 150 && now.size() == 2 && of("streams/maps/") == 1 && of("streams/music/") == 1 && !effects_heard(), scene + ": after it only the level's music and surroundings are open");
    return true;
}

const std::vector<Part> kOthers = {{"station", 1700, another<0>}, {"gamma", 1400, another<1>}, {"view", 1200, another<2>}, {"the armor", 1200, another<3>}, {"the burst", 1200, another<4>}, {"seal", 1200, another<5>}, {"larva", 1900, another<6>}, {"pulse", 1200, another<7>}};
const std::vector<Part> kWhole = {{"arrives", 1700, arrives}, {"the Alpha", 900, alpha}, {"to the suit", 900, goes_to_suit}, {"the suit", 900, suit}};
const std::vector<Part> kSkipped = {{"seen first", 1700, [](uint32_t since) { return since > 1600; }}, {"the arrival, skipped", 1100, arrival_skipped}, {"to the suit", 900, goes_to_suit}, {"the suit, skipped", 900, suit_skipped}};
const std::vector<Part> kPassed = {{"the arrival", 900, passed<0>}, {"the Alpha", 900, passed<1>}, {"to the suit", 900, goes_to_suit}, {"the suit", 900, passed<2>}};
const std::vector<Part>* now_parts = &kWhole;
const std::vector<Part>& parts() { return *now_parts; }

void each_step() {
    static std::string before;
    if (!std::getenv("MSR_TRACE")) return;
    std::string now = g_cutscenes.plays() ? g_cutscenes.take().m_name.c_str() : "no scene";
    for (const std::string& each : open_now()) now += " | " + each;
    if (now != before) std::printf("  %s\n", now.c_str()), before = now;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view how = argc > 1 ? argv[1] : "";
    on_sound_asked = [](const sound::Effect& what, const Vector3*, float, float) {
        if (std::string_view(what.file.c_str()).starts_with("cutscenes/")) asked.insert(what.file.c_str());
    };
    if (how == "skipped") now_parts = &kSkipped;
    if (how == "others") now_parts = &kOthers, g_passed_over[0] = "cutscenes/planetarrival/";
    if (how == "passed-over") {
        now_parts = &kPassed;
        size_t at = 0;
        for (const char* const each : {"cutscenes/planetarrival/", "cutscenes/introalpha/", "cutscenes/variasuit/"}) g_passed_over[at++] = each;
    }
    return play("scene-sounds-in-play", how == "others" ? 9900 : 7500, how == "others" ? 1 + 8 : how == "skipped" ? 1 + 4 : how == "passed-over" ? 1 + 4 : 1 + 8);
}
