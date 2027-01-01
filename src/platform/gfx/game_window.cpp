#include "platform/gfx/game_window.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace msr::gfx {

namespace {

constexpr int kFirstSize = 2;   // the window's, in console points

struct Corner {
    float place[2], uv[2];
};

// A screen's picture stood up, over a whole viewport: it lies on its left side, so its columns run down the screen.
constexpr Corner kStoodUp[4] = {{{-1, 1}, {1, 0}}, {{-1, -1}, {0, 0}}, {{1, 1}, {1, 1}}, {{1, -1}, {0, 1}}};
constexpr uint8_t kIndices[6] = {0, 1, 2, 2, 1, 3};

struct Corners {
    Corner at[4];
};
Corners corners_of(const Rect& part, int across, int length) {
    Corners out;
    for (int i = 0; i < 4; ++i) {
        const Corner& c = kStoodUp[i];
        const float down = 1 - c.uv[0], right = c.uv[1];
        out.at[i] = {{c.place[0], c.place[1]}, {1 - (float(part.y) + down * float(part.height)) / float(across), (float(part.x) + right * float(part.width)) / float(length)}};
    }
    return out;
}

DrawSettings stood_up(const void* texels, int across, int length, const Rect& to, int height) {
    DrawSettings s = {};
    s.changed = ~0u;
    s.program = "shader_hud_ctr";
    s.viewport = {uint32_t(to.x), uint32_t(height - to.y - to.height), uint32_t(to.width), uint32_t(to.height)};
    s.blend.color_source = s.blend.alpha_source = 1;
    s.alpha_test.compare = 1;
    s.depth = {false, false, 1, 15};
    s.target_writes = {true, false, false};
    s.textures[0].texels = texels;
    s.textures[0].width = uint16_t(across);
    s.textures[0].height = uint16_t((length + 7) / 8 * 8);   // as every texture's is; how large the picture is the card knows
    s.textures[0].magnify_linear = true;
    s.textures[0].minify = 3;
    for (Stage& stage : s.stages)
        stage.color_sources[0] = stage.alpha_sources[0] = 15;   // the stage before
    s.stages[0].color_sources[0] = 3;                           // the texture
    s.stages[0].alpha_sources[0] = 14;                          // the constant
    s.stages[0].color[3] = 255;
    // The program turns what it draws onto its side; this turns it back.
    s.numbers.rows[25][1] = -1;
    s.numbers.rows[26][0] = 1;
    s.inputs[0] = {2, 3, kStoodUp[0].place, sizeof(Corner), sizeof kStoodUp, {}};
    s.inputs[1] = {4, 3, nullptr, 0, 0, {1, 1, 1, 1}};
    s.inputs[2] = {2, 3, kStoodUp[0].uv, sizeof(Corner), sizeof kStoodUp - uint32_t(offsetof(Corner, uv)), {}};
    return s;
}

}  // namespace

std::unique_ptr<GameWindow> GameWindow::open(bool shown, bool vsync, const char* title, std::string* why, const ScreenLayout& layout, bool full_screen) {
    std::unique_ptr<GameWindow> made(new GameWindow);
    made->first_ = made->layout_ = layout;
    made->vsync_ = vsync;
    GraphicsCard::Failure failure;
    made->card_ = GraphicsCard::open(&failure);
    if (!made->card_) {
        *why = failure.why;
        return nullptr;
    }
    GraphicsCard& card = *made->card_;
    made->top_ = card.make_picture(SettingsRenderer::kAcross, layout.top.width);
    made->touch_ = card.make_picture(SettingsRenderer::kAcross, SettingsRenderer::kBottomLength);
    made->whole_ = card.make_picture(layout.width, layout.height);
    if (made->top_ < 0 || made->touch_ < 0 || made->whole_ < 0) {
        *why = card.problem();
        return nullptr;
    }
    made->renderer_ = std::make_unique<SettingsRenderer>(&card);
    made->renderer_->draw_in(made->top_, made->touch_);
    made->together_ = std::make_unique<SettingsRenderer>(&card);
    made->together_->draw_in(made->whole_);
    if (layout.touch_lies_over) {
        made->renderer_->see_through_touch(true);
        if (!made->fit_touch()) {
            *why = card.problem();
            return nullptr;
        }
    }
    made->together_->read_as_picture(&made->top_, made->top_);
    made->together_->read_as_picture(&made->touch_, made->touch_);
    if (shown) {
        made->window_ = SDL_CreateWindow(title, layout.width * kFirstSize, layout.height * kFirstSize, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (full_screen ? SDL_WINDOW_FULLSCREEN : 0));
        if (!made->window_) {
            *why = SDL_GetError();
            return nullptr;
        }
        made->full_screen_.emplace(made->window_);
        if (!card.show_in(made->window_, vsync)) {
            *why = card.problem();
            return nullptr;
        }
    }
    return made;
}

GameWindow::~GameWindow() {
    renderer_.reset();
    together_.reset();
    card_.reset();   // before the window it shows in
    SDL_DestroyWindow(window_);
}

bool GameWindow::put_together() {
    Clear black;
    black.color = true;
    black.rgba[3] = 1;
    if (!card_->clear(whole_, black))
        return false;
    const uint64_t failed = together_->failed();
    const Draw draw = {kIndices, 6, false};
    together_->draw(stood_up(&top_, SettingsRenderer::kAcross, first_.top.width, layout_.top, layout_.height), draw);
    if (layout_.touch.width && !layout_.touch_lies_over)
        together_->draw(stood_up(&touch_, SettingsRenderer::kAcross, SettingsRenderer::kBottomLength, layout_.touch, layout_.height), draw);
    if (draw_over)
        draw_over(*together_, layout_.top, layout_.height);
    return together_->failed() == failed;
}

void GameWindow::draw_touch(const Rect& part, const Rect& to, float seen) {
    if (seen <= 0 || part.width < 1 || part.height < 1 || to.width < 1 || to.height < 1) return;
    const Corners corners = corners_of(part, SettingsRenderer::kAcross, SettingsRenderer::kBottomLength);
    DrawSettings s = stood_up(&touch_, SettingsRenderer::kAcross, SettingsRenderer::kBottomLength, to, layout_.height);
    s.blend.color_target = s.blend.alpha_target = 7;   // its colors are multiplied by its alpha already
    s.stages[0].alpha_sources[0] = 3;                  // the picture's
    if (seen < 1) {
        s.stages[0].combine[0] = s.stages[0].combine[1] = 1;                   // multiplied
        s.stages[0].color_sources[1] = s.stages[0].alpha_sources[1] = 14;      // by the constant
        for (uint8_t& each : s.stages[0].color) each = uint8_t(std::lround(seen * 255));
    }
    s.inputs[0].data = corners.at[0].place;
    s.inputs[2].data = corners.at[0].uv;
    together_->draw(s, {kIndices, 6, false});
}

bool GameWindow::keep(const WindowPicture& picture, Kept* in) {
    if (in->texture >= 0 && in->serial == picture.serial) return true;
    const size_t row = size_t(picture.width) * 4;
    std::vector<uint8_t> rgba;
    rgba.reserve(row * size_t(picture.height));
    for (int y = 0; y < picture.height; ++y) {
        const uint8_t* const from = picture.pixels + ptrdiff_t(y) * picture.pitch;
        rgba.insert(rgba.end(), from, from + row);
    }
    if (in->texture >= 0) card_->forget_texture(in->texture);
    in->texture = card_->make_texture(picture.width, picture.height, rgba.data());
    in->serial = picture.serial;
    together_->read_as_texture(in, in->texture);
    return in->texture >= 0;
}

const void* GameWindow::keep_texture(const WindowPicture& picture) { return keep(picture, &lent_) ? &lent_ : nullptr; }

bool GameWindow::lend_letters(const void* texels, const FinerTexture& finer) {
    const GraphicsCard::Texture made = finer.rgba ? card_->make_texture(finer.width, finer.height, finer.rgba, finer.sizes) : -1;
    if (finer.rgba && made < 0) return false;
    for (SettingsRenderer* const each : {renderer_.get(), together_.get()}) each->read_as_finer(texels, made, finer.sizes);
    if (letters_ >= 0) card_->forget_texture(letters_);
    letters_ = made;
    return true;
}

int GameWindow::letter_times() const { return std::clamp(filling_times(), 1, kMostTimes); }

void GameWindow::draw_picture(const WindowPicture& picture) {
    const Rect seen = fitted(first_.width, first_.height, picture.width, picture.height);
    if (seen.width < 1 || seen.height < 1 || !keep(picture, &over_)) return;
    const float left = float(seen.x) / float(picture.width), right = float(seen.x + seen.width) / float(picture.width);
    const float top = float(seen.y) / float(picture.height), bottom = float(seen.y + seen.height) / float(picture.height);   // its first row is the uppermost
    const Corner upright[4] = {{{-1, 1}, {left, top}}, {{-1, -1}, {left, bottom}}, {{1, 1}, {right, top}}, {{1, -1}, {right, bottom}}};
    DrawSettings s = stood_up(&over_, 8, 8, {0, 0, layout_.width, layout_.height}, layout_.height);   // its true size is the texture's to know
    s.blend.color_source = 6, s.blend.color_target = 7;   // by its alpha
    s.blend.alpha_source = 0, s.blend.alpha_target = 1;   // what is below hides as it did
    s.stages[0].alpha_sources[0] = 3;
    s.inputs[0].data = upright[0].place;
    s.inputs[2].data = upright[0].uv;
    together_->draw(s, {kIndices, 6, false});
}

bool GameWindow::fit_touch() {
    const auto pixels = [&](int points) { return int(int64_t(points) * layout_.top.height / SettingsRenderer::kAcross); };
    if (pixels(SettingsRenderer::kAcross) < 1) return true;
    return card_->resize_picture(touch_, pixels(SettingsRenderer::kAcross), pixels(SettingsRenderer::kBottomLength));
}

void GameWindow::draw_finer(int times) {
    wanted_times_ = times;
    fit_screens();
}

int GameWindow::filling_times() const { return (layout_.top.height + SettingsRenderer::kAcross - 1) / SettingsRenderer::kAcross; }

void GameWindow::fit_screens() {
    constexpr int kAcross = SettingsRenderer::kAcross;
    const int times = wanted_times_ > 0 ? wanted_times_ : std::clamp(filling_times(), 1, most_times_);
    if (times == times_) return;
    if (!card_->resize_picture(top_, kAcross * times, first_.top.width * times)) return;   // drawn as fine as before
    if (!first_.touch_lies_over && !card_->resize_picture(touch_, kAcross * times, SettingsRenderer::kBottomLength * times)) {
        card_->resize_picture(top_, kAcross * times_, first_.top.width * times_);
        return;
    }
    times_ = times;
    renderer_->draw_finer(times);
    draw_with_own_programs(wants_own_programs_);
}

void GameWindow::draw_with_own_programs(bool on) {
    wants_own_programs_ = on;
    card_->draw_with_own_programs(on && times_ > 1);
}

void GameWindow::spare_slow_card() {
    if (wanted_times_ > 0 || times_ == 1 || !slow_card_.see(SDL_GetTicksNS(), card_->is_behind(SlowCard::kLate), card_->is_making_programs())) return;
    most_times_ = times_ > kMostAtFirst ? std::max(times_ * 3 / 4, kMostAtFirst) : times_ - 1;   // about half the pixels, so that it is soon fast again
    was_slow_ = true;
    fit_screens();
    if (on_less_fine) on_less_fine(times_);
}

void GameWindow::use_fast_card() {
    const int most = std::min(filling_times(), kMostTimes), before = times_;
    if (wanted_times_ > 0 || was_slow_ || most <= times_ || times_ < kMostAtFirst || !card_->has_own_programs() || card_->is_making_programs() || !spare_time_.wants(SDL_GetTicksNS())) return;
    const uint64_t took = card_->time_work(SpareTime::allowed(times_, times_ + 1) + 1);
    if (!took) return;   // the same picture again
    const int fits = spare_time_.see(SDL_GetTicksNS(), took, times_, most);
    if (fits == before) return;
    most_times_ = fits;
    fit_screens();
    if (times_ == before) was_slow_ = true, most_times_ = before;   // the card has no room for such pictures
    else if (on_finer) on_finer(times_);
}

void GameWindow::fit(int width, int height) {
    if (width < 1 || height < 1) return;   // as small as an icon
    const Rect to = fitted(first_.width, first_.height, width, height);
    if (to.width < 1 || to.height < 1 || (to.width == layout_.width && to.height == layout_.height)) return;
    if (!card_->resize_picture(whole_, to.width, to.height)) return;   // the one before stays, and is stretched
    const auto scaled = [&](const Rect& r) {
        const auto x = [&](int at) { return int(int64_t(at) * to.width / first_.width); };
        const auto y = [&](int at) { return int(int64_t(at) * to.height / first_.height); };
        return Rect{x(r.x), y(r.y), x(r.x + r.width) - x(r.x), y(r.y + r.height) - y(r.y)};
    };
    layout_ = {to.width, to.height, scaled(first_.top), scaled(first_.touch), first_.touch_lies_over};
    if (layout_.touch_lies_over) fit_touch();
    fit_screens();
    slow_card_.begin_anew();
    spare_time_.begin_anew();
}

void GameWindow::show() {
    if (!window_) return;
    full_screen_->step(SDL_GetTicksNS());
    if (SDL_GetWindowFlags(window_) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) slow_card_.begin_anew(), spare_time_.begin_anew();
    else spare_slow_card(), use_fast_card();
    int width = 0, height = 0;
    if (SDL_GetWindowSizeInPixels(window_, &width, &height)) fit(width, height);
    if (put_together()) card_->show(whole_);
}

double GameWindow::refreshes_a_second() const {
    if (!window_ || !vsync_) return 0;
    constexpr double kUsual = 60;   // where the system doesn't say
    const SDL_DisplayMode* const mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
    return mode && mode->refresh_rate > 0 ? double(mode->refresh_rate) : kUsual;
}

bool GameWindow::read(Image* out) { return put_together() && card_->read(whole_, out); }

}  // namespace msr::gfx
