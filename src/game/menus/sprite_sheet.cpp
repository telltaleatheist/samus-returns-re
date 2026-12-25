#include "game/menus/sprite_sheet.h"

#include "crt/arm_float.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

SpriteItem::SpriteItem(const String& name, SpriteSheet& sheet, NamedValues& values) : m_name(name), m_sheet(&sheet) {
    set_frame(0, values);
}

void SpriteItem::set_frame(uint32_t number, NamedValues& values) {
    m_frames.resize(number + 1);
    SpriteFrame& frame = m_frames[number];
    String other;
    if (values.get(name_hash("InitFromSpriteSheetItemFrame0"), &other))
        if (SpriteItem* const from = sprite_sheets().item(other)) {
            m_sheet = from->m_sheet;
            frame = from->m_frames[0];
        }
    values.get_number(StringId("UOffset"), &frame.u);
    values.get_number(StringId("VOffset"), &frame.v);
    values.get_number(StringId("AngleOffset"), &frame.angle);
    values.get_number(StringId("UScale"), &frame.width);
    values.get_number(StringId("VScale"), &frame.height);
    // Whole numbers only: one written with a point is passed over. The original also moves the edges in by a number that is
    // 0 (at 0x006C52CC).
    const auto pixels = [&values](const char* name, float* part, uint32_t size) {
        int32_t value = 0;
        if (values.get(name_hash(name), &value)) *part = crt::canonical(float(value) / float(size));
    };
    pixels("UPixelOffset", &frame.u, m_sheet->m_width);
    pixels("VPixelOffset", &frame.v, m_sheet->m_height);
    pixels("UPixelScale", &frame.width, m_sheet->m_width);
    pixels("VPixelScale", &frame.height, m_sheet->m_height);
}

SpriteItem* SpriteSheet::add_item(const String& name, NamedValues& values) {
    if (m_items.find(name)) return nullptr;
    auto* const item = new SpriteItem(name, *this, values);
    m_items.add(name, item);
    return item;
}

bool SpriteSheet::remove_item(const String& name) {
    const auto* const node = m_items.find(name);
    if (!node) return false;
    if (node->value->m_sprites)
        node->value->m_is_off_sheet = true;
    else
        delete node->value;   // 0x0016B478
    m_items.remove(name);
    return true;
}

SpriteSheet* SpriteSheets::sheet(const String& name) {
    const auto* const node = m_sheets.find(name);
    return node ? node->value : nullptr;
}

SpriteItem* SpriteSheets::item(const String& name) {
    const auto* const node = m_items.find(name);
    return node ? node->value : nullptr;
}

SpriteSheet& SpriteSheets::add_sheet(const String& name, uint32_t width, uint32_t height) {
    if (SpriteSheet* const there = sheet(name)) return *there;
    auto* const made = new SpriteSheet(name, width, height);
    m_sheets.add(name, made);
    return *made;
}

SpriteItem* SpriteSheets::add_item(const String& sheet_name, const String& name, NamedValues& values) {
    SpriteSheet* const on = sheet(sheet_name);
    SpriteItem* const item = on ? on->add_item(name, values) : nullptr;
    if (item) m_items.add(name, item);
    return item;
}

bool SpriteSheets::remove_item(const String& sheet_name, const String& name, bool tell) {
    SpriteSheet* const on = sheet(sheet_name);
    SpriteItem* const known = on ? item(name) : nullptr;
    if (!known) return false;
    if (tell) picture_goes(*known);
    m_items.remove(name);
    return on->remove_item(name);
}

}  // namespace msr::game
