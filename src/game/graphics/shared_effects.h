// The effects that anyone fires once: some are made ahead, a few of each, and are taken in turns; any other is made when it is fired. docs/effects.md, "Fired once".
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/electric_ground.h"
#include "game/math/vector3.h"

namespace msr::game {

struct HeldEffect;
enum class EffectKind : uint8_t;

// Those of one file. Vtable 0x006E076C.
struct EffectPool {                                    // @ 0x0019BACC
    static constexpr uint32_t k3dsSize = 0x24;
    static constexpr uint32_t kMost = 32;

    EffectPool() = default;
    ~EffectPool();                                     // @ 0x00593AE8
    EffectPool(const EffectPool&) = delete;
    EffectPool& operator=(const EffectPool&) = delete;

    HeldEffect* take();                                // the first that is free, from its beginning; null: none is. @ 0x001D7510
    bool give_back(HeldEffect* effect);                // false: it isn't one of these. @ 0x0019BA50
    bool is_whole() const;                             // none is taken. 0x0019E854

    int32_t m_uses = 0;                                // +0x04, how often it was asked for
    std::vector<HeldEffect*> m_effects;                // +0x08, null: the file isn't there
    uint32_t m_taken = ~0u;                            // +0x20, a bit each; those past the last are set
};

// Who takes an effect along by itself, step by step, until the effect is given back.
struct EffectFollower {
    explicit EffectFollower(HeldEffect& effect) : m_effect(&effect) {}
    virtual ~EffectFollower() = default;
    EffectFollower(const EffectFollower&) = delete;
    EffectFollower& operator=(const EffectFollower&) = delete;
    // +0x00 not kept, 4 bytes: its class
    HeldEffect* m_effect;                              // +0x04
    // +0x08 not kept, 8 bytes: whose it is while it isn't moved, always 0, and nothing ported uses the other
};

class SharedEffects {                                  // @ 0x001A3BEC
 public:
    SharedEffects() = default;
    ~SharedEffects();                                  // 0x001149F0, 0x0012F144
    SharedEffects(const SharedEffects&) = delete;
    SharedEffects& operator=(const SharedEffects&) = delete;

    void make_ahead(const StringId& name, uint32_t count, bool more);   // so many of them in all, or so many more than there are. @ 0x0017C6B0
    void drop(const StringId& name);                   // one use less; without any, they go once all are back. @ 0x0024A15C
    // Null when there is no such file, and where nothing is drawn. By `speed` it goes instead of by the scene's, unless that is 1. @ 0x001A058C
    HeldEffect* fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale);
    // The two halves of it, for who places one otherwise. Taken it isn't given back by itself, and may still be where it was before; null as with `fire`.
    // Not `made_ahead`: one of its own, whatever was made ahead. Those that aren't of particles 0x002657FC makes itself.
    HeldEffect* take(const StringId& name, bool made_ahead = true, EffectKind kind = EffectKind{});   // @ 0x006A3ED0
    HeldEffect* make_cover(const StringId& name, bool in_pass);   // a material to lay on models, on; its textures are looked for among those of models too. In 0x001A3BEC and 0x0026A5E8
    HeldEffect* hurt_cover();                          // the one that all share who flash as they are hurt; null as with `take`
    HeldEffect* struck_cover();                        // the same, of those whose files don't ask for the plain flash
    HeldEffect* loss_cover(bool from_right);           // the same, as Samus loses Aeion to a wave from that side
    void begin(HeldEffect* effect);                    // it is on, and given back once it is over
    void let_fly(HeldEffect* effect);                  // the second alone. @ 0x001C534C
    void give_back(HeldEffect* effect);                // one that was taken and doesn't fly. @ 0x00142AA4
    void step();                                       // those that are over are given back. 0x0011483C
    void end_all();                                    // @ 0x0014322C
    void end_following(const HeldEffect& effect) { std::erase_if(m_followers, [&](const auto& each) { return each->m_effect == &effect; }); }   // @ 0x0024A07C

    // Left out: the damage numbers (its +0x0C to +0x34).
    std::vector<std::unique_ptr<EffectFollower>> m_followers;  // +0x04, the last one made first
    HeldEffect* m_hurt = nullptr;                      // +0x40, made when first asked for; the original makes it, those below and three more, not used yet, at once
    HeldEffect* m_struck = nullptr;                    // +0x50
    HeldEffect* m_loss[2]{};                           // +0x54, from the left and from the right
    std::map<uint32_t, std::unique_ptr<EffectPool>> m_pools;   // +0x5C, by the names' hashes
    std::vector<HeldEffect*> m_fired;                  // +0xB4, in order
    std::vector<uint32_t> m_unused;                    // +0x124, pools that nobody asks for any more and that got their last one back
    ElectricGround m_electric_ground;                  // +0x160

 private:
    void drop_pool(uint32_t name);                     // @ 0x0017F604
    void drop_unused();                                // @ 0x001432A8
};

// Gives an effect a color: as much of it as the fourth number of its materials' third mix color says. Null: nothing. @ 0x001B1694
void tint(HeldEffect* effect, const float (&color)[4]);

SharedEffects& shared_effects();                       // made when first needed; the original's is at *0x0076F218
void end_shared_effects();

}  // namespace msr::game
