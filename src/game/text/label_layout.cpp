#include "game/text/label_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "crt/arm_float.h"

namespace msr::text {

namespace {

constexpr char16_t kSpace = u' ', kRoom = 9, kNewLine = 10;

std::string narrow(const std::u16string& text) {   // @ 0x0013C738
    std::string out;
    for (const char16_t c : text) {
        if (!(c & 0xFF))
            break;
        out += static_cast<char>(c);
    }
    return out;
}

// For reading a number: what isn't ASCII ends it.
std::string ascii(std::u16string_view text) {
    std::string out;
    for (const char16_t c : text)
        out += c < 0x80 ? static_cast<char>(c) : '?';
    return out;
}

void leave_room(std::u16string& text, int pixels) {
    text += kRoom;
    if (pixels & 0xFF)
        text += static_cast<char16_t>(pixels & 0xFF);
}

float line_height(const LabelSettings& label, const LabelParts& parts) {
    return label.m_line_height >= 0 ? static_cast<float>(label.m_line_height) : static_cast<float>(parts.bottom_of(kSpace));
}

// One line, from where the text goes on.
class LineMaker {
 public:
    LineMaker(std::u16string_view text, size_t& at, const LabelSettings& label, const StageScale& stage, const LabelParts& parts, LabelLine& line)
        : text_(text), at_(at), label_(label), stage_(stage), parts_(parts), line_(line), pen_(line.m_position.x) {}

    // True when the page ends with it.
    bool make() {
        for (; !page_ends_ && !line_ends_ && at_ < text_.size(); ++at_)
            take(text_[at_]);
        return page_ends_;
    }

 private:
    void take(char16_t c) {
        if (in_mark_)
            take_in_mark(c);
        else if (pending_)
            add(c);
        else if (label_.m_marks && c == u'@')
            in_mark_ = true;
        else if (c == kNewLine || (label_.m_marks && c == u'|'))
            line_ends_ = true;
        else if (c && c < kNewLine)
            pending_ = c;
        else
            add(c);
    }

    // After an @. Two of them are one @, and @| ends the page.
    void take_in_mark(char16_t c) {
        switch (c) {
            case u'|': in_mark_ = false; page_ends_ = true; break;
            case u'@': in_mark_ = false; add(c); break;
            case u'[': break;
            case u':': after_colon_ = true; break;
            case u']':
                if (!name_.empty())
                    add_mark();
                name_.clear();
                scale_.clear();
                in_mark_ = after_colon_ = false;
                break;
            default: (after_colon_ ? scale_ : name_) += c;
        }
    }

    bool has_something() const { return !line_.m_text.empty() || !line_.m_marks.empty(); }

    // The line ends at its last space. False when it has none.
    bool back_to_space() {
        line_ends_ = true;
        if (!has_space_)
            return false;
        has_space_ = false;
        line_.m_width = space_width_;
        line_.m_text = space_text_;
        line_.m_marks = space_marks_;
        at_ = space_at_;
        return true;
    }

    void add(char16_t c) {
        const float advance = static_cast<float>(parts_.width_of(c));
        const int least = label_.m_least_width;
        float width = advance;
        if (!pending_ && least > 0)
            width = static_cast<float>(std::max(least, crt::to_s32(advance)));
        const float part = stage_.parts({width, static_cast<float>(parts_.bottom_of(c))}).x;
        const float line_width = line_.m_width + part;
        if (line_width > label_.m_width && has_something()) {
            if (!back_to_space() && at_ && --at_ && text_[at_] >= 1 && text_[at_] <= kRoom)
                --at_;
            return;
        }
        int left = 0, right = 0;
        if (least > 0) {
            if (const int room = crt::to_s32(static_cast<float>(least) - advance + 0.5f); room > 0) {
                left = crt::to_s32(static_cast<float>(room) * 0.5f);
                right = room - left;
            }
        }
        if (c == kSpace) {
            has_space_ = true;
            space_at_ = at_;
            space_text_ = line_.m_text;
            space_width_ = line_.m_width;
            space_marks_ = line_.m_marks;
        }
        if (left > 0)
            leave_room(line_.m_text, left);
        if (pending_)
            line_.m_text += pending_;
        pending_ = 0;
        line_.m_text += c;
        if (right > 0)   // a slip of the original's: the 9 and the room are one character, which the font hasn't got
            line_.m_text += static_cast<char16_t>((right & 0xFF) << 8 | kRoom);
        pen_ += part;
        line_.m_width = line_width;
    }

    void add_mark() {
        LabelMark mark{.m_position = {pen_, line_.m_position.y}};
        int pixels = 0;
        if (name_[0] >= u'0' && name_[0] <= u'9') {
            mark.m_kind = LabelMark::kNumbered;
            mark.m_number = static_cast<uint8_t>(name_[0] - u'0');
            unsigned code = 0;   // FIX (A): the original copies only half of the number, and has what was on its stack when there is none
            std::sscanf(ascii(std::u16string_view(name_).substr(1)).c_str(), "%x", &code);
            mark.m_code = static_cast<uint16_t>(code);
            // It gets no room: the original asks the font for the picture's width at 0x00449E60, which always answers that there is none.
        } else {
            mark.m_kind = LabelMark::kNamed;
            mark.m_name = narrow(name_);
            if (!scale_.empty())
                std::sscanf(ascii(scale_).c_str(), "%f", &mark.m_scale);
            std::optional<Vector2> size;
            if (!label_.m_pictures_end.empty()) {
                size = parts_.picture(mark.m_name + label_.m_pictures_end);
                if (size)
                    mark.m_name += label_.m_pictures_end;
            }
            if (!size)
                size = parts_.picture(mark.m_name);
            if (!size)
                return;
            pixels = std::min(crt::to_s32(stage_.pixels(stage_.parts(*size)).x), 255);
        }
        pixels &= 0xFF;
        const float line_width = line_.m_width + static_cast<float>(pixels) * stage_.parts({1, 1}).x;
        if (line_width >= label_.m_width && has_something()) {
            if (!back_to_space())
                while (at_ && text_[at_--] != u'@') {
                }
            return;
        }
        line_.m_marks.push_back(mark);
        leave_room(line_.m_text, pixels);
        line_.m_width = pen_ = line_width;
    }

    std::u16string_view text_;
    size_t& at_;
    const LabelSettings& label_;
    const StageScale& stage_;
    const LabelParts& parts_;
    LabelLine& line_;
    float pen_;
    bool line_ends_ = false, page_ends_ = false;
    char16_t pending_ = 0;                        // 1 to 9, for the next character
    bool in_mark_ = false, after_colon_ = false;
    std::u16string name_, scale_;
    // The line as it was before its last space.
    bool has_space_ = false;
    size_t space_at_ = 0;
    std::u16string space_text_;
    float space_width_ = 0;
    std::vector<LabelMark> space_marks_;
};

}  // namespace

Vector2 StageScale::parts(const Vector2& pixels) const {
    return {m_across * (m_unit.x * pixels.x), m_down * (m_unit.y * pixels.y)};
}

Vector2 StageScale::pixels(const Vector2& parts) const {
    return {std::floor(m_width * parts.x / m_unit.x + 0.5f), std::floor(m_height * parts.y / m_unit.y + 0.5f)};
}

std::vector<LabelPage> lay_out(std::u16string_view text, const LabelSettings& label, const StageScale& stage, const LabelParts& parts) {
    const Vector2 step = stage.parts({0, line_height(label, parts)});
    std::vector<LabelPage> pages;
    size_t at = 0;
    while (at < text.size()) {
        LabelPage& page = pages.emplace_back();
        Vector2 place{0, 0};
        bool page_ends;
        do {
            LabelLine& line = page.m_lines.emplace_back();
            line.m_position = place;
            page_ends = LineMaker(text, at, label, stage, parts, line).make();
            place.x += step.x;
            place.y += step.y;
            page.m_width = std::max(page.m_width, line.m_width) + step.x;
            page.m_height += step.y;
        } while (at < text.size() && !page_ends && page.m_lines.size() < label.m_lines_per_page);
    }
    return pages;
}

void align(LabelPage& page, int32_t how, float width, float scale) {
    for (LabelLine& line : page.m_lines) {
        float shift = 0;
        if (how == 1)
            shift = (width * scale - line.m_width) * 0.5f;
        else if (how == 2)
            shift = width * scale - line.m_width;
        line.m_shift = shift;
        for (LabelMark& mark : line.m_marks)
            mark.m_shift = shift / scale;
    }
}

int32_t lines_shown(const LabelSettings& label, float height, const StageScale& stage, const LabelParts& parts) {
    if (label.m_lines_shown >= 0)
        return label.m_lines_shown;
    const uint32_t line = label.m_line_height >= 0 ? static_cast<uint32_t>(label.m_line_height) : parts.bottom_of(kSpace);
    if (!line)
        return 1;
    const uint32_t count = crt::to_u32(std::floor(stage.pixels({0, height}).y / static_cast<float>(line)));
    return count ? static_cast<int32_t>(count) : 1;
}

namespace {

// What comes before a character: 0, or a 1 to 9 that belongs to it.
template <class Seen>
void for_each_glyph(std::u16string_view text, Seen seen) {
    char16_t before = 0;
    for (const char16_t c : text) {
        const bool leads = before == 0 && c >= 1 && c <= 9;
        if (!leads) seen(before, c);
        before = leads ? c : 0;
    }
}

}  // namespace

int32_t glyphs_in(std::u16string_view text) {
    int32_t count = 0;
    for_each_glyph(text, [&](char16_t, char16_t) { ++count; });
    return count;
}

uint32_t width_in(std::u16string_view text, const Font& font) {
    uint32_t width = 0;
    for_each_glyph(text, [&](char16_t before, char16_t c) { width += before == 9 ? c : font.width_of(c); });
    return width;
}

}  // namespace msr::text
