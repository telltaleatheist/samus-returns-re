// The rectangles of the two screen fades (game/engine/fades.h) in the top screen's pass, which steps and draws them.
#include <memory>
#include <vector>

#include "game/engine/fades.h"
#include "game/engine/game_steps.h"
#include "game/graphics/flat_items.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_object.h"
#include "game/graphics/scene.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"

namespace msr::game {
namespace {

// In the original the rectangle is this itself. vtable 0x006E8400
struct FadeInPass : PassObject {
    explicit FadeInPass(FadeRectangle& of) : m_rectangle(of) {
        m_can_be_unseen = false;
        m_order = of.m_order;
        m_item.m_drawn = of.m_shape->m_picture;
    }
    void step(float seconds) override { m_rectangle.step(seconds); }
    DrawnItem* item() override { return &m_item; }

    FadeRectangle& m_rectangle;
    DrawnPicture m_item;
};

struct Held {
    explicit Held(FadeRectangle& of) : m_object(of) {}
    uint32_t m_marks = 0x090CF001;
    FadeInPass m_object;
};
std::vector<std::unique_ptr<Held>> shown;

}  // namespace

// Its file stays loaded as long as the resources are there: both fades last as long as the game.
const Texture* fade_texture() {
    const resource::Resource* const file = g_shader_list ? g_shader_list->resources().load(StringId("gui/textures/white.bctex"), resource::Group::Graphics, 0xC) : nullptr;
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(file);
    const resource::TextureFile* const texture = graphics ? graphics->texture_file() : nullptr;
    return texture ? texture->texture() : nullptr;
}

void show_on_top_screen(FadeRectangle& rectangle) {
    if (!g_frame_drawing) return;                // a test's game that draws nothing
    rectangle.m_shape->m_picture->m_beside = Beside::kItself;
    Held& its = *shown.emplace_back(std::make_unique<Held>(rectangle));
    put_in_pass(its.m_marks, its.m_object, kPassTop);
}

void stop_showing(FadeRectangle& rectangle) {
    std::erase_if(shown, [&](const std::unique_ptr<Held>& each) {
        if (&each->m_object.m_rectangle != &rectangle) return false;
        take_from_pass(each->m_marks, each->m_object);
        return true;
    });
}

}  // namespace msr::game
