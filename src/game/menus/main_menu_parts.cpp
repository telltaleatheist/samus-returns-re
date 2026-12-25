// The main menu's parts: its screen made by the script, what the code adds to it, and each part that the menu needs later,
// found by name. docs/menus.md, "How the main menu is made".
#include <string>

#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"
#include "game/menus/sprite_sheet.h"
#include "game/menus/widget_call.h"
#include "game/script/arguments.h"

namespace msr::game {

namespace {

constexpr Color kWhite{1, 1, 1, 1};
constexpr float kTall = 1 / 240.0f;   // a pixel of the upper screen

// Three sets of three for each button. That they go with its three widgets in their order isn't checked.
constexpr Color kBase[3] = {{1, 1, 1, 0}, {1, 1.1f, 1.15f, 1.2f}, {1, 1.25f, 1.5f, 3}};   // @ 0x00795C94
constexpr Color kIcon[3] = {{0.2f, 0.2f, 0.2f, 1}, {0.66f, 0.66f, 0.66f, 1}, {1, 1, 1, 1}};   // @ 0x00795CC4
constexpr Color kArrowIcon[3] = {{0.2f, 0.2f, 0.2f, 1}, {0.66f, 0.66f, 0.66f, 1}, {1, 1, 1, 1}};   // @ 0x00795CF4
constexpr Color kPopUpBase[3] = {{1, 1, 1, 0}, {1, 1, 1, 2}, {2, 2, 2, 2}};   // @ 0x00795D24
constexpr Color kPopUpIcon[3] = {{0, 0, 0, 0}, {0.85f, 0.925f, 1, 1}, {1, 1, 1, 1}};   // @ 0x00795D54
constexpr Color kGalleryHighlight[3] = {{0.75f, 0.75f, 0.75f, 0}, {0.75f, 0.75f, 0.75f, 0}, {0.75f, 0.75f, 0.75f, 1}};   // @ 0x00795D84
constexpr Color kGalleryBase[3] = {{0.6f, 0.9f, 1, 1}, {0.6f, 0.9f, 1, 1}, {0.6f, 0.9f, 1, 1}};   // @ 0x00795DB4
constexpr ButtonColors kButton{kBase, kIcon, kIcon}, kUpDown{kBase, kBase, kArrowIcon}, kPopUp{kPopUpBase, kPopUpIcon, kPopUpIcon},
    kGalleryArrow{kGalleryBase, kIcon, kGalleryHighlight};

constexpr Color kSlotText{0.7f, 0.85f, 1, 1}, kTank{0.84999907f, 0.84999907f, 0.84999907f, 1}, kHugeButton{0.5f, 1.1f, 2.2f, 1};

// In the order of the original's record.
constexpr Color kBigButton[10] = {
    {0.26f, 0.33f, 0.35f, 1},    // @ 0x00795B84
    {1, 1.3f, 1.6f, 1},          // @ 0x00795B64
    {0.275f, 0.345f, 0.43f, 1},  // @ 0x00795B54
    {0.5f, 1.1f, 2.2f, 1},       // @ 0x00795B74
    {0.4f, 0.7f, 1.4f, 1},       // @ 0x00795B94
    {1, 2, 3.6f, 1},             // @ 0x00795BA4
    {0.29f, 0.4f, 0.51f, 1},     // @ 0x00795BB4
    {0.7f, 0.85f, 1, 1},         // @ 0x00795BC4
    {0.4f, 0.7f, 1, 1},          // @ 0x00795BE4
    {1, 1, 1, 1},                // @ 0x00795BF4
};

// The same, with one more in the middle.
constexpr Color kSlot[11] = {
    kBigButton[0], kBigButton[1], kBigButton[2], kBigButton[3], kBigButton[4], kBigButton[5],
    {0.22f, 0.31f, 0.36f, 1},    // @ 0x00795BD4
    kBigButton[6], kBigButton[7], kBigButton[8], kBigButton[9],
};

// FIX (A), here and wherever a part is asked whether it is there: the original sets a part that the script didn't make through null.
template <class T>
T* part_of(const CDisplayObjectContainer* in, const std::string& name) {
    return in ? find_part<T>(*in, StringId(name.c_str())) : nullptr;
}

template <class T>
T* keep_part(PartRef<T>& kept, const CDisplayObjectContainer* in, const std::string& name) {
    T* const part = part_of<T>(in, name);
    kept = part;
    return part;
}

void color(CDisplayObject* part, const Color& color) {
    if (part) part->set_color(color);
}

void center(CLabel* label) {
    if (label) label->set_centered(true);
}

void one_color(CSprite* sprite) {
    if (sprite) sprite->set_second_color(false);
}

// A button of a few widgets of the script's: the one that is chosen or touched, and one or two pictures on it.
template <class T>
void find_button(MenuButton& button, const CDisplayObjectContainer* in, const std::string& base, const std::string& icon, const std::string& icon_b,
                 const ButtonColors& colors) {
    button = {.m_base = part_of<T>(in, base), .m_icon = part_of<T>(in, icon), .m_icon_b = icon_b.empty() ? nullptr : part_of<T>(in, icon_b), .m_colors = colors};
    if (button.m_base) button.m_base->set_focusable(true);
}

template <class T>
void find_button(MenuButton& button, const CDisplayObjectContainer* in, const std::string& name, const ButtonColors& colors = kButton) {
    find_button<T>(button, in, name + "Base", name + "IconA", name + "IconB", colors);
}

void set_touch(const MenuButton& button, uint32_t shape) {
    if (button.m_base) button.m_base->set_touch_shape(shape);
}

void leave_out_of_order(const MenuButton& button) {
    if (button.m_base) button.m_base->set_focus_number(-1);
}

// One of the three pictures of the start, on the upper screen and switched off.
CSprite* make_splash(const char* name, const char* picture, const Vector2& middle, CSprite::Blending blending = CSprite::Blending::kAlphaBlend) {
    CSprite* const made = make_sprite(StringId(name), String(picture));
    if (!made) return nullptr;
    made->set_blending(blending);
    made->set_stage(kStageUp);
    made->set_position(middle, Edge::kMiddle, Edge::kMiddle);
    made->set_scale({1, 1});
    made->set_enabled(false);
    made->set_focusable(false);
    made->set_focus_number(-1);
    made->set_color(kWhite);
    made->set_second_color(false);
    return made;
}

// The mark on a button that has something new behind it. @ 0x004C513C
CSprite* make_badge(const std::string& name) {
    CSprite* const made = make_sprite(StringId(name.c_str()), String("New"));   // the picture: @ 0x00795F04
    if (!made) return nullptr;
    made->set_stage(kStageDown);
    made->set_position({0, 0}, Edge::kOrigin, Edge::kOrigin);
    made->set_scale({1, 1});
    made->set_size({0.01875f, 0.0791666657f});
    made->set_enabled(true);
    made->set_focusable(false);
    made->set_focus_number(-1);
    made->set_color(kWhite);
    made->set_autosize(false);
    made->set_blending(CSprite::Blending::kAdditive);
    return made;
}

}  // namespace

void CLowerScreenMenu::on_start() {
    CDisplayObjectContainer::on_start();
    make_screen();
    make_messages();
    find_pop_up();
    find_top();
    find_bottom();
    find_middle();
    find_slot_on_top();
    find_background();
    make_top_gallery();
    make_unlock();
    make_top_text_and_fade();
    make_gallery_texts();
    find_gallery_arrows();
    find_slots();
    add_touch_handlers();
    list_states();
}

// From 0x004B2FB4.
void CLowerScreenMenu::make_screen() {
    script::Properties values;
    values.set(StringId("X"), 0.0f);
    values.set(StringId("Y"), 0.0f);
    values.set(StringId("Enabled"), false);
    values.set(StringId("Focusable"), true);
    values.set(StringId("FocusIdx"), -1);
    const String name("MainMenuComposition");
    CDisplayObject* const made = make_composition(name, name, &values);
    CDisplayObjectContainer* const screen = made && is_a(*made, &CDisplayObjectContainer::s_class) ? static_cast<CDisplayObjectContainer*>(made) : nullptr;
    m_composition = screen;
    if (!screen) return;
    screen->set_stage(kStageDown);
    add(*screen);
    const auto put = [screen](PartRef<CSprite>& kept, CSprite* splash) {
        kept = splash;
        if (splash) screen->add(*splash);
    };
    put(m_logo, make_splash("SplashGameLogo", "splashgamelogo", {0.0175f, 0.025f}));
    put(m_logo_flare, make_splash("SplashGameLogoFlare", "splashgamelogoflare", {-0.045f, -0.141666f}, CSprite::Blending::kAdditive));
    put(m_logo_copyright, make_splash("SplashGameLogoCopyright", "splashgamelogocopyright", {0, 0.458333f}));
}

// From 0x004B44A8.
void CLowerScreenMenu::find_pop_up() {
    const CDisplayObjectContainer* const screen = m_composition.get();
    CDisplayObjectContainer* const pop_up = keep_part(m_pop_up, screen, "PopUpBotComposition");
    if (pop_up) pop_up->set_size({1, 1});
    center(keep_part(m_pop_up_message, pop_up, "PopUpMessage"));
    find_button<CSprite>(m_pop_up_accept, pop_up, "ButtonSelectAccept", kPopUp);
    keep_part(m_amiibo_reader, screen, "AmiiboReader");
}

// From 0x004B48C0.
void CLowerScreenMenu::find_top() {
    const CDisplayObjectContainer* const top = keep_part(m_top, m_composition.get(), "TopComposition");
    const CDisplayObjectContainer* const info = keep_part(m_top_info, top, "UpperButtonlessInfoComposition");
    keep_part(m_top_title, info, "LabelTitle");
    keep_part(m_top_left, info, "TopButtonlessLeftComposition");
    keep_part(m_top_right, info, "TopButtonlessRightComposition");
    find_button<CSprite>(m_help_left, top, "ButtonSelectAmiiboHelpLeft");
    set_touch(m_help_left, "ButtonTopLeftShape"_name);
    find_button<CSprite>(m_help_right, top, "ButtonSelectAmiiboHelpRight");
    set_touch(m_help_right, "ButtonTopRightShape"_name);
    keep_part(m_top_ornament_left, top, "StandardOrnamentTL");
    keep_part(m_top_ornament_right, top, "StandardOrnamentTR");
    keep_part(m_amiibo_title, top, "AmiiboTitle");
}

// From 0x004B5174.
void CLowerScreenMenu::find_bottom() {
    const CDisplayObjectContainer* const bottom = keep_part(m_bottom, m_composition.get(), "BotComposition");
    find_button<CDisplayObject>(m_back, bottom, "ButtonSelectBack");
    set_touch(m_back, "ButtonBotLeftShape"_name);
    leave_out_of_order(m_back);
    find_button<CDisplayObject>(m_accept, bottom, "ButtonSelectAccept");
    set_touch(m_accept, "ButtonBotRightShape"_name);
    leave_out_of_order(m_accept);
    keep_part(m_button_ornament, bottom, "ButtonOrnament");
    if (CLabel* const info = keep_part(m_info_big, bottom, "LabelInfoBig")) info->set_focusable(true);
    keep_part(m_text_indicator, bottom, "MenuTextIndicator");
    find_button<CDisplayObject>(m_copy, bottom, "ButtonSelectCopyBase", "ButtonSelectCopyIcon", "", kButton);
    set_touch(m_copy, "ButtonFooterOptionsShape"_name);
    leave_out_of_order(m_copy);
    find_button<CDisplayObject>(m_erase, bottom, "ButtonSelectEraseBase", "ButtonSelectEraseIcon", "", kButton);
    set_touch(m_erase, "ButtonFooterExtrasShape"_name);
    leave_out_of_order(m_erase);
    keep_part(m_bottom_ornament_left, bottom, "StandardOrnamentBL");
    keep_part(m_bottom_ornament_right, bottom, "StandardOrnamentBR");
    keep_part(m_description_ornaments[0], bottom, "DescriptionOrnament01");
    keep_part(m_description_ornaments[1], bottom, "DescriptionOrnament02");
    find_button<CSprite>(m_up, bottom, "ButtonSelectUp", kUpDown);
    find_button<CSprite>(m_down, bottom, "ButtonSelectDown", kUpDown);
}

// From 0x004B62C0.
void CLowerScreenMenu::find_middle() {
    const CDisplayObjectContainer* const middle = keep_part(m_middle, m_composition.get(), "MidComposition");
    center(keep_part(m_info, middle, "LabelInfo"));
    keep_part(m_label, middle, "Label");
    center(keep_part(m_slot_label, middle, "LabelSlot"));
    CDisplayObjectContainer* const buttons = keep_part(m_buttons, middle, "ButtonMenuComposition");
    if (buttons) buttons->set_size({1, 1});
    for (int i = 0; i < 4; ++i) {
        BigMenuButton& button = m_big_buttons[i];
        const std::string number = std::to_string(i + 1);
        CSprite* const badge = make_badge("BadgeButton" + number);
        if (buttons && badge) buttons->add(*badge);
        CLabel* const label = part_of<CLabel>(buttons, "ButtonMenuBig" + number + "Label");
        CSprite* const base = part_of<CSprite>(buttons, "ButtonMenuBig" + number + "Base");
        button = {.m_base = base, .m_badge = badge, .m_label = label, .m_badge_at = {0.540625f, 0.025f}, .m_colors = kBigButton};
        if (base) base->set_focusable(true);
        // FIX (A): the original switches it off only if a byte of the record isn't 0 that it never set.
        if (badge) badge->set_enabled(false);
    }
    keep_part(m_highlight_top, buttons, "SelectionHighlightTop");
    keep_part(m_highlight_bottom, buttons, "SelectionHighlightBot");
}

// From 0x004B6EF4, and to 0x004B8370 the rest of the middle.
void CLowerScreenMenu::find_slot_on_top() {
    const CDisplayObjectContainer* const middle = m_middle.get();
    const CDisplayObjectContainer* const slot = keep_part(m_slot, middle, "ButtonMenuHugeTopComposition");
    color(keep_part(m_slot_number, slot, "SlotID"), kSlotText);
    color(keep_part(m_slot_energy, slot, "SlotEnergy"), kSlotText);
    const auto* const tanks = part_of<CDisplayObjectContainer>(slot, "EnergyTanksContainerComposition");
    for (int i = 0; i < 10; ++i) color(keep_part(m_slot_tanks[i], tanks, "Tank" + std::to_string(i + 1)), kTank);
    color(keep_part(m_slot_reserve_energy, slot, "ReserveTankE"), kTank);
    color(keep_part(m_slot_reserve_special, slot, "ReserveTankS"), kTank);
    color(keep_part(m_slot_reserve_missiles, slot, "ReserveTankM"), kTank);
    color(keep_part(m_slot_icon, slot, "SlotIcon"), kSlotText);
    color(keep_part(m_slot_metroids, slot, "SlotMetroids"), kSlotText);
    color(keep_part(m_slot_difficulty, slot, "SlotDifficulty"), kSlotText);
    color(keep_part(m_slot_completion, slot, "SlotCompletion"), kSlotText);
    color(keep_part(m_slot_time, slot, "SlotTime"), kSlotText);
    color(keep_part(m_slot_new_game, slot, "SlotNewGame"), kSlotText);
    color(keep_part(m_slot_federation, slot, "SlotFederation"), {1.15f, 1.15f, 1.15f, 1});
    color(keep_part(m_slot_weave, slot, "SlotTrama"), kSlotText);
    color(part_of<CSprite>(slot, "ButtonMenuHugeTop"), kHugeButton);
    color(keep_part(m_huge_middle, middle, "ButtonMenuHugeMid"), kHugeButton);
    color(keep_part(m_huge_bottom, middle, "ButtonMenuHugeBot"), kHugeButton);
    CDisplayObjectContainer* const controls = keep_part(m_controls, middle, "ControlsComposition");
    if (controls) controls->set_size({1, 0.75f});
    for (const char* const text : {"LSText", "DText", "LText", "YText", "BText", "RText", "XText", "AText"}) center(part_of<CLabel>(controls, text));
}

// From 0x004B83DC.
void CLowerScreenMenu::find_background() {
    const CDisplayObjectContainer* const screen = m_composition.get();
    if (CSprite* const fade = keep_part(m_fade, screen, "Fade")) {
        fade->set_second_color(false);
        fade->set_order(-24000, false);
    }
    keep_part(m_samus_icon, m_middle.get(), "IconSamus");
    const auto as_sprite = [](CDisplayObject* part) { return part && is_a(*part, &CSprite::s_class) ? static_cast<CSprite*>(part) : nullptr; };
    if (CDisplayObject* const circle = keep_part(m_circle, screen, "CircleBackground")) {
        circle->set_position({0, 0}, Edge::kMiddle, Edge::kMiddle);
        circle->set_color({0, 0.4f, 0.6f, 1});
        one_color(as_sprite(circle));
    }
    if (CDisplayObject* const logo = keep_part(m_background_logo, screen, "BackgroundLogo")) {
        logo->set_color({0, 0.5f, 0.66f, 1});
        one_color(as_sprite(logo));
        logo->set_order(-20000, false);
    }
    const CDisplayObjectContainer* const intro = keep_part(m_intro, screen, "IntroComposition");
    if (CLabel* const text = keep_part(m_intro_text, intro, "IntroLabel")) {
        text->set_focusable(true);
        text->set_centered(true);
    }
    keep_part(m_intro_indicator, intro, "MenuTextIndicator");
    if (CDisplayObject* const background = part_of<CDisplayObject>(screen, "Background")) {
        background->set_color({0.34f, 0.57f, 0.84f, 1});   // @ 0x00795E04
        one_color(as_sprite(background));
    }
}

namespace {

CDisplayObjectContainer* make_box(PartRef<CDisplayObjectContainer>& kept, CDisplayObjectContainer* in, const char* name, const PartPlace& place) {
    CDisplayObjectContainer* const made = make_container(StringId(name), nullptr);
    kept = made;
    place_on_top(made, place);
    if (in) in->add(*made);
    return made;
}

CSprite* make_white_square(PartRef<CSprite>& kept, CDisplayObjectContainer* in, const char* name, bool enabled) {
    CSprite* const made = make_sprite(StringId(name), String("WhiteSquare"));
    kept = made;
    if (!made) return nullptr;
    place_on_top(made, {.m_position = {0, 0}, .m_size = {1, 1}, .m_enabled = enabled});
    made->set_color(kWhite);
    made->set_second_color(false);
    if (in) in->add(*made);
    return made;
}

}  // namespace

// From 0x004B8930.
void CLowerScreenMenu::make_top_gallery() {
    constexpr PartPlace kWhole{.m_position = {0, 0}, .m_size = {1, 1}};
    constexpr Vector2 kPicture{0.9575f, 221 / 240.0f};
    CDisplayObjectContainer* const gallery =
        make_box(m_top_gallery, m_composition.get(), "TopGalleryComposition", {.m_position = {0, 0}, .m_size = {1, 1}, .m_enabled = false});
    for (int i = 0; i < 4; ++i) {   // one picture, mirrored to the other three quarters
        const bool right = i % 2, low = i / 2;
        CSprite* const quarter = make_sprite(StringId(("TopGalleryBackground" + std::to_string(i)).c_str()), String("Mainmenubackground"));
        if (!quarter) continue;
        place_on_top(quarter, {.m_position = {right ? 0.5f : 0.0f, low ? 0.5f : 0.0f}, .m_size = {0.5f, 0.5f}});
        quarter->set_color(kWhite);
        flip(quarter, right, low);
        quarter->set_second_color(false);
        gallery->add(*quarter);
    }
    CDisplayObjectContainer* const images = make_box(m_images, gallery, "TopGalleryImagesComposition", kWhole);
    CDisplayObjectContainer* const incomplete =
        make_box(m_incomplete_images, images, "TopGalleryIncompleteImagesComposition", {.m_position = {0.0225f, 10 / 240.0f}, .m_size = kPicture});
    for (int i = 0; i < 4; ++i) {
        m_quarters[i].make("TopGalleryIncompleteImagesQuarterComposition" + std::to_string(i), incomplete,
                           {i % 2 ? 0.4775f : 0.0f, i / 2 ? 110 / 240.0f : 0.0f}, {0.48f, 0.4625f});
        m_quarters[i].set_state(0);
    }
    CDisplayObjectContainer* const complete =
        make_box(m_complete_images, images, "TopGalleryCompleteImagesComposition", {.m_position = {0, 0}, .m_size = kPicture});
    make_white_square(m_picture_right, complete, "TopScreenPictureRight", true);
    make_white_square(m_picture_left, complete, "TopScreenPictureLeft", true);
    make_white_square(m_picture_center, complete, "TopScreenPictureCenter", true);
    make_white_square(m_transition_right, complete, "TopScreenTransitionRight", false);
    make_white_square(m_transition_left, complete, "TopScreenTransitionLeft", false);
    make_white_square(m_transition_center, complete, "TopScreenTransitionCenter", false);
}

// What is seen when a picture is won. From 0x004B9BDC.
void CLowerScreenMenu::make_unlock() {
    constexpr PartPlace kHidden{.m_position = {0, 0}, .m_size = {0.9575f, 221 / 240.0f}, .m_enabled = false};
    CDisplayObjectContainer* const unlock = make_box(m_unlock, m_complete_images.get(), "TopGalleryCompleteImagesUnlockComposition", kHidden);
    CSprite* const flare = make_sprite(StringId("TopGalleryCompleteImagesUnlockComposition_FlareSprite"), String("Flare"));
    m_unlock_flare = flare;
    if (flare) {
        place_on_top(flare, {.m_position = {0, 0}, .m_size = {1, 1}, .m_across = Edge::kMiddle, .m_down = Edge::kMiddle, .m_enabled = false});
        flare->set_color(kWhite);
        unlock->add(*flare);
    }
    CDisplayObjectContainer* const bars = make_box(m_unlock_bars, unlock, "TopGalleryCompleteImagesUnlockComposition_BarsComposition", kHidden);

    // A picture made of one line of the texture.
    NamedValues line;
    line.set(StringId("TextureWidth"), 256);
    line.set(StringId("TextureHeight"), 256);
    line.set(StringId("AngleOffset"), 0);
    line.set(StringId("UPixelScale"), 95);
    line.set(StringId("VPixelScale"), 1);
    line.set(StringId("UPixelOffset"), 0);
    line.set(StringId("VPixelOffset"), 1);
    const String picture("UnlockHorizontalLine");
    sprite_sheets().add_item(String("gui/textures/texturehudmainmenu.bctex"), picture, line);

    static constexpr float kHeights[16] = {2, 2, 2, 8, 2, 4, 4, 2, 2, 8, 4, 2, 4, 2, 2, 4};                               // @ 0x006C6984
    static constexpr float kFromTop[16] = {10, 18, 28, 34, 56, 72, 84, 96, 130, 168, 180, 192, 206, 212, 220, 230};      // @ 0x006C6944
    for (int i = 0; i < 16; ++i) make_bar(i, picture, bars, kHeights[i]);
    for (int i = 0; i < 16; ++i) {
        const float down = kFromTop[i] / 240;
        if (CSprite* const left = m_bars_left[i].get()) left->set_position({0.5f, down}, Edge::kOrigin, Edge::kOrigin);
        if (CSprite* const right = m_bars_right[i].get()) right->set_position({0.2625f, down}, Edge::kOrigin, Edge::kOrigin);
    }
}

void CLowerScreenMenu::make_bar(int number, const String& picture, CDisplayObjectContainer* in, float height) {
    const auto make = [&](PartRef<CSprite>& kept, const char* name) {
        CSprite* const made = make_sprite(StringId((name + std::to_string(number)).c_str()), picture);
        kept = made;
        if (!made) return made;
        made->set_stage(kStageUp);
        made->set_autosize(false);
        made->set_size({0.2375f, height * kTall});
        made->set_color({1, 1, 1, 0.7f});
        made->set_enabled(true);
        made->set_focusable(false);
        made->set_focus_number(-1);
        return made;
    };
    if (CSprite* const left = make(m_bars_left[number], "TopGalleryCompleteImagesUnlockComposition_BarsSpriteLeft_")) {
        flip(left, true, left->m_flipped_down);
        if (in) in->add(*left);
    }
    if (CSprite* const right = make(m_bars_right[number], "TopGalleryCompleteImagesUnlockComposition_BarsSpriteRight_")) {
        if (in) in->add(*right);
    }
}

// From 0x004BA268.
void CLowerScreenMenu::make_top_text_and_fade() {
    CDisplayObjectContainer* const screen = m_composition.get();
    auto* const text = new CLabel;
    start_widget(*text, StringId("TopScreenLabel"), nullptr);
    m_top_text = text;
    place_on_top(text, {.m_position = {0.03125f, 0.4375f}, .m_size = {0.9375f, 0.125f}, .m_enabled = false});
    text->set_color(kWhite);
    text->set_font(String("digital_hefty"));
    text->set_text(String("MessageFontHefty"));
    text->set_align(1);
    text->set_centered(true);
    if (screen) screen->add(*text);

    CSprite* const fade = make_sprite(StringId("TopScreenFade"), String("WhiteSquare"));
    m_top_fade = fade;
    if (!fade) return;
    place_on_top(fade, {.m_position = {0, 0}, .m_size = {1, 1}, .m_enabled = false});
    fade->set_color({0, 0, 0, 1});
    fade->set_second_color(false);
    fade->set_order(-24000, false);
    if (screen) screen->add(*fade);
}

// From 0x004BA7C8.
void CLowerScreenMenu::make_gallery_texts() {
    CDisplayObjectContainer* const gallery = keep_part(m_gallery, m_composition.get(), "GalleryComposition");
    if (gallery) gallery->set_size({1, 0.75f});
    keep_part(m_gallery_text, gallery, "GalleryLabel");
    auto* const text = new CLabel;
    start_widget(*text, StringId("GalleryChozoExtraLabel"), nullptr);
    m_gallery_extra_text = text;
    text->set_stage(kStageDown);
    text->set_position({0.3195f, 0.3135f}, Edge::kOrigin, Edge::kOrigin);
    text->set_autosize(false);
    text->set_size({0.31249f, 0.12501f});
    text->set_scale({1, 1});
    text->set_color({1, 0, 0, 1});
    text->set_enabled(false);
    text->set_focusable(false);
    text->set_focus_number(-1);
    text->set_font(String("digital_big"));
    text->set_align(1);
    text->set_text(String("2d   "));
    text->set_autosize(false);
    text->set_outlined(false);
    text->set_centered(true);
    if (gallery) gallery->add(*text);
}

// From 0x004BABB4.
void CLowerScreenMenu::find_gallery_arrows() {
    const CDisplayObjectContainer* const gallery = m_gallery.get();
    const auto find_arrow = [gallery](MenuButton& arrow, const std::string& name) {
        find_button<CDisplayObject>(arrow, gallery, name + "Base", name, name + "Highlight", kGalleryArrow);
        leave_out_of_order(arrow);
    };
    find_arrow(m_gallery_left, "ArrowLeft");
    find_arrow(m_gallery_right, "ArrowRight");
    one_color(part_of<CSprite>(gallery, "ArrowLeftBase"));
    one_color(part_of<CSprite>(gallery, "ArrowRightBase"));
}

// From 0x004BB0BC.
void CLowerScreenMenu::find_slots() {
    for (int i = 0; i < 3; ++i) {
        FileSlot slot;
        slot.m_container = part_of<CDisplayObjectContainer>(m_middle.get(), "ButtonMenuHuge" + std::to_string(i + 1));
        slot.m_background = part_of<CSprite>(slot.m_container, "Background");
        slot.m_colors = kSlot;
        slot.m_selected_picture = "ButtonInfo_Selectednormal";   // @ 0x00795E3C
        slot.m_normal_picture = "ButtonInfo_Normal";             // @ 0x00795E50
        m_slots.append(slot);
    }
    for (FileSlot& slot : m_slots)
        if (slot.m_background) slot.m_background->set_focusable(true);
    for (FileSlot& slot : m_slots) {
        const CDisplayObjectContainer* const in = slot.m_container;
        keep_part(slot.m_number, in, "SlotID");
        keep_part(slot.m_energy, in, "SlotEnergy");
        const auto* const tanks = part_of<CDisplayObjectContainer>(in, "EnergyTanksContainerComposition");
        for (int i = 0; i < 10; ++i) keep_part(slot.m_tanks[i], tanks, "Tank" + std::to_string(i + 1));
        keep_part(slot.m_reserve_energy, in, "ReserveTankE");
        keep_part(slot.m_reserve_special, in, "ReserveTankS");
        keep_part(slot.m_reserve_missiles, in, "ReserveTankM");
        keep_part(slot.m_icon, in, "SlotIcon");
        keep_part(slot.m_metroids, in, "SlotMetroids");
        keep_part(slot.m_difficulty, in, "SlotDifficulty");
        keep_part(slot.m_completion, in, "SlotCompletion");
        keep_part(slot.m_time, in, "SlotTime");
        keep_part(slot.m_new_game, in, "SlotNewGame");
        keep_part(slot.m_federation, in, "SlotFederation");
        keep_part(slot.m_weave, in, "SlotTrama");
    }
}

}  // namespace msr::game
