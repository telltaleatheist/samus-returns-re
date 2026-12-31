// A quarter of the gallery's picture on the upper screen, with its padlock, and how that opens. docs/menus.md, "How the main menu is made".
#include <string>

#include "crt/arm_float.h"
#include "game/menus/display_container.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_looks.h"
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

void MenuCurve::begin(const float* points) {
    m_runs = true;
    m_point = 0;
    m_left = points[2] - points[0];
    m_slope = (points[3] - points[1]) / m_left;
}

// A step more once it is over gives what follows its points.
float MenuCurve::step(float value, float seconds, const float* points, int32_t count) {
    while (m_left < seconds) {
        const float* const at = points + 2 * ++m_point;
        if (m_point >= count - 1) {
            m_runs = false;
            return at[1];
        }
        seconds -= m_left;
        m_left = at[2] - at[0];
        m_slope = (at[3] - at[1]) / m_left;
        value = at[1];
    }
    m_left -= seconds;
    return value + seconds * m_slope;
}

void MenuSizeCurve::begin(const float* points) {
    m_runs = true;
    m_point = 0;
    m_left = points[3] - points[0];
    const float share = 1.0f / m_left;
    m_slope = {(points[4] - points[1]) * share, (points[5] - points[2]) * share};
}

Vector2 MenuSizeCurve::step(Vector2 value, float seconds, const float* points, int32_t count) {
    while (m_left < seconds) {
        const float* const at = points + 3 * ++m_point;
        if (m_point >= count - 1) {
            m_runs = false;
            return {at[1], at[2]};
        }
        seconds -= m_left;
        m_left = at[3] - at[0];
        const float share = 1.0f / m_left;
        m_slope = {(at[4] - at[1]) * share, (at[5] - at[2]) * share};
        value = {at[1], at[2]};
    }
    m_left -= seconds;
    return {value.x + m_slope.x * seconds, value.y + m_slope.y * seconds};
}

namespace {

// How a padlock opens, by times from 0 to 1: points of a time and how much is seen, or of a time and a size. They stay in the original's
// order, as three of them are asked once more than they have points. @ 0x004DC018, at 0x007979BC
constexpr float kOpening[] = {
    0, 1, 0.13414635f, 8, 0.2804878f, 8, 0.34146342f, 1,                                                                          // the outer circle
    0.012195122f, 0.23170732f, 28.125f,                                                                                           // the inner one turns from, to, and how fast
    0.03125f, 0.243902f, 0.75609756f,                                                                                             // the padlock blinks each, from, to
    0.9634146f,                                                                                                                   // the flash
    0.7195122f, 0.7926829f, 0, 0.9146341f, 8.2f,                                                                                  // the lines get shorter from, longer from, -, are gone at, how fast
    0.7195122f, 0, 0.73170733f, 1, 0.74390244f, 1, 0.75609756f, 0, 0.76829267f, 1,                                                // the second set comes
    0.91463417f, 1, 0.9268293f, 0.55f, 0.9390244f, 0.35f, 0.9512195f, 0.1f, 0.9634146f, 0, 0.9756098f, 0, 0.9878049f, 0.65f, 1, 0,   // the first set goes
    0.91463417f, 1, 0.9268293f, 1, 0.9390244f, 0.65f, 0.9512195f, 0.35f, 0.9634146f, 0, 0.9756098f, 0, 0.9878049f, 0.8f, 1, 0,       // the second set
    0.91463417f, 0, 0.9268293f, 0.15f, 0.9390244f, 0.25f, 0.9512195f, 0.35f, 0.9634146f, 0, 0.9756098f, 1, 0.9878049f, 0.25f, 1, 1,  // the image comes
    0.036585364f, 1, 0.088495575f, 0.048780486f, 0.96842104f, 0.088495575f, 0.06097561f, 0.56842107f, 0.088495575f,
    0.07317073f, 0.4631579f, 0.48672566f, 0.085365854f, 0.2263158f, 0.8318584f,                                                   // the first flare
    0.74390244f, 0.19473684f, 0.53097343f, 0.75609756f, 0.094736844f, 0.7938053f, 0.76829267f, 0.06315789f, 0.95f,
    0.7804878f, 0.23684211f, 1, 0.79268295f, 0.3631579f, 1, 0.80487806f, 0.47368422f, 1};                                         // the second
constexpr const float *kOuterCircle = kOpening, *kLinesCome = kOpening + 0x14, *kLinesAGo = kOpening + 0x1E, *kLinesBGo = kOpening + 0x2E,
                      *kImageComes = kOpening + 0x3E, *kFirstFlare = kOpening + 0x4E, *kSecondFlare = kOpening + 0x5D;
constexpr float kCircleFrom = kOpening[8], kCircleUntil = kOpening[9], kCircleSpeed = kOpening[0xA], kBlinkSeconds = kOpening[0xB], kBlinkFrom = kOpening[0xC],
                kBlinkUntil = kOpening[0xD], kFlashFrom = kOpening[0xE], kFlashUntil = 0.97561f, kLinesFrom = kOpening[0xF], kLinesTurn = kOpening[0x10],
                kLinesEnd = kOpening[0x12], kLinesSpeed = kOpening[0x13];
constexpr float kOpeningSpeed = 0.3125f;                                      // so it takes 3.2 seconds
// @ 0x007965E4. The last one is what follows there, which no sheet has: it is asked for only when the number is 3 exactly.
constexpr const char* kCirclePictures[] = {"MainmenuCircle_anim01", "MainmenuCircle_anim02", "MainmenuCircle_anim03", "gui/textures/chozogallery001textureleft.bctex"};

float alpha_of(const CDisplayObject* part) { return part ? part->m_own.m_color.a : 0; }

}  // namespace

void GalleryQuarter::begin_opening() {
    QuarterOpening& now = m_opening;
    now.m_runs = true;
    now.m_time = 0;
    now.m_outer_circle.begin(kOuterCircle);
    set_alpha(m_outer_circle.get(), kOuterCircle[1]);
    now.m_circle_picture = 0;
    now.m_circle_turns = true;
    now.m_first_flare.begin(kFirstFlare);
    enable(m_flare.get(), false);
    set_alpha(m_flare.get(), 1);
    if (CSprite* const flare = m_flare.get()) flare->set_scale({kFirstFlare[1], kFirstFlare[2]});
    now.m_second_flare.begin(kSecondFlare);
    now.m_padlock_blinks = true;
    now.m_blink_left = kBlinkSeconds;
    enable(m_padlock.get(), true);
    now.m_lines_run = true;
    now.m_lines_part = 0;
    enable(m_lines_a.get(), false);
    set_alpha(m_lines_a.get(), 1);
    enable(m_lines_b.get(), false);
    now.m_lines_come.begin(kLinesCome);
    set_alpha(m_lines_b.get(), kLinesCome[1]);
    reset_lines();
    now.m_lines_a_go.begin(kLinesAGo);
    now.m_lines_b_go.begin(kLinesBGo);
    now.m_image_comes.begin(kImageComes);
    enable(m_image.get(), true);
    set_alpha(m_image.get(), 0);
    now.m_has_flashed = false;
    enable(m_flash.get(), false);
}

void GalleryQuarter::step_first_flare(float seconds) {
    CSprite* const flare = m_flare.get();
    if (!flare) return;
    flare->set_enabled(true);
    flare->set_scale(m_opening.m_first_flare.step(flare->m_own.m_scale, seconds, kFirstFlare, 5));
    if (m_opening.m_first_flare.m_runs) return;
    flare->set_enabled(false);
    set_alpha(flare, 1);
}

void GalleryQuarter::step_second_flare(float seconds) {
    CSprite* const flare = m_flare.get();
    if (!flare) return;
    flare->set_enabled(true);
    flare->set_scale(m_opening.m_second_flare.step(flare->m_own.m_scale, seconds, kSecondFlare, 6));
    if (!m_opening.m_second_flare.m_runs) flare->set_enabled(false);
    if (m_opening.m_second_flare.m_point == 4) set_alpha(flare, 0.85f);
    if (m_opening.m_second_flare.m_point == 5) set_alpha(flare, 0.5f);
}

void GalleryQuarter::step_circle(float seconds) {
    CSprite* const circle = m_inner_circle.get();
    if (m_opening.m_time > kCircleUntil) {
        if (circle) circle->set_picture(String("MainmenuCircle_anim00"));
        m_opening.m_circle_turns = false;
        return;
    }
    float& picture = m_opening.m_circle_picture;
    picture += seconds * kCircleSpeed;
    while (picture > 3) picture -= 3;
    if (circle) circle->set_picture(String(kCirclePictures[crt::to_s32(picture)]));
}

void GalleryQuarter::blink_padlock(float seconds) {
    CSprite* const padlock = m_padlock.get();
    while (padlock && seconds > 0) {
        const float left = m_opening.m_blink_left;
        if (seconds < left) {
            m_opening.m_blink_left = left - seconds;
            return;
        }
        padlock->set_enabled(!padlock->m_own.m_enabled);
        if (!padlock->m_own.m_enabled && kBlinkUntil <= m_opening.m_time) {
            m_opening.m_padlock_blinks = false;
            return;
        }
        m_opening.m_blink_left = kBlinkSeconds;
        seconds -= left;
    }
}

void GalleryQuarter::step_lines(float seconds) {
    enable(m_lines_a.get(), true);
    enable(m_lines_b.get(), true);
    const auto change = [this](float by, bool only_short) {
        const auto one = [&](CSprite* line) {
            if (!line || (only_short && !(line->m_own.m_scale.x < 1))) return;
            line->set_scale({line->m_own.m_scale.x + by, line->m_own.m_scale.y});
        };
        for (const auto& line : m_line_a) one(line.get());
        for (const auto& line : m_line_b) one(line.get());
    };
    switch (m_opening.m_lines_part) {
        case 0:
            set_alpha(m_lines_b.get(), m_opening.m_lines_come.step(alpha_of(m_lines_b.get()), seconds, kLinesCome, 5));
            if (m_opening.m_lines_come.m_runs) break;
            set_alpha(m_lines_b.get(), 1);
            m_opening.m_lines_part = 1;
            break;
        case 1:
            if (m_opening.m_time < kLinesTurn) change(-(kLinesSpeed * (seconds * 0.75f)), false);
            else m_opening.m_lines_part = 2;
            break;
        case 2:
            if (m_opening.m_time < kLinesEnd) {
                change(kLinesSpeed * seconds, true);
                break;
            }
            enable(m_lines_a.get(), false);
            enable(m_lines_b.get(), false);
            m_opening.m_lines_part = 0;
            m_opening.m_lines_run = false;
            break;
    }
}

void GalleryQuarter::step_change(float seconds) {
    set_alpha(m_lines_a.get(), m_opening.m_lines_a_go.step(alpha_of(m_lines_a.get()), seconds, kLinesAGo, 8));
    set_alpha(m_lines_b.get(), m_opening.m_lines_b_go.step(alpha_of(m_lines_b.get()), seconds, kLinesBGo, 8));
    set_alpha(m_image.get(), m_opening.m_image_comes.step(alpha_of(m_image.get()), seconds, kImageComes, 8));
    if (!(kFlashFrom <= m_opening.m_time)) return;
    if (!m_opening.m_has_flashed) {
        enable(m_flash.get(), true);
        m_opening.m_has_flashed = true;
    } else if (m_opening.m_time > kFlashUntil) {
        enable(m_flash.get(), false);
    }
}

bool GalleryQuarter::step_opening(float seconds) {
    if (!m_opening.m_runs) {
        begin_opening();
        return false;
    }
    const float before = m_opening.m_time;
    seconds *= kOpeningSpeed;
    const float now = m_opening.m_time = before + seconds;
    // What begins on the way gets only what is over it.
    const auto since = [&](float begins) { return begins <= before ? seconds : now - begins; };
    if (m_opening.m_outer_circle.m_runs)
        set_alpha(m_outer_circle.get(), m_opening.m_outer_circle.step(alpha_of(m_outer_circle.get()), seconds, kOuterCircle, 4));
    if (m_opening.m_first_flare.m_runs && kFirstFlare[0] <= now) {
        if (kFirstFlare[0] > before) play_menu_sound("gui/hud_unlockchozo.wav");      // of 0x00755A60
        step_first_flare(since(kFirstFlare[0]));
    }
    if (m_opening.m_circle_turns && kCircleFrom <= now) step_circle(since(kCircleFrom));
    if (m_opening.m_second_flare.m_runs && kSecondFlare[0] <= now) {
        if (kSecondFlare[0] > before) play_menu_sound("gui/hud_unlockchozoend.wav");   // of 0x00755A68
        step_second_flare(since(kSecondFlare[0]));
    }
    if (m_opening.m_padlock_blinks && kBlinkFrom <= now) blink_padlock(seconds);
    if (m_opening.m_lines_run && kLinesFrom <= now) step_lines(since(kLinesFrom));
    if (kLinesAGo[0] <= now) step_change(seconds);
    if (now > 1) m_opening.m_runs = false;
    return now > 1;
}

}  // namespace msr::game
