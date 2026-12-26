// An effect that a pass shows: the thing that stands in the pass, and the item that the drawer takes. docs/effects.md, "In the scene".
#pragma once
#include <cfloat>
#include <cstdint>

#include "game/graphics/scene_objects.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

struct ParticleSystem;

struct EffectItem : DrawnItem {                        // @ 0x001F86D0
    static constexpr uint32_t k3dsSize = 0xAC;
    static constexpr uint16_t kPart = 0x400;

    EffectItem() : DrawnItem{kEffectItem, kPart, reinterpret_cast<ItemHolder*>(this)} {}
    ~EffectItem() { stop(); }
    EffectItem(const EffectItem&) = delete;
    EffectItem& operator=(const EffectItem&) = delete;

    ParticleSystem* effect() const { return static_cast<ParticleSystem*>(m_drawn); }   // null: none
    void show(resource::Resource* file);               // a new effect of the file, and the sphere around where its particles are born. @ 0x00588E90
    void stop();                                       // in 0x005892A4
    void move_to(const Vector3& place);                // one with AutoOrient turns to where it goes. @ 0x001F84B0
    void turn_to(const Vector3& angles);               // @ 0x00209B30
    void take(const ObjectPlace& place) { m_place = place, m_changed = true; }   // @ 0x005891FC
    void tell();                                       // the effect, if that is new. @ 0x00589260

    Bounds m_bounds;                                   // +0x08
    bool m_shown = false;                              // +0x40
    void* m_drawn = nullptr;                           // +0x44, a ParticleSystem
    bool m_turns_ahead = false;                        // +0x48, the file's AutoOrient
    bool m_can_turn = true;                            // +0x49, off by the file's BlockRotate
    bool m_changed = true;                             // +0x4A
    ObjectPlace m_place;                               // +0x4C
    bool m_stays = false;                              // +0xA8, it isn't told where it is, and its corners stay as they are
};

// Vtable 0x006E86C4.
class EffectInPass : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0x104;

    EffectInPass();                                    // @ 0x001E8B30
    ~EffectInPass() override { delete m_item; }
    EffectInPass(const EffectInPass&) = delete;
    EffectInPass& operator=(const EffectInPass&) = delete;
    void stop() override { m_item->stop(); }           // @ 0x005892A4
    // The effect goes on by the scene's speed. Only here it learns whether it is in view. @ 0x00581774
    void step(float seconds) override;
    void set_place(const Vector3& place);              // +0x18 @ 0x005816C4
    void set_angles(const Vector3& angles);            // +0x1C @ 0x00581594
    void set_scale(const Vector3& scale);              // +0x20 @ 0x00581A78
    void set_on(bool on) override;                     // @ 0x001D440C
    void set_shown(bool shown);                        // +0x2C @ 0x0058120C
    void make_ready(bool now) override;                // @ 0x0058124C
    void set_can_be_unseen(bool can);                  // +0x34 @ 0x005814E8
    void set_sphere(const Bounds& given);              // +0x40 @ 0x005811E4
    DrawnItem* item() override { return m_item; }      // @ 0x005E069C
    void show_file(resource::Resource* file);          // +0x48 @ 0x00581354
    void restart();                                    // 0x00581560
    void end_after_last() { if (m_on) m_off_at_end = true; }   // @ 0x001B7394
    void fade_to(float alpha, float seconds, float from, bool turns_on, bool then_off);   // `from` below 0: from where it is. @ 0x00581514
    void take_place(const ObjectPlace& place);         // +0x4C @ 0x001B7138
    bool is_alive() const;                             // +0x50 @ 0x005E06AC

    float m_least_speed = -1.0f;                       // +0xB8, above 0: it goes by this instead of the scene's speed, from a half to 1
    // +0xD4 not kept, 1 byte: what is_alive() said last
    EffectItem* m_item;                                // +0xD8
    float m_left = FLT_MAX;                            // +0xDC, seconds
    float m_alpha = 1.0f;                              // +0xE0, while it fades and after
    float m_fade_seconds = 0.0f;                       // +0xE4
    float m_fade_left = 0.0f;                          // +0xE8
    float m_fade_from = 0.0f;                          // +0xEC
    float m_fade_to = 0.0f;                            // +0xF0
    float m_until_turned = 0.0f;                       // +0xF4, seconds, above 0: then it is switched on or off
    // +0xF8 not kept, 1 byte: nothing ported uses it
    bool m_off_after_fade = false;                     // +0xF9
    bool m_turned_on = false;                          // +0xFA, or off
    bool m_with_scene = true;                          // +0xFB, its time goes by the scene's speed
    // +0xFC not kept, 1 byte: nothing ported uses it
    bool m_first = true;                               // +0xFD, the next step is taken in any case
    bool m_off_at_end = false;                         // +0xFE
    // +0xFF not kept, 1 byte: that it has gone out of view
    // +0x100 not kept, 4 bytes: nothing ported uses it

 private:
    void fade(float seconds);
};

}  // namespace msr::game
