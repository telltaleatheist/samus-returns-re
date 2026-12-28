// Pictures, labels and a script's sprites put on the menus' stages, drawn through the game's own frame on the computer's graphics card, without a
// window, and read back: each on its stage's screen and nowhere else, and what one leaves of the wider view's sides. The textures, the shader, the font and the text are the
// player's (MSR_DUMP), and so is the menus' first script. With MSR_PICTURES, a folder, some of the frames are saved there.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/draw.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_object.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/reflection/class_table.h"
#include "game/resource/resource_manager.h"
#include "game/script/script_host.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "platform/fs/storages.h"
#include "platform/gfx/game_window.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kTexture = "system/engine/textures/system_ui_disabled.bctex";

struct NoSaves : file::Storage {
    file::Status read(const std::string&, std::vector<uint8_t>*) override { return file::Status::NotFound; }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

gfx::GameWindow* window;

// How many pixels of a screen aren't black, after a frame.
int lit(const gfx::Image& whole, const gfx::Rect& screen) {
    int count = 0;
    for (int y = screen.y; y < screen.y + screen.height; ++y)
        for (int x = screen.x; x < screen.x + screen.width; ++x) {
            const uint8_t* const c = &whole.rgba[size_t((y * whole.width + x) * 4)];
            count += c[0] || c[1] || c[2];
        }
    return count;
}

// The screens begin black: a pass with nothing but its camera leaves its screen as it was, as in the original.
gfx::Image frame(const char* what, bool top, bool touch) {
    for (const bool touch_screen : {false, true}) g_renderer->clear({touch_screen, true, true, {0, 0, 0, 1}, 1});
    g_frame_drawing->begin();
    g_frame_drawing->prepare(1.0f / 60);
    g_frame_drawing->draw();
    g_frame_drawing->present();
    gfx::Image whole;
    CHECK(window->read(&whole));
    if (whole.rgba.empty()) return whole;
    const gfx::ScreenLayout layout;
    const int on_top = lit(whole, layout.top), on_touch = lit(whole, layout.touch);
    if ((on_top > 0) != top || (on_touch > 0) != touch) {
        std::printf("%s: %d pixels of the top screen and %d of the touch screen are lit\n", what, on_top, on_touch);
        ++failures;
    }
    return whole;
}

PictureObject* put(int32_t stage) {
    PictureObject* const picture = make_picture_object(StringId(kTexture), stage);
    CHECK(picture);
    if (!picture) std::exit(finish("pictures on stages"));
    fill_picture(picture->m_object.m_item->picture());
    return picture;
}

void on_stages() {
    MenuStage up, down;
    up.set_up(StringId("Up"), kStageUp);
    down.set_up(StringId("Down"), kStageDown);
    up.set_on(true);
    down.set_on(true);
    frame("nothing", false, false);
    PictureObject* const high = put(kStageUp);
    frame("one above", true, false);
    PictureObject* const low = put(kStageDown);
    frame("both", true, true);
    up.set_up(StringId("Up"), kStageUp);   // with a camera already
    frame("both, the stage set up again", true, true);
    high->m_object.set_on(false);
    frame("the one above off", false, true);
    high->m_object.set_on(true);
    delete_object(low, kStageDown);
    frame("the one below gone", true, false);
    delete_object(high, kStageUp);
    frame("both gone", false, false);
    CHECK(!make_picture_object(StringId("textures/no_such_picture.bctex"), kStageUp));
    frame("one without a file", false, false);
}

// A picture over the whole upper screen in the wider view: what it leaves of a blue one below it at the two sides.
void beside_a_picture() {
    std::string why;
    const auto wide = gfx::GameWindow::open(false, false, "", &why, gfx::wide_view(kWideBeside));
    CHECK(wide);
    if (!wide) return;
    gfx::Renderer* const before = g_renderer;
    g_renderer = &wide->renderer();
    g_points_beside = kWideBeside;
    {
        MenuStage up;
        up.set_up(StringId("Up"), kStageUp);
        up.set_on(true);
        static const std::vector<uint8_t> texels(8 * 8 * 4, 255);
        static const Texture white{0, 8, 8, 1, texels.data(), 0};
        const auto put_in = [](std::array<uint8_t, 4> color, Beside beside) {
            PictureObject* const object = make_picture_object(StringId(kTexture), kStageUp);
            CHECK(object);
            if (!object) std::exit(finish("pictures on stages"));
            ScreenPicture& picture = *object->m_object.m_item->picture();
            set_second_color(&picture, 1);
            fill_picture(&picture);
            picture.m_texture = &white;
            std::copy(color.begin(), color.end(), picture.m_color);
            picture.m_beside = beside;
            return object;
        };
        PictureObject* const ground = put_in({0, 0, 255, 255}, Beside::kItself);
        PictureObject* const object = put_in({255, 0, 0, 255}, Beside::kNothing);
        ground->m_object.set_order(1);   // the highest is drawn first
        ScreenPicture& picture = *object->m_object.m_item->picture();
        using Color = std::array<uint8_t, 3>;
        const Color black{0, 0, 0}, blue{0, 0, 255}, red{255, 0, 0};
        const struct { Beside beside; Color sides; } cases[] = {{Beside::kNothing, blue}, {Beside::kItself, red}, {Beside::kBlack, black}};
        for (const auto& each : cases) {
            picture.m_beside = each.beside;
            g_renderer->clear({false, true, true, {0, 0, 0, 1}, 1});
            g_frame_drawing->begin();
            g_frame_drawing->prepare(1.0f / 60);
            g_frame_drawing->draw();
            g_frame_drawing->present();
            gfx::Image whole;
            CHECK(wide->read(&whole) && whole.width == 426);
            const auto color_at = [&](int x) {
                const uint8_t* const c = &whole.rgba[size_t((120 * whole.width + x) * 4)];
                return Color{c[0], c[1], c[2]};
            };
            const struct { int x; Color wanted; } points[] = {{0, each.sides}, {12, each.sides}, {13, red}, {212, red}, {412, red}, {413, each.sides}, {425, each.sides}};
            for (const auto& p : points) {
                const Color c = color_at(p.x);
                if (c == p.wanted) continue;
                std::printf("beside a picture, way %d, %d across: %d %d %d\n", int(each.beside), p.x, c[0], c[1], c[2]);
                ++failures;
            }
            CHECK(picture.m_color[0] == 255 && picture.m_color[3] == 255);
        }
        delete_object(object, kStageUp);
        delete_object(ground, kStageUp);
    }
    g_points_beside = 0;
    g_renderer = before;
}

CLabel* add_label(int32_t stage, float x, float y) {
    auto* const label = new CLabel;
    label->start();
    Placement& own = label->m_own;
    own.m_stage = stage;
    own.m_in_tree = true;
    own.m_position = {x, y};
    label->set_text(String("#GUI_MENU001"));
    label->changed(kAllChanged);
    label->redraw();
    CHECK(label->first_page_lines() == 1);
    return label;
}

// Whether all that is lit of a screen is one line of text that begins at a place.
bool only_from(const gfx::Image& whole, const gfx::Rect& screen, float x, float y) {
    const gfx::Rect line{screen.x + int(x * float(screen.width)) - 1, screen.y + int(y * float(screen.height)) - 1, int(0.4f * float(screen.width)), 18};
    return lit(whole, line) == lit(whole, screen);
}

void save(const gfx::Image& picture, const char* name) {
    if (const char* const folder = std::getenv("MSR_PICTURES")) CHECK(picture.save_png(std::string(folder) + "/" + name));
}

void labels_on_stages() {
    MenuManager& menus = *new MenuManager;
    g_menus = &menus;
    menus.add_stage(StringId("Up"), kStageUp).set_on(true);
    menus.add_stage(StringId("Down"), kStageDown).set_on(true);
    menus.screen_changed();
    const gfx::ScreenLayout layout;
    CLabel* const high = add_label(kStageUp, 0.5f, 0.25f);
    const gfx::Image one = frame("a label above", true, false);
    CHECK(only_from(one, layout.top, 0.5f, 0.25f));
    save(one, "label_above.png");
    CLabel* const low = add_label(kStageDown, 0.5f, 0.75f);
    const gfx::Image both = frame("labels on both", true, true);
    CHECK(only_from(both, layout.top, 0.5f, 0.25f));
    CHECK(only_from(both, layout.touch, 0.5f, 0.75f));
    save(both, "labels.png");
    high->set_glyphs_shown(1);
    high->redraw();
    const gfx::Image letter = frame("one letter above", true, true);
    CHECK(lit(letter, layout.top) < lit(both, layout.top) / 4);
    high->m_own.m_visible = false;
    high->changed(kVisibleChanged);
    high->redraw();
    frame("the label above hidden", false, true);
    low->on_take_apart();
    frame("both labels gone", false, false);
    high->on_take_apart();
    delete high;
    delete low;
    delete &menus;
    g_menus = nullptr;
}

// Whether all that is lit of a screen is within a part of it.
bool only_in(const gfx::Image& whole, const gfx::Rect& screen, float x, float y, float width, float height) {
    const auto w = float(screen.width), h = float(screen.height);
    const gfx::Rect part{screen.x + int(x * w) - 1, screen.y + int(y * h) - 1, int(width * w) + 2, int(height * h) + 2};
    return lit(whole, part) == lit(whole, screen);
}

// What menu scripts do: a sheet, a picture on it, and a sprite that shows it. The menus' own steps draw it.
void sprites_of_a_script(const std::function<void(const char*)>& run) {
    MenuManager& menus = *g_menus;
    const auto step = [&](const char* what, bool top, bool touch) {
        menus.step(1.0f / 60);
        return frame(what, top, touch);
    };
    step("the menus without a sprite of ours", false, false);
    run("GUI.AddSpriteSheetItem('test_whole', 'system/engine/textures/SYSTEM_UI_DISABLED.bctex', {TextureWidth = 64, TextureHeight = 64})"
        "GUI.AddSpriteSheetItem('test_named', 'system/engine/textures/system_ui_disabled.bctex', {TextureWidth = 64, TextureHeight = 64})"
        "function sprite(name, stage, x, y)"
        "    local w = GUI.CreateDisplayObjectEx(name, 'CSprite', {StageID = stage, X = x, Y = y, SizeX = '0.25', SizeY = '0.25', Autosize = false,"
        "                                                        SpriteSheetItem = 'test_whole'})"
        "    GUI.GetDisplayObject('[Root]'):AddChild(w)"
        "    return w "
        "end "
        "high = sprite('TestHigh', 'Up', '0.5', '0.125')");
    const gfx::ScreenLayout layout;
    const gfx::Image one = step("a sprite above", true, false);
    CHECK(only_in(one, layout.top, 0.5f, 0.125f, 0.25f, 0.25f));
    save(one, "sprite_above.png");
    run("low = sprite('TestLow', 'Down', '0.25', '0.5')");
    // The debug screen's empty text is before it: nothing tells the viewport then, only the screen (docs/graphics.md).
    step("sprites on both, one after an empty text", true, true);
    run("GUI.SetProperties(GUI.GetDisplayObject('DebugMessage'), {Visible = false})");   // a text that is only disabled stays
    const gfx::Image both = step("sprites on both", true, true);
    CHECK(only_in(both, layout.top, 0.5f, 0.125f, 0.25f, 0.25f));
    CHECK(only_in(both, layout.touch, 0.25f, 0.5f, 0.25f, 0.25f));
    save(both, "sprites.png");
    run("GUI.SetProperties(high, {X = '0.125', SizeX = '0.125'})");
    CHECK(only_in(step("the one above moved", true, true), layout.top, 0.125f, 0.125f, 0.125f, 0.25f));
    run("GUI.SetProperties(high, {Visible = false})");
    step("the one above hidden", false, true);
    run("GUI.SetProperties(low, {Enabled = false})");
    step("the one below off", false, false);
    // A picture named in a label's text, on each screen: 64 pixels wide and high.
    run("function label(name, stage)"
        "    local w = GUI.CreateDisplayObjectEx(name, 'CLabel', {StageID = stage, X = '0.5', Y = '0.5', SizeX = '0.5', SizeY = '0.5',"
        "                                                        Font = 'digital_hefty', Text = '@[test_named]'})"
        "    GUI.GetDisplayObject('[Root]'):AddChild(w)"
        "    return w "
        "end "
        "above = label('TestLabelHigh', 'Up')");
    const gfx::Image named = step("a label's picture above", true, false);
    CHECK(only_in(named, layout.top, 0.5f, 0.35f, 64 / 400.0f, 0.35f));
    run("below = label('TestLabelLow', 'Down') GUI.SetProperties(above, {Visible = false})");
    const gfx::Image under = step("a label's picture below", false, true);
    CHECK(only_in(under, layout.touch, 0.5f, 0.35f, 64 / 320.0f, 0.35f));
    save(named, "label_picture_above.png");
    save(under, "label_picture_below.png");
}

// The menus as the game starts them, with their own script.
void menus_of_the_game(file::Registry& files) {
    lua::g_state = lua::new_state();
    lua::open_libraries(lua::g_state);
    build_classes();
    script::add_game_to_scripts(lua::g_state);
    const auto read = [&files](const std::string& path, std::string* data) {
        file::FilePtr file;
        if (!files.open_file(path, &file)) return false;
        const file::Bytes bytes = file->bytes();
        data->assign(bytes.begin(), bytes.end());
        return true;
    };
    script::ScriptHost scripts(read);
    script::g_script_host = &scripts;
    auto menus = std::make_unique<MenuManager>(read);
    g_menus = menus.get();
    InputDevices devices;
    g_input_devices = &devices;
    InputQueue queue;
    g_input_queue = &queue;
    auto game = std::make_unique<GameObject>();
    g_game = game.get();
    menus->start();
    sprites_of_a_script([](const char* code) {
        const bool ran = !luaL_loadstring(lua::g_state, code) && !lua_pcall(lua::g_state, 0, 0, 0);
        if (!ran) std::printf("%s\n", lua_tostring(lua::g_state, -1));
        CHECK(ran);
    });
    game.reset();
    g_game = nullptr;
    scripts.unload_all();
    script::g_script_host = nullptr;
    menus->m_sheets.remove_all();
    menus.reset();
    g_menus = nullptr;
    g_input_queue = nullptr;
    g_input_devices = nullptr;
    lua_close(lua::g_state);
    lua::g_state = nullptr;
}

}  // namespace

int main() {
    if (!start_unseen()) return 1;
    crt::set_game_float_mode();
    std::string why;
    const char* const dump = std::getenv("MSR_DUMP");
    const auto rom = open_dump_files(dump ? dump : "", &why);
    const auto card = rom ? gfx::GameWindow::open(false, false, "", &why) : nullptr;
    if (!card) {
        std::printf("%s\n", why.c_str());
        return 1;
    }
    window = card.get();
    NoSaves saves;
    const auto files = file::start_files(rom.get(), &saves);
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    const auto resources = resource::start_resources(&files->devices);
    g_renderer = &window->renderer();
    auto drawing = std::make_unique<FrameDrawing>();
    g_frame_drawing = drawing.get();
    drawing->start(files->devices, *resources);
    const resource::Resource* const sheet = resources->find(StringId(kTexture).hash());
    const int uses = sheet ? sheet->uses() : 0;
    on_stages();
    beside_a_picture();
    same("uses of the texture's file", sheet ? sheet->uses() : 0, uses);
    text::Texts texts(&files->devices);
    texts.start(1);
    text::g_texts = &texts;
    auto fonts = std::make_unique<text::Fonts>(resources.get());
    fonts->name("digital_hefty", {"system/fonts/mlsix14.bfont", "", 0, false});
    text::g_fonts = fonts.get();
    labels_on_stages();
    menus_of_the_game(files->devices);
    fonts.reset();
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("pictures on stages");
}
