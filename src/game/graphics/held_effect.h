// An effect that something of the game has standing in a pass: made from its file's name, and held until it is taken out again. docs/effects.md, "In the scene".
#pragma once
#include <memory>
#include <utility>

#include "game/base/string_id.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/held_model.h"

namespace msr::game {

enum class EffectKind : uint8_t { kParticles = 0, kModel = 3, kCover = 4 };   // what an effect is made of, by an actor file's numbers

struct HeldEffect {                                    // @ 0x001D42E8
    static constexpr uint32_t k3dsSize = 0x1D8;

    static constexpr uint32_t kOfParticles = 0x0609F001, kModel = 0x0509F001, kCover = 0x0409F001;

    HeldEffect() : HeldEffect(std::make_unique<EffectInPass>(), kOfParticles) {}
    HeldEffect(std::unique_ptr<EffectObject> object, uint32_t marks) : m_marks(marks), m_owned(std::move(object)), m_object(*m_owned) {}   // a model's @ 0x0057D564, a material's @ 0x00194F68
    ~HeldEffect();                                     // out of its pass
    HeldEffect(const HeldEffect&) = delete;
    HeldEffect& operator=(const HeldEffect&) = delete;

    // Nothing while it hangs on something. @ 0x0057D78C, 0x0057D774
    void set_place(const Vector3& place) { if (!m_attachment.m_carrier) m_object.set_place(place); }
    void set_angles(const Vector3& angles) { if (!m_attachment.m_carrier) m_object.set_angles(angles); }
    void set_on(bool on) { if (m_object.m_on != on) if (m_object.set_on(on); on) m_attachment.carry(); }            // @ 0x0057D7B4, 0x001B6054
    void set_shown(bool shown) { if (m_object.m_shown != shown) if (m_object.set_shown(shown); shown) m_attachment.carry(); }   // @ 0x0057D7EC
    // It goes along with the model or one of its joints, `own` from there; without that joint with the model. Nothing while it does so already.
    void hang_on(HeldModel& model, const Matrix& own) { if (m_attachment.is_free()) m_attachment.hang_on(model.m_attachment, -1, own); }   // @ 0x0057D6E8
    void hang_on(HeldModel& model, const StringId& joint, const Matrix& own) {                                    // @ 0x0057D71C
        if (m_attachment.is_free()) m_attachment.hang_on(model.m_attachment, model.m_object.m_item->joint_number(joint), own);
    }

    // +0x00 not kept, 4 bytes: its class
    resource::Resource* m_file = nullptr;              // +0x04
    uint32_t m_marks;                                  // +0x08
    // +0x0C not kept, 8 bytes: what kind it is once more, and itself
    std::unique_ptr<EffectObject> m_owned;             // +0x14, there itself
    EffectObject& m_object;                            // the same
    Attachment m_attachment{*this};                          // +0x118, what it hangs on
};

// Null when there is no such file. A pass below 0 is none. Its first step begins it. In 0x001C3164, which also keeps a table of all effects, for their numbers.
HeldEffect* hold_effect(const StringId& name, int32_t pass, EffectKind kind = EffectKind::kParticles);

}  // namespace msr::game
