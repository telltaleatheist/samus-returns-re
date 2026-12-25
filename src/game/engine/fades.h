// The fades to and from black: over the whole screen, of the picture behind the menus, and between two places.
// docs/game-object.md, "The fades". All of them count seconds.
#pragma once
#include <cstdint>

namespace msr::game {

struct ScreenPicture;

struct FadeColor {
    float r = 0.0f;   // +0x00
    float g = 0.0f;   // +0x04
    float b = 0.0f;   // +0x08
    float a = 0.0f;   // +0x0C
};

// What the rectangle is drawn as.
struct FadeShape {
    static constexpr uint32_t k3dsSize = 0x84;
    // +0x00 not kept, 68 bytes: its class, its place and its place in a pool
    ScreenPicture* m_picture = nullptr;   // +0x44
    // +0x48 not kept, 60 bytes: the texture's size, the texture as a resource, and a color of its own
};

// The rectangle that covers the top screen: a white picture ("gui/textures/white.bctex") in one color. The scene steps it
// with the top screen's layer: whoever takes it from show_on_top_screen (game_steps.h) calls step() and draws the picture.
struct FadeRectangle {
    static constexpr uint32_t k3dsSize = 0x118;
    static constexpr float kSize = 1.5f;     // its width and height in the layer's units, around 0, at 0x0057EAD4

    FadeRectangle();                         // 0x0013D634, 0x0057EA70
    ~FadeRectangle();
    FadeRectangle(const FadeRectangle&) = delete;
    FadeRectangle& operator=(const FadeRectangle&) = delete;

    void start(float seconds, const FadeColor& from, const FadeColor& to);   // @ 0x0015505C
    void step(float delta);                  // @ 0x0057EAE4, its class's vtable (0x006E8400) +0x10

    // +0x00 not kept, 184 bytes: the texture, the class's functions and its place
    int32_t m_order = 0;                     // +0xB8, lower is drawn first (?)
    // +0xBC not kept, 37 bytes: more of the class's
    bool m_shown = true;                     // +0xE1
    // +0xE2 not kept, 2 bytes: whether its place or its picture changed: neither does
    bool m_is_fading = true;                 // +0xE4, until the first step says otherwise
    FadeShape* m_shape = nullptr;            // +0xE8
    float m_time = 0.0f;                     // +0xEC, in seconds
    float m_length = 0.0f;                   // +0xF0, one step more than asked for; 0: it is done
    FadeColor m_from;                        // +0xF4
    FadeColor m_to;                          // +0x104
    bool m_stands_still = false;             // +0x114
};

// One of the two over the whole screen. While a cutscene is being skipped, no other can be started.
struct ScreenFade {
    static constexpr uint32_t k3dsSize = 0x28;

    ScreenFade(int32_t order, bool waits_in_pause);   // @ 0x001153DC
    ~ScreenFade();
    ScreenFade(const ScreenFade&) = delete;
    ScreenFade& operator=(const ScreenFade&) = delete;

    // To the color. 0 seconds: at once. The player's input is held for as long, if asked, and scripts are told.
    void fade_out(float seconds, float alpha, const float color[3], bool holds_input);   // @ 0x0014369C
    // Back from the color, once `delay` seconds are over.
    void fade_in(float delay, float seconds, float alpha, const float color[3]);         // @ 0x0015C8F8
    void begin_fade_in(float seconds, float alpha, const float color[3]);                // @ 0x001435D8
    void drop_fade_in();                     // @ 0x00251F98, one that waits
    void step(float delta);                  // @ 0x001152EC

    FadeRectangle* m_rectangle;              // +0x00
    bool m_waits_in_pause = false;           // +0x04
    bool m_fade_in_waits = false;            // +0x05
    float m_color[3] = {};                   // +0x08, these six are the fade-in's that waits
    float m_alpha = 0.0f;                    // +0x14
    float m_seconds = 0.0f;                  // +0x18
    float m_delay = 0.0f;                    // +0x1C
    float m_waited = 0.0f;                   // +0x20
    bool m_is_out = true;                    // +0x24, from the start of a fade-out to the start of the fade-in
};

// Of the picture behind the menus. A fade-in takes it back.
struct MenuFade {
    static constexpr uint32_t k3dsSize = 0x18;

    void fade_out(float seconds);            // @ 0x00594B94
    void fade_in(float seconds);             // @ 0x00156C4C
    void step(float delta);                  // @ 0x0012BBCC

    // +0x00 not kept, 8 bytes: two numbers, 0, that nothing was seen to read
    bool m_is_out = false;                   // +0x08, else in
    float m_time = 0.0f;                     // +0x0C
    float m_seconds = 0.0f;                  // +0x10
    bool m_runs = false;                     // +0x14

 private:
    void start(bool out, float seconds);     // the same inline in both
};

// Between two places. The black itself is the first screen fade's.
struct TransitionFade {
    static constexpr uint32_t k3dsSize = 0x08;

    void start();                            // @ 0x00335F48
    void step(float delta);                  // @ 0x00120558

    float m_delay = -1.0f;                   // +0x00, both run down in seconds and are over below 0
    float m_left = -1.0f;                    // +0x04
};

}  // namespace msr::game
