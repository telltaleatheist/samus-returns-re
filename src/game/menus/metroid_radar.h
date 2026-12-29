// The sign for a Metroid nearby, beside the number of those that are left: it pulses and beeps as Samus comes near to where one of the level is, and is red once she
// has met it. docs/radar.md.
#pragma once
#include <cstdint>

#include "game/base/handle.h"
#include "game/menus/menu_parts.h"

namespace msr::game {

class CDisplayObjectContainer;
class CEntity;
class CSpawnGroupComponent;
class Scenario;
struct Color;

// The original's CMetroidRadar, a widget that draws nothing itself. vtable 0x006E4FEC
class MetroidRadar {
 public:
    enum Finds : int32_t { kNone, kNear, kMet };

    void find(const CDisplayObjectContainer* info);                  // its four pictures, and as without any. @ 0x004A3794, 0x004A382C, 0x004A374C, 0x004A37E0
    void reset();                                                    // @ 0x004A35D4
    // How near the nearest Metroid is; else than `again` only once in a step. @ 0x001F4978
    void look(bool again);
    void step(float seconds, bool a_window_is_open);                 // the pictures, and the beep unless that is so. @ 0x004A4138
    void metroid_dies(const CEntity& creature);                      // @ 0x004A3878
    // By scripts: it is so, whatever is near, for as long as she is that near, from 0 to 1; below 0: 1. `at_fight`: only from when a Metroid's fight is at hand. @ 0x00243CF8
    void force(int32_t finds, float nearness, bool is_heard, bool at_fight);
    void let_go();                                                   // @ 0x00240D48
    // One that is near her square answers the Scan Pulse in so many seconds; below 0: none does. Draws a random number. @ 0x004A48E0
    float seconds_to_scream() const;

    int32_t shows() const { return m_shows; }                        // of Finds
    float nearness() const { return m_nearness; }                    // from 0 to 1

    bool m_is_silent = false;                        // +0x160, by scripts (0x0023DA24)

 protected:
    void show(const Color& colored, const Color& white, float base, const Color& flare);
    void show_near();
    void beep(const char* file, const char* limited_as, float volume, float pitch) const;
    bool looks_only_ahead(Scenario& level);    // true: what is forced waits for its fight
    void met();                                      // its Metroid is known to the map from now on. @ 0x004A3B90
    void leave();                                    // and is no longer looked at. @ 0x004A3A9C

    PartRef<CSprite> m_white;                        // +0x134
    PartRef<CSprite> m_colored;                      // +0x138
    PartRef<CSprite> m_base;                         // +0x13C
    PartRef<CSprite> m_flare;                        // +0x140
    bool m_grows = true;                             // +0x144, the red light
    int32_t m_shows = kNone;                         // +0x148, of Finds
    int32_t m_finds = kNone;                         // +0x14C, which m_shows goes to step by step
    bool m_waits_for_fight = false;                  // +0x150
    Handle<CSpawnGroupComponent> m_group;            // +0x154, of the one that she met
    float m_nearness = 0;                            // +0x158, 1: she is there
    float m_light = -1.0f;                           // +0x15C, of this pulse; below 0: the next one begins
    // +0x164 not kept, 8 bytes: nothing found reads them
    int32_t m_forced = -1;                           // +0x16C, of Finds; below 0: nothing is
    float m_forced_nearness = -1.0f;                 // +0x170
    bool m_forced_is_heard = false;                  // +0x174
    // +0x178 not kept, 4 bytes: a handle of the camera
    // +0x17C not kept, 12 bytes: how far it reaches, 1 through that, and a time that nothing found reads. Of CTunableMetroidRadar
    uint32_t m_looked_in = 0;                        // +0x188, the game's step
};

MetroidRadar* metroid_radar();                       // of the menu of play, or null without one. @ 0x001E2FB8, 0x001E2FD0
void look_for_metroids(bool again);                  // look() of that

}  // namespace msr::game
