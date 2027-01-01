#include "upgrades/one_view.h"

#include <algorithm>
#include <cmath>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_parts.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "platform/clock/step_pacer.h"

namespace msr {

using namespace game;

namespace {

constexpr ViewRect kWhole = {0, 0, 320, 240};
constexpr ViewRect kHud = {52, 0, 198, 64};          // the panel with energy, missiles and Aeion, and what comes to its right as she gets more
constexpr ViewRect kCross = {0, 0, 55, 60};           // of her abilities, at the left of that on the 3DS, and below it here
constexpr ViewRect kWeapon = {251, 11, 68, 68};       // the first button for what she fires, at the right of the 3DS's screen; the two others hang below it
constexpr int kWeaponRow = 75;
constexpr ViewRect kWeaponHere = {54, 18, 24, 24};    // of kHud: left of the missiles, where nothing else is
constexpr ViewRect kDna = {52, 211, 142, 29};         // at the bottom of the 3DS's screen: her Metroid DNA, and how much of it the seal in use has got
constexpr ViewRect kMetroids = {183, 211, 67, 29};    // and at its right the Metroids that are left, up to a weapon button. Both are below the panel here, right of the cross
constexpr ViewRect kPressStart = {0, 100, 320, 40};
constexpr ViewRect kSkip = {20, 90, 280, 60};         // the text that START skips a cutscene, or the credits
constexpr float kUpperAspect = 400.0f / 240.0f;
constexpr ViewRect kFound = {4, 34, 80, 26};          // what was found in the area, which lies on the map
constexpr double kBarHeight = 13.5;                   // in percent of the lower screen: the bar above and the one below, and a little more
constexpr int kLeastRide = 10;                       // in percent, as in the settings
constexpr ViewRect kImageBack = {4, 216, 37, 19}, kImageNumber = {50, 110, 220, 21};   // of the gallery's images: the button to go back, and the number between two arrows
constexpr int kImageMargin = 3;                      // around them, in the console's points
constexpr float kBarStep = 0.1f;                    // it fades in a third of a second
constexpr int kStickMoves = 8000;                    // of 32767: more than a stick that rests may say
constexpr int32_t kFirstOpening = 5;                 // m_gallery_part, from there on quarters open and images become whole
constexpr int32_t kGalleryImages = 30, kGalleryMusic = 33;   // the main menu's states, with two more kinds of pictures between them
constexpr double kGap = 0.01;                        // between the question and the map of the world, in heights of the view
constexpr float kGroundStep = 0.125f;                // it comes and goes in a quarter of a second
constexpr int32_t kLastOfTitle = 12;                 // the main menu's states 11 and 12

int part_of(double whole, double percent) { return static_cast<int>(std::lround(whole * percent / 100)); }

using Shown = OneView::Shown;

const CLowerScreenMenu* main_menu() {
    const auto* const mode = g_game ? static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU"))) : nullptr;
    return mode ? static_cast<const CLowerScreenMenu*>(mode->m_menu.get()) : nullptr;
}
CIngameMenu* menu_of_play() { return g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr; }

const CreditsMode* running_credits() { return g_game && g_game->m_mode && g_game->m_mode->m_name == "CREDITS" ? static_cast<const CreditsMode*>(g_game->m_mode) : nullptr; }

// The line that says that START skips a cutscene, or the credits. In both it is at the same place.
const CDisplayObject* skip_text() {
    if (const CreditsMode* const credits = running_credits()) return static_cast<const CDisplayObject*>(credits->m_skip_text.get());
    return menu_of_play() ? menu_of_play()->m_skip_text.get() : nullptr;
}

// One that can't be skipped: the HUD stays on the lower screen meanwhile, and would lie over the scene here.
bool cutscene_that_stays() { return g_cutscenes.plays() && !g_cutscenes.take().m_can_be_skipped && g_cutscenes.take().is_played(); }

// Which of the buttons for what she fires is lit, once there is a beam to choose; -1: none is to be seen.
int lit_weapon() {
    const CIngameMenu* const menu = menu_of_play();
    const CEntity* const samus = game_entities().m_first_player.get();
    const auto* const guns = samus ? dynamic_cast<const CGunComponent*>(samus->way(Way::kGun)) : nullptr;
    if (!menu || !guns || std::ranges::count_if(guns->m_groups, [](const auto& group) { return !group.empty() && group[0]->is_owned(); }) < 2) return -1;
    for (int i = 0; i < 3; ++i)
        if (&menu->m_weapons[i] == menu->m_chosen) return i;
    return -1;
}

Shown what_is_shown() {
    if (!g_game || !g_game->m_mode) return Shown::kLoading;
    if (g_game->m_mode->m_name == "MAINMENU") {
        const auto* const menu = main_menu();
        return !menu ? Shown::kLoading : menu->m_state <= kLastOfTitle ? Shown::kTitle : menu->m_state >= kGalleryImages && menu->m_state <= kGalleryMusic ? Shown::kImage : Shown::kMenu;
    }
    if (running_credits()) return g_game->m_scenario_is_loading ? Shown::kLoading : Shown::kNothing;
    const auto* const menu = menu_of_play();
    if ((g_game->m_mode->m_name != "INGAME" && g_game->m_mode->m_name != "MAP_MENU") || g_game->m_scenario_is_loading || !menu) return Shown::kLoading;
    if (menu->m_state == CIngameMenu::kRide) return Shown::kRide;
    return menu->m_state == CIngameMenu::kPlay || menu->m_state == CIngameMenu::kResting ? Shown::kHud : Shown::kMenu;
}

}  // namespace

const OneView* g_one_view = nullptr;

OneView::OneView(const ViewSettings& settings) : settings_(settings) { g_one_view = this; }
OneView::~OneView() { g_one_view = nullptr; }

void OneView::step(const MapView& map) {
    if (!settings_.one) return;
    const Shown before = shown_;
    shown_ = what_is_shown();
    goes_through_door_ = goes_into_dark_door() || (goes_through_door_ && view_is_black());
    if (shown_ == Shown::kHud && (!settings_.hud || map.is_open() || cutscene_that_stays() || (view_is_black() && !goes_through_door_))) shown_ = Shown::kNothing;
    // The lower screen's own ground would hide all of the view.
    if (auto* const menu = menu_of_play()) menu->m_ground_unseen = true;
    if (const auto* const menu = main_menu()) {
        for (const char* const name : {"Background", "BackgroundLogo"})
            if (auto* const part = part_of<CDisplayObject>(menu->m_composition.get(), name)) part->set_visible(false);
        if (auto* const circle = menu->m_circle.get()) circle->set_visible(shown_ != Shown::kTitle && shown_ != Shown::kImage);   // only a strip of the screen is seen
    }
    if (const CreditsMode* const credits = running_credits())
        for (CSprite* const part : {credits->m_background, credits->m_logo})
            if (part) part->set_visible(false);
    see_question();
    see_image();
    const float wanted = float(shown_ == Shown::kMenu || shown_ == Shown::kImage ? settings_.menu_ground : shown_ == Shown::kRide ? settings_.ride_ground : 0) / 100;
    if (shown_ != before && (shown_ == Shown::kRide || before == Shown::kRide || shown_ == Shown::kImage || before == Shown::kImage)) ground_ = 0;   // it has another place
    ground_ += std::clamp(wanted - ground_, -kGroundStep, kGroundStep);
}

void OneView::see_press(const PadSample& pad) {
    if (pad.held || std::max(std::abs(int(pad.x)), std::abs(int(pad.y))) > kStickMoves) bar_rests_ = 0;
}

// What opens is seen whole; the bar comes back with the end of it, with another image and with any press. Over the music, where there is nothing to look at, it stays.
void OneView::see_image() {
    const CLowerScreenMenu* const menu = shown_ == Shown::kImage ? main_menu() : nullptr;
    if (!menu) return void(image_ = -1);
    const bool opens = menu->m_gallery_part >= kFirstOpening;
    if (menu->m_image != image_ || opens != image_opens_) bar_rests_ = 0;
    if (image_ < 0) bar_ = 1;
    image_ = menu->m_image, image_opens_ = opens;
    const bool stays = !opens && (menu->m_state == kGalleryMusic || settings_.image_bar == 0 || bar_rests_ * 10 < settings_.image_bar * int(kStepsPerSecond));
    ++bar_rests_;
    bar_ = stays ? 1.0f : std::max(0.0f, bar_ - kBarStep);
}

// The window may still grow as its text's buttons change, and once it has gone the map stays as it is until the ride's end.
void OneView::see_question() {
    if (shown_ != Shown::kRide) return void(question_top_ = question_right_ = 0);
    const MessageWindow& window = menu_of_play()->m_message;
    const CDisplayObject* const last = window.m_pieces[MessageWindow::kTopRight].get();
    if (!window.m_is_open || !last) return;
    const Vector2 corner = last->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
    question_right_ = std::max(question_right_, (corner.x + last->m_own.m_size.x - 0.5f) * kUpperAspect);
    question_top_ = std::max(question_top_, 0.5f - corner.y);
}

void OneView::draw(gfx::Renderer& renderer, const ViewRect& view, int height) const {
    if (ground_ <= 0) return;
    if (shown_ != Shown::kRide && shown_ != Shown::kImage) return draw_ground(renderer, view, ground_, height);
    ViewRect at = parts(view)[0].to;
    if (shown_ == Shown::kImage) {                   // under both parts
        const ViewRect number = parts(view)[1].to;
        if (bar_ <= 0) return;
        const int margin = std::max(1, view.height * kImageMargin / kWhole.height);
        at = {at.x - margin, number.y - margin, number.x + number.width - at.x + 2 * margin, number.height + 2 * margin};
    }
    const float seen = shown_ == Shown::kImage ? bar_ : 1;
    draw_ground(renderer, at, ground_ * seen, height);
    draw_edge(renderer, at, view.height, height, seen);
}

ViewRect OneView::map_place(const ViewRect& view, int width) const {
    if (!settings_.one || shown_ != Shown::kMenu) return {};
    const ViewRect screen = parts(view)[0].to;
    const int bar = part_of(screen.height, kBarHeight), across = part_of(view.width, width);
    return {view.x + (view.width - across) / 2, screen.y + bar, across, screen.height - 2 * bar};
}

std::vector<TouchPart> OneView::over_map(const ViewRect& view) const {
    const CIngameMenu* const menu = menu_of_play();
    if (!settings_.one || shown_ != Shown::kMenu || (g_map_view && g_map_view->is_open()) || !menu || menu->m_state != CIngameMenu::kPause || menu->m_is_changing || !menu->m_percent.get() || !menu->m_percent.get()->m_own.m_enabled) return {};
    const ViewRect screen = parts(view)[0].to;
    const auto across = [&](int points) { return screen.x + int(std::lround(double(screen.width) * points / kWhole.width)); };
    const auto down = [&](int points) { return screen.y + int(std::lround(double(screen.height) * points / kWhole.height)); };
    const int left = across(kFound.x), top = down(kFound.y);
    return {{kFound, {left, top, across(kFound.x + kFound.width) - left, down(kFound.y + kFound.height) - top}}};
}

std::vector<TouchPart> OneView::parts(const ViewRect& view) const {
    if (!settings_.one) return {};
    const double point = double(view.height) / kWhole.height;
    // Its middle, or its corner, is put in place below.
    const auto sized = [&](const ViewRect& part, int percent) { return ViewRect{view.x, view.y, part_of(part.width * point, percent), part_of(part.height * point, percent)}; };
    // What reaches over the view's edge isn't drawn at all. `below`: how high what hangs under it is.
    const auto keep_inside = [&](ViewRect& to, int below) {
        to.x = std::max(view.x, std::min(to.x, view.x + view.width - to.width));
        to.y = std::max(view.y, std::min(to.y, view.y + view.height - to.height - below));
    };
    std::vector<TouchPart> all;
    const CDisplayObject* const skip = shown_ <= Shown::kHud ? skip_text() : nullptr;
    if (skip && skip->m_own.m_enabled) {
        ViewRect to = sized(kSkip, settings_.menu_size);
        to.x += (view.width - to.width) / 2, to.y += part_of(view.height, settings_.skip_down) - to.height / 2;
        keep_inside(to, 0);
        all.push_back({kSkip, to});
    }
    if (shown_ == Shown::kNothing || (shown_ == Shown::kHud && settings_.new_hud)) return all;
    if (shown_ == Shown::kHud) {
        ViewRect to = sized(kHud, settings_.hud_size);
        to.x += part_of(view.width, settings_.hud_across), to.y += part_of(view.height, settings_.hud_down);
        const CDisplayObject* const cross = menu_of_play() ? menu_of_play()->m_abilities.get() : nullptr;
        const bool has_cross = cross && cross->m_own.m_enabled;
        ViewRect below = sized(kCross, settings_.hud_size);
        ViewRect dna = sized(kDna, settings_.hud_size), metroids = sized(kMetroids, settings_.hud_size);
        keep_inside(to, std::max(has_cross ? below.height : 0, dna.height + metroids.height));
        all.push_back({kHud, to});
        if (const int lit = lit_weapon(); lit >= 0) {
            ViewRect weapon = sized(kWeaponHere, settings_.hud_size);
            weapon.x = to.x + part_of((kWeaponHere.x - kHud.x) * point, settings_.hud_size), weapon.y = to.y + part_of((kWeaponHere.y - kHud.y) * point, settings_.hud_size);
            all.push_back({{kWeapon.x, kWeapon.y + lit * kWeaponRow, kWeapon.width, kWeapon.height}, weapon});
        }
        dna.x = metroids.x = to.x + (has_cross ? below.width : 0), dna.y = to.y + to.height, metroids.y = dna.y + dna.height;
        all.push_back({kDna, dna});
        all.push_back({kMetroids, metroids});
        if (!has_cross) return all;
        below.x = to.x, below.y = to.y + to.height;
        all.push_back({kCross, below});
        return all;
    }
    if (shown_ == Shown::kTitle) {
        ViewRect to = sized(kPressStart, settings_.menu_size);
        to.x += (view.width - to.width) / 2, to.y += part_of(view.height, settings_.title_down) - to.height / 2;
        keep_inside(to, 0);
        return {{kPressStart, to}};
    }
    if (shown_ == Shown::kImage) {                   // small at the bottom, so that the image is seen
        const int margin = 2 * std::max(1, view.height * kImageMargin / kWhole.height);
        ViewRect back = sized(kImageBack, settings_.menu_size), number = sized(kImageNumber, settings_.menu_size);
        back.x += (view.width - back.width - margin - number.width) / 2, number.x = back.x + back.width + margin;
        number.y += view.height - margin - number.height, back.y = number.y + (number.height - back.height) / 2;
        return {{kImageBack, back, bar_}, {kImageNumber, number, bar_}};
    }
    if (shown_ == Shown::kRide) {
        const int from_right = part_of(view.width, settings_.ride_across), from_top = part_of(view.height, settings_.ride_down);
        int size = settings_.ride_size;
        if (question_right_ > 0) {                   // clear of the question: beside it or above it, whichever leaves the map larger
            const double beside = (view.width / 2.0 - from_right) / view.height - double(question_right_) - kGap, above = 0.5 - double(from_top) / view.height - double(question_top_) - kGap;
            size = std::min(size, std::max(kLeastRide, int(100 * std::max(beside * kWhole.height / kWhole.width, above))));
        }
        ViewRect to = sized(kWhole, size);
        to.x += view.width - to.width - from_right, to.y += from_top;
        return {{kWhole, to}};
    }
    ViewRect to = sized(kWhole, settings_.menu_size);
    to.x += (view.width - to.width) / 2, to.y += (view.height - to.height) / 2;
    return {{kWhole, to}};
}

}  // namespace msr
