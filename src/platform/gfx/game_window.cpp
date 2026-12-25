#include "platform/gfx/game_window.h"

#include <cstddef>

namespace msr::gfx {

namespace {

constexpr int kFirstSize = 2;   // the window's, in console points

struct Corner {
    float place[2], uv[2];
};

// A screen's picture stood up, over a whole viewport: it lies on its left side, so its columns run down the screen.
constexpr Corner kStoodUp[4] = {{{-1, 1}, {1, 0}}, {{-1, -1}, {0, 0}}, {{1, 1}, {1, 1}}, {{1, -1}, {0, 1}}};
constexpr uint8_t kIndices[6] = {0, 1, 2, 2, 1, 3};

DrawSettings stood_up(const void* texels, int across, int length, const Rect& to, int height) {
    DrawSettings s = {};
    s.changed = ~0u;
    s.program = "shader_hud_ctr";
    s.viewport = {uint32_t(to.x), uint32_t(height - to.y - to.height), uint32_t(to.width), uint32_t(to.height), false};
    s.blend.color_source = s.blend.alpha_source = 1;
    s.alpha_test.compare = 1;
    s.depth = {false, false, 1, 15};
    s.target_writes = {true, false, false};
    s.textures[0].texels = texels;
    s.textures[0].width = uint16_t(across);
    s.textures[0].height = uint16_t(length);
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

std::unique_ptr<GameWindow> GameWindow::open(bool shown, bool vsync, const char* title, std::string* why, const ScreenLayout& layout) {
    std::unique_ptr<GameWindow> made(new GameWindow);
    made->layout_ = layout;
    made->vsync_ = vsync;
    GraphicsCard::Failure failure;
    made->card_ = GraphicsCard::open(&failure);
    if (!made->card_) {
        *why = failure.why;
        return nullptr;
    }
    GraphicsCard& card = *made->card_;
    made->top_ = card.make_picture(SettingsRenderer::kAcross, SettingsRenderer::kTopLength);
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
    made->together_->read_as_picture(&made->top_, made->top_);
    made->together_->read_as_picture(&made->touch_, made->touch_);
    if (shown) {
        made->window_ = SDL_CreateWindow(title, layout.width * kFirstSize, layout.height * kFirstSize, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!made->window_) {
            *why = SDL_GetError();
            return nullptr;
        }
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
    together_->draw(stood_up(&top_, SettingsRenderer::kAcross, SettingsRenderer::kTopLength, layout_.top, layout_.height), draw);
    together_->draw(stood_up(&touch_, SettingsRenderer::kAcross, SettingsRenderer::kBottomLength, layout_.touch, layout_.height), draw);
    return together_->failed() == failed;
}

bool GameWindow::show() { return window_ && put_together() && card_->show(whole_) && vsync_; }

bool GameWindow::read(Image* out) { return put_together() && card_->read(whole_, out); }

}  // namespace msr::gfx
