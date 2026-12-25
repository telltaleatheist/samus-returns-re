// A picture that something of the menus puts in a pass: made from a texture's name, and held until it is taken out again.
// What is done to it in between is the holder's, through the functions here. docs/scene.md, "What a layer holds".
#pragma once
#include "game/graphics/scene_layers.h"
#include "game/math/vector2.h"

namespace msr {
class StringId;
namespace resource {
class Resource;
}
}  // namespace msr

namespace msr::game {

struct ScreenPicture;

// What its picture is drawn by.
struct DrawnPicture : ItemHolder {                 // @ 0x001755A4
    static constexpr uint32_t k3dsSize = 0x84;

    DrawnPicture() : ItemHolder{{kScreenPictureItem, 1, this}, nullptr} {}
    ScreenPicture* picture() const { return static_cast<ScreenPicture*>(m_drawn); }

    void show_part(const Vector2& from, const Vector2& size);   // @ 0x00586E40, of its texture, in parts of it
    void set_blending(int32_t blending);          // @ 0x001D56A8, 0: over what is there, 1: added to it

    uint32_t m_width = 0;                         // +0x48, its texture's
    uint32_t m_height = 0;                        // +0x4C
    float m_turning = 0;                          // +0x50, how fast it turns by itself
    int32_t m_blending = 0;                       // +0x54
    resource::Resource* m_file = nullptr;         // +0x58
    // +0x5C not kept, 40 bytes: the part of the texture that it shows
};

// vtable 0x006E84AC
class PictureInPass : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0x128;

    PictureInPass();                              // @ 0x0057F670
    ~PictureInPass() override;                    // @ 0x00154B4C with 0x00173E30
    PictureInPass(const PictureInPass&) = delete;
    PictureInPass& operator=(const PictureInPass&) = delete;
    void stop() override;                         // @ 0x00199AA0
    void step(float seconds) override;            // @ 0x0057F51C
    void set_place(const Vector3& place);         // +0x18 @ 0x0057F458
    void set_angles(const Vector3& angles);       // @ 0x0057F2F4, in radians
    void set_size(const Vector2& size);           // @ 0x0057F608
    void show_part(const Vector2& from, const Vector2& size);   // inline at 0x00505848
    DrawnItem* item() override { return m_item; }   // @ 0x005E066C
    void show_file(resource::Resource* file);     // +0x48 @ 0x00586C70, a picture with the file's texture, or with none yet

    DrawnPicture* m_item;                          // +0xD8
    Matrix m_size = scale_matrix(1, 1, 1);         // +0xDC
    // +0x11C not kept, 12 bytes: its angle and its size once more
};

// What a picture is held by.
struct PictureObject {
    static constexpr uint32_t k3dsSize = 0x13C;   // @ 0x0057D1C0

    PictureObject() = default;
    ~PictureObject();                             // in 0x0013D1D8
    PictureObject(const PictureObject&) = delete;
    PictureObject& operator=(const PictureObject&) = delete;

    resource::Resource* m_file = nullptr;         // +0x00
    uint32_t m_marks = 0x090CF001;                // +0x04
    // +0x08 not kept, 8 bytes: what kind it is once more, and itself
    PictureInPass m_object;                       // +0x10
    // +0x138 not kept, 4 bytes: m_object's item once more
};

// The texture by its name, "" for none yet. Null when there is no such texture; FIX (A): the original goes on with null.
PictureObject* make_picture_object(const StringId& texture, int32_t pass);   // @ 0x00449964
void delete_object(PictureObject* object, int32_t pass);                     // @ 0x001F451C, 0x0019B120

}  // namespace msr::game
