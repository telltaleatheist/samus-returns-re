// A model that something of the game has standing in a pass: made from its file's name, and held until it is taken out again.
// docs/scene.md, "What a layer holds".
#pragma once
#include "game/graphics/attachment.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/scene_layers.h"

namespace msr::game {

struct HeldModel {
    static constexpr uint32_t k3dsSize = 0x1B4;   // @ 0x00154C14

    HeldModel() = default;
    ~HeldModel();                                 // in 0x0013D1D8
    HeldModel(const HeldModel&) = delete;
    HeldModel& operator=(const HeldModel&) = delete;

    void set_on(bool on) { if (m_object.m_on != on) if (m_object.set_on(on); on) m_attachment.carry(); }   // @ 0x00173314
    void set_shown(bool shown) { if (m_object.m_shown != shown) if (m_object.set_shown(shown); shown) m_attachment.carry(); }   // @ 0x0017334C
    void set_place(const Vector3& place) { if (!m_attachment.m_carrier) m_object.set_place(place), m_attachment.carry(); }      // @ 0x001733B0
    void set_angles(const Vector3& angles) { if (!m_attachment.m_carrier) m_object.set_angles(angles), m_attachment.carry(); }  // @ 0x00173384, in radians
    void set_scale(const Vector3& scale) { m_object.set_scale(scale), m_attachment.carry(); }      // @ 0x0057D368
    void step_at_once(float seconds, bool hidden_too) { m_object.step_at_once(seconds, hidden_too), m_attachment.carry(); }   // @ 0x001D42CC
    void show_part(const StringId& name, bool shown);                        // @ 0x00553F20, nothing without a part of that name

    void change_model(resource::Resource* file) { m_file = file, m_object.show_file(file); }   // @ 0x0057D294, whose uses are the caller's to count

    resource::Resource* m_file = nullptr;         // +0x00
    uint32_t m_marks = 0x1009F001;                // +0x04
    // +0x08 not kept, 8 bytes: what kind it is once more, and itself
    ModelInPass m_object;                         // +0x10
    // +0xF0 not kept, 4 bytes: m_object's item once more
    Attachment m_attachment{*this};                     // +0xF4, what hangs on it
};

// The model by its file's name. A texture that it has nowhere else is also looked for behind `folder`. Null when there is no such
// model; FIX (A): the original goes on with null. @ 0x0057CEA8
HeldModel* make_held_model(const StringId& model, const StringId& folder);
// Of a file that is there, which gets one use more. @ 0x0057CD74
HeldModel* hold_model(resource::Resource* file);

}  // namespace msr::game
