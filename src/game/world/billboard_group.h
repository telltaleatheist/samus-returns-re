// One group of a swarm's pictures. docs/swarms.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/picture_pool.h"

namespace msr::game {

class CCharClassBillboardComponent;

// Some of the pictures, that stay together and go along one movement. vtable 0x006D4E84
struct BillboardGroup : PictureCarrier {
    static constexpr uint32_t k3dsSize = 0x84;

    void reset();                                    // and its pictures. @ 0x0038224C
    void set_place(const Vector3& to);               // in the world. @ 0x00382480
    void step(float delta);                          // @ 0x003824D4
    void go_along(const PictureMovement* movement);  // from one of its frames on, by chance, and again after any other
    // A strip and a movement for each picture, out of these: the first by chance, and then the next one each time. @ 0x00381CB8
    void begin(const std::vector<StringId>& strips, const std::vector<StringId>& movements, const CCharClassBillboardComponent& its);

    // +0x08 not kept, 8 bytes: its part, and the settings
    int32_t m_index = -1;                            // +0x10
    std::vector<PooledPicture*> m_pictures;          // +0x2C
    MovementPlayer m_moves;                          // +0x44
};

}  // namespace msr::game
