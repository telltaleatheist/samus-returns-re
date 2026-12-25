// What the main menu keeps for its states, made once its parts are there: the texts of its message, what answers a touch of a
// button, and its 50 states. docs/menus.md, "How the main menu is made".
#include "game/menus/main_menu.h"

#include <iterator>
#include <memory>
#include <tuple>

#include "game/menus/label.h"
#include "game/menus/sprite.h"

namespace msr::game {

namespace {

struct MessageInCode {
    const char* text;
    bool keeps_circle_coming, keeps_circle_going;
    int32_t next_state;
    bool m1C;
};
// From 0x004B373C. Five have no text in the code.
constexpr MessageInCode kMessages[] = {
    {"#GUI_AMIIBO_FUSION_MODE_UNLOCKED", false, false, 42, false},   // 0
    {"#GUI_AMIIBO_WELCOME_OPTIONS", false, false, 28, true},   // 1
    {"#GUI_AMIIBO_METROID_MARKER_HELP", false, false, 28, true},   // 2
    {"#GUI_AMIIBO_RESERVE_TANK_HELP", false, false, 28, true},   // 3
    {"#GUI_AMIIBO_UNSUPPORTED", false, false, 28, true},   // 4
    {"#GUI_AMIIBO_UNREGISTERED", false, false, 47, true},   // 5
    {"#GUI_AMIIBO_ALREADY_UNLOCKED", false, false, 28, true},   // 6
    {"#GUI_AMIIBO_WIFI_DISABLED_2DS_NEW_3DS", false, false, 42, false},   // 7
    {"#GUI_AMIIBO_WIFI_DISABLED_3DS", false, false, 42, false},   // 8
    {"#GUI_AMIIBO_READ_FAILED", false, false, 42, false},   // 9
    {"#GUI_AMIIBO_FUSION_MODE_ALREADY_UNLOCKED", false, false, 28, true},   // 10
    {"#GUI_AMIIBO_FUSION_MODE_NOT_UNLOCKED", false, false, 28, true},   // 11
    {"#GUI_AMIIBO_FUSION_MODE_WELCOME", false, false, 28, true},   // 12
    {"#GUI_AMIIBO_FUSION_MODE_REMAINDER", false, false, 28, true},   // 13
    {"#GUI_MSG_GALLERY_CHOZO_UNLOCKED", true, true, 23, true},   // 14
    {"", false, false, 49, true},   // 15
    {"", false, false, 49, true},   // 16
    {"", false, false, 28, true},   // 17
    {"", false, false, 28, true},   // 18
    {"#GUI_AMIIBO_ART_GALLERY_NOT_UNLOCKED", false, false, 28, true},   // 19
    {"#GUI_AMIIBO_NFC_READER_UPDATE", false, false, 42, false},   // 20
    {"#GUI_AMIIBO_IR_ERROR", false, false, 42, false},   // 21
    {"#GUI_AMIIBO_NFC_READER_ERROR", false, false, 42, false},   // 22
    {"", false, false, 11, false},   // 23
};

// @ 0x006C6164
constexpr MenuState kStates[] = {
    {},   // 0
    {},   // 1
    {},   // 2
    {},   // 3
    {},   // 4
    {},   // 5
    {},   // 6
    {},   // 7
    {},   // 8
    {},   // 9
    {},   // 10
    {0x4A8F88, 0x4E4170, 0x4AC268, 0x4C76E0, 0x4C8990, 0x4AE43C, 0x4AE438},   // 11
    {0x4C228C, 0x4C105C, 0x4C5538, 0x4D5990, 0x4D3518, 0x4C8358, 0x4C82E0},   // 12
    {0x4C29EC, 0x4C112C, 0x4C5B38, 0x4D6730, 0x4D3AEC, 0x4C86B0, 0x4CB9E0},   // 13
    {0x4D9A90, 0x4D662C, 0x4DD144, 0x4E0994, 0x4DFF3C, 0x4DD4F4, 0x4E30A8, {0x4E30C8, 0x4D2F64, 0x4D2F68, 0x4D2F6C}},   // 14
    {},   // 15
    {},   // 16
    {},   // 17
    {0x4CC6CC, 0x4CA0DC, 0x4D1D54, 0x4DDF60, 0x4DD578, 0x4D4108, 0x4D3E94, {0x4E0EA8, 0x4E0F90, 0x4E1058, 0x4D2F6C}},   // 18
    {},   // 19
    {},   // 20
    {},   // 21
    {0x4DF3FC, 0x4DE568, 0x4DFF38, 0x4E33D8, 0x4E26D8, 0x4E0988, 0x4E0968, {0x4E39B8, 0x4E3B40, 0x4D2F68, 0x4D2F6C}},   // 22
    {0x4AED80, 0x4AD42C, 0x4BF370, 0x4CB064, 0x4C9684, 0x4C0F80, 0x4C0DDC, {0x4D94BC, 0x4D954C, 0x4D95E0, 0x4D9710}},   // 23
    {0x4B2B40, 0x4AE0D8, 0x4BFFB0, 0x4D123C, 0x4CA4BC, 0x4C201C, 0x4C2018},   // 24
    {},   // 25
    {0x4AE440, 0x4AD01C, 0x4DA8C8, 0x4CA6E4, 0x4C8EE4, 0x4C0D58, 0x4C0B68, {0x4D7EC0, 0x4D7F50, 0x4D7FE4, 0x4D8078}},   // 26
    {0x4AE0FC, 0x4ACF64, 0x4D0E20, 0x4CA4D8, 0x4C8EE0, 0x4BFFB8, 0x4AE438},   // 27
    {0x4AC888, 0x4ABDB8, 0x4AD72C, 0x4C8748, 0x4C734C, 0x4B2A9C, 0x4BF400},   // 28
    {0x4BF5E0, 0x4AF6B8, 0x4C1054, 0x4D1978, 0x4CC24C, 0x4AE43C, 0x4C21B8},   // 29
    {0x4C1740, 0x4BFD98, 0x4C46D4, 0x4D4AF8, 0x4D1DF4, 0x4C7594, 0x4AE438},   // 30
    {0x4C779C, 0x4C5374, 0x4C93E8, 0x4DC45C, 0x4D816C, 0x4CAFC4, 0x4AE438},   // 31
    {0x4C1BC4, 0x4BFEEC, 0x4C4EA0, 0x4D4D48, 0x4D1DF8, 0x4C7640, 0x4AE438},   // 32
    {0x4AC328, 0x4A9400, 0x4AD18C, 0x4C7BF0, 0x4C5438, 0x4AEC7C, 0x4AE438},   // 33
    {0x4A94C0, 0x4A8F64, 0x4AD018, 0x4C76E0, 0x4C8990, 0x4AE43C, 0x4AE438},   // 34
    {0x4C91B8, 0x4C76E4, 0x4CA968, 0x4DD264, 0x4DBE48, 0x4AE43C, 0x4D15B8},   // 35
    {0x4DE558, 0x4DDF5C, 0x4DF3A8, 0x4E26D4, 0x4E1EE0, 0x4DFEB4, 0x4DFEA8},   // 36
    {0x4DB400, 0x4D7D18, 0x4DD1BC, 0x4E1578, 0x4E0220, 0x4DDCC0, 0x4DDBE4},   // 37
    {0x4D1DFC, 0x4D1450, 0x4D4F98, 0x4DEA68, 0x4DDFFC, 0x4D7C94, 0x4D7B58, {0x4E1194, 0x4E1244, 0x4D2F68, 0x4D2F6C}},   // 38
    {0x4DD268, 0x4D1494, 0x4DDD80, 0x4DEC60, 0x4DE0D4, 0x4AE43C, 0x4D7DE8},   // 39
    {0x4DDD44, 0x4D2E94, 0x4D7D58, 0x4DF474, 0x4DEB60, 0x4DBDB0, 0x4DF29C, {0x4E33E0, 0x4E1C30, 0x4D2F68, 0x4D2F6C}},   // 40
    {0x4DF32C, 0x4DE318, 0x4DFEA4, 0x4E3240, 0x4E2450, 0x4E0954, 0x4E0930, {0x4E3814, 0x4E39A4, 0x4D2F68, 0x4D2F6C}},   // 41
    {0x4D8170, 0x4D57C4, 0x4DC6AC, 0x4E07C8, 0x4DFACC, 0x4DD46C, 0x4DD278, {0x4E1F84, 0x4E2014, 0x4E20B8, 0x4D2F6C}},   // 42
    {0x4E07B8, 0x4DFAC8, 0x4E1140, 0x4E34C8, 0x4E33DC, 0x4AE43C, 0x4E12E8},   // 43
    {0x4DDDD4, 0x4DD4F0, 0x4DE314, 0x4E1D2C, 0x4E12F4, 0x4DF320, 0x4DF2FC, {0x4E34CC, 0x4E3660, 0x4D2F68, 0x4D2F6C}},   // 44
    {0x4E12D8, 0x4E113C, 0x4E1CD8, 0x4E3670, 0x4E366C, 0x4AE43C, 0x4E1F78},   // 45
    {0x4DF2C0, 0x4DE310, 0x4DFEA0, 0x4E323C, 0x4E21CC, 0x4E0924, 0x4E0900, {0x4E3674, 0x4E3808, 0x4D2F68, 0x4D2F6C}},   // 46
    {0x4BF8D4, 0x4AF704, 0x4C10C4, 0x4D1AC4, 0x4CC398, 0x4C2810, 0x4C26F4, {0x4DD020, 0x4DD0B0, 0x4D2F68, 0x4D2F6C}},   // 47
    {0x4C5628, 0x4C2894, 0x4C835C, 0x4D9810, 0x4D639C, 0x4CA0D8, 0x4CA008, {0x4DE31C, 0x4DE4C4, 0x4D2F68, 0x4D2F6C}},   // 48
    {0x4AC264, 0x4A8F64, 0x4DF588, 0x4C76E0, 0x4E1F64, 0x4AE43C, 0x4AE438},   // 49
};

}  // namespace

void CLowerScreenMenu::make_messages() {
    static_assert(std::size(kMessages) == std::tuple_size_v<decltype(m_messages)>);
    for (size_t i = 0; i < m_messages.size(); ++i) {
        const MessageInCode& in_code = kMessages[i];
        m_messages[i] = {String(in_code.text), in_code.keeps_circle_coming, in_code.keeps_circle_going, in_code.next_state, in_code.m1C};
    }
}

// From 0x004BDA30. A part that isn't there gets no handler (0x006AD0CC).
void CLowerScreenMenu::add_touch_handlers() {
    const auto add = [this](CDisplayObject* part, MenuFunction function) {
        if (!part) return;
        part->add_handler(EventKind::kTouchPressed, std::make_unique<MenuEventHandler>(*this, function), nullptr,
                          uint32_t(EventPhase::kAtWidget));
    };
    constexpr MenuFunction kAccept = 0x4C543C, kFile = 0x4CBA04, kText = 0x4CC098;
    add(m_back.m_base, 0x4C54B8);
    add(m_accept.m_base, kAccept);
    add(m_copy.m_base, 0x4CB5A0);
    add(m_erase.m_base, 0x4D1708);
    add(m_big_buttons[0].m_base, 0x4CB2F4);
    add(m_big_buttons[1].m_base, 0x4CB39C);
    add(m_big_buttons[2].m_base, 0x4CB448);
    add(m_big_buttons[3].m_base, 0x4CB4F4);
    for (const FileSlot& slot : m_slots) add(slot.m_background, kFile);
    add(m_intro_text.get(), kText);
    add(m_info_big.get(), kText);
    add(m_pop_up_accept.m_base, kAccept);
    add(m_up.m_base, 0x4AF668);
    add(m_down.m_base, 0x4C1004);
    add(m_gallery_left.m_base, 0x4CBF0C);
    add(m_gallery_right.m_base, 0x4D17F0);
}

// From 0x004BDD24.
void CLowerScreenMenu::list_states() {
    for (const MenuState& state : kStates) m_states.append(state);
}

}  // namespace msr::game
