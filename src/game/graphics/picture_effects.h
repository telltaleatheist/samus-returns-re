// What the original does to the finished picture of the world, before menus and texts are drawn over it. docs/graphics.md,
// "The finished picture".
#pragma once
#include "game/math/vector3.h"

namespace msr::game {

struct Drawer;
struct ScreenPicture;
struct Shader;

// Which effect the finished picture gets, by the original's numbers.
enum class PictureEffect : int { kNone, kBloom, kPhaseDrift };

// The numbers that a world's drawer is told by name. @ 0x00590788
enum class EffectNumber { kOn, kWhich, kBloomColor, kColorFactor };   // PP_ENABLED, PP_TYPE, PP_BLOOM_COLOR_FACTOR, PP_COLOR_CORR_FACTOR

// The program and the shape of the effects, as long as there is a drawer. Without the player's shader files there are none.
class PictureEffects {
 public:
    void start();
    void end();

    // Bright things glow: a small copy of the picture is added to it. False: it stays as it is. @ 0x0058FEF8
    bool draw_bloom(Drawer& drawer, const Vector3& color, const Vector3& factor);
    // While time is slowed: all is violet and darker toward the edges, with a second, larger picture in it, by a mask that turns. @ 0x00590140
    bool draw_phase_drift(Drawer& drawer);

    // How the last one stood when it ended, and the next goes on.
    struct Drift {
        float turned = 0;             // @ 0x00765FA0, the mask, in radians
        float share = 0.7f;           // @ 0x00765FB0, how much is left of the picture's own color; the rest is violet
        float share_speed = 0.05f;    // @ 0x00765FB4, a second
    } m_drift;

 private:
    Shader* mixer_ = nullptr;         // pp_mixer
    Shader* masked_ = nullptr;        // pp_maskedmixer
    ScreenPicture* shape_ = nullptr;  // what is drawn: one of the drawer's in the original
};
extern PictureEffects g_picture_effects;
extern bool g_bloom_wanted;           // ours, a setting of the player's

void tell_world_effect(EffectNumber which, const float (&value)[4]);   // @ 0x0013D944, for the world's pass
void choose_picture_effect(PictureEffect which);                       // @ 0x0012B8B4

}  // namespace msr::game
