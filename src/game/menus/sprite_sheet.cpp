#include "game/menus/sprite_sheet.h"

#include "crt/arm_float.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

SpriteItem::SpriteItem(const String& name, SpriteSheet& sheet, NamedValues& values) : m_name(name) {
    look_at(&sheet);
    set_frame(0, values);
}

void SpriteItem::set_frame(uint32_t number, NamedValues& values) {
    m_frames.resize(number + 1);
    SpriteFrame& frame = m_frames[number];
    String other;
    if (values.get(name_hash("InitFromSpriteSheetItemFrame0"), &other))
        if (SpriteItem* const from = sprite_sheets().item(other)) {
            look_at(from->m_sheet);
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

namespace {

void take_off_sheet(SpriteItem* item) {
    item->m_is_off_sheet = true;
    if (!item->m_holders) delete item;
}

}  // namespace

bool SpriteSheet::remove_item(const String& name) {
    const auto* const node = m_items.find(name);
    if (!node) return false;
    take_off_sheet(node->value);
    m_items.remove(name);
    return true;
}

void SpriteSheet::destroy() {
    for (const auto* node = m_items.first(); node; node = node->next) take_off_sheet(node->value);
    m_is_gone = true;
    if (!m_users) delete this;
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
    forget(name);
    return on->remove_item(name);
}

// Out of the table of all. One that only that table still had goes with it.
void SpriteSheets::forget(const String& name) {
    SpriteItem* const known = item(name);
    m_items.remove(name);
    if (known && known->m_is_off_sheet) known->let_go();
}

void SpriteSheets::remove_sheet(const String& name, bool tell) {
    SpriteSheet* const gone = sheet(name);
    if (!gone) return;
    for (const auto* node = gone->m_items.first(); node; node = node->next) {
        if (tell) picture_goes(*node->value);
        SpriteItem* const known = item(node->value->m_name);
        if (known && known->m_sheet == gone)
            forget(node->value->m_name);
        else if (known == node->value)
            known->hold();   // FIX (A): the original leaves the name there, and what it leads to is freed
    }
    m_sheets.remove(name);
    gone->destroy();
}

void SpriteSheets::remove_all() {
    while (const auto* const node = m_items.first()) forget(String(node->name));
    while (const auto* const node = m_sheets.first()) {
        SpriteSheet* const gone = node->value;
        m_sheets.remove(String(node->name));
        gone->destroy();
    }
}

}  // namespace msr::game
