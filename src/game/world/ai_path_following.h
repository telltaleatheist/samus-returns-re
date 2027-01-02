// A creature follows a path of the level: its navigation's mode 2. docs/ai.md, "Along a path".
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "game/math/vector2.h"
#include "game/world/ai_navigation.h"

namespace msr::game {

// It goes to a point that runs ahead of it on the path, and so cuts the corners. To a path that is more than a few units off it goes by a way around walls
// (docs/ways.md); that one's places have numbers below 0, the last one -1. vtable 0x006DCA84. @ 0x004075F4
class FollowingMode : public NavigationMode {
 public:
    explicit FollowingMode(Kind kind = Kind::kFollowPath) : NavigationMode(kind) {}
    void begins(Kind before) override;                               // @ 0x0040720C
    void ends(Kind next) override;                                   // @ 0x00406CA8
    void step(float delta) override;                                 // @ 0x00406D08
    void take(const NavigationOrder& order, bool all) override;      // @ 0x00405F74
    void released(const Vector3& speed) override;                    // @ 0x00405D28

    // The share of its speed that it is told to come to, if any. @ 0x005C4A98
    const std::optional<float>& wanted() const { return m_wanted; }

    // Whether its path turns back, to the left or to the right, no farther ahead than that. @ 0x005C4574
    bool turns_round_within(float far) const;
    // The same of another path from where it is now: whether that has a place no more than 100 higher or lower, and goes on as far from there. In 0x0030CA44, 0x003141A8
    bool has_room_along(const LevelPath& path, float far) const;

    const LevelPath* path() const;                   // the one that it is to follow; null for none, or once that is no longer good. @ 0x005C49B8
    // The place that it goes to is where the last of its path is. In 0x00284D30
    bool goes_to_last() const;

    static constexpr int32_t kNowhere = -0x7FFFFFFF;

    int32_t m_at = kNowhere;                         // +0x64, the place of the path that it goes to, or below 0 of the way there
    int32_t m_before = kNowhere;                     // +0x68, and the one before
    int32_t m_first = kNowhere;                      // +0x6C, the place of the path that the way leads to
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
    // Left out: that this way, too, hears when a polygon closes (+0x1074, 0x006B81B4): it is given no list of its polygons, so nothing comes of it.
    std::vector<Vector3> m_way_to_path;              // +0x130, its first is where it began
    std::vector<bool> m_narrow_to_path;              // which of those are at a narrow polygon
    bool m_is_narrow = false;                        // +0x108C, the place that it comes from is at a narrow polygon
    Vector3 m_offset{0, 0, 0};                       // +0x1080, while it begins again: how far from itself it looks for the path

 protected:
    const Vector3* place_of(int32_t number) const;   // of the path, or of the way to it; null for none. @ 0x005C407C
    bool is_there() const;                           // or has passed it. @ 0x005C49F4
    // On to the next place. In 0x00406858, and @ 0x00405B68.
    bool goes_on();
    void look_up(const Vector2& here);               // in 0x00406D08
    void forget_order();                             // @ 0x00407458

 private:
    bool is_narrow(int32_t number) const;            // that place, by what the search for the way said
    void find_path(const LevelPath* path);           // where it begins on it. @ 0x00406184
    // A way from there to m_to, if that is far enough: false without one. In 0x00406184
    bool find_way_there(const Vector2& from);
    int32_t nearest() const;                         // @ 0x005C4300
    int32_t way_from(int32_t place) const;           // @ 0x005C4768
    int32_t way_toward(int32_t place, const Vector2& side) const;    // the same for that side, whichever way the path goes on. In 0x005C4768
    const Vector3* following(int32_t place, int32_t way, int32_t* number = nullptr) const;   // and which that is. @ 0x005C4170
    bool go_to(int32_t place);                       // false without that place. @ 0x004059B8
    void go_ahead(const Vector2& here);              // the point runs on. @ 0x00406858
    bool keeps_to_line() const;                      // in 0x00406D08, with 0x00522A50
    void come_to(float wanted, float delta);         // its share; in 0x00406D08
};

}  // namespace msr::game
