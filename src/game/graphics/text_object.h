// A line of text that something of the menus puts in a pass, and holds until it is taken out again. docs/scene.md, "What a
// layer holds".
#pragma once
#include "game/graphics/scene_layers.h"
#include "game/graphics/text_item.h"

namespace msr::game {

// vtable 0x006E8458
class TextInPass : public PassObject {            // @ 0x0057EF8C, 0x0057F1E8
 public:
    static constexpr uint32_t k3dsSize = 0xDC;

    void stop() override;                         // @ 0x00174358
    void step(float) override;                    // @ 0x0057EEA0
    void enter(SceneLayer& layer) override;       // @ 0x0057EEF4
    // Its functions at +0x28 (0x0057ED20) and +0x30 (0x0057EDC8) do what every thing's do, and
    // that at +0x48 (0x0057EDD0) nothing.
    void set_order(int32_t order);                // +0x3C @ 0x0057ED8C
    DrawnItem* item() override { return &m_text.m_item; }   // @ 0x005E0664

    TextItem m_text;                              // +0xD8, by a pointer
};

// What a line of text is held by.
struct LineItem {
    static constexpr uint32_t k3dsSize = 0xF8;    // @ 0x0057D158

    // +0x00 not kept, 4 bytes: the file it is from, which a text has none of
    uint32_t m_marks = 0x0C0CF001;                // +0x04
    // +0x08 not kept, 12 bytes: a mark, itself, and a 0
    TextInPass m_object;                          // +0x14
    // +0xF0 not kept, 8 bytes: m_object's text once more, and its font, which the text knows too
};

}  // namespace msr::game
