#include "game/graphics/pixel_settings.h"

#include <algorithm>
#include <cstring>

namespace msr::game {

LightHooks g_light_hooks;

namespace {

class Words {
 public:
    Words(const uint8_t* data, size_t size) : at_(data), left_(size / 4) {}
    uint32_t next() {
        uint32_t word = 0;
        take(&word, 1);
        return word;
    }
    // FIX (A): past the end there is nothing
    void take(uint32_t* out, uint32_t count) {
        good_ = good_ && count <= left_;
        if (!good_)
            return;
        if (out)
            std::memcpy(out, at_, size_t{count} * 4);
        at_ += size_t{count} * 4;
        left_ -= count;
    }
    bool good() const { return good_; }

 private:
    const uint8_t* at_;
    size_t left_;
    bool good_ = true;
};

void read_table(Words& words, uint32_t (&table)[256]) {
    const uint32_t count = words.next(), kept = std::min(count, 256u);
    std::memset(table, 0, sizeof table);
    words.take(table, kept);
    words.take(nullptr, count - kept);
}

// How many inputs a way to combine takes; 0 for two that nobody uses.
int inputs_of(uint32_t combine) {
    switch (combine) {
    case 0: return 1;
    case 1: case 2: case 3: case 5: return 2;
    case 4: case 8: case 9: return 3;
    default: return 0;
    }
}

template <class Is> bool takes(const PixelStage& s, Is is) {
    return std::any_of(s.m_color_sources, s.m_color_sources + inputs_of(s.m_color_combine), is) ||
           std::any_of(s.m_alpha_sources, s.m_alpha_sources + inputs_of(s.m_alpha_combine), is);
}

uint8_t byte(uint32_t v) { return static_cast<uint8_t>(v); }

// @ 0x001D2C54
void set_everything(const PixelSettings& pixels) {
    if (g_light_hooks.settle)
        g_light_hooks.settle(pixels, true);
    for (int i = 0; i < 6; ++i) {
        const PixelStage& s = pixels.m_stages[i];
        set_stage_color_combine(i, byte(s.m_color_combine));
        for (int slot = 0; slot < 3; ++slot)
            set_stage_color_input(i, slot, byte(s.m_color_sources[slot]), byte(s.m_color_operands[slot]));
        set_stage_color_kept(i, byte(s.m_color_kept));
        set_stage_color_scale(i, byte(s.m_color_scale));
        set_stage_alpha_combine(i, byte(s.m_alpha_combine));
        for (int slot = 0; slot < 3; ++slot)
            set_stage_alpha_input(i, slot, byte(s.m_alpha_sources[slot]), byte(s.m_alpha_operands[slot]));
        set_stage_alpha_kept(i, byte(s.m_alpha_kept));
        set_stage_alpha_scale(i, byte(s.m_alpha_scale));
        choose_stage_color(i, static_cast<int>(s.m_color), true);
    }
}

}  // namespace

bool read_pixel_settings(const uint8_t* data, size_t size, PixelSettings* out) {
    Words words(data, size);
    PixelSettings& p = *out;
    auto flag = [&] { return words.next() != 0; };
    p.m_light_setup = words.next();
    p.m_first_on = flag();
    p.m_first_flag = flag();
    p.m_first_input = words.next();
    p.m_first_scale = words.next();
    p.m_first_for_lights = flag();
    read_table(words, p.m_first_table);
    p.m_second_on = flag();
    p.m_second_flag = flag();
    p.m_second_input = words.next();
    p.m_second_scale = words.next();
    p.m_second_for_lights = flag();
    read_table(words, p.m_second_table);
    p.m_third_on = flag();
    p.m_third_flag = flag();
    p.m_third_input = words.next();
    p.m_third_scale = words.next();
    p.m_third_colors = flag();
    p.m_third_alphas = flag();
    read_table(words, p.m_third_table);
    words.take(p.m_unread, 5);
    p.m_stage_count = std::min(words.next(), 6u);   // FIX (A): there is room for six
    p.m_lit = p.m_takes_color = false;
    for (uint32_t i = 0; i < p.m_stage_count; ++i) {
        PixelStage& s = p.m_stages[i];
        s.m_color_combine = words.next();
        s.m_alpha_combine = words.next();
        s.m_color_scale = words.next();
        s.m_alpha_scale = words.next();
        s.m_color = words.next();
        s.m_color_kept = words.next();
        s.m_alpha_kept = words.next();
        words.take(s.m_color_sources, 3);
        words.take(s.m_color_operands, 3);
        words.take(s.m_alpha_sources, 3);
        words.take(s.m_alpha_operands, 3);
        p.m_lit |= takes(s, [](uint32_t source) { return source == 1 || source == 2; });
        p.m_takes_color |= takes(s, [](uint32_t source) { return source == 14; });
    }
    for (uint32_t i = p.m_stage_count; i < 6; ++i) {
        PixelStage& s = p.m_stages[i];
        s.m_color_combine = s.m_alpha_combine = 0;
        s.m_color_sources[0] = s.m_alpha_sources[0] = 15;
        s.m_color_operands[0] = s.m_alpha_operands[0] = 0;
    }
    return words.good();
}

void settle_pixels(PixelSettings& pixels) {
    if (!pixels.m_kept) {
        set_everything(pixels);
        pixels.m_kept = new MixStages(g_color_mixing.m_all);   // 0x001D2E98
    }
    g_kept_mixing.m_current = pixels.m_kept;                   // 0x001D2F14
    if (g_light_hooks.settle)
        g_light_hooks.settle(pixels, false);
    for (int i = 0; i < 6; ++i)
        choose_stage_color(i, static_cast<int>(pixels.m_stages[i].m_color), true);
}

}  // namespace msr::game
