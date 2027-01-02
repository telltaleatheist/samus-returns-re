// The shared pool of small pictures: groups of them, each out of one texture, that go through strips of frames and along kept movements, and fade. What a
// creature drops is made of them. docs/pictures.md.
#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

#include "game/graphics/held_billboards.h"
#include "game/base/string_id.h"

namespace msr::game {

class CEntity;

// The frames of a picture, one after the other on the texture.
struct PictureStrip {
    static constexpr uint32_t k3dsSize = 0x20;

    StringId m_name;                     // +0x00
    uint32_t m_count = 0;                // +0x04, frames
    uint32_t m_column = 0;               // +0x08, where the first is
    uint32_t m_row = 0;                  // +0x0C
    bool m_loops = false;                // +0x10
    int32_t m_across = 0;                // +0x14, half as wide as it is; the lowest byte counts
    int32_t m_up = 0;                    // +0x18
    float m_speed = 1.0f;                // +0x1C
};

// Where a picture goes, how large it is, how it is turned and how much is seen of it, 30 times a second. The last three may be empty.
struct PictureMovement {
    StringId m_name;                     // +0x00
    bool m_loops = false;                // +0x04
    std::vector<Vector3> m_places;       // +0x08, as many as there are frames
    std::vector<float> m_sizes;          // +0x20
    std::vector<uint8_t> m_turns;        // +0x38, 256 is once round
    std::vector<float> m_alphas;         // +0x50
};

// What goes along a movement.
struct MovementPlayer {
    static constexpr uint32_t k3dsSize = 0x40;
    static constexpr uint8_t kByStrip = 1;   // of m_flags: at the frame that the strip is at

    void reset();                        // @ 0x0041686C
    // From that frame on, its places times `factor`; below 0: the usual one. Nothing if it goes along the one of that name. @ 0x00416A8C
    void start(float factor, const PictureMovement* movement, uint32_t frame, uint8_t flags);
    // `ended` is asked at the end of one that doesn't loop: true leaves it at its last frame, false lets the next one begin. @ 0x004168B4
    void step(float delta, float strip_time, bool has_strip, const std::function<bool(const PictureMovement&)>& ended);

    const PictureMovement* m_next = nullptr;       // +0x08
    float m_usual_factor = 0.0f;                   // +0x0C
    const PictureMovement* m_movement = nullptr;   // +0x10
    uint8_t m_flags = 0;                           // +0x14
    float m_time = 0.0f;                           // +0x18
    float m_factor = 0.0f;                         // +0x1C
    Vector3 m_shift{0, 0, 0};                      // +0x20
    float m_size = 1.0f;                           // +0x2C
    uint8_t m_turn = 0;                            // +0x30
    float m_alpha = 1.0f;                          // +0x34

 private:
    uint32_t next_frame(float delta, const std::function<bool(const PictureMovement&)>& ended);
};

// What a picture can hang on: something of an entity, or a place. It isn't ported whole.
struct PictureCarrier {
    Vector3 place() const;               // @ 0x001EC0A0
    Vector3 moved_place() const;         // @ 0x005B8F5C, with its own movement

    const CEntity* m_entity = nullptr;   // +0x04
    bool m_shown = false;                // +0x14
    float m_scale = 1.0f;                // +0x18
    Vector3 m_place{0, 0, 0};            // +0x1C, from the entity's
    uint8_t m_turn = 0;                  // +0x28
    Vector3 m_shift{0, 0, 0};            // +0x64
};

struct PictureGroup;

// vtable 0x006CE920
struct PooledPicture {
    static constexpr uint32_t k3dsSize = 0xE4;

    void reset();                                            // for its next use; its color stays. @ 0x002DB66C
    void set_place(const Vector3& place);                    // in the world. @ 0x001C6904
    void set_turn(uint8_t turn);                             // @ 0x002DB3C4
    // From that frame on. Nothing if it shows the one of that name. @ 0x001C68C4
    void start_strip(const PictureStrip* strip, uint32_t frame);
    void set_color(const float (&color)[4]);                 // now, and for its next uses. In 0x003C8EEC
    void set_alpha(float alpha);                             // now. In 0x001571F8
    void fade(float seconds, const float (&from)[4], const float (&to)[4], bool show, bool then_hide);   // @ 0x001C6960
    bool is_shown() const { return m_shown && (!m_carrier || m_carrier->m_shown); }   // @ 0x005AA89C
    Vector3 place() const;                                   // where it is without the movements. @ 0x005AA968
    Vector3 place_now() const;                               // and with them. @ 0x005AA8C0
    void step(float delta);                                  // @ 0x002DB6FC

    PictureGroup* m_group = nullptr;                         // +0x88, +0x90
    const PictureCarrier* m_carrier = nullptr;               // +0x08
    Billboard* m_drawn = nullptr;                            // +0x0C
    int32_t m_index = -1;                                    // +0x10
    bool m_shown = false;                                    // +0x14
    bool m_steps = true;                                     // +0x15, off: nothing is seen of it either
    Vector3 m_place{0, 0, 0};                                // +0x18, from its carrier's
    uint8_t m_turn = 0;                                      // +0x24
    const PictureStrip* m_next_strip = nullptr;              // +0x28
    const PictureStrip* m_strip = nullptr;                   // +0x2C
    float m_strip_time = 0.0f;                               // +0x30
    float m_size = 1.0f;                                     // +0x38
    MovementPlayer m_moves;                                  // +0x3C
    bool m_place_is_own = false;                             // +0x7C, its carrier's doesn't count
    uint32_t m_columns = 0;                                  // +0x80, of the texture
    uint32_t m_rows = 0;                                     // +0x84
    float m_color[4] = {1, 1, 1, 1};                         // +0x98
    float m_color_now[4] = {1, 1, 1, 1};                     // +0xA8
    float m_fade_length = 0.0f;                              // +0xB8
    float m_fade_left = 0.0f;                                // +0xBC
    float m_fade_to[4] = {0, 0, 0, 0};                       // +0xC0
    float m_fade_from[4] = {0, 0, 0, 0};                     // +0xD0
    bool m_hides_after_fade = false;                         // +0xE0
    // +0x04 and +0x34 not kept, 8 bytes: nothing found uses them

 private:
    void step_strip(float delta);                            // @ 0x002DB3E4
    void step_fade(float delta);                             // in 0x002DB6FC
    void resize(float factor);                               // in 0x002DB3E4
    uint32_t next_frame(float delta);                        // in 0x002DB3E4
    void show_frame(uint32_t frame);                         // in 0x002DB3E4
};

struct PictureGroupSettings {
    static constexpr uint32_t k3dsSize = 0x3C;

    uint32_t m_count = 0;                // +0x00
    uint32_t m_columns = 0;              // +0x04, of the texture
    uint32_t m_rows = 0;                 // +0x08
    float m_color[4] = {1, 1, 1, 1};     // +0x0C
    float m_any_brightness = 0.0f;       // +0x1C, by chance up to so much is added to all three colors of a picture, or taken from them
    float m_any_color[4] = {0, 0, 0, 0};   // +0x20, the same for each part
    bool m_adds = false;                 // +0x30, their light is added to what is behind them
    bool m_are_boxes = false;            // +0x34, a number there: boxes with the picture on each side, not flat ones
    bool m_depth_test = true;            // +0x38
    bool m_turned = false;               // +0x39, their turns count
    bool m_on = true;                    // +0x3A
};

struct PictureGroup {
    using StripEnded = std::function<bool(PooledPicture&, const PictureStrip&)>;
    using MovementEnded = std::function<bool(PooledPicture&, const PictureMovement&)>;

    void step(float delta);              // in 0x003A8108
    void turn(bool to_on);               // seen and stepped, or not. In 0x003C8EEC
    void reset();                        // all of them, and out of sight. @ 0x003A80B0

    int32_t m_id = -1;                           // +0x00
    std::vector<PooledPicture> m_pictures;       // +0x08
    std::vector<Billboard> m_drawn;              // +0x10, one for each
    std::unique_ptr<HeldBillboards> m_held;      // +0x0C; made off, so that none is seen until it is put on
    bool m_on = true;                            // +0x14, it takes steps
    // Asked at the end of each that doesn't loop: true leaves it at its last frame.
    StripEnded m_strip_ended;                    // +0x18 @ 0x001892E0
    MovementEnded m_movement_ended;              // +0x20 @ 0x00189300, 0x001A6B24
};

class PicturePool {                              // *0x0076F2A4 @ 0x00189320
 public:
    static constexpr uint32_t k3dsSize = 0x94;

    // Its number, or -1 when there is nothing to make it of. FIX (A): also without the texture's file. @ 0x0014CFB0
    int32_t add(const StringId& texture, const PictureGroupSettings& settings);
    PictureGroup* group(int32_t id) const;       // or null. @ 0x001C8ED8
    void step(float delta);                      // @ 0x003A8108
    void end();                                  // out of the world's pass
    void drop(int32_t id);                       // that group is gone; its number stays its own. @ 0x001367F4
    void drop_strips(const StringId& bank);      // @ 0x00136368

    // Strips and movements are kept in banks, by a bank's name and their own; of two with one name the first is found. The original's banks have room for 16.
    void add_strip(const StringId& bank, const PictureStrip& strip);               // @ 0x0014D830
    void add_movement(const StringId& bank, const PictureMovement& movement);      // @ 0x0013662C
    const PictureStrip* strip(const StringId& bank, const StringId& name) const;   // or null. @ 0x001D85EC
    const PictureMovement* movement(const StringId& bank, const StringId& name) const;   // or null. @ 0x005BC298

 private:
    template <typename Kept>
    struct Bank {
        StringId m_name;
        std::deque<Kept> m_all;                  // where each is stays the same: pictures point to them
    };
    std::vector<std::unique_ptr<PictureGroup>> m_groups;   // +0x00, by their numbers, null: gone; a map there
    std::deque<Bank<PictureStrip>> m_strips;               // +0x34, the same
    std::deque<Bank<PictureMovement>> m_movements;         // +0x64, the same
    uint32_t m_next_order = 1;                   // *0x00705518
};
PicturePool& picture_pool();

}  // namespace msr::game
