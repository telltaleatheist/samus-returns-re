// The Scan Pulse: a wave that goes out from Samus, shows her the blocks that are hidden, and uncovers the map about her. docs/abilities.md.
#pragma once
#include <vector>

#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/ability.h"

namespace msr::game {

struct Block;
struct PictureGroup;
struct PooledPicture;

// Vtable 0x006D57F4, class record 0x0077B198.
class CAbilityScanningPulse : public CAbility {
 public:
    static constexpr uint32_t k3dsSize = 0x260;
    static constexpr size_t kMostBlocks = 40;

    explicit CAbilityScanningPulse(const AbilityKind& kind);          // @ 0x0038F9E4
    ~CAbilityScanningPulse() override;                                // @ 0x0038FB54, 0x0038DE54

    void begin(CAbilityComponent& part) override;                     // with its pictures. @ 0x0038F61C
    void step(float delta) override;                                  // @ 0x0038EE3C
    void begins_to_play() override;                                   // @ 0x0038DDE0
    void stops_playing(CEntity* next) override;                       // @ 0x0038E0DC
    void left() override;                                             // @ 0x0038E5A4
    void renew() override { turn_off(false); }                        // @ 0x0038E14C
    bool take_arguments(FunctionCall& given) override;                // how long the wave lasts, and its two effects. @ 0x0038F824
    void turn_off(bool shows) override;                               // @ 0x0038D7AC
    bool can_be_turned_off() const override { return state() == kCharging; }   // @ 0x005B9540
    Color color() const override;                                     // @ 0x005B94F4
    bool has_enough_aeion() const override;                           // it costs all at once: the Reserve Tank doesn't count. @ 0x005B9574
    void blocks_have_turned(BlockGroup& group, bool on) override;     // while they are shown. @ 0x001AACA0
    static void keep_empty_place(std::vector<const Block*>& blocks);   // one more place when none is free, so that the loop goes on when all blocks are broken. In 0x001C8984
    void hide(bool at_once);                                          // the blocks and the wave. @ 0x0038DF40

    HeldEffect* m_charge = nullptr;                  // +0x13C, about her while it charges
    float m_charge_size = 1;                         // +0x140, that it grows to; a vector there
    bool m_spins = false;                            // +0x14C, she did when the effect was put on her
    HeldEffect* m_place_effect = nullptr;            // +0x150, where the wave began
    HeldEffect* m_her_effect = nullptr;              // +0x154, on her
    // +0x158 not kept, 4 bytes: the name of the first
    Vector3 m_from{0, 0, 0};                         // +0x15C, where the wave began
    // +0x168 not kept, 4 bytes: the last argument, which nothing found uses
    float m_lasts = 1.3f;                            // +0x16C, seconds
    float m_left = 0;                                // +0x170, of those
    int32_t m_pictures = -1;                         // +0x174, their group's number
    float m_shows_for = 0;                           // +0x178, seconds in which the blocks are still shown
    std::vector<const Block*> m_blocks;              // +0x17C, a picture each; null: that one is free
    // +0x220 not kept, 4 bytes: that it was full
    sound::SoundId m_sound = 0;                      // +0x224, while blocks are shown
    Vector2 m_her_place{0, 0};                       // +0x22C, as it began: the blocks are near that
    StringId m_blocks_of;                            // +0x234, the group of blocks that is on, and of actors: with another, what is shown is looked for again. Texts there
    StringId m_actors_of;                            // +0x248
    float m_screams_in = -1.0f;                      // +0x25C, seconds until a Metroid nearby answers; below 0: none does

 protected:
    void begin_unavailable() override { turn_off(true), tell(); }     // @ 0x005943D0
    void begin_charging() override;                                   // @ 0x0038DCFC
    void step_charging(float delta) override;                         // @ 0x0038DBD8
    void end_charging() override;                                     // @ 0x0038DA80
    void begin_active() override;                                     // @ 0x0038D850

 private:
    void lay_on(HeldEffect* effect, CEntity* whom);                   // it goes along with them. @ 0x0038ECC4
    void step_wave(float delta);
    void step_blocks(float delta);
    void step_scream(float delta);
    void show_blocks();                                               // @ 0x0038E15C
    void find_blocks();                                               // @ 0x005B959C
    bool is_near(const Block& block) const;                           // @ 0x001D8564
    void show(PooledPicture& picture, const Block& block);
    void drop_blocks();
    void end_loop();                                                 // the sound of what is shown
    PictureGroup* pictures() const;
};

}  // namespace msr::game
