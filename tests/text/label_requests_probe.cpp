// Our side of tests/text/label_requests.py. stdin: a label to a line, numbers as they lie in memory; stdout: its lines and pages.
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>

#include "crt/arm_float.h"
#include "game/text/label_layout.h"

using namespace msr;

namespace {

struct Parts : text::LabelParts {
    std::map<char16_t, std::pair<uint32_t, uint32_t>> m_characters;   // each one's width and bottom
    std::map<std::string, Vector2> m_pictures;

    uint32_t width_of(char16_t c) const override { return m_characters.at(c).first; }
    uint32_t bottom_of(char16_t c) const override { return m_characters.at(c).second; }
    std::optional<Vector2> picture(const std::string& name) const override {
        const auto found = m_pictures.find(name);
        return found == m_pictures.end() ? std::nullopt : std::optional(found->second);
    }
};

unsigned bits(float x) { return std::bit_cast<unsigned>(x); }

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        const auto real = [&words] { uint32_t n = 0; words >> n; return std::bit_cast<float>(n); };
        const auto number = [&words] { int n = 0; words >> n; return n; };
        text::StageScale stage{real(), real(), real(), real(), {real(), real()}};
        text::LabelSettings label;
        label.m_width = real();
        label.m_lines_per_page = static_cast<uint32_t>(number());
        label.m_line_height = number();
        label.m_align = number();
        label.m_marks = number() != 0;
        label.m_lines_shown = number();
        label.m_least_width = number();
        words >> label.m_pictures_end;
        if (label.m_pictures_end == "-")
            label.m_pictures_end.clear();
        const Vector2 size{real(), real()};
        const float scale = real();
        Parts parts;
        for (int left = number(); left > 0; --left) {
            const auto c = static_cast<char16_t>(number());
            const auto width = static_cast<uint32_t>(number());
            parts.m_characters[c] = {width, static_cast<uint32_t>(number())};
        }
        for (int left = number(); left > 0; --left) {
            std::string name;
            words >> name;
            const auto width = static_cast<float>(number());
            parts.m_pictures[name] = {width, static_cast<float>(number())};
        }
        std::u16string text;
        for (int left = number(); left > 0; --left)
            text += static_cast<char16_t>(number());

        std::vector<text::LabelPage> pages = text::lay_out(text, label, stage, parts);
        text::align(pages.at(0), label.m_align, size.x, scale);
        std::printf("shown %d", text::lines_shown(label, size.y, stage, parts));
        for (const text::LabelPage& page : pages) {
            std::printf(" | page %08x %08x", bits(page.m_width), bits(page.m_height));
            for (const text::LabelLine& one : page.m_lines) {
                std::printf(" / %08x %08x %08x %08x ", bits(one.m_width), bits(one.m_position.x), bits(one.m_position.y), bits(one.m_shift));
                for (const char16_t c : one.m_text)
                    std::printf("%04x", static_cast<unsigned>(c));
                for (const text::LabelMark& mark : one.m_marks)
                    std::printf(" @%d [%s] %u %u %08x %08x %08x %08x", mark.m_kind, mark.m_name.c_str(), mark.m_number, mark.m_code, bits(mark.m_position.x),
                                bits(mark.m_position.y), bits(mark.m_shift), bits(mark.m_scale));
            }
        }
        std::puts("");
    }
    return 0;
}
