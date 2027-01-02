// A new game by buttons alone: a made-up gamepad's A leads from the title to an empty file, through the story's ten pages and into the first level, whose own scripts run to their ends, its cutscene
// passed over; then the stick has Samus walk there, and back onto her ship, which fills up her energy and missiles,
// and asks whether to save: A says yes. The new game is saved, and again at the ship, into a folder of the test's own. Then the test has her saved at the start point farthest from the ship, with energy and items of its own, and the
// program is started afresh on that folder: A leads to the file, and on with it, and she stands there with all of that, on a save station, which lets her go once the music of her arrival would be over.
// She walks off it and back on, and it saves. A third start leads there again, with what she had then; the test puts her beside a place that fills up
// missiles, and beside one that fills up energy, and she uses both. At a fourth a new game is begun over it: the title asks twice, and
// the old save is set aside. How far each area ever was stays, and all else is as in the first new game's own save, which was kept beside the folder. A fifth start goes on with the new game and has that as well. The dump is MSR_DUMP's; the folder is made for this.
// With MSR_PICTURES, a folder, pictures are saved there: new_game, as the first level is there, ship_use, as the ship fills her up, ship_asks, gone_on, as she waits on the station, station_saves, and refill_0 and refill_1, as each place fills her up.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>

#include <unistd.h>

#include "check.h"
#include "app/run_game.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/data/file_reader.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/menus/file_summary.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/reflection/class.h"
#include "game/tunables/balance_file.h"
#include "game/script/report.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/fx_component.h"
#include "game/world/movement.h"
#include "game/world/recharge_components.h"
#include "game/world/save_station_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/grab_component.h"
#include "game/world/ship_recharge_component.h"
#include "game/world/smart_object.h"
#include "game/world/sound_there.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/system/close_request.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSteps = 1400, kEvery = 8, kSettles = 60, kWalks = 18, kUses = 450;

int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::set<int32_t> seen;                 // the menu's states
std::set<int32_t> pages;                // the story's
uint32_t level_since = 0;
std::set<std::string> fell_over;              // which they were
int failed = 0, waits_for_cutscene = 0;    // scripts' calls that ended with an error or weren't made; steps in the level while a cutscene plays
float x_before = 0;
std::set<uint32_t> used;                // the states that the ship's usable part was in since she came back
uint32_t filled_since = 0, over_since = 0;
std::vector<std::string> windows;       // the function for no of each that the ship brought
int saves_before = 0;                   // that began before the question was answered
bool stood_still = true;
const char* const pictures = std::getenv("MSR_PICTURES");
std::filesystem::path folder;           // the saves'
std::string later_place;                // the start point of the last save
bool goes_on = false, again = false, starts_over = false, is_last = false;   // the second start of the program, the third, the fourth and the fifth
constexpr int32_t kSteps1 = 7;          // of Area 1's progress, the old game's: half of them, so two of its image's quarters
const StringId kProgress("GAME_PROGRESS"), kArea1Progress("s010_area1_PROGRESS"), kGifts("GIFT_BAGS"), kMetroids("ITEM_METROID_COUNT"), kInventory("PLAYER_INVENTORY"), kGame("GAME");
int32_t progress_of(Blackboard& board) {
    int32_t steps = 0;
    if (board.has_section(kProgress.hash())) board.get(kProgress.hash(), kArea1Progress, &steps);
    return steps;
}
constexpr float kEnergy = 57, kMissiles = 11, kEnergyAtStation = 41, kMissilesAtStation = 7;
const StringId kMissilesNow("ITEM_WEAPON_MISSILE_CURRENT"), kMorphBall("ITEM_MORPH_BALL");

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) std::fprintf(stderr, "WRONG: %s\n", what.c_str());
}

// Whether a thing holds her now, and she it.
bool is_held(const CEntity& samus, const CEntity& by) {
    const CGrabComponent *const hers = grab_of(samus), *const its = grab_of(by);
    return hers && its && hers->is_in_grab() && its->is_in_grab() && hers->m_target.get() == &by;
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) one.settings.changed = ~0u, renderer.draw(one.settings, one.draw);
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

struct Kept {
    Blackboard all, profile;            // what the save has, and what the file has of the game
    std::string start;
    FileSummary shown;
    bool is_whole = false, is_game = false;
};

// The save in one of the folders, as the title would read it.
void read_kept(const std::string& name, Kept& kept) {
    const auto saves = open_save_files(folder.string() + "/");
    const auto read = [](const std::vector<uint8_t>& bytes) {
        Blackboard scratch;
        data::FileReader from(bytes);
        return scratch.read(from);
    };
    std::vector<std::string> names;
    for (const auto& each : std::filesystem::directory_iterator(folder / name))
        if (each.path().filename() != file::SaveKeeper::kProof) names.push_back(each.path().filename().string());
    file::SaveKeeper::Files written;
    bool damaged = false;
    kept.is_whole = file::SaveKeeper(*saves, read).read(name, names, &written, &damaged) == file::SaveKeeper::Which::kLast && written.size() > 1 && !damaged;
    for (const auto& [file, bytes] : written) {
        data::FileReader from(bytes);
        (file == "pkprfl.bmssv" ? kept.profile : kept.all).read(from);
    }
    String start("");
    kept.all.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
    kept.start = start.c_str();
    kept.is_game = summarize(kept.profile, kept.all, kept.shown);
}

// Beside the folder: the save that a new game in an empty file begins with.
std::filesystem::path first_folder() { return folder.string() + ".first"; }

// All of a save but how far each area ever was: each value's bytes by its section and its name. Whether amiibo are unlocked comes from the file's settings, which have it once a game was saved there; false is as good as nothing.
std::map<std::pair<uint32_t, uint32_t>, std::string> all_else(Blackboard& save) {
    static const StringId kAmiibo("AMIIBO_MENU_UNLOCKED");
    bool unlocked = false;
    if (!save.get(kGame.hash(), kAmiibo, &unlocked)) save.set(kGame.hash(), kAmiibo, false);
    save.remove(kProgress.hash());
    MemoryStream to;
    save.write(nullptr, to);
    const char *at = reinterpret_cast<const char*>(to.data()), *const end = at + to.place();
    const auto number = [&at] { uint32_t value; return std::memcpy(&value, at, 4), at += 4, value; };
    std::map<std::pair<uint32_t, uint32_t>, std::string> all;
    for (uint32_t sections = number(); sections; --sections) {
        uint32_t section = 0;
        for (uint32_t i = 0, count = number(); i < count; ++i) {
            const uint32_t name = number();
            const char kind = *at++;
            const size_t size = kind == 's' ? std::strlen(at) + 1 : kind == 'c' ? 4 + *reinterpret_cast<const uint32_t*>(std::string(at, 4).data()) : kind == 'v' ? 12 : kind == 'b' ? 1 : 4;
            if (!i) std::memcpy(&section, at, 4);            // its own id comes first
            all[{section, name}] = kind + std::string(at, size), at += size;
        }
    }
    check(at == end && all.size() > 20, "the save is read to its end: " + std::to_string(all.size()) + " values");
    return all;
}

// She is saved at the start point farthest from the ship, with energy and items that she has nowhere else.
void save_far_away(const CEntity& samus) {
    const ScenarioEntities& level = *game_entities().m_scenario;
    const CEntity* const ship = level.find(StringId("LE_SamusShip"));
    float most = 0;
    for (const auto& each : level.m_actors) {
        const CEntity* const one = each.get();
        if (!one || std::string(one->name.c_str()).rfind("ST_", 0) != 0) continue;
        const float away = std::hypot(one->place.place().x - ship->place.place().x, one->place.place().y - ship->place.place().y);
        if (away > most) most = away, later_place = one->name.c_str();
    }
    life_of(samus)->set_life(kEnergy, true);
    auto* const items = dynamic_cast<CInventoryComponent*>(samus.way(Way::kInventory));
    items->set(kMissilesNow, kMissiles), items->set(kMorphBall, 1);
    g_game->m_board.set(StringId("GAME").hash(), StringId("ITEM_RESERVE_TANK_LIFE_ACTIVE"), true);
    g_game->m_profile_board.set(StringId("SETTINGS").hash(), StringId("GalleryMusicUnlocked"), true);
    Blackboard& board = g_game->m_board;
    board.set(kProgress.hash(), kArea1Progress, kSteps1), board.set(kGame.hash(), kArea1Progress, kSteps1), board.set(kInventory.hash(), kMetroids, 5.0f);
    board.set(kGifts.hash(), StringId("Version"), int32_t{1});
    std::printf("  saved at %s, %.0f from the ship\n", later_place.c_str(), double(most));
    check(most > 3000 && g_game->save(String("far away"), String(later_place.c_str()), true, {}), "she is saved far from the ship");
}

// The windows that the ship brings: that she is filled up, the question, that the game is saved. A answers each, and play stands still until it has gone.
void answer_ship(uint32_t frame) {
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    if (!menu) return;
    const MessageWindow& window = menu->m_message;
    static bool was_open = false;
    static float played = 0, x = 0;
    static uint32_t since = 0;
    const CEntity* const samus = game_entities().m_player.get();
    const std::string asks = window.m_no_function.c_str();
    if (window.m_is_open && (!was_open || windows.back() != asks)) {
        windows.push_back(asks), since = frame;
        if (!was_open) played = g_game->m_time_played, x = samus->place.place().x;
        saves_before += windows.size() < 3 && saving().is_going_on();
    }
    if (window.m_is_open) stood_still &= frame == since || (g_game->is_paused() && g_game->m_time_played == played && samus->place.place().x == x);
    if (window.m_is_open && frame == since + 15 && !asks.empty()) save("ship_asks");
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), window.m_is_open && frame > since + 15 && frame % kEvery == 0);
    was_open = window.m_is_open;
}

// With too little of all she walks back onto the ship, is brought to its middle and filled up, and walks off again. The stick is let go there, and nothing else is pressed.
void use_ship(const CEntity& samus, uint32_t since) {
    static const StringId kMost("ITEM_WEAPON_MISSILE_MAX"), kNow("ITEM_WEAPON_MISSILE_CURRENT");
    CEntity* const ship = game_entities().m_scenario->find(StringId("LE_SamusShip"));
    const auto* const top = ship ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(ship->part(StringId("SMARTOBJECT"))) : nullptr;
    auto* const usable = ship ? dynamic_cast<CShipRechargeComponent*>(ship->part(StringId("USABLE"))) : nullptr;
    auto* const life = life_of(samus);
    auto* const items = dynamic_cast<CInventoryComponent*>(samus.way(Way::kInventory));
    if (!top || !usable || !life || !items) return check(false, "the ship and all of hers is there");
    if (since == 1) life->set_life(30, true), items->set(kNow, 3);
    const float x = samus.place.place().x, to = ship->place.place().x;
    used.insert(usable->state());
    static bool was_locked = false;
    was_locked |= panels_are_locked();
    static uint32_t held = 0;
    held += is_held(samus, *ship);
    const bool is_full = life->life() == life->most() && items->amount(kNow) == items->amount(kMost);
    if (!filled_since && is_full) {
        filled_since = since;
        std::printf("  %u steps after she turned round: energy %g of %g, missiles %g of %g\n", since, double(life->life()), double(life->most()), double(items->amount(kNow)), double(items->amount(kMost)));
        check(usable->state() == CUsableComponent::kIsUsed && top->state() == top->kIsDown && std::fabs(x - to) < 1, "the ship fills her up as she stands in its middle, on the top that went down");
    }
    if (filled_since && since == filled_since + 20) save("ship_use");
    if (filled_since && !over_since && usable->state() == CUsableComponent::kIdle) {
        over_since = since;
        check(is_full && used.contains(CUsableComponent::kPrepares) && used.contains(CUsableComponent::kBegins) && used.contains(CUsableComponent::kEnds), "the use goes from its beginning to its end");
        std::printf("  over after %u steps\n", since);
        check(held > 20 && !grab_of(samus)->is_in_grab(), "the ship holds her as the use ends, for " + std::to_string(held) + " steps, and lets her go");
        check(windows.size() == 3 && windows[0].empty() && !windows[1].empty() && windows[2].empty() && !saves_before, "the ship says that she is filled up, asks whether to save, and saves once A says yes");
        check(stood_still, "while its windows are there play stands still, and its time too");
    }
    static bool is_there = false;
    is_there |= std::fabs(x - to) < 60;
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, over_since ? SDL_JOYSTICK_AXIS_MAX : is_there || since < 10 ? 0 : SDL_JOYSTICK_AXIS_MIN);
    if (since == kUses) check(over_since && top->state() == top->kIsUp && x > to + 100, "she walks off, and the ship's top comes up"), check(was_locked && !panels_are_locked(), "the HUD's panels were locked as she used it, and are free again");
}

void at_step(uint32_t frame) {
    keeper.told.clear();
    const GameObject& game = *g_game;
    const bool in_level = game.m_mode && game.m_mode->m_name == "INGAME";
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), !in_level && frame % kEvery == 0);
    if (const auto* const menu = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get())) {
        if (seen.insert(menu->m_state).second) std::printf("  step %u: the menu is in state %d\n", frame, menu->m_state);
        if (menu->m_state == 35) pages.insert(menu->m_page);
    }
    const CEntity* const samus = in_level && !game.m_scenario_is_loading ? game_entities().m_player.get() : nullptr;
    if (!samus) return SDL_UpdateJoysticks();
    if (!level_since) {
        level_since = frame;
        std::printf("  step %u: in the level\n", frame);
        check(seen.contains(12) && seen.contains(13) && seen.contains(14) && seen.contains(35) && pages.size() == 10, "A leads from the title to the files, the empty one and through the story's ten pages");
        check(game_entities().m_scenario && std::string(game.m_level.c_str()) == "c10_samus" && std::string(game.m_scenario.c_str()) == "s000_surface", "the first level is there");
        check(std::string(game.m_profile.c_str()) == "profile0", "it is the first file's game");
    }
    const uint32_t since = frame - level_since;
    if (since == kSettles - 1 && pictures) g_renderer = &keeper;
    waits_for_cutscene += cutscene_is_playing();
    if (since == kSettles) {
        save("new_game");
        const auto* const input = static_cast<const CInputComponent*>(samus->way(Way::kInput));
        const auto& marks = g_game->m_board.section(StringId("PlayedCutscenes").hash()).values.entries();
        const auto played = std::count_if(marks.begin(), marks.end(), [](const auto& each) { return each.kind == 'b'; });   // its own id is there too
        check(!cutscene_is_playing() && waits_for_cutscene <= 1 && played == 4, "the cutscene's four takes are passed over at once: " + std::to_string(waits_for_cutscene) + " steps, " + std::to_string(played));
        check(input && !input->m_ignores_all && !input->m_is_deaf, "her input is on again");
        static Kept first;
        read_kept("profile0", first);
        check(first.is_whole && !std::filesystem::exists(folder / "profile0.before"), "the new game is saved once");
        std::filesystem::create_directories(first_folder());
        std::filesystem::copy(folder / "profile0", first_folder() / "profile0", std::filesystem::copy_options::recursive);
        check(progress_of(first.all) == 0, "no area has any progress");
        check(first.is_game && first.start == "StartPoint0" && first.shown.m_energy == 99, "and the title shows that save as a game, at its first start point");
        check(!failed, "each function of a script ended without an error");
        x_before = samus->place.place().x;
        std::printf("  Samus is at %.1f %.1f\n", double(x_before), double(samus->place.place().y));
    }
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, since > kSettles && since <= kSettles + kWalks ? SDL_JOYSTICK_AXIS_MAX : 0);
    if (since == kSettles + kWalks) {
        std::printf("  and then at %.1f %.1f\n", double(samus->place.place().x), double(samus->place.place().y));
        check(samus->place.place().x > x_before + 100, "she walks to the right by the stick");
        const auto* const menu = static_cast<const CIngameMenu*>(game.m_menu_of_play.get());
        check(menu && menu->m_state == CIngameMenu::kPlay && menu->m_energy.m_shown == 99, "and the HUD has come, with her energy");
    }
    if (since > kSettles + kWalks && since <= kSettles + kWalks + kUses) use_ship(*samus, since - kSettles - kWalks), answer_ship(frame);
    if (since == kSettles + kWalks + kUses + 1) save_far_away(*samus);
    SDL_UpdateJoysticks();
}

// From when she stands on the save station: it lets her go, she walks to the right off it, back onto it, waits until it has saved, and walks off.
void use_station(const CEntity& samus, uint32_t since) {
    enum Stage { kWaits, kWalksOff, kComesBack, kSaves, kLeaves, kIsOff };
    static Stage stage = kWaits;
    static float music_ends = 0, music_lasts = 0;
    static uint32_t stage_since = 0;
    static const std::string number = later_place.substr(later_place.find('_'));
    const CEntity* const station = game_entities().m_scenario->find(StringId(("LE" + number).c_str()));
    const CEntity* const platform = game_entities().m_scenario->find(StringId(("LE_Platform" + number).c_str()));
    const auto* const usable = station ? dynamic_cast<const CSaveStationUsableComponent*>(station->part(StringId("USABLE"))) : nullptr;
    const auto* const top = platform ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(platform->part(StringId("SMARTOBJECT"))) : nullptr;
    if (!usable || !top) return check(false, "the station and its platform are there");
    const float x = samus.place.place().x, to = station->place.place().x;
    static bool was_held = false;
    was_held |= grab_of(samus)->is_in_grab();
    const auto go_to = [since](Stage next) { std::printf("  %u steps in the level: stage %d of the station\n", since, next), stage = next, stage_since = since; };
    float stick = 0;
    if (again && since >= kSettles / 2) stick = 1;
    if (again && since == kSettles) check(std::fabs(x - to) < 1, "until then the stick doesn't move her");
    if (stage == kWaits) {
        if (music_ends == 0 && g_music_stream.m_ends_at > 0) music_ends = g_music_stream.m_ends_at, music_lasts = music_ends - g_clock->m_total;
        if (since == kSettles) check(usable->state() == CUsableComponent::kLeaves && top->state() == top->kIsDown && music_ends > g_clock->m_total, "the platform is down, and the station keeps her while the music would play");
        static bool lets_go = false;
        if (since > kSettles && !lets_go && usable->state() != CUsableComponent::kLeaves) {
            lets_go = true;
            std::printf("  the music would have ended at %.2f, and it is %.2f; it lasts %.2f seconds\n", double(music_ends), double(g_clock->m_total), double(music_lasts));
            check(music_lasts > 5 && music_lasts < 10 && std::fabs(g_clock->m_total - music_ends) < 0.2f, "it lets her go as the music would end");
        }
        if (lets_go && usable->state() == CUsableComponent::kIdle) {
            life_of(samus)->set_life(kEnergyAtStation, true);
            dynamic_cast<CInventoryComponent*>(samus.way(Way::kInventory))->set(kMissilesNow, kMissilesAtStation);
            go_to(kWalksOff);
        }
    } else if (stage == kWalksOff) {
        stick = 1;
        if (x > to + 200 && top->state() == top->kIsUp) go_to(kComesBack);
    } else if (stage == kComesBack) {
        static bool is_there = false;
        is_there |= x < to + 40;
        stick = is_there ? 0 : -1;
        used.insert(usable->state());
        if (usable->state() == CUsableComponent::kIsUsed) {
            check(top->state() == top->kIsDown && std::fabs(x - to) < 1 && saving().is_going_on(), "it goes down under her, and saves as she stands in its middle");
            go_to(kSaves);
        }
    } else if (stage == kSaves) {
        used.insert(usable->state());
        if (since == stage_since + 20) save("station_saves");
        if (usable->state() == CUsableComponent::kIdle) {
            check(!saving().is_going_on() && used.contains(CUsableComponent::kEnds), "the use ends once the game is saved");
            go_to(kLeaves);
        }
    } else if (stage == kLeaves) {
        stick = 1;
        if (x > to + 200 && top->state() == top->kIsUp) go_to(kIsOff), check(!was_held, "she walks off, and it comes up; it never held her");
    }
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), menu && menu->m_message.m_is_open && since % (2 * kEvery) == 0);
    SDL_UpdateJoysticks();
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, stick > 0 ? SDL_JOYSTICK_AXIS_MAX : stick < 0 ? SDL_JOYSTICK_AXIS_MIN : 0);
    if (since - stage_since == 400 && stage != kIsOff) std::printf("  stuck in stage %d: she is %.1f from it, it is in state %u, and the platform in %u\n", stage, double(x - to), usable->state(), uint32_t(top->state()));
}

// She walks onto each of the two places from beside it, with too little of what it fills up, and off again.
void use_refills(CEntity& samus, uint32_t since) {
    enum Stage { kFalls, kComes, kIsFilled, kLeaves };
    static constexpr const char* kPlaces[] = {"AmmoRecharge_002", "EnergyRecharge"};
    static size_t place = 0;
    static Stage stage = kFalls;
    static uint32_t stage_since = 0;
    static bool shines = false, was_told = false;
    static uint32_t held = 0;
    if (place == std::size(kPlaces)) return request_close();
    const ScenarioEntities& level = *game_entities().m_scenario;
    const CEntity* const thing = level.find(StringId((std::string("LE_") + kPlaces[place]).c_str()));
    const CEntity* const platform = level.find(StringId((std::string("LE_Platform_") + kPlaces[place]).c_str()));
    const auto* const usable = thing ? dynamic_cast<const CUsableComponent*>(thing->part(StringId("USABLE"))) : nullptr;
    const auto* const top = platform ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(platform->part(StringId("SMARTOBJECT"))) : nullptr;
    auto* const items = dynamic_cast<CInventoryComponent*>(samus.way(Way::kInventory));
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    if (!usable || !top || !items || !menu) return check(false, "the place, its platform and the HUD are there"), request_close();
    const auto go_to = [since](Stage next) { std::printf("  %u steps in the level: stage %d of a place that fills her up\n", since, next), stage = next, stage_since = since; };
    const float x = samus.place.place().x, to = thing->place.place().x;
    const bool of_ammo = is_a(*usable, &CAmmoRechargeComponent::s_class);
    const float most = items->amount(StringId("ITEM_WEAPON_MISSILE_MAX"));
    const auto* const effects = dynamic_cast<const CFXComponent*>(thing->way(Way::kFX));
    if (stage_since == 0) {
        stage_since = since, shines = was_told = false, held = 0;
        life_of(samus)->set_life(kEnergy, true), items->set(kMissilesNow, kMissiles);
        used.clear();
    }
    if (stage == kFalls && since < stage_since + 20) {   // held there until that part of the level is on; the floor is about 150 above the place
        Vector3 beside = platform->place.place();
        beside.x += 150, beside.y += 220, beside.z = samus.place.place().z;
        samus.put_at(beside), dynamic_cast<CMovementComponent*>(samus.way(Way::kMovement))->speed = {};
    }
    used.insert(usable->state());
    if (effects) shines |= std::ranges::count_if(effects->m_kept, [](const auto& each) { return each.m_effect->m_object.m_on; }) == 3;
    was_told |= menu->m_message.m_is_open;
    held += is_held(samus, *thing);
    float stick = 0;
    if (stage == kFalls && since == stage_since + 40) go_to(kComes);
    if (stage == kComes) {
        stick = std::fabs(x - to) < 40 ? 0 : x < to ? 1 : -1;
        if (usable->state() == CUsableComponent::kIsUsed) {
            check(std::fabs(x - to) < 1 && top->state() == top->kIsDown, std::string("the platform goes down under her: ") + kPlaces[place]);
            check(items->amount(kMissilesNow) == (of_ammo ? most : kMissiles) && life_of(samus)->life() == (of_ammo ? kEnergy : life_of(samus)->most()), "she is filled up with what the place has, and with nothing else");
            go_to(kIsFilled);
        }
    } else if (stage == kIsFilled) {
        if (since == stage_since + 25) save("refill_" + std::to_string(place));
        if (usable->state() == CUsableComponent::kIdle) {
            check(shines && was_told && used.contains(CUsableComponent::kEnds), "its three effects shine, and it says what it did");
            const float shown = of_ammo ? menu->m_ammo[0].m_shown : menu->m_energy.m_shown;
            check(shown == (of_ammo ? most : life_of(samus)->most()), "the HUD shows " + std::to_string(int(shown)));
            go_to(kLeaves);
        }
    } else if (stage == kLeaves) {
        stick = 1;
        if (x > to + 200 && top->state() == top->kIsUp) check(held > 10 && !grab_of(samus)->is_in_grab(), "it held her for " + std::to_string(held) + " steps; she walks off, and the platform comes up"), stage = kFalls, stage_since = 0, ++place;
    }
    if (stage_since && since == stage_since + 400) std::printf("  stuck: she is %.1f from it at a height of %.1f, it is in state %u, and the platform in %u\n", double(x - to), double(samus.place.place().y - platform->place.place().y), usable->state(), uint32_t(top->state()));
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), menu->m_message.m_is_open && since % (2 * kEvery) == 0);
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, stick > 0 ? SDL_JOYSTICK_AXIS_MAX : stick < 0 ? SDL_JOYSTICK_AXIS_MIN : 0);
    SDL_UpdateJoysticks();
}

// The program's second start: A alone, until she is there. And its third.
void at_later_step(uint32_t frame) {
    const GameObject& game = *g_game;
    const bool in_level = game.m_mode && game.m_mode->m_name == "INGAME";
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), !in_level && frame % kEvery == 0);
    SDL_UpdateJoysticks();
    if (const auto* const menu = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get()))
        if (seen.insert(menu->m_state).second) std::printf("  step %u: the menu is in state %d\n", frame, menu->m_state);
    const CEntity* const samus = in_level && !game.m_scenario_is_loading ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    const auto place = samus->place.place();
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus->way(Way::kInventory));
    if (!level_since) {
        level_since = frame;
        std::printf("  step %u: in the level, at %.1f %.1f\n", frame, double(place.x), double(place.y));
        check(seen.contains(13) && seen.contains(18) && !seen.contains(14) && !seen.contains(35), "A leads from the title to the files and on with the first");
        check(std::string(game.m_level.c_str()) == "c10_samus" && std::string(game.m_scenario.c_str()) == "s000_surface" && std::string(game.m_profile.c_str()) == "profile0", "the save's level is there");
        const CEntity* const start = game_entities().m_scenario->find(StringId(later_place.c_str()));
        check(start && std::hypot(place.x - start->place.place().x, place.y - start->place.place().y) < 100, "she stands where she was saved");
    }
    keeper.told.clear();
    if (frame == level_since + kSettles - 1 && pictures) g_renderer = &keeper;
    static bool has_left = false;
    const auto* const station = again ? game_entities().m_scenario->find(StringId(("LE" + later_place.substr(later_place.find('_'))).c_str())) : nullptr;
    const auto* const its = station ? dynamic_cast<const CUsableComponent*>(station->part(StringId("USABLE"))) : nullptr;
    has_left |= frame > level_since + kSettles && its && its->state() == CUsableComponent::kIdle;
    has_left ? use_refills(*game_entities().m_player.get(), frame - level_since) : use_station(*samus, frame - level_since);
    if (frame != level_since + kSettles) return;
    std::printf("  energy %g, missiles %g, ball %g\n", double(life_of(*samus)->life()), double(items->amount(kMissilesNow)), double(items->amount(kMorphBall)));
    check(life_of(*samus)->life() == (again ? kEnergyAtStation : kEnergy) && items->amount(kMissilesNow) == (again ? kMissilesAtStation : kMissiles) && items->amount(kMorphBall) == 1, "with the energy and the items of the save");
    check(!cutscene_is_playing(), "and no cutscene plays");
    // So the save station's script and the energy cloud's, which ask an entity for its name, ran to their ends.
    check(fell_over.empty(), "no script falls over");
    x_before = place.x;
    save(again ? "gone_on_again" : "gone_on");
}

// The program's fourth start: the file's second button, and Yes to both questions, until the new game is saved.
void at_new_start(uint32_t frame) {
    const GameObject& game = *g_game;
    const bool in_level = game.m_mode && game.m_mode->m_name == "INGAME";
    const auto* const menu = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get());
    const auto chosen = [menu](size_t number) { return menu && menu->m_chosen_big_button == &menu->m_big_buttons[number]; };
    const bool down = menu && menu->m_state == 18 && chosen(0), up = menu && (menu->m_state == 40 || menu->m_state == 41) && chosen(1), now = !in_level && frame % kEvery == 0;
    SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN, now && down);
    SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP, now && up);
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), now && !down && !up);
    SDL_UpdateJoysticks();
    if (menu && seen.insert(menu->m_state).second) {
        std::printf("  step %u: the menu is in state %d\n", frame, menu->m_state);
        if (menu->m_state == 35) check(!std::filesystem::exists(folder / "profile0.erased-1"), "until the new game is saved the old one stays where it is");
    }
    const CEntity* const samus = in_level && !game.m_scenario_is_loading ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (!level_since) level_since = frame;
    if (frame != level_since + kSettles) return;
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus->way(Way::kInventory));
    check(seen.contains(18) && seen.contains(39) && seen.contains(40) && seen.contains(41) && seen.contains(35) && !seen.contains(14), "the title warns, asks twice and tells the story");
    check(life_of(*samus)->life() == 99 && items->amount(kMorphBall) == 0, "she begins with nothing of the old game");
    Blackboard& board = g_game->m_board;
    int32_t steps = 0;
    board.get(kGame.hash(), kArea1Progress, &steps);
    check(progress_of(board) == kSteps1 && steps == 0, "how far Area 1 ever was stays, and this game has nothing of it");
    check(!board.has_section(kGifts.hash()) && items->amount(kMetroids) == 0 && g_game->m_time_played < 2 * kSettles / 30.0f, "no gift bag, no Metroid and no time of the old game");
}

// The fifth start: A alone, on with the new game.
void at_last_start(uint32_t frame) {
    const GameObject& game = *g_game;
    const bool in_level = game.m_mode && game.m_mode->m_name == "INGAME";
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), !in_level && frame % kEvery == 0);
    SDL_UpdateJoysticks();
    auto* const menu = static_cast<CLowerScreenMenu*>(static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get());
    if (menu && seen.insert(menu->m_state).second && menu->m_state == 18) check(menu->m_slots[0].m_file->m_quarters_won[1] == 2, "the title knows two quarters of Area 1's image");
    if (!in_level || game.m_scenario_is_loading || !game_entities().m_player.get()) return;
    check(!seen.contains(35) && progress_of(g_game->m_board) == kSteps1, "and the game that goes on has its steps");
    request_close();
}

}  // namespace

// The run asks this one each step what is pressed: here it presses by what it sees.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { is_last ? at_last_start(frame) : starts_over ? at_new_start(frame) : goes_on ? at_later_step(frame) : at_step(frame); }

int main(int argc, char** argv) {
    goes_on = argc > 2, again = argc == 4, starts_over = argc == 5, is_last = argc > 5;
    if (goes_on) later_place = argv[2];
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    folder = goes_on ? std::filesystem::path(argv[1]) : std::filesystem::temp_directory_path() / ("msr-new-game-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !input.start()) return std::fprintf(stderr, "SDL has no gamepads: %s\n", SDL_GetError()), 1;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        pad = id ? SDL_OpenJoystick(id) : nullptr;
        if (!pad) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(pad, trigger, SDL_JOYSTICK_AXIS_MIN);
        script::on_report = [](const script::Report& report) {
            if (report.kind != script::Report::kCallFailed && report.kind != script::Report::kBadArguments) return;
            ++failed, fell_over.insert(report.name);
            std::printf("  a script failed: %s %s\n", report.name.c_str(), report.detail.c_str());
        };
        saving().keep_in(saves.get());
        MadeUpInput presses{{}};
        run_game(kSteps, input, *files, nullptr, &presses);
        script::on_report = {};
        if (is_last) {
            check(fell_over.empty(), "no script falls over");
        } else if (starts_over) {
            Kept now, old, before, first;
            read_kept("profile0", now), read_kept("profile0.erased-1", old), read_kept("profile0.erased-1.before", before);
            check(now.is_whole && now.is_game && now.start == "StartPoint0" && now.shown.m_energy == 99, "the file has the new game");
            check(old.is_whole && old.start == later_place && old.shown.m_energy == kEnergyAtStation && before.is_whole && before.start == later_place && before.shown.m_energy == kEnergy, "the old one is set aside, with the one before it");
            check(old.shown.m_music_unlocked && old.shown.m_has_energy_tank && now.shown.m_music_unlocked && !now.shown.m_has_energy_tank, "what was won stays with the file, and the reserve tank doesn't");
            check(std::distance(std::filesystem::directory_iterator(folder), {}) == 3, "and nothing else is there");
            check(progress_of(old.all) == kSteps1 && progress_of(now.all) == kSteps1 && now.shown.m_quarters_won[1] == 2, "how far Area 1 ever was is in the new game's save, too");
            const auto its = std::exchange(folder, first_folder());
            read_kept("profile0", first);
            folder = its;
            check(first.is_whole && all_else(first.all) == all_else(now.all), "all else in it is as in the save of a new game in an empty file");
        } else if (goes_on) {
            check(level_since > 0, "she is there");
            Kept last;
            read_kept("profile0", last);
            check(last.is_whole && last.start == later_place && last.shown.m_energy == kEnergyAtStation, "and the last save is the station's");
        } else {
            Kept last, before;
            int32_t version = 0;
            read_kept("profile0", last), read_kept("profile0.before", before);
            check(last.is_whole && before.is_whole, "the game is saved, and can be read");
            check(last.all.has_section(StringId("PLAYER").hash()) && last.profile.get(StringId("GAME").hash(), StringId("CreatedBuildVersionNumber"), &version) && version, "the save has what is kept of her, and the profile what is kept of the game");
            check(last.is_game && last.shown.m_energy == kEnergy, "the title would show it");
            check(last.shown.m_seconds > 10 && last.shown.m_seconds < 20, "with the time that was played: " + std::to_string(last.shown.m_seconds) + " seconds");
            check(std::distance(std::filesystem::directory_iterator(folder), {}) == 2, "the last save and the one before are there, and nothing beside them");
            check(before.start == "ST_SamusShip" && last.start == later_place, "the one before is the ship's");
        }
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    const int checks = is_last ? 3 : starts_over ? 13 : again ? 21 : goes_on ? 13 : 25;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != checks || wrong) std::fprintf(stderr, "%d right, %d wrong\n", right, wrong);
    const bool good = right == checks && !wrong;
    if (good && !is_last) {
        std::fflush(stdout);
        execl(argv[0], argv[0], folder.c_str(), later_place.c_str(), goes_on ? "again" : nullptr, again || starts_over ? "over" : nullptr, starts_over ? "last" : nullptr, nullptr);   // comes back only if it can't
        std::fprintf(stderr, "the program can't be started afresh\n");
    }
    std::filesystem::remove_all(folder), std::filesystem::remove_all(first_folder());
    return good && is_last ? 0 : 1;
}
