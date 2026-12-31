#include "upgrades/gift_button.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "game/graphics/texture_units.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"

namespace msr {

using namespace game;

const GiftButton* g_gift_button = nullptr;

namespace {

constexpr uint32_t kPulseSteps = 60;                   // from one to the next, two seconds
constexpr float kMostOfIt = 0.8f;                      // it never has all of the other color
constexpr Color kNew{1.7f, 1.35f, 0.35f, 1};           // the yellow of the page's marks, bright as the chosen button's blue
constexpr float kSignHigh = 18.0f / 240, kSignWide = 18.0f / 320;    // in parts of the lower screen
constexpr float kNumberHigh = 16.0f / 240, kNumberWide = 24.0f / 320;
constexpr float kAside = 9.0f / 320;                   // so far the sign goes to the left for a number

// Its shape, by a point from its upper left corner to 1, 1: a bag with a ribbon around it, and the ribbon's bow on top.
bool is_of_bag(float x, float y) {
    const float aside = std::fabs(x - 0.5f), slope = 0.12f * (0.96f - y);   // it is a little narrower at the top
    const bool is_body = y > 0.38f && y < 0.96f && aside < 0.42f - slope;
    const bool is_ribbon = aside < 0.05f || std::fabs(y - 0.62f) < 0.045f;
    const float across = (aside - 0.19f) / 0.19f, down = (y - 0.22f) / 0.15f, far = across * across + down * down;
    const bool is_bow = far < 1 && far > 0.2f;
    return is_bow || (is_body && !is_ribbon);
}

// White, and as much of it as the shape covers. The chip's order: squares of 8 by 8, and in each the places' bits by turns.
const Texture& bag_picture() {
    static constexpr int kSize = 64, kFine = 4;
    static const auto texels = [] {
        std::array<uint8_t, kSize * kSize * 2> all{};
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                int covered = 0;
                for (int i = 0; i < kFine * kFine; ++i)
                    covered += is_of_bag((float(x) + (float(i % kFine) + 0.5f) / kFine) / kSize, (float(y) + (float(i / kFine) + 0.5f) / kFine) / kSize);
                int at = (y / 8 * (kSize / 8) + x / 8) * 64;
                for (int bit = 0; bit < 3; ++bit) at += (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
                all[size_t(at) * 2] = uint8_t(covered * 255 / (kFine * kFine)), all[size_t(at) * 2 + 1] = 255;
            }
        return all;
    }();
    static const Texture picture{.m_format = 5, .m_width = kSize, .m_height = kSize, .m_sizes = 1, .m_texels = texels.data(), .m_place = -1};
    return picture;
}

template <class T>
T* add_part(CDisplayObjectContainer& in, const char* name) {
    auto* const made = new T;
    start_widget(*made, StringId(name), nullptr);
    made->set_autosize(false);
    made->set_enabled(false);
    made->set_focusable(false);
    in.add(*made);
    return made;
}

}  // namespace

GiftButton::GiftButton(const GiftBags& bags) : bags_(bags) {
    g_gift_button = this;
    g_dress_pause_menu = [this](CIngameMenu& menu) { dress(menu); };
}

GiftButton::~GiftButton() {
    g_gift_button = nullptr;
    g_dress_pause_menu = nullptr;
}

float GiftButton::pulse() const {
    if (!is_new_) return 0;
    const uint32_t at = steps_ % kPulseSteps;
    const float share = float(std::min(at, kPulseSteps - at)) / (kPulseSteps / 2);
    return share * share * (3 - 2 * share);
}

void GiftButton::make(CDisplayObjectContainer& in, const Placement& like) {
    CSprite* const sign = add_part<CSprite>(in, "GiftSign");
    sign->show_own(&bag_picture());
    sign->set_smooth(true);
    sign->set_size({kSignWide, kSignHigh});
    sign_ = sign;
    CLabel* const number = add_part<CLabel>(in, "GiftNumber");
    number->set_font(String("digital_medium"));
    number->set_size({kNumberWide, kNumberHigh});
    number->set_align(0);
    number->set_centered(true);
    number_ = number;
    for (CDisplayObject* const each : {static_cast<CDisplayObject*>(sign), static_cast<CDisplayObject*>(number)}) each->m_own.m_depth = like.m_depth;
}

// Once a step, after the menu's own. The original's sign keeps the color that the button gives it, so ours follows that.
void GiftButton::dress(CIngameMenu& menu) {
    const BigMenuButton& button = menu.m_pause_buttons[CIngameMenu::kPauseAmiibo];
    CDisplayObjectContainer* const in = menu.m_bottom.get();
    if (!button.m_base || !button.m_badge || !in) return;
    const Placement& theirs = button.m_badge->m_own;
    const bool is_there = button.m_base->m_own.m_enabled && bags_.are_there();
    if (!is_there) {
        enable(false, sign_, number_);
        if (button.m_base->m_own.m_enabled) button.m_badge->set_enabled(true);
        steps_ = 0;
        is_new_ = false;
        return;
    }
    if (!sign_.get() || !number_.get()) make(*in, theirs);
    button.m_badge->set_enabled(false);
    const GiftBook book = bags_.book();
    int waiting = 0;
    is_new_ = false;
    for (size_t i = 0; i < kGifts; ++i) waiting += book.held[i], is_new_ |= book.held[i] > 0 && !book.looked_at[i];
    ++steps_;
    const bool has_number = waiting > 1 && bags_.are_won();
    const Vector2 corner = theirs.origin_in({1, 1}), middle{corner.x + theirs.m_size.x / 2, corner.y + theirs.m_size.y / 2};
    const float across = middle.x - (has_number ? kAside : 0);
    sign_.get()->set_position({across - kSignWide / 2, middle.y - kSignHigh / 2}, Edge::kOrigin, Edge::kOrigin);
    const Color color = between(theirs.m_color, {kNew.r, kNew.g, kNew.b, theirs.m_color.a}, pulse() * kMostOfIt);
    sign_.get()->set_color(color);
    number_.get()->set_position({across + kSignWide / 2 + 2.0f / 320, middle.y - kNumberHigh / 2}, Edge::kOrigin, Edge::kOrigin);
    number_.get()->set_color(color);
    if (has_number) number_.get()->set_text(String(std::to_string(waiting).c_str()));
    enable(true, sign_);
    enable(has_number, number_);
}

}  // namespace msr
