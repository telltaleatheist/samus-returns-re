// The native functions that hand what a script gives to the menus.
#include <memory>
#include <optional>
#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/touch_shape.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/script/script_host.h"

namespace msr::script {

namespace {

// Where the items go whose script names no sheet.
constexpr const char* kNoSheet = "[ALIAS]";

}  // namespace

void fill(NamedValues& to, const Properties& from) {
    for (const auto& [name, held] : from.values) {
        if (const auto* number = std::get_if<float>(&held))
            to.set(name, *number);
        else if (const auto* whole = std::get_if<int32_t>(&held))
            to.set(name, *whole);
        else if (const auto* on = std::get_if<bool>(&held))
            to.set(name, *on);
        else if (const auto* text = std::get_if<std::string>(&held))
            to.set(name, text->c_str());
    }
}

namespace {

const Properties::Held* held(const Properties& from, const std::string& name) {
    const uint32_t hash = name_hash(name.c_str());
    for (const auto& [id, value] : from.values)
        if (id.hash() == hash) return &value;
    return nullptr;
}

std::optional<float> a_number(const Properties& from, const std::string& name) {
    const Properties::Held* const value = held(from, name);
    if (const auto* number = value ? std::get_if<float>(value) : nullptr) return *number;
    if (const auto* whole = value ? std::get_if<int32_t>(value) : nullptr) return static_cast<float>(*whole);
    return std::nullopt;
}

}  // namespace

// ID1 and X11, Y11, X12, Y12 and so on, then ID2 and X21: the number of the shape and the number of the point with nothing
// between them. It ends at the first shape without an ID or a first point, and at an X without its Y; that shape isn't kept.
int create_shape(lua_State* L) {
    Properties given;
    if (!read_arguments(L, "t", &given)) return 0;
    for (int i = 1;; ++i) {
        const std::string number = std::to_string(i);
        const Properties::Held* const id = held(given, "ID" + number);
        const auto* const name = id ? std::get_if<std::string>(id) : nullptr;
        if (!name) return 0;
        auto shape = std::make_unique<game::TouchShape>();
        std::optional<float> x = a_number(given, "X" + number + "1");
        for (int j = 1; j == 1 || x; ++j) {
            const std::optional<float> y = x ? a_number(given, "Y" + number + std::to_string(j)) : std::nullopt;
            if (!y) return 0;
            shape->m_points.append({*x, *y, 0});
            x = a_number(given, "X" + number + std::to_string(j + 1));
        }
        shape->m_is_closed = true;
        game::touch_shapes().add(StringId(name->c_str()), std::move(shape));
    }
}

// A script of the menus' that calls CreateShape, only run for that.
int load_shapes(lua_State* L) {                                     // with 0x00449AF4
    const char* name = "";
    if (read_arguments(L, "s", &name)) {
        g_script_host->load("gui/scripts/" + std::string(name) + ".lua", name);
        g_script_host->unload(name);
    }
    return 0;
}

int add_sprite_sheet(lua_State* L) {
    const char* name = "";
    float width = 0, height = 0;
    if (read_arguments(L, "sff", &name, &width, &height))
        game::sprite_sheets().add_sheet(String(name), uint32_t(crt::to_s32(width + 0.5f)), uint32_t(crt::to_s32(height + 0.5f)));
    return 0;
}

int add_sprite_sheet_item(lua_State* L) {
    const char* name = "";
    const char* sheet_name = "";
    Properties properties;
    if (!read_arguments_from(L, 0, true, "sst", &name, &sheet_name, &properties))
        return 0;
    NamedValues values;
    fill(values, properties);
    const String sheet(*sheet_name ? sheet_name : kNoSheet);
    auto& sheets = game::sprite_sheets();
    if (!sheets.sheet(sheet)) {
        int32_t width = 0, height = 0;
        values.get(name_hash("TextureWidth"), &width);
        values.get(name_hash("TextureHeight"), &height);
        sheets.add_sheet(sheet, uint32_t(width), uint32_t(height));
    }
    sheets.add_item(sheet, String(name), values);
    return 0;
}

int set_sprite_sheet_item_frame(lua_State* L) {
    const char* name = "";
    int32_t number = 0;
    Properties properties;
    if (!read_arguments(L, "sit", &name, &number, &properties) || number < 0)
        return 0;
    if (game::SpriteItem* const item = game::sprite_sheets().item(String(name))) {
        NamedValues values;
        fill(values, properties);
        item->set_frame(uint32_t(number), values);
    }
    return 0;
}

int set_sprite_sheet_item_alias(lua_State* L) {
    const char* name = "";
    const char* other = "";
    bool tell = false;
    if (!read_arguments_from(L, 0, true, "ssb", &name, &other, &tell))
        return 0;
    auto& sheets = game::sprite_sheets();
    const String alias(name), sheet(kNoSheet);
    sheets.add_sheet(sheet, 0, 0);
    sheets.remove_item(sheet, alias, tell);
    if (sheets.item(String(other))) {
        NamedValues values;
        values.set(StringId("InitFromSpriteSheetItemFrame0"), other);
        sheets.add_item(sheet, alias, values);
    }
    return 0;
}

int destroy_sprite_sheet_item_alias(lua_State* L) {
    const char* name = "";
    bool tell = true;
    if (read_arguments_from(L, 0, true, "sb", &name, &tell))
        game::sprite_sheets().remove_item(String(kNoSheet), String(name), tell);
    return 0;
}

int destroy_sprite_sheet(lua_State* L) {
    const char* name = "";
    bool tell = true;
    if (read_arguments_from(L, 0, true, "sb", &name, &tell))
        game::sprite_sheets().remove_sheet(String(name), tell);
    return 0;
}

// Its size in parts of a stage. Nothing without such a picture or stage.
int sprite_sheet_item_props(lua_State* L) {
    const char* name = "";
    const char* stage_name = "";
    if (!read_arguments(L, "ss", &name, &stage_name))
        return 0;
    const game::MenuStage* const stage = game::g_menus ? game::g_menus->stage(StringId(stage_name)) : nullptr;
    const game::SpriteItem* const item = stage ? game::sprite_sheets().item(String(name)) : nullptr;
    if (!item)
        return 0;
    const Vector2 size = game::scale_of(stage->m_number).parts(item->size());
    Properties given;
    given.set(StringId("ScaleX"), size.x);
    given.set(StringId("ScaleY"), size.y);
    return push_values(L, {&given});
}

int add_symbol_table(lua_State* L) {
    int32_t number = 0;
    const char* name = "";
    if (read_arguments(L, "is", &number, &name))
        game::g_menus->m_symbols.set(number, String(name));
    return 0;
}

int add_symbol_glyph_table(lua_State* L) {
    int32_t number = 0;
    const char* texts[3] = {"", "", ""};
    if (read_arguments(L, "isss", &number, &texts[0], &texts[1], &texts[2]))
        game::g_menus->m_symbols.make_room(number);
    return 0;
}

}  // namespace msr::script
