// A sound that stands in a level: water that falls, a machine that hums. docs/placed-sounds.md
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006DAA5C.
class CPositionalSoundComponent : public CComponent {                // @ 0x003DFAE4, 0x003E06E8
 public:
    static constexpr uint32_t k3dsSize = 0xC8;
    static CClass s_class;   // @ 0x0079AE1C
    static void declare(Declare<CPositionalSoundComponent>& d);      // @ 0x003DFD60
    const CClass* get_class() const override { return &s_class; }

    ~CPositionalSoundComponent() override;                           // @ 0x003E07B8

    int32_t call(FunctionCall& given) override;                      // @ 0x003E0558
    void entered(ScenarioEntities& scenario) override;                // @ 0x003DFF5C
    void left(ScenarioEntities& scenario) override;                   // @ 0x003E0068
    void step(float delta) override;                                 // @ 0x003E00F8
    void turned_off() override;                                      // @ 0x003DFA54

    uint32_t play_once();                            // one of its files, as if its turn had come; its handle. In 0x0039EAB8

    static constexpr int kSounds = 4;
    String m_sound1;                                 // +0x30, files; which of them is heard is drawn
    String m_sound2;                                 // +0x44
    String m_sound3;                                 // +0x58
    String m_sound4;                                 // +0x6C
    float m_near = 2500;                             // +0x80, whole up to there
    float m_far = 5000;                              // +0x84, and gone from there. Below m_near: the same everywhere
    float m_every = 0;                               // +0x88, seconds from one to the next, of one that doesn't repeat; 0: never
    float m_volume = 1;                              // +0x8C
    float m_pitch = 1;                               // +0x90
    float m_waited = 0;                              // +0x94, seconds
    uint32_t m_loop = 0;                             // +0x98, the handle of the one that repeats
    uint32_t m_once = 0;                             // +0xA0, that of the last that doesn't
    bool m_repeats = true;                           // +0xA8
    // +0xA9 not kept, 7 bytes: 0; the name of a bone, +0xAC, that it follows. A level's file gives none
    float m_fade_in = 0;                             // +0xB0, seconds; nothing ported sets it
    // +0xB4 not kept, 4 bytes: 0
    float m_across = 0;                              // +0xB8, how much of m_far it is heard sideways
    float m_up = 0;                                  // +0xBC, and up and down
    // +0xC0 not kept, 4 bytes: whose bone that is

 private:
    String& sound(int which);
    bool reaches(const Vector3& ear) const;          // @ 0x005C1468
    const char* draw_sound();                        // "" without any. @ 0x003DFB24
    uint32_t begin(const char* name, bool repeats, bool everywhere) const;   // 0 without a name. @ 0x003DFCB0, 0x0016C948
    void end_loop();                                 // @ 0x003DFC38
};

}  // namespace msr::game
