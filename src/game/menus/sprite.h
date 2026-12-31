// The widget that shows one picture from a sheet. docs/menus.md, "Sprites".
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/string.h"
#include "game/menus/button_sign.h"
#include "game/menus/display_object.h"
#include "game/menus/effect.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

class CSprite;
struct PictureObject;
struct Texture;
enum class Beside : uint8_t;

// Goes through the frames of a sprite's picture.
// vtable 0x006E6484
class FramesEffect : public Effect {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static const StringId kName;   // "UVAnimFX", kept at *0x00708F54
    explicit FramesEffect(CSprite& sprite) : m_sprite(&sprite) {}   // @ 0x00516F14
    ~FramesEffect() override;                // @ 0x00516F84
    const StringId& name() const override;   // @ 0x005CBC48
    void step(float seconds) override;       // @ 0x00516DCC
    bool is_over() const override;           // @ 0x005CBC34

    // From that second of it; further than its end counts from the start again. @ 0x00516D68
    void start(float from, float frames_per_second, bool over_and_over);

    CSprite* m_sprite;                 // +0x04
    float m_frames_per_second = 8;     // +0x08
    float m_speed = 1;                 // +0x0C, nothing read sets another
    bool m_over_and_over = false;      // +0x10
    bool m_is_running = false;         // +0x11
    float m_time = 0;                  // +0x14
    int32_t m_shown = -1;              // +0x18, the frame, -1: none yet
};

// vtable 0x006E5FF8
class CSprite : public CDisplayObject {
 public:
    // What of the picture has to be told to what is drawn.
    enum PictureChange : uint32_t { kTextureChanged = 1, kFrameChanged = 2, kPictureChanged = 3 };
    enum class Blending : int32_t { kAlphaBlend = 0, kAdditive = 1 };
    // How a picture lies in a widget of another size: stretched, or as large as it is, from one side or the middle.
    enum class Fit : int32_t { kScale = 0, kIni = 1, kCenter = 2, kEnd = 3 };

    static CClass s_class;   // @ 0x0079C8BC
    static void declare(Declare<CSprite>& d);            // @ 0x005064A0, nothing
    const CClass* get_class() const override { return &s_class; }

    CSprite() = default;                                 // @ 0x001B152C
    ~CSprite() override;                                 // @ 0x0050676C

    void start() override;                               // @ 0x00505C50
    void on_take_apart() override;                       // @ 0x00504E30
    void redraw() override;                              // @ 0x00504FE4
    void order_is_known() override;                      // @ 0x00504C24
    void v3C(const void* picture) override;              // @ 0x0050665C
    virtual void let_go();                               // +0x40 @ 0x00506690: shows no picture any more
    using CDisplayObject::set_property;
    bool set_property(uint32_t name, bool value) override;            // @ 0x00504C7C
    bool set_property(uint32_t name, float value) override;           // @ 0x00504E94
    bool set_property(uint32_t name, const String& value) override;   // @ 0x00505CF0
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x00505F48
    void stage_changed() override;                       // @ 0x00504FA8
    void redrawn() override;                             // @ 0x0050656C
    void fit_size() override;                            // @ 0x00504E6C
    void buttons_changed() override;

    void set_picture(SpriteItem* picture);               // null: none. @ 0x001E4598
    void set_picture(const String& name);                // the one there is, none for a name no sheet has. @ 0x001E46BC
    void set_texture(const String& name);                // @ 0x001F68E8
    void show_own(const Texture* texture);               // ours alone: one of no file, which has to stay as long as this
    void set_frame(const SpriteFrame& frame);            // inline at 0x001E45C4 and 0x00516E54
    void picture_changed(uint32_t changes);              // @ 0x0050643C
    Vector2 picture_size(int32_t stage) const;           // in parts of the stage. @ 0x005064A4
    FramesEffect& frames();                              // inline at 0x00506364

    void show();                                         // now, not at the next step. @ 0x00504FFC
    void set_smooth(bool smooth);                        // @ 0x00506468
    void set_shown_to(int32_t shown_to);                 // @ 0x00506540
    void set_per_eye(bool per_eye);                      // @ 0x005065DC
    void set_blending(Blending blending);                // @ 0x001B1504
    void set_second_color(bool used);                    // @ 0x0050660C

    PictureObject* m_drawn = nullptr;          // +0xF4, in its stage's layer; none while it isn't shown
    // +0xF8 not kept, 4 bytes: 0, and nothing read uses it
    // +0xFC not kept, 8 bytes: another way of being drawn, as one of many in something shared
    String m_texture;                        // +0x104
    SpriteFrame m_frame{0, 0, 0, 0, 0};      // +0x118
    Blending m_blending = Blending::kAlphaBlend;   // +0x12C
    float m_turning = 0;                     // +0x130, how fast it turns by itself
    int32_t m_shown_to = 0;                  // +0x134, flat_items.h's ShownTo
    Fit m_fit_across = Fit::kScale;          // +0x138
    Fit m_fit_down = Fit::kScale;            // +0x13C
    String m_picture_name{""};               // +0x140
    SpriteItem* m_picture = nullptr;         // +0x154
    uint32_t m_picture_changes = 0;          // +0x158, of PictureChange
    bool m_scale_repeats = false;            // +0x15C, a scale shows more of the texture
    bool m_flipped_across = false;           // +0x15D
    bool m_flipped_down = false;             // +0x15E
    bool m_smooth = false;                   // +0x15F
    bool m_per_eye = false;                  // +0x160
    bool m_second_color = true;              // +0x161, what is drawn uses its second constant color
    Beside m_beside{};                       // ours alone: flat_items.h
    const Texture* m_own_texture = nullptr;  // ours alone: shown in place of a file's
    std::unique_ptr<ButtonSign> m_button;    // ours alone: for a picture of a button

 private:
    void hold(SpriteItem* picture);
    void stop_drawing();
    void make_drawn();                       // @ 0x00505928, anew
    void place_drawn(const Placement& now);
    void show_frame(const Placement& now);
};

}  // namespace msr::game
