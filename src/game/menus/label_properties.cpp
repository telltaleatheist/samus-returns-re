// What scripts and layouts set and call by name on a label and a text. docs/menus.md, "Labels".
#include <optional>

#include "game/menus/label.h"
#include "game/menus/menu_text.h"

namespace msr::game {

namespace {

// @ 0x004EFFAC
std::optional<int32_t> align_called(const String& name) {
    constexpr const char* kNames[] = {"Left", "Centered", "Right"};
    for (int32_t i = 0; i < 3; ++i)
        if (name == kNames[i]) return i;
    return std::nullopt;
}

String as_text(int32_t number) { return String(std::to_string(number).c_str()); }

}  // namespace

bool CLabel::set_property(uint32_t name, bool value) {
    switch (name) {
        case "Outline"_name: set_outlined(value); return true;
        case "IgnoreTextWidthAutosize"_name:
            m_keeps_width = value;
            stage_changed();
            return true;
        default: return CDisplayObject::set_property(name, value);
    }
}

bool CLabel::set_property(uint32_t name, int32_t value) {
    switch (name) {
        case "Text"_name: set_text(as_text(value)); return true;
        case "CurrentPage"_name: set_page(value); return true;
        case "MinCharWidth"_name: m_layout.m_least_width = value; break;
        case "MaxVisibleLines"_name: m_layout.m_lines_shown = value; break;
        case "MaxLinesPerPage"_name: m_layout.m_lines_per_page = uint32_t(value); break;
        case "LineHeightOverride"_name: m_layout.m_line_height = value; break;
        default: return CDisplayObject::set_property(name, value);
    }
    stage_changed();
    return true;
}

bool CLabel::set_property(uint32_t name, float value) {
    if (name != "MaxTextWidth"_name) return CDisplayObject::set_property(name, value);
    m_layout.m_width = value;
    stage_changed();
    return true;
}

bool CLabel::set_property(uint32_t name, const String& value) {
    switch (name) {
        case "Font"_name: set_font(value); return true;
        case "Text"_name: set_text(value); return true;
        case "TextAlignment"_name:
            if (const std::optional<int32_t> align = align_called(value)) set_align(*align);
            return true;
        case "EmbeddedSpritesSuffix"_name:   // counts from the next time it is laid out
            m_layout.m_pictures_end = value.c_str();
            needs_redraw();
            return true;
        default: return CDisplayObject::set_property(name, value);
    }
}

CallAnswer CLabel::call(uint32_t name, const CallArguments* arguments) {
    const auto is = [&](uint32_t wanted, const char* letters) { return name == wanted && (!arguments || arguments->are(letters)); };
    if (is("GetCurrentPage"_name, "")) return arguments ? CallAnswer(m_page) : WhatIsOnTop{};
    if (is("GetNumPages"_name, "")) return arguments ? CallAnswer(int32_t(m_pages.size())) : WhatIsOnTop{};
    if (is("SetParseSpecialCharacters"_name, "b")) {
        if (!arguments) return WhatIsOnTop{};
        set_marks(arguments->yes(0));
        return NoAnswer{};
    }
    return CDisplayObject::call(name, arguments);
}

bool CText::set_property(uint32_t name, int32_t value) {
    if (name != "Text"_name) return CDisplayObject::set_property(name, value);
    set_text(as_text(value));
    return true;
}

bool CText::set_property(uint32_t name, const String& value) {
    switch (name) {
        case "Font"_name: set_font(value); return true;
        case "Text"_name: set_text(value); return true;
        case "TextAlignment"_name:
            if (const std::optional<int32_t> align = align_called(value)) set_align(*align);
            return true;
        default: return CDisplayObject::set_property(name, value);
    }
}

}  // namespace msr::game
