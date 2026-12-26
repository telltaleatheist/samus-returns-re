// What the menus and others ask of the scene's passes: a pass's layer made and thrown away, and what is put in it. Passes go
// by number (scene.h, PassNumber); one past the last is nothing. docs/scene.md, "What a layer holds".
#pragma once
#include <cstdint>

#include "game/graphics/scene_objects.h"

namespace msr::game {

void empty_pass(int32_t pass);                       // @ 0x00175A28, without its layer it shows nothing
void fill_pass(int32_t pass);                        // @ 0x00175B10, a new layer, with only what the pass itself has

void leave_out_things(int32_t pass, bool out);       // all that it has now, but for its camera, isn't drawn, or is again. @ 0x001B73E0

// What the game holds a thing of the scene by has marks: the lowest bit, that it goes in a pass, and in bits 12 to 15 which one.
constexpr uint32_t kNoPass = 0xF000;
bool put_in_pass(uint32_t& marks, PassObject& object, int32_t pass);   // @ 0x0019B1B4, false when it is there already. It stays through new layers
void take_from_pass(uint32_t& marks, PassObject& object);              // inline at 0x0019B150, 0x00156A34

inline int32_t pass_of(uint32_t marks) { return int32_t(marks >> 12 & 0xF); }
bool has_pass(int32_t pass);

// Takes it out and deletes it, not when there is no such pass. 0x0019B120. FIX (A): at once, where the original puts it on a
// list for the next frame (0x00172EEC). Held is any that has m_marks and m_object.
template <class Held>
void delete_held(Held* held, int32_t pass) {
    if (!held || !has_pass(pass)) return;
    take_from_pass(held->m_marks, held->m_object);
    delete held;
}

// What a camera is held by.
struct CameraObject {
    static constexpr uint32_t k3dsSize = 0xF0;       // @ 0x00154CDC

    // +0x00 not kept, 4 bytes: the file it is from, which a camera has none of
    uint32_t m_marks = 0x0309F001;                   // +0x04
    // +0x08 not kept, 8 bytes: what kind it is once more, and itself
    SceneCamera m_object;                            // +0x10
};

void show_through(CameraObject* camera, int32_t pass);         // @ 0x0015548C, null: the pass shows nothing
bool sees_through(const CameraObject* camera, int32_t pass);   // @ 0x00158FFC, whether the pass is seen by it
void delete_object(CameraObject* camera, int32_t pass);        // 0x0019B120

}  // namespace msr::game
