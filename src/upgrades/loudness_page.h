// Ours: how loud all, the music and the effects are, and how the gift bags are had (docs/gift-bags.md), set on a small page that Y opens in the pause menu's options, and in a file's at the title. docs/audio.md, "How loud the player wants it".
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "game/input/input_source.h"
#include "platform/settings/settings.h"
#include "upgrades/held_way.h"
#include "upgrades/panel.h"

namespace msr {

class GiftBags;

class LoudnessPage {
public:
    LoudnessPage(const SoundSettings& settings, GiftBags& bags);   // what is set there counts at once
    ~LoudnessPage();
    LoudnessPage(const LoudnessPage&) = delete;
    LoudnessPage& operator=(const LoudnessPage&) = delete;

    // Once a step. `cancelled`: the button that goes back in a menu.
    void step(const game::PadSample& pad, bool cancelled);
    bool is_open() const { return is_open_; }         // the game stands still, but is heard
    bool is_offered() const { return is_offered_; }   // Y would open it
    void take(const SoundSettings& settings, GiftSetting gifts);   // as they were set elsewhere: counts at once
    const SoundSettings& settings() const { return settings_; }
    size_t chosen() const { return chosen_; }         // all, music, effects, the gift bags
    void draw(gfx::Renderer& renderer, const ViewRect& view, int height) const;   // the page, or the line that says what opens it

private:
    void close();
    void change(int way);

    SoundSettings settings_;
    GiftBags& bags_;
    bool is_open_ = false, is_offered_ = false;
    size_t chosen_ = 0;
    uint32_t held_before_ = 0;
    HeldWay way_;
};

// What is said there, in the player's language: "open", "title", "all", "music", "effects", "gifts", "gifts_none", "gifts_play", "gifts_all", "help". Not set: nothing.
extern std::function<std::u16string(const std::string&)> g_loudness_words;
// As the page closes, for the settings file.
extern std::function<void(const SoundSettings&)> g_keep_loudness;
extern std::function<void(GiftSetting)> g_keep_gifts;

extern LoudnessPage* g_loudness_page;   // the one of the game that runs, or null

}  // namespace msr
