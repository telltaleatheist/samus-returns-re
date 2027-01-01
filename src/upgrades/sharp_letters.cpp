#include "upgrades/sharp_letters.h"

#include <utility>

#include "game/text/fonts.h"
#include "upgrades/sharp_sheet.h"

namespace msr {
namespace {

constexpr const char* kFonts[] = {"digital_small", "digital_medium", "digital_hefty", "digital_big"};   // they share a texture

}  // namespace

SharpLetters::~SharpLetters() {
    stop();
    if (lent_) window_.lend(lent_, nullptr, 0, 0, 0);
}

SharpLetters::Wanted SharpLetters::wanted() const {
    Wanted out;
    for (const char* const name : kFonts) {
        const text::Font* const font = text::g_fonts ? text::g_fonts->loaded(name) : nullptr;
        if (!font || !font->texture() || !font->texture()->m_texels) continue;
        if (!out.texels) out.texels = font->texture()->m_texels;
        if (font->texture()->m_texels == out.texels) out.letters += font->count();
    }
    out.times = out.texels ? window_.times() : 0;
    return out;
}

void SharpLetters::stop() {
    if (!thread_.joinable()) return;
    drawn_->stop = true;
    thread_.join();
}

void SharpLetters::step() {
    const Wanted now = wanted();
    if (now != asked_) {
        stop();
        if (lent_ && (lent_ != now.texels || now.times < 2 || now.letters != asked_.letters)) window_.lend(std::exchange(lent_, nullptr), nullptr, 0, 0, 0);   // of another size it stays until the next is there
        asked_ = now;
        if (now.times >= 2) begin();
    }
    if (thread_.joinable() && (at_once_ || drawn_->is_done)) take();
}

void SharpLetters::begin() {
    LetterSheet sheet;
    for (const char* const name : kFonts) {
        const text::Font* const font = text::g_fonts->loaded(name);
        if (!font || !font->texture() || font->texture()->m_texels != asked_.texels) continue;
        if (sheet.rgba.empty()) {
            const game::Texture& its = *font->texture();
            sheet.width = its.m_width, sheet.height = its.m_height;
            sheet.rgba = window_.read(its);
            if (sheet.rgba.empty()) return;
        }
        auto& letters = sheet.fonts.emplace_back();
        const float width = float(sheet.width), height = float(sheet.height);
        for (uint32_t each = 1; each < 0x10000; ++each)
            if (const uint32_t number = font->glyph_of(char16_t(each)); number)
                if (const auto* const its = font->glyph(number); its && its->width > 0 && its->height > 0)
                    letters.push_back({char16_t(each), int(its->u * width + 0.5f), int(its->v * height + 0.5f), int(its->width), int(its->height)});
    }
    drawn_ = std::make_unique<Drawn>();
    thread_ = std::thread([sheet = std::move(sheet), times = asked_.times, out = drawn_.get()] {
        out->width = sheet.width * times, out->height = sheet.height * times, out->sizes = sharp_sheet_sizes(times);
        out->rgba = draw_sharp_sheet(sheet, times, &out->stop);
        out->is_done = true;
    });
}

void SharpLetters::take() {
    thread_.join();
    if (!drawn_->rgba.empty() && window_.lend(asked_.texels, drawn_->rgba.data(), drawn_->width, drawn_->height, drawn_->sizes)) lent_ = asked_.texels;
    drawn_.reset();
}

}  // namespace msr
