// A quarter of the gallery's picture on the upper screen, with its padlock. docs/menus.md, "How the main menu is made".
#include <string>

#include "game/menus/display_container.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"

namespace msr::game {

namespace {

constexpr float kCorner = 0.055f, kCornerTall = 22 / 240.0f;

void add_to(CDisplayObjectContainer* in, CDisplayObject* part) {
    if (in && part) in->add(*part);
}

CSprite* make(const std::string& name, const char* picture, const PartPlace& place) {
    CSprite* const made = make_sprite(StringId(name.c_str()), String(picture));
    place_on_top(made, place);
    return made;
}

CDisplayObjectContainer* make_box(const std::string& name, const PartPlace& place) {
    CDisplayObjectContainer* const made = make_container(StringId(name.c_str()), nullptr);
    place_on_top(made, place);
    return made;
}

// The lines that run over a locked one, each `from_top` pixels down.
template <size_t n>
void make_lines(std::array<PartRef<CSprite>, n>& kept, const std::string& name, CDisplayObjectContainer* in, float wide, const int (&from_top)[n]) {
    for (size_t i = 0; i < n; ++i) {
        const PartPlace place{.m_position = {0, static_cast<float>(from_top[i]) / 240}, .m_size = {wide, 0.0125f}, .m_across = Edge::kMiddle};
        CSprite* const line = make(name + std::to_string(i), "MainmenuFXLine", place);
        kept[i] = line;
        if (line) line->set_color({1, 1, 1, 0.8f});
        add_to(in, line);
    }
}

void enable(CDisplayObject* part, bool enabled) {
    if (part) part->set_enabled(enabled);
}

void make_opaque(CSprite* sprite) {
    if (!sprite) return;
    Color color = sprite->m_own.m_color;
    color.a = 1;
    sprite->set_color(color);
}

// @ 0x004AFC08
CSprite* make_corner(const std::string& name, bool top, bool left) {
    CSprite* const made = make(name, "MainmenuCellschozo01",
                               {.m_position = {0, 0}, .m_size = {kCorner, kCornerTall}, .m_across = left ? Edge::kNear : Edge::kFar, .m_down = top ? Edge::kNear : Edge::kFar});
    flip(made, !left, !top);
    return made;
}

// @ 0x004B0A00
CSprite* make_top_or_bottom(const std::string& name, bool top) {
    CSprite* const made = make(name, "MainmenuCellschozo02", {.m_position = {kCorner, 0}, .m_size = {0.37f, kCornerTall}, .m_down = top ? Edge::kNear : Edge::kFar});
    if (made) flip(made, made->m_flipped_across, !top);
    return made;
}

// @ 0x004B08CC
CSprite* make_side(const std::string& name, bool left) {
    CSprite* const made = make(name, "MainmenuCellschozo03", {.m_position = {0, kCornerTall}, .m_size = {kCorner, 67 / 240.0f}, .m_across = left ? Edge::kNear : Edge::kFar});
    if (made) flip(made, !left, made->m_flipped_down);
    return made;
}

}  // namespace

void GalleryQuarter::make(const std::string& name, CDisplayObjectContainer* in, const Vector2& place, const Vector2& size) {
    const PartPlace whole{.m_position = place, .m_size = size};
    const auto in_middle = [](const Vector2& of, bool enabled = true) {
        return PartPlace{.m_position = {0, 0}, .m_size = of, .m_across = Edge::kMiddle, .m_down = Edge::kMiddle, .m_enabled = enabled};
    };
    CDisplayObjectContainer* const lock = make_box(name + "_LockComp", whole);
    m_lock = lock;
    add_to(in, lock);
    const auto add_round = [&](PartRef<CSprite>& kept, const char* part, const char* picture) {
        CSprite* const made = game::make(name + part, picture, in_middle({0.15f, 0.25f}));
        kept = made;
        add_to(lock, made);
    };
    add_round(m_padlock, "_PadlockSprite", "Mainmenupadlock");
    add_round(m_inner_circle, "_InnerCircleSprite", "MainmenuCircle_anim00");
    add_round(m_outer_circle, "_OuterCircleSprite", "MainmenuCircleBig");

    CDisplayObjectContainer* const lines_a = make_box(name + "_HorBarComp1", in_middle(size, false));
    m_lines_a = lines_a;
    add_to(lock, lines_a);
    make_lines(m_line_a, name + "_HorBarSprite1_", lines_a, size.x, {13, 21, 31, 38, 42, 59, 76, 88, 99});
    CDisplayObjectContainer* const lines_b = make_box(name + "_HorBarComp2", in_middle(size, false));
    m_lines_b = lines_b;
    add_to(lock, lines_b);
    make_lines(m_line_b, name + "_HorBarSprite2_", lines_b, size.x, {4, 47, 55, 66, 81});
    reset_lines();

    CSprite* const flare = game::make(name + "_FlareSprite", "Flare", in_middle(size, false));
    m_flare = flare;
    if (flare) flare->set_color({1, 1, 1, 1});
    add_to(lock, flare);

    auto* const image = new CSprite;   // without a picture yet
    start_widget(*image, StringId((name + "_Image").c_str()), nullptr);
    m_image = image;
    place_on_top(image, whole);
    add_to(in, image);

    CSprite* const flash = game::make(name + "_FlashSprite", "WhiteSquare", {.m_position = place, .m_size = size, .m_enabled = false});
    m_flash = flash;
    if (flash) flash->set_color({0, 0.917647f, 0.94902f, 1});
    add_to(in, flash);

    CDisplayObjectContainer* const frame = make_box(name + "_FrameComp", whole);
    m_frame = frame;
    add_to(in, frame);
    add_to(frame, make_corner(name + "_FrameSpriteTL", true, true));
    add_to(frame, make_corner(name + "_FrameSpriteTR", true, false));
    add_to(frame, make_corner(name + "_FrameSpriteBL", false, true));
    add_to(frame, make_corner(name + "_FrameSpriteBR", false, false));
    add_to(frame, make_top_or_bottom(name + "FrameSpriteT", true));
    add_to(frame, make_top_or_bottom(name + "FrameSpriteB", false));
    add_to(frame, make_side(name + "FrameSpriteL", true));
    add_to(frame, make_side(name + "FrameSpriteR", false));
}

void GalleryQuarter::set_state(int32_t state) {
    switch (state) {
        case 0:
            enable(m_lock.get(), false);
            enable(m_image.get(), false);
            enable(m_frame.get(), false);
            mF4 = 0;
            break;
        case 1:
            enable(m_lock.get(), true);
            make_opaque(m_outer_circle.get());
            enable(m_padlock.get(), true);
            enable(m_flash.get(), false);
            enable(m_lines_a.get(), false);
            enable(m_lines_b.get(), false);
            enable(m_image.get(), false);
            enable(m_frame.get(), true);
            mF4 = 0;
            break;
        case 2:
            enable(m_lock.get(), false);
            enable(m_image.get(), true);
            make_opaque(m_image.get());
            enable(m_frame.get(), true);
            mF4 = 1;
            break;
    }
}

void GalleryQuarter::reset_lines() {
    static constexpr float kA[] = {0.321f, 0.342f, 0.389f, 0.379f, 0.347f, 0.411f, 0.347f, 0.368f, 0.326f};   // @ 0x006C69FC
    static constexpr float kB[] = {0.189f, 0.232f, 0.263f, 0.232f, 0.232f};                                      // @ 0x006C6A20
    for (size_t i = 0; i < m_line_a.size(); ++i)
        if (CSprite* const line = m_line_a[i].get()) line->set_scale({kA[i], 1});
    for (size_t i = 0; i < m_line_b.size(); ++i)
        if (CSprite* const line = m_line_b[i].get()) line->set_scale({kB[i], 1});
}

}  // namespace msr::game
