#include "game/menus/button_sign.h"

#include <string>
#include <string_view>

#include "game/input/inputs.h"
#include "game/menus/label.h"
#include "game/menus/label_items.h"
#include "game/menus/menu_calls.h"
#include "game/menus/sprite_sheet.h"
#include "game/menus/stage.h"
#include "game/text/button_signs.h"
#include "game/text/fonts.h"

namespace msr::game {

namespace {

struct ButtonPicture {
    std::string_view name;
    uint64_t input;
    std::string_view end;   // what the names of its sheet's other letters end in
    float wider = 1.7f;     // how much more room than the picture's a text has
};
constexpr ButtonPicture kPictures[] = {{"A", kInputA, ""}, {"B", kInputB, ""}, {"X", kInputX, ""}, {"Y", kInputY, ""}, {"A_01", kInputA, "_01"}, {"B_01", kInputB, "_01"},
                                       {"L", kInputL, ""}, {"R", kInputR, ""}, {"LS", kInputStickX, "", 2.5f}, {"D-LEFT", kInputLeft, ""}, {"D-RIGHT", kInputRight, ""},
                                       {"D-UP", kInputUp, ""}, {"D-DOWN", kInputDown, ""}, {"START", kInputStart, ""}};

class SignOfPlayer final : public ButtonSign {
 public:
    explicit SignOfPlayer(const ButtonPicture& picture) : m_of(picture) { read(); }
    ~SignOfPlayer() override { hide(); }

    void read() override {
        hide();
        m_text = text::g_button_sign(m_of.input);
        m_other.clear();
        if (m_text.size() != 1 || std::u16string_view(u"ABXY").find(m_text[0]) == std::u16string_view::npos) return;
        m_other = String((std::string(1, char(m_text[0])) + std::string(m_of.end)).c_str());
        if (other_picture()) m_text.clear();
    }

    bool is_text() const override { return !m_text.empty(); }
    SpriteItem* other_picture() const override { return *m_other.c_str() ? sprite_sheets().item(m_other) : nullptr; }

    void show(const Placement& now, int32_t order) override {
        if (!is_text() || now.m_stage == Placement::kParentsStage) return hide();
        const text::Font* const font = text::g_fonts ? text::g_fonts->get(now.m_stage, "digital_medium") : nullptr;
        if (!font) return;
        if (!m_item) {
            m_stage = now.m_stage;
            m_item = put_text_on(m_stage, *font);
            if (!m_item) return;
            items::set_text(*m_item, m_text);
        }
        const text::StageScale scale = scale_of(m_stage);
        const Vector2 room{now.m_size.x * now.m_scale.x, now.m_size.y * now.m_scale.y};
        const auto size = [&] { return scale.parts({float(text::width_in(m_text, *font)), float(font->line_height())}); };
        if (m_text.size() > 1 && size().x > room.x * m_of.wider) {   // smaller letters can't be read on so few pixels, so it is cut
            while (m_text.size() > 1 && size().x > room.x * m_of.wider) m_text.pop_back();
            items::set_text(*m_item, m_text);
        }
        const Vector2 corner = now.origin_in({1, 1}), whole = size();
        const Vector2 at = at_whole_pixels(m_stage, {corner.x + (room.x - whole.x) * 0.5f, corner.y + (room.y - whole.y) * 0.5f});
        items::set_place(*m_item, in_camera(m_stage, at), now.m_depth, scale.m_unit);
        items::set_color(*m_item, on_screen(now.m_color, kBrighter));
        items::set_order(*m_item, order);
        items::set_shown(*m_item, now.m_visible && now.m_color.a > 0);
    }

    void hide() override {
        take_off(m_item, m_stage);
        m_item = nullptr;
    }

 private:
    static constexpr float kBrighter = 1.5f;    // than the picture, whose circle is mostly full

    const ButtonPicture& m_of;
    std::u16string m_text;
    String m_other{""};
    LineItem* m_item = nullptr;
    int32_t m_stage = 0;
};

}  // namespace

std::unique_ptr<ButtonSign> button_sign(const String& picture) {
    if (!text::g_button_sign) return nullptr;
    for (const ButtonPicture& each : kPictures)
        if (each.name == picture.c_str()) return std::make_unique<SignOfPlayer>(each);
    return nullptr;
}

}  // namespace msr::game
