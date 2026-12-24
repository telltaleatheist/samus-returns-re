// The numbers of the enemies' heat shield.
#pragma once
#include "game/tunables/tunable.h"

namespace msr::game {

// The constructor (0x0064EA2C) leaves both numbers to the defaults.
// vtable 0x006E459C
class CTunableEnemyShield : public CTunable {
 public:
    static CClass s_class;                  // @ 0x00790E44
    static CTunableEnemyShield s_tunable;   // @ 0x00790DF0
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableEnemyShield>& d);
    const CClass* get_class() const override { return &s_class; }

    String heat_curve;                // +0x38
    float heat_recovered_per_second;  // +0x4C
    float max_color;                  // +0x50, of red, green or blue
};

}  // namespace msr::game
