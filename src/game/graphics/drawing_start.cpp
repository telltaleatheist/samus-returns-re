#include "game/graphics/drawing_start.h"

#include "game/graphics/beside_view.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/lights.h"
#include "game/graphics/quad_buffers.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

namespace {

constexpr const char* kFlatShader = "shader_hud";   // @ 0x0070AEB4

// @ 0x0017207C
const Texture* texture_of(const resource::Resource* loaded) {
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(loaded);
    return graphics && graphics->texture_file() ? graphics->texture_file()->texture() : nullptr;
}

}  // namespace

void start_drawer(Drawer& drawer, file::Registry& devices, resource::ResourceManager& resources) {
    g_quads.start();
    g_shader_list = new ShaderList(devices, resources);
    resources.set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    g_shader_list->read_material(kFlatShader);
    add_viewport({g_points_beside, 0, 400, 240});
    g_large_items = new LargeItemPool;
    g_large_items->reset();
    g_small_items = new SmallItemPool;
    g_small_items->reset();
    set_flat(drawer, false, true);
    drawer.m_mask_file = resources.load(StringId("system/engine/postprocess/textures/tex00.bctex"), resource::Group::Graphics, 3);
    drawer.m_mask = texture_of(drawer.m_mask_file);
    make_home_sign(drawer, resources);
}

void end_drawer(Drawer& drawer) {
    free_picture(drawer.m_home_sign);
    drawer.m_home_sign = nullptr;
    g_shader_list->resources().give_back(drawer.m_home_sign_file);
    drawer.m_home_sign_file = nullptr;
    drawer.m_home_sign_texture = nullptr;
    g_shader_list->resources().give_back(drawer.m_mask_file);
    drawer.m_mask_file = nullptr;
    drawer.m_mask = nullptr;
    delete g_small_items;
    g_small_items = nullptr;
    delete g_large_items;
    g_large_items = nullptr;
    g_shader_list->give_back(g_shader_list->find(StringId(kFlatShader)));
    delete g_shader_list;
    g_shader_list = nullptr;
    g_quads.end();
}

void make_home_sign(Drawer& drawer, resource::ResourceManager& resources) {
    drawer.m_home_sign_file = resources.load(StringId("system/engine/textures/system_ui_disabled.bctex"), resource::Group::Graphics, 3);
    drawer.m_home_sign_texture = texture_of(drawer.m_home_sign_file);
    ScreenPicture* const sign = drawer.m_home_sign = make_picture(nullptr);
    // The other way around than a picture that covers the screen has them.
    constexpr float kCorners[4][2] = {{1, 0}, {1, 1}, {0, 0}, {0, 1}};
    for (int i = 0; i < 4; ++i)
        set_picture_corner(sign, i, kCorners[i]);
    fill_picture(sign);
    place_picture(sign, scale_matrix(0.2f, 0x1.9a1caap-3f, 1.0f));
    sign->m_texture = drawer.m_home_sign_texture;
}

void FrameDrawing::start(file::Registry& devices, resource::ResourceManager& resources) {
    g_drawer = m_drawer = new Drawer;
    start_lights();
    start_drawer(*m_drawer, devices, resources);
    m_scene = new Scene;
    m_scene->start();
    g_picture_effects.start();
    choose_picture_effect(PictureEffect::kBloom);   // @ 0x00113B0C
    m_on = true;
}

FrameDrawing::~FrameDrawing() {
    if (!m_drawer)
        return;
    delete m_scene;
    g_picture_effects.end();
    end_drawer(*m_drawer);
    delete m_drawer;
    g_drawer = nullptr;
}

}  // namespace msr::game
