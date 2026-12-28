// An effect that is a model, such as the flame behind a missile: it stands in a pass, fades and is switched like one of particles. docs/effects.md, "In the scene".
#pragma once
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/model_in_pass.h"

namespace msr::game {

// Vtable 0x006E8508.
class ModelEffectInPass : public EffectObject {
 public:
    static constexpr uint32_t k3dsSize = 0x100;

    ModelEffectInPass() : m_item(new DrawnModel) {}    // @ 0x00580354
    ~ModelEffectInPass() override { delete m_item; }   // @ 0x00580644, 0x005805E8
    ModelEffectInPass(const ModelEffectInPass&) = delete;
    ModelEffectInPass& operator=(const ModelEffectInPass&) = delete;
    void stop() override { m_item->stop(); }           // @ 0x0057FD28
    void step(float seconds) override;                 // @ 0x0057FF10
    void set_angles(const Vector3& angles) override;   // @ 0x0057FD30
    void set_scale(const Vector3& scale) override;     // @ 0x005801CC
    void set_on(bool on) override;                     // @ 0x0057F988
    void make_ready(bool now) override { m_item->m_shown = now || !m_can_be_unseen; }   // @ 0x0057FA3C
    DrawnItem* item() override { return m_item; }      // @ 0x005E0674
    bool is_model() const override { return true; }
    void show_file(resource::Resource* file) override;   // @ 0x0057FA68
    void set_mix_color(uint32_t which, const float (&color)[4]) override;   // @ 0x00585F5C
    void set_alpha(float alpha) override;              // @ 0x0057FBDC

    void stand_as_item();                              // the rest of show_file()

    DrawnModel* m_item;                                // +0xD8
    // +0xDC not kept, 4 bytes: the seconds until its end, which its file names LifeTime, and with +0xFD whether there are any; none of the game's names it
};

}  // namespace msr::game
