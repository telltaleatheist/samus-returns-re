// Pictures and labels put on the menus' stages, drawn through the game's own frame on the computer's graphics card, without a
// window, and read back: each on its stage's screen and nowhere else. The textures, the shader, the font and the text are the
// player's (MSR_DUMP). With MSR_PICTURES, a folder, the labels' frames are saved there.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "check.h"
#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_object.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/resource/resource_manager.h"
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
    same("uses of the texture's file", sheet ? sheet->uses() : 0, uses);
    text::Texts texts(&files->devices);
    texts.start(1);
    text::g_texts = &texts;
    auto fonts = std::make_unique<text::Fonts>(resources.get());
    fonts->name("digital_hefty", {"system/fonts/mlsix14.bfont", "", 0, false});
    text::g_fonts = fonts.get();
    labels_on_stages();
    fonts.reset();
    drawing.reset();
    g_frame_drawing = nullptr;
    g_renderer = nullptr;
    return finish("pictures on stages");
}
