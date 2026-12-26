// A creature follows a path of the level: its navigation's mode 2. docs/ai.md, "Along a path".
#pragma once
#include <cstdint>
#include <optional>

#include "game/math/vector2.h"
#include "game/world/ai_navigation.h"

namespace msr::game {

// It goes to a point that runs ahead of it on the path, and so cuts the corners. vtable 0x006DCA84. @ 0x004075F4
// Left out: the search through the level's polygons (0x002DC8B4, 0x006BF6F0) for a way to a path that is more than a few units off; it goes straight
// there, as the original does when it finds none. With it the way that was found (+0x130, 0x006B82B4) and its places, which have numbers below 0.
class FollowingMode : public NavigationMode {
 public:
    FollowingMode() : NavigationMode(Kind::kFollowPath) {}
    void begins(Kind before) override;                               // @ 0x0040720C
    void ends(Kind next) override;                                   // @ 0x00406CA8
    void step(float delta) override;                                 // @ 0x00406D08
    void take(const NavigationOrder& order, bool all) override;      // @ 0x00405F74
    void released(const Vector3& speed) override;                    // @ 0x00405D28

    // The share of its speed that it is told to come to, if any. @ 0x005C4A98
    const std::optional<float>& wanted() const { return m_wanted; }

    int32_t m_at = kNowhere;                         // +0x64, the place of the path that it goes to
    int32_t m_before = kNowhere;                     // +0x68, and the one before
    int32_t m_way = 0;                               // +0x74, 1 or -1: which follows
    Vector2 m_ahead{0, 0};                           // +0x78, the point that it goes to
    bool m_has_next = false;                         // +0x80, a place follows
    // +0x84 not kept, 8 bytes: where that point turned last
    Vector2 m_to{0, 0};                              // +0x8C, where m_at is
    // +0x94 not kept, 8 bytes: where the next place is
    Vector2 m_way_there{0, 0};                       // +0x9C, from itself to m_to at the last step
    float m_share = 0;                               // +0xA4, of its speed, now
    std::optional<float> m_wanted;                   // +0xBC, of the orders of its own kind, as the next
    PathOrder m_follow;                              // +0xD4
    Vector3 m_offset{0, 0, 0};                       // +0x1080, while it begins again: how far from itself it looks for the path

 private:
    static constexpr int32_t kNowhere = -1;          // -0x7FFFFFFF in the original

    void find_path(const LevelPath* path);           // where it begins on it. @ 0x00406184
    int32_t nearest() const;                         // @ 0x005C4300
    int32_t way_from(int32_t place) const;           // @ 0x005C4768
    const Vector3* following(int32_t place, int32_t way) const;      // @ 0x005C4170
    bool go_to(int32_t place);                       // false without that place. @ 0x004059B8
    void go_ahead(const Vector2& here);              // the point runs on. @ 0x00406858
    bool is_there() const;                           // or has passed it. @ 0x005C49F4
    void look_up(const Vector2& here);               // in 0x00406D08
    bool keeps_to_line() const;                      // in 0x00406D08, with 0x00522A50
    void come_to(float wanted, float delta);         // its share; in 0x00406D08
    void forget_order();                             // @ 0x00407458
};

}  // namespace msr::game
