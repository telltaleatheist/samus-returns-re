// The menus' pictures by name: each is a rectangle on a sheet, and a sheet is a texture. docs/menus.md, "Picture sheets".
#pragma once
#include <cstdint>

#include "crt/arm_float.h"
#include "game/base/list.h"
#include "game/base/name_table.h"
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/math/vector2.h"

namespace msr::game {

class SpriteSheet;

// A rectangle on the sheet, in parts of the sheet's size.
struct SpriteFrame {
    static constexpr uint32_t k3dsSize = 0x14;
    float u = 0;                      // +0x00
    float v = 0;                      // +0x04
    float width = 1;                  // +0x08
    float height = 1;                 // +0x0C
    float angle = 0;                  // +0x10, added to the widget's
};

class SpriteItem {
 public:
    static constexpr uint32_t k3dsSize = 0x34;

    SpriteItem(const String& name, SpriteSheet& sheet, NamedValues& values);   // @ 0x004EE5C8
    ~SpriteItem();                                         // @ 0x0016B478
    SpriteItem(const SpriteItem&) = delete;
    SpriteItem& operator=(const SpriteItem&) = delete;

    // Sets one frame from a script's values, in parts of the sheet or in pixels; what isn't there stays. The list ends with
    // this frame then, so those after it are gone.
    void set_frame(uint32_t number, NamedValues& values);  // @ 0x004EE14C

    // In pixels, by its first frame; nothing for a sheet without a size. in 0x001CD850
    Vector2 size() const;

    String m_name;                    // +0x00
    List<SpriteFrame> m_frames{1};    // +0x14
    SpriteSheet* m_sheet = nullptr;   // +0x2C, another item's when its first frame came from there
    // +0x30 not kept, 4 bytes: a heap (0x00151004) from the screens that add an item themselves, null from scripts
    uint32_t m_holders = 0;           // ours alone: the sprites that show it, and the table of all once its sheet is gone
    bool m_is_off_sheet = false;      // ours alone: the last of them deletes it. FIX (A)

    void hold() { ++m_holders; }
    void let_go();                                         // deletes it when nobody else has it and no sheet does

 private:
    void look_at(SpriteSheet* sheet);
};

class SpriteSheet {
 public:
    static constexpr uint32_t k3dsSize = 0x48;

    SpriteSheet(const String& name, uint32_t width, uint32_t height) : m_name(name), m_width(width), m_height(height) {}   // @ 0x004A32A8
    SpriteSheet(const SpriteSheet&) = delete;
    SpriteSheet& operator=(const SpriteSheet&) = delete;

    // Null when there is one of that name.
    SpriteItem* add_item(const String& name, NamedValues& values);   // @ 0x004A3060

    // With its items. FIX (A): what somebody still has stays: an item that a sprite shows, a sheet that an item points to.
    void destroy();                                                  // @ 0x0014FE94

    // Deletes it. False when there is none.
    bool remove_item(const String& name);                            // @ 0x004A2F00

    String m_name;                    // +0x00, the texture's
    uint32_t m_width;                 // +0x14, in pixels
    uint32_t m_height;                // +0x18
    NameTable<SpriteItem*> m_items;   // +0x1C
    uint32_t m_users = 0;             // ours alone: the items that point to it, on any sheet
    bool m_is_gone = false;           // ours alone: the last of them deletes it

 private:
    ~SpriteSheet() = default;
    friend class SpriteItem;
};

inline SpriteItem::~SpriteItem() { look_at(nullptr); }

inline void SpriteItem::look_at(SpriteSheet* sheet) {
    if (sheet) ++sheet->m_users;
    if (m_sheet && --m_sheet->m_users == 0 && m_sheet->m_is_gone) delete m_sheet;
    m_sheet = sheet;
}

inline void SpriteItem::let_go() {
    if (--m_holders == 0 && m_is_off_sheet) delete this;
}

inline Vector2 SpriteItem::size() const {
    if (!m_sheet->m_width || !m_sheet->m_height) return {0, 0};
    const SpriteFrame& first = *m_frames.begin();
    return {crt::canonical(first.width * static_cast<float>(m_sheet->m_width)), crt::canonical(first.height * static_cast<float>(m_sheet->m_height))};
}

// The part of the menus' manager that holds them.
class SpriteSheets {
 public:
    static constexpr uint32_t k3dsSize = 0x58;

    SpriteSheet* sheet(const String& name);                // @ 0x0044A244, null when there is none
    SpriteItem* item(const String& name);                  // @ 0x001C9F5C, on whichever sheet; null when there is none
    // The one that is there, when there is one of that name.
    SpriteSheet& add_sheet(const String& name, uint32_t width, uint32_t height);              // @ 0x00449F74
    // Null when there is no such sheet, or when it has an item of that name.
    SpriteItem* add_item(const String& sheet, const String& name, NamedValues& values);       // @ 0x0044A58C

    // Takes the item of that name out of the table of all, and deletes the one on that sheet; with one name on two sheets
    // they needn't be the same. False when there was none to delete. tell: whether the widgets that show it hear of it.
    bool remove_item(const String& sheet, const String& name, bool tell);                     // @ 0x0044B8E8

    // Deletes a sheet with its items. An item goes out of the table of all when the one of that name there points to this
    // sheet: another sheet's may, and one of its own that was made from another sheet's stays there. tell: as above.
    void remove_sheet(const String& name, bool tell);                                        // @ 0x0044A904
    void remove_all();                                                                       // in 0x00139BA0

    NameTable<SpriteSheet*> m_sheets;   // +0x00
    NameTable<SpriteItem*> m_items;     // +0x2C, of all sheets; the first of a name

 private:
    void forget(const String& name);
};

// The menus' manager's, at +0x1A8.
SpriteSheets& sprite_sheets();

}  // namespace msr::game
