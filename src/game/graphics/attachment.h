// What hangs on a model of the scene, as a whole or on one of its joints, and goes along with it. docs/effects.md, "What hangs on a model".
#pragma once
#include <cstdint>

#include "game/graphics/object_place.h"

namespace msr::game {

struct HeldEffect;
struct HeldModel;

// One end of it: a held model has one, for all that hangs on it, and a held effect one, for what it hangs on.
struct Attachment {                                       // @ 0x001B6314
    static constexpr uint32_t k3dsSize = 0xC0;

    explicit Attachment(HeldModel& model) : m_model(&model) {}
    explicit Attachment(HeldEffect& effect) : m_effect(&effect) {}
    ~Attachment();                                        // @ 0x00173560, what hangs on it stays where it is
    Attachment(const Attachment&) = delete;
    Attachment& operator=(const Attachment&) = delete;

    // On the joint of that number, -1: on the whole, and `own` from there. It lets go of what it hung on before. @ 0x0057DAA4
    void hang_on(Attachment& carrier, int32_t joint, const Matrix& own);
    void let_go();                                     // it goes along once more, then no longer. @ 0x001956E4
    void carry();                                      // all that hangs on it, or itself with what it hangs on. @ 0x001734CC
    void set_carries(bool carries);                    // on: at once too. @ 0x0057DA28
    bool is_free() const { return !m_carrier && !m_first; }

    Attachment* m_carrier = nullptr;                      // +0x00
    Attachment* m_first = nullptr;                        // +0x04, that hangs on it, the last that came
    Attachment* m_previous = nullptr;                     // +0x08, beside it on the same
    Attachment* m_next = nullptr;                         // +0x0C
    // +0x10 not kept, 4 bytes: whose it is: a light's (0), a model's (1), an effect's (2) or a model's as an effect (3). Here the one of these two that isn't null
    HeldModel* m_model = nullptr;                      // +0x14
    HeldEffect* m_effect = nullptr;                    // +0x14
    ObjectPlace m_place;                               // +0x18, where it is by what it hangs on
    Matrix m_own = scale_matrix(1, 1, 1);              // +0x74, from there
    int32_t m_joint = -1;                              // +0xB4
    int32_t m_on_whole = 0;                            // +0xB8, how many hang on it as a whole
    bool m_is_apart = false;                           // +0xBC, m_own counts
    bool m_carries = true;                             // +0xBD, off while it is moved in several steps

 private:
    void carry_on();                                   // @ 0x00173444
    bool follow();                                     // false: it doesn't, as it is off or hidden. @ 0x00194FC4
    void find_place(const ObjectPlace& whole);         // @ 0x001B608C
};

}  // namespace msr::game
