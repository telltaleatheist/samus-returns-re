// On whose side an entity is. docs/entities.md.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/world/component.h"

namespace msr::game {

enum class Side : uint8_t { kNone = 0, kPlayers = 1, kNeutral = 2, kEnemies = 4 };

// vtable 0x006D03E0
class CFactionComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0079AA48
    static void declare(Declare<CFactionComponent>&) {}              // @ 0x0030F5B0
    const CClass* get_class() const override { return &s_class; }

    CFactionComponent() = default;                                   // @ 0x0030F95C
    // The side's name. Only the first one counts, and a name of none does nothing. @ 0x0030F854, with 0x0030F468
    void set_params(MemoryStream& given) override;

    // Left out: the lists of who is on each side (0x0030F5EC, 0x0030F2E4), which nothing ported asks for.

    String m_name;                                   // +0x30
    Side m_side = Side::kNone;                       // +0x44
};

// Of one without that part, none.
Side side_of(const CEntity& entity);

}  // namespace msr::game
